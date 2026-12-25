"""Offline viewer checks plus a real loopback smoke test where TCP is permitted."""
import hashlib
from http.client import HTTPResponse
from io import BytesIO
import json
import math
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
from urllib.request import build_opener, ProxyHandler

import pytest

from graybox_viewer import serve

HERE = Path(__file__).resolve().parents[1]
ROOT = HERE.parents[1]
DATA = ROOT / "data/gemenos_pilot"
HTML = (HERE / "index.html").read_text(encoding="utf-8")
SOURCES = "\n".join(p.read_text(encoding="utf-8") for p in HERE.glob("*.js"))
ASSETS = set(re.findall(r"/data/gemenos_pilot/[\w.\-]+", HTML + SOURCES))
PAGE = "/tools/graybox_viewer/index.html"
ECOLOGY = "/data/gemenos_pilot/ecology_zones.json"
TRACE = "/tools/graybox_viewer/sample_trace_60m.json"
URLS = [PAGE, TRACE, "/api/trace", "/tools/graybox_viewer/styles.css",
        *sorted("/tools/graybox_viewer/" + p.name for p in HERE.glob("*.js")),
        *sorted(ASSETS)]
MIME = {".html": "text/html", ".css": "text/css", ".js": "text/javascript",
        ".glb": "model/gltf-binary", ".geojson": "application/geo+json",
        ".json": "application/json"}


def read(name):
    return json.loads((DATA / name).read_bytes())


@pytest.mark.parametrize("source", sorted(HERE.rglob("*.js")), ids=lambda p: p.name)
def test_node_syntax(source):
    subprocess.run(["node", "--check", source], check=True, timeout=10)


def test_logic():
    subprocess.run(["node", "tests/logic.js"], cwd=HERE, check=True, timeout=10)


def test_assets_and_attribution():
    manifest = read("manifest.json")
    assert manifest["schema"] == 1 and manifest["aoi"]["status"] == "P/R"
    assert manifest["transforms"]["gltf"] == "east,elevation,-north (m)"
    assert ASSETS == {"/data/gemenos_pilot/" + name for name in (
        "preview.glb", "buildings.json", "building_templates.json", "roads_trails.json", "waterways.json",
        "landmarks.geojson", "ecology_zones.json", "manifest.json")}
    for path in ASSETS:
        asset = ROOT / path.lstrip("/")
        assert asset.is_file() and asset.parent == DATA
        if asset.name != "manifest.json":
            entry = manifest["artifacts"][asset.name]
            assert asset.stat().st_size == entry["bytes"]
            assert hashlib.sha256(asset.read_bytes()).hexdigest() == entry["sha256"]
    footer = HTML.split("<footer>")[1].split("</footer>")[0]
    for credit in ("IGN RGE ALTI", "Licence Ouverte Etalab 2.0", "© OpenStreetMap contributors",
                   "ODbL 1.0", "Gémenos AOI", "Provisional P/R"):
        assert credit in footer
    imports = json.loads(HTML.split('type="importmap">')[1].split("</script>")[0])["imports"]
    base = "https://cdn.jsdelivr.net/npm/three@0.170.0/"
    assert imports == {"three": base + "build/three.module.js", "three/addons/": base + "examples/jsm/"}
    for path in ("controls/OrbitControls.js", "loaders/GLTFLoader.js"):
        assert "three/addons/" + path in SOURCES
    for name in ("app.js", "styles.css"):
        assert name in HTML
    for name in ("inventory_hud.js", "scene.js", "preview.js"):
        assert "./" + name in SOURCES


def point(coords):
    return len(coords) == 2 and all(math.isfinite(v) and abs(v) <= 2000 for v in coords)


def test_vectors():
    manifest = read("manifest.json")
    landmarks = read("landmarks.geojson")
    assert landmarks["type"] == "FeatureCollection"
    features = landmarks["features"]
    assert len(features) == manifest["feature_counts"]["landmarks"] == 63
    assert set(manifest["map_labels"]) <= {f["properties"]["id"] for f in features}
    assert {"Gémenos", "Abbaye de Saint-Pons"} <= {f["properties"]["name"] for f in features}
    for feature in features:
        props = feature["properties"]
        assert feature["type"] == "Feature" and props["name"].strip()
        assert feature["geometry"] == {"type": "Point", "coordinates": props["lonlat"]}
        assert point(props["xy"]) and math.isfinite(props["elevation_m"])
    for layer in ("roads_trails", "waterways", "buildings"):
        rows = read(layer + ".json")
        assert len(rows) == manifest["feature_counts"][layer] == len({row["id"] for row in rows})
        for row in rows:
            geometry = row["geometry"]
            coords = geometry["coordinates"]
            assert re.fullmatch(r"(way|relation)/\d+(?:#\d+)?", row["id"])
            if layer != "buildings":
                assert geometry["type"] == "LineString" and len(coords) >= 2
                assert all(map(point, coords))
                continue
            assert geometry["type"] == "Polygon" and coords
            assert all(ring[0] == ring[-1] and all(map(point, ring)) for ring in coords)
            assert row["template_id"] in manifest["templates"]
            assert row["length_m"] >= row["width_m"] > 0
            assert row["floors"] >= 1 and row["height_m"] > 0
            assert math.isfinite(row["yaw_deg"]) and len(row["obb_xy"]) == 2
            assert isinstance(row["levels_estimated"], bool) and isinstance(row["height_estimated"], bool)
            assert re.fullmatch("[a-f0-9]{12}", row["variation_id"])


def test_glb_picking_order():
    data = (DATA / "preview.glb").read_bytes()
    assert struct.unpack_from("<4sII", data) == (b"glTF", 2, len(data))
    size, tag = struct.unpack_from("<I4s", data, 12)
    assert tag == b"JSON"
    doc = json.loads(data[20:20 + size])
    assert doc["asset"]["version"] == "2.0"
    assert struct.unpack_from("<I4s", data, 20 + size) == (len(data) - size - 28, b"BIN\0")
    assert [node["name"] for node in doc["nodes"]] == ["Terrain", "Buildings"]

    def values(index, kind, component, fmt):
        accessor = doc["accessors"][index]
        view = doc["bufferViews"][accessor["bufferView"]]
        assert (accessor["type"], accessor["componentType"]) == (kind, component)
        start = 28 + size + view["byteOffset"]
        assert view["byteLength"] == accessor["count"] * struct.calcsize(fmt)
        return list(struct.iter_unpack(fmt, data[start:start + view["byteLength"]]))

    terrain, boxes = [mesh["primitives"][0] for mesh in doc["meshes"]]
    grid = values(terrain["attributes"]["POSITION"], "VEC3", 5126, "<fff")
    assert len(grid) == 253**2 and grid[0][::2] == (-2000, -2000) and grid[-1][::2] == (2000, 2000)
    assert doc["accessors"][terrain["indices"]]["count"] == 252**2 * 6
    positions = values(boxes["attributes"]["POSITION"], "VEC3", 5126, "<fff")
    indices = values(boxes["indices"], "SCALAR", 5123, "<H")
    rows = read("buildings.json")
    assert len(positions) == len(rows) * 8 and len(indices) == len(rows) * 36
    for i, row in enumerate(rows):
        # Every pickable face must reference exactly the corresponding row's box.
        assert {index // 8 for index, in indices[i*36:i*36+36]} == {i}
        vertices = positions[i*8:i*8+8]
        x, y = row["obb_xy"]
        assert sum(v[0] for v in vertices)/8 == pytest.approx(x, abs=0.0003)
        assert sum(v[2] for v in vertices)/8 == pytest.approx(-y, abs=0.0003)
        assert vertices[4][1] - vertices[0][1] == pytest.approx(row["height_m"], abs=0.0001)


def test_unified_inventory():
    assert HTML.count('id="physical"') == 1
    physical, electronics = HTML.split('id="physical"')[1].split('id="electronics"')
    for label in ("Total weight", "Total volume", "Quick Slots", 'id="containers"', 'id="slots"'):
        assert label in physical
    for label in ("GPS Map", "Signal", "Field Notes", "Tablet Power", 'min="0" max="100"'):
        assert label in electronics
    for label in ("Player Rig", "Backpack", "Pouch", "Offline", "Tab"):
        assert label in SOURCES
    assert "D-021" in HTML


def check_response(url, response):
    path = ROOT / (TRACE if url == "/api/trace" else url).lstrip("/")
    assert response.headers["X-Content-Type-Options"] == "nosniff"
    assert response.headers["Cross-Origin-Resource-Policy"] == "same-origin"
    assert response.status == 200
    assert response.headers.get_content_type() == MIME[path.suffix]
    assert response.read() == path.read_bytes()


class HttpStream:
    """Supply raw HTTP bytes to the stdlib handler and parser without networking."""

    def __init__(self, data):
        self.input = BytesIO(data)
        self.output = BytesIO()

    def makefile(self, mode, buffering=-1):
        assert mode == "rb"
        return self.input

    def sendall(self, data):
        self.output.write(data)


def test_http_handler_in_memory():
    for url in [*URLS, "/.git/config", "/data/raw/osm.json"]:
        request = HttpStream(f"GET {url} HTTP/1.1\r\nHost: localhost\r\nConnection: close\r\n\r\n".encode())
        serve.ViewerHandler(request, ("127.0.0.1", 0), None)
        with HTTPResponse(HttpStream(request.output.getvalue())) as response:
            response.begin()
            if url in URLS:
                check_response(url, response)
            else:
                assert response.status == 404


def test_serve_ephemeral_tcp(tmp_path):
    try:
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
    except PermissionError as error:
        pytest.skip(f"OS forbids loopback TCP: {error}")
    # Running as a subprocess catches CLI, cwd, repository-root and port-0 mistakes.
    with subprocess.Popen([sys.executable, HERE / "serve.py", "--port", "0", "--no-browser"],
                          cwd=tmp_path, stdout=subprocess.PIPE, text=True) as process:
        try:
            address = process.stdout.readline().strip()
            assert re.fullmatch(r"http://127\.0\.0\.1:[1-9]\d*" + re.escape(PAGE), address)
            origin = address.removesuffix(PAGE)
            opener = build_opener(ProxyHandler({}))
            for url in URLS:
                with opener.open(origin + url, timeout=5) as response:
                    check_response(url, response)
        finally:
            process.terminate()
            process.wait(timeout=5)


def raw_response(url, host="localhost", client="127.0.0.1", method="GET"):
    request = HttpStream(f"{method} {url} HTTP/1.1\r\nHost: {host}\r\nConnection: close\r\n\r\n".encode())
    serve.ViewerHandler(request, (client, 0), None)
    response = HTTPResponse(HttpStream(request.output.getvalue()), method=method)
    response.begin()
    return response


@pytest.mark.parametrize("url", [
    "/api/trace?file=../../AGENTS.md", "/api/trace/../trace", "/api/%74race",
    "/tools/graybox_viewer/../graybox_viewer/app.js",
    "/tools/graybox_viewer/%2e%2e/%2e%2e/data/gemenos_pilot/buildings.json",
    "/tools/graybox_viewer/%2f..%2fserve.py", "/tools/graybox_viewer/tests/logic.js",
    "/tools/graybox_viewer/", "/tools/graybox_viewer/serve.py",
    "/data/gemenos_pilot/../../context/README.md", "/data/gemenos_pilot/manifest.json%00",
    "/data/gemenos_pilot/../gemenos_pilot/building_templates.json",
    ECOLOGY + "?file=../manifest.json", "/data/gemenos_pilot/%65cology_zones.json",
    "/data/gemenos_pilot/../gemenos_pilot/ecology_zones.json",
    "/data/gemenos_pilot/ue_datatables/DT_GemenosBuildings.csv",
    "/data/gemenos_pilot/landuse.json", "/data/gemenos_pilot/map.png",
    "/data/gemenos_pilot/..\\..\\.git\\config", "http://localhost/api/trace",
])
def test_reject_non_literal_routes(url):
    with raw_response(url) as response:
        assert response.status == 404


@pytest.mark.parametrize("host", [
    "example.org", "localhost.example.org", "127.0.0.1@elsewhere", "127.0.0.2", "[::1]",
    "localhost:80\r\nHost: localhost", "localhost:bad",
])
def test_reject_non_loopback_hosts(host):
    for url in ("/", "/api/trace", TRACE, ECOLOGY, "/data/gemenos_pilot/building_templates.json"):
        with raw_response(url, host) as response:
            assert response.status == 403


def test_trace_loopback_only_and_read_only():
    with raw_response("/api/trace", client="192.0.2.1") as response:
        assert response.status == 403
    with raw_response("/api/trace", method="POST") as response:
        assert response.status == 501
    with raw_response("/api/trace", "localhost:8765", method="HEAD") as response:
        assert response.status == 200
        assert int(response.headers["Content-Length"]) == (HERE / "sample_trace_60m.json").stat().st_size
        assert response.read() == b""
    with raw_response("/api/trace", "127.0.0.1") as response:
        data = json.load(response)
        assert data["duration_s"] == data["samples"][-1][0] == 3600
        assert {e["kind"] for e in data["events"]} == {"enter_shelter", "drive_start", "infected_encounter"}
        assert len(data["samples"]) == 320


def test_reject_symlink_escape(tmp_path, monkeypatch):
    monkeypatch.setattr(serve, "ROOT", tmp_path)
    target = tmp_path / "private.json"
    target.write_text("{}", encoding="utf-8")
    for route in (TRACE, ECOLOGY):
        link = tmp_path / route[1:]
        link.parent.mkdir(parents=True)
        link.symlink_to(target)
    for url in (TRACE, "/api/trace", ECOLOGY):
        with raw_response(url) as response:
            assert response.status == 404


def test_ecology_routes_and_controls():
    assert ECOLOGY in ASSETS and "/tools/graybox_viewer/ecology_layer.js" in serve.ROUTES
    assert 'id="ground" hidden' in HTML and "Ground Surface" in HTML
    with raw_response(ECOLOGY, client="192.0.2.1") as response:
        assert response.status == 403
    with raw_response(ECOLOGY, "127.0.0.1:8765") as response:
        check_response(ECOLOGY, response)
    layer = read("ecology_zones.json")
    for name, count in (("water_nodes", 20), ("forage_pockets", 3),
                        ("shelter_clusters", 57), ("chokepoints", 55)):
        assert f'type="checkbox" id="{name}"' in HTML
        assert len(layer[name]) == count and all(point(row["xy"]) for row in layer[name])
