# Next three work packages

**2026-12-29 · Package 22** — Review [buildings_3d](../data/gemenos_pilot/buildings_3d.json) roof heuristics (D-027, P) and decide whether the 260 buildings without a BD TOPO or Overture height should keep D-022 estimates. Next, run `import_building_shells` in UE 5.5 on the Lenovo beside the unified importer, and check eave placement on slopes. Optionally add a viewer layer colouring buildings by height source.

**2026-12-25 · Package 19** — [Reproduce the CPU profile](../core/survival_core/README.md) and compare [three Linux runs](KPI_SCORECARD.md#package-19). Integrated p95 was 4.472–6.138 µs. Release and ASan + UBSan passed 9/9 CTest each, pytest 184/184, Node 12/12 and context lint passed. Check the first hosted CI run when available.

**2026-12-25 · Package 15** — [Export and verify the tables](../tools/world_compiler/README.md) or [inspect the crossing](../tools/graybox_viewer/README.md) on loopback. [Evidence](KPI_SCORECARD.md) covers 155 pytest, 12 Node and 8 CTest passes, Chrome Walk/Chase and matching SHA-256 on all four CSVs and the manifest. UE 5.5 import, host sound events and packaged testing remain open.

**2026-12-25 · Package 14** — [Rebuild and query](../tools/world_compiler/README.md) the 18-file, 10,847,953-byte pilot. [Evidence](KPI_SCORECARD.md) covers two matching SHA-256 pairs, 135/135 pytest, 9/9 Node and 8/8 CTest. The [core comparison](../context/01-world/design.md) places 16 of 20 water nodes, 2 of 3 forage pockets, 60 of 247 ridge zones, 1 of 57 shelter leaders and 25 of 55 chokepoints inside the proposed core. Its seven vehicle candidates include the Le Fauge crossing. No urban-paved cells occur there. At Package 14 only the offline compiler read ecology.

**2026-12-25 · Package 11** — [Viewer runbook](../tools/graybox_viewer/README.md) and [evidence](KPI_SCORECARD.md). Linux passed 108/108 pytest cases in 8.53 s, 9/9 named Node tests, 8/8 standalone CTest suites in 0.31 s and two Chrome smoke runs. The sample contains 320 snapshots and 14 events. The full 721-row export also loaded. The UE build and a playable, instrumented route remain the blockers for camera comfort and session acceptance.

**2026-12-25 · Package 12** — The [D-022 handoff](../context/15-technical/animation-and-geodata.md#package-12--d-022-import-contract--2026-12-25) is ready for Package 6b. Offline QA covered 2,148 footprints, 2,223 doors, 4,342 windows and 3,004 anchors. Two runs matched both SHA-256 hashes. [Evidence](KPI_SCORECARD.md) records 78/78 pytest and Node exit 0. Three integration cases used synthetic inputs. Replaying the real raw build still depends on the archived five responses and sidecars.

**2026-12-22 · Package 8** — [Windows verification](KPI_SCORECARD.md) passed for the standalone core and optional disk adapter. The [reproduction steps](../core/survival_core/README.md) include the test-disabled library build. Three compiler integration cases still need the archived raw inputs. UE linking and packaged play remain unverified.

### Historical handoffs

The following entries record earlier plans. The current checkout includes a recorded trace and a six-world standalone session. It lacks the proposed UE importer and the hour-export executable.

**2026-12-18 · Wave 2 handoff (Codex 5-hour limit reached)** — Packages 4 (`f8b8daf`), 5 (`a9e21f4`), and 6a (UE5 C++ bridge module, uncompiled on Linux) are pushed on `main`. Remaining Wave 2 packages queued for Grok Build CloudAgents (or next Codex window after 06:30 CET):
- **Package 6b (UE5 Python Importer + Linux mock tests):** Build `unreal/Content/Python/import_gemenos_pilot.py` (reading `data/gemenos_pilot/manifest.json`, validating SHA-256 hashes, computing exact UE5 Landscape Z-scale and left-handed cm/yaw transforms, placing road splines, D-022 building placeholders from `load_building_templates` and `ue_placement`, and named landmarks) plus `tools/ue_importer_tests/test_import_gemenos_pilot.py` using a lightweight mock `unreal` module on Linux.
- **Package 7 (M6 Headless 60-Minute Solo Survival Vertical-Slice Harness):** Build `core/survival_core/tools/survival_headless_slice.cpp` loading real `data/gemenos_pilot/` metadata and running an integrated 3,600 s simulated solo survival scenario exercising M1–M5 together with 32 persistent infected, vehicle cargo/fuel/acoustics, combat/medical treatment, 10 mid-session save/reload cycles, conservation/NaN assertions, CPU tick stats, and CTest integration.

**2026-12-18 · Package 5 review fixes tested** — The [standalone core](../core/survival_core/README.md) rejects mismatched combat and inventory revisions and out-of-bounds driving. [Linux evidence](KPI_SCORECARD.md) covers five CTest suites and 32 pytest cases. M0–M5 remain open. The [Package 4 viewer](../tools/graybox_viewer/README.md) runs separately via `python3 tools/graybox_viewer/serve.py`.

### Active priorities

1. **M0 / DEV-01** — Next run the [Legion inventory and UE 5.5 verification](../unreal/README.md). Rebuild the standalone suite under MSVC and capture three Release profiles on the same power setting. Compare checksums within that build. Verify engine availability and version before editor integration. Record SSD budget, tool versions, generation, editor build, launch and packaged smoke results. Establish K01–K03 with appropriate scenes before engine commitment. Then compare native first-person rendering and one locomotion path against the lightweight foundation. Lyra stays an architecture reference.
2. **M0 / GEO-01** — Compare Walk and Chase near Maison du Parc and inspect the high-tier workshop in the [viewer](../tools/graybox_viewer/README.md). Use Landmark jump and the core boundary layer to review the proposed P/R squares with Hugues. Compare the 12 residential candidates and two workshops among 42 core centroids with the village surround. No core building selects the trade zone. Verify 10 independent controls, datum, road grades, tile seams and [license evidence](../ASSET_PROVENANCE.md). Compare the Le Fauge crossing with a village street using Acoustic surfaces. After DEV-01, import the [four CSVs](../tools/world_compiler/README.md) with matching trial row structs. Check warnings, row counts and stable reimport keys. Check the crossing at (−15,515.8, 35,383.8) cm against the terrain. For Package 6b, test the abbey (`way/155491913`), courtyard (`relation/2087998`) and the only high-tier core candidate (`way/1589185565`) with a mock importer. Import one terrain into UE5 on Windows, check yaw, ground contact and opening fit, then measure urban/rural streaming and package cost. Keep expansion gated.
3. **M1–M3 / UX-01** — Review the mockup with Hugues at 0% and 100% power. Try V while crouched and compare twilight with fog. Scrub to the 18:20 encounter as a reference for the later playable route. Q221 remains open. First reconcile the [four-world UE bridge](../unreal/Source/SurvivalGame/Private/SurvivalCoreSubsystem.cpp) with the standalone six-world session and disk adapter. Then test a packaged restart and backup recovery after truncation. Connect the inventory to core snapshots and commands before timing 10 tasks on each physical input. Keep bindings open. Compare gravel and forest foot contacts at fixed distance and pace before varying rain. Compare clock presets and verify the 32-agent workload in a rendered pilot once the engine build is ready.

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
