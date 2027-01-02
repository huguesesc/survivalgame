"""Integration with the archived snapshot or an explicitly synthetic offline fallback. No tests make network requests."""
import json
import os
import subprocess
import sys
from pathlib import Path

import numpy as np
import pytest
import rasterio
import shapely
from shapely.geometry import Polygon, box

from ue_importer.import_gemenos_pilot import plan_import
from world_compiler import CENTER, OUTPUT, RAW, fetch, manifest, terrain, vectors


@pytest.fixture(scope="module")
def raw(tmp_path_factory):
    if RAW.exists() and any(RAW.iterdir()):  # A partial archive must fail the integrity checks.
        return RAW

    # Exercise the whole compiler in a clean checkout. Never put synthetic inputs
    # in the archive or compare synthetic terrain to the real pilot.
    root = tmp_path_factory.mktemp("synthetic")

    def record(name, url, params):
        path = root / name
        meta = dict(url=url, params=params, bytes=path.stat().st_size, sha256=fetch.digest(path),
                    synthetic=True)
        (root / (name + ".json")).write_text(json.dumps(meta), encoding="utf-8")

    for name, params in fetch.tiles():
        west, south, east, north = map(int, params["BBOX"].split(","))
        x = np.arange(west, east) - CENTER[0]
        y = np.arange(north, south, -1) - CENTER[1]
        z = 250 + (x / 400)**2 + y[:, None] / 40
        with rasterio.open(root / name, "w", driver="GTiff", dtype="float32", crs="EPSG:2154",
                           transform=rasterio.transform.from_origin(west, north, 1, 1),
                           width=2002, height=2002, count=1, compress="deflate") as tile:
            tile.write(z.astype("float32"), 1)
        record(name, fetch.IGN, params)

    def point(x, y):
        lon, lat = vectors.TO_GEO.transform(CENTER[0]+x, CENTER[1]+y)
        return dict(lon=lon, lat=lat)

    elements = []
    for i, uid in enumerate(vectors.LABELS):
        kind, number = uid.split("/")
        x = i*40
        element = dict(type=kind, id=int(number), tags=dict(place="locality", name=f"Fixture {i}"))
        if kind == "node":
            element.update(point(x, 0))
        else:
            element["tags"].update(building="house", landuse="forest" if i == 1 else "residential")
            element["geometry"] = [point(x+u, v) for u, v in box(0, 0, 16, 8).exterior.coords]
        elements.append(element)
    osm = dict(osm3s=dict(timestamp_osm_base="synthetic"), elements=elements)
    (root / "osm.json").write_text(json.dumps(osm), encoding="utf-8")
    record("osm.json", fetch.OVERPASS[0], {"data": fetch.query()})
    return root


@pytest.fixture(scope="module")
def builds(raw, tmp_path_factory):
    tmp_path = tmp_path_factory.mktemp("compiled")
    hashes = []
    for i in ("1", "2"):
        target = tmp_path / i
        env = dict(os.environ, PYTHONHASHSEED=i, PYTHONPATH=str(Path(fetch.__file__).resolve().parents[1]))
        subprocess.run([sys.executable, "-m", "world_compiler", "compile", "--raw", str(raw),
                        "--out", str(target)], check=True, env=env)
        hashes.append({p.relative_to(target): fetch.digest(p) for p in target.rglob("*") if p.is_file()})
    return tmp_path / "1", hashes


def test_determinism(raw, builds):
    _, hashes = builds
    assert hashes[0] == hashes[1]
    if raw == RAW:
        assert hashes[0] == {p.relative_to(OUTPUT): fetch.digest(p) for p in OUTPUT.rglob("*") if p.is_file()}
    assert len(hashes[0]) == 22 and {Path("ecology_zones.json"), Path("manifest.json")} <= hashes[0].keys()


def test_compiled_bundle_to_editor_plan(builds):
    target, _ = builds
    plan = plan_import(target, "surround")
    layers = vectors.read(target)
    assert len(plan["landmarks"]) == len(layers["landmarks"]) >= 10
    assert len(plan["buildings"]) == len(layers["buildings"]) > 0
    for spec, building in zip(plan["buildings"], layers["buildings"]):
        assert f"id={building['id']}" in spec["tags"]
        assert spec["location"][:2] == pytest.approx([100*building["obb_xy"][0], -100*building["obb_xy"][1]])

def test_cache_integrity(raw, tmp_path):
    manifest.sources(raw)
    name = next(fetch.tiles())[0]
    (tmp_path / name).write_bytes(b"corrupt")
    (tmp_path / (name+".json")).write_bytes((raw / (name+".json")).read_bytes())
    with pytest.raises(ValueError, match="integrity"):
        manifest.sources(tmp_path)


def test_source_alignment(raw, builds):
    source = json.loads((raw / "osm.json").read_text(encoding="utf-8"))
    elements = {f"{e['type']}/{e['id']}": e for e in source["elements"]}
    grid, overlap = terrain.mosaic(raw)
    assert np.isfinite(grid).all() and overlap < 0.5
    layers = vectors.read(OUTPUT if raw == RAW else builds[0])
    for f in layers["landmarks"] + layers["buildings"]:
        elem = elements[f["id"].split("#")[0]]
        assert f.get("name") == elem["tags"].get("name")
        assert terrain.sample(grid, *f["xy"]) == pytest.approx(f["elevation_m"], abs=0.00051)
    for f in layers["landmarks"]:
        elem = elements[f["id"]]
        if elem["type"] == "node":
            assert f["lonlat"] == pytest.approx([elem["lon"], elem["lat"]], abs=2e-8)
        elif f["id"] in vectors.LABELS:
            coords = [(p["lon"], p["lat"]) for p in elem["geometry"]]
            assert Polygon(coords).centroid.distance(shapely.Point(f["lonlat"])) < 1e-6
