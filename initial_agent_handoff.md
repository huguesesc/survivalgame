# Initial agent handoff — 2026-12-17

## Mission
Continue as senior game-development lead for Hugues's original first-person post-collapse survival sandbox. Repository: huguesesc/survivalgame, branch main. This document transfers the initial design/research phase into implementation; it is not evidence of a working game. Previous verified design commit: 4f83e9f9685438c753e8e1fde0cc08280a20f8b9. Inspect current HEAD before acting.

## Read first
- [Context index](context/README.md): 220 original design questions plus Q221, organized by topic.
- [Vision](context/00-foundation/vision.md), [decision register](context/DECISION_REGISTER.md), [change log](context/CHANGELOG.md).
- [Roadmap](roadmap/ROADMAP.md), [next work packages](roadmap/NEXT.md), KPI scorecard (locate in roadmap).
- [Technical registry](context/15-technical/research.md), [animation and geodata research](context/15-technical/animation-and-geodata.md), [geodata feasibility](context/01-world/geodata-feasibility.md).
Read actual files rather than relying solely on this summary. C=confirmed, P=provisional, D=deferred, O=open, R=assistant recommendation. Do not silently turn recommendations into owner decisions.

## Product direction
DayZ-inspired persistent exploration and logistics, Bodycam-inspired grounded first-person presentation, eventual Red Dead 2-inspired environmental richness in selected areas. Original assets and systems, not clones. Single-player first, future private co-op and public multiplayer; preserve authority boundaries, stable IDs, versioned saves and atomic item transfers from day one. Human NPCs in solo; public multiplayer direction excludes human NPCs. Realism should create meaningful decisions rather than tedious chores.

- Minimal HUD; one canonical inventory interface regardless of tablet availability or battery. Tablet framing/animation optional, electronic apps may require power, core inventory never does. Exact UI appearance deferred. Nested storage, weight/volume, quick access, contextual nearby containers and vehicle cargo. No duplicate inventory implementation.
- Controller inclusion is fundamental; semantic input actions and basic controller smoke tests early. Final mappings, wheels, platform-specific layouts and aim assist later.
- Darkness, light, noise, weather, tracks, infected perception and persistent environmental changes matter. Toggleable flashlight, hiding in dark areas, meaningful energy constraints. Adjustable camera comfort.
- Vehicles including quiet bicycles, cargo and fuel/energy logistics; shelter occupation and barricades. Fictional combat, selected destructible components and abstract material interactions; no arcade hit/kill markers. Full destruction and broad simulation deferred.
- Collapse at least one year prior, mostly intact infrastructure, contrast beauty and fear, environmental storytelling. No need to finalize story now.

## World and asset strategy
Gémenos–Saint-Pons–Sainte-Baume is approved as first geographic pilot, not final whole-world setting. Exact polygon open. Proposed nested 2x2 km playable pilot and 4x4 km graybox; Marseille/Aix/Cassis expansion conditional. Montréal is a serious alternative with municipal textured LOD2 CityGML (CC BY 4.0) and terrain data; test a tiny comparable cell after the common pipeline works. No full-city downloads yet. Use licensed IGN terrain/topography and OSM complementary features; preserve CRS, source IDs, provenance, attribution and license separation. No proprietary imagery scraping or reconstruction of private interiors.

Generate reusable footprint-scaled building families (houses, apartments, shops, warehouses, rural outbuildings) with seeded variation, original modular interiors, sensible room connectivity, doors, stairs, collision and navigation. Repetition acceptable. Separate visual meshes/materials from gameplay geometry and persistent identities so quality can improve without breaking saves. Initial practical DayZ-class ambition, later selective high fidelity; no AAA-scale promise.

## Technical candidates, not locked dependencies
Unreal-first candidate, validate exact installed version, build/package and performance before commitment. Native first-person template (including Survival Horror), native first-person rendering, compare Epic Game Animation Sample vs ALS Refactored; choose one locomotion path. Lyra is architecture reference, not automatic foundation. Blender/MPFB for human variants, shared skeleton, Quaternius/CMU motion data, FreeMoCap later. QGIS/GDAL/Python and OSM2World for geographic extraction/geometry; Arnis (Rust) and osm2city as architectural references; BlenderGIS, CityGML tools and Up3date for import experiments. Native World Partition/PCG, Chaos, AI Perception/StateTree as appropriate. See research registry for links and alternatives. Public code/free assets are not automatically compatible; audit code AND asset terms, pin versions, preserve notices; Epic samples have separate terms.

Target known laptop: Windows, RTX 5070 Laptop GPU 8 GB VRAM, 32 GB RAM. CPU/free SSD/installed engine unknown. Avoid concurrent local inference during benchmarks. Raw geodata and large archives outside Git, active project/cache on SSD, source/scripts/manifests/small fixtures in Git. Verify disk budget before installing or downloading large assets.

## Current status and first implementation run
Documentation baseline v0.2 is complete and verified at previous commit. No engine installation, compiled game, downloaded geographic tiles, tested plugins, measured FPS or validated asset pipeline established in this phase. Do not claim otherwise.

1. M0/GEO-01: choose candidate bounded Gémenos extent (mark proposed), verify sources/licenses and available coverage, build a reproducible extraction/terrain/footprint/road pipeline with small fixture and manifest. Record counts, bytes, transforms, missing attributes and tests. Prefer a real small tile only if access and storage permit. Montréal portability spike later.
2. M0/DEV-01: inspect hardware/toolchain and repo, establish minimal engine project or reproducible local setup instructions if environment cannot run Unreal. Pin versions, define build/test/capture commands, asset provenance, Git exclusions, compare native template and locomotion candidates. Produce actual compile/package evidence only if executed.
3. M1/M2/UX-01: defer detailed inventory design until appropriate; prototype one consistent inventory view and semantic controller actions. Test representative transfers, save/load and controller usability.
Keep at most three active packages; prioritize a small working end-to-end result over broad scaffolding. Roadmap M0–M9: setup, camera/world, inventory/persistence, stealth/survival/infected, combat/materials, vehicles/base, integrated solo slice, world scaling, private co-op, public multiplayer. Gate expansion on measured evidence.

## Operating protocol for the next assistant
Act proactively as senior developer, not merely an idea generator. Inspect current repo and existing work, avoid destructive changes, implement coherent increments, run available tests, review failures, document limitations, commit/push and verify remote state. Use agents for independent research/testing where useful; one writer per conflicting editor/project state. Maintain context decision register, changelog, roadmap/NEXT and KPI scorecard as work progresses. Report commit, changed files, actual tests/results, blockers and next action. Do not fabricate screenshots, builds, performance, background work or tool access. Ask owner only for consequential unresolved decisions or required access; use reversible defaults for ordinary implementation. No arbitrary release dates, budget commitments, final setting, monetization, exact engine version or large downloads without validation.

Open decisions: exact pilot polygon, final geography, inventory visual presentation, tablet details, day-cycle cadence (120 minutes proposed only), weight tuning, detailed controls, story, multiplayer rules and scalability. Owner can revise any provisional decision. Continue from M0 rather than restarting the design interview.
