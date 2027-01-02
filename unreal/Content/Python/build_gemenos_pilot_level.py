"""Headless UE 5.5 level builder for the Gémenos pilot (/Game/Maps/Gemenos_Pilot).

Runs import_gemenos_pilot and import_building_shells for the same AOI (default: surround),
builds a walkable elevation-aligned terrain DynamicMeshActor from surround_height.png
(while preserving the Landscape placeholder & manual Landscape Mode spec), adds daylight
lighting and a PlayerStart in Gémenos, checks roof-edge-on-slope geometry, and saves
/Game/Maps/Gemenos_Pilot plus /Game/GemenosPilot DataTables.

Usage (headless):
    UnrealEditor-Cmd.exe unreal/SurvivalGame.uproject -run=pythonscript -script=unreal/Content/Python/build_gemenos_pilot_level.py -unattended -nop4 -nosplash
"""
import json
import os
import sys
from pathlib import Path

import unreal

ROOT = Path(__file__).resolve().parents[3]
PY_DIR = Path(__file__).resolve().parent
for p in (str(PY_DIR), str(ROOT / "tools")):
    if p not in sys.path:
        sys.path.insert(0, p)

import import_gemenos_pilot as gp  # noqa: E402
import import_building_shells as bs  # noqa: E402
from ue_importer import import_gemenos_pilot as gp_core  # noqa: E402

MAP_PATH = "/Game/Maps/Gemenos_Pilot"
AOI = "surround"
TERRAIN_STRIDE = 4  # 1009 -> 253x253 grid (127,008 tris) over 4x4 km


def _enable_mesh_collision(actor):
    comp = getattr(actor, "dynamic_mesh_component", None)
    if comp is None:
        return False
    try:
        comp.set_editor_property("collision_type", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    except Exception:
        pass
    for fn_name in ("set_complex_as_simple_collision_enabled",):
        fn = getattr(comp, fn_name, None)
        if fn is not None:
            try:
                fn(True, True)
                return True
            except Exception:
                try:
                    fn(True)
                    return True
                except Exception:
                    pass
    try:
        comp.enable_complex_as_simple_collision()
        return True
    except Exception:
        pass
    return False


def _spawn_terrain_mesh(manifest, bundle, aoi, actors_subsys):
    spec = gp_core.landscape_spec(manifest, aoi)
    bounds = gp_core.aoi_bounds(manifest, aoi)
    png_path = Path(bundle) / spec["heightmap"]
    sha = manifest["artifacts"][spec["heightmap"]]["sha256"]
    codes = gp_core._decode_png16(png_path, sha)
    res = spec["resolution"]
    lo = spec["min_m"]
    q = spec["metres_per_code"]
    w, s, e, n = bounds
    step = (e - w) / (res - 1)

    cols = list(range(0, res, TERRAIN_STRIDE))
    if cols[-1] != res - 1:
        cols.append(res - 1)
    rows = list(range(0, res, TERRAIN_STRIDE))
    if rows[-1] != res - 1:
        rows.append(res - 1)
    nx, ny = len(cols), len(rows)

    verts = []
    for r in rows:
        north_m = n - r * step
        y_cm = -100.0 * north_m
        row_off = r * res
        for c in cols:
            east_m = w + c * step
            x_cm = 100.0 * east_m
            z_cm = 100.0 * (lo + codes[row_off + c] * q)
            verts.append(unreal.Vector(x_cm, y_cm, z_cm))

    tris = []
    for j in range(ny - 1):
        for i in range(nx - 1):
            v00 = j * nx + i
            v10 = v00 + 1
            v01 = (j + 1) * nx + i
            v11 = v01 + 1
            # Upward-facing winding in UE left-handed (+X east, +Y south, +Z up)
            tris.append(unreal.IntVector(v00, v10, v11))
            tris.append(unreal.IntVector(v00, v11, v01))

    actor = actors_subsys.spawn_actor_from_class(unreal.DynamicMeshActor, unreal.Vector(0, 0, 0))
    actor.set_actor_label(f"GemenosPilot_TerrainProxy_{aoi}")
    actor.set_folder_path("GemenosPilot/Terrain")
    actor.tags = ["GemenosPilot", "GemenosTerrainProxy", f"aoi={aoi}"]
    mesh = actor.dynamic_mesh_component.get_dynamic_mesh()
    buffers = unreal.GeometryScriptSimpleMeshBuffers()
    buffers.vertices = verts
    buffers.triangles = tris
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers)
    try:
        unreal.GeometryScript_Normals.recompute_normals(mesh, unreal.GeometryScriptCalculateNormalsOptions())
    except Exception:
        pass
    col_ok = _enable_mesh_collision(actor)
    hf = gp_core.Heightfield(codes, spec, bounds)
    return actor, hf, {"grid": [nx, ny], "verts": len(verts), "tris": len(tris), "collision": col_ok}


def _spawn_lighting_and_player_start(actors_subsys, hf, shell_plan):
    # DirectionalLight (Provence midday sun)
    sun = actors_subsys.spawn_actor_from_class(
        unreal.DirectionalLight, unreal.Vector(0, 0, 50000), unreal.Rotator(-48.0, -35.0, 0.0)
    )
    sun.set_actor_label("GemenosPilot_Sun")
    sun.set_folder_path("GemenosPilot/Lighting")
    try:
        sun.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        sun.light_component.set_intensity(6.0)
        sun.light_component.set_editor_property("bUsedAsAtmosphereSunLight", True)
    except Exception:
        pass

    # SkyLight
    sky = actors_subsys.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 50000))
    sky.set_actor_label("GemenosPilot_SkyLight")
    sky.set_folder_path("GemenosPilot/Lighting")
    try:
        sky.light_component.set_mobility(unreal.ComponentMobility.MOVABLE)
        sky.light_component.set_editor_property("bRealTimeCapture", True)
    except Exception:
        pass

    # SkyAtmosphere & Fog
    for cls_name, label in (("SkyAtmosphere", "GemenosPilot_SkyAtmosphere"), ("ExponentialHeightFog", "GemenosPilot_HeightFog")):
        cls = getattr(unreal, cls_name, None)
        if cls is not None:
            a = actors_subsys.spawn_actor_from_class(cls, unreal.Vector(0, 0, 0))
            if a is not None:
                a.set_actor_label(label)
                a.set_folder_path("GemenosPilot/Lighting")

    # Place PlayerStart near median building cluster, offset slightly onto open ground
    xs, ys = [], []
    for sh in shell_plan["shells"]:
        vs = sh["vertices_cm"]
        if vs:
            xs.append(sum(v[0] for v in vs) / len(vs))
            ys.append(sum(v[1] for v in vs) / len(vs))
    if xs:
        xs.sort()
        ys.sort()
        px_cm = xs[len(xs) // 2]
        py_cm = ys[len(ys) // 2]
    else:
        px_cm, py_cm = 0.0, 0.0
    # Sample terrain height at (east_m, north_m) = (px_cm/100, -py_cm/100)
    ground_z_cm = 100.0 * hf.sample(px_cm / 100.0, -py_cm / 100.0)
    ps = actors_subsys.spawn_actor_from_class(
        unreal.PlayerStart, unreal.Vector(px_cm, py_cm, ground_z_cm + 220.0), unreal.Rotator(0.0, 0.0, 0.0)
    )
    ps.set_actor_label("GemenosPilot_PlayerStart")
    ps.set_folder_path("GemenosPilot/Gameplay")
    return [px_cm, py_cm, ground_z_cm + 220.0]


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
    bundle = ROOT / "data" / "gemenos_pilot"
    level_subsys = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors_subsys = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        unreal.log(f"GemenosPilot: removing previous level {MAP_PATH} before rebuild")
        unreal.EditorAssetLibrary.delete_asset(MAP_PATH)
    unreal.log(f"GemenosPilot: creating fresh level {MAP_PATH}")
    created = level_subsys.new_level(MAP_PATH)
    if not created:
        raise RuntimeError(f"Failed to create level {MAP_PATH}")

    manifest = gp_core.load_manifest(bundle)
    terrain_holder = {}

    def _commandlet_landscape_importer(spec, ue_mod):
        ue_mod.log_warning(
            f"GemenosPilot: commandlet mode places Landscape transform placeholder + walkable DynamicMesh terrain proxy; "
            f"for native UE Landscape import {spec['heightmap']} ({spec['resolution']}x{spec['resolution']}) via "
            f"Landscape Mode > Import with location {spec['location']} and scale {spec['scale']}."
        )
        return actors_subsys.spawn_actor_from_class(
            ue_mod.Actor, ue_mod.Vector(*spec["location"]), ue_mod.Rotator(0.0, 0.0, 0.0)
        )

    unreal.log(f"GemenosPilot: running import_gemenos_pilot(aoi={AOI!r})")
    pilot_res = gp_core.import_gemenos_pilot(
        aoi=AOI,
        bundle=bundle,
        replace_existing=True,
        unreal_mod=unreal,
        landscape_importer=_commandlet_landscape_importer,
    )
    unreal.log(f"GemenosPilot: pilot import result = {pilot_res}")

    plan_json = os.environ.get("GEMENOS_SHELLS_PLAN_JSON")
    if plan_json and Path(plan_json).is_file():
        unreal.log(f"GemenosPilot: loading precomputed building shells plan from {plan_json}")
        shell_plan = json.loads(Path(plan_json).read_text(encoding="utf-8"))
    else:
        unreal.log(f"GemenosPilot: planning & applying building shells (aoi={AOI!r})")
        shell_plan = bs.plan_shells(aoi=AOI, bundle=bundle)
    shell_res = bs.apply_shells(shell_plan, replace_existing=True, unreal_mod=unreal)
    unreal.log(f"GemenosPilot: shell import result = {shell_res}")

    # Enable collision on building shells so the player can walk into/around them
    shell_col_count = 0
    for a in actors_subsys.get_all_level_actors():
        if "GemenosShell" in [str(t) for t in a.tags]:
            if _enable_mesh_collision(a):
                shell_col_count += 1

    _, hf, terrain_info = _spawn_terrain_mesh(manifest, bundle, AOI, actors_subsys)
    ps_loc = _spawn_lighting_and_player_start(actors_subsys, hf, shell_plan)
    slope_stats = _analyze_slope_roof_edges(bundle)

    # Save DataTables and level
    unreal.EditorAssetLibrary.save_directory("/Game/GemenosPilot", only_if_is_dirty=True, recursive=True)
    saved = level_subsys.save_current_level()
    if not saved:
        raise RuntimeError(f"Failed to save level {MAP_PATH}")

    summary = {
        "map_path": MAP_PATH,
        "aoi": AOI,
        "pilot_import": pilot_res,
        "building_shells": shell_res,
        "shells_with_collision": shell_col_count,
        "terrain_proxy": terrain_info,
        "player_start_cm": [round(v, 1) for v in ps_loc],
        "slope_roof_check": slope_stats,
        "level_saved": bool(saved),
    }
    unreal.log("=== BUILD_GEMENOS_SUMMARY ===")
    unreal.log(json.dumps(summary, indent=2))


if __name__ == "__main__":
    main()
