# Living design context

Baseline: 2026-12-17. Origin: Hugues's detailed response to the original 220-question design questionnaire, preceded by research discussions. Each topic contains a numbered question/answer ledger; Q001–Q220 is the original baseline and Q221+ append new questions. The wording is condensed while retaining intent; unanswered or ambiguous questions are marked rather than invented. New clarifications append to the change log.

[Open Questions & Engineering Trade-Off Analysis](OPEN_QUESTIONS_ANALYSIS.md) brings together the next owner reviews for M1–M7. Recommendations remain R. See the [decision register](DECISION_REGISTER.md) and [change log](CHANGELOG.md).

## Status vocabulary
- **C** confirmed owner direction; exact tuning may still require testing.
- **P** provisional, suggested, conditional or preference with unresolved details.
- **D** explicitly deferred until later; not a current commitment.
- **O** open/unanswered or requires owner decision.
- **R** assistant recommendation, not an owner decision.
Do not collapse these into one status; a question may include a confirmed part and a deferred subpoint.

| Topic | Question range | File |
|---|---|---|
| Vision | Cross-cutting | [Vision](00-foundation/vision.md) |
| Geography and atmosphere | Q001–012 | [World](01-world/design.md) |
| Geography R&D | R&D | [Geodata](01-world/geodata-feasibility.md) |
| Tablet / menus | Q013–028, Q221 | [Interface](02-interface/design.md) |
| Controller | Q029–040 | [Controls](03-controls/design.md) |
| Lighting / stealth | Q041–056 | [Stealth](04-stealth/design.md) |
| Movement | Q057–068 | [Movement](05-movement/design.md) |
| Combat / materials | Q069–082 | [Combat](06-combat/design.md) |
| Loot / logistics | Q083–097 | [Inventory](07-inventory/design.md) |
| Vehicles | Q098–115 | [Vehicles](08-vehicles/design.md) |
| Construction | Q116–130 | [Bases](09-construction/design.md) |
| Health / progression | Q131–146 | [Survival](10-survival/design.md) |
| NPCs / ecology | Q147–164 | [Population](11-population/design.md) |
| World simulation | Q165–178 | [Weather](12-simulation/design.md) |
| Solo progression | Q179–191 | [Single-player](13-singleplayer/design.md) |
| Multiplayer | Q192–207, Q222 | [Multiplayer](14-multiplayer/design.md) |
| Technical ambition | Q208–220 | [Technical](15-technical/design.md) |
| Research | R&D | [Repository leads](15-technical/research.md), [animation, characters and geodata](15-technical/animation-and-geodata.md) |

## Package 14 implementation audit · 2026-12-25

This cross-check covers all 19 topic files above. Dated experiments describe their own revision. The [scorecard](../roadmap/KPI_SCORECARD.md) separates observed results from playable gates.

| Topic | Evidence in this checkout | Boundary to keep in design reviews |
|---|---|---|
| 00 · Vision | [Session](../core/survival_core/include/survival_core/session_snapshot.hpp) combines six solo systems. Initial perspective switching is recorded under movement. | No independently playable packaged loop. |
| 01 · World and feasibility | [Compiler](../tools/world_compiler/README.md) produces overlapping terrain, six preview box types, five D-022 families and seven acoustic classes. | Bounds P/R. No independent survey, authored interiors or streaming measurements. |
| 02 · Interface | [Browser dialog](../tools/graybox_viewer/inventory_hud.js) retains one physical inventory through power changes. | Separate JS fixture. No terminal drain, GPS or final Q221 presentation. |
| 03 · Controls | [Router](../core/survival_core/src/input.cpp) handles two devices and prioritizes explicit input. | Synthetic input only. Bindings and timed physical tasks open. |
| 04 · Stealth | [Simulation](../core/survival_core/src/simulation.cpp) accepts sound events and applies weather and light. | The surface lookup has no runtime event adapter or occlusion test. |
| 05 · Movement | [Viewer](../tools/graybox_viewer/README.md) shares stance across Walk and Chase and shortens the boom against terrain. | Boxes allow passage. Wall collision, comfort and Q062 remain open. |
| 06 · Combat | [Material tests](../core/survival_core/tests/test_combat_medical.cpp) exercise five fictional impact profiles and component damage. | Acoustic terrain codes imply no ballistic behaviour. Playable feedback remains open. |
| 07 · Inventory | [Transactions](../core/survival_core/src/inventory.cpp) check revisions and nested capacity. D-022 provides static loot anchors. | No automatic spawning, Q086 respawn rule or accepted Q097 curve. |
| 08 · Vehicles | [Fleet](../core/survival_core/src/vehicles.cpp) handles cargo, energy and drive noise. | Candidate crossings do not prove passability, handling or charging access. |
| 09 · Construction | [Shelters](../core/survival_core/src/shelter.cpp) support timed work and electricity. | No automatic site creation or installed utilities from D-022. |
| 10 · Survival | [Physiology](../core/survival_core/src/physiology.cpp) consumes inventory items and reacts to climate. | No local water treatment, harvesting or ridge modifier. |
| 11 · Population | [Agent tests](../core/survival_core/tests/test_simulation_stealth.cpp) exercise routes and perception. | Chokepoints do not create patrols. No wildlife, human NPCs or distant migration. |
| 12 · Simulation | [Clock and weather](../core/survival_core/include/survival_core/simulation.hpp) use 50 ms steps. | Core Storm and viewer Mistral differ. Seasonal risk tags do not schedule seasons. |
| 13 · Solo | [Replay](../tools/graybox_viewer/replay.js) reads a recorded trace. [Disk adapter](../core/survival_persistence/include/survival_persistence/atomic_save.hpp) saves a six-world session separately. | The sample is read-only. No hour exporter in this checkout or packaged restart evidence. |
| 14 · Multiplayer | [Inventory invariants](../core/survival_core/tests/test_inventory_invariants.cpp) cover conflicting local requests. | No replication or public camera rule. Q222 is open. |
| 15 · Design, research and animation/geodata | [UE 5.5 trial bridge](../unreal/Source/SurvivalGame/Private/SurvivalCoreSubsystem.cpp) captures inventory, simulation, combat and fleet. | Shelter, physiology and the separate disk adapter still need integration. No UE importer, engine commitment or plugin adoption follows from research. |

## Update protocol
1. Add owner input to the matching question(s); create a new ID only for new questions.
2. Update status, decision ID and affected milestones if applicable; preserve prior values in CHANGELOG.md.
3. Distinguish user statements, assistant recommendations, and evidence.
4. Update NEXT.md with at most three active priorities and blockers.
5. Update KPI_SCORECARD.md with real measurements only after repeatable tests and hardware/settings.
6. Close questions only when owner direction is clear or an explicitly delegated experiment determines the result.
