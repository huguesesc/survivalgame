# Technical and creative ambition
| ID | Question | Status | Owner direction |
|---|---|---|---|
| Q208 | Density vs world size | P | Large ambition, start small and scale by feasibility; vary detail. |
| Q209 | Realism vs FPS | C | Good frame rate with decent realism. Initially aim at a practical DayZ-class environment quality, not AAA perfection; later aspire to substantially more naturalistic, Red Dead 2-level richness in selected areas, contingent on cost/performance. |
| Q210 | Graphics scalability | C | Lower settings allowed without losing fairness/gameplay features. |
| Q211 | Console | C/D | PC initially, controller inclusive; ports later. |
| Q212 | Community maps | D | Later. |
| Q213 | In-game editor | D/P | Convenient for developer perhaps, later. |
| Q214 | Separate map-making app | D/P | Likely useful after initial game/tooling. |
| Q215 | Customizable survival rules | O | Wants recommendation. |
| Q216 | Public distribution | D | Long-term, not immediate. |
| Q217 | Open-source underlying tools | P | Would consider. |
| Q218 | Visual identity | C | Realism above stylization; distinctive real-geography-inspired maps, layered visual quality and reusable scalable environments. |
| Q219 | DayZ frustrations | O | Has not played DayZ; no specific list. |
| Q220 | Other games inspiration | C | Extraction shooters' tension, Bodycam visual immersion, Red Dead world/scenery, competitive consistency; design original systems, no copying. |

R: tune gameplay via versioned data profiles, not dozens of visible sliders at first; solo presets plus advanced custom options later; multiplayer server rules published/consistent and not player-adjustable. Keep performance profiles independent of meaningful gameplay lighting/visibility.

R: keep the geometry/building IDs, interaction collision and save state decoupled from visual meshes. Upgrade materials, vegetation, silhouettes, lighting, animation, sound and hero locations incrementally. A small scene can reach high visual quality; an entire AAA-scale world at that fidelity is not a realistic solo-project promise.

## Package 14 · Integration gap

D-002/D-017 · The [UE 5.5 scaffold](../../unreal/Source/SurvivalGame/Private/SurvivalCoreSubsystem.cpp) advances simulation and combat and captures four subsystems. The [standalone session](../../core/survival_core/src/session_snapshot.cpp) also advances shelter and physiology in a fixed step. **R** Before a packaged restart trial, give the host a single session clock and use the existing [disk adapter](../../core/survival_persistence/include/survival_persistence/atomic_save.hpp). Avoid advancing simulation twice. Compare a shelter battery and thirst immediately after restore and one step later. The [ecology import contract](animation-and-geodata.md#package-14--ecology-import-contract) keeps compiled terrain independent of those changes.

## Package 19 · Offline CPU budgets and CI · 2026-12-25

Q209 / D-002 / D-016 · The [standalone profiler](../../core/survival_core/tools/benchmark.cpp) gives a repeatable cost for a small solo workload. Compare like builds on the same host. The 50 ms fixed step is the elapsed simulation time represented by one update. It supplies a useful overrun counter. The main thread, rendering, input, streaming and other work will share a separate frame budget in play. K02 still needs a packaged route.

### What each clock measures

1. **Integrated latency.** Start a fresh six-world session at noon with the 120-minute experimental day (D-019, R), rain, one crouched actor with tablet glow, 32 active patrol agents, a powered shelter with perishable food, a bleeding patient and an EV driving at 5 m/s. Queue a sprint sound every 20 steps and strike a wooden door every 100. Time the impact command separately. For each sample use `steady_clock` around one drive command and one `Session::tick(site)`. This includes queued sound processing, shelter work, physiology, medical progression and simulation. The host supplies events before that interval.
2. **Attribution.** Run the same inputs from scratch, with separate clock reads around the vehicle, shelter, private physiology step, combat medical update and `Simulation::tick`. The profiler has narrow friend access so gameplay retains a single session clock. Each pass advances 200 warm-up steps followed by 10,000 measured steps on one thread. Sort each latency series and take nearest ranks 5,000, 9,500, 9,900 and 10,000. Report arithmetic means for smaller operations. Timer overhead is included. Avoid summing component means to predict a tail percentile.
3. **State integrity.** Check finite changing state outside the timed intervals on every step. The JSON codec checks all saved doubles. Both passes must produce identical canonical bytes, including the schema 1 payload checksum. The CLI prints the 64-bit checksum as decimal text to preserve precision in JSON consumers. The [CTest](../../core/survival_core/tests/test_performance_benchmarks.cpp) runs the harness twice and compares state identifiers and sizes. Timing samples can vary. Cross-platform floating-point identity remains unverified.
4. **Inventory.** A separate SplitMix64 seed 19 workload shuffles 64 single-slot IDs for each of 32 batches. Measure first-free placement in an empty 8 × 8 scratch grid, ID lookup with source validation and authoritative transfers between a rig and storage. Each rate counts 2,048 successful operations. Check order, revision and restoration of the original physical inventory. The core models container capacity. The grid is a projection for this experiment. No layout or binding decision follows.
5. **Snapshot.** Time 20 saves and validated loads of the integrated final state. `SessionSnapshot::load` publishes all six worlds by replacing one owning pointer. Compare each re-encoded restore with the original outside the timer. Decimal MB/s equals total bytes divided by total microseconds in that direction. Mean round trip includes encode and load. Disk flush, locking, backup rotation and restart require separate evidence.

### Using the baseline

The [scorecard](../../roadmap/KPI_SCORECARD.md#package-19) records three GCC Release processes on a Debian 13.8 x86-64 Intel Xeon KVM guest with eight logical CPUs. Integrated p95 ranged from **4.472 to 6.138 µs**, simulation alone from **4.375 to 4.395 µs**. All 30,000 integrated samples fit within 50 ms. The 94,821-byte snapshot averaged **4.984–5.157 ms** per in-memory round trip across runs. A synchronous save could occupy a meaningful part of a frame even when the ordinary update is cheap. Measure capture and disk publication separately during the Windows restart trial.

| KPI scope | Evidence and remaining work |
|---|---|
| K01–K05 | Standalone build and CPU timing only. Collect launch, GPU/frame times, memory, geometry and movement evidence on the target. |
| K06–K09 | Slot operations and atomic in-memory restore complement the invariant and disk tests. Time both physical inputs and verify a packaged restart. |
| K10–K14 | Active perception, tracks, vitals, damage, energy and storage run together. Rendered stealth, handling, navigation and feedback still need a scene. |
| K15–K18 | A fixed local workload supplies a comparison for later integration. Owner play, co-op, latency and cell scaling each need their own workloads. |
| K19–K20 | Source-only harness. The [workflow](../../tools/ci/github-actions-ci.yml) covers repeatability and document checks. Asset rights and release coverage remain separate reviews. |

### Quality gates

On pushes and pull requests Ubuntu builds Release and Debug with ASan + UBSan in Debug. Both run CTest. Release also parses CLI JSON. Rejected operations, divergent bytes, nonfinite state, invalid timing distributions or failed sanity checks fail the run. Wall time on a shared runner is diagnostic. For a suspected regression, repeat the same workload and settings on the same host, compare the tails and inspect the affected step before changing budgets.

Python 3.13 runs the existing compiler and viewer tests plus the [context lint tests](../../tools/tests/test_context_lint.py). Node 24 runs the viewer logic directly. The [standard-library linter](../../tools/context_lint.py) checks local destinations, decision references, the UE 5.5 pin, K01–K20 rows and dated change entries. It preserves the paired C and P scopes of D-010, D-015, D-018 and D-023, guards D-013 as P and D-017/D-019/D-020 as R. Other rows take one C, R or P. Any future owner-approved change needs a linked log entry and review of the corresponding guard. The trial engine remains R. Hosted workflow execution, MSVC, UE Editor and packaged Lenovo performance require independent verification.
