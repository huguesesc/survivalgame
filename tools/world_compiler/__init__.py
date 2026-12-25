"""Offline GEO-01 compiler for the proposed Gémenos pilot."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
if not (ROOT / "tools/world_compiler").is_dir():  # Installed wheel
    ROOT = Path.cwd()
RAW = ROOT / "data/raw"
OUTPUT = ROOT / "data/gemenos_pilot"
AOI = json.loads(Path(__file__).with_name("aoi_gemenos.json").read_text(encoding="utf-8"))
CENTER = AOI["center_2154"]
SIZE = 1009


def compact(data):
    return json.dumps(data, ensure_ascii=False, allow_nan=False, sort_keys=True, separators=(",", ":"))
