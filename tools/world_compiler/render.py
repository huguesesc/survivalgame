"""Small, self-contained map and glTF previews of the surround."""
import math
import struct
from functools import lru_cache

import contourpy
import matplotlib
import numpy as np
from PIL import Image, ImageDraw, ImageFont

from . import SIZE, compact
from .vectors import LABELS

PALETTE = {
    "village_house_small": ("Small house", "#d5783c"),
    "village_house_medium": ("Medium house", "#ab4130"),
    "townhouse_row": ("Townhouse row", "#88436d"),
    "civic_or_abbey": ("Civic / abbey", "#3b388a"),
    "barn_or_warehouse": ("Barn / warehouse", "#485f70"),
    "shed_outbuilding": ("Outbuilding", "#936445"),
}
INK = "#14363b"
PAPER = "#fcf8ee"
CORAL = "#e44726"


def relief(z):
    stops = [100, 230, 400, 550, 690, 790]
    colors = [(159, 189, 154), (126, 168, 139), (180, 191, 142),
              (215, 198, 148), (214, 176, 130), (240, 222, 194)]
    return np.stack([np.interp(z, stops, channel) for channel in zip(*colors)], axis=-1)


def surface_height(h, x, y):
    """Match the two triangles per GLB cell, including their shared diagonal."""
    last = len(h)-1
    x = max(0, min(last, (2000+x)*last/4000))
    y = max(0, min(last, (2000-y)*last/4000))
    i, j = min(int(x), last-1), min(int(y), last-1)
    u, v = x-i, y-j
    if u+v <= 1:
        return h[j, i]*(1-u-v) + h[j+1, i]*v + h[j, i+1]*u
    return h[j+1, i+1]*(u+v-1) + h[j, i+1]*(1-v) + h[j+1, i]*(1-u)


def box_vertices(b, heights):
    # Local ENU -> glTF east, up, south. Corners wind CCW when seen from above.
    x, y = b["obb_xy"]
    ground = surface_height(heights, x, y)
    yaw = math.radians(b["yaw_deg"])
    c, s = math.cos(yaw), math.sin(yaw)
    for h in (0, b["height_m"]):
        for i, j in [(-1, -1), (1, -1), (1, 1), (-1, 1)]:
            dx, dy = i*b["length_m"]/2, j*b["width_m"]/2
            yield x+c*dx-s*dy, ground+h, -(y+s*dx+c*dy)


def meshes(z, buildings):
    h = z[::4, ::4]
    n = len(h)
    x, south = np.meshgrid(np.linspace(-2000, 2000, n), np.linspace(-2000, 2000, n))
    a = np.arange(n*n).reshape(n, n)[:-1, :-1].ravel()
    faces = np.column_stack((a, a+n, a+1, a+1, a+n, a+n+1))
    yield "Terrain", np.dstack((x, h, south)), relief(h), faces

    vertices = [v for b in buildings for v in box_vertices(b, h)]
    colors = [bytes.fromhex(PALETTE[b["template_id"]][1][1:]) for b in buildings]
    faces = [0, 2, 1, 0, 3, 2, 4, 5, 6, 4, 6, 7]
    for i in range(4):
        j = (i+1) % 4
        faces.extend((i, j, j+4, i, j+4, i+4))
    indices = np.arange(len(buildings))[:, None]*8 + faces
    yield "Buildings", vertices, np.repeat([list(rgb) for rgb in colors], 8, axis=0), indices


def glb(z, buildings, path):
    blob = bytearray()
    accessors, views, objects, nodes = [], [], [], []

    def store(data, kind, component, dtype, **extras):
        array = np.asarray(data, dtype=dtype)
        views.append(dict(buffer=0, byteOffset=len(blob), byteLength=array.nbytes,
                          target=34963 if kind == "SCALAR" else 34962))
        blob.extend(array.tobytes())
        blob.extend(b"\0" * (-len(blob) % 4))
        accessors.append(dict(bufferView=len(views)-1, componentType=component,
                              count=len(array), type=kind, **extras))
        return len(accessors)-1

    for name, vertices, colors, indices in meshes(z, buildings):
        xyz = np.asarray(vertices, "<f4").reshape(-1, 3)
        rgba = np.column_stack((np.asarray(colors).reshape(-1, 3), np.full(len(xyz), 255)))
        position = store(xyz, "VEC3", 5126, "<f4", min=xyz.min(0).tolist(), max=xyz.max(0).tolist())
        color = store(rgba, "VEC4", 5121, "u1", normalized=True)
        component, dtype = (5123, "<u2") if len(xyz) <= 65535 else (5125, "<u4")
        index = store(indices.ravel(), "SCALAR", component, dtype)
        nodes.append(dict(name=name, mesh=len(objects)))
        objects.append(dict(name=name, primitives=[dict(attributes=dict(POSITION=position, COLOR_0=color),
                                                       indices=index, material=0)]))
    doc = dict(asset=dict(version="2.0", generator="GEO-01",
                          copyright="IGN RGE ALTI (Etalab 2.0) / © OpenStreetMap contributors (ODbL 1.0)"),
               scene=0, scenes=[dict(nodes=list(range(len(nodes))))], nodes=nodes,
               materials=[dict(pbrMetallicRoughness=dict(metallicFactor=0, roughnessFactor=1))],
               meshes=objects, buffers=[dict(byteLength=len(blob))], bufferViews=views, accessors=accessors)
    encoded = compact(doc).encode()
    encoded += b" " * (-len(encoded) % 4)
    path.write_bytes(struct.pack("<4sIII4s", b"glTF", 2, 28+len(encoded)+len(blob), len(encoded), b"JSON")
                     + encoded + struct.pack("<I4s", len(blob), b"BIN\0") + blob)


@lru_cache
def font(size, bold=False):
    face = "DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf"
    return ImageFont.truetype(f"{matplotlib.get_data_path()}/fonts/ttf/{face}", size)


def map_image(z, layers, path):
    side = 1344
    scale = side/4000
    dy, dx = np.gradient(z, 4000/(SIZE-1))
    light = (0.72 + 0.54*dx + 0.54*dy) / np.sqrt(1+dx*dx+dy*dy)
    pixels = relief(z) * (0.66 + 0.5*light[..., None])
    base = Image.fromarray(pixels.clip(0, 255).astype("uint8")).resize((side, side), Image.Resampling.BICUBIC)
    pen = ImageDraw.Draw(base, "RGBA")

    def project(p):
        return (2000+p[0])*scale, (2000-p[1])*scale

    contours = contourpy.contour_generator(z=z)
    for h in range(125, 800, 25):
        for line in contours.lines(h):
            pen.line(list(map(tuple, line*side/(SIZE-1))), fill=(68, 61, 31, 70 if h%100 == 0 else 32))
    for f in layers["roads_trails"]:
        points = list(map(project, f["geometry"]["coordinates"]))
        if f["kind"] in {"track", "footway", "steps", "bridleway", "path", "cycleway"}:
            pen.line(points, fill="#745636", width=1)
        else:
            width = 4 if f["kind"] in {"primary", "secondary", "tertiary"} else 2
            pen.line(points, fill="#685e4a", width=width+2, joint="curve")
            pen.line(points, fill="#fff5ce", width=width, joint="curve")
    for f in layers["waterways"]:
        points = list(map(project, f["geometry"]["coordinates"]))
        pen.line(points, fill="#035f89", width=5)
        pen.line(points, fill="#62d7fc", width=3)
    for f in layers["buildings"]:
        points = list(map(project, f["geometry"]["coordinates"][0]))
        pen.polygon(points, fill=PALETTE[f["template_id"]][1])
    pen.rectangle((0, 0, side-1, side-1), outline=INK, width=4)
    for inset, color, width in [(side//4-2, PAPER, 7), (side//4, CORAL, 3)]:
        pen.rectangle((inset, inset, side-inset, side-inset), outline=color, width=width)
    pen.polygon([(58, 31), (42, 84), (58, 73), (74, 84)], fill=INK, outline=PAPER, width=2)
    pen.text((58, 102), "N", fill=INK, font=font(19, True), anchor="mm", stroke_width=2, stroke_fill=PAPER)
    pen.rectangle((36, side-80, 36+500*scale, side-70), fill=INK)
    pen.rectangle((36+250*scale, side-80, 36+500*scale, side-70), fill=PAPER)
    pen.text((36, side-62), "0               500 m", fill=INK, font=font(17, True), stroke_width=2, stroke_fill=PAPER)

    canvas = Image.new("RGB", (side+460, side+206), PAPER)
    canvas.paste(base, (32, 127))
    d = ImageDraw.Draw(canvas)
    d.text((32, 23), "Gémenos  /  Saint-Pons", font=font(46, True), fill=INK)
    d.text((35, 83), "SAINTE-BAUME     •     LANDSCAPE STUDY     /     PROPOSED EXTENT", font=font(18, True), fill=INK)
    d.text((side+65, 36), "GEO–01   /   M0", font=font(28, True), fill=CORAL)
    d.text((side+65, 80), "LAMBERT–93    •    EPSG 2154", font=font(17, True), fill=INK)
    left = side+65

    def section(y, title):
        d.line((left, y, side+425, y), fill=INK, width=2)
        d.text((left, y+15), title, font=font(22, True), fill=INK)

    section(127, "Reference points")
    by_id = {f["id"]: f for f in layers["landmarks"]}
    for i, uid in enumerate(LABELS):
        f = by_id[uid]
        px, py = project(f["xy"])
        y = 208+52*i
        for x0, y0 in [(px+32, py+127), (left+16, y)]:
            d.ellipse((x0-16, y0-16, x0+16, y0+16), fill=INK, outline=PAPER, width=2)
            d.text((x0, y0), str(i+1), fill=PAPER, font=font(15, True), anchor="mm")
        d.text((left+44, y), f["name"], fill=INK, font=font(18), anchor="lm")
        d.text((side+425, y), f"{f['elevation_m']:.0f} m", fill=INK, font=font(16, True), anchor="rm")
    section(728, "Building templates")
    for i, (name, color) in enumerate(PALETTE.values()):
        y = 800+37*i
        d.rectangle((left, y-9, left+24, y+9), fill=color)
        d.text((left+44, y), name, font=font(18), anchor="lm", fill=INK)
    section(1026, "Ground & access")
    for i, (name, color) in enumerate([("Core  ·  2 × 2 km", CORAL), ("Surround  ·  4 × 4 km", INK),
                                       ("Road", "#685e4a"), ("Trail / track", "#745636"), ("Waterway", "#037eae")]):
        y = 1098+37*i
        d.line((left, y, left+25, y), fill=color, width=2 if i == 3 else 5)
        if name == "Road":
            d.line((left, y, left+25, y), fill="#fff5ce", width=2)
        d.text((left+44, y), name, font=font(18), anchor="lm", fill=INK)
    section(1295, "Elevation  /  metres")
    ramp = relief(np.linspace(100, 790, 360)).astype("uint8")
    canvas.paste(Image.fromarray(ramp[None]).resize((360, 24)), (left, 1361))
    for i, label in enumerate(["100", "300", "500", "700+"]):
        d.text((left+102*i, 1392), label, font=font(17), fill=INK)
    d.text((left, 1435), "Contours every 25 m", font=font(17), fill=INK)
    d.text((34, side+153), "IGN RGE ALTI®  /  Licence Ouverte 2.0     •     © OpenStreetMap contributors  /  ODbL 1.0     •     openstreetmap.org/copyright",
           font=font(17), fill=INK)
    canvas.quantize(colors=256, dither=Image.Dither.NONE).save(path, compress_level=9)
