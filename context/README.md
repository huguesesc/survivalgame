# Living design context

Baseline: 2026-12-17. Origin: Hugues's detailed response to the original 220-question design questionnaire, preceded by research discussions. Each topic contains a numbered question/answer ledger; Q001–Q220 is the original baseline and Q221+ append new questions. The wording is condensed while retaining intent; unanswered or ambiguous questions are marked rather than invented. New clarifications append to the change log.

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
| Geography and atmosphere | Q001–012, Q233 | [World](01-world/design.md) |
| Geography R&D | R&D | [Geodata](01-world/geodata-feasibility.md) |
| Tablet / menus | Q013–028, Q221–222 | [Interface](02-interface/design.md) |
| Controller | Q029–040 | [Controls](03-controls/design.md) |
| Lighting / stealth | Q041–056 | [Stealth](04-stealth/design.md) |
| Movement | Q057–068, Q223, Q226 | [Movement](05-movement/design.md) |
| Combat / materials | Q069–082, Q228 | [Combat](06-combat/design.md) |
| Loot / logistics | Q083–097, Q224 | [Inventory](07-inventory/design.md) |
| Vehicles | Q098–115 | [Vehicles](08-vehicles/design.md) |
| Construction | Q116–130 | [Bases](09-construction/design.md) |
| Health / progression | Q131–146, Q227 | [Survival](10-survival/design.md) |
| NPCs / ecology | Q147–164, Q229, Q232 | [Population](11-population/design.md) |
| World simulation | Q165–178, Q230 | [Weather](12-simulation/design.md) |
| Solo progression | Q179–191, Q231 | [Single-player](13-singleplayer/design.md) |
| Multiplayer | Q192–207 | [Multiplayer](14-multiplayer/design.md) |
| Technical ambition | Q208–220, Q225 | [Technical](15-technical/design.md) |
| Research | R&D | [Repository leads](15-technical/research.md), [animation, characters and geodata](15-technical/animation-and-geodata.md) |

## Update protocol
1. Add owner input to the matching question(s); create a new ID only for new questions.
2. Update status, decision ID and affected milestones if applicable; preserve prior values in CHANGELOG.md.
3. Distinguish user statements, assistant recommendations, and evidence.
4. Update NEXT.md with at most three active priorities and blockers.
5. Update KPI_SCORECARD.md with real measurements only after repeatable tests and hardware/settings.
6. Close questions only when owner direction is clear or an explicitly delegated experiment determines the result.
