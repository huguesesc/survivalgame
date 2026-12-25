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

## Package 10 experiment · 2026-12-25

Code: [director](../../core/survival_core/include/survival_core/ai_director.hpp). Values are R. Q153 stays D and Q155 stays P.

### Two levels of detail

| | Distant group | Active infected |
|---|---|---|
| Update | Once per second | Every 50 ms |
| State | Position, goal, count, interest | Senses, route, wounds |
| Limit | 1,000 groups | 25, matching the K11 target |
| Change | Splits into individuals within 70 m of the player | Rejoins a group beyond 120 m once calm, or beyond 300 m |

The population is finite. The count of living and downed infected always equals the starting count, checked every step in the tests. Nothing respawns. That is the simplest test rule, not an answer to Q153.

### Movement of groups (Q149, Q150, Q154)

- Calm groups wander 150–400 m at a time at 0.5 m/s, inside the map.
- Sound, scent or remembered commotion gives a group a goal and speeds it up to 1.6 m/s.
- Alerted groups that meet within 20 m merge. Twelve or more count as a horde.
- Loud events leave heat on a 100 m grid that halves every five minutes. Calm groups drift towards the strongest nearby.

### How far sound carries to a group

A 130 dB gunshot reaches about 1.3 km in clear, calm air. The truck at 8 m/s reaches about 170 m. A generator reaches about 35 m from inside a building and about 140 m in the open.

### Fixed in this package

Infected forgot a sound within about seven seconds. Groups also lost their goal when they split up near the player, so they stopped about 70 m short. The last sound heard is now the route they walk once suspicion fades. Two tests failed without each half of the fix.

### Gaps

- One infected type only. Q147 needs several.
- No walls or pathfinding. Infected walk in straight lines.
- A group that merges stays merged. Wildlife and human NPCs are not started.
- UE has no infected actor and the UE seed does not start the director.
