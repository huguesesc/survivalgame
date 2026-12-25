"""Package 17 · Gémenos–Saint-Pons GEO-01 pilot importer for UE 5.5 Editor Python.

Editor Output Log (Python mode):  import import_gemenos_pilot as g; g.import_gemenos_pilot()
Everything before ``apply_plan`` is pure Python (stdlib only) so pytest can run it on
Linux with a mock ``unreal`` module. Nothing touches the level until the whole bundle,
every SHA-256 hash and the heightmap have been validated.

Frames: bundle features are local Lambert-93 metres (east, north) relative to
``transforms.subtract_origin_m``; UE5 is left-handed cm: (100*E, -100*N, 100*H).
Building yaw is CCW from grid east, so the UE yaw is its negation.
"""
import csv
import functools
import hashlib
import json
import struct
import sys
import zlib
from array import array
from pathlib import Path

if not __package__:  # Also allow direct execution with UE's Python script runner.
    sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from ue_importer.datatables import PATHS, PilotImportError, import_tables, read_tables
from ue_importer.sidecars import building_metadata, ecology_records

TAG = "GemenosPilot"
MARKER_LABEL = "GemenosPilot_Marker"
CUBE_MESH = "/Engine/BasicShapes/Cube.Cube"  # 100 cm cube, centred pivot
DEFAULT_BUNDLE = Path(__file__).resolve().parents[2] / "data" / "gemenos_pilot"
AOIS = ("surround", "core")


# ---------------------------------------------------------------- validation

def _sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def load_manifest(bundle):
    """Read manifest.json and verify existence, byte size and SHA-256 of every artifact."""
    bundle = Path(bundle)
    path = bundle / "manifest.json"
    if path.is_symlink() or not path.is_file():
        raise PilotImportError(f"Missing manifest: {path}")
    manifest = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(manifest, dict) or not isinstance(manifest.get("artifacts"), dict):
        raise PilotImportError("Invalid manifest structure")
    if manifest.get("schema") != 1:
        raise PilotImportError(f"Unsupported manifest schema {manifest.get('schema')!r}")
    if (bundle / "ue_datatables").is_symlink():
        raise PilotImportError("Invalid ue_datatables directory")
    for name, entry in sorted(manifest["artifacts"].items()):
        if name not in PATHS.values() and (name in ("", ".", "..") or "/" in name or "\\" in name or ":" in name):
            raise PilotImportError(f"Artifact name is not a plain file name: {name!r}")
        file = bundle / name
        if file.is_symlink() or not file.is_file():
            raise PilotImportError(f"Missing artifact: {name}")
        size = file.stat().st_size
        if size != entry["bytes"]:
            raise PilotImportError(f"Byte size mismatch for {name}: {size} != {entry['bytes']}")
        digest = _sha256(file)
        if digest != entry["sha256"]:
            raise PilotImportError(f"SHA-256 mismatch for {name}: {digest} != {entry['sha256']}")
    return manifest


def png_header(path):
    with open(path, "rb") as f:
        head = f.read(33)
    if len(head) < 33 or head[:8] != b"\x89PNG\r\n\x1a\n" or head[12:16] != b"IHDR":
        raise PilotImportError(f"Not a PNG file: {path}")
    width, height, depth, color, _, _, interlace = struct.unpack(">IIBBBBB", head[16:29])
    return dict(width=width, height=height, bit_depth=depth, color_type=color, interlace=interlace)


def check_heightmap(path, resolution):
    h = png_header(path)
    if (h["bit_depth"], h["color_type"], h["interlace"]) != (16, 0, 0):
        raise PilotImportError(f"Heightmap {Path(path).name} must be 16-bit grayscale non-interlaced, got {h}")
    if (h["width"], h["height"]) != (resolution, resolution):
        raise PilotImportError(
            f"Heightmap {Path(path).name} is {h['width']}x{h['height']}, expected {resolution}x{resolution}")
    return h


@functools.lru_cache(maxsize=2)
def _decode_png16(path, sha256):  # sha256 is the cache key: content already verified
    """Decode a 16-bit grayscale, non-interlaced PNG into a flat array of codes."""
    data = Path(path).read_bytes()
    width = struct.unpack(">I", data[16:20])[0]
    pos, idat = 8, []
    while pos < len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos+8])
        if kind == b"IDAT":
            idat.append(data[pos+8:pos+8+length])
        pos += 12 + length
    raw = zlib.decompress(b"".join(idat))
    stride, bpp = 2*width, 2
    out = bytearray()
    prev = bytearray(stride)
    for r in range(len(raw) // (stride+1)):
        kind = raw[r*(stride+1)]
        line = bytearray(raw[r*(stride+1)+1:(r+1)*(stride+1)])
        if kind == 1:
            for i in range(bpp, stride):
                line[i] = (line[i] + line[i-bpp]) & 255
        elif kind == 2:
            line = bytearray((a + b) & 255 for a, b in zip(line, prev))
        elif kind == 3:
            for i in range(stride):
                left = line[i-bpp] if i >= bpp else 0
                line[i] = (line[i] + ((left + prev[i]) >> 1)) & 255
        elif kind == 4:
            for i in range(stride):
                a = line[i-bpp] if i >= bpp else 0
                b, c = prev[i], (prev[i-bpp] if i >= bpp else 0)
                p = a + b - c
                pa, pb, pc = abs(p-a), abs(p-b), abs(p-c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        elif kind != 0:
            raise PilotImportError(f"Unknown PNG filter {kind} in {path}")
        out += line
        prev = line
    codes = array("H", bytes(out))
    if sys.byteorder == "little":
        codes.byteswap()
    return codes


# ---------------------------------------------------------------- pure math

def to_ue(east, north, height=0.0):
    """Local Lambert-93 metres -> left-handed UE5 centimetres."""
    return (100.0*east, -100.0*north, 100.0*height)


def ue_yaw(yaw_deg):
    """CCW-from-east grid yaw -> UE yaw (clockwise seen from above), in [-180, 180)."""
    return (-yaw_deg + 180.0) % 360.0 - 180.0


def aoi_bounds(manifest, aoi):
    """(west, south, east, north) in local metres."""
    if aoi not in AOIS:
        raise PilotImportError(f"Unknown AOI {aoi!r}; expected one of {AOIS}")
    ox, oy = manifest["transforms"]["subtract_origin_m"]
    w, s, e, n = manifest["aoi"][aoi]["bbox_2154"]
    return (w-ox, s-oy, e-ox, n-oy)


def inside(point, bounds):
    w, s, e, n = bounds
    return w <= point[0] <= e and s <= point[1] <= n


def landscape_spec(manifest, aoi):
    """UE Landscape transform. Height(cm) = loc.z + (code-32768)/128 * scale.z (UE's 512 cm = 100%)."""
    el = manifest["elevation"]
    res = el["resolution"]
    w, s, e, n = aoi_bounds(manifest, aoi)
    # Both PNGs share the global min and quantum, so Z scale and actor Z are AOI independent.
    z_scale = (el["max_m"] - el["min_m"]) * 100.0 * 128.0 / 65535.0
    actor_z = 100.0*el["min_m"] + 32768.0*z_scale/128.0
    xy_scale = 100.0*(e - w)/(res - 1)
    for got, want, what in ((z_scale, el["z_scale"], "z_scale"), (actor_z, el["actor_z_cm"], "actor_z_cm"),
                            (xy_scale, el[aoi]["xy_scale_cm"], "xy_scale_cm")):
        if abs(got - want) > 1e-6 * max(1.0, abs(want)):
            raise PilotImportError(f"Manifest {what} {want} disagrees with recomputed {got}")
    return dict(aoi=aoi, heightmap=f"{aoi}_height.png", resolution=res,
                location=(100.0*w, -100.0*n, actor_z),  # PNG pixel (0,0) is the NW vertex
                scale=(xy_scale, xy_scale, z_scale),
                min_m=el["min_m"], metres_per_code=el["metres_per_code"])


class Heightfield:
    """Bilinear sampler over the selected heightmap, local metres in and out."""

    def __init__(self, codes, spec, bounds):
        self.codes, self.res = codes, spec["resolution"]
        self.lo, self.q = spec["min_m"], spec["metres_per_code"]
        self.w, self.n = bounds[0], bounds[3]
        self.step = (bounds[2] - bounds[0]) / (self.res - 1)

    def sample(self, east, north):
        top = self.res - 1
        x = min(max((east - self.w)/self.step, 0.0), top)
        y = min(max((self.n - north)/self.step, 0.0), top)
        i, j = min(int(x), top - 1), min(int(y), top - 1)
        u, v = x - i, y - j
        c, r = self.codes, self.res
        z = ((1-v)*((1-u)*c[j*r+i] + u*c[j*r+i+1]) + v*((1-u)*c[(j+1)*r+i] + u*c[(j+1)*r+i+1]))
        return self.lo + z*self.q


def _clip_segment(a, b, bounds):
    """Liang–Barsky. Returns (t0, t1) or None."""
    w, s, e, n = bounds
    dx, dy = b[0]-a[0], b[1]-a[1]
    t0, t1 = 0.0, 1.0
    for p, q in ((-dx, a[0]-w), (dx, e-a[0]), (-dy, a[1]-s), (dy, n-a[1])):
        if p == 0:
            if q < 0:
                return None
            continue
        t = q / p
        if p < 0:
            t0 = max(t0, t)
        else:
            t1 = min(t1, t)
        if t0 > t1:
            return None
    return t0, t1


def clip_polyline(points, bounds):
    """Split a polyline into the pieces lying inside bounds."""
    pieces, cur = [], None
    for a, b in zip(points, points[1:]):
        hit = _clip_segment(a, b, bounds)
        if hit is None:
            cur = None
            continue
        t0, t1 = hit
        at = lambda t: (a[0] + t*(b[0]-a[0]), a[1] + t*(b[1]-a[1]))  # noqa: E731
        if cur is None or t0 > 0:
            cur = [at(t0)]
            pieces.append(cur)
        cur.append(at(t1))
        if t1 < 1:
            cur = None
    return [p for p in pieces if len(set(p)) >= 2]


# ---------------------------------------------------------------- plan

def _tags(role, aoi, **meta):
    tags = [TAG, f"{TAG}:{role}", f"aoi={aoi}"] + [f"{k}={v}" for k, v in meta.items()]
    if any(len(tag) >= 1024 or "\0" in tag for tag in tags):
        raise PilotImportError(f"Invalid actor tag for {role}")
    return tags


def plan_import(bundle=None, aoi="surround"):
    """Validate the bundle and compute every actor to spawn. Does not need ``unreal``."""
    bundle = Path(bundle or DEFAULT_BUNDLE)
    try:
        return _plan(bundle, aoi)
    except (ValueError, TypeError, KeyError, IndexError, OSError, OverflowError, csv.Error, zlib.error, struct.error) as exc:
        raise PilotImportError(f"Invalid pilot bundle: {exc}") from exc


def _plan(bundle, aoi):
    manifest = load_manifest(bundle)
    tables = read_tables(bundle, manifest)
    bounds = aoi_bounds(manifest, aoi)
    land = landscape_spec(manifest, aoi)
    for name in ("buildings.json", "landmarks.geojson", "roads_trails.json", land["heightmap"]):
        if name not in manifest["artifacts"]:
            raise PilotImportError(f"Unlisted base artifact {name}")
    heightmap = bundle / land["heightmap"]
    check_heightmap(heightmap, land["resolution"])
    codes = _decode_png16(str(heightmap), manifest["artifacts"][land["heightmap"]]["sha256"])
    if len(codes) != land["resolution"]**2:
        raise PilotImportError(f"Heightmap {heightmap.name} decoded to {len(codes)} samples")
    field = Heightfield(codes, land, bounds)

    layers = {name: json.loads((bundle / f"{name}.json").read_text(encoding="utf-8"))
              for name in ("buildings", "roads_trails")}
    layers["landmarks"] = [f["properties"] for f in
                           json.loads((bundle / "landmarks.geojson").read_text(encoding="utf-8"))["features"]]
    for name, items in layers.items():
        if len(items) != manifest["feature_counts"][name]:
            raise PilotImportError(f"{name}: {len(items)} features, manifest says {manifest['feature_counts'][name]}")

    bindings = building_metadata(bundle, manifest, layers["buildings"], tables)
    templates = manifest["templates"]
    buildings = []
    for b in layers["buildings"]:
        if not inside(b["xy"], bounds):  # centroid rule, as the compiler's core_anchor_counts
            continue
        if b["template_id"] not in templates:
            raise PilotImportError(f"{b['id']}: unknown D-022 template {b['template_id']!r}")
        l0, w0 = templates[b["template_id"]][:2]
        length, width = l0*b["scale_xy"][0], w0*b["scale_xy"][1]
        x, y = b["obb_xy"]
        metadata = dict(template_id=b["template_id"], variation_id=b["variation_id"], floors=b["floors"],
                        height_m=b["height_m"], length_m=b["length_m"], width_m=b["width_m"], kind=b["kind"],
                        levels_estimated=b["levels_estimated"], height_estimated=b["height_estimated"])
        metadata.update(bindings.get(b["id"], {}))
        buildings.append(dict(
            label=f"Bldg_{metadata['template_id']}_{b['variation_id']}", cls="StaticMeshActor",
            location=to_ue(x, y, b["elevation_m"] + b["height_m"]/2), yaw=ue_yaw(b["yaw_deg"]),
            scale=(length, width, b["height_m"]),  # metres == cube scale for the 100 cm cube
            folder=f"{TAG}/Buildings",
            tags=_tags("building", aoi, id=b["id"], **metadata)))

    ecology = []
    for role, uid, xy, tags in ecology_records(bundle, manifest, tables):
        if inside(xy, bounds):
            ecology.append(dict(label=f"{role}_{uid}", cls="TargetPoint",
                                location=to_ue(*xy, field.sample(*xy)), yaw=0.0, scale=(1.0, 1.0, 1.0),
                                folder=f"{TAG}/Ecology/{role}", tags=_tags(role, aoi, id=uid, **tags)))

    roads = []
    for r in layers["roads_trails"]:
        pieces = clip_polyline([tuple(p) for p in r["geometry"]["coordinates"]], bounds)
        for k, piece in enumerate(pieces):
            points = [to_ue(e, n, field.sample(e, n)) for e, n in piece]
            suffix = f"#{k}" if len(pieces) > 1 else ""
            # shortcut: roads_trails.json has no surface attribute, so only the OSM highway class is tagged.
            roads.append(dict(
                label=f"Road_{r['kind']}_{r.get('name', r['id'])}{suffix}", cls="Actor",
                location=points[0], yaw=0.0, scale=(1.0, 1.0, 1.0), folder=f"{TAG}/Roads", points=points,
                tags=_tags("road", aoi, id=r["id"] + suffix, road_class=r["kind"], length_m=r["length_m"],
                           **({"name": r["name"]} if "name" in r else {}))))

    landmarks = [dict(
        label=m["name"], cls="TargetPoint", location=to_ue(*m["xy"], m["elevation_m"]), yaw=0.0,
        scale=(1.0, 1.0, 1.0), folder=f"{TAG}/Landmarks",
        tags=_tags("landmark", aoi, id=m["id"], name=m["name"], elevation_m=m["elevation_m"]))
        for m in layers["landmarks"] if inside(m["xy"], bounds)]

    marker = dict(label=MARKER_LABEL, cls="Note", location=(0.0, 0.0, land["location"][2]), yaw=0.0,
                  scale=(1.0, 1.0, 1.0), folder=TAG,
                  tags=_tags("marker", aoi, manifest_sha256=_sha256(bundle / "manifest.json"),
                             package=manifest["package"]))
    landscape = dict(label=f"{TAG}_Landscape_{aoi}", cls="Landscape", location=land["location"], yaw=0.0,
                     scale=land["scale"], folder=TAG, tags=_tags("landscape", aoi, heightmap=land["heightmap"]),
                     heightmap=str(heightmap), resolution=land["resolution"])
    return dict(aoi=aoi, bounds=bounds, landscape=landscape, marker=marker,
                buildings=buildings, roads=roads, landmarks=landmarks, ecology=ecology, tables=tables)


# ---------------------------------------------------------------- editor

def _actor_tags(actor):
    return [str(t) for t in actor.get_editor_property("tags")]


class _Editor:
    def __init__(self, ue):
        self.ue = ue
        self.actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
        self.spawned = []

    def existing(self):
        return [a for a in self.actors.get_all_level_actors() if TAG in _actor_tags(a)]

    def spawn(self, spec):
        ue = self.ue
        actor = self.actors.spawn_actor_from_class(
            getattr(ue, spec["cls"]), ue.Vector(*spec["location"]), ue.Rotator(roll=0.0, pitch=0.0, yaw=spec["yaw"]))
        if actor is None:
            raise PilotImportError(f"Editor refused to spawn {spec['cls']} {spec['label']!r}")
        self.spawned.append(actor)
        self.decorate(actor, spec)
        return actor

    def decorate(self, actor, spec):
        actor.set_actor_label(spec["label"])
        actor.set_actor_scale3d(self.ue.Vector(*spec["scale"]))
        actor.set_folder_path(spec["folder"])
        actor.set_editor_property("tags", [self.ue.Name(t) for t in spec["tags"]])

    def add_spline(self, actor, points):
        ue = self.ue
        sds = ue.get_engine_subsystem(ue.SubobjectDataSubsystem)
        root = sds.k2_gather_subobject_data_for_instance(actor)[0]
        handle, fail = sds.add_new_subobject(ue.AddNewSubobjectParams(parent_handle=root, new_class=ue.SplineComponent))
        if str(fail):
            raise PilotImportError(f"Could not add SplineComponent to {actor.get_actor_label()}: {fail}")
        lib = ue.SubobjectDataBlueprintFunctionLibrary
        spline = lib.get_object(lib.get_data(handle))
        spline.set_spline_points([ue.Vector(*p) for p in points], ue.SplineCoordinateSpace.WORLD, True)
        return spline

    def rollback(self):
        for actor in reversed(self.spawned):
            self.actors.destroy_actor(actor)
        self.spawned.clear()


def _default_landscape(editor, spec):
    """Fallback: UE 5.5 Python has no stable heightmap-file import API, so place a transformed
    Landscape actor and log the exact Landscape Mode > Import values for the 16-bit PNG."""
    actor = editor.spawn(spec)
    editor.ue.log_warning(
        f"{TAG}: import heightmap {spec['heightmap']} ({spec['resolution']}x{spec['resolution']}) via Landscape "
        f"Mode > Import with location {spec['location']} and scale {spec['scale']}.")
    return actor


def apply_plan(plan, unreal_mod, replace_existing=False, landscape_importer=None):
    """Spawn the planned actors. Rolls back every new actor on error; prior import is removed only on success."""
    ue = unreal_mod
    editor = _Editor(ue)
    previous = editor.existing()
    if previous and not replace_existing:
        raise PilotImportError(f"{len(previous)} actors tagged {TAG!r} already in level; "
                               "pass replace_existing=True to replace them")
    cube = ue.EditorAssetLibrary.load_asset(CUBE_MESH)
    if cube is None:
        raise PilotImportError(f"Missing engine mesh {CUBE_MESH}")
    try:
        editor.spawn(plan["marker"]).set_editor_property("text", f"{TAG} import · aoi={plan['aoi']}")
        if landscape_importer is None:
            _default_landscape(editor, plan["landscape"])
        else:
            actor = landscape_importer(plan["landscape"], ue)
            editor.spawned.append(actor)
            editor.decorate(actor, plan["landscape"])
        for spec in plan["buildings"]:
            editor.spawn(spec).static_mesh_component.set_static_mesh(cube)
        for spec in plan["roads"]:
            editor.add_spline(editor.spawn(spec), spec["points"])
        for spec in plan["landmarks"] + plan.get("ecology", []):
            editor.spawn(spec)
        import_tables(ue, plan.get("tables", {}))
    except BaseException:
        editor.rollback()
        raise
    for actor in previous:
        if editor.actors.destroy_actor(actor) is False:
            raise PilotImportError("Replacement incomplete. Inspect previously tagged actors before saving.")
    summary = dict(aoi=plan["aoi"], spawned=len(editor.spawned), replaced=len(previous),
                   buildings=len(plan["buildings"]), roads=len(plan["roads"]), landmarks=len(plan["landmarks"]))
    if plan.get("ecology") or plan.get("tables"):
        summary.update(ecology=len(plan["ecology"]),
                       datatables={kind: len(t["rows"]) for kind, t in plan["tables"].items()})
    return summary


def import_gemenos_pilot(aoi="surround", bundle=None, replace_existing=False, unreal_mod=None,
                         landscape_importer=None):
    """Editor entry point. ``aoi`` is "surround" (4x4 km, default) or "core" (2x2 km)."""
    plan = plan_import(bundle, aoi)  # all validation happens before the level is touched
    if unreal_mod is None:
        import unreal as unreal_mod
    summary = apply_plan(plan, unreal_mod, replace_existing, landscape_importer)
    unreal_mod.log(f"{TAG}: {summary}")
    return summary


def main():
    import argparse
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--aoi", choices=AOIS, default="surround")
    parser.add_argument("--bundle", default=None)
    parser.add_argument("--replace-existing", action="store_true")
    args = parser.parse_args()
    print(import_gemenos_pilot(args.aoi, args.bundle, args.replace_existing))


if __name__ == "__main__":
    main()
