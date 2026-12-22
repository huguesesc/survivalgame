"""Integration with an archived snapshot. No tests make network requests."""
import json
import os
import subprocess
import sys
from pathlib import Path

import numpy as np
import pytest
import shapely
from shapely.geometry import Polygon

from world_compiler import OUTPUT, RAW, fetch, manifest, terrain, vectors

pytestmark = pytest.mark.skipif(not (RAW / "osm.json").exists(), reason="Run fetch for raw integration tests")


def test_determinism(tmp_path):
    hashes = []
    for i in ("1", "2"):
        target = tmp_path / i
        env = dict(os.environ, PYTHONHASHSEED=i, PYTHONPATH=str(Path(fetch.__file__).resolve().parents[1]))
        subprocess.run([sys.executable, "-m", "world_compiler", "compile", "--raw", str(RAW),
                        "--out", str(target)], check=True, env=env)
        hashes.append({p.name: fetch.digest(p) for p in target.iterdir()})
    assert hashes[0] == hashes[1]
    assert hashes[0] == {p.name: fetch.digest(p) for p in OUTPUT.iterdir()}
    assert len(hashes[0]) == 16 and "manifest.json" in hashes[0]


def test_cache_integrity(tmp_path):
    manifest.sources(RAW)
    name = next(fetch.tiles())[0]
    (tmp_path / name).write_bytes(b"corrupt")
    (tmp_path / (name+".json")).write_bytes((RAW / (name+".json")).read_bytes())
    with pytest.raises(ValueError, match="integrity"):
        manifest.sources(tmp_path)


def test_source_alignment():
    source = json.loads((RAW / "osm.json").read_text(encoding="utf-8"))
    elements = {f"{e['type']}/{e['id']}": e for e in source["elements"]}
    grid, overlap = terrain.mosaic(RAW)
    assert np.isfinite(grid).all() and overlap < 0.5
    layers = vectors.read(OUTPUT)
    for f in layers["landmarks"] + layers["buildings"]:
        elem = elements[f["id"].split("#")[0]]
        assert f.get("name") == elem["tags"].get("name")
        assert terrain.sample(grid, *f["xy"]) == pytest.approx(f["elevation_m"], abs=0.00051)
    for f in layers["landmarks"]:
        elem = elements[f["id"]]
        if elem["type"] == "node":
            assert f["lonlat"] == pytest.approx([elem["lon"], elem["lat"]], abs=2e-8)
        elif f["id"] in vectors.LABELS:
            coords = [(p["lon"], p["lat"]) for p in elem["geometry"]]
            assert Polygon(coords).centroid.distance(shapely.Point(f["lonlat"])) < 1e-6
