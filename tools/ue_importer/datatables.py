"""Package 15 CSV contract and editor-only DataTable operations."""
import csv
import io
import math
import re


class PilotImportError(RuntimeError):
    """Bundle, heightmap or editor state rejected the import."""


COLUMNS = {
    "Buildings": "Name,SourceId,XCm,YCm,Surface,ZCm,YawDeg,LengthCm,WidthCm,HeightCm,TemplateId,VariationId,Archetype,Variant,Floors,FootprintM2,Doors,Windows,LootZone,LootAnchors,ShelterScore,DefensibilityTier,SolarRoofKw,GeneratorVentOk,WaterCatchmentOk".split(","),
    "ShelterClusters": "Name,SourceId,XCm,YCm,Surface,RadiusCm,BuildingCount,BuildingIds".split(","),
    "WaterNodes": "Name,SourceId,XCm,YCm,Surface,Kind,WaterwayId,SeasonalRisk,ContaminationRisk".split(","),
    "Chokepoints": "Name,SourceId,XCm,YCm,Surface,Kind,Vehicle,RoadIds,WaterwayId,Branches".split(","),
}
PATHS = {kind: f"ue_datatables/DT_Gemenos{kind}.csv" for kind in COLUMNS}
INTS = {"Floors", "Doors", "Windows", "LootAnchors", "BuildingCount", "Branches"}
BOOLS = {"GeneratorVentOk", "WaterCatchmentOk", "Vehicle"}
ASSETS = "/Game/GemenosPilot/DataTables"
OWNER = "GemenosPilotSource"


def column_type(key):
    if key in INTS:
        return "int32"
    if key in BOOLS:
        return "bool"
    if key.endswith("Cm") or key in ("YawDeg", "FootprintM2", "ShelterScore", "SolarRoofKw"):
        return "double"
    return "FString"


def _valid(kind, key, value):
    if not value:
        return kind == "Chokepoints" and key == "WaterwayId"
    if any(c in value for c in "\r\n\0"):
        return False
    if key == "Name":
        return re.fullmatch(r"[a-zA-Z][a-zA-Z0-9_]{0,1022}", value) and value.lower() != "none"
    if key in INTS:
        return re.fullmatch(r"[0-9]+", value) and int(value) <= 2147483647
    if key in BOOLS:
        return value in ("True", "False")
    if column_type(key) == "double":
        return (re.fullmatch(r"-?(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][+-]?[0-9]+)?", value)
                and math.isfinite(float(value)))
    return True


def read_tables(bundle, manifest):
    directory = bundle / "ue_datatables"
    if directory.is_symlink() or (directory.exists() and not directory.is_dir()):
        raise PilotImportError("Invalid ue_datatables directory")
    for path in directory.glob("DT_Gemenos*.csv"):
        if path.relative_to(bundle).as_posix() not in PATHS.values():
            raise PilotImportError(f"Unknown DataTable {path.name}")
    tables = {}
    for kind, name in PATHS.items():
        path = bundle / name
        if path.is_symlink():
            raise PilotImportError(f"Invalid DataTable link {name}")
        if not path.exists():
            continue
        text = path.read_text(encoding="utf-8-sig")
        reader = csv.reader(io.StringIO(text, newline=""), strict=True)
        columns = COLUMNS[kind]
        if next(reader, None) != columns:
            raise PilotImportError(f"{name}: unexpected header")
        names, rows = set(), {}
        for cells in reader:
            where = f"{name} line {reader.line_num}"
            if len(cells) != len(columns):
                raise PilotImportError(f"{where}: wrong field count")
            row = dict(zip(columns, cells))
            for key, value in row.items():
                if not _valid(kind, key, value):
                    raise PilotImportError(f"{where}: invalid {key}")
            if kind == "ShelterClusters":
                ids = row["BuildingIds"].split("|")
                if not all(ids) or len(ids) != int(row["BuildingCount"]):
                    raise PilotImportError(f"{where}: inconsistent BuildingIds")
            folded = row["Name"].casefold()
            if folded in names or row["SourceId"] in rows:
                raise PilotImportError(f"{where}: duplicate Name or SourceId")
            names.add(folded)
            rows[row["SourceId"]] = row
        if len(rows) != manifest["artifacts"].get(name, {}).get("rows", len(rows)):
            raise PilotImportError(f"{name}: manifest row count mismatch")
        tables[kind] = dict(text=text, rows=rows, names=names)
    return tables


def import_tables(ue, tables):
    """Create or update owned tables. Preserve asset identity and restore old contents on failure."""
    if not tables:
        return
    library = ue.EditorAssetLibrary
    api = ue.DataTableFunctionLibrary
    backups = []
    try:
        for kind, spec in tables.items():
            name = f"DT_Gemenos{kind}"
            path = f"{ASSETS}/{name}"
            struct = ue.load_object(None, f"/Script/SurvivalGame.Gemenos{kind[:-1]}Row")
            if not struct:
                raise PilotImportError(f"Missing row struct for {name}. Build SurvivalGameEditor first.")
            if library.does_asset_exist(path):
                table = library.load_asset(path)
                if (not isinstance(table, ue.DataTable) or api.get_data_table_row_struct(table) != struct
                        or library.get_metadata_tag(table, OWNER) != name):
                    raise PilotImportError(f"Refusing to overwrite unrelated asset {path}")
                previous = api.export_data_table_to_csv_string(table)
                if not previous:
                    raise PilotImportError(f"Cannot back up {path}")
            else:
                factory = ue.DataTableFactory()
                factory.set_editor_property("struct", struct)
                table = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, ASSETS, ue.DataTable, factory)
                if not table:
                    raise PilotImportError(f"Cannot create {path}")
                previous = None
            backups.append((table, struct, previous))
            if not api.fill_data_table_from_csv_string(table, spec["text"], struct):
                raise PilotImportError(f"CSV import failed for {name}")
            actual = {str(n).casefold() for n in api.get_data_table_row_names(table)}
            if actual != spec["names"]:
                raise PilotImportError(f"Imported row keys differ for {name}")
            library.set_metadata_tag(table, OWNER, name)
        for table, _, _ in backups:
            if not library.save_loaded_asset(table, False):
                raise PilotImportError(f"Could not save {table}")
    except Exception:
        for table, struct, previous in reversed(backups):
            try:
                if previous is None:
                    restored = library.delete_loaded_asset(table)
                else:
                    restored = (api.fill_data_table_from_csv_string(table, previous, struct)
                                and library.save_loaded_asset(table, False))
                if not restored:
                    ue.log_warning(f"Inspect {table} after failed DataTable rollback")
            except Exception as failure:
                ue.log_warning(f"DataTable rollback failed: {failure}")
        raise
