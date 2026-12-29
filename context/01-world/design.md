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
