"""Stage loose mannequin and StarterContent assets from a local UE 5.5 install.

Run with --ue-root "C:\\Epic Games\\UE_5.5" --project-root unreal/
This is a file copy only. Package references retain their original mount paths.
Native sources go under Content. Legacy staging remains under ExternalAssets.
No downloads, archive extraction, or changes to the engine installation.
"""
import argparse
import json
import shutil
from pathlib import Path


def _native_sources(engine):
    templates = engine / "Templates"
    resources = templates / "TemplateResources"
    characters = resources / "High/Characters/Content"
    for name in ("Mannequins", "Mannequin_UE4"):
        yield characters / name, Path("Characters") / name
    for tier in ("High", "Standard"):
        base = resources / tier / "StarterContent"
        for path in (base / "Content/StarterContent", base / "Content", base):
            if path.is_dir():
                yield path, Path("StarterContent")
                break
    yield templates / "TP_FirstPerson/Content/FirstPerson", Path("FirstPerson")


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
    result["native"] = dict(destination=str(destination.parent), sources=[], copied=[],
                            skipped=[], bytes_copied=0)
    _stage(engine, destination.parent, _native_sources(engine), result["native"])
    _stage(engine, destination, _sources(engine), result)
    for group in (result, result["native"]):
        group["copied_count"] = len(group["copied"])
        group["skipped_count"] = len(group["skipped"])
    if not any(group["copied"] or group["skipped"] for group in (result, result["native"])):
        result["warnings"].append("No loose assets found. Packed .upack files require the Unreal Editor.")
    return result


def _stage(engine, destination, sources, result):
    for source, folder in sources:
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
