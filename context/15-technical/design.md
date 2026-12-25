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
