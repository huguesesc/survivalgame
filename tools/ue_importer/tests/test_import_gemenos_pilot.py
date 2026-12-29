"""Package 17 importer checks against the real data/gemenos_pilot bundle with a mock `unreal` module."""
import hashlib
import importlib.util
import json
import math
import shutil
from pathlib import Path
from types import SimpleNamespace

import numpy as np
import pytest
from PIL import Image

ROOT = Path(__file__).resolve().parents[3]
SPEC = importlib.util.spec_from_file_location(
    "import_gemenos_pilot", ROOT / "unreal/Content/Python/import_gemenos_pilot.py")
gp = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(gp)

BUNDLE = ROOT / "data/gemenos_pilot"
MANIFEST = json.loads((BUNDLE / "manifest.json").read_text(encoding="utf-8"))
COUNTS = MANIFEST["feature_counts"]
LANDMARKS = {f["properties"]["id"]: f["properties"]
             for f in json.loads((BUNDLE / "landmarks.geojson").read_text(encoding="utf-8"))["features"]}


# ---------------------------------------------------------------- mock unreal

class Vector(tuple):
    def __new__(cls, x=0.0, y=0.0, z=0.0):
        return super().__new__(cls, (float(x), float(y), float(z)))


class Rotator(SimpleNamespace):
    def __init__(self, roll=0.0, pitch=0.0, yaw=0.0):
        super().__init__(roll=roll, pitch=pitch, yaw=yaw)


class Name(str):
    pass


class Actor:
    def __init__(self, location, rotation):
        self.location, self.rotation, self.scale = location, rotation, Vector(1, 1, 1)
        self.label, self.folder, self.props, self.components = "", "", {"tags": []}, []

    def set_actor_label(self, label): self.label = label
    def get_actor_label(self): return self.label
    def set_actor_scale3d(self, scale): self.scale = scale
    def set_folder_path(self, path): self.folder = path
    def set_editor_property(self, name, value): self.props[name] = value
    def get_editor_property(self, name): return self.props[name]

    def tag(self, key):
        return next(str(t).split("=", 1)[1] for t in self.props["tags"] if str(t).startswith(key + "="))


class StaticMeshActor(Actor):
    def __init__(self, *args):
        super().__init__(*args)
        self.static_mesh_component = SimpleNamespace(mesh=None)
        self.static_mesh_component.set_static_mesh = lambda m: setattr(self.static_mesh_component, "mesh", m)


class TargetPoint(Actor): pass
class Note(Actor): pass
class Landscape(Actor): pass


class SplineComponent:
    def __init__(self):
        self.points = None

    def set_spline_points(self, points, space, update):
        assert space == "WORLD" and update is True
        self.points = list(points)


class MockUnreal:
    """Just the UE 5.5 Python surface the importer uses, with a level and failure injection."""
    Vector, Rotator, Name = Vector, Rotator, Name
    Actor, StaticMeshActor, TargetPoint, Note, Landscape = Actor, StaticMeshActor, TargetPoint, Note, Landscape
    SplineComponent = SplineComponent
    SplineCoordinateSpace = SimpleNamespace(WORLD="WORLD")
    EditorActorSubsystem, SubobjectDataSubsystem = object(), object()
    AddNewSubobjectParams = SimpleNamespace

    class _DataTable:
        def __init__(self, path, struct):
            self.path, self.struct, self.text, self.tags = path, struct, "", {}

    class _DataTableFactory:
        def set_editor_property(self, key, value):
            setattr(self, key, value)

    DataTable, DataTableFactory = _DataTable, _DataTableFactory

    def __init__(self, fail_on_spawn=None):
        self.level, self.logs, self.spawn_calls, self.fail_on_spawn = [], [], 0, fail_on_spawn
        self._dt_assets = {}
        self.AssetToolsHelpers = SimpleNamespace(get_asset_tools=lambda: self)
        self.DataTableFunctionLibrary = SimpleNamespace(
            fill_data_table_from_csv_string=self._dt_fill,
            get_data_table_row_names=self._dt_names,
            export_data_table_to_csv_string=lambda t: t.text,
            get_data_table_row_struct=lambda t: t.struct,
        )
        self.EditorAssetLibrary = SimpleNamespace(
            does_asset_exist=self._dt_assets.__contains__,
            load_asset=lambda path: self._dt_assets[path] if path in self._dt_assets else f"mesh:{path}",
            save_loaded_asset=lambda t, only_dirty=False: True,
            delete_loaded_asset=lambda t: self._dt_assets.pop(t.path, None) is t,
            set_metadata_tag=lambda t, k, v: t.tags.update({k: v}),
            get_metadata_tag=lambda t, k: t.tags.get(k, ""),
        )
        self.SubobjectDataBlueprintFunctionLibrary = SimpleNamespace(get_data=lambda h: h, get_object=lambda d: d)
        self._actors = SimpleNamespace(get_all_level_actors=lambda: list(self.level),
                                       spawn_actor_from_class=self._spawn, destroy_actor=self.level.remove)
        self._subobjects = SimpleNamespace(k2_gather_subobject_data_for_instance=lambda a: [a],
                                           add_new_subobject=self._add_subobject)

    def get_editor_subsystem(self, cls):
        assert cls is self.EditorActorSubsystem
        return self._actors

    def get_engine_subsystem(self, cls):
        assert cls is self.SubobjectDataSubsystem
        return self._subobjects

    def _spawn(self, cls, location, rotation):
        self.spawn_calls += 1
        if self.spawn_calls == self.fail_on_spawn:
            raise RuntimeError("injected editor failure")
        actor = cls(location, rotation)
        self.level.append(actor)
        return actor

    def _add_subobject(self, params):
        comp = params.new_class()
        params.parent_handle.components.append(comp)
        return comp, ""

    def load_object(self, outer, path): return path
    def create_asset(self, name, folder, cls, factory):
        path = f"{folder}/{name}"
        self._dt_assets[path] = cls(path, factory.struct)
        return self._dt_assets[path]
    def _dt_fill(self, table, text, struct):
        table.text = text
        return True
    def _dt_names(self, table):
        import csv as _csv, io as _io
        return [r["Name"] for r in _csv.DictReader(_io.StringIO(table.text))]

    def log(self, msg): self.logs.append(msg)
    def log_warning(self, msg): self.logs.append("WARN " + msg)

    def by_role(self, role):
        return [a for a in self.level if f"{gp.TAG}:{role}" in a.props["tags"]]


# ---------------------------------------------------------------- helpers

@pytest.fixture
def bundle(tmp_path):
    return Path(shutil.copytree(BUNDLE, tmp_path / "gemenos_pilot"))


def rehash(bundle, name):
    doc = json.loads((bundle / "manifest.json").read_text(encoding="utf-8"))
    data = (bundle / name).read_bytes()
    doc["artifacts"][name].update(bytes=len(data), sha256=hashlib.sha256(data).hexdigest())
    (bundle / "manifest.json").write_text(json.dumps(doc))


def ue_close(actual, expected, tol=1e-6):
    return all(math.isclose(a, e, abs_tol=tol) for a, e in zip(actual, expected))


@pytest.fixture(scope="module")
def surround():
    ue = MockUnreal()
    summary = gp.import_gemenos_pilot(unreal_mod=ue)
    return ue, summary


# ---------------------------------------------------------------- manifest and integrity

def test_manifest_validates_every_artifact():
    doc = gp.load_manifest(BUNDLE)
    assert len(doc["artifacts"]) == 22 and doc["schema"] == 1  # 21 plus buildings_3d.json (Package 22)


@pytest.mark.parametrize("damage,message", [
    (lambda p: p.write_bytes(p.read_bytes()[:-1] + bytes([p.read_bytes()[-1] ^ 1])), "SHA-256 mismatch"),
    (lambda p: p.unlink(), "Missing artifact"),
    (lambda p: p.write_bytes(p.read_bytes() + b" "), "Byte size mismatch"),
])
@pytest.mark.parametrize("name", ["buildings.json", "surround_height.png", "waterways.json"])
def test_damaged_artifact_rejected_before_mutation(bundle, damage, message, name):
    damage(bundle / name)
    ue = MockUnreal()
    with pytest.raises(gp.PilotImportError, match=f"{message} for {name}|{message}: {name}"):
        gp.import_gemenos_pilot(bundle=bundle, unreal_mod=ue)
    assert ue.spawn_calls == 0 and ue.level == []


def test_artifact_path_traversal_rejected(bundle):
    doc = json.loads((bundle / "manifest.json").read_text(encoding="utf-8"))
    doc["artifacts"]["../manifest.json"] = doc["artifacts"]["map.png"]
    (bundle / "manifest.json").write_text(json.dumps(doc))
    with pytest.raises(gp.PilotImportError, match="plain file name"):
        gp.load_manifest(bundle)


# ---------------------------------------------------------------- transforms

def test_left_handed_cm_transform_and_yaw():
    assert gp.to_ue(12.5, -3.25, 150.0) == (1250.0, 325.0, 15000.0)
    assert gp.ue_yaw(0) == 0 and gp.ue_yaw(90) == -90 and gp.ue_yaw(179.5) == -179.5
    assert gp.ue_yaw(151.63702) == pytest.approx(-151.63702)
    for theta in (0.0, 30.0, 90.0, 151.63702, 179.9):
        # Grid direction rotated CCW by theta must equal UE +X rotated by the UE yaw (X towards +Y).
        x, y, _ = gp.to_ue(math.cos(math.radians(theta)), math.sin(math.radians(theta)))
        psi = math.radians(gp.ue_yaw(theta))
        assert (x/100, y/100) == pytest.approx((math.cos(psi), math.sin(psi)))


def test_local_frame_matches_manifest_origin():
    ox, oy = MANIFEST["transforms"]["subtract_origin_m"]
    for m in LANDMARKS.values():
        assert m["epsg2154"] == pytest.approx([m["xy"][0] + ox, m["xy"][1] + oy], abs=2e-3)
    assert gp.aoi_bounds(MANIFEST, "surround") == (-2000, -2000, 2000, 2000)
    assert gp.aoi_bounds(MANIFEST, "core") == (-1000, -1000, 1000, 1000)
    with pytest.raises(gp.PilotImportError, match="Unknown AOI"):
        gp.aoi_bounds(MANIFEST, "world")


@pytest.mark.parametrize("aoi,half", [("surround", 2000), ("core", 1000)])
def test_landscape_scale_and_origin(aoi, half):
    spec = gp.landscape_spec(MANIFEST, aoi)
    el = MANIFEST["elevation"]
    sx, sy, sz = spec["scale"]
    assert spec["heightmap"] == f"{aoi}_height.png" and spec["resolution"] == 1009
    assert sx == sy == pytest.approx(el[aoi]["xy_scale_cm"]) and sx*1008 == pytest.approx(200*half)
    assert spec["location"][:2] == (-100*half, -100*half)  # NW vertex: E=-half, N=+half
    assert sz == pytest.approx(el["z_scale"]) == pytest.approx((el["max_m"]-el["min_m"])*100/512*65536/65535)
    z = lambda code: spec["location"][2] + (code - 32768)/128*sz  # noqa: E731  UE 512 cm = 100% rule
    assert z(0) == pytest.approx(100*el["min_m"]) and z(65535) == pytest.approx(100*el["max_m"])
    assert gp.check_heightmap(BUNDLE / spec["heightmap"], 1009)["bit_depth"] == 16


def test_tampered_manifest_scale_rejected():
    doc = json.loads(json.dumps(MANIFEST))
    doc["elevation"]["z_scale"] *= 1.01
    with pytest.raises(gp.PilotImportError, match="z_scale"):
        gp.landscape_spec(doc, "surround")


@pytest.mark.parametrize("mode,size,message", [("L", 1009, "16-bit grayscale"), ("I;16", 513, "expected 1009x1009"),
                                               ("RGB", 1009, "16-bit grayscale")])
def test_invalid_heightmap_rejected(bundle, mode, size, message):
    Image.new(mode, (size, size)).save(bundle / "surround_height.png")
    rehash(bundle, "surround_height.png")
    ue = MockUnreal()
    with pytest.raises(gp.PilotImportError, match=message):
        gp.import_gemenos_pilot(bundle=bundle, unreal_mod=ue)
    assert ue.level == []
    gp.plan_import(bundle, "core")  # the other AOI is untouched


@pytest.mark.parametrize("aoi,tol", [("surround", 2.5), ("core", 1.5)])
def test_heightfield_orientation_matches_landmark_elevations(aoi, tol):
    spec = gp.landscape_spec(MANIFEST, aoi)
    bounds = gp.aoi_bounds(MANIFEST, aoi)
    sha = MANIFEST["artifacts"][spec["heightmap"]]["sha256"]
    field = gp.Heightfield(gp._decode_png16(str(BUNDLE / spec["heightmap"]), sha), spec, bounds)
    with Image.open(BUNDLE / spec["heightmap"]) as im:
        assert np.asarray(im).ravel().tolist() == field.codes.tolist()
    for m in LANDMARKS.values():
        if gp.inside(m["xy"], bounds):
            assert field.sample(*m["xy"]) == pytest.approx(m["elevation_m"], abs=tol), m["name"]


def test_clip_polyline():
    box = (-1, -1, 1, 1)
    assert gp.clip_polyline([(-2, 0), (2, 0)], box) == [[(-1, 0), (1, 0)]]
    pieces = gp.clip_polyline([(0, 0), (0, 3), (0.5, 3), (0.5, -3), (0.6, -3)], box)
    assert pieces == [[(0, 0), (0, 1)], [(0.5, 1), (0.5, -1)]]
    assert gp.clip_polyline([(2, 2), (3, 3)], box) == []
    assert gp.clip_polyline([(0, 0), (0.5, 0), (0.5, 0.5)], box) == [[(0, 0), (0.5, 0), (0.5, 0.5)]]


# ---------------------------------------------------------------- full imports

def test_surround_import_counts(surround):
    ue, summary = surround
    assert summary["aoi"] == "surround" and summary["replaced"] == 0
    assert summary["buildings"] == COUNTS["buildings"]
    assert summary["roads"] == COUNTS["roads_trails"]
    assert summary["landmarks"] == COUNTS["landmarks"]
    assert summary["spawned"] == (2 + COUNTS["buildings"] + COUNTS["roads_trails"]
                                  + COUNTS["landmarks"] + summary.get("ecology", 0))
    assert summary["datatables"]["Buildings"] == COUNTS["buildings"]
    assert len(ue.level) == summary["spawned"]
    assert all(gp.TAG in a.props["tags"] and "aoi=surround" in a.props["tags"] for a in ue.level)
    assert [a.label for a in ue.by_role("marker")] == [gp.MARKER_LABEL]
    (land,) = ue.by_role("landscape")
    assert isinstance(land, Landscape) and land.location == (-200000, -200000, MANIFEST["elevation"]["actor_z_cm"])
    assert land.tag("heightmap") == "surround_height.png" and any("Landscape Mode" in m for m in ue.logs)


def test_surround_buildings_obb_and_d022_metadata(surround):
    ue, _ = surround
    actors = {a.tag("id"): a for a in ue.by_role("building")}
    records = json.loads((BUNDLE / "buildings.json").read_text(encoding="utf-8"))
    assert len(actors) == len(records) == COUNTS["buildings"]
    for b in records:
        a = actors[b["id"]]
        assert isinstance(a, StaticMeshActor) and a.static_mesh_component.mesh == f"mesh:{gp.CUBE_MESH}"
        assert ue_close(a.scale, (b["length_m"], b["width_m"], b["height_m"]), 1e-3)
        assert a.rotation.yaw == pytest.approx(-b["yaw_deg"]) and a.rotation.pitch == a.rotation.roll == 0
        x, y = b["obb_xy"]
        assert ue_close(a.location, (100*x, -100*y, 100*b["elevation_m"] + 50*b["height_m"]))
        footprint_tpl = a.tag("footprint_template_id") or a.tag("template_id")
        assert (footprint_tpl, a.tag("variation_id"), a.tag("floors")) == (
            b["template_id"], b["variation_id"], str(b["floors"]))
        assert float(a.tag("length_m")) == b["length_m"] and float(a.tag("width_m")) == b["width_m"]
    templates = {}
    for a in actors.values():
        tpl = a.tag("footprint_template_id") or a.tag("template_id")
        templates[tpl] = templates.get(tpl, 0) + 1
    assert templates == MANIFEST["template_counts"]


def test_surround_road_splines(surround):
    ue, _ = surround
    roads = ue.by_role("road")
    records = {r["id"]: r for r in json.loads((BUNDLE / "roads_trails.json").read_text(encoding="utf-8"))}
    assert {a.tag("id") for a in roads} == set(records)
    for a in roads:
        r = records[a.tag("id")]
        (spline,) = a.components
        coords = r["geometry"]["coordinates"]
        assert len(spline.points) == len(coords) and a.tag("road_class") == r["kind"]
        for p, (e, n) in zip(spline.points, coords):
            assert (p[0], p[1]) == pytest.approx((100*e, -100*n))
            assert 100*MANIFEST["elevation"]["min_m"] - 1 <= p[2] <= 100*MANIFEST["elevation"]["max_m"] + 1


def test_surround_landmarks_gemenos_and_saint_pons(surround):
    ue, _ = surround
    placed = {a.tag("id"): a for a in ue.by_role("landmark")}
    assert set(placed) == set(LANDMARKS) and len(ue.by_role("landmark")) == COUNTS["landmarks"]
    gemenos, abbey = placed["node/26694440"], placed["way/155491913"]  # both are manifest map_labels
    assert {"node/26694440", "way/155491913"} <= set(MANIFEST["map_labels"])
    assert (gemenos.label, abbey.label) == ("Gémenos", "Abbaye de Saint-Pons") and isinstance(gemenos, TargetPoint)
    assert ue_close(gemenos.location, (-173100.3, -11629.8, 15026.6), 1e-6)
    assert ue_close(abbey.location, (93602.5, 30691.0, 25729.7), 1e-6)
    assert (abbey.tag("id"), abbey.tag("elevation_m")) == ("way/155491913", "257.297")


def test_core_import_filters_and_selects_heightmap():
    ue = MockUnreal()
    summary = gp.import_gemenos_pilot("core", unreal_mod=ue)
    anchors = MANIFEST["core_anchor_counts"]
    assert summary["buildings"] == anchors["buildings"] and summary["landmarks"] == anchors["landmarks"]
    assert summary["roads"] >= anchors["roads_trails"]  # clipped pieces, at least one per anchored road
    assert all("aoi=core" in a.props["tags"] for a in ue.level)
    (land,) = ue.by_role("landscape")
    assert land.tag("heightmap") == "core_height.png" and land.location[:2] == (-100000, -100000)
    assert land.scale == pytest.approx((198.41269841269843, 198.41269841269843, MANIFEST["elevation"]["z_scale"]))
    for a in ue.by_role("building") + ue.by_role("landmark"):
        assert abs(a.location[0]) <= 100000 + 3000 and abs(a.location[1]) <= 100000 + 3000  # OBB centre near centroid
    for a in ue.by_role("road"):
        assert all(abs(p[0]) <= 100000 + 1e-6 and abs(p[1]) <= 100000 + 1e-6 for p in a.components[0].points)
    labels = {a.label for a in ue.by_role("landmark")}
    assert "Abbaye de Saint-Pons" in labels and "Gémenos" not in labels  # village centroid lies 1.7 km west


# ---------------------------------------------------------------- level safety

def test_duplicate_import_guard_and_replace():
    ue = MockUnreal()
    gp.import_gemenos_pilot("core", unreal_mod=ue)
    before = list(ue.level)
    with pytest.raises(gp.PilotImportError, match="replace_existing=True"):
        gp.import_gemenos_pilot("core", unreal_mod=ue)
    assert ue.level == before
    unrelated = ue._spawn(Actor, Vector(), Rotator())
    summary = gp.import_gemenos_pilot("surround", unreal_mod=ue, replace_existing=True)
    assert summary["replaced"] == len(before)
    assert not any(a in ue.level for a in before) and unrelated in ue.level
    assert len(ue.level) == summary["spawned"] + 1 and all("aoi=surround" in a.props["tags"]
                                                            for a in ue.level if a is not unrelated)


@pytest.mark.parametrize("fail_on_spawn", [1, 2, 3, 500, 2500])
def test_rollback_on_mid_import_failure(fail_on_spawn):
    ue = MockUnreal(fail_on_spawn=fail_on_spawn)
    with pytest.raises(RuntimeError, match="injected editor failure"):
        gp.import_gemenos_pilot(unreal_mod=ue)
    assert ue.level == [] and ue.spawn_calls == fail_on_spawn


def test_failed_replace_keeps_previous_import():
    ue = MockUnreal()
    gp.import_gemenos_pilot("core", unreal_mod=ue)
    before = list(ue.level)
    ue.fail_on_spawn = ue.spawn_calls + 40
    with pytest.raises(RuntimeError, match="injected editor failure"):
        gp.import_gemenos_pilot("surround", unreal_mod=ue, replace_existing=True)
    assert ue.level == before


def test_injected_landscape_importer():
    ue = MockUnreal()
    calls = []

    def importer(spec, unreal_mod):
        calls.append(spec)
        actor = Landscape(Vector(*spec["location"]), Rotator())
        unreal_mod.level.append(actor)
        return actor

    gp.import_gemenos_pilot("core", unreal_mod=ue, landscape_importer=importer)
    (land,) = ue.by_role("landscape")
    assert calls[0]["heightmap"].endswith("core_height.png") and land.scale == calls[0]["scale"]
    assert not any("Landscape Mode" in m for m in ue.logs)
