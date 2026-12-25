"""Offline GEO-01 ecology checks including the checked-in pilot and synthetic edge cases."""
import json
import math
import os
import shutil
import subprocess
import sys
from collections import Counter

import numpy as np
import pytest
from shapely.geometry import LineString, Point, Polygon, box, mapping

from world_compiler import OUTPUT, ROOT, compact, ecology, vectors
from world_compiler.__main__ import enrich_ecology
from world_compiler.ecology import ECOLOGY_FILE, load_ecology, surface_at
from world_compiler.fetch import digest
from world_compiler.qa import check_ecology

LAYERS = vectors.read(OUTPUT)
PILOT = load_ecology(OUTPUT)


def feature(uid, kind, geometry):
    return dict(id=uid, kind=kind, geometry=mapping(geometry))


def test_north_up_edges_and_overlay_priority():
    forest = np.zeros((1000, 1000), bool)
    slope = np.zeros_like(forest, float)
    forest[0, 0] = True
    slope[0, :] = 30
    slope[-1, -1] = 29
    land = [feature("town", "residential", box(-100, -100, 100, 100))]
    water = [feature("w", "river", LineString([(-90, -2), (90, -2)]))]
    roads = [feature("r", "secondary", LineString([(2, -90), (2, 90)])),
             feature("t", "path", LineString([(-40, -2), (40, -2)]))]
    layer = dict(surface_grid=ecology.surface_grid(land, water, roads, forest, slope))
    assert surface_at(layer, -2000, 2000) == "forest_floor"
    assert surface_at(layer, -1996, 2000) == "limestone_scree"
    assert surface_at(layer, 2000, 2000) == "limestone_scree"
    assert surface_at(layer, 2000, -2000) == "pine_garrigue"
    assert surface_at(layer, -2000, -2000) == "pine_garrigue"
    assert surface_at(layer, 30, 30) == "urban_paved"
    assert surface_at(layer, 70, -2) == "stream_bank"
    assert surface_at(layer, -0.00001, 0) == "gravel_trail"
    assert surface_at(layer, 0, 0) == "asphalt"


@pytest.mark.parametrize("value", [2000.01, -2000.01, math.nan, math.inf, -math.inf])
def test_no_wraparound_or_nonfinite(value):
    for xy in ((value, 0), (0, value)):
        with pytest.raises(ValueError, match="Outside"):
            surface_at(PILOT, *xy)


def test_open_crest_requires_two_flanks_and_elevation():
    grid = dict(rows=["L" * 100] * 100)
    forest = np.zeros((100, 100), bool)
    slope = np.full((100, 100), 30.)
    height = np.full((100, 100), 445.)
    height[50, 50] = 450
    assert len(ecology.ridge_zones(grid, forest, slope, height)) == 1
    forest[50, 50] = True
    assert not ecology.ridge_zones(grid, forest, slope, height)
    forest[50, 50] = False
    height[50, 60] = height[60, 50] = 446
    assert not ecology.ridge_zones(grid, forest, slope, height)


def test_orchard_hole_and_water_risk():
    polygon = Polygon(box(0, 0, 40, 40).exterior, [box(10, 10, 30, 30).exterior])
    land = [feature("o", "orchard", polygon)]
    pocket, = ecology.forage_pockets(land)
    assert polygon.contains(Point(pocket["xy"])) and "fruit" in pocket["yields"]
    line = LineString([(0, -5), (200, -5)])
    water = [feature("s", "stream", line), feature("c", "canal", line)]
    spring = dict(id="n", xy=[0, -5], name="Source de Saint-Pons")
    first, second = ecology.water_nodes(water, [spring], land)
    assert first["kind"] == "spring" and first["contamination_risk"] == "high"
    assert second["seasonal_risk"] == "high" and second["contamination_risk"] == "moderate"
    with pytest.raises(ValueError, match="spring"):
        ecology.water_nodes([], [spring], land)


def test_bounded_clusters_and_stable_ties():
    buildings = [dict(id=uid, obb_xy=[x, 0], shelter_viability=dict(score=score, defensibility_tier=tier))
                 for uid, x, score, tier in [("a", 0, .8, "high"), ("b", 100, .8, "high"),
                                            ("c", 110, .7, "high"), ("d", 120, .5, "medium")]]
    result = ecology.shelter_clusters(buildings[::-1])
    assert result == ecology.shelter_clusters(buildings)
    assert [c["building_ids"] for c in result] == [["a", "b"], ["c"]]


def test_road_cut_requires_separation_and_crossing_tie_is_stable():
    roads = [feature("r", "primary", LineString([(-200, 0), (0, 0), (200, 0)])),
             feature("spur", "service", LineString([(0, 0), (0, 20)])),
             feature("t", "path", LineString([(-200, 1), (-150, 0)]))]
    water = [feature("w", "stream", LineString([(-150, -1), (-150, 1)]))]
    crossing, cut = ecology.chokepoints(roads, water)
    assert crossing["vehicle"] and crossing["road_ids"] == ["r"]
    assert cut["branches"] == 2 and cut["xy"] == [0, 0]
    roads.append(feature("bypass", "primary", LineString([(-200, 0), (0, 200), (200, 0)])))
    assert ecology.chokepoints(roads[::-1], water) == [crossing]


def test_pilot_distribution_and_source_alignment():
    rows = PILOT["surface_grid"]["rows"]
    assert Counter("".join(rows)) == dict(A=9419, G=35144, L=300698, P=359433, F=243825, U=48878, S=2603)
    assert Counter("".join(r[250:750] for r in rows[250:750])) == dict(
        A=1711, G=10561, L=84195, P=85468, F=66008, S=2057)
    nodes = PILOT["water_nodes"]
    assert Counter(n["kind"] for n in nodes) == dict(spring=1, river=9, stream=10)
    spring = next(f for f in LAYERS["landmarks"] if f["name"] == "Source de Saint-Pons")
    assert nodes[0]["xy"] == spring["xy"] and nodes[0]["id"] == spring["id"]
    assert sum(n["contamination_risk"] == "high" for n in nodes) == 2
    for i, n in enumerate(nodes):
        assert surface_at(PILOT, *n["xy"]) == "stream_bank"
        assert all(math.dist(n["xy"], other["xy"]) >= 80 for other in nodes[:i])
    assert {p["kind"] for p in PILOT["forage_pockets"]} == {"farmland"}
    groups = ("water_nodes", "forage_pockets", "ridge_zones", "shelter_clusters", "chokepoints")
    assert [len(PILOT[k]) for k in groups] == [20, 3, 247, 57, 55]
    assert [sum(max(map(abs, n["xy"])) <= 1000 for n in PILOT[k]) for k in groups] == [16, 2, 60, 1, 25]
    assert sum(p["vehicle"] for p in PILOT["chokepoints"]) == 34
    assert sum(len(c["building_ids"]) for c in PILOT["shelter_clusters"]) == 257


def test_all_pilot_cell_centres_agree_with_serialized_materials():
    grid = PILOT["surface_grid"]
    for i, row in enumerate(grid["rows"]):
        y = 1998 - i * 4
        for j, code in enumerate(row):
            assert surface_at(PILOT, j * 4 - 1998, y) == grid["materials"][code]


def test_wrong_elevation_transform_is_rejected():
    doc = json.loads((OUTPUT / "manifest.json").read_bytes())
    doc["elevation"]["min_m"] += 100
    with pytest.raises(ValueError, match="elevation transform"):
        ecology.terrain_samples(OUTPUT, doc["elevation"])


@pytest.fixture
def bundle(tmp_path):
    return shutil.copytree(OUTPUT, tmp_path / "bundle")


def test_offline_upgrade_two_processes_and_stdlib_lookup(bundle):
    doc = json.loads((bundle / "manifest.json").read_bytes())
    del doc["artifacts"][ECOLOGY_FILE], doc["ecology_zones"]
    (bundle / ECOLOGY_FILE).unlink()
    (bundle / "manifest.json").write_bytes(compact(doc).encode())
    for seed in ("42", "73"):
        env = dict(os.environ, PYTHONPATH=str(ROOT / "tools"), PYTHONHASHSEED=seed)
        subprocess.run([sys.executable, "-m", "world_compiler", "build-ecology", "--bundle", str(bundle)],
                       env=env, cwd=bundle, check=True)
        assert {p.relative_to(bundle): digest(p) for p in bundle.rglob("*") if p.is_file()} == {
            p.relative_to(OUTPUT): digest(p) for p in OUTPUT.rglob("*") if p.is_file()}
    subprocess.run([sys.executable, "-S", "-c",
                    "from world_compiler.ecology import load_ecology,surface_at; "
                    "assert surface_at(load_ecology('.'),1015.457,-320.99)=='stream_bank'"],
                   cwd=bundle, env=env, check=True)


@pytest.mark.parametrize("name", ["waterways.json", "core_height.png", "building_templates.json"])
def test_invalid_input_does_not_publish(bundle, name):
    (bundle / name).write_bytes(b"corrupt")
    with pytest.raises(ValueError, match="Artifact mismatch"):
        enrich_ecology(bundle)
    for result in ("manifest.json", ECOLOGY_FILE):
        assert digest(bundle / result) == digest(OUTPUT / result)


@pytest.mark.parametrize("group,change,error", [
    ("surface_grid", {"cell_m": 5}, "surface grid"),
    ("water_nodes", {"xy": [0, 0]}, "Water node"),
    ("water_nodes", {"seasonal_risk": "none"}, "Water node"),
    ("forage_pockets", {"xy": [0, 0]}, "Forage pocket"),
    ("ridge_zones", {"xy": [-2001, 0]}, "Bounds"),
    ("ridge_zones", {"slope_deg": 1}, "Ridge exposure"),
    ("shelter_clusters", {"building_ids": ["unknown"]}, "Shelter cluster"),
    ("chokepoints", {"road_ids": ["unknown"]}, "Chokepoint road"),
    ("ridge_zones", {"radius_m": 999}, "Noncanonical"),
])
def test_rehashed_corruption(bundle, group, change, error):
    doc = json.loads((bundle / "manifest.json").read_bytes())
    path = bundle / ECOLOGY_FILE
    layer = json.loads(path.read_bytes())
    target = layer[group] if group == "surface_grid" else layer[group][0]
    target.update(change)
    path.write_bytes((compact(layer) + "\n").encode())
    doc["artifacts"][ECOLOGY_FILE].update(bytes=path.stat().st_size, sha256=digest(path))
    with pytest.raises(ValueError, match=error):
        check_ecology(bundle, doc, LAYERS)


def test_stale_summary_and_checksum(bundle):
    doc = json.loads((bundle / "manifest.json").read_bytes())
    doc["ecology_zones"]["water_nodes"] += 1
    with pytest.raises(ValueError, match="statistics"):
        check_ecology(bundle, doc, LAYERS)
    (bundle / ECOLOGY_FILE).write_bytes(b"{}")
    with pytest.raises(ValueError, match="mismatch"):
        load_ecology(bundle)
