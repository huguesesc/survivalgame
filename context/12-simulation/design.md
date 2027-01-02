# World time, weather, biomes
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q165 | Offline evolution | C | Solo world evolves while game runs only. |
| Q166 | Day length | O | Wants recommendation. |
| Q167 | Seasonal cycles | P/O | Desirable; choose cadence after gameplay; no fixed cycle yet. |
| Q168 | Winter effects | C | Significantly changes survival; regional differences. |
| Q169 | Snow | C | Accumulates and melts. |
| Q170 | Rain effects | C | Rain/fog, wetness, collection and visibility. |
| Q171 | Storms | C | Occasional major weather effects. |
| Q172 | Frozen/flooded water | P | Occasionally; flooding technically complicated, investigate later. |
| Q173 | Damaged infrastructure | C | Electricity and water partially functional, repairable. |
| Q174 | Resource depletion | D | Policy deferred. |
| Q175 | Restore infrastructure | C | Yes, local scale. |
| Q176 | Overgrowth | C/P | Gradual over long intervals; technical implementation later. |
| Q177 | Regional shortages | P | Solo simulation experiment. |
| Q178 | Random starting conditions | P | Particularly different multiplayer regions; solo undecided. |

Cross-cutting: footprint and tire-track signals should vary by biome, moisture, snow, surface, weather and decay. Persistent meaningful tracks can be time-limited, not unbounded geometry.
R: initial solo day 120 real minutes (about 80 daylight/40 dark on an illustrative balanced day; vary by season/latitude). Test 60/120/180-minute presets, sleep skip for solo only. Start with a configurable time/weather clock and two biomes/surface types; seasons later, potentially 7–14 in-game days per season as an experiment, not final balance. Public server clock independent and consistent across players. Avoid weather simulation that makes low PC graphics give competitive advantage.

## Package 3 experiment · 2026-12-18

Q165–171 · The standalone clock tests 60/120/180-minute profiles and weather-dependent signals. D-019 remains R and Q166 open. The 120-minute default uses an illustrative equal day/night split for this test only. [Linux evidence](../../roadmap/KPI_SCORECARD.md).

## Package 10 experiment · 2026-12-25

Code: [weather](../../core/survival_core/include/survival_core/weather.hpp) · [session](../../core/survival_core/include/survival_core/session_snapshot.hpp) · [scenario](../../core/survival_core/tools/headless_slice.cpp). Values are R. Q166 stays open, D-019 stays R and Q167 stays P/O.

### Seeded weather

| Spell | Typical length, game hours | Main effect |
|---|---:|---|
| Clear | 2–6 | Full light. One in four brings a mistral at 12–18 m/s and up to 3 °C colder |
| Overcast | 1–3 | Weaker sun, smaller day and night difference |
| Rain | 1–3 | Wetness, sound masking, prints wash out |
| Fog | 1–3 | Visibility down to about a third |
| Storm | 0.5–1.5 | Strong rain and wind |

Conditions blend towards each new spell over about half a game hour. The same seed always gives the same weather. A host can force a spell, after which the sequence continues.

Air temperature runs from about 8 °C at 06:00 to 24 °C at 15:00 on a clear day. Sun height uses Gémenos's latitude at an equinox. Seasons and snow are not modelled. Weather stays off until a host starts it, so older sessions behave as before.

### Order inside one 50 ms step

1. Shelter power, food age and generator sound
2. Tactics: infected minds, hostile decisions and fire, since Package 16
3. Director listens to queued sounds, muffled indoors
4. Needs and body temperature
5. Search and crafting jobs
6. Weapon handling, since Package 16
7. Bleeding, then healing and infection of the player if switched on, since Package 20
8. Clock, infected senses and movement, tracks
9. Director movement, hand-over and attacks
10. Weather for the next step
11. World ledger, since Package 18

Hits in steps 2 and 9 go through worn armor before they wound.

### Save format

| Schema | Since | Adds |
|---|---|---|
| 1 | Package 8 | Inventory, simulation, combat, vehicles, shelters, physiology |
| 2 | Package 10 | Weather, loot, crafting, infected director |
| 3 | Package 16 | Weapon handling, tactics |
| 4 | Package 18 | World ledger |

Every older schema still loads, with the missing parts idle. Older builds cannot read a newer schema. Package 20 stays on schema 4 and writes its [medical fields](../10-survival/design.md) only when they are in use.

### The 60-minute run

`survival_headless_slice` plays 3,600 simulated seconds, 72,000 steps, with no rendering. It uses the 60-minute day preset to fit a full day and night. That preset is a test choice, not a proposal for Q166.

| Time | What happens |
|---|---|
| 04:00 | Clean the weapon, craft a bandage, cross to the barn unseen |
| Dawn | Start the generator, board and reinforce a window, make water |
| Morning | Search three hamlet buildings, craft a splint |
| Midday | Drive up the valley, search four places, force a door, fight |
| Afternoon | Return on a damaged tire, patch it, rest |
| Dusk | Search two buildings by flashlight as a storm arrives |
| Night | Repair the window, board the door, mend clothing, wait |

Every 180 s the session is saved to disk and replaced by the copy read back. A second run saves at the same moments but never reloads. The final state and the full trace of both runs must be identical. Reloads fell during crafting, searching, driving and with infected nearby.

Each step also checks need and temperature limits, map bounds, battery and fuel limits and the infected count. At the end every accepted inventory command is replayed from the opening stock and must give the same items.

`--trace-out <path>` writes one JSON file with a sample every 5 s, all events and a summary. Coordinates are metres from the pilot centre in EPSG:2154. The route follows mapped roads, tracks and paths. Heights are interpolated between points sampled from the pilot terrain.

### Limits

- The survivor follows a script. It shows that the systems work together, not that the game is fun. K15 still needs Hugues to play.
- The route includes mapped footpaths. Nobody has checked that a truck fits.
- The run did not include fog or sleep. Other tests cover them.
- The exact trace was compared on one Linux toolchain only. MSVC may round differently and change the fight.

## Package 13 · 24-hour soak · 2026-12-25

Code: [scenario](../../core/survival_core/tools/soak_24h.cpp) · [test](../../core/survival_core/tests/test_soak_24h_stability.cpp). `survival_soak_24h` plays 86,400 simulated seconds, 1,728,000 steps, without rendering. It uses the 120-minute test day, which gives twelve full days and nights. D-019 stays R and Q166 stays open.

### One game day, repeated twelve times

| Time | What happens |
|---|---|
| 05:00 | Crouch unlit past an infected to the barn and search it |
| Morning | Damage and repair both barricades, reinforce them, dress a cut, run the generator, make water and bandages, clean and mend, search two hamlet buildings |
| Midday | Drive to one of four valley stops, search, carry the finds back, patch the tire |
| 19:00 | Short patrol by flashlight, sprint home |
| 22:00 | Sleep until 05:00 |

Each building holds one new search place per visit, so food arrives daily without any respawn rule. Q086, Q101 and Q174 stay deferred.

### What is checked

| How often | Check |
|---|---|
| Every step awake, every game hour asleep | Needs, body, weather, light and position are finite and in range. Battery and fuel are not negative. Infected are neither created nor lost. Queues, tracks, groups and active infected stay within limits |
| Every 300 s | All accepted item commands, replayed on separate books, give the same items. Item weights equal container weights. A remote replica updated by deltas equals the authority. The save writer refuses NaN and infinity, so this covers every saved number |
| Every 1,800 s | Atomic save to disk, load, and equal digests |
| At the end | The run with 48 reloads equals a run without reloads, at every checkpoint and in the final bytes |

### Result on Linux

| Measure | Observed |
|---|---|
| Wall clock | 5.26–5.31 s for the reloaded run in three trials, including all checks and saves |
| Throughput | 16,259–16,437 simulated seconds per real second, about 3.1 µs per step |
| Air temperature | 6.7 to 24.0 °C |
| Light | 0.015 to 1.0 |
| Weather | All five states |
| Work done | 48 searches, 12 truck trips over 23.0 km, 9.9 km on foot, 24 barricade repairs, 84 hours slept |
| Fighting | 88 suppressed shots, 19 of 54 infected down, no wound from infected |
| Peaks | 2 queued sounds, 939 of 1,024 tracks, 12 groups, 7 active infected, 26 noise heat cells |
| Final save | 150,556 bytes, 81 item records, 1,109 ledger entries |

Throughput measures the rules alone. It says nothing about frame rate in UE.

### What the soak taught us

- **Wounds never heal by default (Q227, O).** Injury damage only adds up. About twelve hits to the torso end any survivor, however well treated. Package 20 adds optional healing. See [survival](../10-survival/design.md).
- **Loud guns snowball.** With unsuppressed shots the scripted survivor died on the first day. The final script uses the suppressed level and careful aim, and was tuned until the survivor lived. It shows that the systems stay stable, not that twelve days are balanced.
- **Bleeding kills quickly.** Four infected hits drained all blood in minutes once bandages ran out.
- **A blackout pauses the bench with no time limit.** The script gives up after twice the normal time. A player interface needs a visible pause and a cancel.
- **The command ledger never shrinks.** It grew by about 46 entries per hour here. That is harmless for a day. It needs a pruning rule before saves that last for months.
- The survivor is scripted and the exact result was compared on one Linux toolchain only. MSVC may round differently and change a fight.

## Package 18 · World ledger · 2026-12-26

Code: [ledger](../../core/survival_core/include/survival_core/world_ledger.hpp) · [tests](../../core/survival_core/tests/test_world_ledger.cpp). Values are R. Q086, Q101 and Q174 stay D. Q166 stays O.

### Who owns what

The inventory, loot, shelter, vehicle and combat worlds stay the authority. The ledger runs last in each step and copies what they hold. It owns only what no other world knows: timestamps, building status and owner, wear, contacts, contracts, clues and the journal. If a copy and a live world ever differ, the next step corrects the copy.

Time is counted in whole game minutes since the first midnight. The ledger uses no wall clock and no random numbers. The world changes only while the game runs (Q165).

### Refilling looted places

This is an experiment for the deferred questions, not an answer. It is a DayZ-inspired idea of slow, scarce return with original values. Without a started ledger, nothing refills, as before.

| Rule | Default |
|---|---:|
| Full game days without anyone taking something | 7 |
| Distance the player must keep | 200 m |
| Stock returned to the region, per category | 10% of its opening stock, rounded up |
| Region limit | Never above its opening stock |

- Only an **emptied** place can refill. One leftover item, or something the player stores there, prevents it for good.
- Taking anything restarts the wait. Adding something does not.
- A refilled place must be searched again. It gives different finds, fixed by the seed.
- A poorer region gives less, because finds still depend on its remaining stock.
- `refill = false` turns it off. The other three values are settings too.

At the 120-minute test day, seven game days are 14 hours of play.

### Wear

Every recorded building gains 0.002% wear per game hour, or 0.02% in a storm. An owner halves it. A quiet year without storms adds about 18%, or 9% with an owner. Wear has no effect yet (Q233).

### Saving

- Schema 4 adds one document, `world_ledger`. Schemas 1, 2 and 3 load with the ledger idle. A schema 3 save written by the Package 16 code was loaded, started and saved again. Older builds cannot read schema 4.
- A refilled place stores how often it reopened. Places that never did keep their old format.
- The loader refuses unknown references, dates in the future, shared vehicle parts, values out of range, and a journal that does not match the discoveries.
- In the test, nine game days with 18 disk reloads ended byte-identical to an uninterrupted run. The 60-minute and 24-hour runs do not start the ledger, and the 60-minute trace is unchanged.

### Gaps

- Search places are not tied to buildings, so a place inside the player's own claimed house can refill.
- Fuel stations are not modelled (Q101). Regions do not affect each other (Q177).
- Starter batteries are not modelled. Parked vehicles lose no charge or fuel. Tire and engine damage are recorded but do not change driving.
- Nothing is ever forgotten. The ledger grows with the places the host adds.

### Open question

- **Q230 (O)** — Should looted places ever refill in solo? Options: never, slowly as in this experiment, or only through events such as a supply drop. This would settle Q086 and Q174 for solo.

## Package 20 · Scenario options for the long runs · 2026-12-26

Code: [options](../../core/survival_core/tools/headless_slice.hpp) · [test](../../core/survival_core/tests/test_medical_recovery_and_armor.cpp). The 60-minute and 24-hour runs accept a `Scenario`:

| Option | Default | Effect |
|---|---|---|
| `medical` | No healing, no infection | Any [medical rules](../10-survival/design.md) |
| `armored` | Off | Vest and helmet worn, five antiseptics and five courses of antibiotics in the pack |
| `handling` | Off | Shots use the real weapon rules with a suppressor, including spread, drop, jams and reloads |

With the defaults, the 60-minute trace is byte-identical to Package 18. So is the final state of both runs, apart from five new entries in the item table.

The test plays five one-hour scenarios and one 24-hour scenario twice each, with and without disk reloads. All six pairs ended identical. A seventh run repeats the 24 hours with the default medical rules for comparison.

**Slots matter.** The first armored run failed because vest, helmet and medicines filled the rig, so a craft had nowhere to put boiled water. The script now carries the medicines in the pack. A player will meet the same limit (Q236).

The options are set in code. The command line tools always play the default.

## Package 14 · Static exposure and time

[Water and ridge tags](../10-survival/design.md) supply possible inputs for a future weather response. No elapsed time, depleted stock or season is stored in the layer. The [core](../../core/survival_core/src/simulation.cpp) models Storm where the [viewer](../../tools/graybox_viewer/README.md) offers Mistral Wind. Compare the shared presets before mapping their effects. [Q166 trials](../OPEN_QUESTIONS_ANALYSIS.md) keep the running solo clock separate from replay time and leave Q167/Q174 open or deferred.
