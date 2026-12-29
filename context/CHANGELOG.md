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
