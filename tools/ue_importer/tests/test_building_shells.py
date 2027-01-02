"""Package 22 roofed shell extrusion and mock-unreal application."""
import json
import math
from collections import Counter
from pathlib import Path

import pytest

from ue_importer import building_shells as bs

BUNDLE = Path(__file__).resolve().parents[3] / "data" / "gemenos_pilot"


def row(roof="gabled", rings=None, **kw):
    base = dict(id="way/1", footprint=rings or [[[0, 0], [12, 0], [12, 6], [0, 6]]],
                base_z_m=99.7, ground_min_z_m=100.0, ground_max_z_m=100.5,
                eave_z_m=105.0, ridge_z_m=107.0, ridge_yaw_deg=0.0, roof_type=roof,
                template_id="residential.villa", sources={"height": "bdtopo_hauteur"})
    base.update(kw)
    return base


def edges_ok(mesh):
    count = Counter()
    for a, b, c in mesh["triangles"]:
        for e in ((a, b), (b, c), (c, a)):
            count[e] += 1
    return all(n == 1 and count[(b, a)] == 1 for (a, b), n in count.items())


def roof_z(mesh):
    top = {i for t in mesh["roof_triangles"] for i in t}
    return [mesh["vertices"][i][2] for i in top]


def test_gabled_roof_peaks_on_centre_line_and_meets_eaves_at_sides():
    m = bs.shell_mesh(row("gabled"))
    zs = roof_z(m)
    assert max(zs) == pytest.approx(107.0) and min(zs) == pytest.approx(105.0)
    for x, y, z in m["vertices"]:
        if z > 100 and abs(y - 3) < 1e-9:
            assert z == pytest.approx(107.0)


def test_flat_roof_is_level_at_eave():
    m = bs.shell_mesh(row("flat", ridge_z_m=105.0))
    assert set(round(z, 6) for z in roof_z(m)) == {105.0}


def test_hipped_roof_drops_at_both_ends():
    m = bs.shell_mesh(row("hipped"))
    ends = [z for x, y, z in m["vertices"] if z > 100 and x in (0, 12)]
    assert ends and max(ends) == pytest.approx(105.0)
    assert max(roof_z(m)) == pytest.approx(107.0)


def test_skillion_slopes_across_width():
    m = bs.shell_mesh(row("skillion"))
    low = {round(z, 6) for x, y, z in m["vertices"] if z > 100 and y == 0}
    high = {round(z, 6) for x, y, z in m["vertices"] if z > 100 and y == 6}
    assert low == {105.0} and high == {107.0}


def test_shell_with_courtyard_hole_is_closed_and_outward():
    rings = [[[0, 0], [20, 0], [20, 20], [0, 20]], [[8, 8], [8, 12], [12, 12], [12, 8]]]
    for roof in ("flat", "gabled", "hipped", "skillion", "pyramidal"):
        m = bs.shell_mesh(row(roof, rings, ridge_z_m=105.0 if roof == "flat" else 107.0))
        assert edges_ok(m), roof
        assert bs.signed_volume(m) > 0
        mu = bs.shell_mesh(row(roof, rings, ridge_z_m=105.0 if roof == "flat" else 107.0), ue=True)
        assert bs.signed_volume(mu) > 0 and edges_ok(mu)


def test_ue_coordinates_are_centimetres_east_south_up():
    m = bs.shell_mesh(row("flat", rings=[[[0, 0], [12, 0], [12, 6], [0, 6]]], ridge_z_m=105.0), ue=True)
    xs = [v[0] for v in m["vertices"]]
    ys = [v[1] for v in m["vertices"]]
    zs = sorted({round(v[2], 6) for v in m["vertices"]})
    assert (min(xs), max(xs), min(ys), max(ys)) == (0, 1200, -600, 0)
    assert zs == [9800.0, 10500.0]


def test_every_pilot_shell_is_closed_with_positive_volume():
    doc = bs.load_buildings_3d(BUNDLE)
    assert len(doc["buildings"]) == 2148
    for r in doc["buildings"]:
        m = bs.shell_mesh(r)
        assert edges_ok(m), r["id"]
        assert bs.signed_volume(m) > 0, r["id"]
        assert bs.signed_volume(bs.shell_mesh(r, ue=True)) > 0, r["id"]


def test_plan_filters_by_aoi_and_is_deterministic():
    core = bs.plan_shells(BUNDLE, "core")
    surround = bs.plan_shells(BUNDLE, "surround")
    assert len(core["shells"]) == 42 and len(surround["shells"]) == 2148
    assert json.dumps(surround, sort_keys=True) == json.dumps(bs.plan_shells(BUNDLE, "surround"), sort_keys=True)
    with pytest.raises(ValueError):
        bs.plan_shells(BUNDLE, "world")


# ------------------------------------------------------------- mock unreal


class _Obj:
    def __init__(self, **kw):
        self.__dict__.update(kw)


class MockMesh:
    def __init__(self):
        self.buffers = None


class MockComponent:
    def __init__(self):
        self.mesh = MockMesh()

    def get_dynamic_mesh(self):
        return self.mesh


class MockActor:
    def __init__(self):
        self.tags = []
        self.label = None
        self.dynamic_mesh_component = MockComponent()

    def set_actor_label(self, label):
        self.label = label

    def set_folder_path(self, folder):
        self.folder = folder


class MockActors:
    def __init__(self, fail_at=None):
        self.level = []
        self.fail_at = fail_at
        self.count = 0

    def get_all_level_actors(self):
        return list(self.level)

    def spawn_actor_from_class(self, cls, location):
        self.count += 1
        if self.fail_at is not None and self.count == self.fail_at:
            return None
        actor = MockActor()
        self.level.append(actor)
        return actor

    def destroy_actor(self, actor):
        self.level.remove(actor)
        return True


class MockUnreal:
    Vector = staticmethod(lambda *v: tuple(v))
    Vector2D = staticmethod(lambda *v: tuple(v))
    IntVector = staticmethod(lambda *v: tuple(v))
    DynamicMeshActor = "DynamicMeshActor"
    EditorActorSubsystem = "EditorActorSubsystem"

    def __init__(self, fail_at=None):
        self.subsystem = MockActors(fail_at)
        outer = self

        class Edits:
            @staticmethod
            def append_buffers_to_mesh(mesh, buffers, *args):
                mesh.buffers = buffers

        self.GeometryScript_MeshEdits = Edits
        self.GeometryScriptSimpleMeshBuffers = lambda: _Obj(vertices=None, triangles=None)
        self._outer = outer

    def get_editor_subsystem(self, cls):
        return self.subsystem


def test_mock_unreal_spawns_tagged_shells_and_refuses_duplicates():
    plan = bs.plan_shells(BUNDLE, "core")
    ue = MockUnreal()
    result = bs.apply_shells(plan, ue)
    assert result == dict(spawned=42, replaced=0, aoi="core")
    actor = ue.subsystem.level[0]
    assert "GemenosShell" in actor.tags and actor.label.startswith("Shell_")
    assert len(actor.dynamic_mesh_component.mesh.buffers.vertices) > 0
    with pytest.raises(RuntimeError):
        bs.apply_shells(plan, ue)
    again = bs.apply_shells(plan, ue, replace_existing=True)
    assert again["replaced"] == 42 and len(ue.subsystem.level) == 42


def test_mock_unreal_rolls_back_new_shells_on_failure():
    plan = bs.plan_shells(BUNDLE, "core")
    ue = MockUnreal(fail_at=5)
    with pytest.raises(RuntimeError):
        bs.apply_shells(plan, ue)
    assert ue.subsystem.level == []


def test_editor_entry_point_plans_without_unreal():
    import importlib.util
    path = BUNDLE.parents[1] / "unreal" / "Content" / "Python" / "import_building_shells.py"
    spec = importlib.util.spec_from_file_location("import_building_shells", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    assert len(module.plan_shells("core")["shells"]) == 42


@pytest.mark.parametrize("roof", ["flat", "gabled", "hipped", "pyramidal", "skillion"])
def test_wall_and_roof_uv_preserve_metres_across_seams(roof):
    spec = bs.shell_mesh(row(roof), ue=True)
    ue = MockUnreal()
    mesh = MockMesh()
    bs._append_section(ue, mesh, spec["vertices"], spec["triangles"], 0)
    buffers = mesh.buffers
    assert len(buffers.uv0) == len(buffers.vertices) > len(spec["vertices"])
    for a, b, c in buffers.triangles:
        for i, j in ((a, b), (a, c), (b, c)):
            length = math.dist(buffers.vertices[i], buffers.vertices[j])
            assert math.dist(buffers.uv0[i], buffers.uv0[j]) == pytest.approx(length / 100)
