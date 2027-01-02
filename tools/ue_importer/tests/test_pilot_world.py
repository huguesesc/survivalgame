"""Full bundle verification independent of the UE editor."""
import importlib.util
import io
import json
import math
import subprocess
import sys
from collections import Counter
from types import SimpleNamespace
from unittest.mock import MagicMock

import pytest
from PIL import Image

from ue_importer import building_shells as bs, import_gemenos_pilot as gp, sync_engine_assets
from ue_importer.tests.test_building_shells import MockUnreal

BUNDLE = gp.DEFAULT_BUNDLE


@pytest.fixture(scope="module")
def world():
    def read(name):
        return json.loads((BUNDLE / (name+".json")).read_bytes())

    manifest = gp.load_manifest(BUNDLE)
    hf = gp.Terrain(BUNDLE, manifest, "surround", 2)
    rows = read("buildings_3d")["buildings"]
    roads = read("roads_trails")
    ecology = read("ecology_zones")
    start = gp.village_start(rows, roads, hf)
    return SimpleNamespace(hf=hf, rows=rows, roads=roads, ecology=ecology,
                           grid=ecology["surface_grid"], masks=gp.terrain_masks(BUNDLE, manifest),
                           start=start, gameplay=gp.gameplay_plan(rows, roads, ecology, read("waterways"), hf, start))


def test_terrain_winding_uv_normals_and_shared_borders(world):
    hf = world.hf
    assert hf.res == 505
    # In UE's east/south axes the old (NW,NE,SE) face points down.
    assert gp.ue_normal_z((0, 0, 0), (1, 0, 2), (1, 1, 1)) == -1
    assert gp.ue_normal_z((0, 0, 0), (1, 1, 1), (1, 0, 2)) == 1
    faces, seen, surfaces = 0, {}, set()
    for tile in gp.terrain_tiles(hf, world.grid):
        surfaces.add(tile["surface"])
        vertices = tile["vertices"]
        assert len(vertices) == len(tile["uv"]) == len(tile["normals"])
        for p, uv, normal in zip(vertices, tile["uv"], tile["normals"]):
            assert seen.setdefault(uv, (p, normal)) == (p, normal)
            assert abs(uv[0] - (p[0]+200000)/400000) < 1e-8
            assert abs(uv[1] - (p[1]+200000)/400000) < 1e-8
            assert normal[2] > 0 and math.isclose(math.hypot(*normal), 1)
        for a, b, c in tile["triangles"]:
            assert gp.ue_normal_z(vertices[a], vertices[b], vertices[c]) > 0
            faces += 1
    assert (len(seen), faces) == (505**2, 508032)
    assert surfaces == {"grass", "dirt", "rock"}


def test_albedo_deterministic_png_with_four_biomes(world):
    png = gp.terrain_albedo(world.masks, world.grid)
    assert gp.terrain_albedo(world.masks, world.grid) == png
    with Image.open(io.BytesIO(png)) as image:
        assert image.size == (1024, 1024) and image.mode == "RGB"
        colors = image.getcolors(1024**2)
        assert len(colors) > 200
        for color in [(142, 134, 120), (45, 60, 36), (91, 102, 59), (110, 101, 87)]:
            assert any(pixel == color and count > 100 for count, pixel in colors)


def test_cached_shell_upgrade_and_material_ids(world):
    plan = bs.plan_shells(BUNDLE)
    old = plan["shells"][0]
    # Prior precomputed plans have no roof counts and only a 30 cm skirt.
    for shell in plan["shells"]:
        shell.pop("roof_count")
        n = len(shell["vertices_cm"])//2
        for i in range(n):
            x, y, z = shell["vertices_cm"][i]
            shell["vertices_cm"][i] = (x, y, z+170)
    bs.prepare_shells(plan, world.rows, gp.plan_import()["buildings"], world.hf)
    sources = {r["id"]: r for r in world.rows}
    assert {bs.wall_index(s["id"]) for s in plan["shells"]} == set(range(4))
    for shell in plan["shells"]:
        assert shell["roof_count"] > 0
        assert any(t.startswith("variation_id=") for t in shell["tags"])
        for x, y, z in shell["vertices_cm"][:len(shell["vertices_cm"])//2]:
            assert z <= (sources[shell["id"]]["ground_min_z_m"]-2)*100 + 1e-6
            assert z <= world.hf.sample(x/100, -y/100)*100 - 199.99
    ue = MockUnreal()
    ue.GeometryScript_Normals = MagicMock()
    ue.GeometryScript_Materials = MagicMock()
    append = ue.GeometryScript_MeshEdits.append_buffers_to_mesh = MagicMock()
    configure = MagicMock()
    bs.apply_shells(dict(plan, shells=[old]), ue, materials=(list("ABCD"), "roof"), configure=configure)
    assert [call.args[2] for call in append.call_args_list] == [0, 1]
    roof = append.call_args.args[1]
    assert len(roof.triangles) == old["roof_count"]
    for a, b, c in roof.triangles:
        assert gp.ue_normal_z(roof.vertices[a], roof.vertices[b], roof.vertices[c]) > 0
    assert configure.call_args.args[1] == ["ABCD"[bs.wall_index(old["id"])], "roof"]


def test_all_road_ribbons_follow_terrain_even_between_vertices(world):
    batches = gp.road_ribbons(world.roads, world.hf)
    assert {key: len(m["ids"]) for key, m in batches.items()} == {"asphalt":192, "gravel":341}
    assert {uid for m in batches.values() for uid in m["ids"]} == {r["id"] for r in world.roads}
    for mesh in batches.values():
        vertices = mesh["vertices"]
        assert vertices and mesh["triangles"]
        for x, y, z in vertices:
            assert abs(z-world.hf.sample(x/100, -y/100)*100-14) < 1e-5
        for a, b, c in mesh["triangles"]:
            p, q, r = vertices[a], vertices[b], vertices[c]
            assert gp.ue_normal_z(p, q, r) > 0
            x, y, z = ((a+b+c)/3 for a, b, c in zip(p, q, r))
            assert abs(z-world.hf.sample(x/100, -y/100)*100-14) < .02


def test_start_and_gameplay_clearances_and_identity(world):
    start = world.start
    xy = start["xy"]
    for row in world.rows:
        x, y = zip(*row["footprint"][0])
        assert not gp.inside(xy, (min(x)-6, min(y)-6, max(x)+6, max(y)+6))
    assert math.dist(xy, start["center"]) < 200
    assert start["location"][2] == pytest.approx(world.hf.sample(*xy)*100+115)
    assert Counter(o["cls"] for o in world.gameplay) == {
        "SurvivalLootContainerActor":45, "SurvivalInfectedEnemy":30, "SurvivalWaterStationActor":3,
        "SurvivalWorkbenchActor":2, "SurvivalShelterPowerActor":1}
    ids = {o["uid"] for o in world.gameplay}
    assert len(ids) == len(world.gameplay)
    assert {o["kind"] for o in world.gameplay if "kind" in o} == {"weapon", "food", "water", "ammo", "medical"}
    starter = 0
    blocked = gp.building_clearance(world.rows, .6)
    for o in world.gameplay:
        x, y, z = o["location"]
        p = x/100, -y/100
        assert not blocked.blocked(p)
        distance = math.dist(p, xy)
        lift = 0
        if o["cls"] == "SurvivalInfectedEnemy":
            assert distance >= 45
            lift = 95
        elif "kind" in o:
            lift = 40
            if distance <= 22:
                assert distance >= 8
                angle = math.radians(start["yaw"])
                assert (p[0]-xy[0])*math.cos(angle)-(p[1]-xy[1])*math.sin(angle) > .95*distance
                right = -(p[0]-xy[0])*math.sin(angle)-(p[1]-xy[1])*math.cos(angle)
                assert 2.5 <= right <= 3.5
                # Include the full extent of the world-aligned timber deck.
                width = 1.26 if o["kind"] == "weapon" else .86
                half = (width*abs(math.sin(angle)) + .64*abs(math.cos(angle))) / 2
                assert right - half > gp.road_width("residential") / 2
                starter += 1
        elif o["cls"] == "SurvivalWorkbenchActor":
            assert o["shelter"] in ids
        assert z == pytest.approx(world.hf.sample(*p)*100+lift)
    assert starter == 4


def test_foliage_is_repeatable_grounded_and_clear_of_structures_and_routes(world):
    args = world.rows, world.roads, world.masks, world.grid, world.hf, world.start
    plants = gp.scatter_foliage(*args)
    assert plants == gp.scatter_foliage(*args)
    assert len(plants) == 3600
    assert {p[0] for p in plants} == {"pine", "cypress", "scrub"}
    houses = gp.building_clearance(world.rows)
    roads = gp.road_clearance(world.roads, 4)
    for _, (x, y, z), yaw, scale in plants:
        p = x/100, -y/100
        assert not houses.blocked(p) and not roads.blocked(p)
        assert math.dist(p, world.start["xy"]) >= 10
        assert z == pytest.approx(world.hf.sample(*p)*100)
        assert .75 <= scale <= 1.45 and -180 <= yaw <= 180


@pytest.fixture
def editor(monkeypatch):
    ue = MagicMock()
    ue.Name = str
    ue.Rotator.side_effect = lambda **angles: angles
    monkeypatch.setitem(sys.modules, "unreal", ue)
    path = BUNDLE.parents[1] / "unreal/Content/Python/build_gemenos_pilot_level.py"
    spec = importlib.util.spec_from_file_location("builder", path)
    builder = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(builder)
    return builder, ue


def test_tint_parameters_and_saved_package(editor):
    builder, ue = editor
    ue.LinearColor.side_effect = lambda *values: values
    lib, edit = ue.EditorAssetLibrary, ue.MaterialEditingLibrary
    lib.does_asset_exist.return_value = False
    edit.create_material_expression.side_effect = lambda mat, kind, x, y: MagicMock(kind=kind)
    mat = builder._material("SurvivalTint")
    ue.AssetToolsHelpers.get_asset_tools().create_asset.assert_called_once_with(
        "M_SurvivalTint", "/Game/GemenosPilot/Materials", ue.Material, ue.MaterialFactoryNew())
    edit.set_material_usage.assert_called_once_with(mat, ue.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    outputs = {dest: node for node, _, dest in (c.args for c in edit.connect_material_property.call_args_list)}
    prop = ue.MaterialProperty
    assert outputs[prop.MP_BASE_COLOR].kind == ue.MaterialExpressionVectorParameter
    for dest, name, default in ((prop.MP_BASE_COLOR, "Color", (.35, .35, .35, 1.)),
                                (prop.MP_ROUGHNESS, "Roughness", .68), (prop.MP_METALLIC, "Metallic", .08)):
        if dest != prop.MP_BASE_COLOR:
            assert outputs[dest].kind == ue.MaterialExpressionScalarParameter
        outputs[dest].set_editor_property.assert_any_call("parameter_name", name)
        outputs[dest].set_editor_property.assert_any_call("default_value", default)
    edit.recompile_material.assert_called_once_with(mat)
    lib.set_metadata_tag.assert_called_once_with(mat, "PilotGenerator", "M_SurvivalTint")
    lib.save_loaded_asset.assert_called_once_with(mat, False)
    lib.save_loaded_asset.return_value = False
    with pytest.raises(RuntimeError, match="Could not save /Game/GemenosPilot/Materials/M_SurvivalTint"):
        builder._material("SurvivalTint")


def test_terrain_detail_drives_both_color_and_roughness(editor):
    builder, ue = editor
    ue.EditorAssetLibrary.does_asset_exist.return_value = False
    edit = ue.MaterialEditingLibrary
    edit.create_material_expression.side_effect = lambda mat, kind, x, y: MagicMock(kind=kind)
    builder._material("GemenosTerrain", texture="albedo")
    outputs = {dest: node for node, _, dest in (c.args for c in edit.connect_material_property.call_args_list)}
    inputs = {(dest, pin): src for src, _, dest, pin in (c.args for c in edit.connect_material_expressions.call_args_list)}
    color = outputs[ue.MaterialProperty.MP_BASE_COLOR]
    rough = outputs[ue.MaterialProperty.MP_ROUGHNESS]
    assert color.kind == ue.MaterialExpressionMultiply
    inputs[color, "A"].set_editor_property.assert_any_call("texture", "albedo")
    detail = inputs[rough, "Alpha"]
    assert inputs[detail, "P"].kind == ue.MaterialExpressionWorldPosition
    for node, a, b in ((inputs[color, "B"], .85, 1.12), (rough, .95, .78)):
        assert inputs[node, "Alpha"] is detail
        node.set_editor_property.assert_any_call("const_a", a)
        node.set_editor_property.assert_any_call("const_b", b)


def test_gameplay_adapter_handles_missing_class_and_sets_component_ids(world, editor):
    builder, ue = editor
    ue.load_class.side_effect = lambda _, name: None if name.endswith("InfectedEnemy") else name
    actors = MagicMock()
    actors.spawn_actor_from_class.side_effect = lambda *args: MagicMock()
    counts = builder._spawn_gameplay(actors, world.start, world.gameplay)
    assert counts["SurvivalWorldDirector"] == 1 and counts["SurvivalLootContainerActor"] == 45
    assert "SurvivalInfectedEnemy" not in counts and ue.load_class.call_count == 6
    ue.log_warning.assert_called_once()
    actor = MagicMock()
    actors.spawn_actor_from_class.side_effect = lambda *args: actor
    builder._spawn_gameplay(actors, world.start, world.gameplay[:1])
    actor.get_component_by_class.return_value.set_editor_property.assert_called_once_with("stable_id", 10000)
    assert "loot_kind=weapon" in actor.set_editor_property.call_args.args[1]


def test_asset_sync_cli_never_overwrites_or_copies_scripts(tmp_path):
    engine = tmp_path / "Epic Games/UE_5.5"
    project = tmp_path / "unreal"
    project.mkdir()
    for path in ("TemplateResources/Standard/Characters/Content/Mannequins/Meshes/SKM_Manny.uasset",
                 "TP_ThirdPerson/Content/Characters/Mannequins/Animations/Walk.uasset",
                 "TP_ThirdPerson/Content/StarterContent/Props/Chair.uasset",
                 "TP_ThirdPerson/Content/StarterContent/bad.py"):
        asset = engine / "Templates" / path
        asset.parent.mkdir(parents=True, exist_ok=True)
        asset.write_bytes(b"fixture")
    command = [sys.executable, sync_engine_assets.__file__, "--ue-root", str(engine), "--project-root", str(project)]
    summary = json.loads(subprocess.check_output(command))
    assert summary["copied_count"] == 3
    dest = project / "Content/ExternalAssets"
    chair = dest / "StarterContent/Props/Chair.uasset"
    chair.write_bytes(b"preserve")
    assert json.loads(subprocess.check_output(command))["skipped_count"] == 3
    assert chair.read_bytes() == b"preserve" and not list(dest.rglob("*.py"))


def test_road_junction_and_class_widths(world):
    roads = [{"id": "paved", "kind": "primary", "geometry": {"coordinates": [[-10, 0], [10, 0]]}},
             {"id": "trail", "kind": "path", "geometry": {"coordinates": [[0, -10], [0, 10]]}}]
    batches = gp.road_ribbons(roads, world.hf)
    for surface, expected_area in (("asphalt", 7*20), ("gravel", 2.2*(20-7))):
        mesh = batches[surface]
        area = sum(gp.ue_normal_z(*(mesh["vertices"][i] for i in t))/20000 for t in mesh["triangles"])
        assert area == pytest.approx(expected_area)
    for kind in ("tertiary", "residential", "unclassified"):
        assert gp.road_width(kind) == 5
    assert gp.road_width("service") == 3.5


def test_lighting_adapter_keeps_runtime_tags_and_rotation(editor):
    builder, ue = editor
    actors = MagicMock()
    spawned = {}

    def spawn(cls, loc, rotation):
        actor = MagicMock()
        actor.rotation = rotation
        spawned[cls] = actor
        return actor

    actors.spawn_actor_from_class.side_effect = spawn
    builder._lighting(actors, 14000)
    sun = spawned[ue.DirectionalLight]
    assert sun.rotation == {"roll":0, "pitch":-23, "yaw":-42}
    sun.light_component.set_intensity.assert_called_once_with(8.5)
    # Golden ivory FFE3B8 in linear space; set_light_color converts it back to sRGB.
    assert any(c.args == pytest.approx((1., .7682, .4793, 1.), abs=1e-3) for c in ue.LinearColor.call_args_list)
    sun.light_component.set_light_color.assert_called_once_with(ue.LinearColor.return_value)
    sun.light_component.set_editor_property.assert_any_call("atmosphere_sun_light", True)
    spawned[ue.SkyLight].light_component.set_editor_property.assert_any_call("real_time_capture", False)
    spawned[ue.SkyLight].light_component.set_intensity.assert_called_once_with(1.45)
    spawned[ue.SkyLight].light_component.set_editor_property.assert_any_call("lower_hemisphere_is_black", False)
    fog = spawned[ue.ExponentialHeightFog]
    fog.component.set_editor_property.assert_any_call("fog_density", .00055)
    fog.component.set_editor_property.assert_any_call("enable_volumetric_fog", False)
    for actor, name in ((sun, "Sun"), (fog, "HeightFog"), (spawned[ue.SkyLight], "SkyLight")):
        label = "GemenosPilot_" + name
        actor.set_actor_label.assert_called_once_with(label)
        actor.set_editor_property.assert_any_call("tags", ["GemenosPilot", label])
    spawned[ue.PostProcessVolume].set_editor_property.assert_any_call("unbound", True)
    settings = spawned[ue.PostProcessVolume].get_editor_property("settings")
    for field, value in (("auto_exposure_min_brightness", .25), ("auto_exposure_max_brightness", 2.),
                         ("auto_exposure_bias", .25), ("white_temp", 5950.),
                         ("vignette_intensity", .22), ("bloom_intensity", .30)):
        settings.set_editor_property.assert_any_call(field, value)
        settings.set_editor_property.assert_any_call("override_"+field, True)
    ue.Vector4.assert_any_call(1.06, 1.06, 1.06, 1.)
    settings.set_editor_property.assert_any_call("override_color_contrast", True)
    sun.light_component.set_editor_property.assert_any_call("cast_cloud_shadows", False)
    spawned[ue.PostProcessVolume].set_editor_property.assert_any_call("settings", settings)


def test_mesh_adapter_passes_uv_normals_collision_and_tag(world, editor):
    builder, ue = editor
    ue.Vector.side_effect = ue.IntVector.side_effect = ue.Vector2D.side_effect = lambda *v: v
    actors = MagicMock()
    actor = actors.spawn_actor_from_class.return_value
    comp = actor.dynamic_mesh_component
    tile = next(gp.terrain_tiles(world.hf, world.grid, divisions=36))
    builder._surface_mesh(actors, tile, "albedo", "Terrain")
    buffers = ue.GeometryScript_MeshEdits.append_buffers_to_mesh.call_args.args[1]
    assert buffers.uv0 == tile["uv"] and buffers.normals == tile["normals"]
    assert buffers.triangles == tile["triangles"]
    comp.configure_material_set.assert_called_once_with(["albedo"])
    comp.enable_complex_as_simple_collision.assert_called_once_with()
    assert "surface="+tile["surface"] in actor.set_editor_property.call_args.args[1]


def test_shading_normals_remove_survey_steps_and_keep_slope(editor):
    builder, _ = editor
    plane = SimpleNamespace(sample=lambda x, y: .3*x + .4*y)
    length = math.hypot(.3, .4, 1)
    assert builder._shading_normal(plane, 1000, 2000) == pytest.approx((-.3/length, .4/length, 1/length))
    steps = SimpleNamespace(sample=lambda x, y: 4*math.floor(x/8))
    tilt = [builder._shading_normal(steps, x*100, 0)[2] for x in range(2, 90, 8)]
    assert max(tilt) - min(tilt) < 1e-9


def test_native_template_mounts_and_no_overwrite(tmp_path):
    project, engine = tmp_path / "unreal", tmp_path / "UE_5.5"
    project.mkdir()
    sources = {
        "TemplateResources/High/Characters/Content/Mannequins/Rigs/Manny.uasset": "Characters/Mannequins/Rigs/Manny.uasset",
        "TemplateResources/High/Characters/Content/Mannequin_UE4/Walk.uexp": "Characters/Mannequin_UE4/Walk.uexp",
        "TemplateResources/High/StarterContent/Content/StarterContent/Chair.uasset": "StarterContent/Chair.uasset",
        "TemplateResources/Standard/StarterContent/Content/StarterContent/Table.ubulk": "StarterContent/Table.ubulk",
        "TP_FirstPerson/Content/FirstPerson/Hands.uasset": "FirstPerson/Hands.uasset",
    }
    for source in sources:
        path = engine / "Templates" / source
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(source)
    (path.parent / "bad.py").write_text("never")
    result = sync_engine_assets.sync_assets(engine, project)["native"]
    assert sorted(result["copied"]) == sorted(sources.values())
    for source, target in sources.items():
        assert (project / "Content" / target).read_text() == source
    hands = project / "Content/FirstPerson/Hands.uasset"
    hands.write_text("custom")
    assert sync_engine_assets.sync_assets(engine, project)["native"]["skipped_count"] == len(sources)
    assert hands.read_text() == "custom"


def test_real_asset_placement_coverage_and_bounds(world, editor, monkeypatch):
    from assets import fetch_free_assets as ph
    builder, ue = editor
    ue.Vector = lambda *values: values
    ue.Transform = lambda **values: values
    bounds = SimpleNamespace(min=SimpleNamespace(x=-40, y=-50, z=-10), max=SimpleNamespace(x=40, y=50, z=90))
    monkeypatch.setattr(builder, "_free", lambda path: SimpleNamespace(get_bounding_box=lambda: bounds))
    plants = gp.scatter_foliage(world.rows, world.roads, world.masks, world.grid, world.hf, world.start)
    groups, models = builder._dressing(plants, world.gameplay, [], world.rows, world.roads,
                                       world.grid, world.hf, world.start)
    assert all(groups.get(key) for key in ph.MODELS)
    assert not {"Pine", "Bark", "Scrub"}.intersection(groups)
    assert sum(len(groups[k]) for k in ph.LOOT) == 45
    for key in (*ph.TOWN, "Kerb"):
        for t in groups[key]:
            assert math.dist(t["location"][:2], world.start["location"][:2]) <= 18000
    assert len(models) == 17
    # The mock mesh is 100 cm tall, so scale 2.37 is one upright 2.37 m panel.
    fence = groups["modular_chainlink_fence"]
    assert len(fence) % 3 == 0 and {t["scale"][2] for t in fence} == {2.37}
    for a, b in zip(fence[::3], fence[1::3]):
        assert math.dist(a["location"][:2], b["location"][:2]) == pytest.approx(94)


def test_groves_bound_tree_count_near_play(world, editor):
    builder, _ = editor
    plants = gp.scatter_foliage(world.rows, world.roads, world.masks, world.grid, world.hf, world.start, 9000)
    kept = builder._groves(plants, world.roads, world.start)
    assert kept == builder._groves(plants, world.roads, world.start)
    assert len(set(kept)) == len(kept) and set(kept) <= set(plants)
    trees = [p for p in kept if p[0] != "scrub"]
    assert 450 <= len(trees) <= 650
    distances = [math.dist((p[1][0]/100, -p[1][1]/100), world.start["xy"]) for p in kept]
    assert max(distances) < 1200
    assert builder._groves([], world.roads, world.start) == []


def test_instance_shadows_and_cull_distances(editor):
    from assets import fetch_free_assets as ph
    builder, ue = editor
    ue.get_engine_subsystem.return_value.add_new_subobject.return_value = ("handle", "")
    components = {}

    def spawn(key):
        comp = ue.SubobjectDataBlueprintFunctionLibrary.get_object.return_value = MagicMock()
        comp.get_instance_count.return_value = 1
        builder._spawn_instances(MagicMock(), {key: ["transform"]}, {key: "mesh"}, {})
        components[key] = comp

    for key in (*ph.FOLIAGE, *ph.ROCKS, *sorted(builder.TRIM), "covered_car"):
        spawn(key)
    for key, limits in (("grass_medium_01", (2200, 3500)), ("fern_02", (3000, 4500)),
                        ("didelta_spinosa", (6000, 9500)), *((k, (14000, 22000)) for k in ph.ROCKS),
                        *((k, (32000, 50000)) for k in ph.FOLIAGE[:3]),
                        ("Frame", (7000, 10000)), ("Mullion", (7000, 10000)), ("Pane", (24000, 32000)),
                        ("Shutter", (24000, 32000)), ("covered_car", (24000, 30000))):
        components[key].set_cull_distances.assert_called_once_with(*limits)
    off = {key for key, comp in components.items() if comp.set_cast_shadow.called}
    assert off == {"grass_medium_01", "fern_02", "didelta_spinosa", *builder.TRIM}

    def disabled(flag):
        return {key for key, comp in components.items()
                if any(c.args == (flag, False) for c in comp.set_editor_property.call_args_list)}

    assert disabled("affect_distance_field_lighting") == {*ph.FOLIAGE, *builder.TRIM}
    assert disabled("affect_dynamic_indirect_lighting") == builder.TRIM


def test_shell_trim_tiers_and_buried_windows(world, editor):
    from collections import defaultdict
    from ue_importer.tests.test_building_shells import row
    builder, ue = editor
    ue.Vector = lambda *values: values
    ue.Transform = lambda **values: values
    shell = bs.shell_mesh(row(), ue=True)
    spec = dict(shell, vertices_cm=shell["vertices"])
    hf = SimpleNamespace(sample=lambda x, y: 100)
    street = [{"kind": "residential", "geometry": {"coordinates": [[-5, 14], [17, 14]]}}]

    def dress(distance, roads=(), rows=()):
        groups = defaultdict(list)
        placed = builder._facades(groups, [spec], {"location": (-distance, 0, 10000)}, hf, roads, rows)
        assert placed == sum(map(len, groups.values()))
        return groups

    near = dress(0)
    assert all(near[k] for k in ("Joinery", "Pane", "Frame", "Stone", "Mullion"))
    assert near["Shutter"] or near["ShutterBlue"]
    assert near["Roof_Terracotta"] or near["Roof_Weathered"]
    for pane in near["Pane"]:
        x, y, _ = pane["location"]
        assert x < 0 or x > 1200 or y < -600 or y > 0
    middle = dress(20000)
    assert len(middle["Pane"]) == len(middle["Shutter"] + middle["ShutterBlue"]) > 0
    assert not middle["Mullion"]
    assert not dress(35000)["Pane"]
    facing = dress(35000, street)["Pane"]
    assert facing and all(pane["location"][1] < -600 for pane in facing)
    assert not dress(45000, street)
    # A taller terraced house against the north wall hides its windows. A low one does not.
    wall = [[[0, 6], [12, 6], [12, 12], [0, 12]]]
    assert not dress(35000, street, [dict(footprint=wall, eave_z_m=999)])["Pane"]
    assert dress(35000, street, [dict(footprint=wall, eave_z_m=0)])["Pane"] == facing
    builder.TRIM_BUDGET = 5
    assert not dress(0)
    ue.log_warning.assert_called_once()


def test_real_map_trim_fits_budget_without_truncation(world, editor):
    from collections import defaultdict
    builder, ue = editor
    plan = bs.plan_shells(BUNDLE)
    bs.prepare_shells(plan, world.rows, gp.plan_import()["buildings"], world.hf)
    groups = defaultdict(list)
    placed = builder._facades(groups, plan["shells"], world.start, world.hf, world.roads, world.rows)
    print({key: len(group) for key, group in groups.items()}, placed)
    assert 12000 < placed <= builder.TRIM_BUDGET == 18000
    assert set(groups) <= builder.TRIM
    ue.log_warning.assert_not_called()
