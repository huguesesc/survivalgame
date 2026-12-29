"""Package 22 BD TOPO / Overture conflation: rules, committed output and determinism."""
import hashlib
import json
import os
import shutil
from pathlib import Path

import pytest
from shapely.geometry import box
import shapely

from world_compiler import buildings_3d as b3
from world_compiler.buildings_3d import OUTPUT_FILE, best_match, heuristic_rise, heuristic_roof

BUNDLE = Path(__file__).resolve().parents[3] / "data" / "gemenos_pilot"
SOURCES = Path(os.environ.get("GEMENOS_BUILDINGS_SOURCES", "/workspace/data-cache/gemenos_buildings"))
PINNED_SHA256 = "38272b784b58442ae7985f2aec310430144e619b62c6bb8d8c8ee5215eaf1254"


def template(variant="villa", aspect=1.2):
    return dict(variant=variant, aspect_ratio=aspect)


def test_match_prefers_largest_intersection_and_reports_coverage():
    import shapely
    rows = [("B", box(5, 0, 10, 10), {}), ("A", box(0, 0, 6, 10), {})]
    tree = shapely.STRtree([r[1] for r in rows])
    m = best_match(box(0, 0, 10, 10), tree, rows)
    assert m["id"] == "A" and m["coverage"] == pytest.approx(0.6)
    assert best_match(box(50, 50, 60, 60), tree, rows) is None


def test_match_ties_break_on_source_id():
    import shapely
    rows = [("B", box(0, 0, 10, 10), {}), ("A", box(0, 0, 10, 10), {})]
    tree = shapely.STRtree([r[1] for r in rows])
    assert best_match(box(0, 0, 10, 10), tree, rows)["id"] == "A"


EXPECTED_ROOFS = [
    ("church", 1.0, 2.0, False, "gabled"),
    ("villa", 1.2, 0.2, False, "flat"),
    ("small_shed", 1.2, 1.5, True, "skillion"),
    ("garage", 1.2, None, True, "skillion"),
    ("barn", 2.0, 1.5, False, "gabled"),
    ("villa", 1.2, 1.5, False, "hipped"),
    ("village_house", 1.2, None, False, "hipped"),
]


def test_roof_heuristic_rules():
    for variant, aspect, rise, light, expected in EXPECTED_ROOFS:
        assert heuristic_roof(template(variant, aspect), rise, light) == expected


def test_heuristic_rise_bounds():
    assert heuristic_rise("flat", 8, 5) == 0
    assert 0.4 <= heuristic_rise("skillion", 3, 2.5) <= 1.0
    assert heuristic_rise("gabled", 2, 3) == pytest.approx(0.8)
    assert heuristic_rise("hipped", 40, 12) == pytest.approx(4.0)


def test_overture_roof_mapping():
    assert b3._roof_from_overture({"roof_shape": "Gabled"}) == "gabled"
    assert b3._roof_from_overture({"roof_shape": "shed"}) == "skillion"
    assert b3._roof_from_overture({}) is None
    assert b3._roof_from_overture(None) is None


# ------------------------------------------------------------- committed bundle


def load():
    return json.loads((BUNDLE / OUTPUT_FILE).read_bytes())


def test_committed_output_matches_manifest_and_pinned_digest():
    raw = (BUNDLE / OUTPUT_FILE).read_bytes()
    manifest = json.loads((BUNDLE / "manifest.json").read_bytes())
    meta = manifest["artifacts"][OUTPUT_FILE]
    assert meta["sha256"] == hashlib.sha256(raw).hexdigest() == PINNED_SHA256
    assert meta["bytes"] == len(raw)
    assert {"IGN-BDTOPO", "OVERTURE"} <= manifest["credits"].keys()
    assert "Licence Ouverte" in manifest["credits"]["IGN-BDTOPO"]["attribution"]
    assert "ODbL" in manifest["credits"]["OVERTURE"]["attribution"]


def test_rows_join_templates_and_are_consistent():
    doc = load()
    buildings = {b["id"]: b for b in json.loads((BUNDLE / "buildings.json").read_bytes())}
    templates = {t["id"]: t for t in json.loads((BUNDLE / "building_templates.json").read_bytes())["buildings"]}
    rows = doc["buildings"]
    assert [r["id"] for r in rows] == sorted(buildings) and len(rows) == 2148
    for r in rows:
        assert r["template_id"] == templates[r["id"]]["template_id"]
        assert r["base_z_m"] < r["ground_min_z_m"] <= r["ground_max_z_m"] < r["eave_z_m"] <= r["ridge_z_m"]
        assert r["eave_z_m"] >= r["ground_max_z_m"] + 2.2 - 1e-6
        assert r["roof_type"] in {"flat", "gabled", "hipped", "skillion", "pyramidal"}
        if r["roof_type"] == "flat":
            assert r["ridge_z_m"] == r["eave_z_m"]
        assert r["floors"] >= 1
        assert r["sources"]["height"] in {"bdtopo_hauteur", "overture_height", "d022_estimate"}
    assert doc["stats"] == dict(b3.summarize(rows), overture_building_parts_in_aoi=0)
    assert doc["status"] == "R"


def test_source_counts():
    s = load()["stats"]
    assert s["height_sources"] == {"bdtopo_hauteur": 1882, "d022_estimate": 260, "overture_height": 6}
    assert s["roof_type_sources"] == {"heuristic": 2147, "overture_roof_shape": 1}
    assert s["bdtopo_matched"] == 1890 and s["overture_matched"] == 2143


def test_bundle_stays_within_review_budget():
    files = [p for p in BUNDLE.rglob("*") if p.is_file()]
    assert sum(p.stat().st_size for p in files) < 15_000_000


needs_sources = pytest.mark.skipif(not (SOURCES / b3.BDTOPO_FILE).exists(),
                                  reason="cached BD TOPO / Overture extracts not present")


@needs_sources
def test_rebuild_is_byte_identical_to_committed_output():
    layer = b3.build_layer(BUNDLE, SOURCES)
    assert hashlib.sha256(b3.encode(layer)).hexdigest() == PINNED_SHA256
    again = b3.build_layer(BUNDLE, SOURCES)
    assert b3.encode(again) == b3.encode(layer)


@needs_sources
def test_rebuild_is_independent_of_source_directory_copy(tmp_path):
    copy = tmp_path / "sources"
    shutil.copytree(SOURCES, copy)
    assert hashlib.sha256(b3.encode(b3.build_layer(BUNDLE, copy))).hexdigest() == PINNED_SHA256
