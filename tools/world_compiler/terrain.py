"""Lambert-93 WMS pixels to shared, north-up Landscape vertex grids."""
import numpy as np
import rasterio
from PIL import Image
from rasterio.features import rasterize
from rasterio.transform import from_origin

from . import AOI, SIZE
from .fetch import tiles, validate_tile


def mosaic(raw):
    grid = np.zeros((4002, 4002), dtype=np.float32)
    counts = np.zeros_like(grid, dtype=np.uint8)
    west, _, _, north = AOI["surround"]["bbox_2154"]
    overlap = 0.0
    for name, params in tiles():
        validate_tile(raw / name, params)
        with rasterio.open(raw / name) as src:
            tile = src.read(1, masked=True).astype("float32").filled(np.nan)
            if not np.isfinite(tile).all():
                raise ValueError(f"Nodata in {name}")
            x = int(src.bounds.left - west + 1)
            y = int(north + 1 - src.bounds.top)
            view = grid[y:y+2002, x:x+2002]
            hits = counts[y:y+2002, x:x+2002]
            mask = hits > 0
            if mask.any():
                overlap = max(overlap, float(np.max(np.abs(view[mask]/hits[mask] - tile[mask]))))
            view += tile
            hits += 1
    if not counts.all():
        raise ValueError("Incomplete IGN coverage")
    grid /= counts
    return grid, overlap


def sample(grid, east, north):
    """Bilinear sample at local metres. Pixel (0,0) is centered at (-2000.5,2000.5)."""
    x = 2000.5 + np.asarray(east)
    y = 2000.5 - np.asarray(north)
    i, j = x.astype(int), y.astype(int)
    u, v = x-i, y-j
    return ((1-v) * ((1-u)*grid[j, i] + u*grid[j, i+1])
            + v * ((1-u)*grid[j+1, i] + u*grid[j+1, i+1]))


def weightmap(features, half, step, kinds):
    shapes = [(f["geometry"], 255) for f in features if f["kind"] in kinds]
    return rasterize(shapes, out_shape=(SIZE, SIZE), dtype="uint8",
                     transform=from_origin(-half-step/2, half+step/2, step, step))


MANAGED = {"residential", "commercial", "industrial", "retail", "construction",
           "farmland", "meadow", "grass", "recreation_ground", "park", "cemetery"}
FOREST = {"forest", "wood"}


def export(grid, landuse, out):
    lo, hi = float(grid.min()), float(grid.max())
    quantum = (hi-lo) / 65535
    info = dict(min_m=lo, max_m=hi, metres_per_code=quantum, z_scale=12800*quantum,
                actor_z_cm=100*(lo+32768*quantum), resolution=SIZE)
    for name, half in (("core", 1000), ("surround", 2000)):
        axis = np.linspace(-half, half, SIZE)
        step = 2*half/(SIZE-1)
        z = sample(grid, axis[None, :], axis[::-1, None])
        codes = np.rint((z-lo)/quantum).clip(0, 65535).astype("uint16")
        dy, dx = np.gradient(z, step)
        slope = np.rint(np.arctan(np.hypot(dx, dy)) * 510/np.pi).astype("uint8")
        info[name] = dict(min_m=float(z.min()), max_m=float(z.max()), xy_scale_cm=100*step)
        for layer, pixels in (
            ("height", codes), ("slope", slope),
            ("forest", weightmap(landuse, half, step, FOREST)),
            ("landuse", weightmap(landuse, half, step, MANAGED)),
        ):
            Image.fromarray(pixels).save(out / f"{name}_{layer}.png", compress_level=9)
    return info, z
