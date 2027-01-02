# KPIs and evidence

Proposed target conditions: packaged Windows build on RTX 5070 Laptop GPU 8GB + 32GB RAM; CPU/storage to verify; 1080p internal render or explicit upscaling preset, stable plugged-in power mode, no heavy local AI model running, capture 3 repeated representative runs (state exact game version, settings, scene, duration and hardware). Adjust thresholds with owner once baselines available. Editor FPS separate from packaged FPS. Mandatory no-regression on invariants; performance targets provisional.

| KPI | Metric / method | Proposed acceptance target | Gate | Observed |
|---|---|---|---|---|
| K01 | Clean build/package; command exit, launch | Reproducible successful install/build/launch | M0+ | Unified Win64 MSVC, UE 5.5 Editor build and pilot launch passed. Packaged launch pending |
| K02 | Packaged FPS, 1% low, frame times; 3×5 min identical route | ≥60 avg, ≥30 1% low at 1080p balanced; report hitches | M1+ | Packaged route NOT RUN. Wave 2 `-game` 1600×900 RTX 5070 short capture (`dee1431`): **106.1 FPS avg**, **9.10 ms p50**, **11.93 ms p95** (1,016 frames; raw avg 97.3 FPS) |
| K03 | Peak RAM/VRAM, disk used via profiler | ≤26 GB RAM, ≤7.2 GB VRAM as planning budget, no paging/crash; disk budget measured | M0+ | NOT RUN |
| K04 | Map geometry QA, seam tests and counts | 10 reference points ≤5m horizontal (proposed); zero visible tile gaps, documented elevation tolerance | M0/M1 | Offline consistency checked. Independent controls and UE seams NOT RUN |
| K05 | Input completion + motion comfort | 100% core movement/interact actions on both inputs; no trapped interaction in 20 trial cases; subjective owner check | M1 | Linux input parity and camera comfort checks passed. Physical devices NOT RUN. Both views share one toggle action |
| K06 | Inventory access/close; button count and time | Default/explicit open and instant close ≤1 deliberate input; transfer ≤2 inputs in common cases; ≥90% task completion in 10 scripted tasks on each input | M2 | NOT RUN |
| K07 | Battery fallback UI | 100% essential carry/equip/transfer actions available at 0% tablet; no hidden dependency | M2 | Linux core projections and Chrome mockup markup equal at 0% and 100%. Package 9 core tasks passed at 0%. UE gameplay tasks NOT RUN |
| K08 | Item consistency under transfers, nested storage | 0 duplicates/loss/cycles in 100 randomized transfers + conflicting attempts | M2+ | Linux core passed 1,000 randomized moves and 726 rejections. Cargo added 1,000 moves and 292 rejections. Stale revision checks passed. Package 10 replayed all accepted commands of a 60-minute run and matched. Package 13 did so every 300 s over 24 simulated hours. Package 16 fired 1,200 rounds through jams, reloads and clearing with none lost |
| K09 | Save/load state comparison | 20 save/reload runs, 100% expected persistent state restored; test interrupted save, keep last valid snapshot | M2+ | 25/25 Linux inventory round-trips byte-identical. Combat and vehicle in-memory restores passed. Truncated input rejected. Windows 20/20 six-world disk round trips, truncation and checksum fallback passed. Linux 20/20 slice saves restored by a second host. Package 10 Linux 20/20 disk reloads during a 60-minute run matched an uninterrupted run. Package 13 Linux 48/48 over 24 simulated hours. Package 16 Linux 12/12 disk and 120/120 in-memory reloads during a scripted fight matched. Package 18 Linux 18/18 over nine game days matched. Package 20 Linux: one real save per schema 1 to 4 loads, and six scenario runs with disk reloads matched |
| K10 | Stealth/perception controlled scenarios | Intended dark/quiet vs illuminated/noisy ordering in ≥90% of repeatable scripted scenarios; avoid AI omniscience | M3 | Core hearing comparison passed at 10 m. Rendered pilot NOT RUN. One scripted night approach went unnoticed at 19.7 m. Package 13 repeated it on 12 of 12 days. Not the varied scenarios this target needs |
| K11 | Infected workload | 25 active infected in pilot with K02 target (scale only after measured); count active/distant | M3+ | Core limit of 25 active infected holds with a larger group nearby. Pilot and FPS NOT RUN |
| K12 | Simulation clock and resource invariants | Deterministic clock/sleep and correct elapsed-time update; track objects expire within budget; no negative resources | M3 | Windows fixed steps, day scaling, sleep interruption, midnight and battery depletion passed. Package 10 seeded weather repeats exactly over 40 game days. Package 13 ran 12 full game days with bounded tracks and no negative resource |
| K13 | Fictional damage/destruction persistence | 100% scripted materials/object states agree with spec after save and restart | M4 | Five materials and five component kinds tested in memory. Package 16 adds six caliber profiles, four armor states and ricochet rules, tested on Linux. Package 20 adds wearable armor that keeps its wear across saves. Packaged restart NOT RUN |
| K14 | Transport/base transactions | 20 load/unload/fuel transfer and restart scenarios; conservation, zero failed invariant; user can drive with controller | M5 | 20/20 Linux in-memory transport scenarios passed. Windows base logistics passed. Controller and process restart NOT RUN. Package 10 scripted truck trip, unload and repair passed on Linux |
| K15 | Playability | Owner completes 30–60 min loop without game-breaking defects; document 3 major pain points and fixes | M6 | NOT RUN. The headless hour is scripted and does not count |
| K16 | Private co-op consistency | 2 clients minimum, then 4; 30-min sessions, 100 contested transfers no loss/dup, reconnect restores state | M8 | NOT RUN with real clients. In one process, 100 contested pairs of transfers lost and duplicated nothing |
| K17 | Network reliability | Test 50/100/150ms artificial latency and packet loss; no state corruption; establish tick/traffic budgets from benchmark | M8 | NOT RUN. In-process deltas survived 20% random frame loss. No latency test |
| K18 | Map scalability | GB/km² by urban/rural cell, shared asset bytes, import time, streamed VRAM/RAM and FPS; expand only if core target sustained | M1/M7 | Offline size comparison below. UE benchmarks NOT RUN |
| K19 | Asset provenance | 100% distributed third-party assets/data with source, license/attribution, retrieval date/revision | All | Two data sources and viewer CDN modules recorded. No distribution inventory |
| K20 | Regression discipline | All core invariant suites pass, build evidence and test settings recorded before merge | All | Unified UE 5.5 (`integration/ue55-unified`): Linux 26/26 Release CTest, 272/272 pytest, 12/12 JS, context lint pass; Windows Lenovo (`LAPTOP-COVG0P3C`) 26/26 MSVC Release CTest, UE 5.5 `SurvivalGameEditor` compile, headless Gémenos import, and `-game -nullrhi` map load smoke pass. Wave 1 GPU captures reported. Wave 2 Linux checks below |

Evidence format: date, commit, test ID, exact command/scenario, hardware/settings, observed values, pass/fail, artifact location and reviewer. Baselines can be revised with owner; retain historical measurements. Performance improvement is not demonstrated by spec alone.

## 2027-01-02 · Gémenos FPS slice · K01 / K02 / K05 / K20

**Wave 1 baseline.** Hugues reports a clean UE 5.5 build, `/Game/Maps/Gemenos_Pilot` and five real RTX 5070 Laptop GPU captures on the Lenovo. The world includes HUD, combat, loot, infected AI, day/night and weather. No reliable steady-state FPS baseline was supplied.

**Wave 2 observations (`dee1431`).** Linux: Release rebuild passed, `/tmp/sg-venv/bin/pytest -q tools/ue_importer/tests/` 89/89 passed, `ctest --test-dir build/linux-release` 26/26 passed, `context_lint.py` passed. Windows Lenovo (`LAPTOP-COVG0P3C`, RTX 5070 Laptop GPU, UE 5.5): MSVC Win64 Release CTest 26/26 passed, `SurvivalGameEditor Win64 Development` compiled cleanly, `/Game/Maps/Gemenos_Pilot` rebuilt with `M_SurvivalTint` and `M_GemenosTerrain`, and `-game -windowed -ResX=1600 -ResY=900 -AutoVerifyShots` exited 0 with 5 verified screenshots and **106.14 FPS avg** (`9.10 ms p50`, `11.93 ms p95`, `1,016` frames, 5 capture frames excluded; `97.34 FPS` raw avg).

A temporary Linux C++ harness exercised the controller’s timing and filter logic with synthetic 10 ms frames and five 100 ms capture intervals. It retained 1,000 frames and excluded exactly five. No renderer was involved.

**Lenovo Wave 2 FPS pending.** Record revision, driver, power mode, resolution, scaling and preset. `-AutoVerifyShots` samples from 6.0 to 16.5 s, skipping the interval after each of five requests at 6.5, 9.0, 11.5, 13.5 and 15.5 s. Preserve `unreal/Saved/VerifyShots/verify_fps.json` with average and minimum FPS, p50/p95 milliseconds, frame count, raw average and excluded count. The packaged K02 target above still requires three five-minute routes.

## 2027-01-02 · Unified UE 5.5 Lenovo Win64 build & smoke test · K20

Tested `integration/ue55-unified` on target hardware `LAPTOP-COVG0P3C` (AMD Ryzen 9 8940HX, 31.3 GiB RAM, NVIDIA GeForce RTX 5070 Laptop GPU 8 GB, Windows, VS 2022 17.14 / MSVC 19.44.35230, Unreal Engine 5.5 at `C:\Users\Hugues Esclapez\Epic Games\UE_5.5`).

**NOT RUN:** Rendered GPU FPS / frame-time measurement, interactive PIE playtest, native Landscape Mode GUI heightmap import, packaged shipping build.

- **Win64 Core CMake + CTest (Release):** `cmake -S core\survival_core -B build\core-win64 -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=ON && cmake --build build\core-win64 --config Release --parallel && ctest --test-dir build\core-win64 -C Release --output-on-failure` -> **26/26 passed** (57.60 s, 0 failures).
- **UE 5.5 Editor Compile:** `Build.bat SurvivalGameEditor Win64 Development -Project="C:\src\survivalgame\unreal\SurvivalGame.uproject" -WaitMutex -FromMsBuild` -> **PASS** (exit code 0, `UnrealEditor-SurvivalGame.dll` linked cleanly, 16.46 s incremental after header fix).
- **Headless Gémenos Import (`aoi="surround"`):** `UnrealEditor-Cmd.exe SurvivalGame.uproject -run=pythonscript -script=unreal/Content/Python/build_gemenos_pilot_level.py -unattended -nop4 -nosplash -NullRHI` -> **PASS** (0 errors, 3 warnings, 15.44 s): 2,878 pilot actors (2,148 buildings, 533 roads, 63 landmarks, 132 ecology markers), 4 DataTables under `/Game/GemenosPilot/DataTables/`, 2,148 roofed `DynamicMeshActor` building shells with complex-as-simple collision, 253×253 (127,008-tri) elevation-aligned terrain proxy with collision, lighting, and `PlayerStart` saved to `/Game/Maps/Gemenos_Pilot` (37.3 MB `.umap`, kept out of Git).
- **Headless Map Load Smoke Test:** `UnrealEditor-Cmd.exe SurvivalGame.uproject /Game/Maps/Gemenos_Pilot -game -nullrhi -unattended -nop4 -nosplash -ExecCmds=Quit` -> **PASS** (0 errors; `Game class is 'SurvivalGameMode'`, `LoadMap(/Game/Maps/Gemenos_Pilot)` completed in 0.75 s, clean world teardown).

## 2026-12-26 · Package 20 · K08 / K09 / K12 / K13 / K20

Claude Code tested the uncommitted working tree based on `40361e1` on branch `pkg-20-medical-healing-ballistics-wiring-and-context-polish`. Debian x86-64 VM, GCC, Ninja. CPU only.

**NOT RUN:** UE 5.5 compile, Editor, packaging and play. MSVC build of Packages 9, 10, 13, 16, 18 and 20. FPS. Any playtest. No gate closed.

**Release** — clean build, zero compiler warnings. [Commands](../core/survival_core/README.md#reproduce-package-20-on-linux).

```text
 1/24 Test  #1: test_inventory_invariants .........   Passed    0.21 sec
 2/24 Test  #2: test_simulation_stealth ...........   Passed    0.02 sec
 3/24 Test  #3: test_input_abstraction ............   Passed    0.00 sec
 4/24 Test  #4: test_combat_medical ...............   Passed    0.00 sec
 5/24 Test  #5: test_vehicles_mobility ............   Passed    0.02 sec
 6/24 Test  #6: test_shelter_logistics ............   Passed    0.00 sec
 7/24 Test  #7: test_physiology_survival ..........   Passed    0.00 sec
 8/24 Test  #8: test_bodycam ......................   Passed    0.00 sec
 9/24 Test  #9: test_ue_contract ..................   Passed    0.03 sec
10/24 Test #10: test_weather_cycle ................   Passed    0.04 sec
11/24 Test #11: test_loot_scavenging ..............   Passed    0.07 sec
12/24 Test #12: test_crafting_repair ..............   Passed    0.01 sec
13/24 Test #13: test_ai_director ..................   Passed    0.04 sec
14/24 Test #14: test_audio_events .................   Passed    0.00 sec
15/24 Test #15: test_replication_protocol .........   Passed    1.73 sec
16/24 Test #16: test_ballistics_attachments .......   Passed    1.58 sec
17/24 Test #17: test_atomic_persistence ...........   Passed    0.20 sec
18/24 Test #18: test_ai_tactics ...................   Passed    2.79 sec
19/24 Test #19: test_vertical_slice ...............   Passed    0.08 sec
20/24 Test #20: test_world_ledger .................   Passed    1.20 sec
21/24 Test #21: test_headless_slice_60m ...........   Passed    0.65 sec
22/24 Test #22: test_soak_24h_stability ...........   Passed   10.89 sec
23/24 Test #23: test_medical_recovery_and_armor ...   Passed   23.86 sec
24/24 Test #24: survival_headless_slice_cli .......   Passed    0.62 sec
100% tests passed, 0 tests failed out of 24
Total Test time (real) =  44.06 sec
```

**AddressSanitizer and UndefinedBehaviorSanitizer** — clean Debug build, zero compiler warnings, 24/24 passed in 254.20 s with four parallel jobs and no sanitizer report.

**Other suites** — pytest 29 passed and 3 skipped. `node tools/graybox_viewer/tests/logic.js` exited 0. A build with `BUILD_PERSISTENCE=OFF` passed its 16 suites.

| Check | Observed |
|---|---|
| Default rules | The 60-minute trace is byte-identical to the `40361e1` build. The final states of the 60-minute and 24-hour runs differ only by five new item definitions |
| Attrition, 16 torso injury a day | Down on day 7 with healing off. Alive after 14 days when fed, treated and sheltered, with and without reloads. Down by day 8 when starving |
| Infection | A clean wound in a healthy body never got infected. An untreated claw wound cleared in a healthy body and was fatal in a starving one. Antibiotics cleared an infection above 60% within two game days |
| Splints | Fracture 2.0 days of full rest with a splint, 8.0 without. Sprain 0.7 and 2.7 |
| K13 · armor | A vest cut a stopped 9 mm hit to 15% of its injury. A piercing hit cost more than twice the wear of a stopped one. Broken armor did nothing |
| Coordinator | Spread, drop, ricochet and jams worked through the normal buttons. A run with a reload every seven steps ended byte-identical |
| K09 · older saves | Saves written by the code of Packages 9, 13, 16 and 18 loaded, one per schema. The schema 4 save wrote back byte-identical |
| K12 · scenarios | Five one-hour runs and one 24-hour run matched with and without disk reloads. Injury left after 24 hours was 74 with healing at rest and 154 without |

**Caveat** — healing and infection rates are guesses that make the rules testable. No person has played with them. The scenario runs follow a script and prove stability, not balance.

## 2026-12-26 · Package 18 · K08 / K09 / K12 / K20

Claude Code tested the uncommitted working tree based on `3fd8c89` on branch `pkg-18-world-persistence-factions-and-missions`. Debian x86-64 VM, Intel Xeon, GCC 14.2.0, Ninja. CPU only. The baseline before changes was 22/22 CTest entries.

**NOT RUN:** UE 5.5 compile, Editor, packaging and play. MSVC build of Packages 9, 10, 13, 16 and 18. FPS. Any playtest. No gate closed.

**Release** — clean build, zero compiler warnings. [Commands](../core/survival_core/README.md#reproduce-package-18-on-linux).

```text
1/23 Test  #1: test_inventory_invariants ........   Passed    0.24 sec
 2/23 Test  #2: test_simulation_stealth ..........   Passed    0.03 sec
 3/23 Test  #3: test_input_abstraction ...........   Passed    0.00 sec
 4/23 Test  #4: test_combat_medical ..............   Passed    0.00 sec
 5/23 Test  #5: test_vehicles_mobility ...........   Passed    0.02 sec
 6/23 Test  #6: test_shelter_logistics ...........   Passed    0.00 sec
 7/23 Test  #7: test_physiology_survival .........   Passed    0.00 sec
 8/23 Test  #8: test_bodycam .....................   Passed    0.00 sec
 9/23 Test  #9: test_ue_contract .................   Passed    0.03 sec
10/23 Test #10: test_weather_cycle ...............   Passed    0.04 sec
11/23 Test #11: test_loot_scavenging .............   Passed    0.06 sec
12/23 Test #12: test_crafting_repair .............   Passed    0.01 sec
13/23 Test #13: test_ai_director .................   Passed    0.04 sec
14/23 Test #14: test_audio_events ................   Passed    0.00 sec
15/23 Test #15: test_replication_protocol ........   Passed    1.68 sec
16/23 Test #16: test_ballistics_attachments ......   Passed    1.55 sec
17/23 Test #17: test_atomic_persistence ..........   Passed    0.20 sec
18/23 Test #18: test_ai_tactics ..................   Passed    2.81 sec
19/23 Test #19: test_vertical_slice ..............   Passed    0.08 sec
20/23 Test #20: test_world_ledger ................   Passed    1.21 sec
21/23 Test #21: test_headless_slice_60m ..........   Passed    0.68 sec
22/23 Test #22: test_soak_24h_stability ..........   Passed   10.99 sec
23/23 Test #23: survival_headless_slice_cli ......   Passed    0.59 sec
100% tests passed, 0 tests failed out of 23
Total Test time (real) =  20.27 sec
```

**AddressSanitizer and UndefinedBehaviorSanitizer** — clean Debug build, zero compiler warnings, 23/23 passed in 101.60 s with four parallel jobs and no sanitizer report.

**Other suites** — pytest 29 passed and 3 skipped. `node tools/graybox_viewer/tests/logic.js` exited 0. A build with `BUILD_PERSISTENCE=OFF` passed its 16 suites.

| Check | Observed |
|---|---|
| K09 · nine game days | 18 of 18 disk reloads matched. Final bytes equal an uninterrupted run. Boards, owner, truck place, fuel and damage held at every checkpoint |
| K12 · loot return | An emptied place stayed empty until three full days had passed under a test rule of three days, then returned 3 of 30 units per category, never above the opening stock. A partly looted place never refilled |
| K08 · delivery | Eight bandages left through one command across two stacks. A short delivery took nothing |
| Clues | Repeated tuning and reading added no journal entry. A coded station was understood once its note was read |
| Contracts | Completed, failed, lapsed, declined and never discovered paths tested. Standing changed once per outcome |
| Damaged saves | More than 50 altered ledger documents refused, with the live ledger unchanged |
| Older saves | Schemas 1, 2 and 3 load with the ledger idle. A schema 3 save written by the `3fd8c89` code loaded, started the ledger and saved again |
| No side effects | The 60-minute scripted run wrote the same trace as the `3fd8c89` build |

**Caveat** — these are rules with placeholder content. They do not show that radio, notes or contracts are interesting. The 60-minute and 24-hour scripts do not start the ledger.

## 2026-12-25 · Package 16 · K08 / K09 / K10 / K13 / K20

Claude Code tested the uncommitted working tree based on `e5dbea7` on branch `pkg-16-ballistics-attachments-ai-tactics`. Debian x86-64 VM, Intel Xeon, 8 logical CPUs, GCC 14.2.0, Ninja. CPU only. The baseline before changes was 20/20 CTest entries.

**NOT RUN:** UE 5.5 compile, Editor, packaging and play. MSVC build of Packages 9, 10, 13 and 16. FPS and simulation cost with many hostiles. Any playtest of feel, difficulty or fairness. No gate closed.

**Release** — clean build, zero compiler warnings. [Commands](../core/survival_core/README.md#reproduce-package-16-on-linux).

```text
 1/22 Test  #1: test_inventory_invariants ........   Passed    0.22 sec
 2/22 Test  #2: test_simulation_stealth ..........   Passed    0.02 sec
 3/22 Test  #3: test_input_abstraction ...........   Passed    0.00 sec
 4/22 Test  #4: test_combat_medical ..............   Passed    0.00 sec
 5/22 Test  #5: test_vehicles_mobility ...........   Passed    0.02 sec
 6/22 Test  #6: test_shelter_logistics ...........   Passed    0.00 sec
 7/22 Test  #7: test_physiology_survival .........   Passed    0.00 sec
 8/22 Test  #8: test_bodycam .....................   Passed    0.00 sec
 9/22 Test  #9: test_ue_contract .................   Passed    0.03 sec
10/22 Test #10: test_weather_cycle ...............   Passed    0.04 sec
11/22 Test #11: test_loot_scavenging .............   Passed    0.06 sec
12/22 Test #12: test_crafting_repair .............   Passed    0.01 sec
13/22 Test #13: test_ai_director .................   Passed    0.04 sec
14/22 Test #14: test_audio_events ................   Passed    0.00 sec
15/22 Test #15: test_replication_protocol ........   Passed    1.63 sec
16/22 Test #16: test_ballistics_attachments ......   Passed    1.59 sec
17/22 Test #17: test_atomic_persistence ..........   Passed    0.18 sec
18/22 Test #18: test_ai_tactics ..................   Passed    2.75 sec
19/22 Test #19: test_vertical_slice ..............   Passed    0.08 sec
20/22 Test #20: test_headless_slice_60m ..........   Passed    0.62 sec
21/22 Test #21: test_soak_24h_stability ..........   Passed   10.82 sec
22/22 Test #22: survival_headless_slice_cli ......   Passed    0.61 sec
100% tests passed, 0 tests failed out of 22
Total Test time (real) =  18.74 sec
```

**AddressSanitizer and UndefinedBehaviorSanitizer** — clean Debug build, zero compiler warnings, 22/22 passed in 93.96 s with four parallel jobs and no sanitizer report.

**Other suites** — pytest 29 passed and 3 skipped in 1.55 s. `node tools/graybox_viewer/tests/logic.js` exited 0. A build with `BUILD_PERSISTENCE=OFF` passed its 16 suites.

| Check | Observed |
|---|---|
| Flight | Closed-form drop within 1% (plus 1 mm) of a fine numerical integration at 300 m for all six rounds |
| Ricochet | 10,000 seeded rolls matched the stated chance within 2 percentage points |
| Suppressor | Group at 900 m drawn by a loud carbine shot, not by a suppressed one |
| Jams | 389 in 1,200 shots from a ruined sidearm, every kind seen and cleared. None in 200 shots from a sound one cleaned every 30 |
| K08 · conservation | All 1,200 rounds accounted for. Interrupted reloads lost none |
| K09 · weapons | 400 save and load points, some mid-reload and some jammed, continued identically |
| K09 · tactics | 3,000-step fight, never reloaded against reloaded 120 times and 12 times from disk, byte-identical at 301 comparisons |
| Older saves | A schema 2 save written by the `e5dbea7` build loaded with its rounds, fired and reloaded |
| No side effects | The 60-minute scripted run wrote the same trace as the `e5dbea7` build |
| D-003 | Keyboard and gamepad runs of firing, clearing and reloading ended in identical saves |
| D-008 | Marker names absent from all UE sources and seven core headers. The UE combat view has no wound field |

**Caveat** — these tests show the rules do what the design says. They do not show that fights are fun or fair. The 60-minute and 24-hour scripts do not use the new weapons or hostiles.

| K20 | Regression discipline | All core invariant suites pass, build evidence and test settings recorded before merge | All | Package 17 Linux 21/21 CTest in Release and sanitizer builds, pytest 98 passed with synthetic compiler fallback. Windows Package 8 8/8 CTest, compiler 17 passed and 3 skipped. Engine suites NOT RUN |

Evidence format: date, commit, test ID, exact command/scenario, hardware/settings, observed values, pass/fail, artifact location and reviewer. Baselines can be revised with owner; retain historical measurements. Performance improvement is not demonstrated by spec alone.

## 2026-12-25 · Package 17 · K01 / K04–05 / K07–08 / K10 / K16–17 / K20

Codex tested the uncommitted working tree based on `e5dbea7` on `pkg-17-ue-coop-hud-and-integration-suite`. Debian 13.8 x86-64, Intel Xeon VM with 8 logical CPUs, GCC 14.2.0, Ninja, CMake/CTest 3.31.6, Python 3.13.5 and pytest 9.2.0. CPU only. No rendered scene. Timings describe verification runs and include shared-host contention.

| Check | Baseline | Target for this experiment | Observed |
|---|---|---|---|
| K20 Release | Package 13 had 20/20 | All suites, zero compiler warnings | 21/21 in 10.55 s, zero compiler warnings |
| K20 Debug ASan + UBSan | Package 13 had 20/20 | All suites, zero warnings or sanitizer reports | 21/21 in 104.37 s, zero compiler warnings or sanitizer reports |
| K20 pytest | 29 passed, 3 skipped | All offline cases including mock UE and compiler integration | 98 passed, 0 skipped. Viewer Node logic also exited 0 |
| K04 import | Legacy pilot on this branch, no importer | Exact CSV schemas and agreement on full bundle counts | Both binaries read 2,148 buildings, 57 clusters, 20 water nodes and 55 chokepoints. Mock surround placed 2,878 actors including the note and landscape placeholder. Replacing with core left 250 actors including 42 buildings and 42 ecology points, with the four full tables retained |
| K05 / K07 / D-008 | Core toggle and power parity | Same action on both inputs, no added combat channel | Repeats toggled once. Wall clamp shortened arm and shoulder. Saved bytes unchanged by view. Physical projections equal across 0% and 100%. Door and miss gave equal HUD, inventory and shot descriptors in both modes |
| K10 audio | Catalogue and simulated hearing only | Seven distinct step keys and expected masking, load and occlusion ordering | All seven keys distinct, storm reduced gain and radius, wall loss lowered cutoff, loaded gear louder. No playback evidence |
| K08 / K16 / K17 | In-process authority only | Preserve revision and filtered view through retries and reset | Wrong identity, guest access to host items and replay refused. Guest split raised revision once. At 250 m peer present, at 250.01 m removed. Lost ACK, malformed frame, reconnect and reset checks passed in process |

[Commands](../core/survival_core/README.md#reproduce-package-17-on-linux) · [Importer replay](../tools/ue_importer/README.md) · [UE runbook](../unreal/README.md). Clean builds used `-std=c++20 -Wall -Wextra -Wpedantic -O2`, Release with `-O3 -DNDEBUG` before the target flags, Debug with `-g -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie` and linker `-no-pie`. Both retained the existing GCC regex diagnostic exception on `test_ue_contract`. CTest used four jobs. Build trees are `/tmp/sg-build-pkg17-rel` and `/tmp/sg-build-pkg17-asan`. Local logs are `/tmp/pkg17-{rel,asan}-{build,test}.log`, each tree's `Testing/Temporary/LastTest.log` and `/tmp/pkg17-pytest-final.log`.

Two intermediate failures informed the final run. The editor entry point initially omitted the PNG decoder needed by two original tests. The static UE checker later interpreted an inline replica accessor call as a missing subsystem method. Restored the decoder export and moved the getter definition to the UE source. Re-ran the full suites. The UE check reads text and cannot verify a UE API.

The original IGN/OSM cache was absent. Compiler determinism, integrity and alignment ran with temporary synthetic tiles and features adapted from Package 15. The real raw archive comparison is **NOT RUN**. Separate importer tests read the actual base bundle here. The additional external run used `PILOT=/workspace/wt-pkg15/data/gemenos_pilot` read-only, including its declared hashes and full CSVs. No independent survey, terrain alignment or license clearance follows from these counts.

**UE5 Editor runtime on Lenovo is NOT RUN.** K01 for Package 17, MSVC, UHT, UBT, packaging, restart, physical input, FPS, audio playback, K16 real clients and K17 network conditions remain unmeasured. Next evidence is a Windows build and disposable-level import. No gate closed.

## 2026-12-25 · Package 13 · K08–K10 / K12 / K16 / K20

Claude Code tested the uncommitted working tree based on `85e2a05` on branch `pkg-13-coop-replication-audio-soak24h`. Debian x86-64 VM, Intel Xeon, 8 logical CPUs, GCC 14.2.0, Ninja. CPU only. The baseline before changes was 17/17 CTest entries.

**NOT RUN:** UE 5.5 compile, Editor, packaging and play. MSVC build of Packages 9, 10 and 13. Any socket, second process, second machine or latency test. FPS. No gate closed.

**Release** — clean build, zero compiler warnings. [Commands](../core/survival_core/README.md#reproduce-package-13-on-linux).

```text
 1/20 Test  #1: test_inventory_invariants ........   Passed    0.22 sec
 2/20 Test  #2: test_simulation_stealth ..........   Passed    0.02 sec
 3/20 Test  #3: test_input_abstraction ...........   Passed    0.00 sec
 4/20 Test  #4: test_combat_medical ..............   Passed    0.00 sec
 5/20 Test  #5: test_vehicles_mobility ...........   Passed    0.02 sec
 6/20 Test  #6: test_shelter_logistics ...........   Passed    0.01 sec
 7/20 Test  #7: test_physiology_survival .........   Passed    0.00 sec
 8/20 Test  #8: test_bodycam .....................   Passed    0.00 sec
 9/20 Test  #9: test_ue_contract .................   Passed    0.03 sec
10/20 Test #10: test_weather_cycle ...............   Passed    0.04 sec
11/20 Test #11: test_loot_scavenging .............   Passed    0.06 sec
12/20 Test #12: test_crafting_repair .............   Passed    0.01 sec
13/20 Test #13: test_ai_director .................   Passed    0.04 sec
14/20 Test #14: test_audio_events ................   Passed    0.00 sec
15/20 Test #15: test_replication_protocol ........   Passed    1.52 sec
16/20 Test #16: test_atomic_persistence ..........   Passed    0.14 sec
17/20 Test #17: test_vertical_slice ..............   Passed    0.07 sec
18/20 Test #18: test_headless_slice_60m ..........   Passed    0.61 sec
19/20 Test #19: test_soak_24h_stability ..........   Passed   10.71 sec
20/20 Test #20: survival_headless_slice_cli ......   Passed    0.59 sec
100% tests passed, 0 tests failed out of 20
Total Test time (real) =  14.09 sec
```

**AddressSanitizer and UndefinedBehaviorSanitizer** — clean Debug build, zero compiler warnings, 20/20 passed in 104.34 s with four parallel jobs and no sanitizer report. The soak test took 102.36 s of that.

**Other suites** — pytest 29 passed and 3 skipped in 1.56 s. `node tools/graybox_viewer/tests/logic.js` exited 0. A build with `BUILD_PERSISTENCE=OFF` passed its 15 suites.

**24-hour soak** — `/tmp/sg-build-pkg13-rel/survival_soak_24h`, three trials, all exited 0. Each trial plays the day twice.

| Trial | With 48 disk reloads | Uninterrupted | Simulated seconds per real second, with reloads |
|---|---:|---:|---:|
| 1 | 5.314 s | 5.253 s | 16,259 |
| 2 | 5.285 s | 5.381 s | 16,349 |
| 3 | 5.256 s | 5.289 s | 16,437 |

The time includes every check, 48 atomic saves and 289 replica updates. It is not a frame-rate result. What the run did and its peaks are in [simulation](../context/12-simulation/design.md).

| Check | Observed |
|---|---|
| Stability | 1,728,000 steps. No NaN or infinity in any saved number at 289 audits. While asleep, range checks ran once per game hour instead of every step |
| K08 · conservation | 289 of 289 ledger replays and weight sums matched |
| K09 · persistence | 48 of 48 reloads matched. All checkpoint digests and the final 150,556 bytes equal the uninterrupted run |
| Replication | 469 of 600 frames delivered, each byte-identical. A rebuilt session stayed identical for 400 further steps |
| Traffic | Filtered guest delta 199 B on average at 10 Hz. Unfiltered 3,632 B. In the soak, 12,401 B per five minutes of change |
| Anti-cheat | Replay, gap, future and stale ticks, flood, teleport, triple speed, crouched sprint, item creation, foreign and distant containers all refused |
| Malformed input | 2,000 altered deltas all refused. 20,000 altered commands caused no crash and no change in item totals |
| D-008 | No sound cue confirms a hit or kill. Infected health is absent from client views |

**Caveat** — the scripted survivor died in six earlier versions of the script. Supplies, aim, a quieter weapon and a smaller infected population were tuned until it lived. Wounds that never heal were the main cause (Q227).

## 2026-12-25 · Package 10 · K05 / K08–K12 / K14 / K20

Claude Code tested the uncommitted working tree based on `1c7b143` on branch `pkg-10-world-systems-crafting-weather-loot`. Debian 13 x86-64 VM, GCC 14.2.0, CMake 3.31.6, Ninja, Python 3.13, Node 24.24.0. CPU only. The baseline before this session's changes was 11/11 CTest suites.

**NOT RUN:** UE 5.5 header tool, compilation, Editor, packaging and play. UE5 Editor compilation is not possible on this Linux machine. MSVC build of Packages 9 and 10. Physical keyboard, mouse or controller. FPS. No gate closed.

**Release** — clean build, zero compiler warnings. [Commands](../core/survival_core/README.md#reproduce-package-10-on-linux).

```text
 1/17 Test  #1: test_inventory_invariants ........   Passed    0.23 sec
 2/17 Test  #2: test_simulation_stealth ..........   Passed    0.02 sec
 3/17 Test  #3: test_input_abstraction ...........   Passed    0.00 sec
 4/17 Test  #4: test_combat_medical ..............   Passed    0.00 sec
 5/17 Test  #5: test_vehicles_mobility ...........   Passed    0.02 sec
 6/17 Test  #6: test_shelter_logistics ...........   Passed    0.00 sec
 7/17 Test  #7: test_physiology_survival .........   Passed    0.00 sec
 8/17 Test  #8: test_bodycam .....................   Passed    0.00 sec
 9/17 Test  #9: test_ue_contract .................   Passed    0.03 sec
10/17 Test #10: test_weather_cycle ...............   Passed    0.04 sec
11/17 Test #11: test_loot_scavenging .............   Passed    0.06 sec
12/17 Test #12: test_crafting_repair .............   Passed    0.01 sec
13/17 Test #13: test_ai_director .................   Passed    0.04 sec
14/17 Test #14: test_atomic_persistence ..........   Passed    0.13 sec
15/17 Test #15: test_vertical_slice ..............   Passed    0.06 sec
16/17 Test #16: test_headless_slice_60m ..........   Passed    0.60 sec
17/17 Test #17: survival_headless_slice_cli ......   Passed    0.60 sec
100% tests passed, 0 tests failed out of 17
Total Test time (real) =   1.85 sec
```

Entry 17 runs the command line tool. The other 16 are test programs.

**AddressSanitizer and UndefinedBehaviorSanitizer** — clean Debug build, zero compiler warnings, 17/17 passed in 16.43 s with no sanitizer report.

**Other suites** — pytest 29 passed and 3 skipped in 1.42 s. The skips need the raw OSM snapshot. `node tools/graybox_viewer/tests/logic.js` exited 0. A build with `BUILD_PERSISTENCE=OFF` passed its 13 suites.

**60-minute run** — `survival_headless_slice --trace-out /tmp/pkg10_trace_60m.json` exited 0.

| Measure | Observed |
|---|---|
| Simulated | 72,000 steps of 50 ms, 3,600 s, one full 60-minute test day |
| CPU time | 0.28 s for one run with 20 disk reloads, on this VM. Not a frame-rate result |
| Reload check | Final state and trace identical to a run without reloads |
| Reload moments | Included crafting, searching, driving and infected nearby |
| Trace | 122,669 bytes, 721 samples, 116 events |
| Travel | 1,176 m on foot, 3,013 m by truck |
| Loot | 10 of 10 places searched. Finds equal the drop in regional stock |
| Fight | 64 shots, 10 infected down, 1 wound taken, 1 treated |
| Infected | 59 at the start, 49 left at the end. Up to 7 active at once |
| Weather seen | Clear, overcast, storm. Light from 0.015 to 0.995 |

| Check | Observed |
|---|---|
| K05 · perspective | Either device toggles once per press. The view changed no speed, reach, prompt or saved byte. Boom length matched to 1e-6 from 30 to 240 Hz. A wall at 1 m held the camera at 1 m in the same frame |
| K08 · conservation | Loot, crafting and use all pass through inventory commands. The replay from opening stock matched |
| K09 · persistence | 20 more disk round trips with weather, search, crafting and infected active at once. A save written by Package 9 code loaded and continued identically |
| K11 · workload | With 40 infected beside the player, 25 became active and 15 stayed a group. None were lost |
| K12 · weather | Two sessions with one seed stayed identical for 48,000 steps. All five states and a mistral occurred |
| D-008 | Twelve shots at a door and twelve at nothing gave equal results, HUD, inventory and strain in both views |
| UE sources | `test_ue_contract` passed. Four deliberate faults in the camera code each made it fail. The two changed camera and character files also passed a GCC syntax check against temporary stand-ins. Neither proves UE API use |

**Defects found and fixed**

- A session with footprints on damp ground wrote a save that the loader rejected. The run failed at 3,240 s. A regression test failed before the fix and passes after it.
- Infected stopped following a sound after a few seconds, or when a group split up near the player. Tests fail if either half of the fix is removed.
- `CraftingWorld::check` clashed with Unreal's `check` macro. The stand-in check exposed it. The method is now `can_craft`, and the contract test rejects such names.

## 2026-12-25 · Package 9 · K05 / K07–K09 / K20

Claude Code tested the uncommitted working tree based on `3ad075d` on branch `pkg-9-ue-fps-vertical-slice`. Debian 13 x86-64, Intel Xeon VM, 8 logical CPUs, GCC 14.2.0, CMake 3.31.6, Ninja, Python 3.13, Node 24.24.0. CPU only. The baseline before changes was 8/8 CTest suites.

**NOT RUN:** UE 5.5 header tool, compilation, Editor, packaging and play on the Lenovo. MSVC build of the Package 9 core. Physical keyboard, mouse or controller. FPS. No gate closed.

**Release** — clean build, zero compiler warnings. [Commands](../core/survival_core/README.md#reproduce-package-9-on-linux).

```text
 1/11 Test  #1: test_inventory_invariants ........   Passed    0.22 sec
 2/11 Test  #2: test_simulation_stealth ..........   Passed    0.02 sec
 3/11 Test  #3: test_input_abstraction ...........   Passed    0.00 sec
 4/11 Test  #4: test_combat_medical ..............   Passed    0.00 sec
 5/11 Test  #5: test_vehicles_mobility ...........   Passed    0.02 sec
 6/11 Test  #6: test_shelter_logistics ...........   Passed    0.00 sec
 7/11 Test  #7: test_physiology_survival .........   Passed    0.00 sec
 8/11 Test  #8: test_bodycam .....................   Passed    0.00 sec
 9/11 Test  #9: test_ue_contract .................   Passed    0.02 sec
10/11 Test #10: test_atomic_persistence ..........   Passed    0.04 sec
11/11 Test #11: test_vertical_slice ..............   Passed    0.05 sec
100% tests passed, 0 tests failed out of 11
Total Test time (real) =   0.40 sec
```

**AddressSanitizer and UndefinedBehaviorSanitizer** — clean Debug build, zero compiler warnings, leak checking on. 11/11 passed in 4.19 s with no sanitizer report. GCC 14 raised a false `-Wmaybe-uninitialized` inside its own `<regex>` header in the first run. That one warning is now disabled for `test_ue_contract` only.

**Other suites** — `/tmp/sg-venv/bin/pytest -q` and `node tools/graybox_viewer/tests/logic.js` exited 0. The three skips need the raw OSM snapshot, which this machine does not have. A build with `BUILD_PERSISTENCE=OFF` passed its 9 suites.

```text
.....................sss........                                         [100%]
29 passed, 3 skipped in 1.42s
```

| Check | Observed |
|---|---|
| K05 · input and comfort | The same action sequence on each device gave identical save bytes. Repeated events, menu changes and text entry left no stuck holds. Camera poses matched to 1e-6 from 30 to 240 Hz. Comfort 0 removed all involuntary motion. |
| K07 · dead tablet | The full physical view compared equal at 0% and 100%. Transfer, split, merge, assign, clear and drop succeeded at 0%. |
| K08 · conservation | Reload, firing, stations, boards and fuel matched expected totals. Stale, unopened and out-of-reach requests changed nothing. |
| K09 · persistence | 20/20 disk saves, alternating devices, restored byte for byte by a second host. A missing file, a missing hook and a save without a player left the live session unchanged. |
| D-008 | Twelve shots at a door and twelve at nothing gave equal results, HUD, inventory and camera strain. |
| Step safety | A 2.02 s hitch ran 5 steps and reported 1.75 s dropped. Testing found that door sounds could fill the queue and stop the world while a generator ran. The test failed before the fix and passed after it. |
| UE sources | `test_ue_contract` passed. Nine deliberate faults, one at a time, each made it fail. Separately, all ten `.cpp` files passed a GCC syntax check against temporary hand-written UE stand-ins kept outside the project. Neither check proves UE API use. |

| K01 | Clean build/package; command exit, launch | Reproducible successful install/build/launch | M0+ | Linux standalone Release and sanitizer builds passed. Earlier MSVC x64 static libraries built. UE package and launch NOT RUN |
| K02 | Packaged FPS, 1% low, frame times; 3×5 min identical route | ≥60 avg, ≥30 1% low at 1080p balanced; report hitches | M1+ | NOT RUN |
| K03 | Peak RAM/VRAM, disk used via profiler | ≤26 GB RAM, ≤7.2 GB VRAM as planning budget, no paging/crash; disk budget measured | M0+ | NOT RUN |
| K04 | Map geometry QA, seam tests and counts | 10 reference points ≤5m horizontal (proposed); zero visible tile gaps, documented elevation tolerance | M0/M1 | 2,148 D-022 rows, 3,004 loot anchors and 1,000,000 surface cells checked offline. Independent controls and UE seams NOT RUN |
| K05 | Input completion + motion comfort | 100% core movement/interact actions on both inputs; no trapped interaction in 20 trial cases; subjective owner check | M1 | Browser switching and terrain math checked. Physical input and comfort acceptance NOT RUN |
| K06 | Inventory access/close; button count and time | Default/explicit open and instant close ≤1 deliberate input; transfer ≤2 inputs in common cases; ≥90% task completion in 10 scripted tasks on each input | M2 | NOT RUN |
| K07 | Battery fallback UI | 100% essential carry/equip/transfer actions available at 0% tablet; no hidden dependency | M2 | Linux core projections and Chrome mockup markup equal at 0% and 100%. Full gameplay tasks NOT RUN |
| K08 | Item consistency under transfers, nested storage | 0 duplicates/loss/cycles in 100 randomized transfers + conflicting attempts | M2+ | Linux core passed 1,000 randomized moves and 726 rejections. Cargo added 1,000 moves and 292 rejections. Stale revision checks passed. [Grid and transfer rates](#package-19) |
| K09 | Save/load state comparison | 20 save/reload runs, 100% expected persistent state restored; test interrupted save, keep last valid snapshot | M2+ | 25/25 Linux inventory round-trips byte-identical. Combat and vehicle in-memory restores passed. Truncated input rejected. Linux 20/20 six-world memory restores per profile. Windows 20/20 six-world disk round trips, truncation and checksum fallback passed |
| K10 | Stealth/perception controlled scenarios | Intended dark/quiet vs illuminated/noisy ordering in ≥90% of repeatable scripted scenarios; avoid AI omniscience | M3 | Core hearing comparison passed at 10 m. Rendered pilot NOT RUN |
| K11 | Infected workload | 25 active infected in pilot with K02 target (scale only after measured); count active/distant | M3+ | [Linux CPU profile](#package-19) with 32 active agents. Rendered pilot NOT RUN |
| K12 | Simulation clock and resource invariants | Deterministic clock/sleep and correct elapsed-time update; track objects expire within budget; no negative resources | M3 | Windows fixed steps, day scaling, sleep interruption, midnight and battery depletion passed |
| K13 | Fictional damage/destruction persistence | 100% scripted materials/object states agree with spec after save and restart | M4 | Five materials and five component kinds tested in memory. Packaged restart NOT RUN |
| K14 | Transport/base transactions | 20 load/unload/fuel transfer and restart scenarios; conservation, zero failed invariant; user can drive with controller | M5 | 20/20 Linux in-memory transport scenarios passed. Windows base logistics passed. Controller and process restart NOT RUN |
| K15 | Playability | Owner completes 30–60 min loop without game-breaking defects; document 3 major pain points and fixes | M6 | NOT RUN |
| K16 | Private co-op consistency | 2 clients minimum, then 4; 30-min sessions, 100 contested transfers no loss/dup, reconnect restores state | M8 | NOT RUN |
| K17 | Network reliability | Test 50/100/150ms artificial latency and packet loss; no state corruption; establish tick/traffic budgets from benchmark | M8 | NOT RUN |
| K18 | Map scalability | GB/km² by urban/rural cell, shared asset bytes, import time, streamed VRAM/RAM and FPS; expand only if core target sustained | M1/M7 | 22-file pilot 11,320,543 bytes including four DataTable CSVs. UE benchmarks NOT RUN |
| K19 | Asset provenance | 100% distributed third-party assets/data with source, license/attribution, retrieval date/revision | All | Two data sources and viewer CDN modules recorded. No distribution inventory |
| K20 | Regression discipline | All core invariant suites pass, build evidence and test settings recorded before merge | All | [Package 19 Linux](#package-19) passed 184/184 pytest, 12/12 Node, context lint and 9/9 CTest in both builds. Earlier Windows 8/8 CTest, compiler 17 passed and 3 skipped. Engine suites NOT RUN |

Evidence format: date, commit, test ID, exact command/scenario, hardware/settings, observed values, pass/fail, artifact location and reviewer. Baselines can be revised with owner; retain historical measurements. Performance improvement is not demonstrated by spec alone.

## Package 19

2026-12-25 · K01 / K08–K14 / K20 · Codex reviewed the working tree based on `75ead06` on `pkg-19-performance-benchmarks-and-ci-qa`. Debian 13.8, Linux 6.12.115+ x86-64 KVM, Intel Xeon Processor (family 6, model 207), 8 logical CPUs. Single-threaded CPU workload. GCC 14.2.0, CMake/CTest 3.31.6, C++20, `-Wall -Wextra -Wpedantic`. Release used `-O3 -DNDEBUG` followed by the project's `-O2`. Debug used `-g` with the sanitizers below and no forced optimization. Python 3.13.5, pytest 9.2.0 and Node 24.24.0.

**Baseline and target.** Package 3 timed 1,000 simulation-only ticks in a different scene. Package 15 passed 8 CTest, 155 pytest and 12 Node cases. This first [integrated profile](../context/15-technical/design.md) targets reproducible final state, zero nonfinite values, valid timings, exact restores and passing regression suites. The 50 ms interval supplies an overrun count. No host latency threshold has been adopted.

**Release observations.** Three successive Markdown processes each ran two 32-agent passes, 200 warm-up and 10,000 timed updates per pass. Values below come from the same numbered process across tables. Time units are µs unless stated.

| Run | Measured call | p50 | p95 | p99 | Max | Over 50 ms |
|---|---|---:|---:|---:|---:|---:|
| 1 | Drive + session | 3.666 | 6.138 | 8.964 | 55.210 | 0 |
| 2 | Drive + session | 3.635 | 6.135 | 6.880 | 43.201 | 0 |
| 3 | Drive + session | 3.620 | 4.472 | 4.980 | 33.301 | 0 |
| 1 | Simulation / stealth | 3.440 | 4.383 | 5.035 | 34.009 | 0 |
| 2 | Simulation / stealth | 3.472 | 4.395 | 5.070 | 26.741 | 0 |
| 3 | Simulation / stealth | 3.482 | 4.375 | 5.012 | 25.654 | 0 |

| Run | Mean impact | Medical step | EV step | Shelter step | Physiology step |
|---|---:|---:|---:|---:|---:|
| 1 | 0.122 | 0.043 | 0.100 | 0.103 | 0.106 |
| 2 | 0.103 | 0.042 | 0.098 | 0.103 | 0.105 |
| 3 | 0.099 | 0.041 | 0.105 | 0.102 | 0.105 |

| Run | Grid items/s | Lookup items/s | Transfer items/s | Save MB/s | Load MB/s | Mean round trip |
|---|---:|---:|---:|---:|---:|---:|
| 1 | 78,854,151 | 28,549,125 | 265,911 | 33.098 | 41.375 | 5,156.624 |
| 2 | 80,291,685 | 27,563,559 | 262,703 | 34.102 | 42.756 | 4,998.234 |
| 3 | 79,189,545 | 28,430,229 | 260,233 | 34.162 | 42.929 | 4,984.429 |

Inventory rates rounded to whole items/s. Each process verified 2,048 transfers and 20/20 byte-identical atomic in-memory restores of **94,821 bytes**. Both replays and a separate JSON smoke run agreed on checksum `14013961197796130436` with zero nonfinite values. JSON parsed successfully. The decimal checksum travels as a string. No disk throughput, collision, pathfinding, network or rendering workload.

**Local QA.** Release **9/9 CTest in 0.98 s** and ASan + UBSan Debug **9/9 in 31.50 s**. The benchmark suite took 0.62 s and 20.31 s respectively. GCC emitted no warnings. **184/184 pytest** including 29 linter cases, **12/12 Node** and **one successful context lint**. Zero skips. Three raw geodata cases used synthetic inputs. No broken local links or unknown decision IDs surfaced. A separate Release build with both `BUILD_TESTING` and `BUILD_PERSISTENCE` off built the core alone by default and the explicit CLI target reproduced the checksum.

```bash
rel=/tmp/sg-build-pkg19-rel
asan=/tmp/sg-build-pkg19-asan
cmake -S core/survival_core -B "$rel" -DCMAKE_BUILD_TYPE=Release
cmake --build "$rel" --parallel 4
(cd "$rel" && ctest --output-on-failure)
cmake -S core/survival_core -B "$asan" -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie" \
  -DCMAKE_EXE_LINKER_FLAGS=-no-pie
cmake --build "$asan" --parallel 4
(cd "$asan" && ctest --output-on-failure)
for i in 1 2 3; do (cd "$rel" && ./survival_bench --markdown) | tee "/tmp/pkg19-$i.md"; done
"$rel/survival_bench" --json > /tmp/pkg19-bench.json
python3 -m json.tool /tmp/pkg19-bench.json
/tmp/sg-venv/bin/pytest -q
/tmp/sg-venv/bin/python tools/context_lint.py
node tools/graybox_viewer/tests/logic.js
```

CTest logs reside under each build's `Testing/Temporary/LastTest.log`. Local console captures include `/tmp/pkg19-{rel,asan,pytest,node}.log`. The [Ubuntu workflow](../tools/ci/github-actions-ci.yml) awaits hosted execution. Next repeat the profile under MSVC and compare against a packaged restart trace after the six-world bridge is ready. UE 5.5 Editor, Lenovo GPU, K02/K03, physical controls and gameplay gates remain unverified for this package.

## 2026-12-25 · Package 15 · K04 / K05 / K10 / K14 / K18–K20

Codex reviewed the working tree based on `32b576f` on `pkg-15-viewer-ecology-and-ue-datatables`. Debian 13.8 x86-64 Intel Xeon guest, 8 logical CPUs. Python 3.13.5, pytest 9.2.0, Node 24.24.0, one offline compiler process per export. GCC 14.2.0 and CMake/CTest 3.31.6, Release with `-O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -O2`. [Bridge tests](../tools/world_compiler/tests/test_ue_bridge.py) · [Viewer tests](../tools/graybox_viewer/tests/) · [Manifest](../data/gemenos_pilot/manifest.json).

| Check | Baseline | Experiment target | Observed |
|---|---|---|---|
| K04 / K10 · ground | Python grid only | JS parity at every cell centre and direct lookup | 1,000,000/1,000,000 material matches and 1,000,000 indexed row reads after decode. Edges, boundary ownership, malformed grids and nonfinite inputs checked. |
| K04 / K05 · review | No ecology HUD | Same ground class when changing view | Chrome Walk at Le Fauge showed asphalt 0 dB, then stream bank +2 dB on moving left. V retained that reading in Chase. Moving right returned to asphalt. Orbit hid the readout. |
| K04 / K14 · sites | JSON anchors | Four independently selectable layers | 20 water, 3 forage, 57 shelter, 55 chokepoint buttons. 34 vehicle and 21 foot-only candidates. Browser picked farmland `way/176802918` and the vehicle crossing by ID. |
| K18 / K19 · footprint | 18 files, 10,847,953 bytes | Stay under 15,000,000 bytes, preserve provenance | 22 files, **11,320,543 bytes**. CSVs total 471,324 bytes. Manifest 15,567 bytes. Prior payloads unchanged, both source credits retained. |
| K20 · export | No CSV handoff | Unique case-insensitive Name per table, complete joins, matching hashes | 2,148 buildings, 57 clusters, 20 water nodes, 55 chokepoints. Both fresh processes matched all five digests below. Full QA passed. Corrupt inputs, stale summaries, changed transforms, broken cluster joins and rehashed CSV edits were rejected. |
| K20 · regression | Package 14 passed 135 pytest, 9 Node and 8 CTest cases | Zero failures or skips | **155/155 pytest in 20.83 s**, **12/12 Node**, **8/8 CTest in 0.32 s**. Loopback TCP served the exact ecology bytes. Peer, Host, traversal, symlink and unlisted CSV checks passed. |

| File | Bytes | SHA-256 on both runs |
|---|---:|---|
| `manifest.json` | 15,567 | `bda03a311c9ded9ada5dd4726fab9789325a5b24b8c1d63f7525a6a11dfd8e39` |
| `DT_GemenosBuildings.csv` | 453,144 | `66275965b2fbae1c1ed66e025d6f6eebc1e82b29b52d6e0fe82367df7f75eec0` |
| `DT_GemenosChokepoints.csv` | 7,570 | `4b4ceb4ad110161ffab48ca68e8a8fdd5d75107eeddef70113f71caf1d56dbfc` |
| `DT_GemenosShelterClusters.csv` | 8,365 | `6e84f6618f67b094196079d6a01da0f6cd45852cff3c6adcacb29ad780c4cbd0` |
| `DT_GemenosWaterNodes.csv` | 2,245 | `40f95414ea78a6790860677095691ad05dc8fa07892558aabd14cf23de40a09d` |

```bash
source /tmp/sg-venv/bin/activate
export PYTHONPATH="$PWD/tools"
for seed in 42 73; do
  PYTHONHASHSEED=$seed python -m world_compiler export-ue-datatables --bundle data/gemenos_pilot
  sha256sum data/gemenos_pilot/{manifest.json,ue_datatables/*.csv} > /tmp/pkg15-$seed.sha
done
cmp /tmp/pkg15-{42,73}.sha
python -m world_compiler qa --bundle data/gemenos_pilot
find data/gemenos_pilot -type f -exec wc -c {} +
node tools/graybox_viewer/tests/logic.js
unset PYTHONPATH
/tmp/sg-venv/bin/pytest -q
cmake -S core/survival_core -B /tmp/pkg15-core -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/pkg15-core --parallel 4
ctest --test-dir /tmp/pkg15-core --output-on-failure
```

Browser plugin not available. The local Playwright 1.65.2 wrapper ran the [smoke flow](../tools/graybox_viewer/tests/browser_smoke.py) with headless Chrome 157.0.8103.78, SwiftShader and the existing pinned CDN modules. Reproduce the interaction test outside the compiler environment with `python3 tools/graybox_viewer/tests/browser_smoke.py`. At 1440 × 900 the wrapper additionally toggled all layers and both access filters. It captured the Chase HUD at 375 × 800. The smoke flow checked horizontal overflow at widths 1024, 800 and 375. Chrome reported ReadPixels stalls during capture. No page errors on the passing run. A direct overview click initially hit an overlapping junction. Distant pins are smaller and the picker provides access to every site. A synthetic boundary expectation was fixed by populating the southern test row. Local logs include `/tmp/pkg15-{browser,node,pytest}.log` and `/tmp/pkg15-core/Testing/Temporary/LastTest.log`.

The CSV and viewer checks used the real checked-in pilot. Three raw pipeline cases used synthetic fixtures because the archive was absent. No measured acoustic levels, AI response, passability, performance, controller, license clearance, UE import or packaged run. Next verify row structs, reimport and ground contact after the Windows build.

## 2026-12-25 · Package 14 · K04 / K10 / K12 / K14 / K18–K20

Codex reviewed the working tree based on `3e531ca` on `pkg-14-world-ecology-and-context-coherence`. Debian 13.8 x86-64, Intel Xeon guest, 8 logical CPUs, one offline compiler process per build. Python 3.13.5, pytest 9.2.0, NumPy 2.5.5, Rasterio 1.5.2, Shapely 2.2.0, Node 24.24.0. GCC 14.2.0 and CMake/CTest 3.31.6, Release with `-O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -O2`. CPU only. [Manifest](../data/gemenos_pilot/manifest.json) · [Tests](../tools/world_compiler/tests/test_ecology.py) · [Audit](../context/README.md).

| Check | Baseline | Experiment target | Observed |
|---|---|---|---|
| K04/K10 · surfaces | No spatial material lookup | One class per 4 m cell across the 4 × 4 km surround | 1,000,000/1,000,000 cell-centre lookups matched the encoded classes. Asphalt 9,419, gravel trail 35,144, scree 300,698, pine/garrigue 359,433, forest floor 243,825, urban paved 48,878, stream bank 2,603. Edge and invalid-coordinate tests passed. |
| K04/K12 · resources | 15 waterways and 115 land-use polygons | Source-linked water and forage, bounded exposure | 20 bank nodes (9 river, 10 stream, 1 named spring), 3 farmland pockets, 247 ridge zones. Core subset 16, 2 and 60. No tagged orchard. |
| K04/K14 · logistics | 257 high-tier kits, 533 road/trail lines | Cover each high kit once and retain source IDs at crossings and cuts | 257/257 in 57 groups including 18 singletons. 55 points (33 road cuts and 22 water crossings), 34 vehicle candidates. Core 25 points including 7 vehicle candidates. |
| K18/K19 · offline volume | 17 files, 9,787,802 bytes, previous review ceiling 10 MB | Package 14 total below 15,000,000 bytes, preserve both source credits | 18 files, **10,847,953 bytes** including 1,058,896 bytes of ecology and 14,301 bytes of manifest. 12 local dependencies. Original 16 payloads retained. [Provenance](../ASSET_PROVENANCE.md) updated. |
| K20 · repeatability | No ecology checksum | Two fresh processes, identical hashes and full bundle QA | Hash seeds 42 and 73 produced the same pair below. QA passed. Tests also rebuilt a copy stripped of the ecology artifact and summary. |
| K20 · regression | Package 11 had 108 pytest, 9 named Node and 8 CTest cases | All pass with zero skips | **135/135 pytest in 14.02 s** including 27 ecology cases, **9/9 Node**, **8/8 CTest in 0.33 s**. Zero failures or skips. |

| Artifact | SHA-256 on both runs |
|---|---|
| `ecology_zones.json` | `39ac192405f8e2c156a871db4a8191f466dc7c216ec37e94d080b99994d42870` |
| `manifest.json` | `b4758f57f6ae4c2e0f9bc0bf35a67d4a3cb0fac2519922914b3c424ade7032ff` |

```bash
source /tmp/sg-venv/bin/activate
export PYTHONPATH="$PWD/tools"
for seed in 42 73; do
  PYTHONHASHSEED=$seed python -m world_compiler build-ecology --bundle data/gemenos_pilot
  sha256sum data/gemenos_pilot/{ecology_zones,manifest}.json | tee /tmp/pkg14-$seed.sha
done
cmp /tmp/pkg14-{42,73}.sha
python -m world_compiler qa --bundle data/gemenos_pilot
wc -c data/gemenos_pilot/*
/tmp/sg-venv/bin/pytest -q
node tools/graybox_viewer/tests/logic.js
cmake -S core/survival_core -B /tmp/pkg14-core -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/pkg14-core --parallel 4
ctest --test-dir /tmp/pkg14-core --output-on-failure
```

The enrichment tests used the actual checked-in pilot. Three [raw pipeline cases](../tools/world_compiler/tests/test_pipeline.py) used synthetic fixtures because the original IGN/OSM cache was absent. The new static data provide scenarios for K10/K12/K14. No runtime material response, resource collection, driving route, independent survey, licensing clearance, browser smoke, Unreal build, controller, packaging or performance result was measured here. Next inspect a crossing and both sides of the core boundary in a trial cell. The Windows build and importer remain blockers.

## 2026-12-25 · Package 11 · K04–K07 / K10 / K12 / K15 / K19–K20

Codex reviewed the working tree based on `b8b1683` on `pkg-11-graybox-viewer-fps-replay`. Debian 13.8 x86-64 Intel Xeon guest, 8 logical CPUs. Python 3.13.5, pytest 9.2.0, Node 24.24.0. GCC 14.2.0, CMake/CTest 3.31.6, four-job Release build with `-O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -O2`. [Runbook](../tools/graybox_viewer/README.md) · [Tests](../tools/graybox_viewer/tests/).

| Check | Baseline | Experiment target | Observed |
|---|---|---|---|
| K04 · D-022 | Six preview types in the viewer | One gameplay row per pickable box | 2,148/2,148 joined with reversed template order. Five family totals matched the manifest. Chrome selected `way/1589185565` by search and raycast. |
| K04/K05 · exploration | Orbit only | Shared grounded movement, camera clearance and focus-safe switching | Node sampled chase from 64,009 grid vertices with varying yaw, pitch and stance, all at least 0.35 m clear within 0.000001 m tolerance. A separate ridge test caught an intervening obstruction. Chrome exercised drag, pointer lock, sprint, crouch and V. Search, select and dialog focus suppressed V. |
| K06/K07 · mock inventory | Package 4 single dialog | Retain power independence during exploration | I released pointer lock and opened inventory. Physical HTML matched at 100% and 0%. Torch moved to Pouch at 0%. Tab opened from canvas focus. No timed physical input tasks. |
| K10/K12 · lighting | Clock and weather readouts | Check daylight direction, colour, fog order and wrap | Five selectable presets tested. Midnight and 24:00 matched. Chrome selected all five and displayed 24:00. No AI detection or weather physics measured. |
| K15/K19 · replay | No browser trace | Read a complete hour with three permitted event categories | Verified 320 retained rows and 14 events against a local 721-row Package 10 export. Three encounters, six departures and five shelter entries. All 319 interpolation intervals checked, inventory stepped at snapshots. End load 13.340 kg. [Source and projection](../tools/graybox_viewer/README.md#data-and-reproduction) recorded. Owner playability and release clearance remain open. |
| K20 · regression | Before edits, 78 passed in 8.61 s and Node exit 0 | Zero failures and skips | **108 passed in 8.53 s** on final verification, after 108 passed in 8.82 s (66 compiler, 42 viewer). Both Node invocations passed **9/9** named tests plus existing assertions. Standalone **8/8 CTest** passed in **0.31 s**. Two browser smoke runs exited 0. |

```sh
/tmp/sg-venv/bin/pytest -q
node tools/graybox_viewer/tests/logic.js
node --test tools/graybox_viewer/tests/logic.js
cmake -S core/survival_core -B /tmp/pkg11-core -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/pkg11-core --parallel 4
ctest --test-dir /tmp/pkg11-core --output-on-failure
python3 tools/graybox_viewer/tests/browser_smoke.py
python3 tools/graybox_viewer/tests/browser_smoke.py /tmp/pkg11-full.json
```

The [HTTP tests](../tools/graybox_viewer/tests/test_viewer.py) checked loopback TCP, literal routes, MIME, trace byte equality, Host and peer restrictions, path traversal and a symlink escape. Compiler integration still uses the Package 12 synthetic raw fallback. Headless Chrome 157.0.8103.78 with Playwright 1.65.2 and SwiftShader enabled ran at 1440 × 900. The script also checked horizontal overflow at 1024, 800 and 375 px. The second picker input was a temporary copy of the local export. Only the compact projection ships. During development two smoke expectations were corrected after checking substring matches (`villa` includes `village_house`) and the fixture's final load. Chrome logged ReadPixels stall warnings during inspection. Local logs include `/tmp/pkg11-core/Testing/Temporary/LastTest.log`, `/tmp/pkg11-browser.log` and `/tmp/pkg11-sample-browser.log`.

The CTest run covers this branch's standalone core. The simulation export was read as data. No new headless hour, UE5 build, packaged restart, wall collision, survey, controller or FPS measurement. Next compare the same workshop and approach in a playable trial cell after engine integration.

## 2026-12-25 · Package 12 · K04 / K18–K20

Codex reviewed the working tree based on `3ad075d` on `pkg-12-building-templates-pipeline`. Debian 13.8 x86-64, Intel Xeon KVM guest, 8 logical CPUs. Python 3.13.5, pytest 9.2.0, Shapely 2.2.0, GEOS 3.14.1 and Node 24.24.0. Single compiler process per run, CPU only, no GPU workload. [Bundle manifest](../data/gemenos_pilot/manifest.json) · [Reproduction](../tools/world_compiler/README.md) · [D-022 tests](../tools/world_compiler/tests/test_templates.py).

| Check | Baseline | Target for this experiment | Observed |
|---|---|---|---|
| K04 · coverage | Six preview types, no gameplay layer | One sorted gameplay row per source ID, five valid archetypes | 2,148/2,148 unique matches. Residential 843, rural_agricultural 134, commercial 39, civic_industrial 27, ruin_shed 1,105. 17 of 20 variants present. Core subset 42. |
| K04 · geometry | Box dimensions and anchors only | Positive dimensions and floors, at least one opening per non-ruin, all loot inside | 2,142/2,142 non-ruins have a door. 2,223 doors and 4,342 windows within 1 mm of exterior. 3,004/3,004 anchors strictly inside including checks against holes. Tested actor-local cm and yaw conversions. |
| K18 · offline volume | 16 files, 8,589,661 bytes | Remain below 10,000,000 bytes | 17 files, 9,787,802 bytes. Gameplay layer 1,197,205 bytes and manifest 13,046 bytes. No change to original 15 payloads. |
| K19 · derivation | Five archived source records in manifest | Trace new layer to existing inputs | Gameplay layer derived from OSM attributes and geometry in `buildings.json`. IGN height sample joined for placement. [Provenance](../ASSET_PROVENANCE.md) updated. No new downloads or release clearance. |
| K20 · repeatability | No gameplay checksum | Two independent processes, same layer and manifest bytes | Seeds 42 and 73 matched the hashes below. Complete bundle QA passed. |
| K20 · tests | Before changes, `/tmp/sg-venv/bin/pytest -q -rs` gave 29 passed, 3 skipped | Zero failures or skips with offline inputs, separate Node pass | **78 passed in 8.37 s**, zero failures or skips. 66 compiler including 46 new D-022 cases and 12 viewer. Node exit 0. |

```bash
for seed in 42 73; do
  PYTHONPATH=tools PYTHONHASHSEED=$seed /tmp/sg-venv/bin/python -m world_compiler classify-buildings --bundle data/gemenos_pilot
  sha256sum data/gemenos_pilot/{building_templates,manifest,buildings}.json
done
PYTHONPATH=tools /tmp/sg-venv/bin/python -m world_compiler qa --bundle data/gemenos_pilot
/tmp/sg-venv/bin/pytest -q
node tools/graybox_viewer/tests/logic.js
```

| File | SHA-256 on both runs |
|---|---|
| `building_templates.json` | `c51f98c904d6bdf1c952b858ddd6668dae1d76ae27d7eb0eb0197f5a6d5d48cf` |
| `manifest.json` | `0d43c6762049d00615aec7087e07fbb9b3fa14506aacb7eeeb0b240c7362284e` |
| `buildings.json` | `b4e67e1d807388f7a5dc0a4013194a4e0aefce58ca156e2c530368a6675a7c91` |

**Evidence boundary** — The enrichment, coverage, containment and placement tests read the checked-in Gémenos data. A separate test repeated enrichment with just the original manifest fields and `buildings.json`, then loaded all rows under Python `-S`. The raw cache was absent. Three [pipeline cases](../tools/world_compiler/tests/test_pipeline.py) exercised two complete builds, cache corruption and alignment on temporary synthetic inputs. Original IGN/OSM replay and independent survey accuracy remain unverified here. No K14 gameplay run, UE editor or packaged tests, frame times, streaming, controller or licensing gate claimed. Next check a trial cell in Package 6b.

## 2026-12-22 · Package 8 · K01 / K08–K10 / K12 / K14 / K20

Codex verified the uncommitted working tree based on `fd53a3b` on branch `pkg-8-windows-shelter-survival-persistence`. Windows Lenovo 83LT, AMD Ryzen 9 8940HX, VS 2022 Community, MSVC 19.44.35230.0, MSBuild 17.14.60+43b635718, Windows SDK 10.0.26100.0. Release x64 C++20, `/W4 /permissive- /EHsc /utf-8`. No graphics workload or performance claim. Earlier dated results below describe their own revisions.

**Baseline** — MSVC C2017 and C3850 at inventory test line 161. Native Python failed layer statistics and the accented landmark check. The sandbox also denied MSBuild FileTracker and pytest temporary directories. Final verification used native access. The first expanded CTest run passed 7/8. A partial battery charge prevented blackout. Accounting for partial draw fixed the failing scenario.

**Build evidence** — Run the [six Windows commands](../core/survival_core/README.md#reproduce-package-8-on-windows). For both requested trees, an additional `cmake --build <tree> --config Release --target clean` followed configure and preceded the parallel build. Both configure/build pairs exited 0 with no compiler warnings. Both produced separate `survival_core.lib` and `survival_persistence.lib`. The extra isolation check below exited 0 and produced only `survival_core.lib` (2,426,698 bytes).

```powershell
cmake -S core/survival_core -B build/core-win64-pure -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=OFF -DBUILD_PERSISTENCE=OFF
cmake --build build/core-win64-pure --config Release --parallel
```

**Final tests** — Both commands exited 0. Python 3.13.17 used cp1252, `sys.flags.utf8_mode == 0` and unset `PYTHONUTF8`. The three skipped cases in `test_pipeline.py` require the missing raw OSM snapshot. No raw data fetched.

```text
1/8 Test #1: test_inventory_invariants ........   Passed    1.06 sec
2/8 Test #2: test_simulation_stealth ..........   Passed    0.10 sec
3/8 Test #3: test_input_abstraction ...........   Passed    0.06 sec
4/8 Test #4: test_combat_medical ..............   Passed    0.07 sec
5/8 Test #5: test_vehicles_mobility ...........   Passed    0.13 sec
6/8 Test #6: test_shelter_logistics ...........   Passed    0.09 sec
7/8 Test #7: test_physiology_survival .........   Passed    0.07 sec
8/8 Test #8: test_atomic_persistence ..........   Passed    0.81 sec

100% tests passed, 0 tests failed out of 8

Total Test time (real) =   2.46 sec

.........sss........                                                     [100%]
17 passed, 3 skipped in 3.76s
```

- K09 checked 20/20 six-world disk restores and next-step equality, stale generations and inventory revisions, a valid checksum over mismatched revisions, blocked and orphaned temporary files, primary truncation, checksum corruption and two invalid copies. Last-good recovery passed within one process.
- K08/K10/K12/K14 coverage includes timed work and repair, material and fuel spending, storage condition, sound queue saturation, infected hearing, brownout, blackout, sleep across midnight, threat interruption, cold, heat and consumption. Tuning remains experimental.
- Local logs are `build/core-win64{,-test}/package8-*.log`, `build/core-win64-test/Testing/Temporary/LastTest.log` and `build/core-win64-pure/package8-build.log`. No power-cut, physical controller, Unreal module link, editor launch, packaged restart or FPS measurement. All product gates remain open.

## 2026-12-18 · M0 Package 1

Baseline on 2026-12-17 was NOT RUN for all KPIs. Evidence below covers the working tree based on `0215ea8`, reviewed by Codex on Debian 13 with Python 3.13.5, GCC 14.2 and Git 2.47.3. No Windows machine, GPU workload or performance settings used. This entry records console results. Temporary checks and header stand-ins are not part of the project.

| Check | Scenario and observed result |
|---|---|
| K19 · inventory | [13 candidate records](../ASSET_PROVENANCE.md) and [boundary review](../LICENSE_AUDIT.md). No imported payloads or release inventory. Distributed coverage is unmeasured. |
| K20 · configuration | `python3 -m json.tool unreal/SurvivalGame.uproject` exited 0. Python strict ConfigParser with case preserved and `=` delimiter parsed all three INIs. Checked module, plugin, RHI, map, input classes and version. UE interpretation pending. |
| K20 · sources | `g++ -std=c++20 -Wall -Wextra -Werror -pedantic -fsyntax-only` with public headers and temporary minimal UE declarations passed both translation units. Three C# rule files passed a narrow declaration, constructor and statement pattern check. Two PowerShell files passed delimiter and CRLF checks. No C# compiler, PowerShell parser or script execution here. |
| K20 · repository | `git check-ignore --no-index` matched 29 exclusions and preserved five source/manifest examples. `git check-attr` verified four binary types and ten line-ending cases. Local document links resolved. `git diff --check` passed for tracked changes. |

K01–K18 remain NOT RUN. No core invariant suite exists yet. UHT, UBT, Editor, packaging, gameplay tests and measurements await [Windows verification](../unreal/README.md). Neither K19 nor K20 has passed its release gate.

## 2026-12-18 · M0 Package 2 · GEO-01

Baseline at `c1f44b5` was no compiler run. Codex reviewed the uncommitted working tree on Debian 13 x86-64, Intel Xeon VM with 8 logical CPUs, Python 3.13.5, pytest 9.2.0. CPU only, one compiler process, no game workload. [Runbook and proposed AOI](../tools/world_compiler/README.md) · [tool versions, input hashes and outputs](../data/gemenos_pilot/manifest.json).

| Check | Observed |
|---|---|
| K04 · internal alignment | 63 named features across the surround, 12 in the core with 11 distinct names. Ten labels on the map. Tests checked OSM names and source anchors, centroid samples against the same IGN mosaic, and exact uint16 agreement at 505² shared vertices. Maximum observed tile overlap difference before blending 0.11847 m. Core vertex range 165.18–661.23 m, surround 107.68–788.11 m. Independent ≤5 m survey check, road grades and UE visual seams NOT RUN. |
| K18 · offline volume | 67,573,212 input bytes excluding sidecars. 16 compiled files including manifest, 8,589,661 bytes, below the 10 MB review target. GLB 2,217,468 bytes. The two overlapping landscape sets use 1,553,983 and 2,074,108 bytes. One timed cached compile including QA took 4.171 s wall time. No import, shared asset or packaged streaming measurements. |
| K19 · provenance | [Batch inventory](../ASSET_PROVENANCE.md) covers four IGN responses and one Overpass response with retrieval dates and SHA-256. 2,148/2,148 building heights and 2,130/2,148 floor counts estimated. Tile vintage, vertical datum and release review open. No distribution inventory, so coverage against the 100% target remains unmeasured. |
| K20 · Linux regression | With `PYTHONPATH=tools`, `.venv/bin/python -m world_compiler fetch` reused the live cache, `time .venv/bin/python -m world_compiler compile` and `.venv/bin/python -m world_compiler qa` exited 0. 2,148 footprints, 533 roads/trails (142,331.37 m), 15 waterways, 115 land-use polygons and 63 landmark records. `.venv/bin/pytest -v` passed 20/20 in 9.98 s, no skips. Two fresh processes with different Python hash seeds matched every output in the review bundle including the manifest. |

K18 density comparison uses each 4 km² IGN quadrant. Assign each building to its clipped centroid's cell and sum UTF-8 bytes of compact JSON records, excluding array delimiters and separators. This measures building metadata only.

| Quadrant | Buildings | Record bytes | Decimal GB/km² |
|---|---:|---:|---:|
| SW, village and outskirts | 1,329 | 799,411 | 0.000199853 |
| NW | 797 | 472,057 | 0.000118014 |
| SE | 20 | 11,846 | 0.000002962 |
| NE, foothills | 2 | 1,078 | 0.000000270 |

Manifest SHA-256 `45d4baa80753ded8b16c7186df3254ef84fc66c6d1fc0ac8ebeb4087c8a2b14c`. K01–K03 and all UE5 runtime KPIs remain **NOT RUN**. Structural GLB checks do not establish Three.js compatibility. M0 exit and K18–K20 release gates remain open.

## 2026-12-18 · Package 3 · proposed M1–M3 C++20 core

The Package 2 baseline had no simulation library or CTest suite. Codex reviewed the uncommitted changes based on `47ee384` on Debian 13.8 x86-64, Intel Xeon Processor KVM guest, 8 logical CPUs. GCC 14.2.0, CMake and CTest 4.5.1. All six library and three test translation units used `-std=c++20 -Wall -Wextra -Wpedantic -O2`. Clean build with four parallel jobs, zero compiler warnings. [Exact reproduction commands](../core/survival_core/README.md) and [test sources](../core/survival_core/tests/). Local ignored evidence under `cmake-build-linux/` includes `compile.log`, `compile_commands.json`, `ctest.log` and `Testing/Temporary/LastTest.log`.

| Check | Observed |
|---|---|
| K07 · projection | At 0% and 100% the same physical structure, quick slots, loads and revision compared equal. Equip, unequip, transfer and drop use a power-independent authority. Essential task completion in a real UI remains unmeasured. |
| K08 · transactions | SplitMix64 seed `0x5eed`, 20 instances across six containers. 1,000 successful randomized transfers and 726 rejected attempts. After each attempt an independent parent walk checked exact item identities, counts, locations, cycles, loads and capacity. 1,420 g conserved, zero loss, duplication or cycles. Separate tests exercised conflicting submissions against one revision. No network clients. |
| K09 · persistence | 25/25 inventory save/load cycles matched the same canonical bytes and physical state. Checked v0 migration, equipped references, retired IDs, ledger continuity, malformed graphs and truncated input. A separate simulation save restored 32 agents, pending sound, tracks and fractional time. Continued state matched across different time chunks. No interrupted file write, backup or restart test. |
| K20 · regression | Clean optimized CTest output below. The existing `.venv/bin/pytest -q` run passed 20 tests in 9.97 s. An extra GCC run under `cmake-build-linux/sanitizers/` used `-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie` and linker flag `-no-pie`. The first run failed at LeakSanitizer shutdown under tracing. With `ASAN_OPTIONS=detect_leaks=0`, 3/3 passed in 2.31 s. Leak checking remains unverified. |

### Optimized CTest output

```text
Test project /workspace/survivalgame/cmake-build-linux
    Start 1: test_inventory_invariants
1/3 Test #1: test_inventory_invariants ........   Passed    0.22 sec
    Start 2: test_simulation_stealth
2/3 Test #2: test_simulation_stealth ..........   Passed    0.02 sec
    Start 3: test_input_abstraction
3/3 Test #3: test_input_abstraction ...........   Passed    0.00 sec

100% tests passed out of 3

Total Test time (real) =   0.24 sec
```

Captured from the same run's CTest log.

```text
1000 randomized transfers, 726 randomized rejections, 1420 g conserved, 25 canonical reloads
32 agents, 1000 ticks, average 0.003575967 ms/tick, max 0.011284000 ms/tick
```

The benchmark timed 1,000 individual `Simulation::tick(0.05)` calls with `steady_clock` in one single-threaded run. It used 32 active agents on patrol routes, one crouching actor with tablet glow, overcast weather, tracks and one sprint noise every 20 ticks. Timing includes perception, movement, clock and track updates. It excludes event submission, serialization, rendering and networking. No warm-up or performance pass threshold. This is a first Linux CPU observation. K01–K03, physical device usability, K10–K12 pilot gates, UE5 workloads and FPS remain **NOT RUN**. D-017 and D-019 remain R. D-010/D-018 polygon remains P/R.

## 2026-12-18 · Package 4 · Browser preview

Codex tested the working tree based on `9a527d2` on Debian 13.8 x86-64, Intel Xeon VM, 8 logical CPUs. Python 3.13.5, pytest 9.2.0, Node 24.22.3 and CTest 4.5.1. The existing Release build used GCC with `-O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -O2`. Package 3 had 20 pytest cases and 3 CTest suites. The target is all suites passing with the [viewer tests](../tools/graybox_viewer/tests/) included.

### K20 · Linux console results

```text
$ /workspace/survivalgame/.venv/bin/pytest -q
................................                                         [100%]
32 passed in 10.57s
$ /workspace/survivalgame/.venv/bin/ctest --test-dir /tmp/survival_core_build --output-on-failure
Test project /tmp/survival_core_build
    Start 1: test_inventory_invariants
1/3 Test #1: test_inventory_invariants ........   Passed    0.23 sec
    Start 2: test_simulation_stealth
2/3 Test #2: test_simulation_stealth ..........   Passed    0.02 sec
    Start 3: test_input_abstraction
3/3 Test #3: test_input_abstraction ...........   Passed    0.00 sec

100% tests passed out of 3

Total Test time (real) =   0.25 sec
```

No skips. The 12 viewer cases cover Node syntax and logic, shortcut focus rules, GEO-01 checksums and geometry, attribution, inventory markup and HTTP serving including loopback TCP. CTest log at `/tmp/survival_core_build/Testing/Temporary/LastTest.log` on the test host.

### Separate Chrome smoke test · K04/K06/K07/K19

[Loopback viewer](../tools/graybox_viewer/README.md) with `--port 0 --no-browser`, Playwright 1.65.2, headless Chrome 157.0.8103.78, 1440 × 900, SwiftShader enabled. The Browser plugin was unavailable. The map rendered, Next populated the building inspector and Storm showed 20 dB masking. Chrome logged WebGL ReadPixels stall warnings during capture. [CDN module hashes](../ASSET_PROVENANCE.md) record the four responses. Release coverage remains unmeasured.

Tab advanced from Inventory to a map marker and from Close to Torch. Shift+Tab returned to Close. With the canvas clicked, Tab opened the dialog and Esc restored canvas focus. I toggled the dialog from buttons and left selects, sliders, text inputs, textareas and editable text alone. The physical section's HTML matched at 100% and 0% power. With all three modules offline, moving Torch to Pouch and assigning slot 4 succeeded.

This smoke test used the JavaScript fixture. Independent geometry controls, timed tasks on both physical inputs and the full K07 action set remain open. No browser FPS measured. K01–K03, Windows/RTX, UE5 and packaged-game tests remain **NOT RUN**.

## 2026-12-18 · Package 5 · M4 and M5 core

The Package 4 baseline was three CTest suites and 32 pytest cases. K13 and K14 were unmeasured. Codex tested the Package 5 review fixes based on `f8b8daf` on Debian 13.8 x86-64, Intel Xeon VM, 8 logical CPUs. GCC 14.2.0, CMake/CTest 4.5.1, Python 3.13.5 and pytest 9.2.0. CPU only. [Exact commands](../core/survival_core/README.md) and [test sources](../core/survival_core/tests/). The first compile caught a missing test include. After correction the clean four-job Release build passed with zero warnings under `-O3 -DNDEBUG -std=c++20 -Wall -Wextra -Wpedantic -O2`.

| Check | Observed |
|---|---|
| K08 · conservation | SplitMix64 seed `0xcab`, 20 instances and eight containers including a nested pack. 1,000 successful randomized moves and 292 rejections. Expected items, counts, locations, revision and 29,500 g total root load matched after every attempt. All five treatment actions checked exact consumption. Rejections included stale revisions, wrong items and a container-owning item. |
| K09 · persistence | Schema 1 combat, inventory and fleet bytes matched after in-memory restores. Invalid fields, duplicate IDs, broken cargo links, stale inventory revisions and malformed JSON rejected. The loader rejected both mismatched pairings of combat and inventory saves taken before and after consuming a bandage. Live combat and inventory bytes stayed unchanged. No disk interruption or joint crash recovery tested. |
| K10 · hearing | At 5 m/s and 10 m from the emitted sound, after one 50 ms clear-weather M3 step with no actor, a stationary infected stayed idle for the bicycle, investigated the EV and entered alert for the combustion utility. Single controlled comparison. |
| K13 · materials and wounds | All five material profiles checked for partial penetration, range loss, exact stop and excess resistance. All five component kinds transitioned from intact through damaged to breached. Damaged and breached health survived restore. Six zones exercised. In the two-wound case, 10 s of bleeding left 93 blood and 24.5 shock in game units. |
| K14 · transport | 20/20 load, refuel, drive, restore, unload and refuel scenarios passed with alternating trunk and cab, checking remaining fuel and consumed items. Separate cases covered load and speed costs, solar and generator charge, an empty EV, overfill rejection and a full M3 sound queue. A truck reached (+1e9, −1e9) m and reloaded there. Steps beyond either tested limit left the fleet and sound queue unchanged. |

### K20 · Linux Release console results

```text
$ /workspace/survivalgame/.venv/bin/ctest --test-dir /tmp/survival_core_build --output-on-failure
Test project /tmp/survival_core_build
    Start 1: test_inventory_invariants
1/5 Test #1: test_inventory_invariants ........   Passed    0.23 sec
    Start 2: test_simulation_stealth
2/5 Test #2: test_simulation_stealth ..........   Passed    0.02 sec
    Start 3: test_input_abstraction
3/5 Test #3: test_input_abstraction ...........   Passed    0.00 sec
    Start 4: test_combat_medical
4/5 Test #4: test_combat_medical ..............   Passed    0.00 sec
    Start 5: test_vehicles_mobility
5/5 Test #5: test_vehicles_mobility ...........   Passed    0.02 sec

100% tests passed out of 5

Total Test time (real) =   0.27 sec
$ /workspace/survivalgame/.venv/bin/pytest -q
................................                                         [100%]
32 passed in 10.19s
```

Local logs under `/tmp/survival_core_build/` include `package5-build.log`, `package5-ctest.log`, `package5-pytest.log` and `Testing/Temporary/LastTest.log`. Additional GCC run in `/tmp/survival_core_san5/` used `-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie`, linker flag `-no-pie` and `ASAN_OPTIONS=detect_leaks=0`. All 5 suites passed in 2.26 s. Leak checks disabled.

Windows/RTX, UE5, packaged restart, controller driving, base logistics and game performance remain **NOT RUN**. M0–M5 gates remain open.

## Package 22

Linux box, 2026-12-29. `buildings_3d.json` is 1,823,853 bytes; the bundle has 23 files totalling 13,146,641 bytes, under the 15 MB review budget. SHA-256 `38272b784b58442ae7985f2aec310430144e619b62c6bb8d8c8ee5215eaf1254`, reproduced by a rebuild from a copy of the cached extracts. Bundle QA passed. pytest 206 passed (22 new: 11 conflation/determinism, 11 shell/mock importer), Node 12/12, context lint passed, CTest 9/9 Release and 9/9 ASan + UBSan Debug. UE 5.5 Editor, MSVC and visual review NOT RUN.

Unified branch after merging Package 22, Linux box, 2026-12-30: Release CTest 26/26 passed, pytest 272/272 passed, Node 12/12 passed, context lint passed. ASan/UBSan not rerun (no C++ change in the merge). `buildings_3d.json` SHA-256 unchanged at `38272b784b58442ae7985f2aec310430144e619b62c6bb8d8c8ee5215eaf1254`. The manifest lists 22 artifacts. UE 5.5 Editor and MSVC NOT RUN.
