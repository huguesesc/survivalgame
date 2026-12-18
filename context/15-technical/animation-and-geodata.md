# Focused research — animation, characters and real-world map production
Research: 2026-12-17. Public repository and official documentation inspection only. No local execution or compatibility/asset license audit beyond the cited descriptions. Prioritize a small, original scene and native UE features.

## 2026-12-18 · Package 1

The [license audit](../../LICENSE_AUDIT.md) and [provenance manifest](../../ASSET_PROVENANCE.md) record the current evaluation boundaries. Treat the research below as leads only. The [DEV-01 scaffold](../../unreal/README.md) targets UE 5.5 for a Windows trial. Check template availability on that release. No sample, plugin, character assets or geographic data have been imported.

## First-person animation / camera
| Candidate | Relevant capability | Use / caveat |
|---|---|---|
| Unreal first-person template (Survival Horror / Arena variants), https://dev.epicgames.com/documentation/unreal-engine/first-person-template-in-unreal-engine | Flashlight, low-light example, sprint/inputs; shooter variant example movement and character animations | First test project, not final content; Epic terms. |
| Unreal native first-person rendering, https://dev.epicgames.com/documentation/en-us/unreal-engine/first-person-rendering | Separate first-person FOV/scale and world representation, mitigates clipping; supports world shadows/other-player visibility | Essential for body-camera-inspired first person, separately test camera comfort and mesh alignment. |
| Epic Game Animation Sample, https://www.unrealengine.com/blog/game-animation-sample ; https://www.fab.com/listings/880e319a-a59e-4ed2-b268-b32dac7fa016 | 500+ locomotion animations, Motion Matching, retargeting | Free sample under applicable terms, not OSI open source; Fab listing indicates no AI usage, don't upload/train on restricted assets. Primarily third-person locomotion, not a finished bodycam animation set. |
| ALS Refactored, https://github.com/Sixze/ALS-Refactored | MIT code, modular locomotion, IK/Control Rig, networking-oriented design | Compare against sample; choose one path; verify version and bundled asset terms. |
| BalbjornBran TrueFirstPersonPerspectivePlugin, https://github.com/BalbjornBran/TrueFirstPersonPerspectivePlugin | Head-socket camera, full body and stances | GPL-3.0, tiny prototype, no animation/rig/uassets, reference only (Unreal license). |
| Quaternius UAL 1/2, https://quaternius.com/packs/universalanimationlibrary.html ; https://quaternius.com/packs/universalanimationlibrary2.html | 120+/130+ animations across packs; locomotion, swimming, crawls, zombie movement, farming etc | Pack pages list CC0, portions free (full kits may be paid), verify downloaded license. Retarget and refine; not inherently photorealistic. |
| CMU Motion Capture Database, https://mocap.cs.cmu.edu/ | 2,605 trials in locomotion, environment and other actions | Allows inclusion in commercial products, not raw resale; some joints noisy, no finger capture; site requests no crawling. Select manually. |
| Mixamo, https://helpx.adobe.com/creative-cloud/faq/mixamo-faq.html | Auto-rig biped characters and royalty-free animations for games | Free with Adobe ID, hosted proprietary service, terms review, not batch automation dependency. |
| FreeMoCap, https://github.com/freemocap/freemocap | Markerless multi-camera motion capture; Blender export documented | Later for original gestures, interactions; target hardware and capture quality untested. |
| WRAD Arms, https://wriks.itch.io/wrad-arms | Fully rigged CC0 low-poly FPS hands | Placeholder only; no realism promise. |

Build camera/animation test from native UE template + one shared skeleton, world-space full body and local first-person presentation; smooth procedural follow/sway and selectable comfort settings. Retarget existing walks, runs and stances; author tablet raise/lower, interaction gestures and flashlight transitions in Blender/Control Rig. Preserve original animation assets and state machine transitions. No ready-made exact Bodycam visuals or proprietary assets. 

## Character factory
- MPFB: https://github.com/makehumancommunity/mpfb2 — Blender human generator; official https://static.makehumancommunity.org/about/license.html says core graphics CC0, add-on GPL and MakeHuman AGPL. Export core-derived meshes (verify separate asset packs); do not embed GPL/AGPL runtime into Unreal. Shape/skin/body variation, rig, clothing, optimize, retarget. 
- Native UE mannequins as first test rig; MetaHuman optional later (evaluate licensing, GPU, LOD, allocation). Avoid complex hair/skin for every infected; distant characters use simplified meshes and materials. 
- MVP: one original human base, one infected variant, shared skeleton and 8–12 basic animations; add wardrobe, wounds etc after movement feels good. MPFB/Blender-generated variants must validate UVs, rig, LOD, collision, skin and retarget behavior.

## Real-world generation — strongest proven patterns
| Repository | What it proves / potential reuse |
|---|---|
| https://github.com/louis-e/arnis | Apache-2.0 Rust tool creates Minecraft-style worlds from geographic data; CLI/tile processing, feature-to-geometry logic, streets, buildings, terrain/land cover worth studying. Do not use Minecraft output as Unreal environment; independent adapter. |
| https://github.com/tordanik/OSM2World | CLI exports glTF/GLB/OBJ/3D tiles from OSM. Strong geometry graybox candidate; audit separate style assets/terms and evaluate chunking/collisions. |
| https://github.com/domlysz/BlenderGIS | GeoTIFF elevation, vector data, OSM XML and georeferencing inside Blender; pipeline exploration, not final world scale/runtime. |
| https://osm2city.readthedocs.io/en/latest/how_it_works.html | FlightGear procedural scenery programs recreate buildings, roads and infrastructure from OSM; reference for regional batching and asset reuse. |
| https://github.com/ranjian0/building_tools | Blender building geometry generator; investigate compatibility and license; adapt original modular templates. |
| https://www.cityjson.org/tutorials/conversion/ | Open-source citygml-tools converts CityGML to CityJSON; CLI, requires Java. Verify target file version/texture preservation. |
| https://github.com/cityjson/Up3date | Blender CityJSON import/edit/export. Useful for municipal 3D models. |

## Gémenos versus Montréal
Gémenos/Sainte-Baume remains the accepted first pilot (manageable settlement, forest, elevation and Marseille expansion). French IGN open RGE data include 1m/5m DTM, topography and orthophotos: https://www.data.gouv.fr/datasets/referentiel-a-grande-echelle-rge
Montréal is unusually promising because the official municipal portal describes 2020 LOD2 textured 3D CityGML building models under CC BY 4.0: https://www.donneesquebec.ca/recherche/dataset/vmtl-batiments-3d-2020-maquette-lod2-avec-textures . Roofs derived from photogrammetry; walls extrapolated; projected aerial photos. Not accurate interiors, door collision, or pedestrian-quality facades. Exact available tile coverage, volume and conversion not checked.
Related: https://www.donneesquebec.ca/recherche/dataset/vmtl-modele-numerique-de-terrain-mnt ; https://www.donneesquebec.ca/recherche/dataset/vmtl-modele-numerique-de-surface-mns ; https://donneesquebec.ca/recherche/dataset/produits-derives-de-base-du-lidar . Urban density and quality burden higher; island/water, parks, seasons and winter appealing. No reason to lock setting now: independent map compiler should accept any regional source adapter.
Experiment: one tiny comparable cell for Gémenos and Montréal only after first extraction succeeds; record building count, source/generated/packaged size, texture artifacts, grade/roads, collision/interior template suitability, runtime FPS and licenses.

## Building templates and visual evolution
Start with 4–6 interoperable original archetypes (small single-storey house, larger two-storey home, apartment block, shop/workshop, warehouse, rural outbuilding). Take footprint, height/stories, orientation and source attributes; generate outer façade/roof and size-adapted room graph, reusable doors/windows/furniture/loot metadata. Deterministic seeded variation in materials, floorplan, furniture, weathering and entry; don't stretch doors/stairs to impossible scales. Validate room connectivity, clearances, navigation, collision. Reuse shared meshes/textures; keep source IDs and persistent game objects stable when upgrading visual assets. DayZ-scale visual ambition initially; later improve selective high-value scenes, not all square kilometers at once. 

## 2026-12-18 · Package 2

The [GEO-01 compiler](../../tools/world_compiler/README.md) uses real IGN and OSM data offline. Q007 / D-022 now has an experimental six-template assignment and preview boxes for 2,148 clipped footprints. Floor counts, heights and classifications are mostly inferred. No room generation, animation, runtime assets or engine import tested. The [manifest](../../data/gemenos_pilot/manifest.json) links the output to the source records. Distribution review remains open.
