"""Synthetic sidecars exercise the same entry point and editor calls as the pilot."""
import csv
import io
import json
import re
from types import SimpleNamespace

import pytest

from ue_importer import datatables as dt
from .test_import_gemenos_pilot import ROOT, MockUnreal, TargetPoint, bundle, gp, rehash


class DataTable:
    def __init__(self, path, struct):
        self.path, self.struct = path, struct
        self.text, self.tags, self.saves = "", {}, 0


class Factory:
    def set_editor_property(self, key, value):
        assert key == "struct"
        self.struct = value


class TableEditor(MockUnreal):
    DataTable, DataTableFactory = DataTable, Factory

    def __init__(self):
        super().__init__()
        self.assets = {}
        self.fail_fill = self.fail_save = self.missing_row = None
        self.EditorAssetLibrary = SimpleNamespace(
            does_asset_exist=self.assets.__contains__,
            load_asset=lambda p: f"mesh:{p}" if p == gp.CUBE_MESH else self.assets[p],
            save_loaded_asset=self.save,
            delete_loaded_asset=lambda t: self.assets.pop(t.path) is t,
            set_metadata_tag=lambda t, k, v: t.tags.update({k: v}),
            get_metadata_tag=lambda t, k: t.tags.get(k, ""))
        self.AssetToolsHelpers = SimpleNamespace(get_asset_tools=lambda: self)
        self.DataTableFunctionLibrary = SimpleNamespace(
            fill_data_table_from_csv_string=self.fill, get_data_table_row_names=self.names,
            export_data_table_to_csv_string=lambda t: t.text, get_data_table_row_struct=lambda t: t.struct)

    def load_object(self, outer, path):
        assert outer is None and path.startswith("/Script/SurvivalGame.Gemenos")
        return path

    def create_asset(self, name, folder, cls, factory):
        path = f"{folder}/{name}"
        assert path not in self.assets and cls is DataTable
        self.assets[path] = cls(path, factory.struct)
        return self.assets[path]

    def fill(self, table, text, struct):
        assert table.struct == struct
        table.text = text
        if table.path == self.fail_fill:
            self.fail_fill = None
            return False
        return True

    def names(self, table):
        if table.path == self.missing_row:
            return []
        return [r["Name"] for r in csv.DictReader(io.StringIO(table.text))]

    def save(self, table, only_dirty):
        assert only_dirty is False
        if table.path == self.fail_save:
            self.fail_save = None
            return False
        table.saves += 1
        return True


def asset(kind):
    return f"{dt.ASSETS}/DT_Gemenos{kind}"


def write_json(path, data):
    path.write_text(json.dumps(data), encoding="utf-8")


@pytest.fixture
def extended(bundle):
    b = json.loads((bundle / "buildings.json").read_bytes())[0]
    template = dict(id=b["id"], template_id="commercial.shopfront", archetype="commercial",
                    variant="shopfront", loot_zone="shop", shelter_viability={"score": 0.4})
    write_json(bundle / "building_templates.json", dict(schema=1, buildings=[template]))
    write_json(bundle / "ecology.json", dict(
        schema=1, shelter_clusters=[dict(id="s", xy=[1, 2], radius_m=3, building_ids=[b["id"]])],
        water_nodes=[dict(id="w", xy=[5, 6], kind="spring", waterway_id="way/3")],
        chokepoints=[dict(id="c", xy=[1200, 20], vehicle=True, kind="road_cut", road_ids=["a", "b"])]))
    x, y = b["obb_xy"]
    data = {
        "Buildings": ["B", b["id"], x*100, -y*100, "urban_paved", b["elevation_m"]*100,
                      -b["yaw_deg"], b["length_m"]*100, b["width_m"]*100, b["height_m"]*100,
                      template["template_id"], b["variation_id"], "commercial", "shopfront",
                      1, 500, 2, 6, "shop", 1, .4, "low", 25, True, False],
        "ShelterClusters": ["S", "s", 100, -200, "forest_floor", 300, 1, b["id"]],
        "WaterNodes": ["W", "w", 500, -600, "stream_bank", "spring", "way/3", "moderate", "low"],
        "Chokepoints": ["C", "c", 120000, -2000, "asphalt", "road_cut", True, "a|b", "", 2],
    }
    (bundle / "ue_datatables").mkdir(exist_ok=True)
    for kind, row in data.items():
        with (bundle / dt.PATHS[kind]).open("w", encoding="utf-8-sig", newline="") as f:
            csv.writer(f).writerows([dt.COLUMNS[kind], row])
    if (bundle / "ecology_zones.json").exists():
        (bundle / "ecology_zones.json").unlink()
    manifest = json.loads((bundle / "manifest.json").read_text(encoding="utf-8"))
    for rel in ["building_templates.json", "ecology.json", "ecology_zones.json", *dt.PATHS.values()]:
        manifest["artifacts"].pop(rel, None)
    for key in ["building_templates", "ecology", "ecology_zones", "ue_datatables"]:
        manifest.pop(key, None)
    (bundle / "manifest.json").write_text(json.dumps(manifest), encoding="utf-8")
    return bundle


def test_cpp_and_python_schemas():
    header = (ROOT / "unreal/Source/SurvivalGame/Public/GemenosRows.h").read_text(encoding="utf-8")
    parser = (ROOT / "core/survival_core/src/pilot_table.cpp").read_text(encoding="utf-8")
    for kind, columns in dt.COLUMNS.items():
        body = header.split(f"FGemenos{kind[:-1]}Row : public FTableRowBase", 1)[1].split("};", 1)[0]
        props = re.findall(r"UPROPERTY\([^)]+\)\s+(\w+) (\w+)", body)
        assert props == [(dt.column_type(key), key) for key in columns[1:]]
        assert f'case PilotTable::{kind}:\n        return "{",".join(columns)}";' in parser


def test_import_and_reimport(extended):
    ue = TableEditor()
    summary = gp.import_gemenos_pilot(bundle=extended, unreal_mod=ue)
    assert summary["datatables"] == dict.fromkeys(dt.COLUMNS, 1)
    assert summary["ecology"] == 3
    building = ue.by_role("building")[0]
    assert building.tag("template_id") == "commercial.shopfront"
    assert building.tag("footprint_template_id") != building.tag("template_id")
    assert building.tag("archetype") == "commercial" and building.tag("table_row") == "B"
    assert building.tag("surface") == "urban_paved" and building.tag("loot_zone") == "shop"
    for role, xy in [("shelter_cluster", (100, -200)), ("water_node", (500, -600)),
                     ("chokepoint", (120000, -2000))]:
        marker, = ue.by_role(role)
        assert isinstance(marker, TargetPoint) and marker.location[:2] == xy and marker.location[2] > 0
        assert marker.tag("table_row") == role[0].upper()
    assets = ue.assets.copy()
    for kind in dt.COLUMNS:
        table = assets[asset(kind)]
        assert table.struct == f"/Script/SurvivalGame.Gemenos{kind[:-1]}Row"
        assert table.saves == 1 and len(ue.names(table)) == 1
    with pytest.raises(gp.PilotImportError, match="replace_existing"):
        gp.import_gemenos_pilot(bundle=extended, unreal_mod=ue)
    updated = gp.import_gemenos_pilot("core", extended, True, ue)
    assert updated["replaced"] == summary["spawned"] and len(ue.level) == updated["spawned"]
    assert updated["ecology"] == 2 and not ue.by_role("chokepoint")
    assert ue.assets == assets and all(t.saves == 2 for t in assets.values())


@pytest.mark.parametrize("csv_only", [True, False])
def test_independent_optional_inputs(extended, csv_only):
    if csv_only:
        (extended / "ecology.json").unlink()
        (extended / "building_templates.json").unlink()
    else:
        (extended / "ecology.json").rename(extended / "ecology_zones.json")
        for path in dt.PATHS.values():
            (extended / path).unlink()
    ue = TableEditor()
    result = gp.import_gemenos_pilot(bundle=extended, unreal_mod=ue)
    assert result["ecology"] == 3 and bool(ue.assets) == csv_only
    assert ue.by_role("building")[0].tag("variant") == "shopfront"
    assert ue.by_role("water_node")[0].location[:2] == (500, -600)


@pytest.mark.parametrize("old,new", [
    ("XCm,YCm", "YCm,XCm"), ("True", "Yes"), ("120000", "nan"), ("120000", "120001"),
    (",,2", ",,2.2"), (",,2", ",,2147483648"), (",,2", ",2"), ("C,c,", "None,c,"),
    ("C,c,", "C,c,0,0,x,x,True,z,,1\nc,d,"),
])
def test_bad_csv_precedes_any_mutation(extended, old, new):
    path = extended / dt.PATHS["Chokepoints"]
    path.write_text(path.read_text(encoding="utf-8").replace(old, new), encoding="utf-8")
    ue = TableEditor()
    with pytest.raises(gp.PilotImportError):
        gp.import_gemenos_pilot(bundle=extended, unreal_mod=ue)
    assert not ue.assets and not ue.spawn_calls


@pytest.mark.parametrize("name,data", [
    ("building_templates.json", {"schema": 2, "buildings": []}),
    ("building_templates.json", {"schema": 1, "buildings": [{"id": "unknown"}]}),
    ("ecology.json", {"schema": 1, "water_nodes": [{"id": "w", "xy": [0, None]}]}),
    ("ecology.json", {"schema": 1, "water_nodes": [{"id": "w"}, {"id": "w"}]}),
    ("ecology.json", {"schema": 1, "chokepoints": {}}),
])
def test_bad_sidecar(extended, name, data):
    write_json(extended / name, data)
    with pytest.raises(gp.PilotImportError):
        gp.plan_import(extended)


def test_nested_manifest_integrity(extended):
    manifest = extended / "manifest.json"
    doc = json.loads(manifest.read_bytes())
    name = dt.PATHS["WaterNodes"]
    doc["artifacts"][name] = {"rows": 1}
    write_json(manifest, doc)
    rehash(extended, name)
    gp.plan_import(extended)
    path = extended / name
    path.write_bytes(path.read_bytes().replace(b"low", b"mid"))
    with pytest.raises(gp.PilotImportError, match="SHA-256"):
        gp.plan_import(extended)
    doc["artifacts"][name]["rows"] = 2
    write_json(manifest, doc)
    rehash(extended, name)
    with pytest.raises(gp.PilotImportError, match="row count"):
        gp.plan_import(extended)


@pytest.mark.parametrize("failure", ["fail_fill", "fail_save", "missing_row"])
def test_asset_rollback(extended, failure):
    ue = TableEditor()
    plan = gp.plan_import(extended, "core")
    setattr(ue, failure, asset("Chokepoints"))
    with pytest.raises(gp.PilotImportError):
        gp.apply_plan(plan, ue)
    assert not ue.level and not ue.assets
    setattr(ue, failure, None)
    gp.apply_plan(plan, ue)
    actors, tables = list(ue.level), {key: t.text for key, t in ue.assets.items()}
    plan["tables"]["Buildings"]["text"] = tables[asset("Buildings")].replace("urban_paved", "asphalt")
    setattr(ue, failure, asset("WaterNodes"))
    with pytest.raises(gp.PilotImportError):
        gp.apply_plan(plan, ue, replace_existing=True)
    assert actors == ue.level and tables == {key: t.text for key, t in ue.assets.items()}


def test_existing_user_asset_protected(extended):
    ue = TableEditor()
    path = asset("WaterNodes")
    ue.assets[path] = object()
    with pytest.raises(gp.PilotImportError, match="unrelated"):
        gp.import_gemenos_pilot("core", extended, True, ue)
    assert list(ue.assets) == [path] and not ue.level


@pytest.mark.parametrize("field,value", [("VariationId", "other"), ("ZCm", 0), ("TemplateId", "residential.villa"),
                                         ("ShelterScore", .1), ("WidthCm", "NaN")])
def test_building_bindings_are_checked(extended, field, value):
    path = extended / dt.PATHS["Buildings"]
    columns, row = list(csv.reader(io.StringIO(path.read_text(encoding="utf-8-sig"))))
    row[columns.index(field)] = value
    with path.open("w", encoding="utf-8", newline="") as f:
        csv.writer(f).writerows([columns, row])
    with pytest.raises(gp.PilotImportError):
        gp.plan_import(extended)


def test_ambiguous_ecology_rejected(extended):
    (extended / "ecology_zones.json").write_bytes((extended / "ecology.json").read_bytes())
    with pytest.raises(gp.PilotImportError, match="Ambiguous"):
        gp.plan_import(extended)


def test_csv_subset_and_unsafe_paths(extended):
    for key in ("WaterNodes", "Buildings", "Chokepoints"):
        (extended / dt.PATHS[key]).unlink()
    editor = TableEditor()
    result = gp.import_gemenos_pilot("core", extended, unreal_mod=editor)
    assert result["datatables"] == {"ShelterClusters": 1} and result["ecology"] == 2
    manifest = extended / "manifest.json"
    doc = json.loads(manifest.read_bytes())
    doc["artifacts"]["ue_datatables/../buildings.json"] = doc["artifacts"]["buildings.json"]
    write_json(manifest, doc)
    with pytest.raises(gp.PilotImportError, match="plain file"):
        gp.plan_import(extended)
