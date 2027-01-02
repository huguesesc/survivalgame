# Next three work packages

## 2027-01-02 · Gémenos Wave 2

Hugues reports a clean Wave 1 UE 5.5 build, the playable Gémenos world and five Lenovo RTX 5070 screenshots. The slice includes HUD, combat, loot, infected AI, day/night, weather and `-AutoVerifyShots`. [Wave 2 Linux checks](KPI_SCORECARD.md) passed.

1. Rebuild the Win64 Release core and Development Editor, then rerun [the map builder](../unreal/Content/Python/build_gemenos_pilot_level.py) to save the generated materials and map.
2. Run `/Game/Maps/Gemenos_Pilot -game -AutoVerifyShots` on the Lenovo. Review the five new PNGs for tint, head clearance, roadside supplies, terrain, enemy visibility and clean HUD. Record settings and the pending Wave 2 FPS from `Saved/VerifyShots/verify_fps.json`.
3. Test rapid view changes near walls on both devices. Keep the packaged restart and three five-minute K02 routes as separate gates.

### Prior handoffs

**2027-01-02 · Unified UE 5.5 Lenovo build** — Windows MSVC CTest (**26/26 passed**), UE 5.5 `SurvivalGameEditor` compile (**succeeded**), headless Gémenos `surround` import (2,878 pilot actors + 2,148 roofed building shells + 4 DataTables + walkable terrain proxy saved to `/Game/Maps/Gemenos_Pilot`), and headless `-game -nullrhi` map load smoke test (**passed**) are all green on `LAPTOP-COVG0P3C`. Next: open `unreal/SurvivalGame.uproject` in UE 5.5 Editor on the Lenovo to playtest movement and D-025 1st/3rd-person toggle (`P` / hold gamepad `A`), measure real RTX 5070 FPS, optionally import `data/gemenos_pilot/surround_height.png` as a native UE Landscape via Landscape Mode, and review open design decisions (D-027 roof heuristics and Q227–Q236).

**2026-12-29 · Package 22** — Review [buildings_3d](../data/gemenos_pilot/buildings_3d.json) roof heuristics (D-027, P) and decide whether the 260 buildings without a BD TOPO or Overture height should keep D-022 estimates. Next, run `import_building_shells` in UE 5.5 on the Lenovo beside the unified importer, and check eave placement on slopes. Optionally add a viewer layer colouring buildings by height source.

**2026-12-26 · Package 20** — Optional healing and infection, wearable armor and aim detail pass on [Linux](KPI_SCORECARD.md). The next task is unchanged: the Windows build, now covering Packages 9, 10, 13, 16, 18 and 20. After it works, let Hugues play the same session with healing off, at rest and slow, then answer Q227. Fill in `AimTrace` from UE traces before judging hostile fights. Do not put medicine or armor in the loot tables before Q235 is answered.

**2026-12-26 · Package 18** — The world ledger, radio leads, contracts and clues pass on [Linux](KPI_SCORECARD.md). The next task is unchanged: the Windows build, now covering Packages 9, 10, 13, 16 and 18. After it works, add tune, read, accept and complete to `SliceCoordinator`, then place one note, one station and one cache in the pilot and let Hugues judge whether finding them is interesting. Write no story before that.

**2026-12-25 · Package 16** — Ballistics, attachments, jams and tactical AI pass on [Linux](KPI_SCORECARD.md). The next task is still the Windows build, now covering Packages 9, 10, 13 and 16. When it works, give one infected and one hostile a pawn driven by `USurvivalCombatComponent`, place cover in a small test level, and let Hugues judge reload times, jams and hostile accuracy before tuning anything further. Merge the open package branches before starting new systems.

**2026-12-25 · Package 17** — The [Linux contract suite](KPI_SCORECARD.md) passed. The Windows build remains first. Package 6b's importer and tests are now integrated and extended here. Package 15 was a read-only reference. Its full data is external. UE5 Editor runtime on Lenovo is **NOT RUN**. The [M8 backlog](../context/14-multiplayer/design.md) stays behind solo proof.

### Historical handoffs

**2026-12-25 · Package 13** — Sound catalogue, co-op protocol preparation and the 24-hour soak pass on [Linux](KPI_SCORECARD.md). The next task is unchanged: the Windows build, now covering Packages 9, 10 and 13. When it works, have UE report the ground surface and play the cue data. Co-op stays at M8. Its first task is to let the core simulate more than one actor. Choose one surface table when merging the Package 14 and 15 branches.

**2026-12-25 · Package 10** — The four world systems, the 60-minute headless run and the first/third-person toggle (D-025) pass on [Linux](KPI_SCORECARD.md). UE has never compiled any of it. The Windows build is still the next task, and it now covers Packages 9 and 10 together. After it works, add search, crafting and shoot-an-infected commands to `SliceCoordinator`, then start weather, loot and the director from the UE seed.

**2026-12-25 · Package 9** — The UE 5.5 first-person slice is written and its rules pass on [Linux](KPI_SCORECARD.md). It has never been compiled by UE. The next task is the Windows build below. Everything else in M1 and M2 waits on it.

**2026-12-25 · Package 19** — [Reproduce the CPU profile](../core/survival_core/README.md) and compare [three Linux runs](KPI_SCORECARD.md#package-19). Integrated p95 was 4.472–6.138 µs. Release and ASan + UBSan passed 9/9 CTest each, pytest 184/184, Node 12/12 and context lint passed. Check the first hosted CI run when available.

**2026-12-25 · Package 15** — [Export and verify the tables](../tools/world_compiler/README.md) or [inspect the crossing](../tools/graybox_viewer/README.md) on loopback. [Evidence](KPI_SCORECARD.md) covers 155 pytest, 12 Node and 8 CTest passes, Chrome Walk/Chase and matching SHA-256 on all four CSVs and the manifest. UE 5.5 import, host sound events and packaged testing remain open.

**2026-12-25 · Package 14** — [Rebuild and query](../tools/world_compiler/README.md) the 18-file, 10,847,953-byte pilot. [Evidence](KPI_SCORECARD.md) covers two matching SHA-256 pairs, 135/135 pytest, 9/9 Node and 8/8 CTest. The [core comparison](../context/01-world/design.md) places 16 of 20 water nodes, 2 of 3 forage pockets, 60 of 247 ridge zones, 1 of 57 shelter leaders and 25 of 55 chokepoints inside the proposed core. Its seven vehicle candidates include the Le Fauge crossing. No urban-paved cells occur there. At Package 14 only the offline compiler read ecology.

**2026-12-25 · Package 11** — [Viewer runbook](../tools/graybox_viewer/README.md) and [evidence](KPI_SCORECARD.md). Linux passed 108/108 pytest cases in 8.53 s, 9/9 named Node tests, 8/8 standalone CTest suites in 0.31 s and two Chrome smoke runs. The sample contains 320 snapshots and 14 events. The full 721-row export also loaded. The UE build and a playable, instrumented route remain the blockers for camera comfort and session acceptance.

**2026-12-25 · Package 12** — The [D-022 handoff](../context/15-technical/animation-and-geodata.md#package-12--d-022-import-contract--2026-12-25) is ready for Package 6b. Offline QA covered 2,148 footprints, 2,223 doors, 4,342 windows and 3,004 anchors. Two runs matched both SHA-256 hashes. [Evidence](KPI_SCORECARD.md) records 78/78 pytest and Node exit 0. Three integration cases used synthetic inputs. Replaying the real raw build still depends on the archived five responses and sidecars.

**2026-12-22 · Package 8** — [Windows verification](KPI_SCORECARD.md) passed for the standalone core and optional disk adapter. The [reproduction steps](../core/survival_core/README.md) include the test-disabled library build. Three compiler integration cases still need the archived raw inputs. UE linking and packaged play remain unverified.

### Historical handoffs

The following entries record earlier plans. The current checkout includes a recorded trace and a six-world standalone session. It lacks the proposed UE importer and the hour-export executable.

**2026-12-18 · Wave 2 handoff (Codex 5-hour limit reached)** — Packages 4 (`f8b8daf`), 5 (`a9e21f4`), and 6a (UE5 C++ bridge module, uncompiled on Linux) are pushed on `main`. Remaining Wave 2 packages queued for Grok Build CloudAgents (or next Codex window after 06:30 CET):
- **Package 6b (UE5 Python Importer + Linux mock tests):** Build `unreal/Content/Python/import_gemenos_pilot.py` (reading `data/gemenos_pilot/manifest.json`, validating SHA-256 hashes, computing exact UE5 Landscape Z-scale and left-handed cm/yaw transforms, placing road splines, D-022 OBB building placeholders, and named landmarks) plus `tools/ue_importer_tests/test_import_gemenos_pilot.py` using a lightweight mock `unreal` module on Linux.
- **Package 7 (M6 Headless 60-Minute Solo Survival Vertical-Slice Harness):** Delivered by Package 10, without loading the map files at run time and with at most 25 active infected. Original brief: Build `core/survival_core/tools/survival_headless_slice.cpp` loading real `data/gemenos_pilot/` metadata and running an integrated 3,600 s simulated solo survival scenario exercising M1–M5 together with 32 persistent infected, vehicle cargo/fuel/acoustics, combat/medical treatment, 10 mid-session save/reload cycles, conservation/NaN assertions, CPU tick stats, and CTest integration.

- **Package 6b (UE5 Python Importer + Linux mock tests):** Build `unreal/Content/Python/import_gemenos_pilot.py` (reading `data/gemenos_pilot/manifest.json`, validating SHA-256 hashes, computing exact UE5 Landscape Z-scale and left-handed cm/yaw transforms, placing road splines, D-022 building placeholders from `load_building_templates` and `ue_placement`, and named landmarks) plus `tools/ue_importer_tests/test_import_gemenos_pilot.py` using a lightweight mock `unreal` module on Linux.
- **Package 7 (M6 Headless 60-Minute Solo Survival Vertical-Slice Harness):** Build `core/survival_core/tools/survival_headless_slice.cpp` loading real `data/gemenos_pilot/` metadata and running an integrated 3,600 s simulated solo survival scenario exercising M1–M5 together with 32 persistent infected, vehicle cargo/fuel/acoustics, combat/medical treatment, 10 mid-session save/reload cycles, conservation/NaN assertions, CPU tick stats, and CTest integration.

**2026-12-18 · Package 5 review fixes tested** — The [standalone core](../core/survival_core/README.md) rejects mismatched combat and inventory revisions and out-of-bounds driving. [Linux evidence](KPI_SCORECARD.md) covers five CTest suites and 32 pytest cases. M0–M5 remain open. The [Package 4 viewer](../tools/graybox_viewer/README.md) runs separately via `python3 tools/graybox_viewer/serve.py`.

### Earlier priority lists

1. **M0 / DEV-01** — Next build both core libraries with MSVC, run the 24 CTest entries there, and compile the Package 9, 10 and 16 module using the [Windows steps and first checks](../unreal/README.md). Expect some compile fixes. The existing Win64 library predates Package 9 and must be rebuilt. Toggle the view near walls and in the truck, since collision has only been tested in the core. Verify engine availability and version before editor integration. Record SSD budget, tool versions, generation, editor build, launch and packaged smoke results. Establish K01–K03 with appropriate scenes before engine commitment. Then compare native first-person rendering and one locomotion path against the lightweight foundation. Lyra stays an architecture reference.
2. **M0 / GEO-01** — Use Landmark jump and the core boundary layer to review the proposed P/R squares with Hugues. Check whether 42 core building centroids give enough village play space. Verify 10 independent controls, datum, road grades, tile seams and [license evidence](../ASSET_PROVENANCE.md). Import one terrain into UE5 on Windows, check orientation and scale, then measure urban/rural streaming and package cost. Keep expansion gated.
3. **M1–M3 / UX-01** — Review the mockup with Hugues at 0% and 100% power. Q221 remains open. Exercise the six-world snapshot through a packaged restart, including backup recovery after truncation. Build one inventory and prompt widget on `USurvivalInventoryViewModel` before timing 10 tasks on each physical input. Keep bindings open. Compare clock presets and verify the 32-agent workload in a rendered pilot once the engine build is ready.

1. **M0 / DEV-01** — Next build both core libraries with MSVC, run the 21 CTest entries there, and compile the Package 17 module including the four row structs and editor-only plugins using the [Windows steps and first checks](../unreal/README.md). Expect some compile fixes. The existing Win64 library predates Package 9 and must be rebuilt. Toggle the view near walls and in the truck, since collision has only been tested in the core. Verify engine availability and version before editor integration. Record SSD budget, tool versions, generation, editor build, launch and packaged smoke results. Establish K01–K03 with appropriate scenes before engine commitment. Then compare native first-person rendering and one locomotion path against the lightweight foundation. Lyra stays an architecture reference.
2. **M0 / GEO-01** — Use Landmark jump and the core boundary layer to review the proposed P/R squares with Hugues. Check whether 42 core building centroids give enough village play space. Verify 10 independent controls, datum, road grades, tile seams and [license evidence](../ASSET_PROVENANCE.md). Follow the [importer runbook](../tools/ue_importer/README.md) in a disposable level. Check the manual heightmap, signed coordinates, D-022 tags, marker counts, four saved tables after reopening and one replacement. Then measure urban/rural streaming and package cost. Keep expansion gated.
3. **M1–M3 / UX-01** — Review the mockup with Hugues at 0% and 100% power. Q221 remains open. Check the floor tags, gear gain and weather masking through OnSoundReady. Compare door and open-air shots for zero confirmation in both views. Exercise the schema 2 snapshot through a packaged restart, including backup recovery after truncation. Build one inventory and prompt widget on `USurvivalInventoryViewModel` before timing 10 tasks on each physical input. Keep bindings open. Compare clock presets and verify the 32-agent workload in a rendered pilot once the engine build is ready.

## Questions worth discussing next
- [Q230](../context/12-simulation/design.md): should looted places ever refill in solo?
- [Q231](../context/13-singleplayer/design.md): what receives radio, and does it need power?
- [Q232](../context/11-population/design.md): should missing a deadline you accepted cost standing?
- [Q233](../context/01-world/design.md): what should building wear do? Not urgent.
- [Q228](../context/06-combat/design.md): one button that always readies the weapon, or a separate action to clear a jam?
- [Q229](../context/11-population/design.md): should infected and human hostiles fight each other?
- Q070: which weapons and attachments can be found, and how rarely? None beyond the sidearm are in the loot tables yet.
- [Q227](../context/10-survival/design.md): should wounds heal, and how fast? They never do by default, which limits any long game. Three settings are ready to compare.
- [Q234](../context/10-survival/design.md): should wounds get infected, and how harshly?
- [Q235](../context/10-survival/design.md): where are armor, antiseptic and antibiotics found, and how rare are they?
- [Q236](../context/06-combat/design.md): should putting on armor take time, use fixed slots, or allow repair? Not urgent.
- [Q222](../context/02-interface/design.md): what drains and charges the tablet?
- [Q223](../context/05-movement/design.md): should injury and fatigue affect aim as well as the view?
- [Q224](../context/07-inventory/design.md): where do items dropped on open ground live?
- [Q226](../context/05-movement/design.md): should public multiplayer allow the third-person view? Not urgent.
- [Q225](../context/15-technical/design.md): what should the next save format add? Height above ground matters first, because a save made upstairs restores at ground level.

1. **M0 / DEV-01** — Next run the [Legion inventory and UE 5.5 verification](../unreal/README.md). Rebuild the standalone suite under MSVC and capture three Release profiles on the same power setting. Compare checksums within that build. Verify engine availability and version before editor integration. Record SSD budget, tool versions, generation, editor build, launch and packaged smoke results. Establish K01–K03 with appropriate scenes before engine commitment. Then compare native first-person rendering and one locomotion path against the lightweight foundation. Lyra stays an architecture reference.
2. **M0 / GEO-01** — Compare Walk and Chase near Maison du Parc and inspect the high-tier workshop in the [viewer](../tools/graybox_viewer/README.md). Use Landmark jump and the core boundary layer to review the proposed P/R squares with Hugues. Compare the 12 residential candidates and two workshops among 42 core centroids with the village surround. No core building selects the trade zone. Verify 10 independent controls, datum, road grades, tile seams and [license evidence](../ASSET_PROVENANCE.md). Compare the Le Fauge crossing with a village street using Acoustic surfaces. After DEV-01, import the [four CSVs](../tools/world_compiler/README.md) with matching trial row structs. Check warnings, row counts and stable reimport keys. Check the crossing at (−15,515.8, 35,383.8) cm against the terrain. For Package 6b, test the abbey (`way/155491913`), courtyard (`relation/2087998`) and the only high-tier core candidate (`way/1589185565`) with a mock importer. Import one terrain into UE5 on Windows, check yaw, ground contact and opening fit, then measure urban/rural streaming and package cost. Keep expansion gated.
3. **M1–M3 / UX-01** — Review the mockup with Hugues at 0% and 100% power. Try V while crouched and compare twilight with fog. Scrub to the 18:20 encounter as a reference for the later playable route. Q221 remains open. First reconcile the [four-world UE bridge](../unreal/Source/SurvivalGame/Private/SurvivalSimulationSubsystem.cpp) with the standalone six-world session and disk adapter. Then test a packaged restart and backup recovery after truncation. Connect the inventory to core snapshots and commands before timing 10 tasks on each physical input. Keep bindings open. Compare gravel and forest foot contacts at fixed distance and pace before varying rain. Compare clock presets and verify the 32-agent workload in a rendered pilot once the engine build is ready.

## Questions worth discussing next

[Engineering options and recommended experiments](../context/OPEN_QUESTIONS_ANALYSIS.md) include Q062 retreat, Q097 weight, Q013–020 power and Q222 future camera fairness. No owner answer is assumed.
- Select exact Gémenos / Saint-Pons 2×2 km pilot polygon. Later compare Montréal sample tile only if useful.
- When we reach UI work: what should ONE inventory view look like on screen (Q221)? No battery-dependent change of physical inventory layout.
- Which cadence feels right in play after testing 60/120/180 minutes? The 120-minute prototype default remains R under D-019.
- What minimum acceptable input latency and interface speed feels right on your actual controller? Test rather than guess.

## Active risk register
| Risk | Mitigation |
|---|---|
| Scope/real-life time | Strict gates and vertical slice first; only 1–3 active work packages. |
| 8GB VRAM/32GB RAM | Tiled streaming, scalable visuals, no concurrent local inference; benchmark packaged build early. |
| Disk explosion | Shared library/instancing, per-cell cost logging, SSD cache budgets/NAS archive; no bulk maps yet. |
| AI-produced untested code | Reproducibility, tests, reviews, one editor writer, explicit run evidence. |
| Engine/plugin version mismatch | Pin known-compatible dependencies; native-first modular boundaries. |
| UI too complicated / controller retrofit | Test keyboard + controller early, shared transactions, manual control override. |
| Realism becomes tedious | Tune soft weight, long resource intervals, non-blocking inventory, accessible automation. |
| Licensing / map data | Separate source layers and manifests, review redistribution, avoid proprietary imagery/assets. |
| Multiplayer rework | Authority/API and stable IDs from day one, repeated small dev tests, no server scale promises. |
| Darkness balance | Perception model and gameplay-relevant lighting consistency; adjustable accessibility, later multiplayer exploits audit. |
