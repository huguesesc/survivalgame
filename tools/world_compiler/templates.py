"""D-022 graybox heuristics. Dimensions in metres, yaw CCW from grid east."""
import hashlib
import json
import math
import re
from pathlib import Path

# Reference length, width, default floors and floor height.
LIBRARY = {
    "village_house_small": (10, 7, 1, 3.2),
    "village_house_medium": (15, 11, 2, 3.2),
    "townhouse_row": (23, 8, 2, 3.2),
    "civic_or_abbey": (30, 18, 2, 5),
    "barn_or_warehouse": (35, 18, 1, 6),
    "shed_outbuilding": (6, 4, 1, 2.6),
}


def choose(tags, length, width):
    kind = tags["building"]
    if (kind in {"church", "chapel", "civic", "government", "school", "cathedral"}
            or tags.get("historic") in {"abbey", "castle"} or tags.get("amenity") == "townhall"):
        return "civic_or_abbey"
    if kind in {"warehouse", "industrial", "barn"} or length*width >= 450:
        return "barn_or_warehouse"
    if kind in {"shed", "garage", "service", "ruins"} or length*width < 45:
        return "shed_outbuilding"
    if kind in {"terrace", "apartments"} or (length >= 16 and length/width >= 2.3):
        return "townhouse_row"
    return "village_house_small" if length*width < 115 else "village_house_medium"


def frame(polygon):
    """Minimum rectangle shared by GEO-01 preview boxes and gameplay offsets."""
    obb = polygon.minimum_rotated_rectangle
    a, b, c = list(obb.exterior.coords)[:3]
    if math.dist(a, b) < math.dist(b, c):
        a, b = b, c
    length = math.dist(a, b)
    width = obb.area/length
    yaw = math.degrees(math.atan2(b[1]-a[1], b[0]-a[0])) % 180
    return length, width, round(yaw, 5) % 180, [round(v, 3) for v in obb.centroid.coords[0]]


def assign(polygon, tags, source_id):
    length, width, yaw, origin = frame(polygon)
    template = choose(tags, length, width)
    l0, w0, floors, storey = LIBRARY[template]
    h = re.fullmatch(r"(\d+(?:\.\d+)?)\s*m?", tags.get("height", "").strip())
    height = float(h[1]) if h else 0
    levels = tags.get("building:levels", "")
    explicit = levels.isdecimal() and int(levels) > 0
    count = max(1, round(height/storey)) if height else floors
    if explicit:
        count = int(levels)
    variation = hashlib.sha256(f"D-022/v1/{source_id}".encode()).hexdigest()[:12]
    return dict(template_id=template, variation_id=variation, floors=count,
                levels_estimated=not explicit, height_estimated=not bool(height),
                height_m=round(height or count*storey, 3),
                length_m=round(length, 4), width_m=round(width, 4),
                yaw_deg=yaw, scale_xy=[round(length/l0, 6), round(width/w0, 6)],
                obb_xy=origin)


# Schema 1 is a separate gameplay layer. Keep LIBRARY and preview row order stable.
TEMPLATE_FILE = "building_templates.json"
SCHEMA = 1
VARIANTS = {
    "residential": ("village_house", "villa", "apartment_block"),
    "rural_agricultural": ("farmhouse", "barn", "greenhouse", "outbuilding"),
    "commercial": ("shopfront", "workshop", "market", "service"),
    "civic_industrial": ("municipal", "school", "warehouse", "depot", "church"),
    "ruin_shed": ("small_shed", "ruin", "garage", "utility"),
}
FAMILY = {variant: group for group, variants in VARIANTS.items() for variant in variants}
KINDS = {
    **{v: v for v in FAMILY},
    "house": "village_house", "terrace": "village_house", "detached": "villa",
    "apartments": "apartment_block", "farm": "farmhouse", "farm_auxiliary": "outbuilding",
    "retail": "shopfront", "shop": "shopfront", "commercial": "shopfront",
    "supermarket": "market", "office": "service", "civic": "municipal",
    "government": "municipal", "public": "municipal", "college": "school",
    "industrial": "warehouse", "transportation": "depot", "chapel": "church",
    "cathedral": "church", "shed": "small_shed", "ruins": "ruin", "garages": "garage",
    "roof": "utility", "storage_tank": "utility", "service": "utility",
}
# OSM building=service describes a utility structure. A service business uses office.
NAME_HINTS = {
    "abbaye": "church", "église": "church", "école": "school", "salle municipale": "municipal",
    "maison du parc": "municipal", "pharmacie": "shopfront", "halle ": "market",
    "les granges": "barn", "les vignerons": "farmhouse", "réservoir": "utility",
}
ZONES = {
    "residential": "domestic", "rural_agricultural": "farm", "commercial": "trade",
    "civic_industrial": "public", "ruin_shed": "salvage",
}


def variant_for(building, area, aspect):
    """Prefer retained use cues. Shape-only fallbacks are fictional kit choices."""
    kind = building["kind"]
    if kind in KINDS:
        return KINDS[kind]
    name = building.get("name", "").casefold()
    for prefix, variant in NAME_HINTS.items():
        if name.startswith(prefix):
            return variant
    if building["template_id"] == "civic_or_abbey":
        return "municipal"
    if area < 15:
        return "small_shed"
    if area < 45:
        return "outbuilding" if aspect >= 2.5 else "garage"
    if building["floors"] >= 3:
        return "apartment_block"
    if area >= 450:
        return "depot" if aspect >= 2.5 else "warehouse"
    if aspect >= 3:
        return "barn" if area >= 150 else "workshop"
    if area >= 300:
        return "apartment_block"
    return "villa" if area >= 115 else "village_house"


def grid_xy(building, u, v):
    """Kit metres (+u long axis, +v left) to local GEO-01 east, north."""
    x, y = building["obb_xy"]
    angle = math.radians(building["yaw_deg"])
    c, s = math.cos(angle), math.sin(angle)
    return x + c*u - s*v, y + s*u + c*v


def _offset(building, point):
    x, y = building["obb_xy"]
    dx, dy = point.x - x, point.y - y
    angle = math.radians(building["yaw_deg"])
    c, s = math.cos(angle), math.sin(angle)
    return [round(c*dx + s*dy, 3), round(-s*dx + c*dy, 3)]


def _slots(building, exterior, area, variant):
    if variant == "ruin":
        return dict(doors=[], windows=[])
    small = FAMILY[variant] == "ruin_shed"
    doors = 2 if not small and area >= 250 else 1
    windows = 0 if small else min(6, int(exterior.length / 10))
    n = doors + windows
    phase = int(building["variation_id"][:4], 16) / 65536
    points = [_offset(building, exterior.interpolate((i + phase) / n, normalized=True))
              for i in range(n)]
    # Put the second entrance roughly half a perimeter from the first.
    entries = [points.pop(0)]
    if doors == 2:
        entries.append(points.pop(n//2 - 1))
    return dict(doors=entries, windows=points)


def _anchors(building, polygon, area):
    from shapely import contains_xy

    count = min(4, 1 + int(area / 90))
    candidates = [_offset(building, polygon.representative_point())]
    for u, v in ((-0.25, 0), (0.25, 0), (0, 0.25), (0, -0.25)):
        candidates.append([round(u*building["length_m"], 3), round(v*building["width_m"], 3)])
    anchors = []
    for u, v in candidates:
        # Test the serialized offsets. A box centre may sit in a courtyard.
        if (contains_xy(polygon, *grid_xy(building, u, v))
                and all(math.hypot(u-x, v-y) >= 1 for x, y, _ in anchors)):
            anchors.append([u, v, (1, 0.8, 0.6, 0.4)[len(anchors)]])
            if len(anchors) == count:
                break
    if not anchors:
        raise ValueError(f"No interior anchor for {building['id']}")
    return anchors


def _shelter(area, floors, variant, slots):
    doors, windows = len(slots["doors"]), len(slots["windows"])
    covered = variant not in {"ruin", "greenhouse", "utility"}
    score = (0.35 + 0.45*min(area/120, 1) + 0.1*(floors > 1)
             - 0.08*doors - 0.03*windows) if covered else 0
    score = round(max(0, min(1, score)), 3)
    tier = "high" if score >= 0.65 else "medium" if score >= 0.4 else "low"
    return dict(score=score, defensibility_tier=tier,
                solar_roof_kw_est=round(area*0.05, 2) if covered else 0,
                generator_vent_ok=covered and area >= 60 and doors + windows >= 2,
                water_catchment_ok=covered and area >= 25)


def classify(building):
    """Compile one serialized buildings.json row. No raw tags or neighbouring layers."""
    from shapely.geometry import shape

    polygon = shape(building["geometry"])
    if polygon.geom_type != "Polygon" or not polygon.is_valid or polygon.area <= 0:
        raise ValueError(f"Invalid footprint for {building['id']}")
    area = round(polygon.area, 4)
    length, width = building["length_m"], building["width_m"]
    aspect = round(length/width, 4)
    variant = variant_for(building, area, aspect)
    family = FAMILY[variant]
    slots = _slots(building, polygon.exterior, area, variant)
    zone = "tools" if variant in {"workshop", "warehouse", "depot"} else ZONES[family]
    return dict(id=building["id"], template_id=f"{family}.{variant}", archetype=family,
                variant=variant, orientation_deg=building["yaw_deg"], footprint_m2=area,
                length_m=length, width_m=width, aspect_ratio=aspect,
                estimated_floors=building["floors"], estimated_height_m=building["height_m"],
                barricade_slots=slots, loot_zone=zone, loot_node_anchors=_anchors(building, polygon, area),
                shelter_viability=_shelter(area, building["floors"], variant, slots))


def _verified_json(bundle, manifest, filename):
    raw = (Path(bundle) / filename).read_bytes()
    meta = manifest["artifacts"][filename]
    if len(raw) != meta["bytes"] or hashlib.sha256(raw).hexdigest() != meta["sha256"]:
        raise ValueError(f"Artifact mismatch: {filename}")
    return json.loads(raw)


def read_buildings(bundle, manifest):
    if manifest["schema"] != 1:
        raise ValueError("Unsupported GEO-01 schema")
    buildings = _verified_json(bundle, manifest, "buildings.json")
    if (not buildings or len(buildings) != manifest["feature_counts"]["buildings"]
            or len({b["id"] for b in buildings}) != len(buildings)):
        raise ValueError("Building count or duplicate ID")
    return buildings


def load_building_templates(bundle):
    """UE importer entry point. Standard library only, no geometry reconstruction.

    Return ID-sorted gameplay records with obb_xy, elevation_m and variation_id
    joined from buildings.json. Base pivot in UE cm is 100*(east,-north,elevation),
    yaw is -orientation_deg. Each door/window [u,v] and loot [u,v,weight] uses
    actor-local (100*u,-100*v) cm before yaw. Array indices are stable per version.
    """
    manifest = json.loads((Path(bundle) / "manifest.json").read_bytes())
    source = {b["id"]: b for b in read_buildings(bundle, manifest)}
    data = _verified_json(bundle, manifest, TEMPLATE_FILE)
    if data["schema"] != SCHEMA or manifest["building_templates"]["schema"] != SCHEMA:
        raise ValueError("Unsupported building template schema")
    rows = data["buildings"]
    if (manifest["building_templates"]["count"] != len(rows)
            or [row["id"] for row in rows] != sorted(source)):
        raise ValueError("Building template coverage or ordering")
    for row in rows:
        b = source[row["id"]]
        row.update(obb_xy=b["obb_xy"], elevation_m=b["elevation_m"], variation_id=b["variation_id"])
    return rows


def ue_placement(row):
    """Convert one loaded row for an unscaled actor with a ground-centred pivot.

    Opening IDs are local to the site. Keep the source ID for persistence.
    Scale the mesh child to size_cm, never scale the offsets a second time.
    """
    east, north = row["obb_xy"]
    openings = []
    for kind, key, first in (("Door", "doors", 1), ("Window", "windows", 2)):
        for i, (u, v) in enumerate(row["barricade_slots"][key]):
            openings.append(dict(opening_id=first + 2*i, kind=kind, xy_cm=(100*u, -100*v)))
    return dict(location_cm=(100*east, -100*north, 100*row["elevation_m"]),
                yaw_deg=-row["orientation_deg"],
                size_cm=(100*row["length_m"], 100*row["width_m"], 100*row["estimated_height_m"]),
                openings=openings,
                loot=[(100*u, -100*v, weight) for u, v, weight in row["loot_node_anchors"]])
