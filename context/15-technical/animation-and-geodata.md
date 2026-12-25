# Focused research — animation, characters and real-world map production
Research: 2026-12-17. Public repository and official documentation inspection only. No local execution or compatibility/asset license audit beyond the cited descriptions. Prioritize a small, original scene and native UE features.

## 2026-12-18 · Package 1

The [license audit](../../LICENSE_AUDIT.md) and [provenance manifest](../../ASSET_PROVENANCE.md) record the current evaluation boundaries. Treat the research below as leads only. The [DEV-01 scaffold](../../unreal/README.md) targets UE 5.5 for a Windows trial. Check template availability on that release. At Package 1 there were no imported assets or geographic data. The Package 2 and 14 offline results below concern geodata only.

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

## Package 12 · D-022 import contract · 2026-12-25

The [compiler runbook](../../tools/world_compiler/README.md) now supports offline enrichment of the existing pilot. `compile` and `classify-buildings` share the same [layer builder](../../tools/world_compiler/vectors.py). The latter needs only the original manifest and its verified `buildings.json`. It stages both new files, runs the metadata checks and replaces the manifest last. A failed source digest stops the write. Run `qa` against the complete bundle before handoff.

### Two independent identities

- **Building instance** · Preserve the full `id` including `way/` or `relation/` and any `#component` suffix. `buildings.json` retains its original GLB picking order, six preview IDs, footprint geometry, elevation and estimation flags. `variation_id` is the first 12 hex digits of SHA-256 over UTF-8 `D-022/v1/{id}`.
- **Reusable kit** · [building_templates.json](../../data/gemenos_pilot/building_templates.json) has `schema: 1` and a `buildings` array sorted lexicographically by full ID. `template_id` is `archetype.variant` from the [five families](../01-world/design.md#package-12--d-022-building-kits-in-gémenos--2026-12-25). Join by ID even if row positions happen to match. The seed belongs to the instance. The same kit can have many roots and orientations.
- **Provenance** · The [schema 1 manifest](../../data/gemenos_pilot/manifest.json) keeps preview `templates` and `template_counts`. `building_templates` records the separate gameplay schema, count, observed histograms and opening/anchor totals. `artifacts` carries byte lengths, SHA-256 and the derivation from the OSM footprint layer. Elevation comes from the existing IGN sample on join. Preserve both credits. Distribution review remains open.

### Geometry and vertical estimates

Use the long edge of the minimum rotated rectangle. `orientation_deg` is counterclockwise from local grid east modulo 180°, rounded to five decimals. `length_m` and `width_m` are the long and short dimensions rounded to four decimals. `aspect_ratio` divides those stored values and rounds to four decimals. `footprint_m2` is clipped polygon area less holes, rounded to four decimals. A rectangle is an envelope. Its centre and even the polygon centroid may lie outside the usable space.

The classifier reuses GEO-01 `yaw_deg`, dimensions, `floors` and `height_m`, with an independent rectangle check in QA. `estimated_floors` and `estimated_height_m` carry the selected values, including explicit overrides. A positive integer level tag wins. Otherwise use at least one rounded storey from usable height, or the preview default. A usable metric height wins over floors × storey height. The preview library sets 3.2 m for homes and rows, 5 m for civic, 6 m for barn/warehouse and 2.6 m for sheds. All 2,148 heights and 2,130 floor counts were inferred. Read `levels_estimated` and `height_estimated` on the source row when distinguishing tagged values.

For each local offset `[u,v]` take the OBB centre `[E,N] = obb_xy` and angle θ = `orientation_deg` in radians after conversion. Positive u runs along the long edge and positive v to its left. Recover local metres with `east = E + u cos θ − v sin θ` and `north = N + u sin θ + v cos θ`. Add the Lambert-93 origin only when returning to GIS. The pilot has up to 11.13 m between stored centroid and box centre. `elevation_m` samples the centroid, so inspect ground contact at the pivot and corners on slopes.

### Loot anchor contract · Q083–087

`loot_zone` defaults to `domestic` for residential, `farm` for rural_agricultural, `trade` for commercial, `public` for civic_industrial and `salvage` for ruin_shed. Workshop, warehouse and depot override their family with `tools`. Zone counts across buildings are 843 domestic, 134 farm, 3 trade, 7 public, 1,105 salvage and 56 tools.

Each `loot_node_anchors` entry is `[u_m, v_m, zone_weight]` on the ground floor. Start with the polygon's representative interior point. Try the following OBB offsets in order, with L = length and W = width.

```text
(−L/4, 0), (+L/4, 0), (0, +W/4), (0, −W/4)
```

Round offsets to 0.001 m before testing. Keep points strictly inside the original polygon, outside holes and at least 1 m from previously accepted points. Stop at `min(4, 1 + floor(footprint_m2 / 90))` or when candidates run out. An empty list fails compilation. Accepted points receive weights 1, 0.8, 0.6 and 0.4 in order. These are relative selection weights within the zone. They do not guarantee spawns or define respawn policy. The pilot has **3,004 anchors** across 1,520 single-anchor, 461 two-anchor, 106 three-anchor and 61 four-anchor footprints.

Resolve actual height and surface against authored rooms, shelves, containers and access paths. Keep persistent loot state separate from the template, keyed by source ID and anchor index within the version. Loading a cell must preserve consumed items. Q086 remains deferred and Q087 provisional.

### Package 6b handoff · UE 5.5 trial

`import_gemenos_pilot.py` can use these standard-library helpers from [templates.py](../../tools/world_compiler/templates.py) with the repository's `tools` directory on the Python path. The importer itself and UE execution remain pending.

```python
from world_compiler.templates import load_building_templates, ue_placement

for row in load_building_templates(bundle):
    placement = ue_placement(row)
    # Resolve row["template_id"] in the original kit library.
    # Retain row["id"], row["variation_id"], row["loot_zone"] and row["shelter_viability"].
```

1. The loader verifies both payload hashes and byte counts, schema versions, unique source IDs, count, ordering and exact coverage. It joins `obb_xy`, `elevation_m` and `variation_id` without importing Shapely or recalculating geometry. The editor should also verify the other assets it imports against the same manifest.
2. Use an unscaled root at `location_cm = (100E, −100N, 100 × elevation_m)` with `yaw_deg = −orientation_deg`. Fit a ground-centred mesh child to `size_cm = 100 × (length, width, height)`. Raise a centre-pivot box child by half its height. Keep the root at ground level. Validate the terrain origin and vertical datum first.
3. `openings` provides `opening_id`, `kind` and local `xy_cm`. `loot` provides local `(100u, −100v, weight)`. Parent these to the root so yaw applies once. Never multiply these offsets by the mesh scale. The [M5 contract](../09-construction/design.md#package-12--shelter-candidates--2026-12-25) defines the IDs and scoring. An irregular footprint may put an opening inside the preview box. Fit a real wall and check animation clearance before enabling interaction.
4. Use the source ID to update an existing instance on reimport. Preserve host IDs and mutable saves independently of meshes. If the footprint, seed, kit layout or slot order changes, review the mapping before migrating persistent contents or barricades.

For a placement check, `way/155491913` selects `civic_industrial.church` with location (94,354.1, 31,420.9, 25,729.7) cm, yaw −165.66354°, two doors, six windows and two anchors. Compare this irregular shell with courtyard `relation/2087998`. [Linux evidence](../../roadmap/KPI_SCORECARD.md) covers transform arithmetic and containment only. Navigation, collision, animation, authored rooms, Unreal import, packaged performance and the engine decision remain open.

## Package 14 · Ecology import contract

[Compiler](../../tools/world_compiler/ecology.py) · [Offline commands](../../tools/world_compiler/README.md) · [QA](../../tools/world_compiler/qa.py) · [Counts by extent](../01-world/design.md)

The [manifest](../../data/gemenos_pilot/manifest.json) lists 12 dependencies for `ecology_zones.json`, including the full-resolution core masks, the wider surround masks, D-022 kits and the geometry and landmark joins. Preserve IGN and OSM credits. Both schemas remain at 1. Run bundle QA before import. Keep static zone IDs scoped to the dataset revision. Reconcile changed anchors and memberships on regeneration before carrying any mutable state forward.

### Surface convention

Load once. The one million ASCII cells occupy 1,000 north-to-south strings of 1,000 characters each. For local east `x` and north `y` in metres, reject nonfinite values and points beyond ±2,000 m. Use `col = min(999, 500 + floor(x/4))`, `row = min(999, 500 + floor(-y/4))`. Resolve `materials[rows[row][col]]` on `surface_grid`. Interior boundaries belong to the east or south cell. UE coordinates relative to the pilot origin give `x = Xcm/100` and `y = -Ycm/100`. For the viewer use scene X and negative Z. This is an O(1) lookup after parsing and verification.

At each cell centre take the nearest landscape vertex, preferring core data inside ±1,000 m. Decode height as `min_m + code × metres_per_code`, slope as `code × 90/255` degrees. From lowest to highest priority apply the following rules.

| Code | Material | Cue |
|---|---|---|
| P | pine_garrigue | Fallback including unmapped ground |
| F | forest_floor | Forest or wood mask |
| L | limestone_scree | Open ground at least 30° or an explicit bare-rock/scree polygon |
| U | urban_paved | Residential, industrial, commercial, retail or construction polygon |
| S | stream_bank | Within a 6 m waterway buffer |
| G | gravel_trail | Cell touched by another road/trail centreline outside the asphalt classes |
| A | asphalt | Cell touched by primary, secondary, secondary link, residential, service or unclassified centreline |

An animation foot contact can use the outdoor class as a fallback after checking authored floors, decks and bridges. **R** Use a common gameplay material key for the sound cue and the host's step event. Apply weather masking once in [perception](../../core/survival_core/src/simulation.cpp). Camera changes and muted playback should leave the simulation unchanged. Package 15 connects the viewer to this lookup. The host still needs a foot-contact adapter.

### Placement rules and limits

- **20 water nodes.** The named spring must lie within 1 m of a river or stream. Process it first, then lines of at least 80 m in source ID order. Divide each into `ceil(length / 200 m)` equal intervals and keep midpoints at least 80 m from earlier nodes. Streams get high seasonal risk. Proximity within 50 m of urban or agricultural polygons gives high contamination risk. Other bands are moderate. The canal receives bank cells and no collection nodes.
- **Three forage pockets.** Join by land-use ID to recover polygon boundaries, including holes. Use the interior representative point for a placement check. Orchard and vineyard tags are supported. The pilot supplies farmland only.
- **247 ridge zones.** On unwooded L cells at least 450 m high and 30° steep, require a drop of 5 m or more at both 40 m samples along either grid axis. Exclude incomplete flanks at the edge. Keep the highest candidate per 100 m square, breaking ties in row order. The 20 m influence radius is a gameplay trial.
- **57 shelter clusters.** Order the 257 high-tier kits by descending score then full ID. Take the first unassigned OBB centre and include all remaining centres within 100 m, including itself. Repeat. The leader supplies the cluster ID. Use individual building IDs for [barricades and storage](../09-construction/design.md).
- **55 chokepoints.** Count 22 point intersections between waterways and road/trail lines after merging millimetre-coordinate ties, preferring a vehicle road then lexical IDs. For the 33 road cuts, build an undirected graph from consecutive asphalt-class vertices. At vertices with at least three neighbours remove the vertex and count disconnected neighbour components reaching at least 150 m straight-line distance. Keep two or more. Shared vertices determine connectivity. Missing links, bridges, road width and one-way restrictions need inspection. [M5 review](../08-vehicles/design.md) covers the 34 vehicle candidates.

## Package 15 · Surface preview and DataTable handoff · 2026-12-25

Q007 / Q054 · The [viewer](../../tools/graybox_viewer/README.md) samples local player east and north after movement in both perspectives. Orbit pins use the terrain height at each ecology anchor and negative north for scene Z. The optional terrain overlay draws the same NW-first grid. The HUD compares seven experimental footstep offsets relative to asphalt. The estimates remain separate from acoustic masking, authored floors and authoritative sound events.

The [CSV bridge](../../tools/world_compiler/README.md#package-15--ue-55-datatable-csv-export) adds four projections to the schema 1 artifact list. Use the first column `Name` for row lookup. It combines the table family with the source ID, replacing slash with underscore, # with `_part`, minus with `m` and decimal point with `p`. Preserve `SourceId` verbatim for GIS joins. The cluster source ID identifies its leader. Split `BuildingIds` and `RoadIds` on the pipe character. Scope generated crossing and cluster identities to a bundle revision.

For Package 6b, compare the abbey transform above and the Le Fauge crossing at (−15,515.8, 35,383.8) cm with their source rows. Use the original JSON for anchor and opening offsets and terrain for non-building Z. Check repeated imports against the same keys and inspect warnings, handedness and ground contact in Editor. [Linux checks](../../roadmap/KPI_SCORECARD.md) cover export and browser review. D-017 remains R. Engine builds, DataTable imports and gameplay events remain open.
