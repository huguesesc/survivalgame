"""D-022 gameplay metadata, independent of the IGN/OSM archive and the editor."""
import json
import math
import os
import shutil
import subprocess
import sys
from collections import Counter

import pytest
from shapely.affinity import rotate
from shapely.geometry import Point, Polygon, box, mapping, shape

from world_compiler import OUTPUT, ROOT, compact, manifest, templates, vectors
from world_compiler.__main__ import classify_buildings
from world_compiler.fetch import digest
from world_compiler.qa import check_templates
from world_compiler.templates import TEMPLATE_FILE


def building(polygon, kind="yes", uid="way/123"):
    return dict(id=uid, kind=kind, geometry=mapping(polygon), elevation_m=135.75,
                **templates.assign(polygon, {"building": kind}, uid))


@pytest.mark.parametrize("kind,variant", [
    ("house", "village_house"), ("detached", "villa"), ("apartments", "apartment_block"),
    ("farm", "farmhouse"), ("barn", "barn"), ("greenhouse", "greenhouse"),
    ("farm_auxiliary", "outbuilding"), ("retail", "shopfront"), ("workshop", "workshop"),
    ("supermarket", "market"), ("office", "service"), ("government", "municipal"),
    ("school", "school"), ("industrial", "warehouse"), ("depot", "depot"),
    ("chapel", "church"), ("shed", "small_shed"), ("ruins", "ruin"),
    ("garage", "garage"), ("service", "utility"),
])
def test_kind_beats_size_and_name(kind, variant):
    b = building(box(0, 0, 50, 30), kind)
    b["name"] = "Pharmacie"
    row = templates.classify(b)
    assert row["variant"] == variant
    assert variant in templates.VARIANTS[row["archetype"]]
    assert row["template_id"] == row["archetype"] + "." + variant
    if variant == "ruin":
        assert row["barricade_slots"] == {"doors": [], "windows": []}
        assert row["shelter_viability"]["score"] == 0
    else:
        assert row["barricade_slots"]["doors"]


@pytest.mark.parametrize("area,ratio,variant", [
    (14.99, 1, "small_shed"), (15, 2.49, "garage"), (44, 2.5, "outbuilding"),
    (45, 2, "village_house"), (115, 1, "villa"), (149, 3, "workshop"), (150, 3, "barn"),
    (300, 2, "apartment_block"), (450, 2, "warehouse"), (450, 2.5, "depot"),
])
def test_generic_footprint_boundaries(area, ratio, variant):
    assert templates.variant_for(dict(kind="yes", template_id="", floors=1), area, ratio) == variant


def test_rotated_frame_openings_and_shelter():
    polygon = rotate(box(100, -40, 120, -25), -35)
    b = building(polygon)
    row = templates.classify(b)
    assert row["orientation_deg"] == 145
    assert (row["footprint_m2"], row["aspect_ratio"]) == (300, 1.3333)
    assert (row["estimated_floors"], row["estimated_height_m"]) == (2, 6.4)
    doors, windows = (row["barricade_slots"][k] for k in ("doors", "windows"))
    assert len(doors) == 2 and len(windows) == 6
    assert math.dist(doors[0], [-v for v in doors[1]]) < 0.001
    assert row["shelter_viability"] == dict(score=0.56, defensibility_tier="medium",
                                          solar_roof_kw_est=15, water_catchment_ok=True,
                                          generator_vent_ok=True)
    assert [p[2] for p in row["loot_node_anchors"]] == [1, 0.8, 0.6, 0.4]
    other = templates.classify(building(polygon, uid="way/123#1"))
    assert other["barricade_slots"] != row["barricade_slots"]
    assert other["template_id"] == row["template_id"]


@pytest.mark.parametrize("polygon", [
    Polygon(box(-10, -10, 10, 10).exterior, [box(-7, -7, 7, 7).exterior]),
    Polygon([(0, 0), (20, 0), (20, 4), (3, 4), (3, 20), (0, 20)]),
    box(0, 0, 0.33, 1.5),
])
def test_anchors_inside_concavity_courtyard_or_sliver(polygon):
    b = building(rotate(polygon, 26))
    row = templates.classify(b)
    assert row["loot_node_anchors"]
    for u, v, weight in row["loot_node_anchors"]:
        assert shape(b["geometry"]).contains(Point(templates.grid_xy(b, u, v)))
        assert 0 < weight <= 1


def test_pilot_contract_and_ue_axes():
    rows = templates.load_building_templates(OUTPUT)
    source = {b["id"]: b for b in vectors.read(OUTPUT)["buildings"]}
    assert len(rows) == len(source) == 2148
    assert [r["id"] for r in rows] == sorted(source)
    assert Counter(r["archetype"] for r in rows) == {
        "residential": 843, "rural_agricultural": 134, "commercial": 39,
        "civic_industrial": 27, "ruin_shed": 1105,
    }
    assert sum(len(r["loot_node_anchors"]) for r in rows) == 3004
    assert next(r for r in rows if r["id"] == "way/155491913")["variant"] == "church"
    for row in rows:
        b = source[row["id"]]
        assert row["variation_id"] == b["variation_id"]
        ue = templates.ue_placement(row)
        x, y = b["obb_xy"]
        assert ue["location_cm"] == pytest.approx((100*x, -100*y, 100*b["elevation_m"]))
        assert ue["size_cm"] == pytest.approx(tuple(100*b[k] for k in ("length_m", "width_m", "height_m")))
        assert ue["yaw_deg"] == -b["yaw_deg"]
        ids = [o["opening_id"] for o in ue["openings"]]
        assert len(ids) == len(set(ids)) and all(i > 0 for i in ids)
        angle = math.radians(ue["yaw_deg"])
        c, s = math.cos(angle), math.sin(angle)

        def world_point(u, v):
            return Point(x + (c*u - s*v)/100, y - (s*u + c*v)/100)

        polygon = shape(b["geometry"])
        for slot in ue["openings"]:
            assert slot["kind"] == ("Door" if slot["opening_id"] % 2 else "Window")
            assert polygon.exterior.distance(world_point(*slot["xy_cm"])) < 0.001
        for u, v, weight in ue["loot"]:
            assert polygon.contains(world_point(u, v))


def test_offline_cli_and_standalone_import(tmp_path):
    # A pre-enrichment manifest and buildings.json suffice. No other layers or raw cache.
    doc = json.loads((OUTPUT / "manifest.json").read_bytes())
    del doc["building_templates"], doc["artifacts"][TEMPLATE_FILE]
    (tmp_path / "manifest.json").write_text(compact(doc), encoding="utf-8")
    shutil.copy(OUTPUT / "buildings.json", tmp_path)
    for seed in ("42", "73"):
        env = dict(os.environ, PYTHONPATH=str(ROOT / "tools"), PYTHONHASHSEED=seed)
        subprocess.run([sys.executable, "-m", "world_compiler", "classify-buildings",
                        "--bundle", str(tmp_path)], env=env, cwd=tmp_path, check=True)
        for name in (TEMPLATE_FILE, "manifest.json", "buildings.json"):
            assert digest(tmp_path / name) == digest(OUTPUT / name)
    # Simulate an editor Python with no third-party geospatial packages.
    subprocess.run([sys.executable, "-S", "-c",
                    "from world_compiler.templates import load_building_templates, ue_placement; "
                    "assert len([ue_placement(r) for r in load_building_templates('.')]) == 2148"],
                   env=env, cwd=tmp_path, check=True)
    (tmp_path / "buildings.json").write_bytes(b"[]")
    with pytest.raises(ValueError, match="Artifact mismatch"):
        classify_buildings(tmp_path)
    assert digest(tmp_path / "manifest.json") == digest(OUTPUT / "manifest.json")
    assert digest(tmp_path / TEMPLATE_FILE) == digest(OUTPUT / TEMPLATE_FILE)


@pytest.mark.parametrize("change,error", [
    ({"archetype": "unknown"}, "Archetype"), ({"estimated_floors": 0}, "Dimensions"),
    ({"width_m": -1}, "Dimensions"), ({"barricade_slots": {"doors": [], "windows": []}}, "Openings"),
    ({"loot_node_anchors": [[0, 0, 1]]}, "Loot anchor"),
    ({"loot_zone": "altered"}, "Noncanonical"), ({"id": "way/0"}, "coverage"),
])
def test_qa_rejects_rehashed_corruption(tmp_path, change, error):
    b = building(Polygon(box(-10, -10, 10, 10).exterior, [box(-5, -5, 5, 5).exterior]))
    layer = vectors.template_layer([b])
    layer["buildings"][0].update(change)
    path = tmp_path / TEMPLATE_FILE
    path.write_text(compact(layer)+"\n", encoding="utf-8", newline="\n")
    meta = dict(sha256=digest(path), bytes=path.stat().st_size)
    doc = dict(artifacts={TEMPLATE_FILE: meta}, feature_counts=dict(buildings=1),
               building_templates=manifest.template_stats(layer))
    with pytest.raises(ValueError, match=error):
        check_templates(tmp_path, doc, [b])


def test_duplicate_source_id_rejected(tmp_path):
    b = building(box(0, 0, 10, 5))
    path = tmp_path / "buildings.json"
    path.write_bytes(compact([b, b]).encode())
    meta = dict(sha256=digest(path), bytes=path.stat().st_size)
    doc = dict(schema=1, artifacts={path.name: meta}, feature_counts=dict(buildings=2))
    with pytest.raises(ValueError, match="duplicate ID"):
        templates.read_buildings(tmp_path, doc)


def test_loader_rejects_unknown_schema_or_damaged_layer(tmp_path):
    for name in ("buildings.json", TEMPLATE_FILE):
        shutil.copy(OUTPUT / name, tmp_path)
    doc = json.loads((OUTPUT / "manifest.json").read_bytes())
    doc["building_templates"]["schema"] += 1
    (tmp_path / "manifest.json").write_bytes(compact(doc).encode())
    with pytest.raises(ValueError, match="schema"):
        templates.load_building_templates(tmp_path)
    shutil.copy(OUTPUT / "manifest.json", tmp_path)
    (tmp_path / TEMPLATE_FILE).write_bytes(b"{}")
    with pytest.raises(ValueError, match="Artifact mismatch"):
        templates.load_building_templates(tmp_path)


def test_stale_summary_and_missing_record(tmp_path):
    buildings = [building(box(0, 0, 8, 5)), building(box(10, 0, 12, 5), uid="way/2")]
    doc = dict(artifacts={}, feature_counts=dict(buildings=2))
    manifest.write_templates(tmp_path, doc, buildings)
    doc["building_templates"]["doors"] += 1
    with pytest.raises(ValueError, match="statistics"):
        check_templates(tmp_path, doc, buildings)
    manifest.write_templates(tmp_path, doc, buildings[:1])
    with pytest.raises(ValueError, match="coverage"):
        check_templates(tmp_path, doc, buildings)
