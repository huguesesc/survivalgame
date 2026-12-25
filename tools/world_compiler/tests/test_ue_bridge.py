"""DataTable file contract and offline publication, without an Unreal installation."""
import csv
import json
import os
import re
import shutil
import subprocess
import sys

import pytest

from world_compiler import OUTPUT, ROOT, compact
from world_compiler.ecology import load_ecology, surface_at
from world_compiler.fetch import digest
from world_compiler.qa import qa
from world_compiler.templates import load_building_templates, ue_placement
from world_compiler.ue_bridge import export_ue_datatables

TABLES = {
    "Buildings": (2148, "ZCm YawDeg LengthCm WidthCm HeightCm TemplateId VariationId Archetype Variant "
                        "Floors FootprintM2 Doors Windows LootZone LootAnchors ShelterScore DefensibilityTier "
                        "SolarRoofKw GeneratorVentOk WaterCatchmentOk"),
    "ShelterClusters": (57, "RadiusCm BuildingCount BuildingIds"),
    "WaterNodes": (20, "Kind WaterwayId SeasonalRisk ContaminationRisk"),
    "Chokepoints": (55, "Kind Vehicle RoadIds WaterwayId Branches"),
}
ECOLOGY = load_ecology(OUTPUT)
SOURCES = dict(Buildings=load_building_templates(OUTPUT), WaterNodes=ECOLOGY["water_nodes"],
               ShelterClusters=ECOLOGY["shelter_clusters"], Chokepoints=ECOLOGY["chokepoints"])


@pytest.mark.parametrize("table", TABLES)
def test_csv_contract(table):
    count, columns = TABLES[table]
    path = OUTPUT / "ue_datatables" / f"DT_Gemenos{table}.csv"
    manifest = json.loads((OUTPUT / "manifest.json").read_bytes())
    meta = manifest["artifacts"][path.relative_to(OUTPUT).as_posix()]
    assert digest(path) == meta["sha256"] and path.stat().st_size == meta["bytes"]
    assert b"\r" not in path.read_bytes()
    with path.open(encoding="utf-8", newline="") as stream:
        reader = csv.DictReader(stream, strict=True)
        assert reader.fieldnames == ("Name SourceId XCm YCm Surface " + columns).split()
        rows = list(reader)
    assert len(rows) == count == meta["rows"] == len({r["Name"].casefold() for r in rows})
    assert all(re.fullmatch("[A-Za-z][A-Za-z0-9_]*", r["Name"]) for r in rows)
    source = sorted(SOURCES[table], key=lambda r: r["id"])
    for record, row in zip(source, rows, strict=True):
        assert None not in row and None not in row.values()
        assert row["SourceId"] == record["id"]
        xy = record["obb_xy"] if table == "Buildings" else record["xy"]
        assert float(row["XCm"]) == pytest.approx(100 * xy[0], abs=1e-6)
        assert float(row["YCm"]) == pytest.approx(-100 * xy[1], abs=1e-6)
        assert row["Surface"] == surface_at(ECOLOGY, *xy)
        if table == "Buildings":
            placement = ue_placement(record)
            assert float(row["ZCm"]) == pytest.approx(placement["location_cm"][2])
            assert float(row["YawDeg"]) == placement["yaw_deg"]
            assert [float(row[k]) for k in ("LengthCm", "WidthCm", "HeightCm")] == pytest.approx(placement["size_cm"])
            assert row["TemplateId"] == record["template_id"] and row["VariationId"] == record["variation_id"]
            assert int(row["Doors"]) + int(row["Windows"]) == len(placement["openings"])
            assert int(row["LootAnchors"]) == len(placement["loot"])
            assert row["DefensibilityTier"] == record["shelter_viability"]["defensibility_tier"]
        elif table == "ShelterClusters":
            assert row["BuildingIds"].split("|") == record["building_ids"]
            assert int(row["BuildingCount"]) == len(record["building_ids"])
            assert int(row["RadiusCm"]) == record["radius_m"] * 100
        elif table == "WaterNodes":
            assert row["WaterwayId"] == record["waterway_id"]
            assert row["SeasonalRisk"] == record["seasonal_risk"]
            assert row["ContaminationRisk"] == record["contamination_risk"]
        else:
            assert row["RoadIds"].split("|") == record["road_ids"]
            assert row["Vehicle"] == str(record["vehicle"])
            assert int(row["Branches"]) == record.get("branches", 0)
            assert row["WaterwayId"] == record.get("waterway_id", "")


@pytest.fixture
def bundle(tmp_path):
    return shutil.copytree(OUTPUT, tmp_path / "bundle")


def hashes(bundle):
    return {p.relative_to(bundle): digest(p) for p in bundle.rglob("*") if p.is_file()}


def test_upgrade_and_reexport_in_fresh_processes(bundle):
    manifest = bundle / "manifest.json"
    doc = json.loads(manifest.read_bytes())
    for path in (bundle / "ue_datatables").iterdir():
        del doc["artifacts"][path.relative_to(bundle).as_posix()]
    shutil.rmtree(bundle / "ue_datatables")
    manifest.write_bytes(compact(doc).encode())
    for seed in ("42", "73"):
        env = dict(os.environ, PYTHONPATH=str(ROOT / "tools"), PYTHONHASHSEED=seed)
        subprocess.run([sys.executable, "-m", "world_compiler", "export-ue-datatables", "--bundle", str(bundle)],
                       env=env, cwd=bundle, check=True)
        assert hashes(bundle) == hashes(OUTPUT)


@pytest.mark.parametrize("name", ["building_templates.json", "ecology_zones.json", "buildings.json"])
def test_bad_input_checksum_leaves_outputs_unchanged(bundle, name):
    (bundle / name).write_bytes(b"{}")
    before = hashes(bundle)
    with pytest.raises(ValueError, match="mismatch"):
        export_ue_datatables(bundle)
    assert hashes(bundle) == before


def test_rehashed_cluster_with_missing_building_is_rejected(bundle):
    path = bundle / "ecology_zones.json"
    data = json.loads(path.read_bytes())
    data["shelter_clusters"][0]["building_ids"][0] = "way/9999999999"
    path.write_bytes((compact(data) + "\n").encode())
    manifest = bundle / "manifest.json"
    doc = json.loads(manifest.read_bytes())
    doc["artifacts"][path.name].update(bytes=path.stat().st_size, sha256=digest(path))
    manifest.write_bytes(compact(doc).encode())
    before = hashes(bundle)
    with pytest.raises(ValueError, match="Shelter cluster"):
        export_ue_datatables(bundle)
    assert hashes(bundle) == before


def test_qa_rejects_rehashed_table(bundle):
    path = bundle / "ue_datatables/DT_GemenosWaterNodes.csv"
    path.write_bytes(path.read_bytes().replace(b"spring", b"stream"))
    manifest = bundle / "manifest.json"
    doc = json.loads(manifest.read_bytes())
    doc["artifacts"][path.relative_to(bundle).as_posix()]["sha256"] = digest(path)
    manifest.write_bytes(compact(doc).encode())
    with pytest.raises(ValueError, match="Noncanonical DataTable"):
        qa(bundle)


def test_reject_unexpected_output(bundle):
    (bundle / "ue_datatables/other.csv").write_bytes(b"keep")
    before = hashes(bundle)
    with pytest.raises(ValueError, match="Unexpected DataTable"):
        export_ue_datatables(bundle)
    assert hashes(bundle) == before


@pytest.mark.parametrize("section,field,value", [
    ("transforms", "ue", "east,north,elevation"),
    ("ecology_zones", "shelter_clusters", 56),
    ("building_templates", "count", 2147),
])
def test_stale_manifest_is_rejected(bundle, section, field, value):
    path = bundle / "manifest.json"
    doc = json.loads(path.read_bytes())
    doc[section][field] = value
    path.write_bytes(compact(doc).encode())
    before = hashes(bundle)
    with pytest.raises(ValueError, match="transforms|summary|coverage"):
        export_ue_datatables(bundle)
    assert hashes(bundle) == before
