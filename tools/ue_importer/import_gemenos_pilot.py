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
import math
import random
import statistics
import struct
import sys
import zlib
from array import array
from collections import defaultdict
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
    return _decode_grayscale(path, 16)


def _decode_grayscale(path, bits):
    header = png_header(path)
    if (header["bit_depth"], header["color_type"], header["interlace"]) != (bits, 0, 0):
        raise PilotImportError(f"Expected {bits}-bit non-interlaced grayscale: {path}")
    data = Path(path).read_bytes()
    width = struct.unpack(">I", data[16:20])[0]
    pos, idat = 8, []
    while pos < len(data):
        length, kind = struct.unpack(">I4s", data[pos:pos+8])
        if kind == b"IDAT":
            idat.append(data[pos+8:pos+8+length])
        pos += 12 + length
    raw = zlib.decompress(b"".join(idat))
    bpp = bits // 8
    stride = bpp * width
    if len(raw) != header["height"] * (stride+1):
        raise PilotImportError(f"Unexpected image length: {path}")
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
    if bits == 8:
        return out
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


# ------------------------------------------------------------- rendered surface

class Terrain(Heightfield):
    """Sample the actual NW-SE triangle pair, including between raster samples."""

    def __init__(self, bundle, manifest, aoi, stride):
        spec = landscape_spec(manifest, aoi)
        res, name = spec["resolution"], spec["heightmap"]
        if (res - 1) % stride:
            raise PilotImportError("Stride must retain both edges")
        source = _decode_png16(str(Path(bundle) / name), manifest["artifacts"][name]["sha256"])
        codes = array("H", (source[y*res+x] for y in range(0, res, stride) for x in range(0, res, stride)))
        self.bounds = aoi_bounds(manifest, aoi)
        super().__init__(codes, dict(spec, resolution=(res-1)//stride + 1), self.bounds)

    def z(self, i, j):
        return self.lo + self.q * self.codes[j*self.res+i]

    def sample(self, east, north):
        end = self.res - 1
        x = min(end, max(0, (east - self.w) / self.step))
        y = min(end, max(0, (self.n - north) / self.step))
        i, j = min(int(x), end-1), min(int(y), end-1)
        u, v = x-i, y-j
        mid = self.z(i+1, j) if u > v else self.z(i, j+1)
        return (1-max(u, v))*self.z(i, j) + abs(u-v)*mid + min(u, v)*self.z(i+1, j+1)

    def normal(self, i, j):
        # Shared finite differences prevent normal seams between tiles.
        end = self.res-1
        l, r = max(0, i-1), min(end, i+1)
        t, b = max(0, j-1), min(end, j+1)
        n = ((self.z(l, j)-self.z(r, j))/((r-l)*self.step),
             (self.z(i, t)-self.z(i, b))/((b-t)*self.step), 1)
        length = math.hypot(*n)
        return tuple(v/length for v in n)


def ue_normal_z(a, b, c):
    """Unnormalized UE front normal Z in UE coordinates, (C-A) cross (B-A)."""
    return (c[0]-a[0])*(b[1]-a[1]) - (c[1]-a[1])*(b[0]-a[0])


def zone_at(grid, x, y):
    west, north = grid["origin_nw_m"]
    i = int((x-west) / grid["cell_m"])
    j = int((north-y) / grid["cell_m"])
    return grid["rows"][min(grid["height"]-1, j)][min(grid["width"]-1, i)]


def terrain_tiles(hf, grid, divisions=4):
    """Partition each tile by footstep surface. No overlapping collision layers."""
    end = hf.res - 1
    if end % divisions:
        raise PilotImportError("Tile count must divide grid")
    size = end // divisions
    for row in range(divisions):
        for col in range(divisions):
            parts = defaultdict(list)
            for j in range(row*size, (row+1)*size):
                for i in range(col*size, (col+1)*size):
                    zone = zone_at(grid, hf.w+(i+.5)*hf.step, hf.n-(j+.5)*hf.step)
                    surface = {"L": "rock", "S": "dirt", "P": "dirt"}.get(zone, "grass")
                    parts[surface].append((i, j))
            for surface, cells in parts.items():
                vertices, normals, uv, faces = [], [], [], []
                indices = {}

                def vertex(i, j):
                    if (i, j) not in indices:
                        indices[i, j] = len(vertices)
                        vertices.append(to_ue(hf.w+i*hf.step, hf.n-j*hf.step, hf.z(i, j)))
                        uv.append((i/end, j/end))
                        normals.append(hf.normal(i, j))
                    return indices[i, j]

                for i, j in cells:
                    nw, ne = vertex(i, j), vertex(i+1, j)
                    sw, se = vertex(i, j+1), vertex(i+1, j+1)
                    faces.extend(((nw, se, ne), (nw, sw, se)))
                yield dict(name=f"Terrain_{row}_{col}_{surface}", surface=surface,
                           vertices=vertices, triangles=faces, normals=normals, uv=uv)


def terrain_masks(bundle, manifest):
    masks = {}
    res = manifest["elevation"]["resolution"]
    for key in ("forest", "landuse", "slope", "height"):
        name = f"surround_{key}.png"
        digest = manifest["artifacts"][name]["sha256"]
        path = str(Path(bundle) / name)
        if png_header(path)["width"] != res:
            raise PilotImportError(f"Bad raster width: {name}")
        masks[key] = _decode_png16(path, digest) if key == "height" else _decode_grayscale(path, 8)
        if len(masks[key]) != res*res:
            raise PilotImportError(f"Bad raster height: {name}")
    return masks


def terrain_albedo(masks, grid, size=1024):
    """RGB PNG in NW-first UV order. No Pillow/numpy dependency in the editor."""
    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag+data))

    forest, land, slope, height = (masks[k] for k in ("forest", "landuse", "slope", "height"))
    res = math.isqrt(len(height))
    indices = [round((i+.5)*(res-1)/size) for i in range(size)]
    rng = random.Random(2154)
    pixels = bytearray()
    for y, row in enumerate(indices):
        pixels.append(0)  # PNG filter None
        zones = grid["rows"][int((y+.5)*grid["height"]/size)]
        for x, col in enumerate(indices):
            i = row*res+col
            zone = zones[int((x+.5)*grid["width"]/size)]
            if land[i] and zone in "UAG":
                base = (110, 101, 87)  # Village gravel
            elif forest[i]:
                base = (45, 60, 36)  # Pine humus
            else:
                base = (91, 102, 59)  # Garrigue
            # Crossfade to exposed limestone between 24 and 39 degrees.
            rock = min(1., max(0., (slope[i]*90/255-24)/15))
            grain = rng.randrange(-6, 7) + (height[i]/65535-.35)*9
            for channel, stone in zip(base, (142, 134, 120)):
                pixels.append(round(channel+(stone-channel)*rock+grain))
    header = struct.pack(">IIBBBBB", size, size, 8, 2, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header)
            + chunk(b"IDAT", zlib.compress(pixels)) + chunk(b"IEND", b""))


# ------------------------------------------------------------- road ribbons

def road_width(kind):
    if kind in {"primary", "secondary", "secondary_link"}:
        return 7.0
    if kind in {"tertiary", "residential", "unclassified"}:
        return 5.0
    return 3.5 if kind == "service" else 2.2


def road_samples(road):
    """Preserve OSM bends and subdivide long segments to at most 6 m."""
    points = road["geometry"]["coordinates"]
    yield tuple(points[0])
    for (x, y), (u, v) in zip(points, points[1:]):
        steps = math.ceil(math.hypot(u-x, v-y)/6)
        for k in range(1, steps+1):
            yield (x+(u-x)*k/steps, y+(v-y)*k/steps)


def _split_polygon(part, distance):
    """Split a convex polygon by a signed distance function."""
    low, high = [], []
    a = part[-1]
    da = distance(*a)
    for b in part:
        db = distance(*b)
        if da*db < 0:
            t = da/(da-db)
            cut = (a[0]+t*(b[0]-a[0]), a[1]+t*(b[1]-a[1]))
            low.append(cut)
            high.append(cut)
        if db <= 0:
            low.append(b)
        if db >= 0:
            high.append(b)
        a, da = b, db
    return low, high


def _subtract_triangle(part, cutter):
    """Retain the portions outside a counterclockwise asphalt triangle."""
    for (x, y), (u, v) in zip(cutter, cutter[1:]+cutter[:1]):
        outside, part = _split_polygon(part, lambda a, b: (u-x)*(b-y) - (v-y)*(a-x))
        if len(outside) >= 3:
            yield outside
        if len(part) < 3:
            return


def _junction_parts(tri, paved, asphalt):
    # Clip gravel against asphalt before draping. Otherwise two different
    # materials occupy exactly the same plane at every connecting junction.
    xs, ys = zip(*tri)
    box = min(xs), min(ys), max(xs), max(ys)
    cells = [(i, j) for i in range(math.floor(box[0]/12), math.floor(box[2]/12)+1)
             for j in range(math.floor(box[1]/12), math.floor(box[3]/12)+1)]
    if paved:
        if ue_normal_z(*tri) > 0:
            tri = tri[::-1]
        if abs(ue_normal_z(*tri)) > 1e-8:
            for cell in cells:
                asphalt[cell].append((box, tri))
        return [tri]
    parts = [tri]
    seen = set()
    for cell in cells:
        for (w, s, e, n), cutter in asphalt.get(cell, ()):
            if w >= box[2] or s >= box[3] or e <= box[0] or n <= box[1] or cutter in seen:
                continue
            seen.add(cutter)
            parts = [p for part in parts for p in _subtract_triangle(part, cutter)]
    return parts


def _split_cells(poly, hf):
    """Cut a convex ribbon triangle on grid columns, rows and NW-SE diagonals.

    In raster space the three families of boundaries are x, y, x-y integer.
    A triangle inside one such cell is parallel to the terrain everywhere.
    """
    pieces = [poly]
    for axis, offset in ((lambda x, y: x, hf.w), (lambda x, y: y, hf.n),
                         (lambda x, y: x+y, hf.w+hf.n)):
        values = [(axis(*p)-offset)/hf.step for p in poly]
        for k in range(math.floor(min(values))+1, math.ceil(max(values))):
            line = offset+k*hf.step
            result = []
            for part in pieces:
                low, high = _split_polygon(part, lambda x, y: axis(x, y)-line)
                result.extend(p for p in (low, high) if len(p) >= 3)
            pieces = result
    return pieces


def _ribbon_edges(points, half):
    normals = []
    for (x, y), (u, v) in zip(points, points[1:]):
        length = math.hypot(u-x, v-y)
        normals.append(((y-v)/length, (u-x)/length))
    for k, (x, y) in enumerate(points):
        ax, ay = normals[max(0, k-1)]
        bx, by = normals[min(k, len(normals)-1)]
        # Limit the miter at hairpins.
        factor = half / max(.5, 1+ax*bx+ay*by)
        dx, dy = (ax+bx)*factor, (ay+by)*factor
        yield ((x+dx, y+dy), (x-dx, y-dy))


def road_ribbons(roads, hf):
    batches = {key: dict(vertices=[], triangles=[], ids=[], surface=key, name=f"Roads_{key}")
               for key in ("asphalt", "gravel")}
    asphalt = defaultdict(list)
    for road in sorted(roads, key=lambda r: road_width(r["kind"]) == 2.2):
        width = road_width(road["kind"])
        batch = batches["gravel" if width == 2.2 else "asphalt"]
        vertices, faces = batch["vertices"], batch["triangles"]
        start = len(faces)
        indices = {}

        def vertex(x, y):
            key = round(x, 5), round(y, 5)
            if key not in indices:
                indices[key] = len(vertices)
                vertices.append(to_ue(x, y, hf.sample(x, y)+.14))
            return indices[key]

        edges = list(_ribbon_edges(list(road_samples(road)), width/2))
        for (a, b), (c, d) in zip(edges, edges[1:]):
            for tri in ((a, b, d), (a, d, c)):
                parts = _junction_parts(tri, width != 2.2, asphalt)
                for part in (piece for poly in parts for piece in _split_cells(poly, hf)):
                    if not inside((sum(x for x, y in part)/len(part), sum(y for x, y in part)/len(part)),
                                  hf.bounds):
                        continue
                    ids = [vertex(*p) for p in part]
                    for i, j in zip(ids[1:], ids[2:]):
                        z = ue_normal_z(vertices[ids[0]], vertices[i], vertices[j])
                        if abs(z) > .01:
                            faces.append((ids[0], i, j) if z > 0 else (ids[0], j, i))
        if len(faces) == start:
            raise PilotImportError(f"No ribbon for {road['id']}")
        batch["ids"].append(road["id"])
    return batches


# ------------------------------------------------------------- placement in east/north metres

class Exclusions:
    """Spatial index of expanded boxes, including long/narrow footprints."""

    def __init__(self):
        self.cells = defaultdict(list)

    def add(self, points, margin):
        xs, ys = zip(*points)
        box = min(xs)-margin, min(ys)-margin, max(xs)+margin, max(ys)+margin
        for i in range(math.floor(box[0]/32), math.floor(box[2]/32)+1):
            for j in range(math.floor(box[1]/32), math.floor(box[3]/32)+1):
                self.cells[i, j].append(box)

    def blocked(self, p):
        return any(inside(p, box) for box in self.cells.get((p[0]//32, p[1]//32), ()))


def building_clearance(rows, margin=6):
    boxes = Exclusions()
    for row in rows:
        boxes.add(row["footprint"][0], margin)
    return boxes


def road_clearance(roads, margin):
    boxes = Exclusions()
    for road in roads:
        pts = list(road_samples(road))
        for a, b in zip(pts, pts[1:]):
            boxes.add((a, b), road_width(road["kind"])/2 + margin)
    return boxes


def _along(p, direction, forward, lateral=0):
    x, y = p
    u, v = direction
    return x+forward*u-lateral*v, y+forward*v+lateral*u


def village_start(rows, roads, hf):
    centers = [tuple(statistics.mean(axis) for axis in zip(*r["footprint"][0])) for r in rows]
    center = tuple(statistics.median(axis) for axis in zip(*centers))
    clear = building_clearance(rows)
    near = building_clearance(rows, 1)
    frontage = building_clearance(rows, 18)
    best = None
    for road in roads:
        if road_width(road["kind"]) < 5:
            continue
        points = list(road_samples(road))
        for k, p in enumerate(points):
            dist = math.dist(center, p)
            if dist > 360 or clear.blocked(p):
                continue
            for sign in (-1, 1):
                ahead = points[k::sign]
                q = next((q for q in ahead if math.dist(p, q) >= 24), None)
                if q is None:
                    continue
                d = math.dist(p, q)
                direction = ((q[0]-p[0])/d, (q[1]-p[1])/d)
                if direction[0] < .25:  # face the eastern Sainte-Baume slopes
                    continue
                if any(abs((x-p[0])*direction[1]-(y-p[1])*direction[0]) > 1.6
                       for x, y in ahead[:ahead.index(q)]):
                    continue
                lane = [_along(p, direction, i, side) for i in range(1, 24) for side in (-1, 0, 1)]
                if any(near.blocked(pt) for pt in lane):
                    continue
                grade = max(abs(hf.sample(*pt)-hf.sample(*p)) for pt in lane)
                if grade > 2:
                    continue
                view = sum(frontage.blocked(_along(p, direction, i)) for i in (0, 15, 30, 45))
                horizon = max(hf.sample(*_along(p, direction, i)) for i in (500, 1000, 1800, 2600))
                sightline = next((i for i in range(24, 90, 2)
                                  if near.blocked(_along(p, direction, i))), 90)
                score = view*25 + 40*direction[0] + horizon*.1 - dist*.32 - grade*15 + sightline
                if best is None or score > best[0]:
                    best = score, p, direction
    if not best:
        raise PilotImportError("No unobstructed village street for PlayerStart")
    _, xy, direction = best
    return dict(xy=xy, direction=direction, center=center,
                yaw=ue_yaw(math.degrees(math.atan2(direction[1], direction[0]))),
                location=to_ue(*xy, hf.sample(*xy)+1.15))


def gameplay_plan(rows, roads, ecology, waterways, hf, start):
    """Fixed placement IDs are independent of class availability and spawn order."""
    origin, center = start["xy"], start["center"]
    blocked = building_clearance(rows, 1.2)
    verges = road_clearance(roads, .55)
    used = [origin]
    out = []

    def free(p, spacing=3):
        return (inside(p, hf.bounds) and not blocked.blocked(p)
                and all(math.dist(p, q) >= spacing for q in used))

    def place(cls, uid, p, lift=0, **extra):
        used.append(p)
        out.append(dict(cls=cls, uid=uid, location=to_ue(*p, hf.sample(*p)+lift), **extra))

    def loot(k, p):
        kind = ("weapon", "medical", "food", "ammo", "water")[k%5]
        place("SurvivalLootContainerActor", 10000+k, p, .4, kind=kind)

    # East/north metres: negative lateral is right after the UE Y flip.
    # Leave room for the pallets beyond the 2.5 m half-width of the street.
    for k, (forward, right) in enumerate(((10.5, 3.4), (13, 3.2), (17, 3.45), (19, 3.15))):
        curb = _along(origin, start["direction"], forward, -right)
        if not free(curb, 1.5):
            raise PilotImportError(f"Blocked starter pallet {k} at {curb}")
        loot(k, curb)

    # Anchor power and both benches to one open site beside a central shelter.
    def distance(item):
        return math.dist(center, item["xy"])

    offsets = [(0, 0), (-2.4, 0), (2.4, 0)]
    sites = ((x+dx, y+dy) for item in sorted(ecology["shelter_clusters"], key=distance)
             for x, y in [item["xy"]] for dx in range(-16, 17, 2) for dy in range(-16, 17, 2))
    home = next(((x, y) for x, y in sites if all(
        free((x+i, y+j), 6) and not verges.blocked((x+i, y+j)) for i, j in offsets)), None)
    if not home:
        raise PilotImportError("No clear shelter site")
    place("SurvivalShelterPowerActor", 11000, home)
    for k, (dx, dy) in enumerate(offsets[1:]):
        place("SurvivalWorkbenchActor", 11100+k, (home[0]+dx, home[1]+dy), shelter=11000)

    water = [tuple(p) for way in waterways for p in way["geometry"]["coordinates"]]
    water.extend(tuple(node["xy"]) for node in ecology["water_nodes"])
    stations = []
    for p in sorted(water, key=lambda p: math.dist(p, center)):
        if (free(p) and not verges.blocked(p) and all(math.dist(p, q)>100 for q in stations)
                and inside(p, tuple(v+d for v, d in zip(hf.bounds, (5, 5, -5, -5))))):
            place("SurvivalWaterStationActor", 11200+len(stations), p)
            stations.append(p)
            if len(stations) == 3:
                break

    rng = random.Random(551)
    candidates = []
    for road in roads:
        width = road_width(road["kind"])
        points = list(road_samples(road))
        for p, q in zip(points, points[1:]):
            if math.dist(p, center) > 1250:
                continue
            length = math.dist(p, q)
            direction = ((q[0]-p[0])/length, (q[1]-p[1])/length)
            candidates.append(_along(p, direction, 0, rng.choice((-1, 1))*(width/2+1.6)))
    rng.shuffle(candidates)
    frontage = building_clearance(rows, 25)
    spots = []
    for p in candidates:
        if (math.dist(p, center)<780 and math.dist(p, origin)>30 and frontage.blocked(p)
                and free(p, 26) and not verges.blocked(p)):
            loot(4+len(spots), p)
            spots.append(p)
            if len(spots) == 41:
                break
    enemies = 0
    for p in candidates:
        if math.dist(p, origin) < 45 or not free(p, 6) or verges.blocked(p):
            continue
        if enemies < 10 and not any(math.dist(p, q)<30 for q in spots):
            continue
        if enemies >= 20 and math.dist(p, center) < 700:
            continue
        place("SurvivalInfectedEnemy", 12000+enemies, p, .95)
        enemies += 1
        if enemies == 30:
            break
    if (len(stations), len(spots), enemies) != (3, 41, 30):
        raise PilotImportError("Insufficient clear gameplay placements")
    return out


def scatter_foliage(rows, roads, masks, grid, hf, start, count=3600):
    clear = building_clearance(rows)
    routes = road_clearance(roads, 4)
    occupied = Exclusions()
    rng = random.Random(552)
    w, s, e, n = hf.bounds
    last = math.isqrt(len(masks["forest"]))-1
    plants = []
    for attempt in range(count*60):
        # Reserve a small share for village margins so the first view isn't barren.
        local = len(plants) < 16 and attempt < 3000
        if local or len(plants) < count//12:
            radius = 70 if local else 350
            p = _along(start["xy"], (1, 0), rng.uniform(-radius, radius), rng.uniform(-radius, radius))
            if not inside(p, hf.bounds):
                continue
        else:
            p = rng.uniform(w, e), rng.uniform(s, n)
        if (math.dist(p, start["xy"]) < 10 or clear.blocked(p) or routes.blocked(p)
                or occupied.blocked(p)):
            continue
        x, y = p
        i = round((n-y)*last/(n-s))*(last+1) + round((x-w)*last/(e-w))
        zone = zone_at(grid, x, y)
        forest = masks["forest"][i] or zone == "F"
        if zone in "AGS" or masks["slope"][i] > 126:
            continue
        if not local and not forest and rng.random() > (.34 if zone == "P" else .08):
            continue
        kind = rng.choices(("pine", "cypress", "scrub"),
                           (7, 1, 2) if forest else (2, 3, 5))[0]
        scale = rng.uniform(.75, 1.45)
        occupied.add([p], 2.8*scale)
        plants.append((kind, to_ue(x, y, hf.sample(x, y)), rng.uniform(-180, 180), scale))
        if len(plants) == count:
            return plants
    raise PilotImportError(f"Only {len(plants)} clear vegetation sites")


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
        # Standalone metadata imports may still request editable guides.
        for method, value in (("set_visibility", False), ("set_hidden_in_game", True)):
            if hasattr(spline, method):
                getattr(spline, method)(value)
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
    cube = ue.EditorAssetLibrary.load_asset(CUBE_MESH) if plan["buildings"] else None
    if plan["buildings"] and cube is None:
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
