# M0 license audit

2026-12-18 · Package 1 · Public source and policy review. No imported artifacts, installed toolchain or package inspected. These are project boundaries for evaluation. Each exact release, asset and transitive dependency still needs review in the [provenance manifest](ASSET_PROVENANCE.md). No license is granted here.

## Conditional runtime candidates

| Candidate | Findings and conditions before inclusion |
|---|---|
| [ALS-Refactored](https://github.com/Sixze/ALS-Refactored) | Upstream pairs 4.15 with UE 5.5. Its [MIT license](https://github.com/Sixze/ALS-Refactored/blob/4.15/LICENSE.md) requires retaining copyright and permission notices. Pin the commit, keep the full license and check animations, rigs and other bundled assets individually. No compatibility test yet. |
| [First Person template](https://dev.epicgames.com/documentation/en-us/unreal-engine/first-person-template-in-unreal-engine), Enhanced Input and engine content | UE5 only for this project. The [Epic Unreal Engine EULA](https://www.unrealengine.com/eula/unreal) distinguishes installed Examples, Starter Content and Engine Code. Check the installed version, product distribution terms, required notices and credit wording. No template content copied here. |
| [Game Animation Sample / Motion Matching](https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016) | UE5 only for this project. **Hold** until the applicable grant and compatible release are recorded. The listing flags no AI usage. Keep assets out of AI workflows. Check acquisition terms, [Epic Content EULA](https://www.unrealengine.com/eula/content) and any UE-only restrictions separately from the UE5 EULA. A Fab listing alone does not establish the license. |
| [Quaternius](https://quaternius.com/packs/universalanimationlibrary.html) | CC0 for marked content. Inspect each downloaded pack, tier and included file. Record author even when credit is optional. No assumption of access to paid tiers. |
| [MPFB core graphics](https://static.makehumancommunity.org/about/license.html) | CC0 core meshes and textures may be exported after checking every input. Review clothes, hair, third-party skins and rigs separately. Keep the GPL Blender Python add-on and AGPL MakeHuman code entirely offline. |

For permissive code, archive the exact grant. Retain MIT notices, BSD notices, conditions and disclaimers and respect non-endorsement clauses. For [Apache-2.0](https://www.apache.org/licenses/LICENSE-2.0), include the license, preserve applicable notices including NOTICE where required and mark changed files. [CC0](https://creativecommons.org/publicdomain/zero/1.0/) does not clear unrelated trademark or personal rights.

## Reference and offline use only

| Candidate | Scope and separate rights |
|---|---|
| [Lyra Starter Game](https://dev.epicgames.com/documentation/en-us/unreal-engine/lyra-sample-game-in-unreal-engine) | Study architecture only. Keep the full project, plugins and sample assets out. Check Epic UE5 EULA and specific Fab/content terms before any reuse. |
| [Arnis](https://github.com/louis-e/arnis) | Study OSM feature and building heuristics independently. Apache-2.0 at project level. Upstream identifies a separate LGPL-2.1-or-later Luanti mapping. No code, block mappings, game assets or generated worlds imported. |
| [OSM2World](https://github.com/tordanik/OSM2World/blob/master/LICENSE.txt) | MIT code at reviewed branch. Offline conversion reference only. Audit dependencies, styles, models, textures and OSM input rights separately before considering any exported geometry. |
| [GDAL](https://gdal.org/en/stable/license.html) and [rasterio](https://github.com/rasterio/rasterio/blob/main/LICENSE.txt) | Offline Python map compiler only. GDAL is mainly MIT with file-specific exceptions and optional drivers. Rasterio is BSD-3-Clause. Inspect the actual wheels, native libraries and drivers. |
| [Shapely](https://github.com/shapely/shapely#license) and [pyproj](https://github.com/pyproj4/pyproj) | Offline Python map compiler only. Shapely is BSD-3-Clause with a separate LGPL GEOS dependency. Pyproj is MIT. Check PROJ, grid data and bundled binaries separately. Never stage the Python environment. |

## Package 4 · Browser preview only · 2026-12-18

The [graybox viewer](tools/graybox_viewer/README.md) loads `three@0.170.0` through a pinned jsDelivr CDN import map. The [r170 MIT license](https://github.com/mrdoob/three.js/blob/r170/LICENSE) credits © 2010-2024 three.js authors. Preserve the full copyright and permission notice with any redistributed copies or substantial portions. [Observed modules and hashes](ASSET_PROVENANCE.md) include OrbitControls, GLTFLoader and its BufferGeometryUtils dependency. No Three.js code is bundled in Git or the UE scaffold. Recheck dependencies and notices before redistribution. GEO-01 release questions and K19 remain open.

## Geographic data

- [IGN RGE](https://www.data.gouv.fr/datasets/referentiel-a-grande-echelle-rge) lists RGE ALTI, BD TOPO and BD ORTHO under [Licence Ouverte Etalab 2.0](https://github.com/etalab/licence-ouverte/blob/master/LO.md). Check each delivery and any partner rights. Credit the grantor and the actual last update of the reused data. Retrieval date is a separate field. Retain changes and avoid implying endorsement.
- [OpenStreetMap](https://www.openstreetmap.org/copyright) data is under [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/). Use visible [game attribution](https://osmfoundation.org/wiki/Attribution_Guidelines) with the license link. Before public use classify each output as a database, derivative database, collective database or produced work. Check share-alike and access obligations, including offering the derivative database or qualifying change files when required, even for a produced work. Keep layers traceable. Conversion to meshes alone does not resolve these questions. Tile services have separate terms.

## Runtime exclusions

- Prohibit GPL and AGPL code, including scripts, embedded tools and plugins. Keep copyleft dependencies outside the runtime pending separate review of compatibility with Epic terms. Offline tools still carry obligations if redistributed.
- No proprietary or scraped map imagery, including Google Maps and Street View, in source inputs, textures or derived content. No unverified marketplace packs, samples, code snippets or third-party scripts.
- Other [research leads](context/15-technical/research.md) remain unapproved. Review their code, data, bundled content, acquisition terms and notices before expanding scope. Reject a release if its inventory cannot be reconciled with K19.


> **Verification note (2026-12-18):** Before reusing any code or heuristics from Arnis or OSM2World, pin the exact upstream commit and verify its `LICENSE` file directly (both repositories have changed license terms across versions).
