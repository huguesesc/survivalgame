"""Flat, deterministic UE DataTable projections of the verified GEO-01 bundle."""
import csv
import hashlib
import io
import json
from pathlib import Path
import re
import shutil
from tempfile import TemporaryDirectory

from .ecology import ECOLOGY_FILE, INPUTS, load_ecology, surface_at
from .manifest import write_ecology, write_manifest
from .templates import TEMPLATE_FILE, load_building_templates, ue_placement

DIRECTORY = "ue_datatables"
KEY_TRANSLATION = str.maketrans({"/": "_", "#": "_part", "-": "m", ".": "p"})
COMMON = "Name SourceId XCm YCm Surface"
COLUMNS = {
    "Buildings": COMMON + " ZCm YawDeg LengthCm WidthCm HeightCm TemplateId VariationId Archetype Variant"
                         " Floors FootprintM2 Doors Windows LootZone LootAnchors ShelterScore DefensibilityTier"
                         " SolarRoofKw GeneratorVentOk WaterCatchmentOk",
    "ShelterClusters": COMMON + " RadiusCm BuildingCount BuildingIds",
    "WaterNodes": COMMON + " Kind WaterwayId SeasonalRisk ContaminationRisk",
    "Chokepoints": COMMON + " Kind Vehicle RoadIds WaterwayId Branches",
}
PATHS = {key: f"{DIRECTORY}/DT_Gemenos{key}.csv" for key in COLUMNS}


def _cell(value):
    # Suppress floating point noise after cm conversion. Source yaw has five decimals.
    if isinstance(value, float):
        return f"{value:.5f}".rstrip("0").rstrip(".") if value else "0"
    return str(value)


def _csv(table, rows, ecology):
    stream = io.StringIO(newline="")
    writer = csv.writer(stream, lineterminator="\n")
    writer.writerow(COLUMNS[table].split())
    names = set()
    for row in sorted(rows, key=lambda r: r["id"]):
        uid = row["id"]
        # Preserve the original ID separately, including split components and signed coordinates.
        name = table + "_" + uid.translate(KEY_TRANSLATION)
        if not re.fullmatch("[A-Za-z][A-Za-z0-9_]*", name) or name.casefold() in names:
            raise ValueError(f"Invalid or duplicate DataTable Name: {name}")
        names.add(name.casefold())
        if table == "Buildings":
            xy = row["obb_xy"]
            placement = ue_placement(row)
            x, y, z = placement["location_cm"]
            slots, site = row["barricade_slots"], row["shelter_viability"]
            fields = (z, placement["yaw_deg"], *placement["size_cm"], row["template_id"],
                      row["variation_id"], row["archetype"], row["variant"], row["estimated_floors"],
                      row["footprint_m2"], len(slots["doors"]), len(slots["windows"]), row["loot_zone"],
                      len(placement["loot"]), site["score"], site["defensibility_tier"],
                      site["solar_roof_kw_est"], site["generator_vent_ok"], site["water_catchment_ok"])
        else:
            xy = row["xy"]
            x, y = 100 * xy[0], -100 * xy[1]
            if table == "ShelterClusters":
                members = row["building_ids"]
                fields = (100 * row["radius_m"], len(members), "|".join(members))
            elif table == "WaterNodes":
                fields = (row["kind"], row["waterway_id"], row["seasonal_risk"], row["contamination_risk"])
            else:
                fields = (row["kind"], row["vehicle"], "|".join(row["road_ids"]),
                          row.get("waterway_id", ""), row.get("branches", 0))
        writer.writerow(map(_cell, (name, uid, x, y, surface_at(ecology, *xy), *fields)))
    return stream.getvalue().encode("utf-8")


def datatables(bundle):
    ecology = load_ecology(bundle)
    groups = dict(Buildings=load_building_templates(bundle), ShelterClusters=ecology["shelter_clusters"],
                  WaterNodes=ecology["water_nodes"], Chokepoints=ecology["chokepoints"])
    for table, rows in groups.items():
        payload = _csv(table, rows, ecology)
        sources = [ECOLOGY_FILE]
        if table == "Buildings":
            sources.extend(["buildings.json", TEMPLATE_FILE])
        meta = dict(bytes=len(payload), sha256=hashlib.sha256(payload).hexdigest(), rows=len(rows),
                    inputs=["IGN-ALT", "OSM"], derived_from=sources)
        yield PATHS[table], payload, meta


def write_datatables(stage):
    doc = json.loads((stage / "manifest.json").read_bytes())
    (stage / DIRECTORY).mkdir()
    for name, payload, meta in datatables(stage):
        (stage / name).write_bytes(payload)
        doc["artifacts"][name] = meta
    write_manifest(stage, doc)
    return {name: doc["artifacts"][name]["rows"] for name in PATHS.values()}


def _check_destination(bundle):
    target = bundle / DIRECTORY
    if target.is_symlink() or (target.exists() and not target.is_dir()):
        raise ValueError("Invalid DataTable directory")
    if target.exists():
        for path in target.iterdir():
            if (path.is_symlink() or not path.is_file()
                    or path.relative_to(bundle).as_posix() not in PATHS.values()):
                raise ValueError(f"Unexpected DataTable destination: {path}")


def publish(stage, bundle, files):
    """Replace only known outputs after QA, manifest last."""
    _check_destination(bundle)
    (bundle / DIRECTORY).mkdir(exist_ok=True)
    for name in (*files, *PATHS.values(), "manifest.json"):
        (stage / name).replace(bundle / name)


def _rebuild_ecology(stage, doc):
    from .fetch import digest

    for name in INPUTS:
        path = stage / name
        meta = doc["artifacts"].get(name)
        if (not meta or not path.is_file() or path.stat().st_size != meta["bytes"]
                or digest(path) != meta["sha256"]):
            raise ValueError(f"Artifact mismatch: {name}")
    write_ecology(stage, doc)


def export_ue_datatables(bundle, *, rebuild_ecology=False):
    """Stage and cross-check all sources, including rehashed data, before publishing."""
    from .qa import qa

    bundle = Path(bundle)
    with TemporaryDirectory(dir=bundle.parent) as tmp:
        stage = Path(tmp)
        for path in bundle.iterdir():
            if path.name == DIRECTORY or (rebuild_ecology and path.name == ECOLOGY_FILE):
                continue
            if path.is_symlink() or not path.is_file():
                raise ValueError(f"Unexpected bundle entry: {path}")
            shutil.copyfile(path, stage / path.name)
        if rebuild_ecology:
            doc = json.loads((stage / "manifest.json").read_bytes())
            _rebuild_ecology(stage, doc)
        counts = write_datatables(stage)
        qa(stage)
        publish(stage, bundle, [ECOLOGY_FILE] if rebuild_ecology else [])
    return doc["ecology_zones"] if rebuild_ecology else counts
