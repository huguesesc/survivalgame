"""Sequential, cached acquisition. Never accept a WMS exception or partial Overpass result."""
import hashlib
import json
import time
from datetime import datetime, timezone

import requests
import rasterio

from . import AOI, RAW, compact

IGN = "https://data.geopf.fr/wms-r"
LAYER = "ELEVATION.ELEVATIONGRIDCOVERAGE.HIGHRES"
OVERPASS = (
    "https://overpass-api.de/api/interpreter",
    "https://overpass.kumi.systems/api/interpreter",
    "https://overpass.openstreetmap.fr/api/interpreter",
)
HEADERS = {"User-Agent": "SurvivalGameWorldCompiler/0.1 (GEO-01; github.com/huguesesc/survivalgame)"}


def tiles():
    # One extra sample on every side for bilinear sampling at landscape vertices.
    west, south, east, north = AOI["surround"]["bbox_2154"]
    for y in range(south, north, 2000):
        for x in range(west, east, 2000):
            bounds = [x-1, y-1, x+2001, y+2001]
            params = dict(SERVICE="WMS", VERSION="1.3.0", REQUEST="GetMap", LAYERS=LAYER,
                          CRS="EPSG:2154", BBOX=",".join(map(str, bounds)), WIDTH=2002,
                          HEIGHT=2002, FORMAT="image/geotiff", STYLES="")
            yield f"ign_{x}_{y}.tif", params


def query():
    w, s, e, n = AOI["surround"]["bbox_4326"]
    return f"""[out:json][timeout:90][bbox:{s},{w},{n},{e}];
(
  way[building];way[highway];way[waterway];way[landuse];way[natural];way[leisure=park];
  rel[type=multipolygon][~"^(building|landuse|natural|waterway|leisure)$"~"."];
  nw[name][~"^(place|historic|tourism|amenity|man_made|leisure|natural)$"~"."];
);
out geom;"""


def validate_osm(data):
    if data.get("remark") or not data.get("elements") or not data.get("osm3s", {}).get("timestamp_osm_base"):
        raise ValueError(f"Incomplete Overpass response: {data.get('remark')}")


def validate_tile(path, params):
    with rasterio.open(path) as src:
        bounds = tuple(map(float, params["BBOX"].split(",")))
        # IGN WMS may name EPSG:2154 but omit the datum authority in its WKT.
        expected = rasterio.CRS.from_epsg(2154).to_dict()
        actual = src.crs.to_dict() if src.crs else {}
        keys = ("proj", "lat_0", "lon_0", "lat_1", "lat_2", "x_0", "y_0", "units")
        lambert = src.crs and (src.crs.to_epsg() == 2154 or (
            src.crs.to_wkt().startswith('PROJCS["EPSG:2154",')
            and all(actual.get(k) == expected[k] for k in keys)))
        if (src.driver != "GTiff" or not lambert
                or (src.width, src.height, src.count) != (2002, 2002, 1)
                or tuple(src.bounds) != bounds or src.transform.a != 1 or src.transform.e != -1):
            raise ValueError(f"Unexpected WMS grid: {src.profile}")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def acquire(raw, name, urls, params):
    path = raw / name
    meta = raw / (name + ".json")
    osm = name.endswith(".json")
    if path.exists() and meta.exists():
        record = json.loads(meta.read_text(encoding="utf-8"))
        if record["params"] == params and record["sha256"] == digest(path):
            return record
        raise ValueError(f"Changed request or damaged cache: archive {path} and its sidecar first")

    temp = raw / (name + ".part")
    for attempt in range(3):
        for url in urls:
            time.sleep(1.2 * 2**attempt)
            print("GET", url, name, flush=True)
            try:
                accept = "application/json" if osm else "image/geotiff"
                response = requests.get(url, params=params, headers={**HEADERS, "Accept": accept},
                                        timeout=(25, 115))
                response.raise_for_status()
                temp.write_bytes(response.content)
                if osm:
                    validate_osm(response.json())
                else:
                    validate_tile(temp, params)
                record = dict(url=response.url, params=params, sha256=digest(temp),
                              retrieved=datetime.now(timezone.utc).date().isoformat(),
                              bytes=temp.stat().st_size, last_modified=response.headers.get("Last-Modified"))
                temp.replace(path)
                meta.write_text(compact(record) + "\n", encoding="utf-8", newline="\n")
                return record
            except (requests.RequestException, ValueError, rasterio.errors.RasterioIOError) as error:
                print(str(error)[:350], flush=True)
            finally:
                temp.unlink(missing_ok=True)
    raise RuntimeError(f"No valid response for {name}")


def fetch(raw=RAW):
    raw.mkdir(parents=True, exist_ok=True)
    for name, params in tiles():
        acquire(raw, name, [IGN], params)
    acquire(raw, "osm.json", OVERPASS, {"data": query()})
