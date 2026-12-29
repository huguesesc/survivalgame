"""Run acquisition, a fully offline build or standalone bundle verification."""
import argparse
import json
from pathlib import Path
from tempfile import TemporaryDirectory

from . import OUTPUT, RAW, ROOT
from .fetch import fetch


def compile_bundle(raw, out):
    from . import manifest, render, terrain, vectors
    from .qa import qa
    from .ue_bridge import publish, write_datatables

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
        write_datatables(stage)
        counts = qa(stage)
        extras = {p.name for p in out.iterdir()} - {p.name for p in stage.iterdir()}
        if extras:
            raise ValueError(f"Unexpected files in output directory: {sorted(extras)}")
        publish(stage, out, [p.name for p in stage.iterdir() if p.is_file() and p.name != "manifest.json"])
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
    from .ue_bridge import export_ue_datatables
    return export_ue_datatables(bundle, rebuild_ecology=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=["fetch", "compile", "classify-buildings", "build-ecology",
                                            "export-ue-datatables", "build-buildings-3d", "qa"])
    parser.add_argument("--raw", type=Path, default=RAW)
    parser.add_argument("--sources", type=Path, default=ROOT / "data" / "cache" / "gemenos_buildings",
                        help="Directory with cached BD TOPO / Overture extracts (build-buildings-3d)")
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
    elif args.command == "build-buildings-3d":
        from .buildings_3d import write_buildings_3d
        print(write_buildings_3d(args.out, args.sources)["stats"])
    elif args.command == "export-ue-datatables":
        from .ue_bridge import export_ue_datatables
        print(export_ue_datatables(args.out))
    else:
        from .qa import qa
        print("QA passed", qa(args.out))


if __name__ == "__main__":
    main()
