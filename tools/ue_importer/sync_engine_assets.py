"""Stage loose mannequin and StarterContent assets from a local UE 5.5 install.

Run with --ue-root "C:\\Epic Games\\UE_5.5" --project-root unreal/
This is a file copy only. Package references retain their original mount paths.
Use the editor to migrate/remap dependencies before using relocated assets.
No downloads, archive extraction, or changes to the engine installation.
"""
import argparse
import json
import shutil
from pathlib import Path


def _sources(engine):
    templates = engine / "Templates"
    standard = templates / "TemplateResources" / "Standard"
    third = templates / "TP_ThirdPerson" / "Content"
    for content in (standard / "Characters" / "Content", third,
                    templates / "TP_ThirdPersonBP" / "Content"):
        for name in ("Mannequins", "Mannequin", "Animations"):
            for parent in (content, content / "Characters"):
                yield parent / name, Path("Characters") / name
        yield content / "ThirdPerson" / "Animations", Path("ThirdPerson/Animations")
    for content in (standard / "StarterContent" / "Content", third,
                    engine / "Engine" / "Content", templates / "StarterContent" / "Content"):
        yield content / "StarterContent", Path("StarterContent")
    yield standard / "StarterContent" / "Content", Path("StarterContent")


def sync_assets(ue_root, project_root):
    engine, project = Path(ue_root).resolve(), Path(project_root).resolve()
    if not engine.is_dir() or not project.is_dir():
        raise ValueError("Both --ue-root and --project-root must be existing directories")
    destination = project / "Content" / "ExternalAssets"
    if destination.resolve() != destination:
        raise ValueError(f"Refusing redirected destination {destination}")
    result = dict(ue_root=str(engine), destination=str(destination), sources=[], copied=[],
                  skipped=[], bytes_copied=0, warnings=[])
    for source, folder in _sources(engine):
        if not source.is_dir() or not source.resolve().is_relative_to(engine):
            continue
        if folder.name == "StarterContent" and (source / "StarterContent").is_dir():
            continue
        result["sources"].append(str(source.relative_to(engine)))
        for asset in sorted(source.rglob("*")):
            if (asset.suffix.lower() not in {".uasset", ".uexp", ".ubulk", ".uptnl"}
                    or not asset.is_file() or asset.resolve() != asset):
                continue
            relative = folder / asset.relative_to(source)
            target = destination / relative
            if target.resolve() != target or target.exists():
                result["skipped"].append(relative.as_posix())
                continue
            target.parent.mkdir(parents=True, exist_ok=True)
            with asset.open("rb") as src, target.open("xb") as dst:
                try:
                    shutil.copyfileobj(src, dst)
                except OSError:
                    dst.close()
                    target.unlink()
                    raise
            result["copied"].append(relative.as_posix())
            result["bytes_copied"] += target.stat().st_size
    if not result["copied"] and not result["skipped"]:
        result["warnings"].append("No loose assets found. Packed .upack files require the Unreal Editor.")
    result["copied_count"] = len(result["copied"])
    result["skipped_count"] = len(result["skipped"])
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--ue-root", required=True, type=Path)
    parser.add_argument("--project-root", required=True, type=Path)
    args = parser.parse_args()
    try:
        summary = sync_assets(args.ue_root, args.project_root)
    except (OSError, ValueError) as exc:
        print(json.dumps({"error": str(exc)}))
        return 1
    print(json.dumps(summary, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
