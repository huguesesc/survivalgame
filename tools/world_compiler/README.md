# GEO-01 · Gémenos / Saint-Pons

Offline M0 experiment. [Diagnostic map](../../data/gemenos_pilot/map.png) · [Preview GLB](../../data/gemenos_pilot/preview.glb) · [Manifest](../../data/gemenos_pilot/manifest.json) · [Provenance](../../ASSET_PROVENANCE.md).

## Proposed bounds · D-010 / D-018 · P/R

Both squares share grid centre **915200 E, 6247550 N**. The western core includes the village fringe at the valley entrance. Le Fauge, Maison du Parc, the chapel, mill and abbey lead east into the wooded foothills. The abbey's easternmost footprint vertex sits about 27 m inside the core. The village centre and Source de Saint-Pons are in the surround. These are working bounds for an experiment, subject to owner review.

| Extent | Lambert-93 EPSG:2154 (west, south, east, north in m) | WGS84 EPSG:4326 envelope (west, south, east, north in degrees) |
|---|---|---|
| Core 2,000 × 2,000 m | 914200, 6246550, 916200, 6248550 | 5.638056411067436, 43.28531296851759, 5.663500078696183, 43.30389793532545 |
| Surround 4,000 × 4,000 m | 913200, 6245550, 917200, 6249550 | 5.625340325540321, 43.276018623310726, 5.67622766294132, 43.31318855514402 |

The metric squares in [aoi_gemenos.json](aoi_gemenos.json) define the cut lines. The geographic envelopes include corner slivers. Overpass takes south, west, north, east. Geometry uses longitude first.

## Reproduce from repository root

Use the existing Python 3.13 environment with the versions in [pyproject.toml](pyproject.toml). The source checkout works without installation.

```bash
source .venv/bin/activate
export PYTHONPATH="$PWD/tools"
python -m world_compiler fetch
python -m world_compiler compile
python -m world_compiler qa
.venv/bin/pytest -v
```

Only `fetch` uses the network. IGN requests are sequential with at least 1.2 s sleep and exponential backoff. Overpass uses a descriptive user agent, JSON Accept header and three hosts in order. A successful HTTP status alone cannot validate a response. Each raw file has a JSON sidecar with exact request, retrieval date, size and digest. Preserve these together in the ignored `data/raw/` archive. The CLI accepts `--raw DIR` and `--out DIR`. Use a separate raw directory for a fresh snapshot and a dedicated output directory for comparisons. A new live fetch may change data, landmark IDs and hashes. Archive versioned inputs for exact reproduction.

`compile` validates the cache, builds and checks a temporary bundle before replacing files. `qa` reads only the compiled bundle. When the archive is absent the pipeline tests compile temporary synthetic tiles and features twice and pass the result to the UE import planner. This does not validate the original source archive. A partial archive fails validation. With the cache present the suite expects it to match the current bundle and compares all files from two separate builds, including the manifest. Digest reproducibility was tested on one Linux toolchain. Different PROJ, GEOS, raster or font builds can affect bytes.

`compile` validates the cache, builds and checks a temporary bundle before replacing files. `qa` reads only the compiled bundle. Without the archive, three integration tests use temporary synthetic inputs. The offline enrichment tests always use the checked-in pilot. With the cache present the suite expects it to match the current bundle and compares all files from two separate builds, including the manifest. Digest reproducibility was tested on one Linux toolchain. Different PROJ, GEOS, raster or font builds can affect bytes.

## Elevation and UE5 import trial

IGN supplies four 2,002 × 2,002 float32 GeoTIFFs in the requested projection at 1 m spacing. Each 2 km quadrant includes a 1 m halo. The WMS WKT names EPSG:2154 and matches the projection parameters but omits the datum authority and uses a fallback ellipsoid. Use the requested Lambert-93 grid directly. Mainland NGF-IGN69 is an assumption pending vertical metadata verification. No vertical conversion. Reject nodata and average duplicate samples. Bilinear sampling uses pixel centres at half metres and includes both landscape endpoints. The two landscapes are alternative resolutions over overlapping ground. Import separately for evaluation.

For the [Epic Landscape height convention](https://dev.epicgames.com/documentation/en-us/unreal-engine/landscape-technical-guide-in-unreal-engine), each 1009² grayscale uint16 PNG represents 1,008 intervals (8 × 8 components with 2 × 2 sections of 63 quads each). Column zero is west, row zero north. Map local east to UE +X and south to +Y. Align the centre vertex with XY zero. Verify orientation and datum in Editor before relying on placement.

- XY scale in cm equals `100 × side_m / 1008`. Core **198.4126984**, surround **396.8253968**.
- Both use the same mosaic range including halos. Let `q = (max_m - min_m) / 65535` and store `round((z_m - min_m) / q)`. The engine uses `world_z_cm = actor_z_cm + (code - 32768) × Z_scale / 128`.
- Thus `Z_scale = 12800 × q` (**132.9328138**) and `actor_z_cm = 100 × (min_m + 32768 × q)` (**44799.26042**) for absolute elevation. Use full precision in the manifest. Quantization alone is bounded by half a code, about 5.2 mm. This says nothing about survey accuracy.
- Eight-bit slope scales 0–90° to 0–255. Forest marks mapped forest and wood. Landuse marks managed land including developed areas, meadows, farms and recreation grounds. Exact class lists are in the manifest. Both masks are independent, binary and limited to OSM coverage. Zero can mean unmapped.

## Layer contract

Each local JSON feature has a stable OSM type/id (with a component suffix if split), a local metre geometry, and a sampled centroid. For every local vertex add the centre to recover EPSG:2154, then transform to EPSG:4326 with pyproj `always_xy=True`. The anchor fields are `xy`, `epsg2154`, `lonlat` and `elevation_m`. Landmark GeoJSON uses WGS84 point geometry and the same fields in properties. Named area anchors use the source centroid. Footprints and linework use clipped geometry snapped to 1 cm. Building and landmark elevations come from the 1 m mosaic. Line anchors summarize each segment. Road grades and 3D splines remain open. Overpass's bounding box selection can omit crossing or enclosing features with no nodes inside it.

The Package 2 D-022 preview assigns six experimental box types from tags and minimum rotated rectangles. The manifest lists base length, width, default floors and storey height in that order. `scale_xy` scales the long and short axes. `obb_xy` is the box centre and `yaw_deg` is counterclockwise from grid east modulo 180°. Variation is the first 12 hex digits of SHA-256 over `D-022/v1/{id}`. Explicit numeric floor and metric height tags take priority. Estimation flags distinguish inferred values. Tiny objects, ruins, courtyards, slivers and partial boundary footprints need review before gameplay use.

The indexed GLB uses metres, east / up / south, a 253² terrain grid and one merged mesh of colored boxes. Each box base meets its preview triangle at the box centre. Flat bases may intersect slopes. The GLB omits interior geometry, collision and road meshes. Mesh validation is structural. The [Three.js viewer](../graybox_viewer/README.md) exercises this mesh. UE5 import remains open.

## Package 12 · Enrich a checkout offline

Run from the repository root in the compiler environment. No fetch, raw cache or editor is needed.

```bash
export PYTHONPATH="$PWD/tools"
python -m world_compiler classify-buildings --bundle data/gemenos_pilot
python -m world_compiler qa --bundle data/gemenos_pilot
sha256sum data/gemenos_pilot/{building_templates,manifest}.json
```

The command validates `buildings.json` against the manifest, stages the gameplay layer, checks all rows and updates only `building_templates.json` and `manifest.json`. Repeating it on the same inputs and toolchain must reproduce both hashes. `compile` produces the same additional layer. The Package 12 bundle fit the original 10 MB review budget. `qa` checks all artifacts and regenerates the compact layer for a byte comparison.

The [gameplay taxonomy](../../context/01-world/design.md) is independent of the six preview types above. Join the sorted schema 1 `buildings` array by full source ID. For the Package 6b importer use `world_compiler.templates.load_building_templates(bundle)` followed by `ue_placement(row)`. Both work without third-party Python packages. See the [field and transform contract](../../context/15-technical/animation-and-geodata.md#package-12--d-022-import-contract--2026-12-25) and [M5 opening rules](../../context/09-construction/design.md#package-12--shelter-candidates--2026-12-25).

## Package 14 · Build and query ecology offline

Use a complete Package 12 or later bundle and the pinned compiler environment. From the repository root run the following without `fetch`.

```bash
export PYTHONPATH="$PWD/tools"
python -m world_compiler build-ecology --bundle data/gemenos_pilot
python -m world_compiler qa --bundle data/gemenos_pilot
sha256sum data/gemenos_pilot/{ecology_zones,manifest}.json
```

The command verifies the source digests in a temporary copy, rebuilds the layer and runs full QA before replacing the layer and then the manifest. Full `compile` produces both D-022 and ecology. After changing building assignments rerun `build-ecology` before handoff. The 4 m grid keeps direct indexing across the surround. Package 14 raises the offline bundle limit from 10 to 15 decimal MB. The [18-file result](../../roadmap/KPI_SCORECARD.md) uses 10,847,953 bytes.

With `tools` on the Python path the reader uses only the standard library. Verify and parse once, then query many times.

```python
from world_compiler.ecology import load_ecology, surface_at

zones = load_ecology("data/gemenos_pilot")
assert surface_at(zones, 1015.457, -320.990) == "stream_bank"
```

Use local east/north metres including the outer ±2,000 m edges. Out-of-bounds and nonfinite coordinates raise `ValueError`. See the [grid and candidate rules](../../context/15-technical/animation-and-geodata.md#package-14--ecology-import-contract), [core and surround counts](../../context/01-world/design.md) and [offline tests](tests/test_ecology.py). Risk bands, resource yields and routing hints are experimental game data. No raw network access, runtime sounds, authoritative collections or new save fields are involved.

## Package 15 · UE 5.5 DataTable CSV export

Use the complete checked-in pilot and the compiler environment. Run from the repository root. The [exporter](ue_bridge.py) works offline without the raw archive, an Unreal installation or a running viewer.

```bash
export PYTHONPATH="$PWD/tools"
python -m world_compiler export-ue-datatables --bundle data/gemenos_pilot
python -m world_compiler qa --bundle data/gemenos_pilot
sha256sum data/gemenos_pilot/{manifest.json,ue_datatables/*.csv}
```

The command stages a local copy, verifies the schema, AOI, transforms, artifact sizes and digests, joins buildings to D-022 kits by full ID and runs bundle QA. QA regenerates the templates and ecology, checks high-tier memberships, roads and waterways, and compares the expected CSV digests and row counts with the manifest. Invalid source data stop publication. Only the four managed CSVs and then the manifest are replaced. Keep one writer and rerun QA after an interruption. Full `compile` and `build-ecology` also regenerate the tables. After changing kit assignments with `classify-buildings`, run `build-ecology` to refresh all dependants.

| File under [ue_datatables/](../../data/gemenos_pilot/ue_datatables/) | Rows | Fields after the common columns |
|---|---:|---|
| `DT_GemenosBuildings.csv` | 2,148 | ZCm, YawDeg, LengthCm, WidthCm, HeightCm, TemplateId, VariationId, Archetype, Variant, Floors, FootprintM2, Doors, Windows, LootZone, LootAnchors, ShelterScore, DefensibilityTier, SolarRoofKw, GeneratorVentOk, WaterCatchmentOk |
| `DT_GemenosShelterClusters.csv` | 57 | RadiusCm, BuildingCount, BuildingIds |
| `DT_GemenosWaterNodes.csv` | 20 | Kind, WaterwayId, SeasonalRisk, ContaminationRisk |
| `DT_GemenosChokepoints.csv` | 55 | Kind, Vehicle, RoadIds, WaterwayId, Branches |

All tables start with `Name,SourceId,XCm,YCm,Surface`, UTF-8 with LF endings, sorted by original ID. Use **Name** as the import key. Each table prefixes its keys and checks case-insensitive uniqueness. Keep **SourceId** intact for joins and persistence. **Surface** is the outdoor material at the anchor. X is grid east × 100 and Y is negative grid north × 100. Only buildings carry an elevation. Other points need a terrain query in the trial cell.

For the editor trial, match each remaining header to a row-struct property. Use strings for IDs, categories and pipe-separated ID lists, booleans for `Vehicle`, `GeneratorVentOk` and `WaterCatchmentOk`, integers for counts and floors, and floating point for coordinates, angle, dimensions, area, score and power. A road cut has an empty waterway and a crossing has zero branches. Building rows carry opening and loot counts. Retrieve full offsets via the [placement contract](../../context/15-technical/animation-and-geodata.md). Preserve both IGN and OSM credits. [Offline tests](tests/test_ue_bridge.py) cover the CSV contract. Import and reimport in the UE 5.5 trial remain pending.

## Package 22 · buildings_3d from BD TOPO and Overture

Cache the BD TOPO WFS extract and the Overture buildings / building_part extracts outside Git, then run:

```bash
PYTHONPATH=tools python -m world_compiler build-buildings-3d --sources /workspace/data-cache/gemenos_buildings
PYTHONPATH=tools python -m world_compiler qa
```

The command writes `buildings_3d.json` and registers it, its input hashes and the IGN BD TOPO and Overture credits in `manifest.json`. A full `compile` rewrites the manifest, so rerun `build-buildings-3d` afterwards. See the [design note](../../context/01-world/design.md#package-22--accurate-building-shapes-from-bd-topo-and-overture--2026-12-29). Shell extrusion lives in [tools/ue_importer/building_shells.py](../ue_importer/building_shells.py).
