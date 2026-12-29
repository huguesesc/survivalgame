# Context change log

## 2026-12-17 — Design baseline v0.1
- Owner completed broad responses to the original 220-question interview. Topic ledgers Q001–Q220 capture each question and user direction (normalized, not a verbatim transcript). New ideas captured: regional real-data recreation, tracks/biomes, energy and contextual terminal, paper sketch journal, different vehicle storage zones and quiet transport, genuine night/dark interiors, difficulty modes and public/solo distinctions.
- Decisions D-001–D-016 summarize user direction; D-017–D-020 are assistant recommendations only.
- Geodata feasibility study created with exact-source links, arithmetic storage scenarios and candidate regions; no download or world build yet.
- Roadmap M0–M9, KPI targets, evidence rules, risks and next tasks initialized. No milestones besides documentation baseline claimed complete.

Template for each subsequent decision update:
- Date / source / question ID / decision ID
- Previous position (or new)
- New position and status (C/P/D/O/R)
- Rationale/owner wording and affected milestones
- Evidence or experiment, remaining unknowns

## 2026-12-17 — Owner refinement v0.2
- D-010/D-018 (Q001–004): prior assistant-proposed Gémenos pilot is now owner accepted; exact AOI and ultimate full world still open. Montréal raised by owner as comparison. The assistant found municipal textured LOD2 and terrain datasets; comparative research added, no switch of pilot.
- D-020/D-021 (Q025, new Q221): previous proposal allowed a physical gear fallback view differing from the tablet. Owner wants one physical inventory interface in all conditions; accepts some non-diegetic presentation; exact on-screen appearance deferred. Revised recommendation preserves same view when device unpowered.
- D-022 (Q007): use size-adapted reusable interior templates; some repetition fine, meaningful variation rather than unique buildings everywhere.
- D-023 (Q209/Q218): start with practical DayZ-like graphical ambition, selective higher realism later; Red Dead 2 is aspirational reference, not deliverable/asset copying.
- D-024 (Q029–040): defer detailed button layouts without deferring controller-compatible architecture.
- Research: native Unreal first-person rendering and official horror template, ALS/animation assets, MPFB, FreeMoCap, Arnis, OSM2World, CityGML/CityJSON and Montréal open data; license cautions retained. No downloads, compile, engine selection or perf benchmark.

## 2026-12-18 — Package 1 · M0 repository foundation and DEV-01 scaffold

- Added an uncompiled UE 5.5 trial scaffold (agent M0/DEV-01 proposal; D-017 remains R). The prior documentation-only baseline now includes [project sources and a Windows runbook](../unreal/README.md), read-only inventory and project-generation helpers, Git exclusions and line-ending rules. The subsystem documents the D-002/D-003 integration boundary. No gameplay or shared core implemented.
- Added [candidate provenance](../ASSET_PROVENANCE.md) and a [license review](../LICENSE_AUDIT.md). No third-party payloads imported. The requested 08-technical research path points to the existing 15-technical topic.
- [K19/K20 evidence](../roadmap/KPI_SCORECARD.md) records the limits of Linux static checks. Windows toolchain, Editor, packaged launch, performance and bounded tile work remain open. No decision or question status changed. D-017 remains R.

## 2026-12-18 — Package 2 · M0 / GEO-01

- Owner requested a real, bounded compiler experiment. Q001–004 / D-010 / D-018 previously had a pilot region and indicative sizes only. The [proposed concentric squares](../tools/world_compiler/aoi_gemenos.json) now specify both CRSs and remain **P/R**. No polygon or full-world decision changed.
- Q007 / D-022 previously described reusable templates. Six experimental types now scale to real footprints with seeded variants. Box geometry only. Interior choices remain open.
- Replaced the no-download research baseline with [five cached source records](../ASSET_PROVENANCE.md), a [compact review bundle](../data/gemenos_pilot/manifest.json) and [Linux checks](../roadmap/KPI_SCORECARD.md). The French Overpass mirror supplied the snapshot after two host failures. UE5, independent control points, release rights and runtime gates remain open.

## 2026-12-18 — Package 3 · M1–M3 standalone experiments

- Owner requested implementation of a [proposed C++20 core](../core/survival_core/README.md) following D-002. The prior baseline had a subsystem declaration and offline compiler only. The library separates semantic input, authoritative commands, physical projections, fixed-step simulation and schema 1 saves. No new dependencies, assets or engine integration.
- Q025/Q221, Q029–040 and Q089–090 now have Linux checks for one physical inventory across power states, shared actions, nested capacity and transaction invariants. D-020 remains R. The display, final bindings and Q097 weight feel remain open.
- Q041–054, Q149–154 and Q165–171 now have controlled light, sound, weather, track and infected experiments. Q166 stays open. D-019's 120-minute test profile and D-017 remain R. The D-010/D-018 polygon remains P/R. No owner decision status changed.
- [K07–K09 and K20 evidence](../roadmap/KPI_SCORECARD.md) records the clean Linux run and sanitizer limitation. M0–M3 remain open pending review, Windows/engine checks, physical controls and playable scenes.

## 2026-12-18 — Package 4 · Gémenos browser preview

- Added a [loopback viewer](../tools/graybox_viewer/README.md) for the existing GEO-01 terrain, layers, landmarks and D-022 building metadata. Recorded the pinned Three.js dependency in [provenance](../ASSET_PROVENANCE.md) and the [license audit](../LICENSE_AUDIT.md).
- Q025/Q221 · The JavaScript mockup keeps one physical inventory across power states. Restricted Tab to the focused canvas and left I available for native form input and editing. The preview runs independently of the Package 3 core.
- [Linux evidence](../roadmap/KPI_SCORECARD.md) covers 32 pytest cases, 3 CTest suites and a Chrome keyboard and inventory smoke test. No browser FPS, Windows/RTX or UE5 results. M0–M3 remain open. No design status changed. The D-010/D-018 bounds remain P/R, D-017/D-019/D-020 remain R and Q166/Q221 stay open.

## 2026-12-18 — Package 5 · M4 and M5 standalone experiments

- Owner requested extending the Package 3 M1–M3 [C++20 core](../core/survival_core/README.md) under D-002. Q075–077/Q082 and Q137 now have fictional penetration, component damage, localized wounds and treatment tests. D-008 remains C. No feedback UI added.
- Q089–090/Q093 and Q102–106/Q113 now have M2 consumption and cargo registration, vehicle economy, M3 hearing and schema 1 restore tests. D-007 and D-009 remain C. Coefficients and capacities are experimental. Q103 remains P, Q101 remains D and no decision or question status changed.
- Addressed review findings by checking the inventory revision on combat restore and the vehicle position before queuing sound. Documented host responsibility for proximity and ownership checks on treatment and refueling under D-002.
- [Linux results](../roadmap/KPI_SCORECARD.md) cover five CTest suites and 32 pytest cases after review. M0–M5 remain open. No Windows, UE5, packaged restart or physical driving checks. The D-010/D-018 bounds remain P/R and D-017/D-019/D-020 remain R.

## 2026-12-18 — Package 6a · UE5 C++20 `survival_core` bridge (uncompiled on Linux)

- Wired `core/survival_core/` into `unreal/Source/SurvivalGame/SurvivalGame.Build.cs` (C++20, exceptions enabled, `EnhancedInput`, Win64 release-CRT `survival_core.lib`).
- Added `USurvivalCoreSubsystem`, `UInventoryViewModel`, `ASurvivalCharacterBase`, and `USurvivalInputConfig` delegating authoritative state to `survival_core` under D-002, D-021, and D-024.
- Kept `unreal/` explicitly marked **uncompiled on Linux / ready for UE 5.5 compile on Windows Legion**. No UE5 build, editor launch, or FPS claimed.
- Deferred Package 6b (`unreal/Content/Python/import_gemenos_pilot.py` + `tools/ue_importer_tests/`) and Package 7 (M6 headless 60-minute solo survival vertical slice) to `roadmap/NEXT.md` after Codex reached its 5-hour usage limit.

## 2026-12-22 — Package 8 · Windows, shelter, survival and persistence

- Owner requested experiments under D-002/D-007/D-015. The [core](../core/survival_core/README.md) now connects [shelter logistics](09-construction/design.md) and [solo physiology](10-survival/design.md) to a six-world snapshot. Disk writes and backup recovery live in a separate optional library.
- Fixed MSVC stringification of the JSON fixture and made world-compiler text I/O explicitly UTF-8. [Windows evidence](../roadmap/KPI_SCORECARD.md) records 8/8 CTest suites, 20 disk round trips, clean Release builds and 17 passing compiler cases with three raw-data skips. A failed blackout test exposed residual battery charge and passed after the draw fix.
- No Q or D status changes. D-017/D-019/D-020 remain R and Q166 remains open. No UE build, physical power-loss test, packaged restart or playability claim.

## 2026-12-25 — Package 9 · First-person vertical slice (UE uncompiled)

- Owner requested the UE 5.5 first-person C++ slice, host tests and deeper context docs. Engine-free rules live in the [core](../core/survival_core/README.md): body camera, input holds and focus, unified inventory projection, interactions and a fixed-step coordinator. The [UE module](../unreal/README.md) adapts them.
- Replaced the uncompiled Package 6a `USurvivalCoreSubsystem`, `UInventoryViewModel` and `ASurvivalCharacterBase` with `USurvivalSimulationSubsystem`, `USurvivalInventoryViewModel` and `ASurvivalCharacter`. Keeping both sets would have broken D-002 and D-021. The session is now per world instead of per game instance.
- Host duties that Package 5 left open now have code: reach and open-container checks on inventory, stations, fuel and boards.
- The request named `InputMapper` and `InputState`. The existing type is `InputRouter`, which stays. `InputState` is new.
- Rewrote contracts in [interface](02-interface/design.md), [controls](03-controls/design.md), [movement](05-movement/design.md), [inventory](07-inventory/design.md) and [technical](15-technical/design.md). Trial bindings, camera values and telemetry choices are R.
- New open questions, all O and raised by the agent: Q222 tablet energy, Q223 injury and aim, Q224 ground drops, Q225 save schema 2.
- [Linux evidence](../roadmap/KPI_SCORECARD.md): 11/11 CTest suites in Release and under ASan and UBSan, zero compiler warnings, pytest 29 passed and 3 raw-data skips, viewer logic passed.
- **NOT RUN:** UE 5.5 header tool, compile, Editor, package or play on the Lenovo, and MSVC for the new core. No Q or D status changed. D-017/D-019/D-020 remain R, D-010/D-018 bounds remain P/R, and Q166 and Q221 remain open.

## 2026-12-25 — Owner decision D-025 · perspective toggle

- Hugues, 2026-12-25: "I'd like in the initial versions to be able to toggle 1st and 3rd person."
- Previous position: D-001 (C) described a first-person game only, and no decision covered a third-person view.
- New position: **D-025, C**. Initial versions support toggling between the first-person bodycam and a third-person over-shoulder/chase view. D-001 stays C. Affects M1. D-003 (shared input) and D-008 (no hit or kill markers) apply in both views.
- Arm length, shoulder offset, field of view and the trial keys are agent choices (R). Q226, on public multiplayer, is new and open.

## 2026-12-25 — Package 10 · World systems, 60-minute headless slice, perspective toggle

- Added four core systems: [seeded weather](12-simulation/design.md), [finite loot](10-survival/design.md), [crafting and repair](10-survival/design.md) and an [infected director](11-population/design.md). Snapshot schema 2 saves them. Schema 1 saves still load.
- Added `survival_headless_slice`, a scripted solo hour on Gémenos coordinates with 20 disk reloads checked against an uninterrupted run.
- Added the D-025 toggle to the core, the trial bindings and the uncompiled UE module. Controller reload moved from press to tap on A so that hold A can switch view.
- The hour-long run and the checks around it found three defects, now fixed. A session with prints on damp ground wrote a save that could not be loaded. Infected gave up on a sound about 70 m short of it. `CraftingWorld::check` clashed with an Unreal macro and would have stopped the UE build.
- [Linux evidence](../roadmap/KPI_SCORECARD.md): 17/17 CTest entries in Release and under ASan and UBSan, zero compiler warnings, pytest 29 passed and 3 raw-data skips, viewer logic passed.
- **NOT RUN:** UE 5.5 compile, Editor, package or play, MSVC for Packages 9 and 10, physical devices. Only D-025 was added. No other Q or D status changed. D-017/D-019/D-020 remain R, Q166 and Q221 remain open, and Q086, Q101, Q128, Q153 and Q174 remain deferred.

## 2026-12-25 — Package 13 · Sound catalogue, co-op protocol preparation, 24-hour soak

- Owner requested protocol preparation for private co-op, a sound taxonomy and a 24-hour endurance run.
- Added [surface footsteps, gear, weapon, door, vehicle and foley levels](04-stealth/design.md) with one propagation rule. The coordinator now uses them. A laden player is slightly louder, and the host can report a surface.
- Added a [command envelope, authority checks, deltas and a 250 m interest grid](14-multiplayer/design.md). It runs inside one process. No networking exists, and infected do not notice guests yet.
- Added `survival_soak_24h`. [Twelve game days](12-simulation/design.md) with 48 disk reloads matched an uninterrupted run.
- Moved the walking speed and inventory permission rules out of `SliceCoordinator` so solo and co-op share them. Snapshot schema 2 is unchanged.
- New open question raised by the agent: Q227, wound healing (O).
- [Linux evidence](../roadmap/KPI_SCORECARD.md): 20/20 CTest entries in Release and under ASan and UBSan, zero compiler warnings, pytest 29 passed and 3 raw-data skips, viewer logic passed.
- **NOT RUN:** UE 5.5 compile, Editor, package or play, MSVC for Packages 9, 10 and 13, any network or second machine. No Q or D status changed. D-017/D-019/D-020 remain R and Q166 and Q221 remain open.
- This branch starts from Package 10. Packages 11, 12, 14 and 15 are on other branches and were not merged or tested here.

## 2026-12-25 — Package 16 · Ballistics, attachments and tactical AI

- Owner requested named caliber profiles, attachments, weapon malfunctions and separate tactical behaviour for infected and human hostiles.
- Previous position (R, combat note and M4 scope): fictional interaction types, no ballistic tables. New position (R): familiar caliber names with fictional tuning values. They are not reference data. D-008 and Q071 are unchanged.
- Added [rounds, penetration, ricochet, five weapons, seven attachments, jams and staged reloads](06-combat/design.md). Reloading in the playable slice now takes time. It used to be instant.
- Added [tactics for infected and human hostiles](11-population/design.md). They are off until a host starts them. The 60-minute scripted run produced the same trace as before.
- Snapshot schema 3 saves both. Schemas 1 and 2 still load. Older builds cannot read schema 3.
- Added an uncompiled [UE combat component](../unreal/README.md) with weapon, threat and suppression views.
- The request named `04-combat`, `06-enemies` and `05-inventory`. Those folders do not exist. The same topics are `06-combat`, `11-population` and `07-inventory`, which were updated instead.
- Tests found two behaviour faults, now fixed. Flankers turned back whenever their squadmate reloaded. Hostiles stopped bandaging while still bleeding slowly.
- New open questions raised by the agent: Q228, how much weapon handling the player does, and Q229, whether infected and humans fight each other (both O).
- [Linux evidence](../roadmap/KPI_SCORECARD.md): 22/22 CTest entries in Release and under ASan and UBSan, zero compiler warnings, pytest 29 passed and 3 raw-data skips, viewer logic passed.
- **NOT RUN:** UE 5.5 compile, Editor, package or play, MSVC for Packages 9, 10, 13 and 16, any playtest of feel or balance. No Q or D status changed. D-017/D-019/D-020 remain R, and Q070, Q166 and Q221 remain open.
- This branch starts from Package 13. Work on Packages 11, 12, 14, 15, 17 and 19 is on other branches and was not merged or tested here.

## 2026-12-26 — Package 18 · World ledger, radio leads and clues

- Owner requested a persistent world ledger, radio beacons, opt-in contracts, and notes that lead to hidden caches, with scarce and delayed loot return as the default.
- Previous position (R, Package 10): nothing refills a region. New position (R): nothing refills unless the host starts the ledger. Then an emptied place can reopen after seven quiet game days with a tenth of the region's stock. Q086, Q101 and Q174 stay D.
- Added [what the world remembers and candidate Gémenos anchors](01-world/design.md), [contacts and standing](11-population/design.md), [time, refilling and saving](12-simulation/design.md), and [radio, contracts and the paper journal](13-singleplayer/design.md).
- Snapshot schema 4 saves the ledger. Schemas 1, 2 and 3 still load. Older builds cannot read schema 4.
- Added a vehicle engine as a damageable component.
- No faction, character or story was written. The tests use placeholder names.
- New open questions raised by the agent, all O: Q230 loot return, Q231 what receives radio, Q232 cost of missed work, Q233 effect of wear.
- [Linux evidence](../roadmap/KPI_SCORECARD.md): 23/23 CTest entries in Release and under ASan and UBSan, zero compiler warnings, pytest 29 passed and 3 raw-data skips, viewer logic passed.
- **NOT RUN:** UE 5.5 compile, Editor, package or play, MSVC for Packages 9, 10, 13, 16 and 18, any playtest. No Q or D status changed and the decision register is untouched.
- This branch starts from Package 16. Packages 11, 12, 14, 15, 17 and 19 are on other branches and were not merged or tested here.

## 2026-12-26 — Package 20 · Optional healing and infection, wearable armor, context audit

- Owner requested configurable healing, infection and splint rules, armor and ballistics in the playable slice, and a review of the context files. The request asked to address Q227 without closing it.
- Previous position (R, Package 13): wounds never heal. New position (R): the same by default. A host can choose healing at rest when fed and treated, or slow healing anywhere, and can switch infection on separately. **Q227 stays O and Q136 stays P.** See [survival](10-survival/design.md).
- Added [a soft vest, a plate carrier and a helmet](06-combat/design.md) that wear out, and optional spread, drop and ricochet in the coordinator.
- Snapshot schema stays at 4. New medical fields are written only when in use. Real saves from Packages 9, 13, 16 and 18 are now test files, one for each schema.
- The 60-minute and 24-hour runs accept [scenario options](12-simulation/design.md). The default 60-minute trace is byte-identical to Package 18.
- Fixed one rule from Package 16. A round that only just pierced armor hurt less than a round the armor stopped.
- Context audit. Corrected statements that later packages had made wrong: no armor items, weapon condition without effect, infected that cannot be shot, no human hostiles, no recipes, an old step order, and scattered save schema notes. Added a [list of open questions and a table of which file owns which rule](README.md). All relative links and heading links resolve.
- The [decision register](DECISION_REGISTER.md) gained pointers to open questions. **No Q or D status changed.** D-017, D-019 and D-020 remain R.
- New open questions raised by the agent, all O: Q234 whether wounds get infected, Q235 where armor and medicine are found, Q236 how wearing armor works.
- [Linux evidence](../roadmap/KPI_SCORECARD.md): 24/24 CTest entries in Release and under ASan and UBSan, zero compiler warnings, pytest 29 passed and 3 raw-data skips, viewer logic passed.
- **NOT RUN:** UE 5.5 compile, Editor, package or play, MSVC for Packages 9, 10, 13, 16, 18 and 20, any playtest of balance.
- This branch starts from Package 18. Packages 11, 12, 14, 15, 17 and 19 are on other branches and were not merged or tested here.

## 2026-12-25 — Package 17 · UE integration contracts and Gémenos importer

- The Package 13 baseline had a standalone protocol and catalogue. The [world subsystem](../unreal/Source/SurvivalGame/Private/SurvivalSimulationSubsystem.cpp) now connects one coordinator clock to guest commands, per-viewer snapshots, client acknowledgements, seeded weather and sound descriptors. The [multiplayer plan](14-multiplayer/design.md) separates the running host experiment from proposed prediction, transport and M8 work.
- D-025 remains C. The existing first-person and chase solver now drives a UE spring-arm socket. Shared input, one physical inventory and zero hit or kill feedback remain D-003/D-021/D-008. No trial camera setting became a requirement.
- Adapted this project's Package 6b importer and tests. Added four reflected DataTable schemas, a C++20 stream parser, D-022 metadata joins, ecology markers and mock asset checks. The [technical design](15-technical/design.md) records the coordinate and ownership boundaries. The Package 15 bundle was read externally. No imported assets or data added.
- The raw compiler archive was absent. Adapted the Package 15 temporary synthetic fixture for offline compiler integration and added a compiler-to-importer check. Real archive replay remains unverified here. See [Linux evidence](../roadmap/KPI_SCORECARD.md).
- **NOT RUN** on Lenovo for Package 17 — MSVC, UHT, UBT, UE5 Editor runtime, packaging and play. No network session, actual audio playback or performance claim. All gates remain open. No Q or D status changed. D-017/D-019/D-020 remain R and Q221/Q226 stay open.
