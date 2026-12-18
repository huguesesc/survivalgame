"""D-022 graybox heuristics. Dimensions in metres, yaw CCW from grid east."""
import hashlib
import math
import re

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


def assign(polygon, tags, source_id):
    obb = polygon.minimum_rotated_rectangle
    a, b, c = list(obb.exterior.coords)[:3]
    if math.dist(a, b) < math.dist(b, c):
        a, b = b, c
    length = math.dist(a, b)
    width = obb.area/length
    yaw = math.degrees(math.atan2(b[1]-a[1], b[0]-a[0])) % 180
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
                yaw_deg=round(yaw, 5) % 180, scale_xy=[round(length/l0, 6), round(width/w0, 6)],
                obb_xy=[round(v, 3) for v in obb.centroid.coords[0]])
