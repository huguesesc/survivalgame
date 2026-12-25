"""Join optional gameplay metadata by source ID. Keep grid metres separate from UE cm."""
import json
import math
import re

from .datatables import PilotImportError

GROUPS = {"ShelterClusters": "shelter_clusters", "WaterNodes": "water_nodes", "Chokepoints": "chokepoints"}


def _document(path):
    if path.is_symlink():
        raise PilotImportError(f"Invalid link {path.name}")
    if not path.exists():
        return None
    doc = json.loads(path.read_text(encoding="utf-8"))
    if not isinstance(doc, dict) or doc.get("schema") != 1:
        raise PilotImportError(f"Unsupported {path.name} schema")
    return doc


def _index(rows, group):
    if not isinstance(rows, list):
        raise PilotImportError(f"Expected a list for {group}")
    result = {}
    for row in rows:
        key = row.get("id") if isinstance(row, dict) else None
        if not isinstance(key, str) or not key or key in result:
            raise PilotImportError(f"Invalid or duplicate id in {group}")
        result[key] = row
    return result


def _position_matches(row, xy):
    return abs(float(row["XCm"]) - 100*xy[0]) < .001 and abs(float(row["YCm"]) + 100*xy[1]) < .001


def building_metadata(bundle, manifest, buildings, tables):
    doc = _document(bundle / "building_templates.json")
    templates = _index(doc["buildings"], "building_templates") if doc else {}
    base = _index(buildings, "buildings")
    declared = manifest.get("building_templates", {})
    if doc and declared and templates.keys() != base.keys():
        raise PilotImportError("Incomplete building template coverage")
    if doc and (declared.get("schema", 1) != 1 or declared.get("count", len(templates)) != len(templates)):
        raise PilotImportError("Building template manifest mismatch")
    rows = tables.get("Buildings", {}).get("rows", {})
    if (templates.keys() | rows.keys()) - base.keys():
        raise PilotImportError("Unknown building source ID")
    result = {}
    for uid in templates.keys() | rows.keys():
        data = {}
        if uid in templates:
            t = templates[uid]
            data = {k: t[k] for k in ("template_id", "archetype", "variant", "loot_zone")}
            if "shelter_viability" in t:
                data["shelter_score"] = t["shelter_viability"]["score"]
        if uid in rows:
            r = rows[uid]
            b = base[uid]
            dimensions = dict(ZCm=100*b["elevation_m"], YawDeg=-b["yaw_deg"], LengthCm=100*b["length_m"],
                              WidthCm=100*b["width_m"], HeightCm=100*b["height_m"], Floors=b["floors"])
            if (not _position_matches(r, b["obb_xy"]) or r["VariationId"] != b["variation_id"]
                    or any(abs(float(r[key])-v) > .001 for key, v in dimensions.items())):
                raise PilotImportError(f"Building placement or variation mismatch for {uid}")
            for key, column in (("template_id", "TemplateId"), ("archetype", "Archetype"),
                                ("variant", "Variant"), ("loot_zone", "LootZone")):
                if key in data and data[key] != r[column]:
                    raise PilotImportError(f"Building {column} mismatch for {uid}")
                data[key] = r[column]
            if "shelter_score" in data and abs(float(r["ShelterScore"])-data["shelter_score"]) > .00001:
                raise PilotImportError(f"Building shelter score mismatch for {uid}")
            data.update(table_row=r["Name"], surface=r["Surface"], shelter_score=float(r["ShelterScore"]))
        if not all(isinstance(data[k], str) and data[k] for k in ("template_id", "archetype", "variant", "loot_zone")):
            raise PilotImportError(f"Invalid building template for {uid}")
        if not 0 <= data.get("shelter_score", 0) <= 1:
            raise PilotImportError(f"Invalid shelter score for {uid}")
        data["footprint_template_id"] = base[uid]["template_id"]
        result[uid] = data
    return result


def ecology_records(bundle, manifest, tables):
    sources = [path for path in (bundle / "ecology.json", bundle / "ecology_zones.json")
               if path.exists() or path.is_symlink()]
    if len(sources) > 1:
        raise PilotImportError("Ambiguous ecology files")
    doc = _document(sources[0]) if sources else {}
    if doc and not any(key in doc for key in GROUPS.values()):
        raise PilotImportError("Missing ecology marker groups")
    for kind, group in GROUPS.items():
        records = _index(doc.get(group, []), group)
        expected = manifest.get("ecology_zones", {}).get(group)
        if doc and expected is not None and expected != len(records):
            raise PilotImportError(f"{group} count mismatch")
        rows = tables.get(kind, {}).get("rows", {})
        for uid in sorted(records.keys() | rows.keys()):
            tags = {}
            if uid in records:
                record = records[uid]
                xy = record["xy"]
                if (not isinstance(xy, list) or len(xy) != 2 or
                        not all(type(n) in (int, float) and math.isfinite(n) for n in xy)):
                    raise PilotImportError(f"Invalid xy for {group} {uid}")
                for key in ("kind", "vehicle", "branches", "waterway_id", "seasonal_risk", "contamination_risk"):
                    if key in record:
                        tags[key] = record[key]
                if "radius_m" in record:
                    radius = record["radius_m"]
                    if type(radius) not in (float, int) or not math.isfinite(radius) or radius <= 0:
                        raise PilotImportError(f"Invalid radius for {uid}")
                    tags["radius_cm"] = radius * 100
                if "building_ids" in record:
                    members = record["building_ids"]
                    if not isinstance(members, list) or not all(isinstance(b, str) and b for b in members):
                        raise PilotImportError(f"Invalid building ids for {uid}")
                    tags["building_count"] = len(members)
                if "vehicle" in tags and type(tags["vehicle"]) is not bool:
                    raise PilotImportError(f"Invalid vehicle flag for {uid}")
            if uid in rows:
                row = rows[uid]
                if uid in records and not _position_matches(row, xy):
                    raise PilotImportError(f"Ecology coordinate mismatch for {uid}")
                xy = (float(row["XCm"])/100, -float(row["YCm"])/100)
                tags["table_row"] = row["Name"]
                for key, value in row.items():
                    if key not in ("Name", "SourceId", "XCm", "YCm", "BuildingIds", "RoadIds") and value:
                        tag = re.sub(r"(?<!^)([A-Z])", r"_\1", key).lower()
                        if tag in tags and str(tags[tag]) != value:
                            if tag != "radius_cm" or abs(tags[tag]-float(value)) > .001:
                                raise PilotImportError(f"Ecology {tag} mismatch for {uid}")
                        tags[tag] = value
            yield group[:-1], uid, xy, tags
