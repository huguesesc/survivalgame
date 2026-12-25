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
2. Director listens to queued sounds, muffled indoors
3. Needs and body temperature
4. Search and crafting jobs
5. Bleeding
6. Clock, infected senses and movement, tracks
7. Director movement, hand-over and attacks
8. Weather for the next step

### Save format

Snapshot schema 2 adds weather, loot, crafting and director. A schema 1 save still loads, with those four idle. This was checked with a save written by the Package 9 code. Older builds cannot read schema 2.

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
