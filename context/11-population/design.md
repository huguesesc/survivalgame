# Infected, wildlife, human NPCs
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q147 | Behavioural types | C | Distinct types by area; higher-risk/high-value areas may have faster/scarier/smarter infected, encouraging emergent cooperation. |
| Q148 | Origin | C | Infected humans, not supernatural. |
| Q149 | Independent movement | C | Wander through map. |
| Q150 | Groups | C | Mostly small groups; loners and occasional large hordes. |
| Q151 | Night danger | C | Night visibility reduced, infected more light-sensitive; unlit quiet/prone players should sometimes be missed nearby. |
| Q152 | Doors/windows interaction | C | No infected interaction with doors/windows or environmental objects for now. |
| Q153 | Clear-area depletion | D | Policy later. |
| Q154 | Migration | C | Populations migrate across map over time. |
| Q155 | Deterioration | P | Solo perhaps, low priority. |
| Q156 | Persistent wildlife | C | Yes. |
| Q157 | Predators | C/P | Possible threats, not central. |
| Q158 | Friendly/hostile human NPCs | C | Solo (and potential co-op world), no human NPCs in public multiplayer. |
| Q159 | Autonomous survivor activity | P | Worth checking feasibility. |
| Q160 | Factions | P | Later narrative design, solo. |
| Q161 | Companions | C/P | Recruitable, squad-style interactions desired. |
| Q162 | Companion needs | C | Responsible for own food, equipment, shelter; avoid player micromanagement. |
| Q163 | Memory/reputation | P | Cool if feasible; later. |
| Q164 | Traveling traders | C | Travel between settlements, solo. |

R: persistent region population count/seed, cheap migration plus detailed spawning nearby, tiered AI. Start with one infected archetype and basic hearing/sight/light tests; add distinct groups only when simulation verified. Human NPCs later provide solo activity and exercise future shared action contracts.

## Package 3 experiment · 2026-12-18

Q149–154 · A 32-agent test exercises persistent waypoints, last perceived positions, suspicion and save continuation. Group behavior, distant simulation and population policy remain separate work. [Linux evidence](../../roadmap/KPI_SCORECARD.md).

## Package 14 · Corridor tests without a spawn commitment

Q147/Q149–154 · [Gémenos metadata](../../data/gemenos_pilot/manifest.json) groups 257 high-tier D-022 sites into 57 neighbourhoods. Eighteen contain one building each and the largest contains 26. The only core cluster is the lone workshop. Compare it with a multi-site village cluster before treating shelter density as an encounter predictor. The [55 chokepoints](../08-vehicles/design.md) include 22 water crossings and 33 road junctions. These locations suggest approaches to inspect. They establish no spawn counts or navigable paths.

**R for M3** Author a short patrol either side of the Le Fauge road crossing and another on a foot-only crossing. Verify navigation before placing waypoints. Hold distance, stance and weather fixed while comparing a gravel approach with forest floor. Then replay with rain and vehicle noise. Record investigation, last perceived position and return to patrol after save/load. [Simulation](../../core/survival_core/src/simulation.cpp) follows 2D waypoints, hears supplied events and checks sight cones. It has no terrain occlusion, route planner or ecology reader. The 32-agent standalone case cannot answer K11 in a rendered scene.

Keep Q152 intact. The [shelter damage API](../../core/survival_core/include/survival_core/shelter.hpp) accepts a host-reported infected source, which does not give agents door or window actions. M6–M7 migration, distant groups and wildlife need their own continuity tests. Q153 remains deferred.
