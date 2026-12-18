# Asset and data provenance (K19)

Package 1, 2026-12-18. **No third-party payloads acquired or distributed.** These are candidate sources and draft credits. Reading a listing does not establish a retrieval date, a right to distribute a particular file or a passing K19 result. See the [license audit](LICENSE_AUDIT.md) before import.

## Source manifest

| ID and source URL | License to check | Attribution text or notice to retain | Retrieved / revision | Intended boundary |
|---|---|---|---|---|
| IGN-ALT [RGE ALTI](https://www.data.gouv.fr/datasets/rge-alti-r) | Licence Ouverte Etalab 2.0 | Source IGN, RGE ALTI, mise à jour {date} | — / — | Offline elevation → candidate runtime terrain |
| IGN-TOP [BD TOPO](https://www.data.gouv.fr/datasets/referentiel-a-grande-echelle-rge) | Licence Ouverte Etalab 2.0 | Source IGN, BD TOPO, mise à jour {date} | — / — | Offline features → candidate runtime roads and buildings |
| IGN-ORT [BD ORTHO](https://www.data.gouv.fr/datasets/referentiel-a-grande-echelle-rge) | Licence Ouverte Etalab 2.0 | Source IGN, BD ORTHO, mise à jour {date} | — / — | Offline reference only, review any derivatives separately |
| OSM [OpenStreetMap](https://www.openstreetmap.org/copyright) | ODbL 1.0 | © OpenStreetMap contributors, data under ODbL 1.0, https://www.openstreetmap.org/copyright | — / — | Separate offline layer, hold runtime derivatives for ODbL review |
| ALS [ALS-Refactored](https://github.com/Sixze/ALS-Refactored) | MIT code | Retain complete [release notice](https://github.com/Sixze/ALS-Refactored/blob/4.15/LICENSE.md) for 4.15 or corresponding pinned notice | — / 4.15 candidate | Runtime code candidate, bundled assets pending |
| EPIC-FP [First Person](https://dev.epicgames.com/documentation/en-us/unreal-engine/first-person-template-in-unreal-engine) | Epic UE5 EULA for installed templates | Epic Games, Unreal Engine marks and notices per applicable EULA | — / — | UE5 runtime candidate |
| EPIC-MM [Game Animation Sample](https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016) | Epic acquisition terms pending | Epic Games, Game Animation Sample, verify required notices | — / — | UE5 runtime candidate on hold |
| LYRA [Lyra Starter Game](https://dev.epicgames.com/documentation/en-us/unreal-engine/lyra-sample-game-in-unreal-engine) | Epic terms pending | Epic Games, Lyra Starter Game | — / — | Architecture reference only |
| ARN [Arnis](https://github.com/louis-e/arnis) | Apache-2.0 with file exceptions | Arnis contributors, retain upstream license and applicable notices if reused | — / — | Reference only |
| O2W [OSM2World](https://github.com/tordanik/OSM2World) | MIT code, assets separate | OSM2World contributors, retain pinned MIT notice for code | — / — | Offline conversion reference only |
| QUA [Quaternius Universal Animation Library](https://quaternius.com/packs/universalanimationlibrary.html) | CC0 1.0 where marked | Quaternius, Universal Animation Library (optional) | — / — | Verified clips only for runtime |
| MPFB-ART [MPFB core assets](https://static.makehumancommunity.org/about/license.html) | CC0 1.0 | MakeHuman Community, MPFB core assets (optional) | — / — | Verified mesh and texture exports only for runtime |
| MPFB-TOOL [MPFB Blender add-on](https://github.com/makehumancommunity/mpfb2) | GPL | MakeHuman Community, preserve tool notices | — / — | Offline only, never package Python code |

## From acquisition to release

1. On retrieval add a versioned record under the source ID for each file or homogeneous batch. Keep older records. Include the exact file URL, creator, ISO retrieval date, revision or release, SHA-256, license version and evidence link, final attribution text (or explicit no-credit requirement), and runtime, offline-only or reference scope. Preserve the license and any notices with the source archive outside Git.
2. Link outputs back to inputs. Record source IDs, tool versions, changes, output paths and package IDs. For maps also record tile IDs, extent, CRS, vertical datum, transforms and source update date. Keep IGN and OSM provenance separate. Store raw downloads and caches outside Git. Only small reviewed fixtures and manifests belong here.
3. Before distribution compare the actual cooked inventory, loose files, code dependencies and generated content to those records. Check credits and license copies in the deliverable. Exclude all offline tools and references. Block unknown rights, incomplete entries, unresolved placeholders or missing obligations. Record reviewer, revision, inventory location and counts in the [scorecard](roadmap/KPI_SCORECARD.md).
4. K19 target is **100%** of distributed third-party assets and datasets covered by complete records, including inputs to derivatives. Count covered items against the full inventory, not the number of source rows. With no package or zero applicable items, report no measurement and the reason.
