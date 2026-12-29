# Decision register (v0.2)

Owner decisions summarized from the questionnaire on 2026-12-17. The original 220 question IDs are recorded one time in the topic files linked from [context index](README.md); see those rows for conditional/deferred details. Status meanings in index. Record changes with date, old/new position and owner vs recommendation in CHANGELOG.md. These cross-topic D IDs are stable; add new IDs rather than recycling them.

| ID | Status | Decision / source | Milestone |
|---|---|---|---|
| D-001 | C | First-person body-camera-inspired realism, comfort and good FPS; Q057–068, Q209 | M1 |
| D-002 | C | Single-player first, future public multiplayer and private co-op; separate authority/UI/persistence; Q192–194 | M0–M8 |
| D-003 | C | Controller inclusive, keyboard/mouse initial PC; same game logic, input-specific presentation; Q029–040 | M1–M2 |
| D-004 | C | Fast immersive terminal/inventory; no power lockout of core inventory, minimal HUD; Q013–028 | M2 |
| D-005 | C | Weight/volume without punishing exploration; nested logistics and free base occupation; Q083–097, Q116 | M2–M5 |
| D-006 | C | Darkness, light, noise, weather and tracks carry gameplay consequences; Q041–056, Q165–178 | M3 |
| D-007 | C | Persistent world state and meaningful changes; Q076, Q090, Q116–130 | M2–M6 |
| D-008 | C | Realistic fictional combat, selected destructible material interactions; no arcade hit/kill markers; Q069–082 | M4 |
| D-009 | C | Vehicle cargo, fuel/energy economy and quiet mobility; Q098–115 | M5 |
| D-010 | C/P | Gémenos–Sainte-Baume approved as initial pilot; larger Marseille region or other world (e.g. Montréal) still conditional; exact polygon not chosen; Q001–012 | M0–M1 |
| D-011 | C | Collapse ≥1 year prior, mostly intact infrastructure, fear + beauty, environmental storytelling; Q008–012 | M6+ |
| D-012 | C | Infected hearing/vision, persistent migration, solo human NPCs and multiplayer without human NPCs; Q147–164 | M3/M6 |
| D-013 | P | Tablet starter/solar and optional upgraded device, paper journal, GPS, glow/stealth; Q013–024 | M2 |
| D-014 | C | Public multiplayer PvP, diegetic group recognition and communications; co-op uses a distinct world/ruleset; Q192–202 | M8+ |
| D-015 | C/P | Solo saved worlds/reload/sleep; later multiplayer rules distinct; Q133–146, Q165, Q193 | M3/M6 |
| D-016 | C | Prioritize good FPS and visual realism; PC now, optional console later; Q209–211 | All |
| D-017 | R | Unreal-first candidate, validate engine/plugin version and costs; M0 evidence before commitment. | M0 |
| D-018 | C/P | Gémenos pilot accepted by owner on 2026-12-17; multi-scale AOI sizes and exact boundaries remain proposed. | M0/M1 |
| D-019 | R | 120-minute test day, solo sleep, tunable clock; Q166 remains open. | M3 |
| D-020 | R | Revised: distinct electronic apps but a single canonical physical inventory screen; no layout switch for battery state. Context hints never override explicit action. | M2 |
| D-021 | C | One inventory interface regardless of power; exact visual presentation may be non-diegetic and is deferred; Q025, Q221. | M2 |
| D-022 | C | Reusable footprint-scaled building/interior templates with purposeful variation, acceptable repetition; Q007. | M1/M6/M7 |
| D-023 | C/P | Practical initial survival-game fidelity, later substantially higher visual polish where feasible; avoid AAA-quality requirement for all world assets. Q209/218. | M1/M6/M7 |
| D-024 | C | Detailed controller button/layout decisions later; preserve input abstraction and basic viability testing from early milestones. | M1/M2 |
| D-025 | C | Initial versions support toggling between the first-person bodycam and a third-person over-shoulder/chase view. Owner, 2026-12-25: "I'd like in the initial versions to be able to toggle 1st and 3rd person." Extends D-001. D-003 and D-008 apply in both views. | M1 |
| D-026 | R | Package 22: use IGN BD TOPO® (Licence Ouverte 2.0) as the preferred building height, floor and roof-altitude source for Gémenos, with Overture Maps (ODbL) as secondary; keep OSM footprints as the D-022 join key. | M0/M1 |
| D-027 | P | Package 22: roof types are inferred by heuristic where no source tags them (2,147 of 2,148 here); owner review of roof style mix for Provence (gabled/hipped clay tile) pending. | M1/M7 |

## Open / deferred design queue
- **Raised by agents, all open:** Q221–Q236. See the [list in the index](README.md#open-questions-raised-by-agents). None is a decision.
- **Now:** Q001–004 AOI exact polygon (pilot area accepted; full-world setting open); Q013–020 device origin and stealth interface; Q221 unified inventory presentation; Q029/031/036/040 menu interaction experiments (layout details deferred); Q062 interaction cancellation; Q097 weight feel; Q166 time cadence; Q215 tuning approach.
- **Prototype tuning:** Q070 and Q235 loot, firearm, armor and medicine availability (fictional balancing), Q078 shared damage, Q098–103 vehicle prevalence and energy, Q119 physical delivery, Q137 medical depth with Q227 healing and Q234 infection, Q153–155 population policies, Q167 seasons.
- **Later:** loot respawn/depletion Q086/Q101/Q174, with Q230 for solo; narrative Q179–190, building destruction Q079; NPC factions/companions Q159–164; full multiplayer decisions Q037–039/Q195/Q197/Q203–207; community maps/editor/SDK Q212–216.
- All unspecified details remain open even if the broad feature is confirmed. No approved engine version, region polygon, map capacity, day-length, weight tuning, release date or monetization.
