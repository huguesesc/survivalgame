# Asset and data provenance (K19)

Package 1 began with candidate sources only. Package 2 acquired the IGN-ALT and OSM batches below on 2026-12-18 for offline review. Release inventory remains open. Reading a listing does not establish a retrieval date, a right to distribute a particular file or a passing K19 result. See the [license audit](LICENSE_AUDIT.md) before import.

## Source manifest

| ID and source URL | License to check | Attribution text or notice to retain | Retrieved / revision | Intended boundary |
|---|---|---|---|---|
| IGN-ALT [RGE ALTI](https://www.data.gouv.fr/datasets/rge-alti-r) | Licence Ouverte Etalab 2.0 | Source IGN, RGE ALTI® | 2026-12-18 / WMS grid hashes below | Offline terrain and grounding |
| IGN-TOP [BD TOPO](https://www.data.gouv.fr/datasets/referentiel-a-grande-echelle-rge) | Licence Ouverte Etalab 2.0 | Source IGN, BD TOPO, mise à jour {date} | — / — | Offline features → candidate runtime roads and buildings |
| IGN-ORT [BD ORTHO](https://www.data.gouv.fr/datasets/referentiel-a-grande-echelle-rge) | Licence Ouverte Etalab 2.0 | Source IGN, BD ORTHO, mise à jour {date} | — / — | Offline reference only, review any derivatives separately |
| OSM [OpenStreetMap](https://www.openstreetmap.org/copyright) | ODbL 1.0 | © OpenStreetMap contributors, data under ODbL 1.0, https://www.openstreetmap.org/copyright | 2026-12-18 / 2026-12-18T00:42:21Z | Offline vectors and masks, hold runtime derivatives for ODbL review |
| THREE [three@0.170.0](https://www.jsdelivr.com/package/npm/three?version=0.170.0) | [MIT](https://github.com/mrdoob/three.js/blob/r170/LICENSE) | Copyright © 2010-2024 three.js authors. Retain the full MIT notice with copies. | 2026-12-18 / r170 | Package 4 browser preview via jsDelivr CDN import map only |
| ALS [ALS-Refactored](https://github.com/Sixze/ALS-Refactored) | MIT code | Retain complete [release notice](https://github.com/Sixze/ALS-Refactored/blob/4.15/LICENSE.md) for 4.15 or corresponding pinned notice | — / 4.15 candidate | Runtime code candidate, bundled assets pending |
| EPIC-FP [First Person](https://dev.epicgames.com/documentation/en-us/unreal-engine/first-person-template-in-unreal-engine) | Epic UE5 EULA for installed templates | Epic Games, Unreal Engine marks and notices per applicable EULA | — / — | UE5 runtime candidate |
| EPIC-MM [Game Animation Sample](https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016) | Epic acquisition terms pending | Epic Games, Game Animation Sample, verify required notices | — / — | UE5 runtime candidate on hold |
| LYRA [Lyra Starter Game](https://dev.epicgames.com/documentation/en-us/unreal-engine/lyra-sample-game-in-unreal-engine) | Epic terms pending | Epic Games, Lyra Starter Game | — / — | Architecture reference only |
| ARN [Arnis](https://github.com/louis-e/arnis) | Apache-2.0 with file exceptions | Arnis contributors, retain upstream license and applicable notices if reused | — / — | Reference only |
| O2W [OSM2World](https://github.com/tordanik/OSM2World) | MIT code, assets separate | OSM2World contributors, retain pinned MIT notice for code | — / — | Offline conversion reference only |
| QUA [Quaternius Universal Animation Library](https://quaternius.com/packs/universalanimationlibrary.html) | CC0 1.0 where marked | Quaternius, Universal Animation Library (optional) | — / — | Verified clips only for runtime |
| MPFB-ART [MPFB core assets](https://static.makehumancommunity.org/about/license.html) | CC0 1.0 | MakeHuman Community, MPFB core assets (optional) | — / — | Verified mesh and texture exports only for runtime |
| MPFB-TOOL [MPFB Blender add-on](https://github.com/makehumancommunity/mpfb2) | GPL | MakeHuman Community, preserve tool notices | — / — | Offline only, never package Python code |

## Package 2 · M0 / GEO-01 · 2026-12-18

The [machine-readable batch record](data/gemenos_pilot/manifest.json) is part of this inventory. Its five input rows preserve the complete request URLs and parameters, SHA-256, bytes, source IDs and UTC retrieval dates. Artifact rows identify dependencies and checksums for the original 15 payload files and the Package 12 gameplay layer. On 2026-12-25 the offline compiler derived `building_templates.json` from the OSM geometry and metadata already in `buildings.json`. The importer joins the original IGN elevation by source ID. No additional acquisition or third-party scripts. Keep the OSM notice and the existing distribution review in force. See [bounds, transforms and processing](tools/world_compiler/README.md). Local raw responses, sidecars and archived license texts live under ignored `data/raw/`. No bulk inputs, Python wheels or font files are part of the review bundle.

| Source | Acquisition and credit | Scope and unresolved evidence |
|---|---|---|
| IGN-ALT | Institut national de l’information géographique et forestière. GET `https://data.geopf.fr/wms-r`, WMS 1.3.0 GetMap, `ELEVATION.ELEVATIONGRIDCOVERAGE.HIGHRES`, EPSG:2154, GeoTIFF. Four 2,002² tiles, 64,130,120 bytes. Source IGN, RGE ALTI®, [Licence Ouverte Etalab 2.0](https://github.com/etalab/licence-ouverte/blob/master/LO.md). | Elevation mosaic, slope, ground samples, previews. The [IGN product record](https://www.data.gouv.fr/datasets/rge-alti-r) reports a 2024 update cutoff. Neither tile vintage nor vertical datum was supplied in the responses. Confirm NGF-IGN69, partner rights and the applicable last-update credit before release. |
| OSM | © OpenStreetMap contributors, [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/), [copyright and attribution](https://www.openstreetmap.org/copyright). GET `https://overpass.openstreetmap.fr/api/interpreter`, 3,443,092 bytes, OSM base 2026-12-18T00:42:21Z. `https://overpass-api.de/api/interpreter` failed to connect and `https://overpass.kumi.systems/api/interpreter` returned a server error document. | Projected and clipped vector records, D-022 metadata, forest and managed-land masks, previews. Retain the ODbL notice on the OSM-derived data. Classify combined layers and provide appropriate attribution, derivative database access and share-alike terms before public use. |

Offline processing uses the tool versions in the manifest. The map uses Matplotlib's bundled DejaVu Sans for rendered labels. No third-party generator scripts used. License texts cached from [Etalab](https://raw.githubusercontent.com/etalab/licence-ouverte/master/LO.md) and [Open Data Commons](https://opendatacommons.org/licenses/odbl/1-0/) on 2026-12-18. Until the open items and release inventory are reconciled, keep the outputs for project review.

## Package 10 · Headless scenario · 2026-12-25

[headless_slice.cpp](core/survival_core/tools/headless_slice.cpp) embeds 11 feature positions and a 34-point road route derived from the GEO-01 batch above. Positions come from OSM (ODbL 1.0) and heights from IGN RGE ALTI (Etalab 2.0). The trace file repeats both credits. No new downloads.

## Package 4 · Graybox viewer · 2026-12-18

The [import map](tools/graybox_viewer/index.html) pins `three@0.170.0` and its add-ons. The following SHA-256 values identify the response bodies observed in the Linux Chrome smoke test. Module paths are relative to `https://cdn.jsdelivr.net/npm/three@0.170.0/`. No library files are vendored. The viewer reuses the GEO-01 batch above.

| Module path | Bytes | SHA-256 |
|---|---:|---|
| `build/three.module.js` | 1314681 | `ce1fa418de16a19495a9f72495580e3015d7745c296d3ce0485897f902ddedfb` |
| `examples/jsm/controls/OrbitControls.js` | 32134 | `80efaadea4f8a636a65fb0bd08bfef62f3d93a0bb94e2e7500f23176c5c07f4e` |
| `examples/jsm/loaders/GLTFLoader.js` | 110273 | `45139faddd5aaf48ed2d62203d976e5cbd703db1a592de40527f9f6cf58abd44` |
| `examples/jsm/utils/BufferGeometryUtils.js` | 31768 | `c25b7930e570e9ec56173cd3b866ec8d2e10016630db3937efb439daf1cedbf6` |

## From acquisition to release

1. On retrieval add a versioned record under the source ID for each file or homogeneous batch. Keep older records. Include the exact file URL, creator, ISO retrieval date, revision or release, SHA-256, license version and evidence link, final attribution text (or explicit no-credit requirement), and runtime, offline-only or reference scope. Preserve the license and any notices with the source archive outside Git.
2. Link outputs back to inputs. Record source IDs, tool versions, changes, output paths and package IDs. For maps also record tile IDs, extent, CRS, vertical datum, transforms and source update date. Keep IGN and OSM provenance separate. Store raw downloads and caches outside Git. Only small reviewed fixtures and manifests belong here.
3. Before distribution compare the actual cooked inventory, loose files, code dependencies and generated content to those records. Check credits and license copies in the deliverable. Exclude all offline tools and references. Block unknown rights, incomplete entries, unresolved placeholders or missing obligations. Record reviewer, revision, inventory location and counts in the [scorecard](roadmap/KPI_SCORECARD.md).
4. K19 target is **100%** of distributed third-party assets and datasets covered by complete records, including inputs to derivatives. Count covered items against the full inventory, not the number of source rows. With no package or zero applicable items, report no measurement and the reason.

## Package 14 · Derived ecology · 2026-12-25

[Ecology zones](data/gemenos_pilot/ecology_zones.json) reuse the GEO-01 batch above. IGN-ALT supplies height and slope. OSM supplies forest, land use, waterways, the named spring, roads, footprints and derived D-022 kit identities. The [manifest](data/gemenos_pilot/manifest.json) lists the twelve local dependencies and their hashes. [Classification rules](tools/world_compiler/ecology.py) generate fictional gameplay metadata. No new downloads, libraries or audio assets. Retain both credits and the existing distribution review for the combined layer.

## Package 15 · Derived DataTable CSVs · 2026-12-25

The [four CSVs](data/gemenos_pilot/ue_datatables/) use only the GEO-01 inputs above. Buildings join OSM-derived D-022 assignments to the existing IGN elevation and the outdoor material at the pivot. The other rows project the ecology anchors and their material. The [manifest](data/gemenos_pilot/manifest.json) records direct dependencies, both source IDs, row counts, bytes and hashes. The browser uses the existing Three.js pin. No new library, audio asset, source acquisition or distribution clearance.

## Package 22 · BD TOPO and Overture building attributes · 2026-12-29

[buildings_3d.json](data/gemenos_pilot/buildings_3d.json) derives from the GEO-01 OSM footprints and IGN RGE ALTI heightmap plus two new extracts cached outside Git in `/workspace/data-cache/gemenos_buildings/`:

| Input | SHA-256 | Licence |
|---|---|---|
| `bdtopo_batiment_gemenos.geojson` (IGN BD TOPO V3 bâtiment, WFS, 2026-12-29) | `506dd74f6c0a350bcfebe7d3298eb916dd1d964c59915cb9028029c1b9225408` | Licence Ouverte Etalab 2.0 · "Source IGN, BD TOPO®" |
| `overture_building_gemenos.geojson` (Overture 2026-12-16.0) | `0df6b1aa341b0da433c31cc136883d227715c251d0b19ee37f2b63d547bc28f6` | ODbL 1.0 |
| `overture_building_part_gemenos.geojson` (Overture 2026-12-16.0, empty) | `f8b514580bfef4a12a62c2802a49ed36de1dc53c4c7b3706fa95f63da7638ce6` | ODbL 1.0 |

The manifest records these input hashes under `buildings_3d_inputs` and adds both credits. Distribution review remains open.
