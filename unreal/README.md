# SurvivalGame · DEV-01 on Windows

**Uncompiled UE 5.5 scaffold.** Linux has not run UnrealBuildTool (UBT), UnrealHeaderTool (UHT), the UE5 Editor or packaging. The 5.5 association is a reproducible trial for Hugues's Legion Pro 5 (RTX 5070 Laptop GPU, 8 GB VRAM, 32 GB RAM). Engine selection remains open under D-017. Project maps, input-mapping assets and third-party plugins are not installed yet; Package 6a adds uncompiled C++ bridge classes to `core/survival_core`.

## Inventory and project generation

1. Use a short local SSD checkout path, for example `C:\src\survivalgame`. Close the Editor and Visual Studio. Start ordinary **64-bit PowerShell 5.1 or later** in the repository root.
2. Run the read-only inventory. Record drive free space for both the project and engine, CPU, GPU, dedicated VRAM, driver and tool paths. Check unknown disk types in Windows and VRAM in Task Manager. The [disk estimate](../context/01-world/geodata-feasibility.md) is provisional. Get approval before downloading software or data.

   ```powershell
   .\scripts\verify_toolchain.ps1
   ```

3. Use an existing Windows UE 5.5.x installation with Win64 support and VS 2022. [Epic's 5.5 setup guide](https://dev.epicgames.com/documentation/en-us/unreal-engine/setting-up-visual-studio-development-environment-for-cplusplus-projects-in-unreal-engine?application_version=5.5) lists VS 17.8+ and recommends 17.10. Check Game development with C++, MSVC v143 x64/x86 and a compatible Windows 10/11 SDK. The helper also recognizes Desktop development with C++ plus x64 tools. SDK header detection alone cannot prove compatibility. Git, Python and CMake are inventoried independently.
4. Set `$ue` to the trusted install directory containing `Engine`. Preview first, then generate. Both scripts accept an explicit root for custom installs. Without one, setup looks for a single matching 5.5 installation in the default Epic Games folder, machine registry and Launcher inventory. Stop if versions disagree. Do not convert the project in place.

   ```powershell
   $ue = 'C:\Program Files\Epic Games\UE_5.5'
   .\scripts\setup_windows_legion.ps1 -EngineRoot $ue -WhatIf
   .\scripts\setup_windows_legion.ps1 -EngineRoot $ue
   ```

   Setup checks prerequisites and invokes UBT only for generated IDE files. It can refresh the solution and intermediate files. It does not install software, change execution policy, build or package. If script execution is restricted, use the direct commands below in a trusted checkout. The equivalent generation command is also useful for troubleshooting.

   ```powershell
   $project = (Resolve-Path '.\unreal\SurvivalGame.uproject').Path
   & "$ue\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe" -ProjectFiles "-Project=$project" -Game -Engine -2022
   ```

## Build, open and package

Use the commands printed by setup or the following from the same repository root with `$ue` set. Run each step separately. Check `$LASTEXITCODE` immediately after each console build and stop on failure.

```powershell
$project = (Resolve-Path '.\unreal\SurvivalGame.uproject').Path
$archive = Join-Path $PWD 'artifacts\Win64'
& "$ue\Engine\Build\BatchFiles\Build.bat" SurvivalGameEditor Win64 Development "-Project=$project" -WaitMutex
```

Alternatively open `unreal\SurvivalGame.sln` in VS 2022, select **Development Editor** and **Win64**, then build the **SurvivalGame** project. After a successful build, open `unreal\SurvivalGame.uproject` with the matching Editor or run the explicit command.

```powershell
& "$ue\Engine\Binaries\Win64\UnrealEditor.exe" $project -log
```

Check module loading and the Output Log for errors. The configured smoke map is the engine's empty `/Engine/Maps/Entry`. Confirm it resolves on this install. A blank world is expected. Close the Editor before [BuildCookRun](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-operations-cooking-packaging-deploying-and-running-projects-in-unreal-engine). Use a fresh archive path for repeat trials.

```powershell
& "$ue\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$project" -noP4 -platform=Win64 -clientconfig=Development -build -cook -map=/Engine/Maps/Entry -stage -pak -archive "-archivedirectory=$archive"
```

After exit 0, launch the archived executable and confirm the log shows the intended map and no fatal errors. A successful cook alone cannot establish K01.

```powershell
& "$archive\Windows\SurvivalGame.exe" -log -windowed -ResX=1920 -ResY=1080
```

Keep console output, `unreal/Saved/Logs/` and packaged logs locally. Record the revision, UE patch, VS/MSVC and SDK versions, hardware, driver, command, exit codes, launch result, log locations and reviewer in the [scorecard](../roadmap/KPI_SCORECARD.md). Record DX12, scalability, actual internal resolution, upscaling, power mode and RAM/VRAM before performance comparisons. An empty map cannot establish representative FPS. World Partition streaming and Lumen/Nanite profiles need a real pilot level.

## Integration boundary

The runtime module registers a game instance subsystem with empty lifecycle hooks. Under D-002 and D-003 both input schemes will send semantic commands through this adapter. The planned `core/survival_core/` C++20 library will validate and simulate locally for solo play. UI reads snapshots and events. A separate persistence adapter will serialize versioned state and stable IDs. No library, save format or network transport is linked yet.

## Package 6a · C++20 `survival_core` bridge (uncompiled on Linux)

`SurvivalGame.Build.cs` now links `core/survival_core` (C++20, exceptions enabled for `json.hpp`, `EnhancedInput` dependency) and adds four bridge classes delegating authoritative state to `survival_core` under D-002:

- `USurvivalCoreSubsystem` — single-writer `UGameInstanceSubsystem` owning `InventoryWorld`, `Simulation`, `CombatWorld`, `VehicleWorld`, and `InputRouter`, with save/restore hooks.
- `UInventoryViewModel` — UI-facing projection of detached read-only `InventoryViewSnapshot` (one physical inventory view regardless of tablet power per D-021).
- `ASurvivalCharacterBase` — character base forwarding semantic Enhanced Input events to `USurvivalCoreSubsystem` / `InputRouter` and querying the soft movement multiplier.
- `USurvivalInputConfig` — `UDataAsset` for semantic `UInputAction` references without hardcoding physical button layouts (D-024).

**Before running `Build.bat` on Windows (VS 2022 x64, release CRT):** build `build\core-win64\Release\survival_core.lib` from the repository root:

```powershell
cmake -S core/survival_core -B build/core-win64 -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=OFF
cmake --build build/core-win64 --config Release
```

All `unreal/` C++ remains **uncompiled on Linux** (UBT/UHT/MSVC linking have not run here).
