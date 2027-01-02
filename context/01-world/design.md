# World, atmosphere and identity
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q001 | Geography | C/P | Gémenos–Sainte-Baume accepted as manageable first pilot, with later expansion towards Marseille. Montréal remains a serious alternative/comparison; final full-world setting and bounds not locked. |
| Q002 | Real region or fictional | P | Begin with open geodata, correct topography and street layout; recognizable but original/fictionalized architecture and narrative. |
| Q003 | Continuous map or connected regions | P | Ideally very large continuous world; smaller streamed pilot and region-based fallbacks if necessary. |
| Q004 | Cities vs countryside | P | City not too big/small with substantial nature nearby; Gémenos pilot accepted; larger Marseille region remains a conditional expansion. |
| Q005 | Mountains, coast, water, islands, underground | P | Open to geographic diversity; Marseille candidate implies coastal/hilly exploration. |
| Q006 | Every building accessible | C | Aspirational; progressive implementation; not every placeholder must be enterable initially. |
| Q007 | Unique interiors | P | Reusable interior templates adjusted to building footprint/size, with controlled variation and occasional repetition; not every building needs a unique model. |
| Q008 | Time since collapse | C | At least one year; vehicles, useful loot and largely intact buildings remain; people abandoned area. |
| Q009 | Functioning settlements | O | Potential in solo NPC design; not yet decided as world layout. |
| Q010 | Nature reclaiming world | P | Gradual overgrowth long-term; see Q176. |
| Q011 | Atmosphere | C | Mix of scary confined spaces and beautiful scenic world. |
| Q012 | Environmental storytelling | C | Yes, add as world develops. |

See [geodata feasibility](geodata-feasibility.md). Design constraint: large region can be grayboxed before detailed environments; avoid treating original real properties as accurate private interiors.

## Gémenos pilot presentation · 2027-01-02

Hugues’s Wave 1 review flagged pale village ground, flat hills and supplies blocking the road. The [level builder](../../unreal/Content/Python/build_gemenos_pilot_level.py) now combines dusty earth, sage grass, pine humus and weathered limestone with world-space grain. The day/night director uses the level’s warm 5.2 sun as its clear midday peak. The four starter pallets sit 3.15–3.45 m right of the street centre. Review the rebuilt scene on the Lenovo before judging Q011.

## 2026-12-17 refinement
The owner accepts Gémenos as first manageable geographic pilot and wants reproducible modular building templates. Exact AOI, eventual world location and expansion are still open. Montréal is a candidate second benchmark; see [real-world and character pipeline research](../15-technical/animation-and-geodata.md). Prototype visual fidelity should be comparable in ambition to an ordinary survival sandbox (DayZ as reference, not a copied asset/style); much higher realism later if performance and resources permit.

## Package 18 · A world that remembers · 2026-12-26

Code: [ledger](../../core/survival_core/include/survival_core/world_ledger.hpp) · [tests](../../core/survival_core/tests/test_world_ledger.cpp). All values are R. No question or decision status changed. The ledger is off until a host starts it.

### What is remembered (D-007)

| Subject | Remembered | Refreshed from |
|---|---|---|
| Search places | Untouched, partly looted or emptied, and when last looted | Loot and inventory |
| Buildings | Unknown, infested, cleared or occupied. Owner, stash label, boarded openings, power, generator, wear | Shelter for live sites. The host reports status for all others |
| Vehicles | Place, heading, fuel or battery, worst tire, engine, trunk, parked since | Vehicle and combat worlds |
| Hidden caches | Known, opened | Player actions |

Any of the 2,148 compiled buildings can have a record without being a live shelter. The rules for time and refilling are in [simulation](../12-simulation/design.md).

### Environmental storytelling (Q012)

A clue is a physical thing in the world. Finding it adds one page to the paper journal (Q021) and may give a place to look.

| Piece | Found by | Gives |
|---|---|---|
| Field note | Standing within 2.5 m and reading | A page with a sketch, sometimes hidden cache positions, sometimes the key to a coded broadcast |
| Radio lead | Tuning to a station, see [single-player](../13-singleplayer/design.md) | A contact, an offer or a cache position |
| Hidden cache | A clue, or luck | Whatever the host stocked there. The ledger creates no items |

- **One page per discovery.** Reading a note again or hearing a station again adds nothing.
- **Order is free.** A coded message heard before its key is found makes sense once the key is read.
- **Luck counts.** A cache works without its clue. Nothing is locked behind reading.
- **The core stores keys, not prose.** `content` names the text and `sketch` names the drawing. Writing and art stay outside the save.

### Candidate anchors in the Gémenos pilot (R)

Public landmarks already in the [compiled map](../../data/gemenos_pilot/landmarks.geojson). Metres from the pilot centre. No content has been written for them.

| Landmark | East, north | Height | Could suit |
|---|---|---:|---|
| Vigie du Cruvelier | 611, -1677 | 576 m | A lookout's relay station |
| Col de Brest | 150, 1017 | 635 m | A weak station heard only from high ground |
| Maison du Parc | -398, -297 | 184 m | A trail map note |
| Moulin de Saint-Pons | 760, -429 | 240 m | A sketch leading to a cache |
| Abbaye de Saint-Pons | 936, -307 | 257 m | A meeting place |

Use invented people and events. Do not present real homes or their interiors as accurate.

### Open question

- **Q233 (O)** — What should wear do to a building, and can the player repair it? It is only recorded today. It could weaken boards, let rain in or feed gradual overgrowth (Q010, Q176).

## Package 17 · pilot import evidence · 2026-12-25

Q001–007 and D-010/D-018/D-022 retain their status. The [UE importer](../../tools/ue_importer/README.md) preserves footprint scale, source ID and seeded variation when assigning the new reusable gameplay template. Real-world labels and polygons do not describe private interiors. Shelter, water and road markers are planning aids. No marker grants ownership, potable water or a passable route.

The read-only Package 15 bundle produced 2,148 building placeholders, 57 shelter clusters, 20 water points and 55 chokepoints in the surround mock. The core retained 42 buildings and 1, 16 and 25 markers respectively. The DataTables cover the surround in either case. The checked-in legacy pilot still works without the optional layers. Raw-source replay, independent control points, actual terrain import and distribution review remain separate gates. See [technical details](../15-technical/design.md) and [evidence](../../roadmap/KPI_SCORECARD.md).

## Package 12 · D-022 building kits in Gémenos · 2026-12-25

D-022 confirms reuse and footprint scaling. The numbers below describe the first gameplay metadata experiment under Q006–007. The taxonomy, thresholds and play balance remain implementation choices. Q001–004 and the [nested squares](geodata-feasibility.md) retain their existing status.

### What the pilot actually contains

The [manifest](../../data/gemenos_pilot/manifest.json) covers 2,148 clipped building polygons in the 4 × 4 km surround. The core column counts the subset with both centroid coordinates within ±1,000 m of the common origin. Each component counts once, including split IDs. Areas exclude holes. The six Package 2 colours in the map and GLB still describe preview boxes. The five families here select gameplay kits by source ID.

| Archetype | Surround | Core | Median area, m² | Schema 1 variants and observed counts |
|---|---:|---:|---:|---|
| `residential` | 843 | 12 | 115.00 | `village_house` 429, `villa` 385, `apartment_block` 29 |
| `rural_agricultural` | 134 | 4 | 23.77 | `farmhouse` 1, `barn` 20, `greenhouse` 0, `outbuilding` 113 |
| `commercial` | 39 | 2 | 80.70 | `shopfront` 2, `workshop` 36, `market` 1, `service` 0 |
| `civic_industrial` | 27 | 6 | 605.34 | `municipal` 4, `school` 0, `warehouse` 11, `depot` 9, `church` 3 |
| `ruin_shed` | 1,105 | 18 | 11.49 | `small_shed` 682, `ruin` 6, `garage` 410, `utility` 7 |
| **Total** | **2,148** | **42** | | **17 of 20 variants observed** |

These are procedural assignments. Of 2,148 records, 2,113 carry only `building=yes` as their building type. The [classifier](../../tools/world_compiler/templates.py) uses 35 specific kinds, then 9 name matches, then 1 remaining civic preview hint. **2,103 assignments depend on size, shape and floors.** Treat the output as a way to select original kits. It provides no evidence about private interiors, exact use, present occupancy or loot at a real address.

### How to reproduce a kit choice

1. Match the retained `kind` using `KINDS`. For example, a tagged ruin stays a ruin even on a large footprint. The pilot maps `service` structures to utility and `office` to a service business. If there is no match, use the first case-insensitive name prefix in `NAME_HINTS`. A pharmacy prefix selects a shopfront, an abbey prefix selects a church. A remaining `civic_or_abbey` preview selects municipal.
2. For the remaining records take net polygon area `A` in m² and long/short rectangle ratio `R`, both rounded to four decimals. Apply the following rules in order, stopping at the first match.

| Condition | Variant |
|---|---|
| A < 15 | small_shed |
| A < 45 | outbuilding if R ≥ 2.5, otherwise garage |
| floors ≥ 3 | apartment_block |
| A ≥ 450 | depot if R ≥ 2.5, otherwise warehouse |
| R ≥ 3 | barn if A ≥ 150, otherwise workshop |
| A ≥ 300 | apartment_block |
| Remaining | villa if A ≥ 115, otherwise village_house |

The reusable key is `archetype.variant`. Instance identity stays with the OSM component ID. Its seeded variation changes opening placement without multiplying kit definitions. [Frame, height and importer details](../15-technical/animation-and-geodata.md#package-12--d-022-import-contract--2026-12-25) and [opening and utility rules](../09-construction/design.md#package-12--shelter-candidates--2026-12-25) define how the same footprint reaches M1 and M5.

### Implications for the playable route

Only 12 of the 42 core centroids select residential kits. Both commercial candidates are workshops, so the core contains no trade-zone anchors. All six ruins fall in the core. Compare a village-edge house, a workshop and a ruin on the first route before judging whether to move the boundary. This is a recommendation for review with Hugues. Keep the denser village in the surround available for comparison.

Coverage measures assignments only. The surround includes 21 boxes narrower than 1 m and two polygons with holes. Inspect clipped edges, slopes, courtyards, street access, room connectivity and player clearances before choosing an accessible shell. M1 still needs one playable example. M6 can expand from that review toward the existing 10–20 building ambition. D-023 allows higher visual fidelity later without changing the building or save identity.

## Package 11 · Reviewing the Gémenos route · 2026-12-25

Q001–007 / D-010, D-018, D-022 · In the [browser viewer](../../tools/graybox_viewer/README.md), start near Maison du Parc, walk toward the valley and compare the ground-level sightline with Chase. Use Orbit to compare the dense village with the sparse core. The proposed boundary remains P/R. The route and buildings provide a way to review the choice with Hugues.

The compiler takes every fourth sample of the 1,009² surround elevation grid for the 253² review mesh. The viewer samples its two triangles per cell, including the NE–SW diagonal. East and north map to scene X and negative Z. The player follows this surface and the chase boom checks the intervening triangle edges for clearance. The same surface carries the replay path. The full-resolution core and survey accuracy need separate checks. Slopes under a box can leave corners unsupported.

A pick identifies a group of twelve triangles in GLB order. The full source ID, including any component suffix, joins that box to one gameplay kit. Switch on archetype colours to see the five families. For a repeatable inspection, search `way/1589185565`. This commercial workshop has 133.23 m², two estimated floors, one door, five windows, two tools-zone anchors, a 0.670 score and a 6.66 kW roof estimate. Compare its opening burden to a ruin and the courtyard at `relation/2087998`. The box cannot show courtyard holes, reachable doors or interior clearance. Those remain trial-cell checks.

Q011 / Q170 · Compare the same slope at noon, twilight and midnight in clear weather and fog. The lighting and Mistral presets illustrate visibility. Wind physics, rain accumulation, dark adaptation and perception tuning remain separate experiments. [Offline and browser evidence](../../roadmap/KPI_SCORECARD.md).

## Package 14 · Where the pilot changes underfoot

Q001–004/Q011/Q054/Q087 · The [compiled layer](../../data/gemenos_pilot/ecology_zones.json) covers the entire proposed surround. Each 4 × 4 m cell has one outdoor footstep class. The core is the middle 500 × 500 cells. Counts below include the core in the surround. These are inferred game materials. A path touching a cell can take precedence over its surroundings, so the counts cannot measure actual paved or wooded area.

| Surface | Surround cells | Core cells |
|---|---:|---:|
| Asphalt | 9,419 | 1,711 |
| Gravel trail | 35,144 | 10,561 |
| Limestone scree | 300,698 | 84,195 |
| Pine/garrigue | 359,433 | 85,468 |
| Forest floor | 243,825 | 66,008 |
| Urban paved | 48,878 | 0 |
| Stream bank | 2,603 | 2,057 |
| **Total** | **1,000,000** | **250,000** |

| Candidate by anchor | Surround | Core |
|---|---:|---:|
| [Water collection](../10-survival/design.md) | 20 | 16 |
| Farmland forage | 3 | 2 |
| Exposed ridges | 247 | 60 |
| [High-tier shelter clusters](../09-construction/design.md) | 57 | 1 |
| [Road and trail chokepoints](../08-vehicles/design.md) | 55 | 25 |
| Of those, vehicle candidates | 34 | 7 |

**R for M1** Compare Maison du Parc, the secondary-road crossing of Le Fauge and workshop `way/1589185565` with a separate village block. The core has roads but no urban-paved polygon cells. The workshop is a singleton and the named spring is just outside the eastern edge. Moving the polygon to gain more streets would also move the forest route. Review the [AOI trade-off](../OPEN_QUESTIONS_ANALYSIS.md) before expanding. Package 15 adds ecology inspection and the live Walk/Chase surface readout to the [viewer](../../tools/graybox_viewer/README.md). Compare the anchor with the [compiler lookup and CSV export](../../tools/world_compiler/README.md). Gameplay integration remains open.

## Package 22 · Accurate building shapes from BD TOPO and Overture · 2026-12-29

Hugues asked on 2026-12-29 whether Spawn's [earth (modded)](https://www.spawn.co/@spawn/earth-modded) could help. Its cities look accurate because they use real footprints, heights and roof or part tags snapped to terrain. Spawn runs a closed custom engine with no export to Unreal, so none of its geometry or code can be reused. The same inputs are available as open data, and this package uses them.

The [buildings_3d layer](../../data/gemenos_pilot/buildings_3d.json) keeps the 2,148 OSM footprint components already used by D-022, so every row joins [building_templates.json](../../data/gemenos_pilot/building_templates.json) by source ID. It adds:

- **Ground:** lowest and highest elevation of the compiled IGN RGE ALTI surround heightmap on the footprint. The base sits 0.3 m below the lowest ground.
- **Eave:** BD TOPO `hauteur`, which in this extract equals `altitude_minimale_toit − altitude_minimale_sol` for all 1,912 buildings that carry both, so it runs from the lowest ground to the lowest roof edge. The eave is placed at lowest ground plus that height. Where the uphill wall would be shorter than 2.2 m, the eave is raised to highest ground plus 2.2 m (428 buildings).
- **Roof rise:** BD TOPO `altitude_maximale_toit − altitude_minimale_toit` when at least 0.5 m, capped at 4 m because on slopes this span also includes the terrain drop. Otherwise a heuristic rise.
- **Roof type:** an Overture `roof_shape` tag when present. Otherwise a heuristic: churches gabled; roof span under 0.5 m flat; light-construction sheds and garages skillion; aspect ratio 1.6 or more gabled; the rest hipped.
- **Floors and usage:** BD TOPO `nombre_d_etages` (it tracks storeys: median height 4.6 m for 1, 6.4 m for 2, 9.8 m for 3), else the D-022 estimate; BD TOPO `usage_1` when not *Indifférencié*, else Overture class or subtype.

Matching: a BD TOPO or Overture footprint matches an OSM footprint when their intersection covers at least half of the OSM footprint; the candidate with the largest intersection wins, ties by source ID.

| Measure | Count |
|---|---:|
| Buildings (OSM components in the 4 × 4 km surround) | 2,148 |
| Matched to BD TOPO / Overture | 1,890 / 2,143 |
| Height from BD TOPO `hauteur` | 1,882 |
| Height from Overture | 6 |
| Height still the D-022 estimate | 260 |
| Roof type from an Overture tag | 1 |
| Roof type heuristic | 2,147 |
| Roof rise from BD TOPO roof altitudes | 1,149 |
| Flat / gabled / hipped / skillion | 399 / 748 / 733 / 268 |
| Floors from BD TOPO | 1,014 |
| Overture `building_part` features in the AOI | 0 |

Overture building parts and roof tags are effectively absent for this rural area, and OSM itself has one `roof:shape` tag here, so roof types are mostly inferred. Building parts could matter in denser towns later. The layer is metadata for graybox shells; D-022 interiors, kits and gameplay coefficients are unchanged. All rules are **R**.

Reproduce from cached extracts (kept outside Git, default `data/cache/gemenos_buildings/`):

```bash
PYTHONPATH=tools python -m world_compiler build-buildings-3d --sources /workspace/data-cache/gemenos_buildings
sha256sum data/gemenos_pilot/buildings_3d.json
```

The committed file hashes to `38272b784b58442ae7985f2aec310430144e619b62c6bb8d8c8ee5215eaf1254`. The [shell extrusion](../../tools/ue_importer/building_shells.py) turns each row into a closed mesh with walls and a flat, gabled, hipped, skillion or pyramidal roof, in UE centimetres. The [Editor entry point](../../unreal/Content/Python/import_building_shells.py) spawns them as GeometryScript dynamic meshes. It has only run against a mock `unreal` module on Linux.
