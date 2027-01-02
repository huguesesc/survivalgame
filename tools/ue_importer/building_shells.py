"""Extrude buildings_3d rows into closed roofed shells (Package 22).

Output coordinates are local metres (east, north, elevation) unless ``ue=True``,
which converts to UE5 centimetres (east, -north, elevation) x 100.
The shells are exteriors. The level builder supplies the two material slots and collision.
"""
import json
import math
import zlib
from collections import Counter
from pathlib import Path

def _shapely():
    import shapely
    from shapely.geometry import Polygon
    from shapely.geometry.polygon import orient
    return shapely, Polygon, orient

FILE = "buildings_3d.json"


def load_buildings_3d(bundle):
    doc = json.loads((Path(bundle) / FILE).read_bytes())
    if doc.get("schema") != 1 or not isinstance(doc.get("buildings"), list):
        raise ValueError("Unsupported buildings_3d schema")
    return doc


def _polygon(rings):
    shapely, Polygon, orient = _shapely()
    poly = Polygon(rings[0], rings[1:])
    if not poly.is_valid:
        poly = shapely.make_valid(poly)
        if poly.geom_type != "Polygon":
            poly = max(poly.geoms, key=lambda g: g.area)
    return orient(poly, sign=1.0)


def _frame(poly, yaw_deg):
    cx, cy = poly.minimum_rotated_rectangle.centroid.coords[0]
    a = math.radians(yaw_deg)
    return cx, cy, (math.cos(a), math.sin(a)), (-math.sin(a), math.cos(a))


def roof_height(row, x, y, frame, half_length, half_width):
    """Roof surface elevation at (x, y) for the row's roof type."""
    eave, ridge = row["eave_z_m"], row["ridge_z_m"]
    rise = ridge - eave
    if row["roof_type"] == "flat" or rise <= 0:
        return eave
    cx, cy, (ux, uy), (vx, vy) = frame
    u = (x - cx) * ux + (y - cy) * uy
    v = (x - cx) * vx + (y - cy) * vy
    across = min(1.0, abs(v) / half_width) if half_width > 0 else 0.0
    along = min(1.0, abs(u) / half_length) if half_length > 0 else 0.0
    kind = row["roof_type"]
    if kind == "skillion":
        t = (v / half_width + 1) / 2 if half_width > 0 else 0.0
        return eave + rise * min(1.0, max(0.0, t))
    if kind == "gabled":
        return ridge - rise * across
    if kind == "pyramidal":
        return ridge - rise * max(across, along)
    # hipped and any unknown pitched type: hips at both ends, ridge shortened by half_width.
    hip_start = max(0.0, half_length - half_width)
    end = 0.0 if half_length <= hip_start else min(1.0, max(0.0, (abs(u) - hip_start) / max(half_width, 1e-9)))
    return ridge - rise * max(across, end)


def roof_break_lines(row, poly, frame, half_length, half_width):
    """Ridge / hip / pyramid edges in plan, extended past the footprint."""
    if row["roof_type"] in {"flat", "skillion"} or row["ridge_z_m"] <= row["eave_z_m"]:
        return []
    cx, cy, (ux, uy), (vx, vy) = frame
    span = 4 * (half_length + half_width) + 10

    def pt(u, v):
        return (cx + u * ux + v * vx, cy + u * uy + v * vy)

    kind = row["roof_type"]
    if kind == "gabled":
        segments = [((-span, 0), (span, 0))]
    elif kind == "pyramidal":
        segments = [((0, 0), (sx * span, sy * span)) for sx in (-1, 1) for sy in (-1, 1)]
    else:  # hipped
        end = max(0.0, half_length - half_width)
        segments = [((-end, 0), (end, 0))]
        for su in (-1, 1):
            for sv in (-1, 1):
                segments.append(((su * end, 0), (su * (end + span), sv * span)))
    shapely, _, _ = _shapely()
    return [shapely.LineString([pt(*a), pt(*b)]) for a, b in segments]


def shell_mesh(row, ue=False):
    """Return dict(vertices, triangles, roof_triangles) for one buildings_3d row."""
    shapely, _, orient = _shapely()
    poly = _polygon(row["footprint"])
    frame = _frame(poly, row["ridge_yaw_deg"])
    coords = list(poly.minimum_rotated_rectangle.exterior.coords)
    half_length = max(math.dist(coords[0], coords[1]), math.dist(coords[1], coords[2])) / 2
    half_width = min(math.dist(coords[0], coords[1]), math.dist(coords[1], coords[2])) / 2

    # Split the footprint along roof break lines so ridges and hips become mesh edges.
    pieces = [poly]
    lines = roof_break_lines(row, poly, frame, half_length, half_width)
    if lines:
        merged = shapely.union_all([poly.boundary, *lines])
        pieces = [g for g in shapely.get_parts(shapely.polygonize(shapely.get_parts(merged)))
                  if poly.contains(g.representative_point())] or [poly]
    triangles = [t for g in pieces for t in shapely.get_parts(shapely.constrained_delaunay_triangles(g))]
    points, index = [], {}

    def pid(x, y):
        key = (round(x, 3), round(y, 3))
        if key not in index:
            index[key] = len(points)
            points.append(key)
        return index[key]

    top = []
    for tri in triangles:
        if not poly.contains(tri.representative_point()):
            continue
        ring = list(orient(tri, sign=1.0).exterior.coords)[:3]
        ids = [pid(x, y) for x, y in ring]
        if len(set(ids)) == 3:
            top.append(ids)
    if not top:
        raise ValueError(f"{row['id']}: footprint triangulation failed")

    base = row["ground_min_z_m"] - 2.0
    vertices = [(x, y, base) for x, y in points]
    vertices += [(x, y, roof_height(row, x, y, frame, half_length, half_width)) for x, y in points]
    n = len(points)
    faces = [(a, c, b) for a, b, c in top]  # bottom, downward
    roof_faces = [(a + n, b + n, c + n) for a, b, c in top]
    # Walls follow the roof mesh boundary, which includes vertices inserted by break lines.
    directed = Counter()
    for a, b, c in top:
        for e in ((a, b), (b, c), (c, a)):
            directed[e] += 1
    for (a, b), count in sorted(directed.items()):
        if count == 1 and directed[(b, a)] == 0:
            faces += [(a, b, b + n), (a, b + n, a + n)]
    faces += roof_faces
    if ue:
        vertices = [(100.0 * x, -100.0 * y, 100.0 * z) for x, y, z in vertices]
        # Mirroring north flips handedness; reverse winding to keep outward normals.
        faces = [(a, c, b) for a, b, c in faces]
        roof_faces = [(a, c, b) for a, b, c in roof_faces]
    return dict(id=row["id"], vertices=vertices, triangles=faces, roof_triangles=roof_faces,
                roof_type=row["roof_type"])


def signed_volume(mesh):
    total = 0.0
    v = mesh["vertices"]
    for a, b, c in mesh["triangles"]:
        (ax, ay, az), (bx, by, bz), (cx, cy, cz) = v[a], v[b], v[c]
        total += (ax * (by * cz - bz * cy) - ay * (bx * cz - bz * cx) + az * (bx * cy - by * cx)) / 6
    return total


def plan_shells(bundle, aoi="surround"):
    """Plan one shell per buildings_3d row inside the AOI (centroid rule)."""
    doc = load_buildings_3d(bundle)
    manifest = json.loads((Path(bundle) / "manifest.json").read_bytes())
    if aoi not in {"core", "surround"}:
        raise ValueError("aoi must be core or surround")
    west, south, east, north = manifest["aoi"][aoi]["bbox_2154"]
    cx, cy = manifest["aoi"]["center_2154"]
    shells = []
    for row in doc["buildings"]:
        poly = _polygon(row["footprint"])
        x, y = poly.centroid.x + cx, poly.centroid.y + cy
        if not (west <= x <= east and south <= y <= north):
            continue
        mesh = shell_mesh(row, ue=True)
        shells.append(dict(
            label=f"Shell_{row['roof_type']}_{row['id'].replace('/', '_').replace('#', '_part')}",
            id=row["id"], roof_type=row["roof_type"], template_id=row["template_id"],
            vertices_cm=mesh["vertices"], triangles=mesh["triangles"],
            roof_count=len(mesh["roof_triangles"]),
            folder="GemenosPilot/BuildingShells",
            tags=["GemenosPilot", "GemenosShell", f"roof={row['roof_type']}",
                  f"height_source={row['sources']['height']}", f"id={row['id']}"]))
    return dict(aoi=aoi, schema=doc["schema"], shells=shells)


def prepare_shells(plan, rows, placements, hf):
    """Upgrade cached Package 22 geometry without Shapely in the editor.

    Both generations store the bottom half first and roof faces last. Retain
    D-022 tags from the otherwise suppressed cube placements.
    """
    sources = {r["id"]: r for r in rows}
    metadata = {next(t[3:] for t in p["tags"] if t.startswith("id=")): p["tags"]
                for p in placements}
    if (len(plan["shells"]) != len(metadata)
            or {s["id"] for s in plan["shells"]} != metadata.keys()):
        raise ValueError("Shell plan IDs do not match the AOI. Regenerate GEMENOS_SHELLS_PLAN_JSON")
    for shell in plan["shells"]:
        row = sources[shell["id"]]
        verts = shell["vertices_cm"]
        n = len(verts) // 2
        # Coarser rendered terrain can dip below the source survey.
        ground = min(row["ground_min_z_m"], *(hf.sample(x/100, -y/100) for x, y, _ in verts[:n]))
        shell["vertices_cm"] = [(x, y, (ground - 2) * 100) for x, y, _ in verts[:n]] + verts[n:]
        shell["pivot_cm"] = (*verts[0][:2], ground * 100)
        shell["roof_count"] = sum(min(t) >= n for t in shell["triangles"])
        if not shell["roof_count"]:
            raise ValueError(f"Missing roof on {shell['id']}")
        shell["tags"] = list(dict.fromkeys(shell["tags"] + metadata[shell["id"]]))


def wall_index(uid):
    return zlib.crc32(uid.encode("utf-8")) % 4


def triangle_uv(a, b, c):
    """Project local cm onto the face's contour and downhill axes, one repeat per metre."""
    x, y, z = (v-u for u, v in zip(a, b))
    i, j, k = (v-u for u, v in zip(a, c))
    nx, ny, nz = y*k-z*j, z*i-x*k, x*j-y*i
    horizontal = math.hypot(nx, ny)
    length = math.hypot(horizontal, nz)
    if horizontal < 1e-8:
        return [(x/100, y/100) for x, y, _ in (a, b, c)]
    dx, dy = nx/horizontal, ny/horizontal
    return [((dy*x-dx*y)/100, ((dx*x+dy*y)*nz-horizontal*z)/(length*100))
            for x, y, z in (a, b, c)]


def _append_section(ue, mesh, vertices, faces, slot):
    # A corner can have distinct coordinates on each side of a hip or wall.
    # Split render vertices at UV seams without changing the closed source plan.
    indices, points, uv, tris = {}, [], [], []
    for a, b, c in faces:
        tri = []
        for i, coords in zip((a, b, c), triangle_uv(vertices[a], vertices[b], vertices[c])):
            key = i, *coords
            if key not in indices:
                indices[key] = len(points)
                points.append(ue.Vector(*vertices[i]))
                uv.append(ue.Vector2D(*coords))
            tri.append(indices[key])
        # UE front faces use opposite winding to the positive-volume plan.
        tris.append(ue.IntVector(tri[0], tri[2], tri[1]))
    buffers = ue.GeometryScriptSimpleMeshBuffers()
    buffers.vertices, buffers.triangles, buffers.uv0 = points, tris, uv
    ue.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers, slot)


def apply_shells(plan, unreal_mod, replace_existing=False, materials=None, configure=None):
    """Spawn DynamicMeshActor shells through GeometryScript. Works with a mock module in tests.

    Requires the GeometryScripting plugin in the Editor. Not yet run in UE 5.5.
    """
    ue = unreal_mod
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    previous = [a for a in actors.get_all_level_actors() if "GemenosShell" in list(a.tags)]
    if previous and not replace_existing:
        raise RuntimeError(f"{len(previous)} shell actors already in level; pass replace_existing=True")
    spawned = []
    try:
        for spec in plan["shells"]:
            pivot = spec.get("pivot_cm", (0, 0, 0))
            actor = actors.spawn_actor_from_class(ue.DynamicMeshActor, ue.Vector(*pivot))
            if actor is None:
                raise RuntimeError(f"Could not spawn shell for {spec['id']}")
            spawned.append(actor)
            actor.set_actor_label(spec["label"])
            actor.set_folder_path(spec["folder"])
            actor.tags = list(spec["tags"])
            comp = actor.dynamic_mesh_component
            mesh = comp.get_dynamic_mesh()
            px, py, pz = pivot
            verts = [(x-px, y-py, z-pz) for x, y, z in spec["vertices_cm"]]
            faces = spec["triangles"]
            if materials:
                walls, roof = materials
                if isinstance(roof, (list, tuple)):
                    roof = roof[wall_index("roof/" + spec["id"]) % len(roof)]
                slots = [walls[wall_index(spec["id"])], roof]
                ue.GeometryScript_Materials.enable_material_i_ds(mesh)
                split = len(faces) - spec["roof_count"]
                _append_section(ue, mesh, verts, faces[:split], 0)
                _append_section(ue, mesh, verts, faces[split:], 1)
                ue.GeometryScript_Normals.set_per_face_normals(mesh)
                configure(comp, slots)
            else:
                _append_section(ue, mesh, verts, faces, 0)
        for actor in previous:
            actors.destroy_actor(actor)
    except BaseException:
        for actor in spawned:
            actors.destroy_actor(actor)
        raise
    return dict(spawned=len(spawned), replaced=len(previous), aoi=plan["aoi"])
