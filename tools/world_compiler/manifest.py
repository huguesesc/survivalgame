"""Reproducible compilation records. Only input provenance carries dates."""
import json
import platform
from collections import Counter
from importlib.metadata import version

import pyproj
import rasterio
import shapely

from . import AOI, CENTER, compact
from .ecology import ECOLOGY_FILE, INPUTS, build_ecology, ecology_stats
from .fetch import IGN, OVERPASS, digest, query, tiles
from .templates import LIBRARY, TEMPLATE_FILE
from .terrain import FOREST, MANAGED
from .vectors import LABELS, template_layer

CREDITS = {
    "IGN-ALT": {
        "attribution": "Source IGN, RGE ALTI® (France métropolitaine), Licence Ouverte Etalab 2.0",
        "source": "https://www.data.gouv.fr/datasets/rge-alti-r",
        "license": "https://www.etalab.gouv.fr/licence-ouverte-open-licence/",
        "update": "2024 product update cutoff per IGN. Individual WMS tile vintage unknown.",
        "vertical": "metres, NGF-IGN69 expected for mainland France, not encoded in tile CRS",
    },
    "OSM": {
        "attribution": "© OpenStreetMap contributors, Open Database License (ODbL) 1.0",
        "source": "https://www.openstreetmap.org/copyright",
        "license": "https://opendatacommons.org/licenses/odbl/1-0/",
    },
}


def sources(raw):
    records = {}
    for name, params in [*tiles(), ("osm.json", {"data": query()})]:
        record = json.loads((raw / (name+".json")).read_text(encoding="utf-8"))
        urls = OVERPASS if name == "osm.json" else [IGN]
        if (record["params"] != params or record["url"].split("?")[0] not in urls
                or record["bytes"] != (raw / name).stat().st_size
                or record["sha256"] != digest(raw / name)):
            raise ValueError(f"Cache integrity or request mismatch: {name}")
        record["source_id"] = "OSM" if name == "osm.json" else "IGN-ALT"
        records[name] = record
    return records


def stats(layers):
    buildings = layers["buildings"]
    if not buildings:
        raise ValueError("No building footprints")
    audit = {}
    for key in ("height", "levels"):
        missing = sum(b[key+"_estimated"] for b in buildings)
        audit[key] = dict(missing_or_unusable=missing, percent=round(100*missing/len(buildings), 3))
    # Assign whole records by centroid for a density comparison, without duplicating geometry.
    cells = {key: dict(buildings=0, record_bytes=0) for key in ("SW", "SE", "NW", "NE")}
    for b in buildings:
        x, y = b["xy"]
        cell = cells[("N" if y >= 0 else "S") + ("E" if x >= 0 else "W")]
        cell["buildings"] += 1
        cell["record_bytes"] += len(compact(b).encode())
    return dict(quadrants_4km2=cells,
                feature_counts={k: len(v) for k, v in layers.items()},
                core_anchor_counts={k: sum(max(map(abs, f["xy"])) <= 1000 for f in features)
                                    for k, features in layers.items()},
                roads_trails_m=round(sum(f["length_m"] for f in layers["roads_trails"]), 2),
                missing_attributes=audit,
                template_counts=Counter(b["template_id"] for b in buildings))


def write(out, records, layers, elevation):
    files = {}
    for path in out.iterdir():
        deps = ["IGN-ALT", "OSM"]
        if path.name.endswith(("_height.png", "_slope.png")):
            deps = ["IGN-ALT"]
        elif path.name.endswith(("_forest.png", "_landuse.png")):
            deps = ["OSM"]
        files[path.name] = dict(bytes=path.stat().st_size, sha256=digest(path), inputs=deps)
    packages = ("numpy", "pillow", "pyproj", "shapely", "requests", "rasterio", "matplotlib", "contourpy")
    tools = {name: version(name) for name in packages}
    tools.update(python=platform.python_version(), proj=pyproj.proj_version_str,
                 gdal=rasterio.__gdal_version__, geos=shapely.geos_version_string)
    doc = dict(package="M0/GEO-01", schema=1, aoi=AOI, artifacts=files, inputs=records,
               input_bytes=sum(r["bytes"] for r in records.values()), tools=tools,
               credits=CREDITS, elevation=elevation, templates=LIBRARY, map_labels=LABELS,
               masks=dict(forest=sorted(FOREST), landuse=sorted(MANAGED), slope="0..255 = 0..90 degrees"),
               transforms=dict(project="EPSG:4326 lon,lat -> EPSG:2154 east,north (always_xy)",
                               subtract_origin_m=CENTER, local="east,north (m)", png="NW first, rows south",
                               gltf="east,elevation,-north (m)", ue="east,-north,elevation (cm after x100)"),
               **stats(layers))
    write_templates(out, doc, layers["buildings"])
    write_ecology(out, doc)


def template_stats(layer):
    rows = layer["buildings"]
    return dict(schema=layer["schema"], count=len(rows),
                archetype_counts=Counter(row["archetype"] for row in rows),
                variant_counts=Counter(row["variant"] for row in rows),
                doors=sum(len(r["barricade_slots"]["doors"]) for r in rows),
                windows=sum(len(r["barricade_slots"]["windows"]) for r in rows),
                loot_node_anchors=sum(len(r["loot_node_anchors"]) for r in rows))


def write_templates(out, doc, buildings):
    layer = template_layer(buildings)
    path = out / TEMPLATE_FILE
    path.write_text(compact(layer)+"\n", encoding="utf-8", newline="\n")
    doc["building_templates"] = template_stats(layer)
    doc["artifacts"][TEMPLATE_FILE] = dict(bytes=path.stat().st_size, sha256=digest(path),
                                           inputs=["OSM"], derived_from="buildings.json")
    write_manifest(out, doc)


def write_ecology(out, doc):
    layer = build_ecology(out)
    path = out / ECOLOGY_FILE
    path.write_bytes((compact(layer) + "\n").encode())
    doc["ecology_zones"] = ecology_stats(layer)
    doc["artifacts"][ECOLOGY_FILE] = dict(bytes=path.stat().st_size, sha256=digest(path),
                                          inputs=["IGN-ALT", "OSM"], derived_from=list(INPUTS))
    write_manifest(out, doc)


def write_manifest(out, doc):
    (out / "manifest.json").write_text(json.dumps(doc, indent=2, sort_keys=True, allow_nan=False,
                                                  ensure_ascii=False)+"\n", encoding="utf-8", newline="\n")
