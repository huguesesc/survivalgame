"""Rebuild /Game/Maps/Gemenos_Pilot in the UE 5.5 Python commandlet.

UnrealEditor-Cmd.exe unreal/SurvivalGame.uproject -run=pythonscript -script=unreal/Content/Python/build_gemenos_pilot_level.py -unattended -nop4 -nosplash

Set GEMENOS_SHELLS_PLAN_JSON to a surround plan exported by building_shells.plan_shells
when the editor's embedded Python lacks Shapely. Existing Package 22 plans work too.
"""
import hashlib
import json
import math
import os
import sys
from collections import Counter, defaultdict
from pathlib import Path

import unreal

ROOT = Path(__file__).resolve().parents[3]
if str(ROOT / "tools") not in sys.path:
    sys.path.insert(0, str(ROOT / "tools"))

from ue_importer import building_shells as bs, import_gemenos_pilot as gp  # noqa: E402

MAP_PATH = "/Game/Maps/Gemenos_Pilot"
ASSETS = "/Game/GemenosPilot"
AOI = "surround"
TERRAIN_STRIDE = 2
WALLS = ("Wall_Ochre", "Wall_Cream", "Wall_Limestone", "Wall_PaleTerracotta")
PALETTE = {
    "Wall_Ochre": ("D4A86A", .85), "Wall_Cream": ("E6DCC8", .85),
    "Wall_Limestone": ("CFC6B4", .85), "Wall_PaleTerracotta": ("C99778", .85),
    "Roof_Terracotta": ("A65438", .78),
    "Road_Asphalt": ("36383B", .82), "Road_Gravel": ("9B8D78", .92),
    "Foliage_Pine": ("2D4A28", .88), "Foliage_Bark": ("5A4332", .9),
    "Foliage_Scrub": ("556638", .9), "Timber": ("886344", .86),
}


def _optional(obj, key, value):
    try:
        obj.set_editor_property(key, value)
        return True
    except Exception as exc:
        unreal.log_warning(f"GemenosPilot: {type(obj).__name__}.{key} unavailable: {exc}")
        return False


def _texture(png):
    name = "T_GemenosTerrain_Albedo"
    folder = ASSETS + "/Textures"
    source = ROOT / "unreal" / "Content" / "GemenosPilot" / "Textures" / (name + ".png")
    source.parent.mkdir(parents=True, exist_ok=True)
    lib = unreal.EditorAssetLibrary
    path = folder + "/" + name
    digest = hashlib.sha256(png).hexdigest()
    if lib.does_asset_exist(path):
        previous = lib.load_asset(path)
        if not isinstance(previous, unreal.Texture2D) or lib.get_metadata_tag(previous, "PilotGenerator") != name:
            raise RuntimeError(f"Unmanaged texture at {path}")
        if (lib.get_metadata_tag(previous, "PilotSourceDigest") == digest
                and source.is_file() and source.read_bytes() == png):
            return previous
    source.write_bytes(png)
    task = unreal.AssetImportTask()
    for key, value in dict(filename=str(source), destination_path=folder, destination_name=name,
                           automated=True, replace_existing=True, save=False).items():
        task.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    results = task.get_objects()
    if not results or not isinstance(results[0], unreal.Texture2D):
        raise RuntimeError(f"Could not import {source}")
    texture = results[0]
    texture.set_editor_property("srgb", True)
    for axis in ("address_x", "address_y"):
        _optional(texture, axis, unreal.TextureAddress.TA_CLAMP)
    lib.set_metadata_tag(texture, "PilotGenerator", name)
    lib.set_metadata_tag(texture, "PilotSourceDigest", digest)
    if not lib.save_loaded_asset(texture, False):
        raise RuntimeError(f"Could not save {path}")
    return texture


def _linear(rgb):
    def channel(byte):
        c = byte/255
        return c/12.92 if c <= .04045 else ((c+.055)/1.055)**2.4
    return unreal.LinearColor(*(channel(b) for b in bytes.fromhex(rgb)), 1.)


# Material Custom expressions use centimetres. Keep fine frequencies out of
# distant views. All inputs are supplied by regular Unreal material nodes.
_GRAIN = """
float footprintCM = max(length(ddx(P)), length(ddy(P)));
float3 cell = floor(P / 4.0);
float3 h = frac(cell * float3(.1031, .1030, .0973));
h += dot(h, h.yxz + 33.33);
float grit = frac((h.x + h.y)*h.z) - .5;
float3 tint = Albedo * (1.0 + .22 * grit * saturate(1.0 - footprintCM / 9.0));
"""
_WALL = """
float u = dot(P.xy, float2(-N.y, N.x));
float z = P.z;
float2 bay = abs(frac(float2(u/345.0, (z-21.0)/305.0))-.5);
float detail = saturate(1.0-footprintCM/23.0);
float mortar = 1.0-smoothstep(.01,.06,frac(z/31.0));
tint *= (1.0-.09*mortar*detail)*lerp(.63,1.0,smoothstep(42.,54.,z));
float opening = max(bay.x/.146, bay.y/.224);
float frame = 1.0-smoothstep(1.12,1.18,opening);
float pane = 1.0-smoothstep(.97,1.01,opening);
float mullion = smoothstep(.003,.011,min(bay.x,bay.y));
float shutter = (1.-smoothstep(.275,.28,bay.x))*(1.-smoothstep(.217,.23,bay.y));
float3 recess = lerp(float3(.10,.145,.12),float3(.025,.046,.054),mullion);
float3 paint = lerp(tint,float3(.085,.14,.12)*(.86+.14*sin(z*.95)),shutter);
paint = lerp(paint,tint*1.14,frame);
paint = lerp(paint,recess,pane);
return lerp(tint,paint,detail*smoothstep(54.,77.,z));
"""
_ROOF = """
float2 slope = length(N.xy) < .02 ? float2(0,1) : normalize(N.xy);
float2 tile = float2(dot(P.xy, float2(slope.y,-slope.x))/22., dot(P.xy,slope)/34.);
float roll = sin(6.283185*tile.x);
float lip = smoothstep(.0,.13,frac(tile.y));
return tint * (1. + (.12*roll+.24*(lip-1.))*saturate(1.-footprintCM/25.));
"""


# Smooth value noise in two rotated grids. Fade each octave to its mean
# as the footprint of a screen pixel approaches the cell size.
_TERRAIN_DETAIL = """
float footprint = max(length(ddx(P.xy)), length(ddy(P.xy)));
float2 uv = P.xy / 47.0;
float detail = 0.5;
[unroll] for (int octave = 0; octave < 2; ++octave)
{
    float2 cell = floor(uv);
    float2 f = frac(uv);
    f = f*f*(3.0-2.0*f);
    float4 h = frac(dot(cell, float2(.1031,.11369)) + float4(0,.1031,.11369,.21679));
    h = frac(h*(h+33.33)*(h+17.17));
    float value = lerp(lerp(h.x,h.y,f.x), lerp(h.z,h.w,f.x), f.y);
    float weight = octave == 0 ? 0.56 : 0.44;
    detail += (value-0.5)*weight*saturate(1.0-footprint/(octave == 0 ? 47.0 : 4.7));
    uv = float2(8*uv.x-6*uv.y, 6*uv.x+8*uv.y);
}
return saturate(detail);
"""


def _material(key, rgb=None, roughness=.68, texture=None):
    name, folder = "M_" + key, ASSETS + "/Materials"
    path = folder + "/" + name
    lib, edit = unreal.EditorAssetLibrary, unreal.MaterialEditingLibrary
    if lib.does_asset_exist(path):
        mat = lib.load_asset(path)
        if not isinstance(mat, unreal.Material) or lib.get_metadata_tag(mat, "PilotGenerator") != name:
            raise RuntimeError(f"Unmanaged material at {path}")
        edit.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, folder, unreal.Material, unreal.MaterialFactoryNew())
        if not mat:
            raise RuntimeError(f"Cannot create {path}")
    mat.set_editor_property("two_sided", False)
    if key.startswith("Foliage") or key == "Timber":
        _optional(mat, "used_with_instanced_static_meshes", True)

    def node(kind, x, y, **properties):
        expr = edit.create_material_expression(mat, getattr(unreal, "MaterialExpression"+kind), x, y)
        for prop, value in properties.items():
            expr.set_editor_property(prop, value)
        return expr

    def wire(src, dest, pin):
        if not edit.connect_material_expressions(src, "", dest, pin):
            raise RuntimeError(f"{path}: cannot connect {pin}")

    prop = unreal.MaterialProperty

    def save(color, rough, finish):
        for expr, dest in ((color, prop.MP_BASE_COLOR), (rough, prop.MP_ROUGHNESS), finish):
            if not edit.connect_material_property(expr, "", dest):
                raise RuntimeError(f"{path}: failed to connect {dest}")
        edit.recompile_material(mat)
        lib.set_metadata_tag(mat, "PilotGenerator", name)
        if not lib.save_loaded_asset(mat, False):
            raise RuntimeError(f"Could not save {path}")
        return mat

    if key == "SurvivalTint":
        edit.set_material_usage(mat, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
        color = node("VectorParameter", -400, -240, parameter_name=unreal.Name("Color"),
                     default_value=unreal.LinearColor(.35, .35, .35, 1.))
        rough = node("ScalarParameter", -400, 0, parameter_name=unreal.Name("Roughness"),
                     default_value=roughness)
        metal = node("ScalarParameter", -400, 200, parameter_name=unreal.Name("Metallic"),
                     default_value=.08)
        return save(color, rough, (metal, prop.MP_METALLIC))

    specular = node("Constant", -300, 410, r=.25), prop.MP_SPECULAR
    if key == "GemenosTerrain":
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", unreal.Name("P"))
        detail = node("Custom", -830, 0, inputs=[pin], code=_TERRAIN_DETAIL,
                      output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT1)
        wire(node("WorldPosition", -1250, 0), detail, "P")
        variation = node("LinearInterpolate", -560, -150, const_a=.85, const_b=1.12)
        rough = node("LinearInterpolate", -560, 150, const_a=.95, const_b=.78)
        wire(detail, variation, "Alpha")
        wire(detail, rough, "Alpha")
        color = node("Multiply", -300, -330)
        wire(node("TextureSample", -830, -360, texture=texture), color, "A")
        wire(variation, color, "B")
        return save(color, rough, specular)

    color = node("Constant3Vector", -830, -360, constant=_linear(rgb))
    if key.startswith("Foliage"):
        # Keep crowns varied even with one draw batch per mesh/material.
        variation = node("Multiply", -440, -300, const_b=.32)
        wire(node("PerInstanceRandom", -840, -90), variation, "A")
        value = node("Add", -260, -210, const_b=.84)
        wire(variation, value, "A")
        leaves = node("Multiply", -80, -330)
        wire(color, leaves, "A")
        wire(value, leaves, "B")
        color = leaves
    else:
        position = node("WorldPosition", -1250, 0)
        code = "return tint;"
        inputs = {"Albedo": color}
        if key.startswith("Wall") or key.startswith("Roof"):
            relative = node("Subtract", -830, 0)
            wire(position, relative, "A")
            wire(node("ActorPositionWS", -1250, 200), relative, "B")
            position = relative
            inputs["N"] = node("PixelNormalWS", -830, 230)
            code = _WALL if key.startswith("Wall") else _ROOF
        inputs["P"] = position
        pins = []
        for label in inputs:
            pin = unreal.CustomInput()
            pin.set_editor_property("input_name", unreal.Name(label))
            pins.append(pin)
        color = node("Custom", -440, -300, inputs=pins, code=_GRAIN+code,
                     output_type=unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        for label, src in inputs.items():
            wire(src, color, label)

    return save(color, node("Constant", -300, 240, r=roughness), specular)


def _spawn(actors, cls, label, folder, xyz=(0, 0, 0), yaw=0., pitch=0., tags=()):
    rotation = unreal.Rotator(roll=0., pitch=pitch, yaw=yaw)
    actor = actors.spawn_actor_from_class(cls, unreal.Vector(*xyz), rotation)
    if not actor:
        raise RuntimeError(f"Could not spawn {label}")
    actor.set_actor_label("GemenosPilot_" + label)
    actor.set_folder_path("GemenosPilot/" + folder)
    existing = list(actor.get_editor_property("tags"))
    actor.set_editor_property("tags", existing + [unreal.Name(t) for t in (gp.TAG, *tags)])
    return actor


def _configure_mesh(comp, materials):
    if hasattr(comp, "configure_material_set"):
        comp.configure_material_set(materials)
    else:
        for i, material in enumerate(materials):
            comp.set_material(i, material)
    comp.set_collision_profile_name("BlockAll")
    if hasattr(comp, "enable_complex_as_simple_collision"):
        comp.enable_complex_as_simple_collision()
    else:
        comp.set_complex_as_simple_collision_enabled(True, True)


def _surface_mesh(actors, spec, material, folder):
    actor = _spawn(actors, unreal.DynamicMeshActor, spec["name"], folder,
                   tags=("surface="+spec["surface"], "aoi="+AOI))
    comp = actor.dynamic_mesh_component
    mesh = comp.get_dynamic_mesh()
    buffers = unreal.GeometryScriptSimpleMeshBuffers()
    buffers.vertices = [unreal.Vector(*v) for v in spec["vertices"]]
    buffers.triangles = [unreal.IntVector(*t) for t in spec["triangles"]]
    if "uv" in spec:
        buffers.uv0 = [unreal.Vector2D(*p) for p in spec["uv"]]
        buffers.normals = [unreal.Vector(*v) for v in spec["normals"]]
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers)
    if "normals" not in spec:
        unreal.GeometryScript_Normals.set_per_vertex_normals(mesh)
    _configure_mesh(comp, [material])


def _spawn_terrain_mesh(actors, hf, grid, material):
    info = dict(grid=[hf.res, hf.res], verts=0, tris=0, sections=0)
    for tile in gp.terrain_tiles(hf, grid):
        _surface_mesh(actors, tile, material, "Terrain")
        info["sections"] += 1
        info["verts"] += len(tile["vertices"])
        info["tris"] += len(tile["triangles"])
    return info


def _foliage_transforms(plants):
    """Engine primitives are 100 cm across with centred pivots."""
    groups = defaultdict(list)
    for kind, (x, y, z), yaw, scale in plants:
        angle = math.radians(yaw)
        c, s = math.cos(angle), math.sin(angle)

        def part(material, dx, dy, dz, sx, sy, sz):
            pos = (x+(dx*c-dy*s)*scale, y+(dx*s+dy*c)*scale, z+dz*scale)
            groups[material].append(unreal.Transform(
                location=unreal.Vector(*pos), rotation=unreal.Rotator(yaw=yaw),
                scale=unreal.Vector(sx*scale, sy*scale, sz*scale)))

        if kind == "pine":
            part("Bark", 0, 0, 290, .39, .39, 6.6)
            # Uneven umbrella with a high leader and a lower windward lobe.
            part("Pine", -92, 32, 570, 4.7, 3.8, 2.7)
            part("Pine", 112, -31, 642, 4.9, 4.2, 3.3)
            part("Pine", 22, 74, 735, 3.8, 3.2, 2.5)
            part("Pine", 20, -151, 557, 3.2, 3.4, 2.4)
        elif kind == "cypress":
            part("Bark", 0, 0, 140, .3, .3, 3.4)
            part("Pine", 0, 0, 430, 2.15, 1.82, 7.3)
            part("Pine", 12, 0, 732, 1.38, 1.27, 5.9)
        else:
            part("Scrub", 0, 0, 39, 1.75, 1.34, 1.46)
            part("Scrub", 62, -24, 24, 1.26, 1.2, 1.08)
            part("Scrub", -55, 22, 21, 1.12, 1., .94)
    return groups


def _pallets(placements):
    # Loot uses a bottom pivot 40 cm above the terrain. Three timber stringers
    # penetrate the slope and support a slatted deck exactly at the pivot.
    for spec in placements:
        if "kind" not in spec:
            continue
        x, y, z = spec["location"]
        width = 126 if spec["kind"] == "weapon" else 86
        for side in (-1, 0, 1):
            yield unreal.Transform(location=unreal.Vector(x+side*width*.39, y, z-33),
                                   scale=unreal.Vector(.12, .64, .56))
        for board in range(-2, 3):
            yield unreal.Transform(location=unreal.Vector(x, y+board*13, z-2.5),
                                   scale=unreal.Vector(width/100, .12, .05))


def _spawn_instances(actors, plants, materials, loot):
    # Instance components added through the subobject subsystem persist in the map.
    host = _spawn(actors, unreal.Actor, "Vegetation", "Foliage")
    subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    root = subsystem.k2_gather_subobject_data_for_instance(host)[0]
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    counts = {}
    groups = _foliage_transforms(plants)
    if loot:
        groups["Timber"] = list(_pallets(loot))
    for key, transforms in groups.items():
        params = unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.InstancedStaticMeshComponent)
        handle, failure = subsystem.add_new_subobject(params)
        if str(failure):
            raise RuntimeError(f"Cannot create {key} instances: {failure}")
        comp = lib.get_object(lib.get_data(handle))
        shape = {"Bark": "Cylinder", "Timber": "Cube"}.get(key, "Sphere")
        mesh = unreal.EditorAssetLibrary.load_asset(f"/Engine/BasicShapes/{shape}.{shape}")
        if not mesh:
            raise RuntimeError(f"Missing engine {shape}")
        comp.set_static_mesh(mesh)
        comp.set_material(0, materials[key if key == "Timber" else "Foliage_"+key])
        comp.set_collision_profile_name("BlockAll" if key in {"Bark", "Timber"} else "NoCollision")
        if key == "Scrub" and hasattr(comp, "set_cull_distances"):
            comp.set_cull_distances(35000, 45000)
        comp.add_instances(transforms, False, True, False)
        counts[key] = comp.get_instance_count()
        if counts[key] != len(transforms):
            raise RuntimeError(f"Lost {key} instances")
    return counts


def _lighting(actors, z):
    def light(cls, name, height=0, **angles):
        return _spawn(actors, cls, name, "Lighting", (0, 0, height),
                      tags=("GemenosPilot_"+name,), **angles)

    sun = light(unreal.DirectionalLight, "Sun", 50000, pitch=-38., yaw=-42.).light_component
    sun.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.set_intensity(5.2)
    sun.set_light_color(unreal.LinearColor(1., .95, .86, 1.))
    sun.set_editor_property("atmosphere_sun_light", True)
    sun.set_editor_property("cast_shadows", True)
    light(unreal.SkyAtmosphere, "SkyAtmosphere")
    cloud = getattr(unreal, "VolumetricCloud", None)
    if cloud:
        light(cloud, "VolumetricCloud")
    else:
        unreal.log_warning("GemenosPilot: VolumetricCloud class unavailable")
    sky = light(unreal.SkyLight, "SkyLight", 50000).light_component
    sky.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky.set_intensity(1.)
    sky.set_editor_property("real_time_capture", True)

    fog = light(unreal.ExponentialHeightFog, "HeightFog", z).component
    fog.set_mobility(unreal.ComponentMobility.MOVABLE)
    fog.set_editor_property("fog_density", .008)
    fog.set_editor_property("start_distance", 5000.)
    _optional(fog, "fog_inscattering_luminance", unreal.LinearColor(.49, .45, .40, 1.))
    volume = light(unreal.PostProcessVolume, "PostProcess", z)
    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    for field, value in (("auto_exposure_min_brightness", .4), ("auto_exposure_max_brightness", 1.6)):
        settings.set_editor_property(field, value)
        settings.set_editor_property("override_"+field, True)
    volume.set_editor_property("settings", settings)


def _spawn_gameplay(actors, start, placements):
    _spawn(actors, unreal.PlayerStart, "PlayerStart", "Gameplay", start["location"], start["yaw"])
    counts = Counter()
    classes = {}
    director = dict(cls="SurvivalWorldDirector", location=(0, 0, 0))
    for spec in [director, *placements]:
        name = spec["cls"]
        if name not in classes:
            try:
                classes[name] = unreal.load_class(None, "/Script/SurvivalGame."+name)
            except Exception as exc:
                unreal.log_warning(f"GemenosPilot: loading {name} failed: {exc}")
                classes[name] = None
            if not classes[name]:
                unreal.log_warning(f"GemenosPilot: skipping unavailable {name}")
        if not classes[name]:
            continue
        label = "WorldDirector" if spec is director else f"{name[8:]}_{spec['uid']}"
        tags = ["loot_kind="+spec["kind"]] if "kind" in spec else []
        actor = _spawn(actors, classes[name], label, "Gameplay", spec["location"], tags=tags)
        counts[name] += 1
        if spec is director or name == "SurvivalInfectedEnemy":
            continue
        component_type = getattr(unreal, "SurvivalInteractableComponent", None)
        component = actor.get_component_by_class(component_type) if component_type else None
        if component is None:
            component = getattr(actor, "interactable", None)
        if component is None:
            unreal.log_warning(f"GemenosPilot: no Interactable on {label}")
            continue
        component.set_editor_property("stable_id", spec["uid"])
        if "shelter" in spec:
            component.set_editor_property("shelter_id", spec["shelter"])
    return dict(counts)


def _analyze_slope_roof_edges(bundle):
    doc = json.loads((Path(bundle) / "buildings_3d.json").read_text(encoding="utf-8"))
    rows = doc.get("buildings", [])
    sloped = 0
    raised_eave = 0
    max_slope_span = 0.0
    min_wall_h = 1e9
    for b in rows:
        gmin = b.get("ground_min_z_m", b.get("base_z_m", 0.0))
        gmax = b.get("ground_max_z_m", gmin)
        span = max(0.0, gmax - gmin)
        if span > 0.5:
            sloped += 1
        if span > max_slope_span:
            max_slope_span = span
        eave = b.get("eave_z_m", gmax + 3.0)
        uphill_wall = eave - gmax
        if uphill_wall < min_wall_h:
            min_wall_h = uphill_wall
        if gmax > gmin and abs(uphill_wall - 2.2) < 0.05:
            raised_eave += 1
    return {
        "total_buildings_3d": len(rows),
        "sloped_gt_0p5m": sloped,
        "max_ground_span_m": round(max_slope_span, 2),
        "min_uphill_wall_m": round(min_wall_h, 3) if rows else None,
        "raised_eave_count": raised_eave,
    }


def main():
    bundle = gp.DEFAULT_BUNDLE

    def read(name):
        return json.loads((bundle / (name+".json")).read_bytes())

    # Preflight including cached geometry before editing the map.
    manifest = gp.load_manifest(bundle)
    plan = gp.plan_import(bundle, AOI)
    hf = gp.Terrain(bundle, manifest, AOI, TERRAIN_STRIDE)
    rows = bs.load_buildings_3d(bundle)["buildings"]
    cached = os.environ.get("GEMENOS_SHELLS_PLAN_JSON")
    try:
        shells = json.loads(Path(cached).read_bytes()) if cached else bs.plan_shells(bundle, AOI)
    except ModuleNotFoundError as exc:
        raise RuntimeError("Export building_shells.plan_shells(bundle, 'surround') as JSON with "
                           "Shapely and set GEMENOS_SHELLS_PLAN_JSON to that file") from exc
    bs.prepare_shells(shells, rows, plan["buildings"], hf)
    ecology, roads = read("ecology_zones"), read("roads_trails")
    grid = ecology["surface_grid"]
    start = gp.village_start(rows, roads, hf)
    gameplay = gp.gameplay_plan(rows, roads, ecology, read("waterways"), hf, start)
    masks = gp.terrain_masks(bundle, manifest)
    plants = gp.scatter_foliage(rows, roads, masks, grid, hf, start)
    ribbons = gp.road_ribbons(roads, hf)
    texture = _texture(gp.terrain_albedo(masks, grid))
    materials = {name: _material(name, *args) for name, args in PALETTE.items()}
    terrain_material = _material("GemenosTerrain", texture=texture)
    _material("SurvivalTint")

    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    # Keep the last saved level on disk until the entire replacement succeeds.
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        if not levels.load_level(MAP_PATH):
            raise RuntimeError(f"Cannot load {MAP_PATH}")
        for actor in actors.get_all_level_actors():
            if (actor.get_actor_label() in {"GemenosPilot_Sun", "GemenosPilot_SkyLight",
                                            "GemenosPilot_SkyAtmosphere", "GemenosPilot_HeightFog",
                                            "GemenosPilot_PlayerStart"}
                    and gp.TAG not in map(str, actor.tags)):
                # Original builder didn't tag lighting or PlayerStart.
                if not actors.destroy_actor(actor):
                    raise RuntimeError("Cannot remove legacy pilot actor")
    elif not levels.new_level(MAP_PATH):
        raise RuntimeError(f"Cannot create {MAP_PATH}")

    def landscape(spec, ue):
        ue.log(f"Native Landscape reference: {spec['heightmap']} at {spec['location']}, scale {spec['scale']}")
        return actors.spawn_actor_from_class(ue.Actor, ue.Vector(*spec["location"]))

    # Keep tables, landmarks and metadata. No OBB cubes or debug splines.
    pilot = gp.apply_plan(dict(plan, buildings=[], roads=[]), unreal, True, landscape)
    terrain = _spawn_terrain_mesh(actors, hf, grid, terrain_material)
    for surface, ribbon in ribbons.items():
        _surface_mesh(actors, ribbon, materials["Road_"+surface.title()], "Roads")
    shell_info = bs.apply_shells(shells, unreal, materials=(
        [materials[key] for key in WALLS], materials["Roof_Terracotta"]), configure=_configure_mesh)
    _lighting(actors, start["location"][2]-115)
    counts = _spawn_gameplay(actors, start, gameplay)
    instances = _spawn_instances(actors, plants, materials,
                                 gameplay if counts.get("SurvivalLootContainerActor") else [])
    if not levels.save_current_level():
        raise RuntimeError(f"Cannot save {MAP_PATH}")
    summary = dict(map_path=MAP_PATH, aoi=AOI, pilot_import=pilot, building_shells=shell_info,
                   shells_with_collision=shell_info["spawned"], terrain_proxy=terrain,
                   roads={k: len(v["ids"]) for k, v in ribbons.items()}, plants=len(plants),
                   mesh_instances=instances, gameplay=counts, player_start_cm=start["location"],
                   yaw=start["yaw"], slope_roof_check=_analyze_slope_roof_edges(bundle), level_saved=True)
    unreal.log("=== BUILD_GEMENOS_SUMMARY ===")
    unreal.log(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
