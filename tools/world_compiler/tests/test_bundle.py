"""Checks that also work in a clean checkout without the raw cache."""
import hashlib
import json
import math
import struct

import numpy as np
import pytest
from PIL import Image
from pyproj import Transformer
from shapely.geometry import shape

from world_compiler import AOI, CENTER, OUTPUT, templates, vectors
from world_compiler.qa import qa

DOC = json.loads((OUTPUT / "manifest.json").read_text(encoding="utf-8"))
LAYERS = vectors.read(OUTPUT)


def test_integrity():
    assert qa(OUTPUT) == DOC["feature_counts"]
    assert len(DOC["artifacts"]) == 22  # Package 22 adds buildings_3d.json
    assert len(DOC["inputs"]) == 5
    assert all(len(entry["sha256"]) == 64 for entry in DOC["inputs"].values())


@pytest.mark.parametrize("name,half", [("core", 1000), ("surround", 2000)])
def test_extents(name, half):
    assert AOI["status"] == "P/R"
    x, y = CENTER
    bbox = [x-half, y-half, x+half, y+half]
    assert AOI[name]["bbox_2154"] == bbox
    t = Transformer.from_crs(2154, 4326, always_xy=True)
    assert t.transform_bounds(*bbox) == pytest.approx(AOI[name]["bbox_4326"], abs=1e-10)


@pytest.mark.parametrize("name", ["core", "surround"])
def test_landscape_heightmap(name):
    with Image.open(OUTPUT / f"{name}_height.png") as im:
        assert im.format == "PNG" and im.mode == "I;16"
        a = np.asarray(im)
    assert a.dtype == np.uint16 and a.shape == (1009, 1009) and np.isfinite(a).all()
    meta = DOC["elevation"]
    z = (meta["actor_z_cm"]+(a.astype(float)-32768)*meta["z_scale"]/128)/100
    assert 95 < z.min() < 185 and 600 < z.max() < 820
    assert z.min() == pytest.approx(meta[name]["min_m"], abs=0.006)
    assert z.max() == pytest.approx(meta[name]["max_m"], abs=0.006)
    for layer in ("slope", "forest", "landuse"):
        with Image.open(OUTPUT / f"{name}_{layer}.png") as im:
            w = np.asarray(im)
        assert w.dtype == np.uint8 and w.shape == a.shape and w.min() == 0 < w.max()
        if layer != "slope":
            assert set(np.unique(w)) == {0, 255}


def test_coincident_vertices_are_identical():
    with Image.open(OUTPUT / "core_height.png") as core, Image.open(OUTPUT / "surround_height.png") as outer:
        np.testing.assert_array_equal(np.asarray(core)[::2, ::2], np.asarray(outer)[252:757, 252:757])


def test_landmarks():
    places = json.loads((OUTPUT / "landmarks.geojson").read_text(encoding="utf-8"))["features"]
    names = set()
    for feature in places:
        p = feature["properties"]
        assert feature["geometry"] == {"type": "Point", "coordinates": p["lonlat"]}
        assert p["name"].strip() and 100 < p["elevation_m"] < 800
        east, north = vectors.TO_GRID.transform(*p["lonlat"])
        assert math.dist((east-CENTER[0], north-CENTER[1]), p["xy"]) < 0.002
        assert max(map(abs, p["xy"])) <= 2000
        if max(map(abs, p["xy"])) <= 1000:
            names.add(p["name"])
    assert len(names) >= 10
    assert {"Abbaye de Saint-Pons", "Maison du Parc", "Moulin du foulon", "Grande Tête"} <= names
    assert len(set(DOC["map_labels"])) == 10


def test_templates_and_geometry():
    buildings = LAYERS["buildings"]
    assert len(buildings) > 1000
    assert set(b["template_id"] for b in buildings) == set(templates.LIBRARY)
    assert len({b["id"] for b in buildings}) == len(buildings)
    for b in buildings:
        footprint = shape(b["geometry"])
        assert footprint.is_valid and footprint.area > 0
        assert math.dist(footprint.centroid.coords[0], b["xy"]) < 0.001
        assert b["length_m"] >= b["width_m"] > 0 and min(b["height_m"], b["floors"], *b["scale_xy"]) > 0
        assert math.isfinite(b["yaw_deg"])
        assert b["length_m"]*b["width_m"] == pytest.approx(footprint.minimum_rotated_rectangle.area, abs=0.02)
        assert b["variation_id"] == hashlib.sha256(("D-022/v1/"+b["id"]).encode()).hexdigest()[:12]
    assert next(b for b in buildings if b["id"] == "way/155491913")["template_id"] == "civic_or_abbey"


def test_glb_structure_and_grounding():
    data = (OUTPUT / "preview.glb").read_bytes()
    assert 500_000 < len(data) < 3_000_000
    assert struct.unpack_from("<4sII", data) == (b"glTF", 2, len(data))
    n, tag = struct.unpack_from("<I4s", data, 12)
    assert tag == b"JSON" and n % 4 == 0
    doc = json.loads(data[20:20+n])
    assert doc["asset"]["version"] == "2.0"
    assert [m["name"] for m in doc["meshes"]] == ["Terrain", "Buildings"]
    assert struct.unpack_from("<I4s", data, 20+n) == (len(data)-28-n, b"BIN\0")

    def positions(mesh):
        primitive = mesh["primitives"][0]
        assert doc["accessors"][primitive["indices"]]["count"] > 0
        acc = doc["accessors"][primitive["attributes"]["POSITION"]]
        view = doc["bufferViews"][acc["bufferView"]]
        return np.frombuffer(data, "<f4", acc["count"]*3, 28+n+view["byteOffset"]).reshape(-1, 3)

    terrain, buildings = map(positions, doc["meshes"])
    assert terrain.shape == (253*253, 3)
    assert buildings.shape == (8*len(LAYERS["buildings"]), 3)
    assert terrain[0, [0, 2]].tolist() == [-2000, -2000]
    assert terrain[-1, [0, 2]].tolist() == [2000, 2000]
    heights = terrain[:, 1].reshape(253, 253).astype(float)
    for box, b in zip(buildings.reshape(-1, 8, 3), LAYERS["buildings"]):
        assert box[4, 1]-box[0, 1] == pytest.approx(b["height_m"], abs=0.0001)
        x, y = b["obb_xy"]
        assert np.allclose(box[:, [0, 2]].mean(0), [x, -y], atol=0.0003)
        u, v = np.clip([(x+2000)*0.063, (2000-y)*0.063], 0, 251.999999)
        i, j = int(u), int(v)
        cell = heights[j:j+2, i:i+2]
        assert cell.min()-0.001 <= box[0, 1] <= cell.max()+0.001
