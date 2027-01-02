"""Cache the Gémenos 2k selection from Poly Haven. No third-party dependencies.

Default fetches all assets. --asset ID may be repeated for a smaller selection.
--dry-run lists the selection without network or writes. --offline-check verifies
size and SHA-256 against the saved manifest without contacting Poly Haven.
"""
import argparse
import hashlib
import json
import re
import sys
import tempfile
from pathlib import Path
from urllib.parse import urlsplit
from urllib.request import Request, urlopen

CACHE = Path(__file__).resolve().parents[2] / "data/assets_cache/polyhaven"
API = "https://api.polyhaven.com/files/"
TERRAIN = ("withered_grass", "aerial_grass_rock", "cliff_side", "brown_mud_rocks_01", "bicolour_gravel")
BUILDINGS = ("beige_wall_001", "beige_wall_002", "white_stucco", "clay_roof_tiles",
             "clay_roof_tiles_02", "byzantine_stone_wall")
ROADS = ("asphalt_01", "asphalt_04")
FOLIAGE = ("fir_tree_01", "fir_sapling_medium", "island_tree_01", "fern_02",
           "grass_medium_01", "didelta_spinosa")
ROCKS = ("boulder_01", "namaqualand_boulder_02", "namaqualand_boulder_03")
TOWN = ("street_lamp_01", "painted_wooden_bench", "modular_chainlink_fence", "fire_hydrant", "covered_car")
LOOT = ("ammo_box", "old_military_crate", "plastic_crate_01")
MODELS = FOLIAGE + ROCKS + TOWN + LOOT
TEXTURES = TERRAIN + BUILDINGS + ROADS
HDRI = ("aarfontein_dawn",)
CATALOG = {asset: kind for kind, ids in (("texture", TEXTURES), ("model", MODELS), ("hdri", HDRI))
           for asset in ids}
MAPS = {"diff": "Diffuse", "diffuse": "Diffuse", "nor_dx": "nor_dx", "nor_gl": "nor_gl",
        "rough": "Rough", "ao": "AO", "arm": "arm", "metal": "Metal", "alpha": "Alpha",
        "opacity": "Alpha"}


def _open(url):
    return urlopen(Request(url, headers={"User-Agent": "GemenosPilot/1.0 (UE world importer)"}), timeout=120)


def _path(cache, asset, relative):
    # Reject drive letters, backslashes, dot segments and symlinked parents.
    if not relative.startswith(asset + "/") or any(
            not re.fullmatch(r"[a-zA-Z0-9_-][a-zA-Z0-9_.-]*", part) for part in relative.split("/")):
        raise ValueError(f"Unsafe cache path {relative}")
    path = cache / relative
    if path.resolve() != path:
        raise ValueError(f"Redirected cache path {relative}")
    return path


def select_files(asset, metadata):
    """Use published PBR maps in place of FBX's embedded list of GL/EXR references."""
    files = {}

    def add(source, role, group="", name=None):
        url = urlsplit(source["url"])
        if url.scheme != "https" or url.hostname not in {"dl.polyhaven.org", "dl.polyhaven.com"}:
            raise ValueError(f"Unexpected download host for {asset}")
        path = asset + "/" + (name or url.path.split("/")[-1])
        entry = dict(path=path, url=source["url"], size=source["size"], role=role, group=group)
        for key in ("md5", "sha256"):
            if key in source:
                entry[key] = source[key].lower()
        if path in files and files[path]["url"] != entry["url"]:
            raise ValueError(f"Conflicting files at {path}")
        files[path] = entry

    def choose(key, formats):
        options = metadata.get(key, {}).get("2k", {})
        return next((options[fmt] for fmt in formats if fmt in options), None)

    if asset in HDRI:
        add(choose("hdri", ("hdr", "exr")), "hdri")
    else:
        if asset in MODELS:
            model = choose("fbx", ("fbx",)) or choose("gltf", ("gltf",))
            if not model:
                raise ValueError(f"{asset} has no supported 2k model")
            add(model, "model")
            if model["url"].lower().endswith(".gltf"):
                for name, dependency in model.get("include", {}).items():
                    add(dependency, "include", name=name)
        groups = {}
        for key in sorted(metadata):
            match = re.fullmatch(r"(?:(.+)_)?(" + "|".join(MAPS) + ")", key.lower())
            if not match:
                continue
            group, suffix = match.groups()
            role = MAPS[suffix]
            source = choose(key, ("png", "jpg") if role == "Alpha" else ("jpg", "png"))
            if source:
                groups.setdefault(group or "", {}).setdefault(role, source)
        for group, maps in groups.items():
            if "Diffuse" not in maps:
                continue
            if "nor_dx" in maps:
                maps.pop("nor_gl", None)
            if "AO" in maps and "Rough" in maps:
                maps.pop("arm", None)
            for role, source in maps.items():
                add(source, role, group)
    result = [files[k] for k in sorted(files)]
    _validate(asset, result)
    return result


def _validate(asset, files):
    roles = {entry["role"] for entry in files}
    if (asset in HDRI and "hdri" not in roles or asset in MODELS and "model" not in roles
            or asset in TEXTURES + MODELS and "Diffuse" not in roles
            or asset in TEXTURES and (not roles.intersection({"nor_dx", "nor_gl"})
                                      or not ({"Rough", "AO"} <= roles or "arm" in roles))):
        raise ValueError(f"Incomplete 2k asset {asset}")
    for entry in files:
        if not entry["size"] or not (entry.get("md5") or entry.get("sha256")):
            raise ValueError(f"Missing file integrity metadata for {entry['path']}")


def _verify(path, entry):
    if path.stat().st_size != entry["size"]:
        raise ValueError(f"Size mismatch for {path}")
    sha = hashlib.sha256()
    md5 = hashlib.md5(usedforsecurity=False)
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            sha.update(chunk)
            md5.update(chunk)
    for digest in (sha, md5):
        if digest.name in entry and digest.hexdigest() != entry[digest.name]:
            raise ValueError(f"{digest.name} mismatch for {path}")
    return sha.hexdigest()


def _download(path, entry):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as out:
        temp = Path(out.name)
        try:
            with _open(entry["url"]) as response:
                while chunk := response.read(1024 * 1024):
                    out.write(chunk)
                    if out.tell() > entry["size"]:
                        raise ValueError(f"Oversize response for {path}")
            out.close()
            digest = _verify(temp, entry)
            temp.replace(path)
            return digest
        finally:
            out.close()
            temp.unlink(missing_ok=True)


def read_manifest(cache):
    data = json.loads((cache / "manifest.json").read_bytes())
    if data["schema"] != 1 or not data["assets"]:
        raise ValueError("Invalid Poly Haven manifest")
    return data


def verify_cache(cache, selection=None):
    cache = Path(cache).resolve()
    data = read_manifest(cache)
    for asset in selection or data["assets"]:
        if asset not in CATALOG or asset not in data["assets"]:
            raise ValueError(f"Asset missing or unknown: {asset}")
        files = data["assets"][asset]["files"]
        _validate(asset, files)
        for entry in files:
            if not entry.get("sha256"):
                raise ValueError(f"Missing SHA-256 for {entry['path']}")
            _verify(_path(cache, asset, entry["path"]), entry)
    return data


def fetch(cache, selection):
    cache = Path(cache).resolve()
    manifest = cache / "manifest.json"
    data = read_manifest(cache) if manifest.exists() else {"schema": 1, "assets": {}}
    for asset in sorted(set(selection)):
        with _open(API + asset) as response:
            files = select_files(asset, json.load(response))
        previous = {f["path"]: f for f in data["assets"].get(asset, {}).get("files", [])}
        for entry in files:
            path = _path(cache, asset, entry["path"])
            old = previous.get(entry["path"])
            if old and old["url"] == entry["url"] and old.get("md5") == entry.get("md5"):
                entry.setdefault("sha256", old["sha256"])
            try:
                entry["sha256"] = _verify(path, entry)
            except (FileNotFoundError, ValueError):
                entry["sha256"] = _download(path, entry)
        data["assets"][asset] = dict(kind=CATALOG[asset], source=API + asset, files=files)
        # Publish only complete assets, so interrupted runs can be resumed.
        with tempfile.NamedTemporaryFile(dir=cache, mode="w", encoding="utf-8", newline="\n", delete=False) as out:
            json.dump(data, out, sort_keys=True, indent=2)
            out.write("\n")
        Path(out.name).replace(manifest)
    return data


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cache", "--cache-dir", type=Path, default=CACHE)
    parser.add_argument("--asset", action="append", choices=sorted(CATALOG))
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--dry-run", action="store_true")
    mode.add_argument("--offline-check", action="store_true")
    args = parser.parse_args(argv)
    selection = sorted(set(args.asset or CATALOG))
    if args.dry_run:
        print(json.dumps({key: API + key for key in selection}, indent=2))
        return 0
    try:
        (verify_cache if args.offline_check else fetch)(args.cache, selection)
    except (OSError, KeyError, ValueError) as exc:
        print(f"Poly Haven: {exc}", file=sys.stderr)
        return 1
    print(f"Poly Haven: {len(selection)} assets verified in {args.cache}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
