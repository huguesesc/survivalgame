# Survival Game — design and development workspace

Original first-person survival sandbox. Single-player first, co-op and public multiplayer designed for later. This repository is the durable source of truth for the project, not a finished game.

## Start here
- [Initial implementation handoff](initial_agent_handoff.md)
- [Animation and geodata research](context/15-technical/animation-and-geodata.md)
- [Context index and editing rules](context/README.md)
- [Design vision](context/00-foundation/vision.md)
- [Roadmap and gates](roadmap/ROADMAP.md)
- [KPI scorecard](roadmap/KPI_SCORECARD.md)
- [Decision and question register](context/DECISION_REGISTER.md)
- [Next steps](roadmap/NEXT.md)
- [Geographic feasibility](context/01-world/geodata-feasibility.md)
- [Technical research](context/15-technical/research.md)
- [Change log](context/CHANGELOG.md)

Read the context before implementation. Update topic files and the decision register when Hugues clarifies a feature; use stable IDs and retain superseded decisions. An assistant proposal does not become an approved design without confirmation. Implement against milestone acceptance criteria and record evidence, not merely code.

## Development workspace · 2026-12-18

Run `python3 tools/graybox_viewer/serve.py` from the repository root to open the [Package 4 graybox viewer](tools/graybox_viewer/README.md) on `127.0.0.1`. Explore the proposed Gémenos pilot, inspect buildings, compare time and weather, and try the inventory at zero power. This lightweight browser preview uses WebGL and jsDelivr. Windows/RTX and UE5 benchmarks remain pending.

Package 5 extends the **proposed C++20 core** from Package 3. Linux tests exercise fictional impacts, localized wounds, persistent component damage and three vehicle profiles. Medical supplies, fuel and cargo use the same M2 inventory. Vehicle noise reaches infected through M3. The browser preview remains separate. See the [build instructions](core/survival_core/README.md) and [measured evidence](roadmap/KPI_SCORECARD.md). The UE5.5 scaffold remains uncompiled and D-017 remains R. The Windows package, playable scene and FPS baseline are pending.

| Location | Purpose |
|---|---|
| [core/survival_core/](core/survival_core/README.md) | Standalone M1–M5 experiments with D-002 authority separation, detached inventory snapshots and versioned saves. D-019 day length remains R |
| [GEO-01 compiler](tools/world_compiler/README.md) and [map](data/gemenos_pilot/map.png) | Package 2 offline terrain, OSM layers, D-022 assignments and 3D preview. Proposed extent P/R |
| [unreal/](unreal/README.md) | C++ runtime module, game and editor targets, configuration and Windows build/package instructions |
| [scripts/verify_toolchain.ps1](scripts/verify_toolchain.ps1) | Read-only Legion hardware and toolchain inventory |
| [scripts/setup_windows_legion.ps1](scripts/setup_windows_legion.ps1) | Generate Visual Studio files via an existing UE 5.5 installation and print manual commands |
| [ASSET_PROVENANCE.md](ASSET_PROVENANCE.md) and [LICENSE_AUDIT.md](LICENSE_AUDIT.md) | Acquisition records, planned sources, K19 release checks and runtime/offline boundaries |
| [context/](context/README.md) and [roadmap/](roadmap/ROADMAP.md) | Living design records, milestone gates and evidence |

Keep large downloads, raw geographic data, caches and generated artifacts out of Git. Only small reviewed binaries belong in source control. No Git LFS setup is required.
