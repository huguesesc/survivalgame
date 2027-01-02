"""UE 5.5 Editor commandlet. Run after tools/assets/fetch_free_assets.py.

Use --force to rebuild generated packages. GEMENOS_ASSET_CACHE overrides the
default cache location. Neither the Editor nor the map builder needs network.
"""
import os
import struct
import sys
from collections import defaultdict
from pathlib import Path

import unreal

ROOT = Path(__file__).resolve().parents[3]
if str(ROOT / "tools") not in sys.path:
    sys.path.insert(0, str(ROOT / "tools"))
from assets import fetch_free_assets as ph  # noqa: E402

BASE = "/Game/FreeAssets"
MATS = BASE + "/Materials"
EDIT = unreal.MaterialEditingLibrary
LIB = unreal.EditorAssetLibrary
TINTS = {
    "Wall_Ochre": ("beige_wall_001", (1.09, .76, .47)),
    "Wall_Cream": ("white_stucco", (.86, .80, .68)),
    "Wall_Limestone": ("beige_wall_002", (.97, .94, .88)),
    "Wall_PaleTerracotta": ("white_stucco", (.93, .53, .35)),
}
# Multiplied onto the olive-brown leaf scans. Bark keeps its source color.
LEAF_TINTS = {"fir_tree_01": (.62, 1.12, .85), "fir_sapling_medium": (.62, 1.2, .9),
              "island_tree_01": (.68, 1., 1.5)}
# Weathered charcoal, multiplied onto both asphalt scans.
ROAD_TINT = (.38, .40, .44)
# The selected Blender FBXs contain alternative objects, some with overlapping
# LODs. Keep every component of one assembly before UE's combine-meshes pass.
VARIANTS = {
    "fir_tree_01": "_c_LOD0", "fir_sapling_medium": "_b_LOD0",
    "didelta_spinosa": "_medium_LOD2", "grass_medium_01": "_mid_a_LOD0",
    "fern_02": "_a", "boulder_01": "_LOD0", "old_military_crate": "_a",
    "modular_chainlink_fence": "modular_chainlink_fence", "fire_hydrant": "_aged",
}


def _variant_fbx(source, asset):
    """Filter binary FBX 7.4 object links in a derived copy. Preserve the signed cache.

    Only the Objects/Connections tables are interpreted. Keep other records and
    compressed vertex data byte-for-byte, relocating absolute node end offsets.
    """
    suffix = VARIANTS.get(asset)
    if not suffix:
        return source
    data = source.read_bytes()
    if not data.startswith(b"Kaydara FBX Binary") or struct.unpack_from("<I", data, 23)[0] != 7400:
        raise ValueError(f"{asset}: expected Poly Haven binary FBX 7.4")

    def nodes(start, limit):
        while start + 13 <= limit:
            end, _, size, length = struct.unpack_from("<IIIB", data, start)
            if not end:
                return
            props = start + 13 + length
            if not start < props <= props + size <= end <= limit:
                raise ValueError(f"Bad FBX record in {asset}")
            yield start, end, data[start+13:props], props, props+size
            start = end

    roots = list(nodes(27, len(data)))
    tables = {name: list(nodes(child, end)) for _, end, name, _, child in roots
              if name in (b"Objects", b"Connections")}
    objects, links, keep = {}, {}, set()
    for pos, _, kind, p, child in tables[b"Objects"]:
        if kind in (b"Model", b"Geometry"):
            uid = struct.unpack_from("<q", data, p+1)[0]
            objects[uid] = (pos, kind)
            if kind == b"Model":
                name = data[p+14:child].split(b"\0", 1)[0].decode()
                if name.endswith(suffix):
                    keep.add(uid)
    if not keep:
        raise ValueError(f"{asset}: missing expected FBX variant {suffix}")
    for pos, _, kind, p, child in tables[b"Connections"]:
        if kind == b"C" and child-p >= 25:
            src, dst = struct.unpack_from("<qxq", data, p+8)
            links[pos] = (src, dst)
            if dst in keep and objects.get(src, (None, None))[1] == b"Geometry":
                keep.add(src)
    if not any(objects[i][1] == b"Geometry" for i in keep):
        raise ValueError(f"{asset}: variant has no geometry")
    drop = objects.keys() - keep
    skip = {objects[i][0] for i in drop}
    skip.update(pos for pos, (src, dst) in links.items() if src in drop or dst in drop)
    out = bytearray(data[:27])

    def copy_nodes(records, start, end):
        for pos, stop, _, _, child in records:
            if pos not in skip:
                offset = len(out)
                out.extend(memoryview(data)[pos:child])
                copy_nodes(nodes(child, stop), child, stop)
                struct.pack_into("<I", out, offset, len(out))
            start = stop
        out.extend(memoryview(data)[start:end])

    copy_nodes(roots, 27, roots[-1][1])
    footer = roots[-1][1]
    out.extend(data[footer:footer+29])  # root terminator and 16-byte file ID
    out.extend(bytes((-len(out)) % 16))
    out.extend(data[footer+29+(-(footer+29) % 16):])
    target = source.parent / "selected" / source.name
    target.parent.mkdir(exist_ok=True)
    target.write_bytes(out)
    return target


def _set(obj, **props):
    for key, value in props.items():
        obj.set_editor_property(key, value)
    return obj


def _save(asset):
    if not LIB.save_loaded_asset(asset, False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")
    return asset


def _existing(path):
    if not LIB.does_asset_exist(path):
        return None
    obj = LIB.load_asset(path)
    if not obj:
        raise RuntimeError(f"Could not load {path}")
    return obj


def _import(source, folder, name, cls, options=None):
    task = _set(unreal.AssetImportTask(), filename=str(source), destination_path=folder,
                destination_name=name, automated=True, replace_existing=True,
                replace_existing_settings=True, save=False)
    if options:
        _set(task, options=options, factory=unreal.FbxFactory())
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    results = [obj for obj in task.get_objects() if isinstance(obj, cls)]
    if not results:
        raise RuntimeError(f"No {cls.__name__} imported from {source}")
    obj = results[0]
    # Interchange can ignore destination_name. Use one stable lookup per package.
    path = folder + "/" + name
    if obj.get_path_name().split(".")[0] != path and not LIB.rename_loaded_asset(obj, path):
        raise RuntimeError(f"Could not rename import to {path}")
    return obj


def _texture(source, asset, role, force):
    folder, name = f"{BASE}/Textures/{asset}", "T_" + source.stem
    if not force and (old := _existing(folder + "/" + name)):
        return old
    if role == "hdri":
        return _save(_import(source, folder, name, unreal.Texture))
    texture = _import(source, folder, name, unreal.Texture2D)
    normal = role in ("nor_dx", "nor_gl")
    compression = unreal.TextureCompressionSettings
    mode = compression.TC_NORMALMAP if normal else (
        compression.TC_DEFAULT if role == "Diffuse" else compression.TC_MASKS)
    _set(texture, compression_settings=mode, srgb=role == "Diffuse",
         flip_green_channel=role == "nor_gl")
    return _save(texture)


def _node(mat, kind, x, y, **props):
    expr = EDIT.create_material_expression(mat, getattr(unreal, "MaterialExpression" + kind), x, y)
    return _set(expr, **props)


def _wire(src, dst, pin, output=""):
    if not EDIT.connect_material_expressions(src, output, dst, pin):
        raise RuntimeError(f"Cannot connect {src} to {dst}.{pin}")


def _output(src, prop):
    if not EDIT.connect_material_property(src, "", getattr(unreal.MaterialProperty, "MP_" + prop)):
        raise RuntimeError(f"Cannot connect {prop}")


def _material(name, force):
    mat = _existing(MATS + "/" + name)
    if mat:
        if not force:
            return mat, False
        EDIT.delete_all_material_expressions(mat)
    else:
        mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, MATS, unreal.Material, unreal.MaterialFactoryNew())
    if not mat:
        raise RuntimeError(f"Cannot create {name}")
    return mat, True


def _sample(mat, tex, uv, role, x, y, param=None):
    kind = {"Diffuse": "COLOR", "Normal": "NORMAL"}.get(role, "MASKS")
    props = dict(texture=tex, sampler_type=getattr(unreal.MaterialSamplerType, "SAMPLERTYPE_" + kind),
                 sampler_source=unreal.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    if param:
        props["parameter_name"] = unreal.Name(param)
    node = _node(mat, "TextureSampleParameter2D" if param else "TextureSample", x, y, **props)
    _wire(uv, node, "UVs")
    return node


def _multiply(mat, a, b, x, y):
    node = _node(mat, "Multiply", x, y)
    _wire(a, node, "A")
    _wire(b, node, "B")
    return node


def _master(defaults, masked, force):
    name = "M_PBR_World" + ("_Masked" if masked else "")
    mat, build = _material(name, force)
    if not build:
        return mat
    _set(mat, used_with_instanced_static_meshes=True)
    if masked:
        _set(mat, blend_mode=unreal.BlendMode.BLEND_MASKED, two_sided=True, opacity_mask_clip_value=.4)
    def scalar(name, value, y):
        return _node(mat, "ScalarParameter", -1450, y, parameter_name=unreal.Name(name), default_value=value)

    uv = _multiply(mat, _node(mat, "TextureCoordinate", -1450, 0), scalar("UVScale", 1., 220), -1150, 110)
    tint = _node(mat, "VectorParameter", -750, -650, parameter_name=unreal.Name("TintColor"),
                 default_value=unreal.LinearColor(1., 1., 1., 1.))
    for i, (role, param, prop) in enumerate((
            ("Diffuse", "BaseColor", "BASE_COLOR"), ("Normal", "Normal", "NORMAL"),
            ("Rough", "Roughness", "ROUGHNESS"), ("AO", "AO", "AMBIENT_OCCLUSION"),
            ("Metal", "Metallic", "METALLIC"), ("Alpha", "Opacity", "OPACITY_MASK"))):
        if role == "Alpha" and not masked:
            continue
        y = i*335 - 350
        tex = _sample(mat, defaults.get(role, defaults["AO"]), uv, role, -820, y, param)
        if role == "Diffuse":
            tex = _multiply(mat, tex, tint, -300, y)
        elif role == "Rough":
            # A green-channel selector also supports packed ARM files.
            channel = _node(mat, "LinearInterpolate", -495, y)
            _wire(tex, channel, "A", "R")
            _wire(tex, channel, "B", "G")
            _wire(scalar("PackedRoughness", 0., 510), channel, "Alpha")
            tex = _multiply(mat, channel, scalar("RoughnessMult", 1., 710), -230, y)
        elif role == "Metal":
            tex = _multiply(mat, tex, scalar("MetallicMult", 0., 940), -300, y)
        _output(tex, prop)
    EDIT.recompile_material(mat)
    return _save(mat)


def _instance(name, parent, maps, force, tint=(1., 1., 1.), scale=1.):
    name = "MI_" + name
    mi = _existing(MATS + "/" + name)
    if mi and not force:
        return mi
    if not mi:
        mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
            name, MATS, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    EDIT.set_material_instance_parent(mi, parent)
    for role, param in (("Diffuse", "BaseColor"), ("Normal", "Normal"), ("Rough", "Roughness"),
                        ("AO", "AO"), ("Alpha", "Opacity"), ("Metal", "Metallic")):
        if role in maps:
            EDIT.set_material_instance_texture_parameter_value(mi, param, maps[role])
            if EDIT.get_material_instance_texture_parameter_value(mi, param) != maps[role]:
                raise RuntimeError(f"{name}: failed to set {param}")
    for key, value in {"UVScale": scale, "RoughnessMult": 1., "PackedRoughness": float("arm" in maps),
                       "MetallicMult": float("Metal" in maps)}.items():
        EDIT.set_material_instance_scalar_parameter_value(mi, key, value)
    EDIT.set_material_instance_vector_parameter_value(mi, "TintColor", unreal.LinearColor(*tint, 1.))
    EDIT.update_material_instance(mi)
    return _save(mi)


def _custom(mat, inputs, code, dim, x, y):
    pins = [_set(unreal.CustomInput(), input_name=unreal.Name(name)) for name in inputs]
    expr = _node(mat, "Custom", x, y, inputs=pins, code=code,
                 output_type=getattr(unreal.CustomMaterialOutputType, f"CMOT_FLOAT{dim}"))
    for name, src in inputs.items():
        _wire(src, expr, name)
    return expr


def _terrain(sets, force):
    mat, build = _material("M_GemenosTerrain_Auto", force)
    if not build:
        return mat
    pos = _node(mat, "WorldPosition", -3200, -300)
    # VertexNormalWS is a vertex-stage expression. Interpolate it before using
    # slope in pixel-stage shading, independent of the sampled tangent normal.
    normal = _node(mat, "VertexInterpolator", -2900, -600)
    _wire(_node(mat, "VertexNormalWS", -3200, -600), normal, "")
    uv = _custom(mat, {"P": pos}, "return P.xy / 450.;", 2, -2600, 0)
    macro_uv = _custom(mat, {"P": pos}, "return float2(P.x*.8-P.y*.6,P.x*.6+P.y*.8) / 2100.;",
                       2, -2600, -900)
    macro = {pin: _sample(mat, sets[key]["Diffuse"], macro_uv, "Diffuse", -2180, y)
             for pin, key, y in (("DryM", "withered_grass", -1300), ("GrassM", "aerial_grass_rock", -950))}
    # Non-repeating patches, 52 m and 14 m across: grass, soil, rock, macro blend.
    weights = _custom(mat, {"P": pos, "N": normal}, """
float2 q = P.xy / 5200.;
float n = 0.;
[unroll] for (int octave = 0; octave < 2; ++octave)
{
    float2 cell = floor(q);
    float2 f = frac(q);
    f = f*f*(3.-2.*f);
    [unroll] for (int k = 0; k < 4; ++k)
    {
        float2 corner = float2(k & 1, k >> 1);
        float3 h = frac((cell+corner).xyx * .1031);
        h += dot(h, h.yzx + 33.33);
        float2 side = lerp(1.-f, f, corner);
        n += (octave == 0 ? .65 : .35) * side.x * side.y * frac((h.x+h.y)*h.z);
    }
    q = float2(3.*q.x-2.2*q.y, 2.2*q.x+3.*q.y) + 17.3;
}
float height = smoothstep(10500., 39000., P.z);
return float4(smoothstep(.33,.67,n+.2*height-.1), .35*(1.-smoothstep(.2,.36,n)),
              1.-smoothstep(.81,.87,normalize(N).z+.03*(n-.5)), lerp(.3,.6,n));
""", 4, -1450, -730)
    # Project cliff faces along all three axes to keep strata on steep slopes.
    side = [_custom(mat, {"P": pos}, f"return float2(P.{axis},-P.z) / 420.;", 2,
                    -2600, 500+i*320) for i, axis in enumerate("xy")]
    for index, (role, prop) in enumerate((("Diffuse", "BASE_COLOR"), ("Normal", "NORMAL"),
                                           ("Rough", "ROUGHNESS"), ("AO", "AMBIENT_OCCLUSION"))):
        y = 200 + index * 710
        samples = {}
        for j, (pin, key) in enumerate(zip(("Dry", "Grass", "Rock", "Mud"), ph.TERRAIN[:4])):
            tex = sets[key][role]
            samples[pin] = _sample(mat, tex, uv, role, -2200 + (j % 2)*370, y+(j//2)*335)
        for j, pin in enumerate(("XZ", "YZ")):
            samples[pin] = _sample(mat, sets["cliff_side"][role], side[j], role, -1450, y+j*335)
        result = {"Diffuse": "v", "Normal": "normalize(v*float3(1.6,1.6,1.))", "Rough": "v.g", "AO": "v.r"}[role]
        grade = ""
        if role == "Diffuse":
            samples.update(macro)
            # Dark olive-sage ground drifting between ochre and green patches. The
            # cliff scan is orange, so keep only its luminance as warm limestone.
            grade = """
float drift = saturate((W.w-.3)/.3);
Dry = lerp(Dry,DryM,W.w) * float3(.57,.75,.61) * lerp(float3(.78,.72,.60),float3(.68,.75,.62),drift);
Grass = lerp(Grass,GrassM,W.w) * float3(.80,1.23,1.5) * lerp(float3(.78,.74,.60),float3(.68,.76,.62),drift);
Mud *= float3(1.5,1.6,1.7) * .74;
cliff = min(dot(cliff,float3(.2126,.7152,.0722)) * float3(3.7,3.3,2.65), float3(.68,.62,.52));"""
        expr = _custom(mat, dict(samples, W=weights, N=normal), """
float3 a = pow(abs(normalize(N)),4.);
a /= max(.001, a.x+a.y+a.z);
float3 cliff = Rock*a.z + XZ*a.y + YZ*a.x;""" + grade + """
float3 v = lerp(lerp(lerp(Dry,Grass,W.x),Mud,W.y),cliff,W.z);
return """ + result + ";", 3 if index < 2 else 1, -770, y)
        _output(expr, prop)
    EDIT.recompile_material(mat)
    return _save(mat)


def _fbx_options(nanite):
    options = _set(unreal.FbxImportUI(), automated_import_should_detect_type=False,
                   mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH,
                   import_mesh=True, import_as_skeletal=False, import_materials=False,
                   import_textures=False, import_animations=False)
    _set(options.get_editor_property("static_mesh_import_data"), combine_meshes=True,
         auto_generate_collision=True, build_nanite=nanite, convert_scene_unit=True,
         generate_lightmap_u_vs=False)
    return options


def _model(source, asset, instances, force):
    folder, name = f"{BASE}/Models/{asset}", "SM_" + asset
    if not force and (old := _existing(folder + "/" + name)):
        return old
    nanite = asset not in ph.FOLIAGE
    options = None
    if source.suffix.lower() == ".fbx":
        source = _variant_fbx(source, asset)
        options = _fbx_options(nanite)
    mesh = _import(source, folder, name, unreal.StaticMesh, options)
    settings = mesh.get_editor_property("nanite_settings")
    if settings.get_editor_property("enabled") != nanite:
        _set(mesh, nanite_settings=_set(settings, enabled=nanite))
    slots = mesh.get_editor_property("static_materials")
    if not slots:
        raise RuntimeError(f"No material slots on {asset}")
    for index, slot in enumerate(slots):
        label = str(slot.get_editor_property("imported_material_slot_name")).lower()
        if label in ("", "none"):
            label = str(slot.get_editor_property("material_slot_name")).lower()
        group = next((key for key in sorted(instances, key=len, reverse=True) if key and key in label),
                     "" if "" in instances else next(iter(instances)))
        mesh.set_material(index, instances[group])
    if not nanite:
        editor = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
        # These scans range from hundreds of faces to over a million.
        fractions = {
            "fir_tree_01": (.08, .025, .008, .002),
            "fir_sapling_medium": (.08, .025, .008, .002),
            "island_tree_01": (.04, .025, .008, .002),
            "didelta_spinosa": (.65, .21, .075, .018),
        }.get(asset, (1., .48, .18, .07))
        lods = [unreal.StaticMeshReductionSettings(percent_triangles=p, screen_size=s)
                for p, s in zip(fractions, (1., .48, .18, .055))]
        opts = unreal.StaticMeshReductionOptions(
            auto_compute_lod_screen_size=False, reduction_settings=lods)
        if editor is not None:
            if editor.set_lods(mesh, opts) <= 0:
                raise RuntimeError(f"Failed to generate foliage LODs for {asset}")
        elif hasattr(unreal, "EditorStaticMeshLibrary"):
            unreal.EditorStaticMeshLibrary.set_lods(mesh, opts)
        else:
            unreal.log_warning(f"StaticMeshEditorSubsystem unavailable in commandlet for {asset}; using default LOD0")
    return _save(mesh)


def run(cache, force=False):
    data = ph.verify_cache(cache)
    sets, sources = defaultdict(dict), {}
    for asset, record in sorted(data["assets"].items()):
        for entry in record["files"]:
            source, role = cache / entry["path"], entry["role"]
            if role == "model":
                sources[asset] = source
            elif role != "include":
                tex = _texture(source, asset, role, force)
                if role != "hdri":
                    maps = sets[asset, entry["group"]]
                    maps["Normal" if role.startswith("nor_") else role] = tex
                    if role == "arm":
                        maps.setdefault("AO", tex)
                        maps.setdefault("Rough", tex)
    if not sets:
        return
    defaults = next(m for m in sets.values() if all(k in m for k in ("Diffuse", "Normal", "AO", "Rough")))
    world = _master(defaults, False, force)
    masked = _master(defaults, True, force) if any("Alpha" in m for m in sets.values()) else None
    instances = defaultdict(dict)
    for (asset, group), maps in sorted(sets.items()):
        maps = {**sets.get((asset, ""), {}), **maps}
        scale = 1. if asset in ph.MODELS else (.52 if asset in ph.ROADS else .5)
        parent = masked if "Alpha" in maps else world
        tint = ROAD_TINT if asset in ph.ROADS else (
            LEAF_TINTS.get(asset, (1., 1., 1.)) if "Alpha" in maps else (1., 1., 1.))
        instances[asset][group] = _instance(asset + ("_" + group if group else ""),
                                             parent, maps, force, tint, scale)
    surfaces = {a: m for (a, group), m in sets.items() if not group}
    for name, (key, tint) in TINTS.items():
        if key in surfaces:
            _instance(name, world, surfaces[key], force, tint, .42)
    if all(key in surfaces for key in ph.TERRAIN[:4]):
        _terrain(surfaces, force)
    if sources:
        # Legacy FBX options are ignored by UE 5.5's default Interchange importer.
        flag = "Interchange.FeatureFlags.Import.FBX"
        system = unreal.SystemLibrary
        previous = system.get_console_variable_bool_value(flag)
        context = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        try:
            system.execute_console_command(context, flag + " 0")
            for asset, source in sources.items():
                _model(source, asset, instances[asset], force)
        finally:
            system.execute_console_command(context, flag + (" 1" if previous else " 0"))
    unreal.log(f"Poly Haven: processed {len(sets)} material sets and {len(sources)} models")


if __name__ == "__main__":
    run(Path(os.getenv("GEMENOS_ASSET_CACHE", ph.CACHE)).resolve(), "--force" in sys.argv)
