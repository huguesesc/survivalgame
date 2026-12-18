# Proposed C++20 core · Package 3

This standalone library implements the D-002 boundary for single-player experiments across M1–M3. It has no engine, network, filesystem or third-party dependency. [USurvivalCoreSubsystem](../../unreal/Source/SurvivalGame/Public/SurvivalCoreSubsystem.h) remains a candidate host. D-017 stays R.

## Reproduce the Linux run

From the repository root with the existing CMake and GCC toolchain, run

```sh
/workspace/survivalgame/.venv/bin/cmake -S core/survival_core -B cmake-build-linux -DCMAKE_CXX_COMPILER=/usr/bin/g++ -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
/workspace/survivalgame/.venv/bin/cmake --build cmake-build-linux --clean-first --parallel 4
cd cmake-build-linux
/workspace/survivalgame/.venv/bin/ctest --output-on-failure
```

Successful test output, including timings, is in `Testing/Temporary/LastTest.log` under that directory. The [scorecard](../../roadmap/KPI_SCORECARD.md) records the measured run. CMake builds the `survival_core` static library and three test executables. Consumers can set `BUILD_TESTING=OFF` when embedding the library. Compile the library with C++20 and exception support for its internal JSON codec. MSVC compilation and Unreal linking remain untested.

## Authority and projections

1. Platform adapters send semantic button events and paired axes to [InputRouter](include/survival_core/input.hpp). Stick magnitude is remapped radially outside a default 0.18 deadzone. Button releases and idle sticks leave glyph selection alone. An explicit event takes priority in prompts. Hints generate no commands. Physical mappings remain deferred under D-024.
2. The session owns one writer for [InventoryWorld](include/survival_core/inventory.hpp) and [Simulation](include/survival_core/simulation.hpp). Serialize commands, ticks, reads and saves on that thread. Only trusted setup and restore code should replace a world. A future host must check access, ownership and proximity before submitting commands and filter data before replication. No transport, simultaneous writers or client authorization are implemented.
3. Initialize with `InventoryWorld::create(initial, world)`. UI gets a detached `world.view(power_pct)` with a revision, physical state and subtree loads. Tablet power is read-only metadata. Use `submit(command, observed_revision)` for potentially stale actions. Convenience methods use the current revision for local actions.
4. Commands operate on a private candidate. Validation precedes publication. The audit ledger records every attempt, including failures, with consecutive transaction IDs. Only successful commands advance the gameplay revision. A rejection changes the ledger in the save, while preserving all items, slots, loads, revision and next item ID. Copying the inventory and retaining the full ledger favor inspection in this experiment. Larger worlds will need measured storage and checkpoint policies.

### Logistics conventions

- Zero is reserved for invalid IDs. Item definitions use nonempty UTF-8 keys. Each instance has one location. Every backpack and pouch belongs to exactly one non-stackable item. Rigs, world storage and trunks are roots.
- Slots count direct instances. Weight and volume include the bag itself in its parent plus all descendants. The iterative graph check rejects cycles and avoids double-counting shared ancestors on moves. Hard capacity is separate from the proposed movement multiplier, which declines from 1 towards 0.75 above a supplied comfort weight. Q097 remains open.
- Splits allocate a fresh ID in the same container. Merges move the entire source quantity into a compatible target and retire the source ID. Rig shortcuts 1–4 reference carried items once each. Moving an enclosing bag out of the rig or consuming a referenced stack clears displaced shortcuts atomically. Drops require an existing world container.

### Simulation conventions

The authority samples one actor and queued sounds on 50 ms steps. Submit elapsed seconds in [0, 86400] per call, rounded to the nearest nanosecond. Provide identical input ordering and total integer nanoseconds for repeatable continuation on the same toolchain. Cross-platform floating-point lockstep is unverified. Coordinates are metres, headings and cone angles are radians from +X, and speed is metres per real second.

D-019 remains **R**. The clock starts at noon with a 120-minute day. Test 60, 120 or 180 via `configure_clock(minutes, hour)`. The illustrative solar curve has equal daylight and night. Weather modifies light-dependent vision, masking and track lifetime. Noise uses a supplied game level at one metre and logarithmic falloff. Kind labels identify events. Up to 256 sounds wait for the next step. Agents follow cyclic routes or return home, remembering only perceived positions during investigation. No level geometry, occlusion or pathfinding is modeled.

Moving actors leave marks at a sampled displacement of at least 0.8 m. Clear-weather intensity expires after 60 seconds, rain after 20 and storms after 10. Only the newest 1,024 marks survive. These are experimental parameters.

### Persistence

`InventorySave` and `SimulationSave` encode separate schema 1 documents. Each load validates a candidate before replacing its destination. Inventory v0 consists of `schema_version`, `definitions`, `containers` and `items` in the same record format. Migration starts with empty shortcuts and history and derives the next ID from the maximum. Schema 1 persists allocator state and the ledger. Revision is the count of accepted commands. Simulation retains clock phase, day count, step remainder, weather, actor, queued sounds, tracks, agents, routes, memory and footprint anchors. Enum ordinals are part of schema 1.

The [JSON codec](include/survival_core/json.hpp) uses sorted UTF-8 byte keys, compact separators, decimal integers, locale-independent round-trip doubles and escaped control characters. Doubles without an exponent or decimal point receive `.0`. It rejects invalid UTF-8 and surrogate pairs, duplicate keys, trailing input, malformed numbers, nonfinite values, out-of-range numbers and nesting beyond 128. Direct codec errors throw `json::Error`. Load adapters translate bad data to a failed `Result`. These are trusted local snapshots. There is no authentication, audit replay, disk replacement protocol or crash recovery yet.
