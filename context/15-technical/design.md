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

## UE 5.5 pilot capture · 2027-01-02

Wave 1 produced five rendered views on the Lenovo RTX 5070 according to Hugues. Rebuild the Win64 core and Editor, then rerun the [pilot builder](../../unreal/Content/Python/build_gemenos_pilot_level.py) to generate the tint material, terrain and map. Launch `UnrealEditor.exe SurvivalGame.uproject /Game/Maps/Gemenos_Pilot -game -AutoVerifyShots` with rendering enabled. Keep the five PNGs, `verify_fps.json` and run settings together. The [scorecard](../../roadmap/KPI_SCORECARD.md) separates this short check from packaged K02. D-017 remains R.

## Package 9 architecture · 2026-12-25

The first-person slice puts its rules in the engine-free [core](../../core/survival_core/README.md) so Linux tests and UE compile the same source. **UE 5.5 compilation, Editor launch, packaging and play are NOT RUN.** D-017 stays R.

### Layers (D-002)

| Layer | Owns | Must not |
|---|---|---|
| `survival_core` worlds and `Session` | Rules, state, 50 ms step, snapshot | Know about disk, UE or devices |
| `SliceCoordinator` | One session, input focus, access checks, step accumulator | Touch the filesystem or report combat outcomes |
| `survival_persistence` | Slot file, backup, lock, flush | Know about UE or UI |
| UE adapters | Collision, traces, camera, actors, input assets | Change a world except through the coordinator |

### UE class boundaries

| Class | Role |
|---|---|
| `USurvivalSimulationSubsystem` | World subsystem. Builds the session from placed actors, advances it, and is the only file that uses the disk library |
| `ASurvivalPlayerController` | Binds both devices, applies look, hosts the ViewModel and raises prompt and visibility events |
| `ASurvivalCharacter` | Movement, collision, traces, vehicle seat |
| `USurvivalBodycamComponent` | Camera component around `BodycamSolver` |
| `USurvivalInventoryViewModel` | The only inventory ViewModel. Rows out, commands in |
| `ISurvivalInteractable`, `USurvivalInteractableComponent` | Presentation contract and level data for one placement |
| Eight interactable actors | Placeholder cubes that re-read core state each frame |
| `ASurvivalGameMode` | Spawns the character and controller |

These replace the Package 6a `USurvivalCoreSubsystem`, `UInventoryViewModel` and `ASurvivalCharacterBase`. Keeping both would have created two authorities and two inventory ViewModels. The new subsystem is per world, not per game instance, so changing level ends the session unless it was saved.

### Frame and step order

1. The controller applies input to the coordinator.
2. The character reports its pose, reads its speed limit, updates trace targets and moves the camera.
3. The subsystem adds frame time. Each whole 50 ms step moves the vehicle or queues footsteps, updates the actor, then calls `Session::tick` once.

A frame runs at most five steps. Longer hitches drop the excess and log it, because catching up would cause another hitch. A rejected drive step stops the vehicle, not the world. Player actions leave one sound slot free per shelter so a running generator can always queue its noise. Without that reserve a full queue would block every later step. A test covers it.

### Coordinates

Core metres use UE's X and Y axes divided by 100. Core heading equals UE yaw. Core poses are planar, so UE finds the ground height with a trace.

### Save and load

The coordinator receives save and load functions from its host. A load is checked for the expected player and rig before it replaces the live session. A failed load changes nothing. After a load, held buttons are ignored until released, the player is on foot and actors re-read their state.

### Verification

`test_vertical_slice` covers the rules, `test_bodycam` the camera and `test_ue_contract` the UE sources as text. The last one checks macros, includes, definitions, enum order, bindings, build wiring and the D-002, D-003, D-008 and D-021 boundaries. It cannot detect a wrong UE API call. Results are in the [scorecard](../../roadmap/KPI_SCORECARD.md).

### Known gaps and open questions

- **Q225 (O)** — What should the next snapshot schema add? Package 10 used schema 2 for weather, loot, crafting and the infected director. It still omits door pose, height above ground, tablet charge and the occupied vehicle. A save made upstairs restores at ground level. Doors restore closed. Package 16 used schema 3 and Package 18 used [schema 4](../12-simulation/design.md) for the world ledger. Package 20 needed no new schema. The omissions above remain.
- UE has no infected actor and does not start weather, loot or the director. The coordinator has no search, crafting or shoot-an-infected command. The core `Session` supports all of these since Package 10.
- Core vehicles and infected ignore walls. Vehicles have no reverse.
- Only actors loaded at begin play join the session. World Partition streaming needs late registration.
- Saving blocks the game thread and the command ledger grows without limit. Measure both on Windows before a long session.

## Package 13 architecture · 2026-12-25

| Layer | Owns | Must not |
|---|---|---|
| [`audio_events`](../../core/survival_core/include/survival_core/audio_events.hpp) | Catalogue, surface and wall rules, engine-neutral cue data | Load assets or change the save format |
| [`replication`](../../core/survival_core/include/survival_core/replication.hpp) | Envelope, validation, records, delta, interest | Simulate, open sockets or trust a client |
| [`soak_24h`](../../core/survival_core/tools/soak_24h.cpp) | Scripted endurance run | Ship in the game library |

Design detail is in [multiplayer](../14-multiplayer/design.md), [stealth](../04-stealth/design.md) and [simulation](../12-simulation/design.md).

### Choices

- **Records come from the save.** `SessionSnapshot::save` already writes every authoritative field in canonical form. Splitting it into records means the digest cannot miss a field that is saved. The cost is about 1.1 ms per client view.
- **One rule, one place.** `foot_speed_mps` and `player_may` moved out of `SliceCoordinator` so solo and network checks cannot drift. Generator and vehicle sound levels are also defined once.
- **Sounds map to existing `NoiseKind` values.** A new value would have been written into saves that older builds refuse. Snapshot schema 2 is unchanged.
- **FNV-1a finds accidents, not attackers.** The transport must authenticate and encrypt.
- **Malformed input cannot change state.** Both decoders check bounds and work on a copy. Tests truncated and altered thousands of frames under ASan and UBSan.

### Wire format

Integers are LEB128. Digests and doubles are eight little-endian bytes. The first byte is the format version.

| Frame | Layout |
|---|---|
| Command `0xC1` | player, seq, tick, operation byte, fields |
| Delta `0xD1` | base digest, target digest, tick, removed count and keys, changed count, then per record: key, kept start, kept end, new length, new bytes |

A key is a kind byte and an ID. Kind and operation numbers are part of the format. Change the version byte before reordering them.

### Soak benchmark

Release build, 24 simulated hours with 48 disk reloads and all checks: 5.26–5.31 s in three trials, about 16,300 simulated seconds per real second. The sanitizer build ran the same day twice in 102 s without a report. Conditions are in the [scorecard](../../roadmap/KPI_SCORECARD.md).

### UE integration left to do

- Report the physical surface in `PlayerSample` and play `AudioCue` data. Neither exists in the UE module.
- Rebuild both Win64 libraries. MSVC has not compiled Packages 9, 10 or 13.
- Q225 gains two candidates: a position for doors and other components, needed to replicate them, and more than one actor.

## Package 16 architecture · 2026-12-25

| Layer | Owns | Must not |
|---|---|---|
| [`ballistics`](../../core/survival_core/include/survival_core/ballistics.hpp) | Flight, penetration, ricochet and near-miss rules. `WeaponWorld`: chamber, dirt, jam, current handling step | Own rounds or attachments. Those stay in M2 |
| [`ai_tactics`](../../core/survival_core/include/survival_core/ai_tactics.hpp) | `TacticsWorld`: infected minds, human hostiles, cover, walls, player suppression | Replace the director or the senses in `Simulation` |
| `SliceCoordinator` | Weapon in hand, one ready button, threat cues | Report what a shot did |
| [`USurvivalCombatComponent`](../../unreal/Source/SurvivalGame/Public/SurvivalCombatComponent.h) | Read-only Blueprint view | Hold state or read wounds |

### Choices

- **Attachments are items, not a new structure.** Inventory, saves, weight and co-op transfers needed no new format.
- **Penetration has one table.** `flight` returns the existing `Projectile`, so doors, tires and bodies keep the rules from Package 5.
- **Every shot draws the same number of random values,** whether or not it jams. Hostile shots do the same.
- **Snapshot schema 3** adds `weapons` and `tactics`. A schema 2 save written by the previous build was loaded, fired and reloaded. A weapon without a record counts as clean, and chambered if it holds rounds. Older builds cannot read schema 3. This answers part of Q225, which stays open.
- **Step order:** crafting, weapon handling, combat timers and simulation as before. Tactics run just before the director listens.
- **Co-op views stay closed.** The allow-list in `replication` does not name the new worlds, so clients see neither. Hostiles would need a record kind before co-op could show them.

### UE integration left to do

- Compile it. UE 5.5 and MSVC have not seen Package 16.
- Pawns driven by `Threats()`, montages driven by `Weapon().StepProgress`, a low-pass filter and vignette from `Suppression()`.
- Extra traces for spread, drop and ricochet, passed as an `AimTrace` since Package 20. A way to place cover points, walls and hostiles in a level and pass them as `SliceSeed::tactics`.
- Tell the coordinator which body zone was struck. `set_aim` accepts it, but UE sends none, so the torso is assumed.

## Package 18 architecture · 2026-12-26

[`WorldLedger`](../../core/survival_core/include/survival_core/world_ledger.hpp) is a member of `Session`, idle by default. Rules are in [simulation](../12-simulation/design.md).

- **Copies, not a second authority.** It reads the live worlds through `LedgerContext`. It writes only through `LootWorld::restock` and one inventory command per delivery.
- **`ComponentKind::VehicleEngine`** is new, so engine damage uses the same combat component as tires and doors.
- **Co-op views stay closed.** The full replica carries the ledger. Filtered client views do not.
- **UE left to do:** compile it, start the ledger from the seed, add actions for tuning, reading and contracts.

## Package 20 architecture · 2026-12-26

- **Medical state stays in `CombatWorld`.** Healing and infection extend the existing wound record. `Session` supplies food, warmth and rest once per step, so combat does not depend on physiology.
- **One path for harm to the player.** `wound_actor` applies armor, wounds, then wears the armor through an ordinary inventory command. The director and tactics both use it.
- **Armor is an item.** Its place decides whether it is worn, and `condition` holds its wear. No new save field was needed.
- **Optional fields instead of schema 5.** They follow the existing pattern for item condition and reopened loot places. Default saves keep their exact bytes.
- **Ricochet rolls are derived from the shot.** They do not advance the saved random sequence, so a host that describes surfaces gets the same jams as one that does not.
- **One actor.** `actor_rig` picks the lowest player rig. Co-op needs a real link between actor and rig (M8).
- **UE left to do:** compile it, set `SliceSeed::medical`, fill in `AimTrace`, show infection and sprains.

## Package 17 · UE 5.5 integration contracts · 2026-12-25

The UE module still requires a Windows build. The Package 13 surface and cue gap now has an adapter. Package 10 seeded weather starts on new UE sessions with trial seed 17. Existing saves restore their own weather. Loot caches, shelter ownership, crafting jobs and infected clusters are **not** created by importing geography. Their registration, gameplay commands and streaming lifetime still need design and tests.

### Gémenos ingestion and row identity (D-022)

The [importer](../../tools/ue_importer/README.md) verifies manifest sizes and SHA-256 values before planning. Its only permitted nested manifest paths are the four known CSVs. Missing files named by a manifest fail. Optional files alongside an older manifest get schema and join checks without a source digest guarantee. A validated plan holds CSV text to avoid rereading changed files during editor mutation.

| Package 15 file stem | Native row in [GemenosRows.h](../../unreal/Source/SurvivalGame/Public/GemenosRows.h) | Placement or interpretation |
|---|---|---|
| DT_GemenosBuildings | FGemenosBuildingRow | Oriented box centre in XY. Z is the ground pivot. The 100 cm cube needs half its height added to Z |
| DT_GemenosShelterClusters | FGemenosShelterClusterRow | Radius in cm, count and pipe-delimited building IDs. A cluster grants no storage access |
| DT_GemenosWaterNodes | FGemenosWaterNodeRow | Waterway, kind and qualitative risks. A point grants no drink action |
| DT_GemenosChokepoints | FGemenosChokepointRow | Road list, kind, vehicle flag and branch count. A road cut may have an empty waterway ID |

`Name` is the DataTable key. No duplicate Name property is reflected. The remaining properties follow CSV order. IDs, including variation strings and pipes, remain strings. Counts are int32, dimensions and scores are doubles, and the three flags are booleans. `SourceId` joins the source records. Do not persist a row index, label or actor address. The [host stream loader](../../core/survival_core/src/pilot_table.cpp) checks the header, field counts, quoting, types and key uniqueness before returning a table. The Python tests compare its headers to the reflected properties and the importer schema.

Blueprint tags distinguish the old footprint template from the optional gameplay template, variant and loot zone. Keep the original variation ID. Never rescale a footprint using a gameplay tag. JSON coordinates use east and north in metres. CSV coordinates already include the conversion to UE centimetres with positive Y south. For ecology points the importer converts back to grid metres for AOI clipping and bilinear height sampling. It merges JSON and CSV by group and source ID, so a point appearing in both spawns once. DataTables retain the full bundle when only the core level is populated.

The adapter uses Epic's [5.5 DataTableFactory](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/DataTableFactory?application_version=5.5) and [DataTableFunctionLibrary](https://dev.epicgames.com/documentation/en-us/unreal-engine/python-api/class/DataTableFunctionLibrary?application_version=5.5). It resolves native script structs, checks returned row names and saves only importer-owned assets. Repeat imports preserve asset references. Replacement keeps old actors until the new actors and tables succeed. CSV restoration on failure is best effort. Asset checkout, a partial actor deletion or an editor crash still require inspection. Use one editor writer and a disposable level for the first run.

### Audio routing and authority

The character reads the movement floor hit's `surface=` actor tag. Trial mapping sends urban paving and asphalt to asphalt, trails and scree to gravel, pine scrub to grass, forest floor to its own profile and stream banks to puddle. Explicit wood and stone interior tags are supported. Unmarked floors fall back to asphalt. These tags do not paint a landscape or supply automatic per-pixel ground materials.

At a stride, the coordinator applies ground wetness, gait and inventory load. AI hears one combined event. The bounded presentation queue carries separate shoe and gear events, successful reloads and spent shots. A blocked or absent consumer cannot stall the fixed step. Loading clears the queue. The static catalogue also supports suppressed fire and looping descriptors. No sound is tied to a strike or a director outcome.

`route_audio` uses the core propagation rule, listener position, current weather masking and optional wall loss. The subsystem drains once per frame, broadcasts `FSurvivalSoundCue` with a cue key, planar origin and radius in cm, gain, low-pass cutoff and loop flag. The current listener is the local simulation actor. Wall loss defaults to zero. Mixer integration should spatialize once and avoid applying distance loss twice. Sound assets, room tracing, guest delivery, vehicle loop lifetime and actual playback remain open.

### One camera rig and one HUD

`ASurvivalCharacter` mounts the existing bodycam on the [spring arm socket](../../unreal/Source/SurvivalGame/Private/SurvivalSpringArm.cpp). P and hold A are trial bindings for one action. A repeated trigger cannot toggle twice. The coordinator owns the preference. The solver blends arm length, shoulder, field of view and body-worn effects. Its zero-length pose is first person. The UE adapter computes the eye from the capsule, sweeps to the proposed socket, clamps the solver, then updates the socket synchronously. Spring-arm ticking, secondary lag and the second collision test are disabled. A wall shortens the arm without changing the selected mode.

Aim and interaction still run from the eye. The camera changes neither reach nor simulation bytes. The character hides the placeholder body inside 80 cm. The HUD exposes device glyphs, an optional interaction and personal health. The physical inventory tree, revision, quick slots and health are identical at 0% and 100% power. Only telemetry loses values. The controller has one ViewModel. No widget has been playtested. The [multiplayer contract](../14-multiplayer/design.md) keeps the client replica separate from these local authority paths.

### Linux to Lenovo verification

1. Run the [Release and sanitizer suites](../../core/survival_core/README.md) with always-on checks. The bridge test executes real C++20 routing, commands, replica application, camera poses and HUD projections. Static UE checks inspect includes, reflection macros, bindings, isolation, socket order and absence of combat channels.
2. Run pytest with mock editor actors and assets. Exercise malformed schemas, duplicate keys, stale template joins, partial data, failed asset updates and reruns. Run the same plan against the external Package 15 bundle when available. The synthetic compiler fixture covers a clean checkout separately from archive provenance.
3. Rebuild both Win64 libraries and the 5.5 Editor target. Run UHT, verify plugin loading and reflected CSV import, reload assets, inspect one row per type and compare signed positions to independent controls. Test wall, seat, freelook, tap versus hold, both inventory power states and surface tags in PIE, then repeat the gameplay checks after packaging. Record device, driver, settings and logs in the [scorecard](../../roadmap/KPI_SCORECARD.md).

**UE5 Editor runtime on Lenovo is NOT RUN.** No host test validates UHT, packaging, asset serialization, audible quality, camera comfort, network play or FPS. D-017 remains R.

## Package 14 · Integration gap

D-002/D-017 · The [UE 5.5 scaffold](../../unreal/Source/SurvivalGame/Private/SurvivalSimulationSubsystem.cpp) advances simulation and combat and captures four subsystems. The [standalone session](../../core/survival_core/src/session_snapshot.cpp) also advances shelter and physiology in a fixed step. **R** Before a packaged restart trial, give the host a single session clock and use the existing [disk adapter](../../core/survival_persistence/include/survival_persistence/atomic_save.hpp). Avoid advancing simulation twice. Compare a shelter battery and thirst immediately after restore and one step later. The [ecology import contract](animation-and-geodata.md#package-14--ecology-import-contract) keeps compiled terrain independent of those changes.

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
