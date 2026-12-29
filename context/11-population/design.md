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
- A group that merges stays merged. Wildlife is not started. Human hostiles exist in the core since Package 16. Friendly people do not.
- UE has no infected actor and the UE seed does not start the director.

## Package 16 · Tactical infected and human hostiles · 2026-12-25

Code: [tactics](../../core/survival_core/include/survival_core/ai_tactics.hpp) · [tests](../../core/survival_core/tests/test_ai_tactics.cpp). All values are R. No question or decision status changed. The layer is off until a host starts it, and then infected behave as in Package 10.

### How the layers fit

| Layer | Scale | Decides |
|---|---|---|
| Director | Groups, kilometres | Where groups go, who arrives near the player |
| Simulation | Active infected, 50 ms | Sight, hearing, suspicion, walking |
| Tactics | Active infected and hostiles, 50 ms | Pace, calls, lunges, cover, fire, retreat |

Tactics run before the director listens, so a hostile's gunshot draws distant infected in the same step.

### Infected

They act alone and by instinct. They do not use cover, do not coordinate and are not afraid.

| State | Enters when | Does |
|---|---|---|
| Dormant | Nothing noticed | Stands or wanders its route |
| Investigate | A sound, a smell or a glimpse | Walks to it |
| Stalk | Suspicion 0.55 or more | Closes in at 60% pace, full pace once hunting |
| Pack alert | First moment of a hunt | Stops for 0.8 s. Infected within 25 m learn the place |
| Lunge | Hunting, within 10 m | Triple speed for 1.5 s, then at least 4 s of recovery |
| Stagger | 15 or more trauma in one step | Stops for 1.2 s |
| Crawl | A broken leg | 30% speed for good, never lunges or calls |

- **Memory.** A plain infected forgets in about seven seconds. With tactics it keeps searching the last place for about 30 more, while confidence fades from 1 to 0.
- **Calls do not chain.** An infected that answers a call does not call in turn during that hunt. Otherwise one sighting would wake a whole village.
- **Smell.** Close and downwind, a smell starts a search halfway to its source. It gives a direction, not a position. In a test, a bleeding player crouched in the dark at 20 m was noticed and an unhurt one was not. This keeps Q151 intact.

The lunge at 1.5 m/s base speed reaches 4.5 m/s, the player's sprint speed. Running early works. Running late does not.

### Human hostiles (Q158, solo only)

They protect themselves and work as a squad.

| State | Enters when | Does |
|---|---|---|
| Patrol | No known threat | Walks its route at 1.3 m/s, or stands guard |
| Alert | Heard something, or lost sight for 3 s | Goes to the last known place and looks around |
| Take cover | In a fight with cover within 25 m, or pinned | Runs to the nearest free cover facing the threat |
| Suppressive fire | In position | Fires at the player, or where the player was last seen |
| Flank left / right | A squadmate is already firing | Runs 70° around the threat, 8–20 m out, then fires |
| Reload in cover | Empty | Cover within 15 m if any, then 2.5 s |
| Retreat | Bleeding with a bandage, out of ammunition, or shaken | Cover farther from the threat, otherwise 30 m away |
| Self-bandage | Reached safety while bleeding | 4 s per bandage until the bleeding stops |

Order of priority: bandage, retreat, reload, pinned, fight, search, patrol.

**Squad roles.** The first able member fixes the player in place. The second goes left, the third right. If the first is pinned, reloading or down, the next takes over. A flanker already moving finishes the move. An early version turned back whenever the squadmate reloaded, and a test caught it.

**Sight and memory.** Hostiles see 80 m in good light through the same visibility rule as infected, so darkness, stance and weather matter equally. Walls supplied by the level block sight and fire. A spotter tells squadmates within 60 m. Memory lasts 20 s. After losing sight they fire at the old place for 3 s, then go and look.

**Suppression.** Rounds passing within 4 m add up. Closer, heavier and supersonic rounds count more.

| One round 1 m away, fired from 50 m | Suppression added |
|---|---:|
| 9x19mm | 0.20 |
| 5.56x45mm | 0.36 |
| .308 Win | 0.46 |

At 0.6 a hostile is pinned: it takes cover and stops shooting until the value falls to 0.3. It fades by 0.2 per second in the open and 0.4 beside cover. Suppression also makes their aim worse.

**Losses.** A fallen squadmate within 60 m adds 0.4 suppression and shakes the others. A squad of four holds after one loss. The last one left always runs.

**Aim.** Error grows with distance and suppression, and crouching or lying down makes the player a smaller target. After spotting the player they need 0.6 s to react. One hit in twenty is to the head, which a rifle makes fatal (Q069).

### Side by side

| | Infected | Human |
|---|---|---|
| Strongest sense | Hearing and smell | Sight and shared callouts |
| When shot at | Staggers, keeps coming | Takes cover, may flee |
| In numbers | Converge on one point | Split up and surround |
| When hurt | Crawls | Retreats and bandages |
| How to escape | Get out of sight, stay quiet, stay downwind of them | Break line of sight, move, keep them pinned |

### Saving and determinism

Snapshot schema 3 stores every timer, memory, role, cover point and the random state. In the test, a fight between a player, four hostiles and infected ran for 3,000 steps twice. One copy was reloaded 120 times, 12 of them from disk. Both stayed byte-identical.

### Gaps

- Movement is a straight line. The host must supply navigation once hostiles have bodies in UE.
- Infected still see through walls, and hostiles and infected ignore each other.
- A staggering infected within reach can still claw.
- Hostile weapons never jam. Hostiles wear no armor and drop nothing when they fall.
- No UE pawn exists. `USurvivalCombatComponent::Threats` gives position, heading and state for one.
- Friendly people, factions, traders and companions (Q158–Q164) are not started. Public multiplayer keeps its rule of no human NPCs (D-012).

### Open question

- **Q229 (O)** — Should infected and human hostiles fight each other? It would let a player lure one into the other, which suits stealth. It also makes encounters harder to balance. Today they ignore each other.

## Package 18 · Contacts and standing · 2026-12-26

Code: [ledger](../../core/survival_core/include/survival_core/world_ledger.hpp). All values are R. Q160 and Q163 stay P. This is the bookkeeping for contacts. No faction, name or story has been written, and no friendly person exists in the world yet.

A contact is one survivor or one faction. The player learns of it by radio. Solo and possibly co-op only, since public multiplayer has no human NPCs (D-012).

| Standing | Band | Effect today |
|---|---|---|
| -100 to -60 | Hostile | Cannot accept its offers |
| -59 to -20 | Wary | None |
| -19 to 19 | Neutral | None |
| 20 to 59 | Friendly | None |
| 60 to 100 | Trusted | None |

- Finishing work raises standing. Letting accepted work run out may lower it, by an amount set per contract. The default is zero.
- Ignoring or declining an offer changes nothing, even after accepting.
- The host can change standing for other reasons, such as trade or violence, through `adjust_standing`.
- Standing does not fade with time, and contacts do not influence each other.

### How it could connect later

| Topic | Hook already there | Missing |
|---|---|---|
| Hostile squads (Package 16) | Standing band | A link between a squad and a faction |
| Traders (Q164) | Contact, standing | People, routes, prices |
| Companions (Q161) | Contact | Everything else |
| Infested buildings | Building status | The director does not set or read it |

### Open question

- **Q232 (O)** — Should running out of time on accepted work cost standing? The system supports it and the default is no cost. A cost makes promises matter. It also adds pressure to a sandbox.

## Package 20 · Hits on the player · 2026-12-26

No behaviour of infected or hostiles changed. What their hits do did:

- Claws and hostile rounds now meet the [armor](../06-combat/design.md) the player wears before they wound.
- Claws make the dirtiest wounds when the optional [infection rule](../10-survival/design.md) is on.
- Healing applies to the player only. An infected with a broken leg still crawls for good, and hostiles still rely on their bandages.

## Package 14 · Corridor tests without a spawn commitment

Q147/Q149–154 · [Gémenos metadata](../../data/gemenos_pilot/manifest.json) groups 257 high-tier D-022 sites into 57 neighbourhoods. Eighteen contain one building each and the largest contains 26. The only core cluster is the lone workshop. Compare it with a multi-site village cluster before treating shelter density as an encounter predictor. The [55 chokepoints](../08-vehicles/design.md) include 22 water crossings and 33 road junctions. These locations suggest approaches to inspect. They establish no spawn counts or navigable paths.

**R for M3** Author a short patrol either side of the Le Fauge road crossing and another on a foot-only crossing. Verify navigation before placing waypoints. Hold distance, stance and weather fixed while comparing a gravel approach with forest floor. Then replay with rain and vehicle noise. Record investigation, last perceived position and return to patrol after save/load. [Simulation](../../core/survival_core/src/simulation.cpp) follows 2D waypoints, hears supplied events and checks sight cones. It has no terrain occlusion, route planner or ecology reader. The 32-agent standalone case cannot answer K11 in a rendered scene.

Keep Q152 intact. The [shelter damage API](../../core/survival_core/include/survival_core/shelter.hpp) accepts a host-reported infected source, which does not give agents door or window actions. M6–M7 migration, distant groups and wildlife need their own continuity tests. Q153 remains deferred.
