# Technical research registry

Earlier repository discovery and recommendations are candidates, not compiled/verified dependencies. Prefer native engine functionality, small integrations, pin revisions, audit licenses and all bundled assets, and benchmark on Hugues's Windows RTX 5070 laptop GPU (8 GB VRAM), 32 GB RAM. The [Package 8 Windows run](../../roadmap/KPI_SCORECARD.md) recorded a Ryzen 9 8940HX. Verify available SSD space before engine work. Keep input/gameplay core independent of engine UI; avoid speculative rewrites.

## Candidate stack / evaluation
| Component | Candidate | Gate |
|---|---|---|
| Engine | [UE 5.5 scaffold](../../unreal/SurvivalGame.uproject) for the Windows trial, D-017 remains R | M0 install/compile/test and editor control benchmark. |
| Multiplayer architecture | Epic Lyra sample: https://dev.epicgames.com/documentation/unreal-engine/lyra-sample-game-in-unreal-engine | Compare architecture vs lightweight custom project; licensed under Epic terms, not OSI open source. |
| Locomotion | https://github.com/Sixze/ALS-Refactored and Epic Game Animation Sample | Choose one path after full-body camera/controller test. |
| Gameplay reference | https://github.com/tomlooman/ActionRoguelike ; https://github.com/tomlooman/EpicSurvivalGame | Study architecture, verify branch/license before copying. |
| Inventory | https://github.com/alessandrobelli/InventoryPluginUE5 ; https://github.com/peroksai2-arch/Stockpile | Test transactions, nested storage, controller; custom core if candidate cannot handle. |
| Persistence | https://github.com/sinbad/SPUD ; SQLite | Audit persistence boundaries, atomicity and serialization. |
| Infected | Unreal AI Perception, StateTree, Mass; https://github.com/Megafunk/MassSample | Simple actors first; mass/aggregate LOD after benchmark. |
| Map | Unreal World Partition, PCG, QGIS/GDAL, https://github.com/tordanik/OSM2World ; https://github.com/CesiumGS/cesium-unreal | Offline data-driven compiler rather than mandatory online service. |
| Terrain experiments | https://github.com/TheJanusStream/symbios-ground ; https://github.com/TheJanusStream/symbios-ground-lab | Interesting Rust candidate, not required. |
| Asset pipeline | Blender Python/background; https://github.com/princeton-vl/infinigen ; https://github.com/donmccurdy/glTF-Transform ; https://github.com/KhronosGroup/glTF-Validator ; https://github.com/zeux/meshoptimizer | Check Windows compatibility and game-ready optimization. |
| Procedural interiors | https://github.com/allenai/procthor ; https://github.com/ranjian0/building_tools | Design references; check licenses, adapt original output. |
| Assets | https://polyhaven.com/ ; https://ambientcg.com/ ; https://kenney.nl/assets ; Fab | Per-asset attribution, permitted formats and provenance. |
| Agent control | Official Unreal MCP if supported; https://github.com/ahujasid/mcp-for-blender ; Python CLI, PowerShell, Git | Verify exact installed capability; local-only trusted tools, one editor writer. |
| Testing | Unreal automation/Gauntlet, screenshot and performance capture | Headless when possible, packaged tests for FPS, no GPU model contention. |
| Vehicles and destruction | Unreal Chaos Vehicles and Geometry Collections | Prototype basic car and selected destructible components; do not assume modular networking maturity. |
| Alternative engine | https://github.com/godotengine/godot ; https://github.com/zees-games/game-zombie-zone ; https://github.com/TokisanGames/Terrain3D | Only if Unreal benchmark fails or standalone test has clear value; do not develop same game twice. |
| Other game references | https://github.com/CleverRaven/Cataclysm-DDA ; https://gitlab.com/veloren/veloren ; https://github.com/HasangerGames/suroi | Study high-level independently implemented ideas, no copying incompatible code/assets. |

## License policy
Public source is not automatically reusable; GPL/AGPL/CC BY-SA and engine EULA compatibility need separate review. Preserve notices, record exact commit and asset source/license and distinguish official sample license from permissive open source. The 2026-12-17 research baseline predates the [standalone core](../../core/survival_core/README.md), offline GEO-01 build and browser tests. No candidate plugin is required by those experiments. Any prior dates/version claims must be checked before installation. Read applicable toolchain/asset terms and IGN/OSM licenses.

## 2026-12-17 focused follow-up
See [animation, character and real-world map production](animation-and-geodata.md). Strongest new leads: native Unreal first-person renderer + official template; MPFB and free animation datasets; Rust Arnis as world-compiler reference; OSM2World for geometry export; Montréal city-published textured models and CityGML tooling. Individual asset and source code licenses differ. The tiny TrueFirstPersonPerspectivePlugin uses GPL-3.0 and ships no animations: reference only, not a dependency.
