# Single-player, progression and purpose
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q179 | Main storyline | D/P | Possibly, after gameplay foundation. |
| Q180 | Initial objective | O | Not fixed; narrative opening later. |
| Q181 | Optional NPC missions | C | Yes. |
| Q182 | Endless survival/completion | P | Likely indefinite survival; story possibilities. |
| Q183 | Multiple endings | P | Likely, if story later. |
| Q184 | Collapse mystery | D/P | Explore later. |
| Q185 | Starting supplies | P | Probably little/nothing, reconcile with starter tablet narrative. |
| Q186 | Background/occupation | D | Not relevant now. |
| Q187 | Difficulty | P | Adjustable solo potentially; not individualized public multiplayer. |
| Q188 | Creative mode | D | Later. |
| Q189 | Hardcore permadeath | D | Later. |
| Q190 | Multiple worlds | D | Build one world first. |
| Q191 | Modding/scenarios | P | Early data-driven tuning and custom scenarios useful; full modding later. |

R: no campaign commitment in first prototype. Minimal emergent objective loop: find supplies, secure shelter, survive night, transport loot, restore power, save/reload. Add story after playtests; provide data-driven tuning presets and dev-only scenario/config tools without committing to a public mod SDK.

## Package 11 · Reading one solo hour · 2026-12-25

Q179–185/Q191 · The [review trace](../../tools/graybox_viewer/sample_trace_60m.json) follows a seeded Gémenos scenario. It offers a repeatable way to inspect travel, exposure and logistics while the narrative opening, starter supplies and difficulty remain open. Its 60 minutes measure scenario duration. Q166 day length remains open.

| Replay time | Review task |
|---|---|
| 00:00 | Note the shelter location and initial carried load of 3.018 kg. |
| 10:40 | Jump to the first vehicle departure. Compare the route scale and the change in travel speed with the walking segments. |
| 18:20 | Jump to the encounter. Compare its location with the player marker and read thirst, fatigue and 4.928 kg carried. No combat outcomes are called out. |
| 60:00 | Check the return to shelter, 13.340 kg carried and the final fatigue level. Scrub backward to compare earlier loads. |

The compact projection keeps movement and inventory transitions from the sampled export. Interpolated vitals illustrate trends between snapshots. Static event locations remain visible for route comparison, including future stops. Equipment identity, conservation, AI reactions and save integrity require separate authoritative checks. The viewer cannot alter the session or prove M6 playability. [Evidence and remaining gates](../../roadmap/KPI_SCORECARD.md).

## Package 14 · What survives a restart

Q185/Q190–191 · The [standalone snapshot](../../core/survival_core/src/session_snapshot.cpp) groups inventory, simulation, combat, vehicles, shelter and physiology for one session. The separate [disk adapter](../../core/survival_persistence/src/atomic_save.cpp) provides slot and backup handling. These six systems do not imply six save worlds. The browser trace cannot be resumed as a save. A packaged restart still needs to demonstrate that revisiting a compiled site preserves player changes.
