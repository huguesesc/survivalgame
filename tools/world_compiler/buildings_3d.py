"""Package 22: BD TOPO / Overture conflation into deterministic buildings_3d metadata.

Footprints stay the OSM footprints already compiled in buildings.json, so every row
joins building_templates.json (D-022) by source id. Heights, floors, usage and roof
rise come from IGN BD TOPO where a footprint match is confident, then Overture Maps,
then the D-022 estimate. Ground elevations are sampled from the compiled surround
heightmap (IGN RGE ALTI). Status of every rule here is R (recommendation).
"""
import hashlib
import json
import math
from collections import Counter
from pathlib import Path

import numpy as np
import shapely
from PIL import Image
from pyproj import Transformer
from shapely.geometry import shape
from shapely.geometry.polygon import orient
from shapely.ops import transform as shp_transform

from . import CENTER, SIZE, compact

OUTPUT_FILE = "buildings_3d.json"
SCHEMA = 1
MATCH_MIN_COVERAGE = 0.5
FLAT_RISE_M = 0.5
MIN_PITCHED_RISE_M = 0.8
MAX_ROOF_RISE_M = 4.0
FOUNDATION_M = 0.3
MIN_UPHILL_WALL_M = 2.2
DEFAULT_STOREY_M = 3.0
BDTOPO_FILE = "bdtopo_batiment_gemenos.geojson"
OVERTURE_FILE = "overture_building_gemenos.geojson"
OVERTURE_PART_FILE = "overture_building_part_gemenos.geojson"

SOURCES = {
    "IGN-BDTOPO": {
        "attribution": "Source IGN, BD TOPO® (bâtiment), Licence Ouverte Etalab 2.0",
        "license": "https://www.etalab.gouv.fr/licence-ouverte-open-licence/",
        "source": "https://data.geopf.fr/wfs (BDTOPO_V3:batiment)",
    },
    "OVERTURE": {
        "attribution": "Overture Maps Foundation, buildings theme, © OpenStreetMap contributors and Microsoft, ODbL 1.0",
        "license": "https://opendatacommons.org/licenses/odbl/1-0/",
        "source": "https://overturemaps.org",
    },
    "OSM": {
        "attribution": "© OpenStreetMap contributors, Open Database License (ODbL) 1.0",
        "license": "https://opendatacommons.org/licenses/odbl/1-0/",
        "source": "https://www.openstreetmap.org/copyright",
    },
    "IGN-ALT": {
        "attribution": "Source IGN, RGE ALTI® (France métropolitaine), Licence Ouverte Etalab 2.0",
        "license": "https://www.etalab.gouv.fr/licence-ouverte-open-licence/",
        "source": "https://www.data.gouv.fr/datasets/rge-alti-r",
    },
}

_TO_LAMBERT = Transformer.from_crs(4326, 2154, always_xy=True)


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def _local(geom):
    geom = shp_transform(lambda x, y, z=None: _TO_LAMBERT.transform(x, y), geom)
    geom = shp_transform(lambda x, y, z=None: (x - CENTER[0], y - CENTER[1]), geom)
    if not geom.is_valid:
        geom = shapely.make_valid(geom)
    return geom


def _read_features(path):
    doc = json.loads(Path(path).read_text(encoding="utf-8"))
    rows = []
    for feature in doc["features"]:
        geom = _local(shape(feature["geometry"]))
        if geom.is_empty or geom.area <= 0:
            continue
        uid = feature["properties"].get("cleabs") or feature.get("id")
        rows.append((str(uid), geom, feature["properties"]))
    rows.sort(key=lambda r: r[0])
    return rows, doc.get("overture_release")


class Heightmap:
    """Surround Landscape PNG decoded to metres, sampled in local metres."""

    def __init__(self, bundle, manifest):
        elevation = manifest["elevation"]
        codes = np.asarray(Image.open(Path(bundle) / "surround_height.png")).astype(np.float64)
        if codes.shape != (SIZE, SIZE):
            raise ValueError("Unexpected surround heightmap shape")
        self.z = elevation["min_m"] + codes * elevation["metres_per_code"]
        self.step = 4000 / (SIZE - 1)

    def sample(self, east, north):
        top = SIZE - 1
        x = min(max((east + 2000) / self.step, 0.0), top)
        y = min(max((2000 - north) / self.step, 0.0), top)
        i, j = min(int(x), top - 1), min(int(y), top - 1)
        u, v = x - i, y - j
        z = self.z
        return float((1 - v) * ((1 - u) * z[j, i] + u * z[j, i + 1])
                     + v * ((1 - u) * z[j + 1, i] + u * z[j + 1, i + 1]))


def best_match(polygon, tree, rows):
    """Candidate with the largest intersection; coverage is intersection / footprint area."""
    best = None
    for index in sorted(int(i) for i in tree.query(polygon, predicate="intersects")):
        uid, geom, props = rows[index]
        inter = polygon.intersection(geom).area
        if inter <= 0:
            continue
        key = (-inter, uid)
        if best is None or key < best[0]:
            best = (key, uid, props, inter / polygon.area, inter / geom.area)
    if best is None:
        return None
    _, uid, props, coverage, share = best
    return dict(id=uid, props=props, coverage=coverage, share=share)


def _positive(value):
    try:
        value = float(value)
    except (TypeError, ValueError):
        return None
    return value if math.isfinite(value) and value > 0 else None


def _roof_from_overture(props):
    value = (props or {}).get("roof_shape")
    if not value:
        return None
    value = str(value).lower()
    return {"flat": "flat", "gabled": "gabled", "hipped": "hipped", "pyramidal": "pyramidal",
            "skillion": "skillion", "shed": "skillion", "half-hipped": "hipped"}.get(value, value)


def heuristic_roof(template_row, rise, light):
    """Roof type when no source tags one. Rise is the BD TOPO roof altitude span."""
    variant = template_row["variant"]
    if variant == "church":
        return "gabled"
    if rise is not None and rise < FLAT_RISE_M:
        return "flat"
    if variant in {"small_shed", "garage", "utility", "ruin"} and light:
        return "skillion"
    if template_row["aspect_ratio"] >= 1.6:
        return "gabled"
    return "hipped"


def heuristic_rise(roof_type, width, eave):
    if roof_type == "flat":
        return 0.0
    if roof_type == "skillion":
        return min(1.0, max(0.4, 0.08 * width))
    return min(MAX_ROOF_RISE_M, max(MIN_PITCHED_RISE_M, 0.2 * width), max(MIN_PITCHED_RISE_M, 0.6 * eave))


def _rings(polygon):
    polygon = orient(polygon, sign=1.0)
    rings = [polygon.exterior, *polygon.interiors]
    return [[[round(x, 2), round(y, 2)] for x, y in ring.coords[:-1]] for ring in rings]


def build_layer(bundle, raw):
    bundle, raw = Path(bundle), Path(raw)
    manifest = json.loads((bundle / "manifest.json").read_bytes())
    buildings = json.loads((bundle / "buildings.json").read_bytes())
    templates = {r["id"]: r for r in json.loads((bundle / "building_templates.json").read_bytes())["buildings"]}
    bdtopo, _ = _read_features(raw / BDTOPO_FILE)
    overture, release = _read_features(raw / OVERTURE_FILE)
    parts, _ = _read_features(raw / OVERTURE_PART_FILE) if (raw / OVERTURE_PART_FILE).exists() else ([], None)
    tb, to = shapely.STRtree([r[1] for r in bdtopo]), shapely.STRtree([r[1] for r in overture])
    dem = Heightmap(bundle, manifest)
    rows = []
    for b in sorted(buildings, key=lambda r: r["id"]):
        polygon = shape(b["geometry"])
        if not polygon.is_valid:
            polygon = shapely.make_valid(polygon)
        template = templates[b["id"]]
        mb = best_match(polygon, tb, bdtopo)
        mo = best_match(polygon, to, overture)
        bd = mb["props"] if mb and mb["coverage"] >= MATCH_MIN_COVERAGE else None
        ov = mo["props"] if mo and mo["coverage"] >= MATCH_MIN_COVERAGE else None

        # Ground: lowest and highest DEM samples on the footprint boundary and centroid.
        pts = [c for ring in _rings(polygon) for c in ring] + [list(polygon.centroid.coords[0])]
        samples = [dem.sample(x, y) for x, y in pts]
        ground_min, ground_max = min(samples), max(samples)

        rise = None
        if bd is not None:
            top, low = bd.get("altitude_maximale_toit"), bd.get("altitude_minimale_toit")
            if top is not None and low is not None and top >= low:
                rise = float(top) - float(low)

        bd_height = _positive(bd.get("hauteur")) if bd else None
        ov_height = _positive(ov.get("height")) if ov else None
        if bd_height:
            eave, height_source = bd_height, "bdtopo_hauteur"
        elif ov_height:
            eave, height_source = ov_height, "overture_height"
        else:
            eave, height_source = float(b["height_m"]), "d022_estimate"

        tagged = _roof_from_overture(ov)
        light = bool(bd.get("construction_legere")) if bd else False
        if tagged:
            roof_type, roof_source = tagged, "overture_roof_shape"
        else:
            roof_type, roof_source = heuristic_roof(template, rise, light), "heuristic"
        if roof_type == "flat":
            roof_rise, rise_source = 0.0, "flat_roof"
        elif rise is not None and rise >= FLAT_RISE_M:
            roof_rise, rise_source = min(rise, MAX_ROOF_RISE_M), "bdtopo_roof_altitudes"
        else:
            roof_rise, rise_source = heuristic_rise(roof_type, b["width_m"], eave), "heuristic"

        floors, floors_source = int(b["floors"]), "d022_estimate"
        if bd and isinstance(bd.get("nombre_d_etages"), int) and bd["nombre_d_etages"] > 0:
            floors, floors_source = bd["nombre_d_etages"], "bdtopo_nombre_d_etages"
        elif ov and isinstance(ov.get("num_floors"), int) and ov["num_floors"] > 0:
            floors, floors_source = ov["num_floors"], "overture_num_floors"

        usage = None
        if bd and bd.get("usage_1") and bd["usage_1"] != "Indifférencié":
            usage = bd["usage_1"]
        elif ov and (ov.get("class") or ov.get("subtype")):
            usage = ov.get("class") or ov.get("subtype")

        eave_z = ground_min + eave
        clearance = "bdtopo_low_ground" if height_source == "bdtopo_hauteur" else "dem_low_ground"
        if eave_z < ground_max + MIN_UPHILL_WALL_M:
            eave_z = ground_max + MIN_UPHILL_WALL_M
            clearance = "raised_above_uphill_ground"

        rows.append({
            "id": b["id"],
            "footprint": _rings(polygon),
            "base_z_m": round(ground_min - FOUNDATION_M, 3),
            "ground_min_z_m": round(ground_min, 3),
            "ground_max_z_m": round(ground_max, 3),
            "eave_z_m": round(eave_z, 3),
            "ridge_z_m": round(eave_z + roof_rise, 3),
            "eave_height_m": round(eave, 3),
            "roof_rise_m": round(roof_rise, 3),
            "roof_type": roof_type,
            "ridge_yaw_deg": b["yaw_deg"],
            "floors": floors,
            "usage": usage,
            "bdtopo_nature": bd.get("nature") if bd else None,
            "light_construction": light if bd else None,
            "template_id": template["template_id"],
            "archetype": template["archetype"],
            "variant": template["variant"],
            "sources": {
                "footprint": "osm",
                "height": height_source,
                "roof_type": roof_source,
                "roof_rise": rise_source,
                "floors": floors_source,
                "eave_reference": clearance,
                "bdtopo_id": mb["id"] if bd else None,
                "bdtopo_coverage": round(mb["coverage"], 3) if mb else 0.0,
                "overture_id": mo["id"] if ov else None,
                "overture_coverage": round(mo["coverage"], 3) if mo else 0.0,
            },
        })
    stats = summarize(rows)
    stats["overture_building_parts_in_aoi"] = len(parts)
    inputs = {}
    for name in (BDTOPO_FILE, OVERTURE_FILE, OVERTURE_PART_FILE):
        if (raw / name).exists():
            inputs[name] = dict(bytes=(raw / name).stat().st_size, sha256=digest(raw / name))
    layer = {
        "schema": SCHEMA,
        "status": "R",
        "frame": "local Lambert-93 metres, east/north, origin EPSG:2154 " + ",".join(map(str, CENTER)),
        "vertical": "metres, same datum as the compiled IGN RGE ALTI heightmaps",
        "rules": {
            "match_min_coverage": MATCH_MIN_COVERAGE,
            "flat_rise_m": FLAT_RISE_M,
            "foundation_m": FOUNDATION_M,
            "min_uphill_wall_m": MIN_UPHILL_WALL_M,
            "eave_reference": "ground_min_z_m + eave height (BD TOPO hauteur runs from lowest ground to lowest roof), raised to ground_max_z_m + 2.2 m where the uphill wall would be shorter",
            "roof_rise_note": "BD TOPO altitude_maximale_toit - altitude_minimale_toit; on slopes this span also includes the terrain drop, so it is capped at 4 m",
            "base_reference": "ground_min_z_m - foundation",
        },
        "sources": SOURCES,
        "inputs": inputs,
        "overture_release": release,
        "stats": stats,
        "buildings": rows,
    }
    return layer


def summarize(rows):
    src = [r["sources"] for r in rows]
    return {
        "count": len(rows),
        "bdtopo_matched": sum(s["bdtopo_id"] is not None for s in src),
        "overture_matched": sum(s["overture_id"] is not None for s in src),
        "height_sources": dict(sorted(Counter(s["height"] for s in src).items())),
        "roof_type_sources": dict(sorted(Counter(s["roof_type"] for s in src).items())),
        "eave_references": dict(sorted(Counter(s["eave_reference"] for s in src).items())),
        "roof_types": dict(sorted(Counter(r["roof_type"] for r in rows).items())),
        "roof_rise_sources": dict(sorted(Counter(s["roof_rise"] for s in src).items())),
        "floor_sources": dict(sorted(Counter(s["floors"] for s in src).items())),
        "usage_known": sum(r["usage"] is not None for r in rows),
    }


def encode(layer):
    return (compact(layer) + "\n").encode("utf-8")


def write_buildings_3d(bundle, raw):
    """Build, verify inputs and register buildings_3d.json plus manifest credits."""
    bundle = Path(bundle)
    layer = build_layer(bundle, raw)
    path = bundle / OUTPUT_FILE
    path.write_bytes(encode(layer))
    doc = json.loads((bundle / "manifest.json").read_bytes())
    doc["artifacts"][OUTPUT_FILE] = dict(bytes=path.stat().st_size, sha256=digest(path),
                                         inputs=["OSM", "IGN-ALT", "IGN-BDTOPO", "OVERTURE"],
                                         derived_from=["buildings.json", "building_templates.json",
                                                       "surround_height.png"])
    doc["buildings_3d"] = dict(schema=SCHEMA, status="R", **layer["stats"])
    for key in ("IGN-BDTOPO", "OVERTURE"):
        doc["credits"][key] = SOURCES[key]
    doc["buildings_3d_inputs"] = layer["inputs"]
    (bundle / "manifest.json").write_text(json.dumps(doc, indent=2, sort_keys=True, allow_nan=False,
                                                     ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
    return layer
