"""Overpass ways and multipolygons clipped in the local Lambert-93 frame."""
import json

import shapely as shp
from pyproj import Transformer
from shapely.geometry import LineString, Point, Polygon, box, mapping

from . import CENTER, compact
from .fetch import validate_osm
from .templates import SCHEMA, assign, classify
from .terrain import sample

TO_GRID = Transformer.from_crs(4326, 2154, always_xy=True)
TO_GEO = Transformer.from_crs(2154, 4326, always_xy=True)
BOUNDS = box(-2000, -2000, 2000, 2000)
POI_KEYS = ("historic", "place", "tourism", "amenity", "man_made", "leisure", "natural", "building")
# Stable map index. Fail loudly on a changed source instead of inventing labels.
LABELS = (
    "node/26694440", "way/155500653", "node/5016004058", "node/8221610396",
    "way/1189614859", "way/155499918", "way/702252826", "way/155491913",
    "node/5016051203", "node/473102624",
)


def project(points):
    xs, ys = TO_GRID.transform([p["lon"] for p in points], [p["lat"] for p in points])
    return [(x-CENTER[0], y-CENTER[1]) for x, y in zip(xs, ys)]


def anchor(point, grid):
    x, y = round(point.x, 3), round(point.y, 3)
    east, north = round(CENTER[0]+x, 3), round(CENTER[1]+y, 3)
    return dict(xy=[x, y], epsg2154=[east, north],
                lonlat=[round(v, 8) for v in TO_GEO.transform(east, north)],
                elevation_m=round(float(sample(grid, x, y)), 3))


def geometry(element):
    if element["type"] == "node":
        return Point(project([element])[0])
    if element["type"] == "relation":
        lines = [LineString(project(m["geometry"])) for m in element["members"]
                 if m["type"] == "way" and m["role"] in ("outer", "inner", "")]
        return shp.build_area(shp.MultiLineString(lines))
    points = project(element["geometry"])
    tags = element["tags"]
    if (points[0] == points[-1] and len(points) >= 4
            and not ("highway" in tags or "waterway" in tags)):
        return Polygon(points)
    return LineString(points)


def parts(geom):
    if geom.is_empty:
        return
    if hasattr(geom, "geoms"):
        for member in geom.geoms:
            yield from parts(member)
    else:
        yield geom


def build(data, grid):
    validate_osm(data)
    layers = {key: [] for key in ("buildings", "roads_trails", "waterways", "landuse", "landmarks")}
    elements = sorted(data["elements"], key=lambda e: (e["type"], e["id"]))
    outer = {m["ref"] for e in elements if e["type"] == "relation" and "building" in e["tags"]
             for m in e["members"] if m["role"] == "outer"}
    for e in elements:
        tags = e["tags"]
        source = f"{e['type']}/{e['id']}"
        geom = geometry(e)
        if not geom.is_valid:
            geom = shp.make_valid(geom)
        clipped = shp.set_precision(shp.set_precision(geom.intersection(BOUNDS), 0.01), 0)
        if clipped.is_empty:
            continue
        name = tags.get("name")
        if name and any(k in tags for k in POI_KEYS) and BOUNDS.covers(geom.centroid):
            layers["landmarks"].append(dict(id=source, name=name, **anchor(geom.centroid, grid)))
        for index, part in enumerate(parts(clipped)):
            if part.geom_type == "Point":
                continue
            uid = source if not index else f"{source}#{index}"
            feature = dict(id=uid, geometry=mapping(part), **anchor(part.centroid, grid))
            if name:
                feature["name"] = name
            if part.geom_type == "LineString":
                for tag, key in (("highway", "roads_trails"), ("waterway", "waterways")):
                    if tag in tags:
                        layers[key].append(dict(feature, kind=tags[tag], length_m=round(part.length, 2)))
                continue
            if tags.get("building", "no") != "no" and not (e["type"] == "way" and e["id"] in outer):
                layers["buildings"].append(dict(feature, kind=tags["building"], **assign(part, tags, uid)))
            kind = tags.get("landuse") or tags.get("natural") or tags.get("leisure")
            if kind:
                layers["landuse"].append(dict(feature, kind=kind))
    return layers


def template_layer(buildings):
    """Do not reorder the input. GLB triangle picking depends on its order."""
    return dict(schema=SCHEMA, buildings=[classify(b) for b in sorted(buildings, key=lambda b: b["id"])])


def write(layers, out):
    for name, features in layers.items():
        if name == "landmarks":
            geojson = [dict(type="Feature", properties=f,
                            geometry=dict(type="Point", coordinates=f["lonlat"])) for f in features]
            (out / "landmarks.geojson").write_text(
                compact(dict(type="FeatureCollection", features=geojson))+"\n", encoding="utf-8", newline="\n")
        else:
            (out / f"{name}.json").write_text(compact(features)+"\n", encoding="utf-8", newline="\n")


def read(out):
    layers = {key: json.loads((out / f"{key}.json").read_text(encoding="utf-8"))
              for key in ("buildings", "roads_trails", "waterways", "landuse")}
    landmarks = json.loads((out / "landmarks.geojson").read_text(encoding="utf-8"))
    layers["landmarks"] = [f["properties"] for f in landmarks["features"]]
    return layers
