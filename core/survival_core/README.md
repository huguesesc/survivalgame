# Standalone C++20 core · Packages 3, 5, 8, 9, 10, 13, 16, 18 and 20

# Standalone C++20 core · Packages 3, 5, 8 and 19

This standalone library implements the D-002 boundary for single-player experiments across M1–M6. It has no engine, network, filesystem or third-party dependency. [USurvivalSimulationSubsystem](../../unreal/Source/SurvivalGame/Public/SurvivalSimulationSubsystem.h) is the uncompiled UE host. D-017 stays R.

## Reproduce Package 20 on Linux

```sh
cmake -S core/survival_core -B /tmp/pkg20-rel -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/pkg20-rel
ctest --test-dir /tmp/pkg20-rel --output-on-failure

cmake -S core/survival_core -B /tmp/pkg20-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
cmake --build /tmp/pkg20-asan
ctest --test-dir /tmp/pkg20-asan --output-on-failure -j4
```

`test_medical_recovery_and_armor` prints one line per scenario. The files in `tests/legacy_saves` were written by the code of commits `1c7b143`, `e5dbea7`, `3fd8c89` and `40361e1`. Do not regenerate them with newer code.

## Reproduce Package 18 on Linux

```sh
cmake -S core/survival_core -B /tmp/pkg18-rel -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/pkg18-rel
ctest --test-dir /tmp/pkg18-rel --output-on-failure

cmake -S core/survival_core -B /tmp/pkg18-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
cmake --build /tmp/pkg18-asan
ctest --test-dir /tmp/pkg18-asan --output-on-failure -j4
```

## Reproduce Package 16 on Linux

```sh
cmake -S core/survival_core -B /tmp/sg-build-pkg16-rel -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/sg-build-pkg16-rel
ctest --test-dir /tmp/sg-build-pkg16-rel --output-on-failure

cmake -S core/survival_core -B /tmp/sg-build-pkg16-asan -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer"
cmake --build /tmp/sg-build-pkg16-asan
ctest --test-dir /tmp/sg-build-pkg16-asan --output-on-failure -j4
```

`test_ballistics_attachments` prints the caliber and hearing tables used in the design notes.

# Standalone C++20 core · Packages 3, 5, 8, 9, 10, 13 and 17

This standalone library implements the D-002 boundary for single-player experiments across M1–M6. It has no engine, network, filesystem or third-party dependency. [USurvivalSimulationSubsystem](../../unreal/Source/SurvivalGame/Public/SurvivalSimulationSubsystem.h) is the uncompiled UE host. D-017 stays R.

## Reproduce Package 17 on Linux

From the repository root with GCC, CMake, Ninja and the existing Python environment installed, run

```sh
rel=/tmp/sg-build-pkg17-rel
san=/tmp/sg-build-pkg17-asan
cmake -S core/survival_core -B "$rel" -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build "$rel" --clean-first -j3
ctest --test-dir "$rel" --output-on-failure -j4
cmake -S core/survival_core -B "$san" -G Ninja -DCMAKE_BUILD_TYPE=Debug \
  -DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -fno-pie" \
  -DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined -no-pie"
cmake --build "$san" --clean-first -j5
ctest --test-dir "$san" --output-on-failure -j4
/tmp/sg-venv/bin/pytest -q
```

The [bridge test](tests/test_ue_coop_audio_bridge.cpp) always uses small in-memory examples. To additionally read all four Package 15 CSVs run `"$rel/test_ue_coop_audio_bridge" "$PILOT/ue_datatables"` and repeat with `$san`. Set `PILOT` to the external bundle root. See [importer verification](../../tools/ue_importer/README.md) for the editor mock. The core stream loader does no file discovery. CTest does not require another checkout.

## Reproduce Package 13 on Linux

```sh
cmake -S core/survival_core -B /tmp/sg-build-pkg13-rel -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/sg-build-pkg13-rel -j$(nproc)
ctest --test-dir /tmp/sg-build-pkg13-rel --output-on-failure
/tmp/sg-build-pkg13-rel/survival_soak_24h
```

For the sanitizer build, repeat the first three in a second directory with the flags given under Package 9. The soak test takes about 11 s in Release and 100 s with sanitizers. The soak tool exits 0 on success, 1 on a failed check and 2 on bad arguments.

## Reproduce Package 10 on Linux

```sh
cmake -S core/survival_core -B /tmp/sg-build-pkg10-rel -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/sg-build-pkg10-rel -j$(nproc)
ctest --test-dir /tmp/sg-build-pkg10-rel --output-on-failure
/tmp/sg-build-pkg10-rel/survival_headless_slice --trace-out /tmp/pkg10_trace_60m.json
```

For the sanitizer build, repeat the first three in a second directory with the flags given under Package 9. The command line tool exits 0 on success, 1 on a failed check and 2 on bad arguments.

## Reproduce Package 9 on Linux

```sh
cmake -S core/survival_core -B /tmp/sg-build-pkg9-rel -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/sg-build-pkg9-rel -j$(nproc)
ctest --test-dir /tmp/sg-build-pkg9-rel --output-on-failure
```

Repeat in a second directory with `-DCMAKE_BUILD_TYPE=Debug`, `-DCMAKE_CXX_FLAGS="-fsanitize=address,undefined -fno-omit-frame-pointer"` and `-DCMAKE_EXE_LINKER_FLAGS="-fsanitize=address,undefined"`. The Package 9 sources have not been built with MSVC yet.

## Package 19 · Offline profiling

From the repository root on Linux, run

```sh
cmake -S core/survival_core -B /tmp/sg-build-pkg19-rel -DCMAKE_BUILD_TYPE=Release
cmake --build /tmp/sg-build-pkg19-rel --parallel 4
ctest --test-dir /tmp/sg-build-pkg19-rel --output-on-failure
/tmp/sg-build-pkg19-rel/survival_bench --markdown
/tmp/sg-build-pkg19-rel/survival_bench --json
```

The CLI defaults to Markdown. The JSON mode writes one report to stdout. Failures go to stderr and return nonzero. With `BUILD_TESTING=OFF`, request `--target survival_bench` explicitly. Neither the CLI nor the new test needs the disk adapter. See [workload and interpretation](../../context/15-technical/design.md) and [Linux evidence](../../roadmap/KPI_SCORECARD.md#package-19).

## Reproduce Package 8 on Windows

From the repository root with VS 2022, CMake and the existing Python environment, run

```powershell
cmake -S core/survival_core -B build/core-win64-test -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=ON
cmake --build build/core-win64-test --config Release --parallel
ctest --test-dir build/core-win64-test -C Release --output-on-failure
cmake -S core/survival_core -B build/core-win64 -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=OFF
cmake --build build/core-win64 --config Release --parallel
.venv\Scripts\pytest.exe tools/world_compiler/tests -q
```

The Unreal module consumes `build/core-win64/Release/survival_core.lib`. The optional sibling `survival_persistence` links to the core in one direction. Set `-DBUILD_PERSISTENCE=OFF` to omit the adapter and disk test. Both libraries use C++20. On 2026-12-22 the clean MSVC Release builds emitted zero compiler warnings. CTest passed 8/8 in 2.46 s. Native pytest reported 17 passed and 3 raw-data skips in 3.76 s. The [scorecard](../../roadmap/KPI_SCORECARD.md) separates static library evidence from Unreal linking and packaging.

## Reproduce the historical Linux run

From the repository root with the existing CMake and GCC toolchain, run

```sh
/workspace/survivalgame/.venv/bin/cmake -S core/survival_core -B /tmp/survival_core_build -DCMAKE_CXX_COMPILER=/usr/bin/g++ -DCMAKE_BUILD_TYPE=Release
/workspace/survivalgame/.venv/bin/cmake --build /tmp/survival_core_build --clean-first --parallel 4
/workspace/survivalgame/.venv/bin/ctest --test-dir /tmp/survival_core_build --output-on-failure
/workspace/survivalgame/.venv/bin/pytest -q
```

Successful test output, including timings, is in `Testing/Temporary/LastTest.log` under that directory. The [scorecard](../../roadmap/KPI_SCORECARD.md) records the measured run. Package 5 built the `survival_core` static library and five test executables. Consumers can set `BUILD_TESTING=OFF` when embedding the library. Compile the library with C++20 and exception support for its internal JSON codec. Unreal linking remains untested here.

## Authority and projections

1. Platform adapters send semantic button events and paired axes to [InputRouter](include/survival_core/input.hpp). Stick magnitude is remapped radially outside a default 0.18 deadzone. Button releases and idle sticks leave glyph selection alone. An explicit event takes priority in prompts. Hints generate no commands. Physical mappings remain deferred under D-024.
2. The session owns one writer for [InventoryWorld](include/survival_core/inventory.hpp), [Simulation](include/survival_core/simulation.hpp), [CombatWorld](include/survival_core/combat.hpp), [VehicleWorld](include/survival_core/vehicles.hpp), [ShelterWorld](include/survival_core/shelter.hpp) and [PhysiologyWorld](include/survival_core/physiology.hpp). Serialize commands, ticks, reads and saves on that thread. Only trusted setup and restore code should replace a world. A future host must check access, ownership and proximity before submitting commands and filter data before replication. [ReplicationAuthority](include/survival_core/replication.hpp) does this for player commands since Package 13. No transport or simultaneous writers are implemented.
3. Initialize with `InventoryWorld::create(initial, world)`. UI gets a detached `world.view(power_pct)` with a revision, physical state and subtree loads. Tablet power is read-only metadata. Use `submit(command, observed_revision)` for potentially stale actions. Convenience methods use the current revision for local actions.
4. Commands operate on a private candidate. Validation precedes publication. The audit ledger records every M2 submission, including failures, with consecutive transaction IDs. Only successful commands advance the gameplay revision. A rejection changes the ledger in the save, while preserving all items, slots, loads, revision and next item ID. Copying the inventory and retaining the full ledger favor inspection in this experiment. Larger worlds will need measured storage and checkpoint policies.

### Logistics conventions

- Zero is reserved for invalid IDs. Item definitions use nonempty UTF-8 keys. Each instance has one location. Every backpack and pouch belongs to exactly one non-stackable item. Rigs, world storage and vehicle cargo zones are roots.
- Slots count direct instances. Weight and volume include the bag itself in its parent plus all descendants. The iterative graph check rejects cycles and avoids double-counting shared ancestors on moves. Hard capacity is separate from the proposed movement multiplier, which declines from 1 towards 0.75 above a supplied comfort weight. Q097 remains open.
- Splits allocate a fresh ID in the same container. Merges move the entire source quantity into a compatible target and retire the source ID. Rig shortcuts 1–4 reference carried items once each. Moving an enclosing bag out of the rig or consuming a referenced stack clears displaced shortcuts atomically. Drops require an existing world container.

### Simulation conventions

The authority samples one actor and queued sounds on 50 ms steps. Submit elapsed seconds in [0, 86400] per call, rounded to the nearest nanosecond. Provide identical input ordering and total integer nanoseconds for repeatable continuation on the same toolchain. Cross-platform floating-point lockstep is unverified. Coordinates are metres, headings and cone angles are radians from +X, and speed is metres per real second.

D-019 remains **R**. The clock starts at noon with a 120-minute day. Test 60, 120 or 180 via `configure_clock(minutes, hour)`. The illustrative solar curve has equal daylight and night. Weather modifies light-dependent vision, masking and track lifetime. Noise uses a supplied game level at one metre and logarithmic falloff. Kind labels identify events. Up to 256 sounds wait for the next step. Agents follow cyclic routes or return home, remembering only perceived positions during investigation. No level geometry, occlusion or pathfinding is modeled.

Moving actors leave marks at a sampled displacement of at least 0.8 m. Clear-weather intensity expires after 60 seconds, rain after 20 and storms after 10. Only the newest 1,024 marks survive. These are experimental parameters.

### M4 · Fictional impacts and care

Use `penetrate` for one material segment or `CombatWorld::strike` for a registered component. Range reduces velocity exponentially. Energy scales with velocity squared. Resistance per thickness unit is 5 for glass, 18 for wood, 42 for sheet metal, 75 for stone and 100 for concrete. A tie stops the projectile. Remaining damage follows the fraction of energy left. Feed a nonzero residual into the next segment or `wound`. Deposited damage reduces component health according to its fragility. A breached part no longer absorbs energy. These are game tuning values. The host resolves collisions. There are no HUD events.

Register patients with `add_patient`. Six zones retain trauma, bleed rate, fractures and splint state. `tick_seconds` accepts 0–86,400 seconds. Summed bleeding lowers blood volume and raises shock, both bounded to 0–100. The host owns the time step and any death policy. A `Treat` command supplies patient, zone, action, item ID and observed M2 revision. Definition keys are `bandage` (reduce bleeding), `tourniquet` (stop limb bleeding), `splint` (stabilize a fractured limb), `saline` (restore volume) and `painkiller` (reduce shock). These are fictional effects for testing Q137.

Treatment and refueling prepare a valid effect before consuming one matching unit. M2 refuses items that own containers, updates ancestor loads and retires empty stacks and shortcuts. Invalid preconditions can fail before M2 submission. Rejected submissions can add a ledger record. Neither path consumes supplies or applies the effect.

Under D-002, the host must verify proximity and ownership before calling `CombatWorld::treat` or `VehicleWorld::refuel`. The standalone single-player core does not yet enforce these checks.

### M5 · Cargo and mobility

Construct one `VehicleWorld` with the session's long-lived `InventoryWorld&`. Supply fresh trunk and cab IDs to `add_vehicle`. M2 registers both roots atomically and owns all items, including nested packs. Use ordinary M2 transfers. `drive_step` reads both subtree weights, accepts a positive speed and heading in radians and advances one 50 ms interval. Submit once per moving vehicle, then call `Simulation::tick(Simulation::step_sec)` once for the scene. `emit_sound` uses M3's existing noise queue, distance falloff and weather. If queuing fails, the vehicle stays put with unchanged energy.

| Experimental profile | Capacity in game units | Unloaded speed limit (m/s) | Moving source dB at 1 m for speed v |
|---|---:|---:|---|
| Bicycle | 0 | 12 | 26 + v |
| QuietEv | 100 | 45 | 42 + 0.8v |
| CombustionUtility | 80 | 40 | 72 + 0.7v |

Cargo lowers the bicycle speed limit. Powered travel costs more per metre with speed and load. One `fuel` unit adds 10 to the combustion tank only if the whole portion fits. The host supplies elapsed seconds of available solar or generator power to `recharge` (0.01 or 0.1 units/s, capped at full). Automatic station integration with the shelter grid, vehicle handling and visible cargo remain open.

### Package 8 · One solo update path

Use [Session](include/survival_core/session_snapshot.hpp) for integrated play. Populate its inventory before adding sites and vehicles. Queue moving vehicles first, then call `session.tick()` outdoors or `session.tick(site)` indoors **once** per 50 ms. This advances shelter work, energy, food condition, physiology, combat and Simulation together. Calling the individual ticks again would double-count time. Site entry requires an actor within 5 m. The host still verifies actual interior membership, access to materials, ownership and collision events.

- Register a camp or occupied building around a distinct existing M2 `WorldContainer`. Supply opening IDs, support, rain protection, warmth, equipment and position. A door requires support 2 and a window 1. `fortify` spends one `plank` at the observed inventory revision. New work takes 30 seconds and repairs take 10. Both finish at 100 durability. Feed infected or environmental hits to `damage`. Destruction cancels a pending repair.
- A panel follows solar elevation and weather. `refuel` spends one `fuel` for 120 seconds at 500 W and queues a 75 dB game event each step. A full sound queue rejects the step before spending energy. The battery uses Wh and elapsed simulation seconds. The 100 W refrigerator takes priority over the 300 W bench. A brownout draws remaining power and grants only fully supplied benefits. The bench exposes availability to the host.
- Directly stored `raw_food` and `cooked_food` age at one fifth speed while cooled. Food in bags ages at ambient rate. Ambient spoilage reaches 1 in about one game day. Splits retain condition and merged stacks take the worse value. Older inventory records without spoilage start fresh. M2 revision still counts accepted commands. Time-driven spoilage is part of snapshot state and can change between commands.
- `physiology.status()` exposes bands and `inspect()` exposes continuous needs, clothing and body temperature. Hunger reaches its cap in a game day, thirst in 16 game hours at normal temperature. `consume` checks the observed revision and accepts water or unspoiled cooked food. Raw food is refused. Cooking recipes remain outside this experiment. Climate is derived from weather and sun. Wetness, wind, shelter and clothing condition affect temperature. `wear` sets the outfit and `damage_clothing` accepts host-reported damage.
- `session.sleep(site, game_hours)` simulates 1–24 game hours synchronously. Fatigue recovers in up to eight hours. An alert or hunting infected interrupts sleep with `Conflict` and preserves elapsed steps. Bleeding and resource use continue. This conservative check applies to all registered infected. Construction continues once started. All durations, coefficients and thresholds are experiments. Q166 remains open and D-019 remains R.

### Package 9 · First-person slice

[SliceCoordinator](include/survival_core/slice.hpp) wraps one `Session` for a playable host. Build it with `SliceCoordinator::create(seed, hooks, out)`, feed it buttons, axes and a `PlayerSample` each frame, then call `advance(frame_seconds)`. Do not also tick the session.

| Header | Content | Design |
|---|---|---|
| [bodycam.hpp](include/survival_core/bodycam.hpp) | Camera solver | [Movement](../../context/05-movement/design.md) |
| [input.hpp](include/survival_core/input.hpp) | `InputState`, focus gating, look scaling | [Controls](../../context/03-controls/design.md) |
| [inventory_projection.hpp](include/survival_core/inventory_projection.hpp) | One view for every power state | [Interface](../../context/02-interface/design.md) |
| [interaction.hpp](include/survival_core/interaction.hpp) | Placements, offers, reach checks | [Inventory](../../context/07-inventory/design.md) |
| [slice.hpp](include/survival_core/slice.hpp) | Coordinator, starter content, save hooks | [Technical](../../context/15-technical/design.md) |

### Package 10 · World systems

All four stay idle until the host starts or fills them. `Session::tick` advances them.

| Header | Start with | Design |
|---|---|---|
| [weather.hpp](include/survival_core/weather.hpp) | `weather.start(seed, state, simulation)` | [Weather](../../context/12-simulation/design.md) |
| [loot.hpp](include/survival_core/loot.hpp) | `loot.start`, `add_zone`, `add_cache`, then `search` | [Survival](../../context/10-survival/design.md) |
| [crafting.hpp](include/survival_core/crafting.hpp) | `crafting.start(request, session.workshop())` | [Survival](../../context/10-survival/design.md) |
| [ai_director.hpp](include/survival_core/ai_director.hpp) | `director.start(seed, extent)`, then `add_cluster` | [Population](../../context/11-population/design.md) |

[bodycam.hpp](include/survival_core/bodycam.hpp) also solves the third-person chase view (D-025). Call `step`, sweep to the solved camera position, then call `collide` with the free fraction. [tools/headless_slice.cpp](tools/headless_slice.cpp) is a worked example of all systems together.

Snapshots use schema 4 since Package 18. Schemas 1 to 3 still load. Public headers must not use Unreal macro names such as `check` or `verify` for functions.

### Package 13 · Sound and co-op protocol

| Header | Start with | Design |
|---|---|---|
| [audio_events.hpp](include/survival_core/audio_events.hpp) | `emit(simulation, footstep(surface, gait, grams, position))` | [Stealth](../../context/04-stealth/design.md) |
| [replication.hpp](include/survival_core/replication.hpp) | `authority.join`, `submit`, `tick`, then `encode_delta(acknowledged, authority.view(session, player))` | [Multiplayer](../../context/14-multiplayer/design.md) |

Call `authority.tick(session)` instead of `session.tick()`, not both. The host must authenticate connections and keep the last acknowledged state for each client. `authority.full` contains every secret, so send it only to trusted peers.

### Package 16 · Weapons and tactics

| Header | Start with | Design |
|---|---|---|
| [ballistics.hpp](include/survival_core/ballistics.hpp) | `session.weapons.reload(weapon, rig)`, tick, then `fire`. Give each weapon item a `weapon_container` | [Combat](../../context/06-combat/design.md) |
| [ai_tactics.hpp](include/survival_core/ai_tactics.hpp) | `session.tactics.start(seed)`, then `add_cover`, `add_wall`, `add_hostile` | [Population](../../context/11-population/design.md) |

After `fire`, emit `shot.sound`, call `tactics.overflight` along the aim, and pass `flight(...).projectile` to `strike` or `wound` with distance 0, because range is already applied. `SliceCoordinator` does all of this. Attach parts with ordinary transfers, and check `weapon_permits` first if you bypass `player_may`.

### Package 18 · World ledger

| Header | Start with | Design |
|---|---|---|
| [world_ledger.hpp](include/survival_core/world_ledger.hpp) | `world_ledger.start(session.surroundings())`, then add caches, notes, contacts, contracts and signals in that order | [Simulation](../../context/12-simulation/design.md), [single-player](../../context/13-singleplayer/design.md) |

`Session::tick` keeps the records current. Read them, but change buildings, vehicles and items through their own worlds. Call `link_parts` once per vehicle to track its tire and engine components.

### Package 20 · Healing and armor

| Header | Start with | Design |
|---|---|---|
| [combat.hpp](include/survival_core/combat.hpp) | `session.combat.set_medical_rules({RecoveryPolicy::RestWhenFedAndTreated, true})`, or `SliceSeed::medical` | [Survival](../../context/10-survival/design.md) |
| [ballistics.hpp](include/survival_core/ballistics.hpp) | Put `soft_vest`, `plate_carrier` or `helmet` directly in the rig. Send harm to the player through `wound_actor` | [Combat](../../context/06-combat/design.md) |
| [slice.hpp](include/survival_core/slice.hpp) | `set_aim(AimTrace)` for spread, drop and ricochet | [Combat](../../context/06-combat/design.md) |

`Session::tick` and `sleep` advance healing for the simulated actor. `CombatWorld::tick_seconds` alone only bleeds. New treatment keys are `antiseptic` and `antibiotics`.

### Persistence

`InventorySave` and `SimulationSave` encode separate schema 1 documents. Each load validates a candidate before replacing its destination. Inventory v0 consists of `schema_version`, `definitions`, `containers` and `items` in the same record format. Migration starts with empty shortcuts and history and derives the next ID from the maximum. Schema 1 persists allocator state and the ledger. Revision is the count of accepted commands. Simulation retains clock phase, day count, step remainder, weather, actor, queued sounds, tracks, agents, routes, memory and footprint anchors. Enum ordinals are part of schema 1.

`CombatSave` and `VehicleSave` also use schema 1. Zone order follows `BodyZone`. Component state derives from saved health. Since Package 20 a combat document may also hold `medical_rules`, `antibiotic_days`, `dirt`, `infection`, `knit` and `sprained`. Each is left out when unused. Vehicle records store pose, energy and M2 references. The fleet loader checks complete coverage, owner IDs, kinds and capacities without creating items or containers. M2 still reads legacy unassigned trunks. Older binaries cannot read the new cargo and consumption command types.

Capture all documents between commands. Pass the session's inventory to `CombatSave::save`. Restore inventory first in a fresh session, then pass it to `CombatSave::load` and bind the fleet to it. Both loaders reject a missing or mismatched `inventory_revision` before replacing live state. Equal revisions cannot distinguish unrelated saves. Only publish the session after every load succeeds.

The [JSON codec](include/survival_core/json.hpp) uses sorted UTF-8 byte keys, compact separators, decimal integers, locale-independent round-trip doubles and escaped control characters. Doubles without an exponent or decimal point receive `.0`. It rejects invalid UTF-8 and surrogate pairs, duplicate keys, trailing input, malformed numbers, nonfinite values, out-of-range numbers and nesting beyond 128. Direct codec errors throw `json::Error`. Load adapters translate bad data to a failed `Result`. These are trusted local snapshots. There is no authentication or audit replay.

### Session snapshots and disk slots

`SessionSnapshot::save` returns schema 4 JSON with all thirteen documents, inventory revision and save generation. A 64-bit FNV-1a checksum covers the canonical payload. `SessionSnapshot::load` checks integrity, loads M2 first, then validates dependent revisions and storage links before replacing a `std::unique_ptr<Session>`. Refresh borrowed references after successful replacement. Treat input as trusted local data. The checksum detects accidental changes and offers no protection against deliberate rewriting.

Use [survival_persistence::save and load](../survival_persistence/include/survival_persistence/atomic_save.hpp) on a local filesystem in an existing directory. Reserve the slot and its `.bak`, `.tmp`, `.bak.tmp` and `.lock` siblings. A writer lock covers rereading, generation comparison and publication. Saving requires the current generation and a nondecreasing M2 revision. Success increments generation even when only time passed. The adapter flushes file contents before same-directory replacement, rotating only a validated primary into the backup. The first save has no previous generation to recover.

Missing or invalid primary data triggers backup validation. A successful fallback returns the older generation. Saving that recovered session preserves the good backup. Unsupported versions and I/O errors are surfaced to the caller. Two invalid copies fail closed. The tests exercise interrupted file contents and failed replacement preparation. Physical power loss, network filesystems and recovery across a packaged process restart remain unverified.
