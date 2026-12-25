"""GEO-01 static gameplay candidates in local east/north metres.

The lookup and loader need only Python's standard library. GIS work stays offline.
"""
import json
import math
from collections import Counter, defaultdict
from itertools import pairwise
from pathlib import Path

from . import AOI, SIZE
from .templates import TEMPLATE_FILE, _verified_json, load_building_templates

ECOLOGY_FILE = "ecology_zones.json"
INPUTS = ("landuse.json", "waterways.json", "roads_trails.json", "landmarks.geojson",
          "buildings.json", TEMPLATE_FILE, "core_forest.png", "core_height.png", "core_slope.png",
          "surround_forest.png", "surround_height.png", "surround_slope.png")
HALF = 2000
CELL = 4
SIDE = 2 * HALF // CELL
MATERIALS = dict(A="asphalt", G="gravel_trail", L="limestone_scree", P="pine_garrigue",
                 F="forest_floor", U="urban_paved", S="stream_bank")
PAVED = {"primary", "secondary", "secondary_link", "residential", "service", "unclassified"}
URBAN = {"residential", "commercial", "industrial", "retail", "construction"}
FARMS = {"farmland", "orchard", "vineyard"}


def load_ecology(bundle):
    """Verify once at load time. Keep the returned layer resident for surface_at."""
    doc = json.loads((Path(bundle) / "manifest.json").read_bytes())
    layer = _verified_json(bundle, doc, ECOLOGY_FILE)
    if doc["schema"] != 1 or doc["aoi"] != AOI or layer["schema"] != 1 or doc["ecology_zones"]["schema"] != 1:
        raise ValueError("Unsupported ecology schema or AOI")
    if not valid_grid(layer["surface_grid"]) or ecology_stats(layer) != doc["ecology_zones"]:
        raise ValueError("Invalid ecology grid or summary")
    return layer


def valid_grid(grid):
    return (grid["materials"] == MATERIALS and grid["origin_nw_m"] == [-HALF, HALF]
            and grid["cell_m"] == CELL and grid["width"] == grid["height"] == len(grid["rows"]) == SIDE
            and all(isinstance(row, str) and len(row) == SIDE and set(row) <= MATERIALS.keys()
                    for row in grid["rows"]))


def surface_at(layer, x, y):
    """O(1) after JSON load. Include outer edges, reject points off the pilot."""
    if not (-HALF <= x <= HALF and -HALF <= y <= HALF):
        raise ValueError("Outside Gémenos surround")
    grid = layer["surface_grid"]
    column = min(SIDE - 1, SIDE // 2 + math.floor(x / CELL))
    row = min(SIDE - 1, SIDE // 2 + math.floor(-y / CELL))
    return grid["materials"][grid["rows"][row][column]]


def terrain_samples(bundle, elevation):
    """Sample nearest PNG vertex at each cell centre. Prefer the finer core."""
    import numpy as np
    from PIL import Image

    quantum = elevation["metres_per_code"]
    if (elevation["resolution"] != SIZE or not quantum > 0
            or not math.isclose(quantum * 65535, elevation["max_m"] - elevation["min_m"])
            or not math.isclose(quantum * 12800, elevation["z_scale"])
            or not math.isclose(100 * (elevation["min_m"] + 32768 * quantum), elevation["actor_z_cm"])):
        raise ValueError("Invalid elevation transform")
    samples = {}
    for name in ("forest", "height", "slope"):
        for extent, count in (("surround", SIDE), ("core", SIDE // 2)):
            with Image.open(bundle / f"{extent}_{name}.png") as image:
                pixels = np.asarray(image)
                if pixels.shape != (SIZE, SIZE) or pixels.dtype != (np.uint16 if name == "height" else np.uint8):
                    raise ValueError(f"Invalid {extent} {name} raster")
                if name == "forest" and not ((pixels == 0) | (pixels == 255)).all():
                    raise ValueError(f"Invalid {extent} forest mask")
                indices = np.rint((np.arange(count) + 0.5) * (SIZE - 1) / count).astype(int)
                sampled = pixels[np.ix_(indices, indices)]
            if extent == "surround":
                samples[name] = sampled
            else:
                start = (SIDE - count) // 2
                samples[name][start:start+count, start:start+count] = sampled
    height = elevation["min_m"] + samples["height"] * elevation["metres_per_code"]
    return samples["forest"] != 0, samples["slope"] * (90 / 255), height


def surface_grid(land, water, roads, forest, slope):
    import numpy as np
    from rasterio.features import rasterize
    from rasterio.transform import from_origin
    from shapely.geometry import shape

    cells = np.full((SIDE, SIDE), ord("P"), dtype=np.uint8)
    cells[forest] = ord("F")
    cells[(~forest) & (slope >= 30)] = ord("L")
    # Later overlays win. All touched centreline cells keep thin trails continuous.
    overlays = [(f["geometry"], ord("L")) for f in land if f["kind"] in {"scree", "bare_rock"}]
    overlays.extend((f["geometry"], ord("U")) for f in land if f["kind"] in URBAN)
    overlays.extend((shape(f["geometry"]).buffer(6), ord("S")) for f in water)
    if overlays:
        rasterize(overlays, out=cells, transform=from_origin(-HALF, HALF, CELL, CELL))
    lines = [(f["geometry"], ord("A" if paved else "G"))
             for paved in (False, True) for f in roads if (f["kind"] in PAVED) == paved]
    if lines:
        rasterize(lines, out=cells, all_touched=True, transform=from_origin(-HALF, HALF, CELL, CELL))
    return dict(origin_nw_m=[-HALF, HALF], cell_m=CELL, width=SIDE, height=SIDE, materials=MATERIALS,
                rows=[row.tobytes().decode("ascii") for row in cells])


def ridge_zones(grid, forest, slope, height):
    """Pick a prominent open scree cell per 100 m square, retaining its evidence."""
    import numpy as np

    # A crest must drop at least 5 m on BOTH sides along one axis over 40 m.
    d = 40 // CELL
    centre = height[d:-d, d:-d]
    flank = np.minimum(np.maximum(height[:-2*d, d:-d], height[2*d:, d:-d]),
                       np.maximum(height[d:-d, :-2*d], height[d:-d, 2*d:]))
    candidates = (~forest) & (slope >= 30) & (height >= 450)
    peaks = {}
    for i, j in np.argwhere(candidates[d:-d, d:-d] & (centre - flank >= 5)):
        row, col = int(i) + d, int(j) + d
        if grid["rows"][row][col] != "L":
            continue
        tile = row * CELL // 100, col * CELL // 100
        z = float(height[row, col])
        if tile not in peaks or z > peaks[tile][0]:
            peaks[tile] = (z, row, col)
    return [dict(id=f"ridge/{r}/{c}", xy=[(col + 0.5)*CELL - HALF, HALF - (row + 0.5)*CELL],
                 elevation_m=round(z, 2), slope_deg=round(float(slope[row, col]), 2),
                 radius_m=20, wind_exposure="high", cold_stress="elevated")
            for (r, c), (z, row, col) in sorted(peaks.items())]


def water_nodes(water, landmarks, land):
    from shapely.geometry import Point, shape

    runoff = [shape(f["geometry"]) for f in land if f["kind"] in URBAN | FARMS]
    nodes = []

    def add(uid, point, kind, source):
        high = any(p.distance(point) <= 50 for p in runoff)
        nodes.append(dict(id=uid, xy=[round(point.x, 3), round(point.y, 3)], kind=kind,
                          waterway_id=source, seasonal_risk="high" if kind == "stream" else "moderate",
                          contamination_risk="high" if high else "moderate"))

    lines = {f["id"]: shape(f["geometry"]) for f in water if f["kind"] in {"river", "stream"}}
    for place in landmarks:
        if place["name"] == "Source de Saint-Pons":
            point = Point(place["xy"])
            matches = sorted(uid for uid, line in lines.items() if line.distance(point) <= 1)
            if not matches:
                raise ValueError("Saint-Pons spring has no matching waterway")
            add(place["id"], point, "spring", matches[0])
    for f in water:
        line = lines.get(f["id"])
        if line is None or line.length < 80:
            continue
        count = math.ceil(line.length / 200)
        for i in range(count):
            point = line.interpolate((i + 0.5) / count, normalized=True)
            if all(point.distance(Point(n["xy"])) >= 80 for n in nodes):
                add(f"{f['id']}/{i}", point, f["kind"], f["id"])
    return nodes


def forage_pockets(land):
    from shapely.geometry import shape

    pockets = []
    for f in land:
        if f["kind"] in FARMS:
            polygon = shape(f["geometry"])
            p = polygon.representative_point()
            pockets.append(dict(id=f["id"], xy=[round(p.x, 3), round(p.y, 3)], kind=f["kind"],
                                area_m2=round(polygon.area, 2),
                                yields=["fruit", "nuts"] if f["kind"] == "orchard" else ["field_crops", "fruit"]))
    return pockets


def shelter_clusters(buildings):
    """Greedy, bounded neighbourhoods. No transitive chaining across the village."""
    high = [b for b in buildings if b["shelter_viability"]["defensibility_tier"] == "high"]
    remaining = sorted(high, key=lambda b: (-b["shelter_viability"]["score"], b["id"]))
    clusters = []
    while remaining:
        leader = remaining[0]
        xy = leader["obb_xy"]
        members = sorted(b["id"] for b in remaining if math.dist(b["obb_xy"], xy) <= 100)
        clusters.append(dict(id=leader["id"], xy=xy, radius_m=100, building_ids=members))
        assigned = set(members)
        remaining = [b for b in remaining if b["id"] not in assigned]
    return clusters


def chokepoints(roads, water):
    """Water crossings and vehicle junctions whose removal separates long branches."""
    from shapely.geometry import shape
    from .vectors import parts

    graph = defaultdict(set)
    sources = defaultdict(set)
    streams = [(w["id"], shape(w["geometry"])) for w in water]
    crossings = {}
    for f in roads:
        line = shape(f["geometry"])
        vehicle = f["kind"] in PAVED
        if vehicle:
            for a, b in pairwise(line.coords):
                graph[a].add(b)
                graph[b].add(a)
                sources[a].add(f["id"])
                sources[b].add(f["id"])
        for uid, stream in streams:
            for point in parts(line.intersection(stream)):
                if point.geom_type == "Point":
                    xy = round(point.x, 3), round(point.y, 3)
                    # Shared endpoints count once. Prefer a vehicle route at ties.
                    candidate = (not vehicle, f["id"], uid)
                    if xy not in crossings or candidate < crossings[xy]:
                        crossings[xy] = candidate

    result = []
    for xy, (foot_only, road, stream) in sorted(crossings.items()):
        result.append(dict(id=f"crossing/{xy[0]}/{xy[1]}", xy=list(xy), kind="water_crossing",
                           vehicle=not foot_only, road_ids=[road], waterway_id=stream))
    for xy, neighbours in sorted(graph.items()):
        if len(neighbours) < 3:
            continue
        visited = {xy}
        branches = 0
        for start in neighbours:
            if start in visited:
                continue
            stack = [start]
            reaches = False
            while stack:
                node = stack.pop()
                if node in visited:
                    continue
                visited.add(node)
                reaches |= math.dist(node, xy) >= 150
                stack.extend(graph[node] - visited)
            branches += reaches
        if branches >= 2:
            result.append(dict(id=f"junction/{xy[0]}/{xy[1]}", xy=list(xy), kind="road_cut",
                               vehicle=True, road_ids=sorted(sources[xy]), branches=branches))
    return result


def build_ecology(bundle):
    doc = json.loads((bundle / "manifest.json").read_bytes())
    if doc["aoi"] != AOI:
        raise ValueError("Unexpected AOI")
    buildings = load_building_templates(bundle)

    def features(name):
        rows = json.loads((bundle / f"{name}.json").read_bytes())
        if len(rows) != doc["feature_counts"][name] or len({f["id"] for f in rows}) != len(rows):
            raise ValueError(f"Ecology input coverage: {name}")
        return sorted(rows, key=lambda f: f["id"])

    land, water, roads = map(features, ("landuse", "waterways", "roads_trails"))
    landmarks = [f["properties"] for f in json.loads((bundle / "landmarks.geojson").read_bytes())["features"]]
    forest, slope, height = terrain_samples(bundle, doc["elevation"])
    grid = surface_grid(land, water, roads, forest, slope)
    return dict(schema=1, surface_grid=grid, water_nodes=water_nodes(water, landmarks, land),
                forage_pockets=forage_pockets(land), ridge_zones=ridge_zones(grid, forest, slope, height),
                shelter_clusters=shelter_clusters(buildings), chokepoints=chokepoints(roads, water))


def ecology_stats(layer):
    grid = layer["surface_grid"]
    counts = Counter("".join(grid["rows"]))
    clusters = layer["shelter_clusters"]
    points = layer["chokepoints"]
    return dict(schema=layer["schema"], cell_m=grid["cell_m"], cells=sum(counts.values()),
                surface_counts={name: counts[key] for key, name in MATERIALS.items()},
                water_nodes=len(layer["water_nodes"]), water_kinds=Counter(n["kind"] for n in layer["water_nodes"]),
                forage_pockets=len(layer["forage_pockets"]), ridge_zones=len(layer["ridge_zones"]),
                shelter_clusters=len(clusters), high_shelters=sum(len(c["building_ids"]) for c in clusters),
                singletons=sum(len(c["building_ids"]) == 1 for c in clusters),
                chokepoints=len(points), vehicle_chokepoints=sum(p["vehicle"] for p in points),
                chokepoint_kinds=Counter(p["kind"] for p in points))
