# Living roadmap v0.2 — 2026-12-17

**Objective:** build a real, scalable survival sandbox with a playable single-player core first; prove feel and systems before scaling content. Roadmap is edited after experiments and user answers. Estimates are _weekend-equivalent effort windows_ for one owner + AI coding tools, not delivery commitments. A weekend-equivalent ≈ 8–12 hours of owner time, agent work additional. Dependencies overlap only where independent. First full solo slice is plausibly 6–12+ months; broader game 12–24+ months and multiplayer production may take materially longer. Avoid pretending massive scope is achievable just because assistants generate code.

| Gate | Phase | Indicative effort | Depends on | Status |
|---|---|---:|---|---|
| M0 | Studio setup and feasibility | 1–3 weekends | — | In progress · [Windows and Linux evidence](KPI_SCORECARD.md), UE build and tile import pending |
| M1 | First-person feel + map graybox | 3–6 weekends | M0 | Spring-arm and importer contracts tested on Linux · UE compile and feel pending |
| M2 | Inventory + tablet + persistence | 4–8 weekends | M1 | Windows disk recovery tested · ViewModel written · widget pending |
| M3 | Stealth, survival clock + infected | 4–8 weekends | M1/M2 | Weather and infected director and surface sounds tested on Linux · rendered pilot pending |
| M4 | Fictional combat + environmental material lab | 3–6 weekends | M1/M3 | Weapon handling, attachments, tactics, armor and optional healing tested on Linux · playable lab pending |

| M3 | Stealth, survival clock + infected | 4–8 weekends | M1/M2 | Seeded weather and audio descriptors tested on Linux · playback and rendered pilot pending |
| M4 | Fictional combat + environmental material lab | 3–6 weekends | M1/M3 | Linux core tested, infected fight back · playable lab pending |

| M1 | First- and third-person feel + map graybox | 3–6 weekends | M0 | Browser exploration, templates and ecology checked · playable graybox pending |
| M2 | Inventory + tablet + persistence | 4–8 weekends | M1 | Windows disk recovery tested · UI pending |
| M3 | Stealth, survival clock + infected | 4–8 weekends | M1/M2 | Windows solo needs and sleep tested · rendered pilot pending |
| M4 | Fictional combat + environmental material lab | 3–6 weekends | M1/M3 | Linux core tested · playable lab pending |
| M5 | Vehicles, cargo + base logistics | 4–8 weekends | M2/M3 | Windows shelter and transport core tested · playable loop pending |
| M6 | Integrated solo vertical slice | 6–12 weekends | M2–M5 | Scripted 60-minute and 24-hour headless runs passed on Linux · world ledger tested over nine game days · playable slice pending |
| M7 | Expand world, simulation & original assets | Ongoing; staged 3–6 month tranches | M6 | Deferred until gate |
| M8 | Private co-op conversion | 2–6+ months; iterative | M6, networking gates throughout | Later · host and guest bridge tested in process, no transport |
| M9 | Public multiplayer scaling | Multi-stage, potentially team/infrastructure | M8 | Long-term |

## Package 22 · 2026-12-29

M0/M1 graybox buildings gain real heights and roof forms from IGN BD TOPO and Overture through [buildings_3d](../context/01-world/design.md#package-22--accurate-building-shapes-from-bd-topo-and-overture--2026-12-29). Shell extrusion is mock-tested only. UE 5.5 import, visual review and licensing clearance for distribution remain open. No gate closed.

## Package 20 · 2026-12-26

The core now has optional healing, infection and splint rules, armor that wears out, and spread, drop and ricochet in the coordinator. [Linux evidence](KPI_SCORECARD.md) covers 24/24 CTest entries in Release and sanitizer builds. **UE 5.5 and MSVC are NOT RUN.** No gate closed and no checkbox below changed.

| Gate | What Package 20 adds | What still blocks it |
|---|---|---|
| M2 | Armor worn through the one inventory. Old saves from four schemas kept as tests | Widget (Q221), packaged restart |
| M3 | Food, warmth and rest can decide recovery | Owner choice (Q227, Q234), rendered pilot |
| M4 | Player armor, aim detail for spread, drop and ricochet | UE traces, armor on hostiles, repair (Q236), melee, feel |
| M6 | Healing makes long games possible when switched on | Owner choice (Q227), medicine and armor in loot (Q235), a person playing it (K15) |

## Package 18 · 2026-12-26

The core now remembers looted places, buildings, parked vehicles, contacts, contracts and clues across sessions. [Linux evidence](KPI_SCORECARD.md) covers 23/23 CTest entries in Release and sanitizer builds. **UE 5.5 and MSVC are NOT RUN.** No gate closed and no checkbox below changed.

| Gate | What Package 18 adds | What still blocks it |
|---|---|---|
| M2 | Schema 4 saves, journal entries without duplicates | Widget (Q221), journal screen, packaged restart |
| M5 | Parked vehicles keep place, energy and damage. Buildings keep boards, owner and power | Damage that changes driving, playable loop |
| M6 | Radio leads, opt-in work, notes and hidden caches as rules | Content, coordinator actions, receiver choice (Q231), a person playing it (K15) |
| M7 | Optional slow loot return, building wear | Owner choices (Q230, Q233) |

## Package 16 · 2026-12-25

The core now has caliber profiles, attachments, jams, staged reloads and tactical behaviour for infected and human hostiles. [Linux evidence](KPI_SCORECARD.md) covers 22/22 CTest entries in Release and sanitizer builds. **UE 5.5 and MSVC are NOT RUN.** No gate closed and no checkbox below changed.

| Gate | What Package 16 adds | What still blocks it |
|---|---|---|
| M2 | Attachments inside the one inventory, schema 3 saves | Widget (Q221), packaged restart |
| M3 | Infected memory, pack calls, lunges, stagger and crawl | UE infected pawn, navigation, rendered pilot |
| M4 | Weapon handling, armor and ricochet rules, shooting infected and hostiles through the coordinator | UE traces for spread and drop, recoil, melee, owner's view on feel |
| M6 | Human hostile behaviour for the planned NPC encounter | Bodies, level data, a person playing it (K15) |

## Package 17 · 2026-12-25

[Linux evidence](KPI_SCORECARD.md) now covers 21 CTest entries and 98 Python tests. The [Editor handoff](../unreal/README.md) remains the next gate. **UE5 Editor runtime on Lenovo is NOT RUN.** No gate closed.

| Gate | Evidence added | Remaining test |
|---|---|---|
| M0 | Existing bundle and external Package 15 data read by the mock. Four CSVs parsed in C++ | Build with MSVC and UHT, import one Landscape, reload DataTables, package |
| M1 | Core camera solver drives a spring-arm socket in source. Mock placement retains D-022 IDs | Wall, vehicle and corner tests on both devices, independent map controls |
| M2/M4 | Physical inventory matches at both power extremes. Shot audio and HUD match across hit and miss | One widget and packaged save restart, visual and audible inspection |
| M3 | Surface tags, seeded weather and separate shoe and equipment descriptors | Licensed or original cues, listener checks on two floors, rendered infected |
| M8 | One authority clock, guest filtering, lost ACK and reset checks | Simulated guests, authenticated transport, real clients, K16/K17 |

## Package 13 · 2026-12-25

The core now has a sound catalogue, an in-process co-op protocol and a 24-hour soak. [Linux evidence](KPI_SCORECARD.md) covers 20/20 CTest entries in Release and sanitizer builds. **UE 5.5 and MSVC are NOT RUN.** No gate closed and no checkbox below changed.

| Gate | What Package 13 adds | What still blocks it |
|---|---|---|
| M2 | 48 more disk reloads, item books checked every 300 s | Widget (Q221), packaged restart |
| M3 | Seven footstep surfaces, wall and weather muffling | UE surface trace, sound assets, rendered pilot |
| M5 | Twelve truck trips and 24 barricade repairs in one run | Vehicle collision, controller driving |
| M6 | Twelve game days without a broken invariant | A person playing it (K15), wound healing (Q227) |
| M8 | Command checks, deltas, interest grid | More than one simulated actor, transport, two machines (K16, K17) |

## Package 10 · 2026-12-25

The core now has weather, loot, crafting and a persistent infected population. A scripted solo hour runs all systems together without a renderer. [Linux evidence](KPI_SCORECARD.md) covers 17/17 CTest entries in Release and sanitizer builds. **UE 5.5 compilation on Linux is NOT RUN.** No gate closed and no checkbox below changed.

| Gate | What Package 10 adds | What still blocks it |
|---|---|---|
| M1 | First- and third-person toggle (D-025) | UE compile, body mesh, feel on both devices |
| M2 | Schema 2 saves, item condition, 20 reloads in one run | Widget (Q221), coordinator commands for search and crafting |
| M3 | Seeded weather, scent, distant groups, 25-infected limit | Rendered pilot, moonlight, second surface, UE infected |
| M4 | Infected attack and go down, weapon and tire repair | Shooting infected through the coordinator, melee, feel |
| M5 | Reinforced boards, powered bench, truck trip with cargo | Vehicle collision, controller driving, tire effects |
| M6 | The whole loop runs headless for an hour | A person playing it in a packaged build (K15) |

## Package 9 · 2026-12-25

The first-person slice now exists as C++: character, controller, body camera, interactables, one inventory ViewModel and disk saves around the tested core. [Linux evidence](KPI_SCORECARD.md) covers 11/11 suites in Release and sanitizer builds. **UE 5.5 compilation and runtime on the Lenovo are NOT RUN.** No gate closed and no checkbox below changed.

| Gate | What Package 9 adds | What still blocks it |
|---|---|---|
| M0 | Both libraries wired into the module | First UE build, launch and package |
| M1 | Walk, sprint, crouch, lean, freelook, comfort scale | Compile, stamina, prone, climb, 10-minute loop on both devices |
| M2 | Unified view, access checks, quick slots, saves | Widget (Q221), timed tasks, ground drops (Q224) |
| M3 | Footstep, door and shot noise reach infected in the core | Infected actors in UE |
| M4 | Magazine, firing, door breach without markers | Infected damage in both directions |
| M5 | Trunk, cab, driving, boards, generator | Collision with walls, reverse, controller drive |
| M6 | One save covers the whole loop | Schema 2 choices (Q225), packaged restart |

## Package 19 · 2026-12-25

[Linux CPU evidence](KPI_SCORECARD.md#package-19) adds a reproducible M2–M5 workload to M0 tooling. Across three 10,000-step runs with 32 active agents, integrated p99 was 4.980–8.964 µs. Each run restored 20/20 six-world snapshots in memory. Release and sanitizer builds passed 9/9 CTest each. The [CI workflow](../tools/ci/github-actions-ci.yml) awaits its first hosted run. M0 still needs Windows packaging, M3 needs a rendered scene and M6 needs a playable restart. No gate closed.

## Package 15 · 2026-12-25

[Offline and browser evidence](KPI_SCORECARD.md) covers four repeatable DataTable CSVs, the [terrain overlay and site inspector](../tools/graybox_viewer/README.md), and a Walk/Chase crossing between two of the seven acoustic classes. M0/M1 still need an editor trial. M3 needs host-driven foot contacts. M5 can compare cluster leaders and route candidates in the trial cell. No gameplay gate closed.

## Package 14 · 2026-12-25

[Offline verification](KPI_SCORECARD.md) passed 135/135 pytest, 9/9 Node and 8/8 standalone CTest cases. Two builds matched both SHA-256 hashes. The 18-file pilot uses 10,847,953 bytes. The [19-file design audit](../context/README.md) and [engineering options](../context/OPEN_QUESTIONS_ANALYSIS.md) separate working defaults from owner decisions. No gate closed.

- M1 can inspect [one million 4 m cells](../context/01-world/design.md) across seven classes. Compare the valley with the village before settling the polygon.
- M3 has 20 water nodes, 3 forage pockets and 247 exposed ridge zones for controlled tests. Verify foot contacts, weather masking and exposure with the host in a playable scene.
- M5–M6 can compare 57 shelter clusters and 55 chokepoints, including 34 vehicle candidates. Validate navigation and save continuity before using any location. M7 expansion still depends on measured cost, gameplay and rights.

## Package 11 · 2026-12-25

Hugues confirmed perspective switching for initial versions. The [browser viewer](../tools/graybox_viewer/README.md) exercises grounded Walk and Chase under M1, one power-independent inventory under M2 and illustrative lighting under M3. The inspector connects M1 geometry to M5 shelter candidates. The M6 replay lets reviewers compare a solo hour with terrain and travel distances. A recorded trace cannot close the playable-session gate.

[Linux verification](KPI_SCORECARD.md) passed 108/108 pytest cases in 8.53 s, 9/9 named Node tests, 8/8 standalone CTest suites in 0.31 s and two Chrome smoke runs. Windows packaging, independent controls, physical input tasks and gameplay gates remain open.

## Package 12 · 2026-12-25

[Offline evidence](KPI_SCORECARD.md) covers 2,148/2,148 [D-022 assignments](../context/01-world/design.md#package-12--d-022-building-kits-in-gémenos--2026-12-25) across five archetypes, 6,565 exterior opening candidates and 3,004 interior anchors. The 17-file bundle is 9,787,802 bytes. Two enrichment runs matched byte for byte. Pytest passed 78/78 and viewer logic passed in Node. Three compiler cases used synthetic raw inputs. Original archive replay, license review and UE execution remain open. No milestone closed.

## Package 8 · 2026-12-22

[Windows evidence](KPI_SCORECARD.md) covers native MSVC builds, 8/8 CTest suites, 20 disk round trips, backup recovery and 17 passing world-compiler cases with 3 raw-data skips. [Session](../core/survival_core/README.md) connects M2 inventory, M3 survival, M4 combat and M5 logistics in a headless update path. No gate closed. Next prove a packaged restart with actor, supplies, shelter and vehicle state intact. Unreal linking, controller use and full-loop playability still need evidence.

## Package 5 · 2026-12-18

The [standalone core](../core/survival_core/README.md) now connects M4 treatments and M5 cargo and refueling to M2, and vehicle noise to M3. [Linux evidence](KPI_SCORECARD.md) covers five materials, five component types, six wound zones, three vehicle types and in-memory restores. No gate closed. The playable lab still needs feedback and feel review. The vehicle loop still needs controller driving, shelter integration and a packaged restart.

## Package 4 · 2026-12-18

The [browser preview](../tools/graybox_viewer/README.md) lets reviewers inspect the proposed Gémenos bounds and building templates (M1), try the inventory at zero power (M2) and compare time and weather readouts (M3). [Linux checks](KPI_SCORECARD.md) cover the preview and standalone core separately. M0 remains in progress. First-person navigation, controller tasks, rendered simulation and Windows packaging still need evidence. The bounds remain P/R and the 120-minute default remains R.

## M0 — Studio / benchmarks
- [x] Record the [offline CPU workload](../context/15-technical/design.md) and exercise standalone regression and context checks on Linux.
- [ ] Reproduce the profile on the Legion under MSVC. Capture engine frame times, memory and restart stalls separately.
- [ ] Verify device specs, disk budget, engine versions, plugin licenses, choose engine using repeatable benchmark rather than assumption. No large download until local space measured.
- [ ] Git discipline, asset manifest/provenance, agent commands (build/test/capture), shared modules, architecture notes. Start native Unreal minimal C++ project or official sample comparison; don't integrate overlapping plugins.
- [x] [Offline world compiler spike](../tools/world_compiler/README.md) with IGN/OSM terrain, roads, footprints and measured counts, bytes and time. Polygon P/R under D-010 / D-018.
- [x] Export [four DataTable CSVs](../tools/world_compiler/README.md) offline and verify checksums, keys, joins and row counts across two processes.
- [ ] Verify tile import, independent geometry checks and distribution obligations. Montréal remains optional for portability.
- **Exit:** reproducible project opens and packages on target Windows laptop, agent can build/test and collect evidence; one tile import with deterministic manifest; engine selection recorded. KPI K01/K02/K03 baseline established. No gameplay promises.

## M1 — Camera and world test
- [ ] Toggle between first-person bodycam and third-person chase view (D-025). Core and UE code written, UE uncompiled.

- [x] Check browser perspective switching, terrain clearance and D-022 lookups against the compiled Gémenos mesh.
- [ ] In a playable cell, switch first/third person on the same character. Review stance continuity, camera comfort, terrain and wall occlusion on both inputs.
- [x] Compile the D-022 gameplay layer offline and check coverage, bounds, checksums and local transforms against the pilot polygons.
- [ ] Use the [Package 6b contract](../context/15-technical/animation-and-geodata.md#package-12--d-022-import-contract--2026-12-25) to import a trial cell. Compare ground contact, handedness, door clearance and courtyard placement with source geometry before enabling interactions.
- [ ] First-person grounded move, sprint/stamina, crouch/prone, lean, climb/vault and basic interactions in test scene (advanced traversal later).
- [ ] Adjustable camera effects and comfort options, input abstraction with keyboard/mouse and controller. Controller smoke test from day one; detailed mapping/layout decisions deferred. Native first-person template/rendering benchmark first, compare one locomotion/animation path; test comfort and world-body representation.
- [ ] 2×2 km pilot terrain graybox nested within 4×4 km regional test (optional if M0 budget permits); placeholders/road splines, one small modeled accessible building, one forest/urban edge; footprint-scaled reusable shell/interior archetype. Establish basic functional visual quality before polishing. 
- **Exit:** 10-minute navigation loop, performance baseline, no stuck states in scripted interaction tests; ≥60 FPS target after optimization, K02–K05. Large region geometry optional, not blocker.

## M2 — Inventory, tablet and persistence
- [ ] Item definitions/instances, shared nested container architecture, auto-fit, condition, weight/volume, hands/equipment, visible loot and transfer actions. 
- [ ] Mouse and controller UI, contextual container pairing, instant close, quick slots, inventory default; health/vehicle explicit shortcuts. One canonical inventory layout in all power states; optional tablet visual frame/transition; electronic apps alone may fail at zero power. Prototype tablet glow/energy display; no unnecessary HUD.
- [ ] Save/load schema, stable IDs, authoritative local command API and atomic transfers. Basic two-client smoke in development even though product is solo. 
- **Exit:** 100 transfers randomized, zero lost/duplicated items; 20 deterministic save/load repetitions; controller all core actions; K06–K09. First user usability review.

## M3 — Darkness, infection and survival
- [ ] Configurable day/night/moon and basic weather, darkness and eye adaptation, two light modes and energy, fictional sound/visibility events, AI hearing/sight and limited light response.
- [x] Compile the outdoor material grid, check every cell centre and verify deterministic regeneration from the local bundle.
- [x] Check the viewer’s ground class in both perspectives across the Le Fauge crossing and inspect ecology anchors in Orbit.
- [ ] Two surface types with differing footsteps/tracks; tracks time-limited and testable, no unbounded objects.
- [ ] One infected archetype, perception/basic group behavior, active/distant representation boundaries; hunger/thirst/wetness/fatigue and solo sleep skip. 
- **Exit:** predictable scripted stealth and sound/lighting scenarios; 25 active infected target on test scene, simple difficulty/time presets, K10–K12. Fairness and accessibility checked.

## M4 — Combat / materials lab
- [ ] Original responsive first-person game combat and melee; functional equipment; abstract material classifications and damage state, selected windows/doors, simple persistent barricade.
- [ ] No explicit real-world ballistic engineering. Caliber names are familiar, values are fictional tuning (Package 16); audio/visual feedback via fictional design, no hit/kill HUD.
- **Exit:** consistent scripted game-material behavior; damaged state persists after restart; user judges feel and readability. K09/K13. Full building destruction deferred.

## M5 — Vehicle / base logistics
- [ ] Review a kit in the playable cell and bind its [openings](../context/09-construction/design.md#package-12--shelter-candidates--2026-12-25) to the shelter core. Test fortification, damage and restart with stable IDs and unchanged loot depletion state.
- [ ] One driveable automatic vehicle and one bicycle archetype, basic cargo zones, abstract fuel/charge transfers, noise/light events, visible selected cargo, persistence.
- [ ] Shelter and basic building occupation, one barricade/storage type, simple placement and support rules, basic power network/charging. 
- **Exit:** repeatable loop collect → store → drive → unload → fortify → save/load; conservation of item IDs and fuel quantities, two-client smoke if practical; K08/K09/K14. Trailers, towing, boats, RVs, elaborate power/plumbing and destruction come later.

## M6 — Solo vertical slice
- [x] Review a recorded hour with a terrain path, scrubber and physiology/inventory readouts in the browser.
- [ ] Small polished neighborhood + paths/woods, 10–20 accessible buildings as ambition (gated by data), 50–100 item definitions, 2 vehicle types; seed/world manifest; 1–2 human NPC encounter prototypes and wildlife if they improve loop.
- [ ] 30–60 minute playable session, encounter variety, shelter and survival, save slots as needed. User playtest, bug backlog and re-test.
- **Exit:** core loop independently playable, stable packaged build; K01–K15 run and recorded. Position the next milestone on proven performance, not acreage target. No main story obligation.

## M7 — Scale production
- [ ] Expand graybox to 16×16 km (conditional), then regional envelope when measured. Prioritize modular, original building archetypes and slowly improve accessibility/interiors, procedural assets, biodiversity, biome-dependent tracks, weather, regional populations, greater vehicle/utility/building systems, optional storyline/factions/companions/traders.
- [ ] Asset factory/world compiler only as needed; pilot tile cost model before bigger import. Record packaged size, density and performance with consistent metrics. 
- **Exit each tranche:** measured incremental content, playable density, stable cross-tile persistence, licensing, no regressions. Targets conditional; no requirement to finish entire 1,000+ km².

## M8 — Private co-op
- [ ] Convert eligible solo save to co-op with explicit migration/version and distinct world rules; authoritative transitions, join/leave/reconnect, synchronized actions, dedicated/listen options as appropriate. Voice/permissions optional after core reliability.
- **Exit:** 2–4-player sessions, fault/restart tests, zero duplication in concurrency suite, network latency test, save conversion, K16/K17. Preserve solo compatibility.

## M9 — Public multiplayer
- [ ] Evaluate 10→25→60+ player test progression before promising capacity. Public server rule profiles, PvP, no human NPCs, persistent world, permissions, proximity voice/radios, moderation and exploit controls; audit offline character/base policy and fairness. 
- **Exit:** each load step has measurable server tick/latency/CPU/RAM and data integrity, security and operations gates. No public release date or commercial promise.

## Review process
Every milestone can be split, reordered or reduced after a gate. Record test evidence in KPI_SCORECARD and CHANGELOG; owner decides major design, budget and setting changes. No feature marked Done on description alone. Record one next task, one blocker, one evidence item after every technical run.

## Quality evolution (owner refinement)
M1 graybox → M6 coherent practical survival-game environmental quality → M7 selective higher-fidelity areas through interchangeable meshes/materials, vegetation, lighting, animations and sound. Keep architectural ID, interaction geometry, gameplay metadata and visual presentation separable; never gate the first playable version on uniform photorealism. Import shared building archetypes and seed variants rather than hand-modeling every property.
