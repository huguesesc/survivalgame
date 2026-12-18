import json

import numpy as np
import pytest
from shapely.affinity import rotate
from shapely.geometry import box

from world_compiler import fetch, templates, terrain
from world_compiler.render import surface_height


def test_native_pixel_centers_and_axes():
    pixels = np.array([[8, 10], [4, 6]])
    assert terrain.sample(pixels, -2000.5, 2000.5) == 8
    assert terrain.sample(pixels, -2000, 2000) == 7
    assert terrain.sample(pixels, -1999.75, 1999.75) == 6.5


def test_mesh_diagonal():
    heights = np.array([[100, 200], [300, 500]])
    assert surface_height(heights, -1000, 1000) == 175
    assert surface_height(heights, 1000, -1000) == 375
    assert surface_height(heights, 0, 0) == 250


@pytest.mark.parametrize("angle", [0, 25, 115, -32])
def test_obb_yaw_and_explicit_tags(angle):
    footprint = rotate(box(-9, -4, 9, 4), angle)
    tags = {"height": "12.5 m", "building:levels": "3", "building": "house"}
    result = templates.assign(footprint, tags, "way/123")
    assert result["yaw_deg"] == pytest.approx(angle % 180)
    assert (result["length_m"], result["width_m"]) == (18, 8)
    assert result["floors"] == 3 and result["height_m"] == 12.5
    assert not result["height_estimated"] and not result["levels_estimated"]
    other = templates.assign(footprint, {"building": "house", "height": "unknown"}, "way/123")
    assert other["variation_id"] == result["variation_id"]
    assert other["height_estimated"] and other["levels_estimated"]


def test_overpass_fallback_partial_result_and_cache(tmp_path, monkeypatch):
    sleeps, calls = [], []
    monkeypatch.setattr(fetch.time, "sleep", sleeps.append)

    def fake_get(url, params, headers, timeout):
        assert headers["Accept"] == "application/json"
        assert headers["User-Agent"].startswith("SurvivalGameWorldCompiler/")
        calls.append(url)
        body = {"elements": [{"id": 1}], "osm3s": {"timestamp_osm_base": "fixed"}}
        if len(calls) == 1:
            body["remark"] = "timeout"
        response = fetch.requests.Response()
        response.status_code = 200
        response.url = url
        response._content = json.dumps(body).encode()
        return response

    monkeypatch.setattr(fetch.requests, "get", fake_get)
    args = (tmp_path, "osm.json", fetch.OVERPASS, {"data": fetch.query()})
    assert fetch.acquire(*args) == fetch.acquire(*args)
    assert calls == list(fetch.OVERPASS[:2])
    assert len(sleeps) == 2 and min(sleeps) >= 1.1


def test_ign_rate_and_tiles(tmp_path, monkeypatch):
    sleeps, calls = [], []
    monkeypatch.setattr(fetch.time, "sleep", sleeps.append)

    def fake_get(url, params, headers, timeout):
        assert url == fetch.IGN
        assert params["CRS"] == "EPSG:2154" and params["LAYERS"] == fetch.LAYER
        west, south, east, north = map(int, params["BBOX"].split(","))
        assert east-west == params["WIDTH"] == north-south == params["HEIGHT"] == 2002
        calls.append(url)
        response = fetch.requests.Response()
        response.status_code = 200
        response.url = url
        response._content = b"fixture"
        return response

    monkeypatch.setattr(fetch.requests, "get", fake_get)
    monkeypatch.setattr(fetch, "validate_tile", lambda *args: None)
    for name, params in fetch.tiles():
        fetch.acquire(tmp_path, name, [fetch.IGN], params)
    assert len(calls) == len(sleeps) == 4 and min(sleeps) >= 1.1
