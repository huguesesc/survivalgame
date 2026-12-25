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

- **Q225 (O)** — What should the next snapshot schema add? Package 10 used schema 2 for weather, loot, crafting and the infected director. It still omits door pose, height above ground, tablet charge and the occupied vehicle. A save made upstairs restores at ground level. Doors restore closed.
- UE has no infected actor and does not start weather, loot or the director. The coordinator has no search, crafting or shoot-an-infected command. The core `Session` supports all of these since Package 10.
- Core vehicles and infected ignore walls. Vehicles have no reverse.
- Only actors loaded at begin play join the session. World Partition streaming needs late registration.
- Saving blocks the game thread and the command ledger grows without limit. Measure both on Windows before a long session.
