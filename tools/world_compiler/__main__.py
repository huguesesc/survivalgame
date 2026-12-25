"""Run acquisition, a fully offline build or standalone bundle verification."""
import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from . import OUTPUT, RAW
from .fetch import fetch


def compile_bundle(raw, out):
    from . import manifest, render, terrain, vectors
    from .qa import qa

    records = manifest.sources(raw)
    osm = json.loads((raw / "osm.json").read_text(encoding="utf-8"))
    records["osm.json"]["timestamp_osm_base"] = osm["osm3s"]["timestamp_osm_base"]
    grid, overlap = terrain.mosaic(raw)
    layers = vectors.build(osm, grid)
    out.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=out.parent) as tmp:
        stage = Path(tmp)
        vectors.write(layers, stage)
        info, z = terrain.export(grid, layers["landuse"], stage)
        info["max_source_overlap_delta_m"] = overlap
        render.map_image(z, layers, stage / "map.png")
        render.glb(z, layers["buildings"], stage / "preview.glb")
        manifest.write(stage, records, layers, info)
        counts = qa(stage)
        extras = {p.name for p in out.iterdir()} - {p.name for p in stage.iterdir()}
        if extras:
            raise ValueError(f"Unexpected files in output directory: {sorted(extras)}")
        for path in stage.iterdir():
            if path.name != "manifest.json":
                path.replace(out / path.name)
        (stage / "manifest.json").replace(out / "manifest.json")
    return counts


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["fetch", "compile", "qa"])
    parser.add_argument("--raw", type=Path, default=RAW)
    parser.add_argument("--out", type=Path, default=OUTPUT)
    args = parser.parse_args()
    if args.command == "fetch":
        fetch(args.raw)
    elif args.command == "compile":
        print(compile_bundle(args.raw, args.out))
    else:
        from .qa import qa
        print("QA passed", qa(args.out))


if __name__ == "__main__":
    main()
