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

## Package 14 · Static exposure and time

[Water and ridge tags](../10-survival/design.md) supply possible inputs for a future weather response. No elapsed time, depleted stock or season is stored in the layer. The [core](../../core/survival_core/src/simulation.cpp) models Storm where the [viewer](../../tools/graybox_viewer/README.md) offers Mistral Wind. Compare the shared presets before mapping their effects. [Q166 trials](../OPEN_QUESTIONS_ANALYSIS.md) keep the running solo clock separate from replay time and leave Q167/Q174 open or deferred.
