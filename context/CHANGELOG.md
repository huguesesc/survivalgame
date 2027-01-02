# Context change log

## 2027-01-02 · Gémenos FPS slice and Wave 2 polish

- Hugues reports that Wave 1 compiled in UE 5.5 on the Lenovo RTX 5070, built `/Game/Maps/Gemenos_Pilot` and produced five GPU screenshots. The playable world includes a HUD, combat, loot, infected AI, day/night, weather and `-AutoVerifyShots`.
- Wave 2 replaces default mesh materials with a shared tint, adds ground detail, reduces sunlight and moves four starter pallets to the right curb. The camera previously blended inward at 10/s and hid the body below 80 cm. It now snaps to the eye on entry and hides the body in first person or below 85 cm.
- [Linux and Lenovo RTX 5070 checks](../roadmap/KPI_SCORECARD.md) passed on `dee1431`: MSVC Win64 Release CTest 26/26 passed, UE 5.5 `SurvivalGameEditor` compiled cleanly, `/Game/Maps/Gemenos_Pilot` rebuilt, and `-game -windowed -ResX=1600 -ResY=900 -AutoVerifyShots` captured 5 verified screenshots at **106.1 FPS avg** (`9.10 ms p50`, `11.93 ms p95`, 1,016 frames). No decision status or gate changed.

## 2027-01-02 · Windows MSVC & UE 5.5 Lenovo build, Gémenos import, and headless smoke test

- Built and verified `integration/ue55-unified` on the target Windows laptop (`LAPTOP-COVG0P3C`, Ryzen 9 8940HX, RTX 5070 Laptop GPU, VS 2022 17.14 / MSVC 19.44, UE 5.5 at `C:\Users\Hugues Esclapez\Epic Games\UE_5.5`). Kept `"EngineAssociation": "5.5"` untouched; UE 5.9 was not used.
- Fixed one MSVC/UE 5.5 compile error (`USurvivalInventoryViewModel::Bind` moved out of header so `TWeakObjectPtr<USurvivalSimulationSubsystem>` does not assign an incomplete type), enabled `GeometryScripting` in `unreal/SurvivalGame.uproject`, lazy-imported `shapely` in `tools/ue_importer/building_shells.py` so UE 5.5's embedded Python 3.11 can apply precomputed shell plans, and added `unreal/Content/Python/build_gemenos_pilot_level.py`.
- Windows MSVC Release CTest: **26/26 passed** (57.60 s). UE 5.5 `SurvivalGameEditor Win64 Development` build: **succeeded** (`UnrealEditor-SurvivalGame.dll`, exit code 0).
- Headless UE 5.5 import (`aoi="surround"`, 0 errors in 15.44 s): spawned 2,878 pilot actors (2,148 buildings, 533 roads, 63 landmarks, 132 ecology markers), saved 4 DataTables under `/Game/GemenosPilot/DataTables/` (2,148 Buildings, 57 ShelterClusters, 20 WaterNodes, 55 Chokepoints), spawned all 2,148 roofed `DynamicMeshActor` building shells with complex-as-simple collision, added a walkable 253×253 (127,008-tri) elevation-aligned terrain proxy from `surround_height.png` with collision, daylight lighting, and `PlayerStart` in Gémenos, and saved `/Game/Maps/Gemenos_Pilot` (37.3 MB `.umap` kept out of Git; default Editor/Game map updated in `unreal/Config/DefaultEngine.ini`).
- Headless UE 5.5 smoke test (`-game -nullrhi /Game/Maps/Gemenos_Pilot -ExecCmds=Quit`): loaded `/Game/Maps/Gemenos_Pilot` in 0.75 s with `SurvivalGameMode` active and tore down cleanly with 0 errors. Rendered FPS and interactive playtest remain **NOT RUN**.
- No `R`/`P` decision statuses were changed.

## 2026-12-29 · Unified UE 5.5 integration branch (`integration/ue55-unified`)

- Merged the two open PR stacks onto `integration/ue55-unified` without merging any open PRs into `main`:
  - Opus simulation/combat/persistence/medical chain: PRs #3 (pkg-8), #4 (pkg-9), #6 (pkg-10), #10 (pkg-13), #13 (pkg-16), #14 (pkg-18), #15 (pkg-20).
  - Astra UE 5.5 bridge & world-tooling chain: PRs #5 (pkg-12), #7 (pkg-11), #8 (pkg-14), #9 (pkg-15), #11 (pkg-19), #12 (pkg-17).
- Preserved `"EngineAssociation": "5.5"` in `unreal/SurvivalGame.uproject` and all decision statuses (only D-025 1st/3rd-person toggle is newly `C`; no `R`/`P` decisions flipped).
- Resolved cross-branch C++, test, and living-doc conflicts: combined `SliceSeed` fields (`tactics`, `medical`, `weather_seed`), wired pkg-20 ballistics/reload into pkg-17 audio presentation cues, attached `Bodycam` to `USurvivalSpringArm` alongside `USurvivalCombatComponent` in `ASurvivalCharacter`, and updated importer tests for the 21-artifact compiled bundle with DataTables and ecology markers.
- Linux verification: Release CTest 26/26 passed, ASan+UBSan CTest 26/26 passed (0 sanitizer findings), pytest 250/250 passed, JS graybox viewer tests 12/12 passed, `tools/context_lint.py` passed.
- Windows MSVC, UE 5.5 `SurvivalGameEditor` compile, and headless Gémenos Python importer on Lenovo (`LAPTOP-COVG0P3C`): **NOT RUN** (machine offline during this run).

## 2026-12-30 · Unified branch includes Package 22 (PR #16)

- Merged `pkg-22-gemenos-buildings-3d` ([PR #16](https://github.com/huguesesc/survivalgame/pull/16), [buildings_3d and roofed shells](01-world/design.md#package-22--accurate-building-shapes-from-bd-topo-and-overture--2026-12-29)) into `integration/ue55-unified`. No open PR was merged into `main`.
- Kept the unified branch's D-025 row and dropped Package 22's duplicate placeholder row. D-026 stays R and D-027 stays P. No decision or question status changed, and `"EngineAssociation": "5.5"` is unchanged.
- The compiled bundle manifest now lists 22 artifacts: the previous 21 plus `buildings_3d.json`. The importer manifest test expects 22. Package 17's upgraded importer is unchanged; the shell module sits beside it, and the [importer README](../tools/ue_importer/README.md#building-shells-package-22) shows how to run both scripts.
- Linux verification after the merge: Release CTest 26/26 passed, pytest 272/272 passed (250 plus 22 Package 22 tests), JS graybox viewer tests 12/12 passed, `tools/context_lint.py` passed. ASan/UBSan was not rerun because the merge changed no C++.
- Windows MSVC, UE 5.5 Editor compile and the building-shell import in the Editor: **NOT RUN**.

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

## 2026-12-25 — Package 12 · D-022 footprint-scaled building metadata

- Hugues requested the offline pipeline and deeper context for Q006–007, Q083–087 and Q116–123. Package 2 supplied six preview box types. The [new gameplay layer](01-world/design.md#package-12--d-022-building-kits-in-gémenos--2026-12-25) retains those previews and assigns 2,148/2,148 components to 843 residential, 134 rural/agricultural, 39 commercial, 27 civic/industrial and 1,105 ruin/shed kits. The 42 core centroids include 12 residential candidates.
- Documented [M5 opening and shelter rules](09-construction/design.md#package-12--shelter-candidates--2026-12-25) and the [UE handoff and loot contract](15-technical/animation-and-geodata.md#package-12--d-022-import-contract--2026-12-25). The pilot has 2,223 door and 4,342 window candidates, plus 3,004 interior anchors. Template metadata remains separate from commands and saved state.
- [K04/K18–K20 evidence](../roadmap/KPI_SCORECARD.md) records a 1,197,205-byte layer, identical template and manifest hashes across two processes, 78 pytest passes with zero skips, and Node exit 0. Three pipeline cases exercised synthetic raw inputs because the original archive was absent. No new downloads, Unreal import or packaged run.
- D-022 remains C for reusable kits. The classifier and game coefficients are experimental. No Q or D status changed. Bounds remain P/R, D-017 remains R, Q086 remains deferred and the M0/M1/M5/M6/M7 gates remain open.

## 2026-12-25 — Package 11 · Browser exploration and solo replay

- Owner clarification for M1, D-001 / Q057–068. The previous brief described a first-person body-camera view and left a perspective switch unspecified. Hugues confirmed switching between first and third person in initial versions. Recorded in [movement](05-movement/design.md) and [interface](02-interface/design.md). Orbit, V, camera offsets and tuning are viewer choices. The C++ branch retains the register update.
- Extended the Package 4 orbit preview with terrain-following Walk and Chase, drag and pointer-lock input, procedural avatar, lighting and Mistral weather. The [D-022 inspector](01-world/design.md) now joins all 2,148 Package 12 records and preserves the GLB picking order.
- Added [read-only solo replay](13-singleplayer/design.md) and a compact projection of a local simulation export. D-008 limits event markers to encounter, vehicle and shelter review. D-021 retains one power-independent interactive inventory. D-017/D-019/D-020 remain R, bounds remain P/R and Q166/Q221 remain open.
- [Linux verification](../roadmap/KPI_SCORECARD.md) passed 108/108 pytest cases in 8.53 s, 9/9 named Node tests, 8/8 standalone CTest suites in 0.31 s and two Chrome smoke runs. No UE build, packaged playthrough, controller or FPS result. No milestone closed.

## 2026-12-25 — Package 14 · Gémenos ecology and context audit

- Hugues requested an offline ecology build and review of the design record. Previously GEO-01 supplied terrain, vectors and D-022 assignments. The [new layer](01-world/design.md) covers 1,000,000 cells at 4 m across seven acoustic classes. It adds 20 water nodes, 3 farmland pockets, 247 ridge zones, 57 clusters covering all 257 high-tier sites and 55 chokepoints including 34 vehicle candidates. These remain experimental placement and material rules.
- [Audit of all 19 topic files](README.md) clarifies the 5.5 trial, the four-world UE bridge versus the six-world standalone snapshot, the JS preview and the separate disk adapter. The [trade-off analysis](OPEN_QUESTIONS_ANALYSIS.md) covers Q001–004, Q013–020, Q062, Q097, Q166, Q221 and new **Q222 (O)**. The initial camera switch remains confirmed as recorded in Package 11. No public perspective policy had been chosen and it remains open. No existing Q or D status changed. D-017/D-019/D-020 remain R and D-013 remains P.
- [K04/K18–K20 evidence](../roadmap/KPI_SCORECARD.md) records a 1,058,896-byte layer, 18 files totalling 10,847,953 bytes against the Package 14 limit of 15 MB, identical ecology and manifest hashes across two builds, 135 pytest passes, 9 Node passes and 8 CTest passes with zero skips. The previous Package 12 budget was 10 MB. No downloads, UE build, gameplay integration, packaged restart or milestone closure.

## 2026-12-25 — Package 15 · Ecology review and Unreal CSV export

- Hugues requested a live review of Q054 surfaces and the Q007 / D-022 data handoff. Previously the compiler alone sampled ecology. The [viewer](../tools/graybox_viewer/README.md) now colours the 4 m grid, inspects 135 sites and shows estimated footstep differences in Walk and Chase. The dB offsets are viewer experiments. No runtime sound or gameplay state changed.
- The [export command](../tools/world_compiler/README.md) derives four CSVs from the compiled bundle, including stable source IDs, outdoor material and UE coordinates. [Evidence](../roadmap/KPI_SCORECARD.md) covers two identical exports, bundle QA, 155 pytest, 12 Node and 8 CTest passes plus Chrome interaction checks. The pilot grew from 18 files and 10,847,953 bytes to 22 files and 11,320,543 bytes.
- D-008 and D-021 remain in force. No Q or D status changed. D-017 remains R and bounds remain P/R. No Unreal import, packaged run, licensing clearance or milestone closure.

## 2026-12-25 — Package 19 · Standalone performance and QA

- Q209 / D-002 / D-016 · The earlier 1,000-tick simulation sample now has a separate [six-world CPU profile](15-technical/design.md). Three Linux Release runs measured integrated p95 of 4.472–6.138 µs with 32 agents. Each matched the same checksum, with zero nonfinite values and 20/20 byte-identical in-memory restores. The grid is a benchmark fixture.
- Added [Ubuntu CI](../tools/ci/github-actions-ci.yml) and [context lint](../tools/context_lint.py). [K20 local evidence](../roadmap/KPI_SCORECARD.md#package-19) covers 9/9 CTest in Release and sanitizer Debug, 184/184 pytest, 12/12 Node and a clean lint pass. The workflow has yet to run on GitHub.
- No decision or question status changed. The register retains its four paired C/P entries, D-013 remains P and D-017/D-019/D-020 remain R. No Package 19 MSVC, UE Editor, packaged Lenovo GPU or gameplay evidence. M0 remains open.

## 2026-12-29 — Package 22 · Gémenos building shapes from BD TOPO and Overture

- Hugues asked whether Spawn's earth (modded) could contribute. It is a closed engine and cannot be reused, but its approach (real footprints, heights, roof tags, terrain snapping) is reproduced from open data in the [world design note](01-world/design.md#package-22--accurate-building-shapes-from-bd-topo-and-overture--2026-12-29).
- Added `buildings_3d.json` for all 2,148 OSM building components: 1,882 heights from BD TOPO, 6 from Overture, 260 still D-022 estimates; 1 roof type tagged, 2,147 heuristic; 1,149 roof rises from BD TOPO roof altitudes. Overture has no building parts in the AOI.
- Added shell extrusion and a GeometryScript Editor entry point, tested with a mock `unreal` module only. UE 5.5 Editor and Windows builds NOT RUN.
- Logged D-026 (R) and D-027 (P). No existing decision or question status changed. `EngineAssociation` stays 5.5.
