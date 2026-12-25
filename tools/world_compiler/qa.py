"""Offline checks for a compiled bundle, independent of the raw cache."""
import hashlib
import json
import math
import struct

import numpy as np
from PIL import Image

from . import AOI, CENTER, SIZE
from .fetch import digest
from .manifest import stats
from .templates import LIBRARY
from .vectors import LABELS, TO_GRID, read


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check_glb(path):
    data = path.read_bytes()
    magic, version, length, size, kind = struct.unpack_from("<4sIII4s", data)
    require((magic, version, length, kind) == (b"glTF", 2, len(data), b"JSON"), "Invalid GLB header")
    doc = json.loads(data[20:20+size])
    count, tag = struct.unpack_from("<I4s", data, 20+size)
    binary = memoryview(data)[28+size:]
    require(tag == b"BIN\0" and count == len(binary) == doc["buffers"][0]["byteLength"], "GLB BIN")
    require(doc["asset"]["version"] == "2.0" and
            [m["name"] for m in doc["meshes"]] == ["Terrain", "Buildings"], "Missing GLB meshes")

    def get(index):
        a = doc["accessors"][index]
        view = doc["bufferViews"][a["bufferView"]]
        start, length = view["byteOffset"], view["byteLength"]
        require(start % 4 == 0 and start+length <= count and length > 0, "GLB view")
        dtype = {5126: "<f4", 5123: "<u2", 5125: "<u4", 5121: "u1"}[a["componentType"]]
        columns = {"SCALAR": 1, "VEC3": 3, "VEC4": 4}[a["type"]]
        return np.frombuffer(binary[start:start+length], dtype).reshape(a["count"], columns)

    for mesh in doc["meshes"]:
        p = mesh["primitives"][0]
        xyz = get(p["attributes"]["POSITION"])
        indices = get(p["indices"])
        require(np.isfinite(xyz).all() and len(get(p["attributes"]["COLOR_0"])) == len(xyz), "GLB vertices")
        require(len(indices) % 3 == 0 and indices.max() < len(xyz), "Invalid triangle indices")
    return doc


def qa(out):
    doc = json.loads((out / "manifest.json").read_text(encoding="utf-8"))
    require(doc["aoi"] == AOI, "Unexpected AOI")
    expected = set(doc["artifacts"]) | {"manifest.json"}
    require({p.name for p in out.iterdir()} == expected, "File set differs from manifest")
    require(sum(p.stat().st_size for p in out.iterdir()) < 10_000_000, "Bundle over budget")
    for name, meta in doc["artifacts"].items():
        path = out / name
        require(path.stat().st_size == meta["bytes"] and digest(path) == meta["sha256"], name)
    for extent in ("core", "surround"):
        for layer in ("height", "forest", "landuse", "slope"):
            with Image.open(out / f"{extent}_{layer}.png") as image:
                a = np.asarray(image)
                require(a.shape == (SIZE, SIZE) and a.min() < a.max(), f"{extent} {layer}")
                require(a.dtype == (np.uint16 if layer == "height" else np.uint8), "PNG depth")
    layers = read(out)
    require(all(doc[k] == v for k, v in stats(layers).items()), "Layer statistics")
    for group in layers.values():
        for f in group:
            grid = TO_GRID.transform(*f["lonlat"])
            require(math.dist(grid, f["epsg2154"]) < 0.002 and
                    math.dist(grid, np.add(f["xy"], CENTER)) < 0.002, f["id"])
            require(max(map(abs, f["xy"])) <= 2000 and 80 < f["elevation_m"] < 900, f["id"])
    places = layers["landmarks"]
    require(set(LABELS) <= {f["id"] for f in places}, "Missing reference points")
    require(len({f["name"] for f in places if max(map(abs, f["xy"])) <= 1000}) >= 10, "Core names")
    for b in layers["buildings"]:
        seed = hashlib.sha256(f"D-022/v1/{b['id']}".encode()).hexdigest()[:12]
        require(b["template_id"] in LIBRARY and b["variation_id"] == seed and
                0 <= b["yaw_deg"] < 180 and b["length_m"] >= b["width_m"] > 0 and
                min(b["height_m"], b["floors"], *b["scale_xy"]) > 0, b["id"])
    check_glb(out / "preview.glb")
    return doc["feature_counts"]
