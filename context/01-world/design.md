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

## Package 17 · pilot import evidence · 2026-12-25

Q001–007 and D-010/D-018/D-022 retain their status. The [UE importer](../../tools/ue_importer/README.md) preserves footprint scale, source ID and seeded variation when assigning the new reusable gameplay template. Real-world labels and polygons do not describe private interiors. Shelter, water and road markers are planning aids. No marker grants ownership, potable water or a passable route.

The read-only Package 15 bundle produced 2,148 building placeholders, 57 shelter clusters, 20 water points and 55 chokepoints in the surround mock. The core retained 42 buildings and 1, 16 and 25 markers respectively. The DataTables cover the surround in either case. The checked-in legacy pilot still works without the optional layers. Raw-source replay, independent control points, actual terrain import and distribution review remain separate gates. See [technical details](../15-technical/design.md) and [evidence](../../roadmap/KPI_SCORECARD.md).
