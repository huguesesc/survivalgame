"""Run acquisition, a fully offline build or standalone bundle verification."""
import argparse
import json
import shutil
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


def classify_buildings(bundle):
    """Upgrade a verified building layer without touching any preview assets."""
    from .manifest import write_templates
    from .qa import check_templates
    from .templates import TEMPLATE_FILE, read_buildings

    doc = json.loads((bundle / "manifest.json").read_bytes())
    buildings = read_buildings(bundle, doc)
    with TemporaryDirectory(dir=bundle.parent) as tmp:
        stage = Path(tmp)
        write_templates(stage, doc, buildings)
        check_templates(stage, doc, buildings)
        for name in (TEMPLATE_FILE, "manifest.json"):
            (stage / name).replace(bundle / name)
    return doc["building_templates"]


def enrich_ecology(bundle):
    """Check the previous inputs, then validate the complete staged bundle before publishing."""
    from .ecology import ECOLOGY_FILE, INPUTS
    from .fetch import digest
    from .manifest import write_ecology
    from .qa import qa

    with TemporaryDirectory(dir=bundle.parent) as tmp:
        stage = Path(tmp)
        for path in bundle.iterdir():
            if path.name != ECOLOGY_FILE:
                shutil.copyfile(path, stage / path.name)
        doc = json.loads((stage / "manifest.json").read_bytes())
        for name in INPUTS:
            path = stage / name
            meta = doc["artifacts"].get(name)
            if not meta or not path.is_file() or path.stat().st_size != meta["bytes"] or digest(path) != meta["sha256"]:
                raise ValueError(f"Artifact mismatch: {name}")
        write_ecology(stage, doc)
        qa(stage)
        for name in (ECOLOGY_FILE, "manifest.json"):
            (stage / name).replace(bundle / name)
    return doc["ecology_zones"]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["fetch", "compile", "classify-buildings", "build-ecology", "qa"])
    parser.add_argument("--raw", type=Path, default=RAW)
    parser.add_argument("--out", "--bundle", type=Path, default=OUTPUT)
    args = parser.parse_args()
    if args.command == "fetch":
        fetch(args.raw)
    elif args.command == "compile":
        print(compile_bundle(args.raw, args.out))
    elif args.command == "classify-buildings":
        print(classify_buildings(args.out))
    elif args.command == "build-ecology":
        print(enrich_ecology(args.out))
    else:
        from .qa import qa
        print("QA passed", qa(args.out))


if __name__ == "__main__":
    main()
