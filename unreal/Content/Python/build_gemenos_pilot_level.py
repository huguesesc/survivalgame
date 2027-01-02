"""Rebuild /Game/Maps/Gemenos_Pilot in the UE 5.5 Python commandlet.

UnrealEditor-Cmd.exe unreal/SurvivalGame.uproject -run=pythonscript -script=unreal/Content/Python/build_gemenos_pilot_level.py -unattended -nop4 -nosplash

Set GEMENOS_SHELLS_PLAN_JSON to a surround plan exported by building_shells.plan_shells
when the editor's embedded Python lacks Shapely. Existing Package 22 plans work too.
"""
import hashlib
import json
import math
import os
import random
import sys
from collections import Counter, defaultdict
from pathlib import Path

import unreal

ROOT = Path(__file__).resolve().parents[3]
if str(ROOT / "tools") not in sys.path:
    sys.path.insert(0, str(ROOT / "tools"))

from ue_importer import building_shells as bs, import_gemenos_pilot as gp  # noqa: E402

from assets import fetch_free_assets as ph  # noqa: E402

FREE = "/Game/FreeAssets"
MAP_PATH = "/Game/Maps/Gemenos_Pilot"
ASSETS = "/Game/GemenosPilot"
AOI = "surround"
TERRAIN_STRIDE = 2
WALLS = ("Wall_Ochre", "Wall_Cream", "Wall_Limestone", "Wall_PaleTerracotta")
PALETTE = {
    "Wall_Ochre": ("D4A86A", .85), "Wall_Cream": ("E6DCC8", .85),
    "Wall_Limestone": ("CFC6B4", .85), "Wall_PaleTerracotta": ("C99778", .85),
    "Shutter": ("29443D", .73), "ShutterBlue": ("37485A", .73),
    "Joinery": ("473225", .81), "Frame": ("D4C7AA", .76),
    "Pane": ("263537", .22), "Stone": ("A4957E", .91), "Kerb": ("A8A092", .88),
    "Roof_Terracotta": ("A65438", .78),
    "Road_Asphalt": ("36383B", .82), "Road_Gravel": ("9B8D78", .92),
    "Foliage_Pine": ("2D4A28", .88), "Foliage_Bark": ("5A4332", .9),
    "Foliage_Scrub": ("556638", .9), "Timber": ("886344", .86),
}

# Facade boxes share one map-wide cap. Distances from spawn are in cm.
TRIM_BUDGET = 18000
TRIM_DETAIL, TRIM_FULL, TRIM_STREET = 6000, 28000, 42000
SMALL_TRIM = ("Frame", "Mullion")
TRIM = {*SMALL_TRIM, "Pane", "Joinery", "Shutter", "ShutterBlue", "Stone",
        "Roof_Terracotta", "Roof_Weathered"}
PLANTS = {*ph.FOLIAGE, "Pine", "Bark", "Scrub"}

# Instance cull start/end in cm. Anything unlisted uses 240/300 m.
CULL = {
    "grass_medium_01": (2200, 3500), "fern_02": (3000, 4500),
    **dict.fromkeys(("didelta_spinosa", "Scrub"), (6000, 9500)),
    **dict.fromkeys(ph.ROCKS, (14000, 22000)),
    **dict.fromkeys((*ph.FOLIAGE[:3], "Pine", "Bark"), (32000, 50000)),
    **dict.fromkeys(TRIM, (24000, 32000)),
    **dict.fromkeys(SMALL_TRIM, (7000, 10000)),
}
NO_SHADOW = TRIM | {"grass_medium_01", "fern_02", "didelta_spinosa", "Scrub", "Kerb", "Timber",
                    "fire_hydrant", "modular_chainlink_fence", *ph.LOOT}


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
# Each metre of kerb weathers differently and stays below the stone's clean albedo.
_KERB = """
float2 stone = floor(P.xy / 100.0);
return tint * lerp(.58, .82, frac(sin(dot(stone, float2(12.9898, 78.233))) * 43758.5453));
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
    if key in PALETTE:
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
        code = _KERB if key == "Kerb" else "return tint;"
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
    else:
        buffers.uv0 = [unreal.Vector2D(x/100, y/100) for x, y, _ in spec["vertices"]]
    if "normals" in spec:
        buffers.normals = [unreal.Vector(*v) for v in spec["normals"]]
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers)
    if "normals" not in spec:
        unreal.GeometryScript_Normals.set_per_vertex_normals(mesh)
    _configure_mesh(comp, [material])


def _shading_normal(hf, x, y, reach=24):
    """Slope over 48 m. Adjacent survey samples are stepped and would stripe hillsides."""
    x, y = x/100, -y/100
    n = ((hf.sample(x-reach, y)-hf.sample(x+reach, y))/(2*reach),
         (hf.sample(x, y+reach)-hf.sample(x, y-reach))/(2*reach), 1)
    length = math.hypot(*n)
    return tuple(v/length for v in n)


def _spawn_terrain_mesh(actors, hf, grid, material):
    info = dict(grid=[hf.res, hf.res], verts=0, tris=0, sections=0)
    for tile in gp.terrain_tiles(hf, grid):
        tile["normals"] = [_shading_normal(hf, x, y) for x, y, _ in tile["vertices"]]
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


def _free(path):
    path = FREE + "/" + path
    lib = unreal.EditorAssetLibrary
    return lib.load_asset(path) if lib.does_asset_exist(path) else None


def _road_sections(ribbons, roads):
    """Reuse the clipped junction triangulation. Redistribute faces without overlap."""
    yield "gravel", ribbons["gravel"]
    asphalt = ribbons["asphalt"]
    service = gp.road_clearance([r for r in roads if r["kind"] == "service"], .05)
    sections = {key: dict(vertices=[], triangles=[], surface="asphalt", name="Roads_"+key)
                for key in ("asphalt", "patched")}
    indices = defaultdict(dict)
    for tri in asphalt["triangles"]:
        x, y, _ = (sum(axis)/3 for axis in zip(*(asphalt["vertices"][i] for i in tri)))
        key = "patched" if service.blocked((x/100, -y/100)) else "asphalt"
        section, index = sections[key], indices[key]
        for i in tri:
            if i not in index:
                index[i] = len(index)
                section["vertices"].append(asphalt["vertices"][i])
        section["triangles"].append(tuple(index[i] for i in tri))
    for key, section in sections.items():
        if section["triangles"]:
            yield key, section


def _world_materials(masks, grid):
    def instance(key):
        return _free("Materials/MI_" + key)

    preferred = {key: key for key in WALLS}
    preferred.update(Roof_Terracotta="clay_roof_tiles", Road_Asphalt="asphalt_01",
                     Road_Gravel="bicolour_gravel", Stone="byzantine_stone_wall")
    mats = {}
    for key, args in PALETTE.items():
        mat = instance(preferred[key]) if key in preferred else None
        mats[key] = mat or _material(key, *args)
    mats["Roof_Weathered"] = instance("clay_roof_tiles_02") or mats["Roof_Terracotta"]
    mats["Road_Patched"] = instance("asphalt_04") or mats["Road_Asphalt"]
    mats["Mullion"] = mats["Frame"]
    terrain = _free("Materials/M_GemenosTerrain_Auto")
    if not terrain:
        terrain = _material("GemenosTerrain", texture=_texture(gp.terrain_albedo(masks, grid)))
    return mats, terrain


def _box(groups, key, xyz, size, yaw, pitch=0.):
    groups[key].append(unreal.Transform(location=unreal.Vector(*xyz),
                       rotation=unreal.Rotator(yaw=yaw, pitch=pitch),
                       scale=unreal.Vector(*(side/100 for side in size))))


def _adjoining_eaves(rows):
    """Return a lookup for the highest eave, in cm, of any building covering a point."""
    cells = defaultdict(list)
    for row in rows:
        xs, ys = zip(*row["footprint"][0])
        edges = [edge for ring in row["footprint"] for edge in zip(ring, ring[1:]+ring[:1])]
        for i in range(math.floor(min(xs)/32), math.floor(max(xs)/32)+1):
            for j in range(math.floor(min(ys)/32), math.floor(max(ys)/32)+1):
                cells[i, j].append((edges, 100*row["eave_z_m"]))

    def covers(edges, x, y):
        return sum((b > y) != (d > y) and x < a+(y-b)*(c-a)/(d-b) for (a, b), (c, d) in edges) % 2

    return lambda x, y: max((eave for edges, eave in cells.get((x//32, y//32), ())
                             if covers(edges, x, y)), default=-math.inf)


def _facades(groups, shells, start, hf, roads, rows):
    """Dress actual shell edges, nearest buildings first, within TRIM_BUDGET.

    Full joinery near spawn, windows and chimneys to TRIM_FULL, then only
    street-facing walls to TRIM_STREET. Windows buried in an adjoining terraced house are skipped.
    """
    def distance(spec):
        vertices = spec["vertices_cm"]
        return min(math.dist(p[:2], start["location"][:2]) for p in vertices[:len(vertices)//2])

    streets = gp.road_clearance([r for r in roads if gp.road_width(r["kind"]) >= 3.5], 5)
    eaves = _adjoining_eaves(rows)
    placed = 0
    for away, spec in sorted(((distance(s), s) for s in shells), key=lambda pair: pair[0]):
        if away > TRIM_STREET:
            break
        trim = _facade(spec, hf, streets, eaves, away)
        size = sum(map(len, trim.values()))
        if placed + size > TRIM_BUDGET:
            unreal.log_warning(f"GemenosPilot: trim budget reached {away/100:.0f} m from spawn")
            break
        placed += size
        for key, transforms in trim.items():
            groups[key].extend(transforms)
    return placed


def _facade(spec, hf, streets, eaves, away):
    groups = defaultdict(list)
    detail = away <= TRIM_DETAIL
    vertices = spec["vertices_cm"]
    n = len(vertices)//2
    variant = bs.wall_index(spec["id"])
    shutters = ("Shutter", "ShutterBlue")[variant % 2]
    roof = ("Roof_Terracotta", "Roof_Weathered")[bs.wall_index("roof/"+spec["id"]) % 2]
    edges = []
    # The upward vertical edge precedes the second eave vertex in the
    # positive-volume source triangles. Its left normal points outside.
    for i, j, k in spec["triangles"]:
        if i < n <= j and k >= n:
            a, b = vertices[j], vertices[k]
            edges.append((math.dist(a[:2], b[:2]), a, b))
    door = chimney = False
    for length, (x, y, z), (u, v, w) in sorted(edges, reverse=True):
        if length < (30 if detail else 235):
            continue
        dx, dy = (u-x)/length, (v-y)/length
        yaw = math.degrees(math.atan2(dy, dx))

        def block(key, along, out, height, width, depth, tall, pitch=0.):
            _box(groups, key, (x+dx*along-dy*out, y+dy*along+dx*out, height),
                 (width, depth, tall), yaw, pitch)

        mid = length/2
        if not chimney and length >= 400 and spec["roof_type"] != "flat":
            top = max(p[2] for p in vertices[n:])
            block("Stone", length*.34, -85, (min(z, w)+top)/2+22, 53, 49, top-min(z, w)+110)
            block(roof, length*.34, -85, top+84, 72, 67, 14)
            chimney = True
        # Probe 4 m out from the wall.
        if away > TRIM_FULL and not streets.blocked(((x+dx*mid-dy*400)/100, -(y+dy*mid+dx*400)/100)):
            continue
        if detail:
            block(roof, mid, 14, (z+w)/2-5, math.hypot(length, w-z)+28, 38, 13,
                  math.degrees(math.atan2(w-z, length)))
            # Short stone sections step with the grade and keep masonry at
            # approximately the same texel density as on a one-metre cube.
            segments = math.ceil(length/115)
            for i in range(segments):
                t = length*(i+.5)/segments
                ground = 100*hf.sample((x+dx*t)/100, -(y+dy*t)/100)
                block("Stone", t, 3, ground+7, length/segments, 16, 86)
        if length < 235:
            continue
        bays = max(1, int(length/(312 if detail else 400)))
        for i in range(bays):
            t = (i+.5)*length/bays
            ground = 100*hf.sample((x+dx*t)/100, -(y+dy*t)/100)
            ceiling = z+(w-z)*t/length
            neighbour = eaves((x+dx*t-dy*60)/100, -(y+dy*t+dx*60)/100)
            for floor in range(min(5, max(0, int((ceiling-ground+35)/285)))):
                base = ground + floor*285
                if base+149 < neighbour:
                    continue
                if not door and floor == 0:
                    block("Frame", t, 9, base+110, 134, 12, 226)
                    block("Joinery", t, 17, base+104, 108, 8, 208)
                    if detail:
                        block("Stone", t, 23, base+5, 147, 55, 16)
                        block("Mullion", t+38, 23, base+95, 12, 5, 5)
                    door = True
                    continue
                # One slab behind the window reads as both open shutters.
                block(shutters, t, 6, base+149, 216, 10, 142)
                block("Pane", t, 12, base+149, 96, 5, 131)
                if detail:
                    block("Frame", t, 7, base+149, 113, 12, 147)
                    block("Mullion", t, 15, base+149, 4, 4, 134)
                    block("Mullion", t, 15, base+165, 99, 4, 4)
                    block("Frame", t, 10, base+73, 127, 28, 9)
    return groups


def _fit(mesh, xyz, yaw, size, vertical=False, narrow=1.):
    """Centre offset FBX pivots and ground the transformed bounds in UE cm."""
    bounds = mesh.get_bounding_box()
    lo, hi = bounds.min, bounds.max
    extent = hi.z-lo.z if vertical else max(hi.x-lo.x, hi.y-lo.y)
    if not vertical and hi.y-lo.y > hi.x-lo.x:
        yaw += 90
    scale = size/max(.01, extent)
    sx = sy = scale*narrow
    angle = math.radians(yaw)
    c, s = math.cos(angle), math.sin(angle)
    x, y = (lo.x+hi.x)*sx/2, (lo.y+hi.y)*sy/2
    pos = xyz[0]-x*c+y*s, xyz[1]-x*s-y*c, xyz[2]-lo.z*scale
    return unreal.Transform(location=unreal.Vector(*pos), rotation=unreal.Rotator(yaw=yaw),
                            scale=unreal.Vector(sx, sy, scale))


def _roadside(roads, start, hf, houses, occupied):
    """Yield props and raised kerb segments. Leave gaps across intersecting roads."""
    streets = []
    for road in roads:
        width = gp.road_width(road["kind"])
        points = list(gp.road_samples(road))
        if any(math.dist(p, start["xy"]) < 200 for p in points):
            streets.append((width, points))
    index = 0
    for width, points in streets:
        if width < 3.5:
            continue
        edges = list(gp._ribbon_edges(points, width/2+.1))
        others = [(a, b, w/2) for w, pts in streets if pts is not points
                  for a, b in zip(pts, pts[1:]) if math.dist(a, start["xy"]) < 200]

        def junction(p, radius):
            for (x, y), (u, v), half in others:
                if abs(p[0]-x) > 13 or abs(p[1]-y) > 13:
                    continue
                dx, dy = u-x, v-y
                t = max(0., min(1., ((p[0]-x)*dx+(p[1]-y)*dy)/(dx*dx+dy*dy)))
                if math.hypot(p[0]-x-t*dx, p[1]-y-t*dy) < half+radius:
                    return True
            return False

        for i, (a, b) in enumerate(zip(points, points[1:])):
            if math.dist(a, start["xy"]) > 190:
                continue
            length = math.dist(a, b)
            dx, dy = (b[0]-a[0])/length, (b[1]-a[1])/length
            for side, sign in enumerate((1, -1)):
                p, q = edges[i][side], edges[i+1][side]
                edge = math.dist(p, q)
                mid = ((p[0]+q[0])/2, (p[1]+q[1])/2)
                if edge < .3 or math.dist(mid, start["xy"]) > 180 or junction(mid, edge*.45):
                    continue
                yaw = math.degrees(math.atan2(p[1]-q[1], q[0]-p[0]))
                rise = hf.sample(*q)-hf.sample(*p)
                # Road surfaces sit 14 cm above the terrain, so the top is 12 cm above the road.
                yield "Kerb", gp.to_ue(*mid, hf.sample(*mid)+.10), yaw, (
                    math.hypot(edge, rise)*100, 21, 32), math.degrees(math.atan2(rise, edge))
                if (i+side*2) % 4:
                    continue
                key = ph.TOWN[index % len(ph.TOWN)]
                index += 1
                size = (490, 178, 295, 88, 435)[(index-1) % len(ph.TOWN)]
                radius = .55 if key in ("street_lamp_01", "fire_hydrant") else size/190
                pt = gp._along(mid, (dx, dy), 0, sign*(1.55 if key == "covered_car" else .85))
                if (math.dist(pt, start["xy"]) > 180 or occupied.blocked(pt) or houses.blocked(pt)
                        or junction(pt, radius)):
                    continue
                ends = [gp._along(pt, (dx, dy), d) for d in (-radius, radius)]
                if any(houses.blocked(e) or occupied.blocked(e) or
                       abs(hf.sample(*pt)-hf.sample(*e)) > .2 for e in ends):
                    continue
                occupied.add([pt], radius+1.)
                yield key, gp.to_ue(*pt, hf.sample(*pt)-.03), yaw+180*side, size, 0.


def _understory(start, rows, roads, grid, hf, occupied):
    rng = random.Random(554)
    houses = gp.building_clearance(rows, .65)
    routes = gp.road_clearance(roads, .35)
    for count, reach, kinds in (
            (1800, 100, ("grass_medium_01", "grass_medium_01", "fern_02", "didelta_spinosa")),
            (2300, 270, ("grass_medium_01", "didelta_spinosa", *ph.ROCKS)),
            (3300, 950, ph.ROCKS)):
        for _ in range(count):
            angle = rng.uniform(-math.pi, math.pi)
            r = rng.uniform(5, reach)
            x, y = p = gp._along(start["xy"], (math.cos(angle), math.sin(angle)), r)
            if (not gp.inside(p, hf.bounds) or houses.blocked(p) or routes.blocked(p)
                    or occupied.blocked(p) or gp.zone_at(grid, x, y) in "AGS"):
                continue
            slope = math.hypot(hf.sample(x+1, y)-hf.sample(x-1, y),
                               hf.sample(x, y+1)-hf.sample(x, y-1)) / 2
            key = rng.choice(kinds)
            if key in ph.ROCKS:
                if slope < rng.uniform(.04, .36) and r > 100:
                    continue
                size = rng.uniform(45, 122 if r < 100 else 320)
                occupied.add([p], size/120)
                yield key, gp.to_ue(x, y, hf.sample(x, y)-size*.002), rng.uniform(-180, 180), size
            elif slope < .65:
                for _ in range(4 if key == "grass_medium_01" else 2):
                    q = x+rng.uniform(-.6, .6), y+rng.uniform(-.6, .6)
                    if houses.blocked(q) or routes.blocked(q) or occupied.blocked(q):
                        continue
                    width = 94 if key == "didelta_spinosa" else 56
                    yield key, gp.to_ue(*q, hf.sample(*q)-.025), rng.uniform(-180, 180), width*rng.uniform(.6, 1.4)


def _groves(plants, roads, start):
    """Keep at most 650 trees: around spawn, then in roadside and hillside groves."""
    roadside = gp.road_clearance(roads, 25)
    zones = defaultdict(list)
    for plant in plants:
        kind, (x, y, z), *_ = plant
        p = x/100, -y/100
        distance = math.dist(p, start["xy"])
        if kind == "scrub":
            zones["scrub" if distance < 900 else None].append(plant)
        elif distance < 350:
            zones["spawn"].append(plant)
        elif distance < 1200 and roadside.blocked(p):
            zones["road"].append(plant)
        elif distance < 900 and z > start["location"][2] + 700:
            zones["hill"].append(plant)
    rng = random.Random(555)
    kept = zones["scrub"] + zones["spawn"][:230]
    for zone, groves in (("road", 16), ("hill", 13)):
        pool = zones[zone]
        for _ in range(groves):
            if not pool:
                break
            seed = rng.choice(pool)[1]
            pool.sort(key=lambda plant: math.dist(plant[1][:2], seed[:2]))
            kept += pool[:14]
            del pool[:14]
    return kept


def _dressing(plants, loot, shells, rows, roads, grid, hf, start):
    groups = defaultdict(list)
    models = {key: mesh for key in ph.MODELS if (mesh := _free(f"Models/{key}/SM_{key}"))}
    _facades(groups, shells, start, hf, roads, rows)
    occupied = gp.Exclusions()
    occupied.add([start["xy"]], 5)
    houses = gp.building_clearance(rows, .8)
    routes = gp.road_clearance(roads, .1)
    groups["Timber"].extend(_pallets(loot))
    for spec in loot:
        if "kind" not in spec:
            continue
        x, y, _ = spec["location"]
        p = x/100, -y/100
        occupied.add([p], 1.55)
        # Keep the interactive actor's procedural lid, collision and ID clear.
        key = {"ammo": "ammo_box", "weapon": "old_military_crate"}.get(spec["kind"], "plastic_crate_01")
        if key in models:
            choices = ((r, a) for r in (1.15, 1.65, 2.15) for a in range(0, 360, 30))
            for distance, angle in choices:
                a = math.radians(angle)
                q = gp._along(p, (math.cos(a), math.sin(a)), distance)
                if not houses.blocked(q) and not routes.blocked(q) and math.dist(q, start["xy"]) > 4:
                    groups[key].append(_fit(models[key], gp.to_ue(*q, hf.sample(*q)), angle, 63))
                    occupied.add([q], .7)
                    break
    for key, pos, yaw, size, pitch in _roadside(roads, start, hf, houses, occupied):
        if key == "Kerb":
            _box(groups, key, pos, size, yaw, pitch)
        elif key == "modular_chainlink_fence" and key in models:
            # One upright panel is 0.93 x 2.37 m. Fit its height and chain three
            # along the road. Fitting its width made a 7.5 m tower.
            angle = math.radians(yaw)
            for offset in (-94, 0, 94):
                x, y = pos[0]+offset*math.cos(angle), pos[1]+offset*math.sin(angle)
                ground = gp.to_ue(x/100, -y/100, hf.sample(x/100, -y/100)-.03)
                groups[key].append(_fit(models[key], ground, yaw, 237, True))
        elif key in models:
            groups[key].append(_fit(models[key], pos, yaw, size, key in ("street_lamp_01", "fire_hydrant")))
    fallback = []
    for i, (kind, pos, yaw, scale) in enumerate(plants):
        key = {"pine": "island_tree_01" if i % 3 == 0 else "fir_tree_01",
               "cypress": "fir_sapling_medium", "scrub": "didelta_spinosa"}[kind]
        if key not in models:
            fallback.append((kind, pos, yaw, scale))
            continue
        height = {"pine": 1020, "cypress": 880, "scrub": 100}[kind]
        groups[key].append(_fit(models[key], pos, yaw, height*scale, True, .55 if kind == "cypress" else 1.))
        occupied.add([(pos[0]/100, -pos[1]/100)], .6)
    if fallback:
        groups.update(_foliage_transforms(fallback))
    if models:
        for key, pos, yaw, size in _understory(start, rows, roads, grid, hf, occupied):
            if key in models:
                groups[key].append(_fit(models[key], pos, yaw, size))
    return groups, models


def _spawn_instances(actors, groups, models, materials):
    host = _spawn(actors, unreal.Actor, "Vegetation", "Foliage")
    subsystem = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
    root = subsystem.k2_gather_subobject_data_for_instance(host)[0]
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    counts = {}
    for key, transforms in groups.items():
        if not transforms:
            continue
        params = unreal.AddNewSubobjectParams(parent_handle=root, new_class=unreal.HierarchicalInstancedStaticMeshComponent)
        handle, failure = subsystem.add_new_subobject(params)
        if str(failure):
            raise RuntimeError(f"Cannot create {key} instances: {failure}")
        comp = lib.get_object(lib.get_data(handle))
        mesh = models.get(key)
        if not mesh:
            shape = {"Bark": "Cylinder", "Pine": "Sphere", "Scrub": "Sphere"}.get(key, "Cube")
            mesh = unreal.EditorAssetLibrary.load_asset(f"/Engine/BasicShapes/{shape}.{shape}")
        if not mesh:
            raise RuntimeError(f"Missing mesh {key}")
        comp.set_static_mesh(mesh)
        if key not in models:
            comp.set_material(0, materials[key if key in materials else "Foliage_"+key])
        solid = key in ("Bark", "Timber", "covered_car", "painted_wooden_bench") or key in ph.ROCKS
        comp.set_collision_profile_name("BlockAll" if solid else "NoCollision")
        if key in NO_SHADOW:
            comp.set_cast_shadow(False)
        if key in TRIM or key in PLANTS:
            comp.set_editor_property("affect_distance_field_lighting", False)
        if key in TRIM:
            comp.set_editor_property("affect_dynamic_indirect_lighting", False)
        comp.set_cull_distances(*CULL.get(key, (24000, 30000)))
        comp.add_instances(transforms, False, True, False)
        counts[key] = comp.get_instance_count()
        if counts[key] != len(transforms):
            raise RuntimeError(f"Lost {key} instances")
    return counts


def _lighting(actors, z):
    def light(cls, name, height=0, **angles):
        return _spawn(actors, cls, name, "Lighting", (0, 0, height),
                      tags=("GemenosPilot_"+name,), **angles)

    sun = light(unreal.DirectionalLight, "Sun", 50000, pitch=-23., yaw=-42.).light_component
    sun.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.set_intensity(8.5)
    sun.set_light_color(_linear("FFE3B8"))
    sun.set_editor_property("atmosphere_sun_light", True)
    sun.set_editor_property("cast_shadows", True)
    _optional(sun, "cast_cloud_shadows", False)
    light(unreal.SkyAtmosphere, "SkyAtmosphere")
    cloud = getattr(unreal, "VolumetricCloud", None)
    if cloud:
        layer = light(cloud, "VolumetricCloud").get_component_by_class(unreal.VolumetricCloudComponent)
        for key in ("view_sample_count_scale", "shadow_view_sample_count_scale"):
            _optional(layer, key, .35)
    else:
        unreal.log_warning("GemenosPilot: VolumetricCloud class unavailable")
    sky = light(unreal.SkyLight, "SkyLight", 50000).light_component
    sky.set_mobility(unreal.ComponentMobility.MOVABLE)
    sky.set_intensity(1.45)
    sky.set_editor_property("real_time_capture", False)
    # The Editor labels this "Lower Hemisphere Is Solid Color".
    sky.set_editor_property("lower_hemisphere_is_black", False)

    fog = light(unreal.ExponentialHeightFog, "HeightFog", z).component
    fog.set_mobility(unreal.ComponentMobility.MOVABLE)
    fog.set_editor_property("fog_density", .00055)
    fog.set_editor_property("start_distance", 2500.)
    _optional(fog, "fog_inscattering_luminance", unreal.LinearColor(.50, .56, .62, 1.))
    fog.set_editor_property("enable_volumetric_fog", False)
    volume = light(unreal.PostProcessVolume, "PostProcess", z)
    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    grading = dict(auto_exposure_min_brightness=.25, auto_exposure_max_brightness=2.,
                   auto_exposure_bias=.25, white_temp=5950., film_slope=.88, film_toe=.55,
                   film_shoulder=.26, vignette_intensity=.22, bloom_intensity=.30,
                   color_contrast=unreal.Vector4(1.06, 1.06, 1.06, 1.),
                   color_saturation=unreal.Vector4(1., 1., 1., 1.045),
                   dynamic_global_illumination_method=unreal.DynamicGlobalIlluminationMethod.LUMEN,
                   reflection_method=unreal.ReflectionMethod.LUMEN)
    for field, value in grading.items():
        settings.set_editor_property(field, value)
        settings.set_editor_property("override_"+field, True)
    volume.set_editor_property("settings", settings)
    if not unreal.SystemLibrary.get_console_variable_int_value("r.Shadow.Virtual.Enable"):
        unreal.log_warning("Virtual Shadow Maps disabled by project or scalability settings")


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
    plants = _groves(gp.scatter_foliage(rows, roads, masks, grid, hf, start, 9000), roads, start)
    ribbons = gp.road_ribbons(roads, hf)
    materials, terrain_material = _world_materials(masks, grid)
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
    for surface, ribbon in _road_sections(ribbons, roads):
        _surface_mesh(actors, ribbon, materials["Road_"+surface.title()], "Roads")
    shell_info = bs.apply_shells(shells, unreal, materials=(
        [materials[key] for key in WALLS], [materials["Roof_Terracotta"], materials["Roof_Weathered"]]),
        configure=_configure_mesh)
    _lighting(actors, start["location"][2]-115)
    counts = _spawn_gameplay(actors, start, gameplay)
    loot = gameplay if counts.get("SurvivalLootContainerActor") else []
    groups, models = _dressing(plants, loot, shells["shells"], rows, roads, grid, hf, start)
    instances = _spawn_instances(actors, groups, models, materials)
    if not levels.save_current_level():
        raise RuntimeError(f"Cannot save {MAP_PATH}")
    summary = dict(map_path=MAP_PATH, aoi=AOI, pilot_import=pilot, building_shells=shell_info,
                   shells_with_collision=shell_info["spawned"], terrain_proxy=terrain,
                   roads={k: len(v["ids"]) for k, v in ribbons.items()}, plants=len(plants),
                   trim_instances=sum(instances.get(key, 0) for key in TRIM), trim_budget=TRIM_BUDGET,
                   mesh_instances=instances, gameplay=counts, player_start_cm=start["location"],
                   yaw=start["yaw"], slope_roof_check=_analyze_slope_roof_edges(bundle), level_saved=True)
    unreal.log("=== BUILD_GEMENOS_SUMMARY ===")
    unreal.log(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
