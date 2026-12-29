# SurvivalGame · DEV-01 on Windows

**Uncompiled UE 5.5 scaffold.** Linux has not run UnrealBuildTool (UBT), UnrealHeaderTool (UHT), the UE5 Editor or packaging. The 5.5 association is a reproducible trial for Hugues's Legion Pro 5 (RTX 5070 Laptop GPU, 8 GB VRAM, 32 GB RAM). Engine selection remains open under D-017. Project maps, input-mapping assets and third-party plugins are not installed yet. Package 9 adds the uncompiled first-person C++ slice and Package 10 a first/third-person toggle (D-025). Package 16 adds an uncompiled weapon and threat view.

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

Under D-002 and D-003 both input devices send semantic commands to one `SliceCoordinator` from `core/survival_core`. UI reads detached projections. `core/survival_persistence` owns the save file. [Class roles and frame order](../context/15-technical/design.md) · [bindings](../context/03-controls/design.md).

## Package 9 · First-person slice (uncompiled)

UHT, UBT, MSVC linking, the Editor and play are **NOT RUN**. The Linux contract test reads these sources as text and cannot confirm UE API use.

1. Build both core libraries from the repository root. Rebuild them after any core change.

   ```powershell
   cmake -S core/survival_core -B build/core-win64 -G "Visual Studio 17 2022" -A x64 -DBUILD_TESTING=OFF
   cmake --build build/core-win64 --config Release --parallel
   ```

   The module links `survival_core.lib` and `survival_persistence.lib` from `build\core-win64\Release`. Keep `BUILD_PERSISTENCE` on.
2. Build the Editor target with the command above. `ASurvivalGameMode` is the default game mode. It spawns the character with placeholder cubes and trial bindings, so no input assets are needed.
3. `/Engine/Maps/Entry` has no floor. Make a small level with a floor and a Player Start before testing movement.
4. Place interactable actors and give each a unique `StableId` of 1000 or more. Put a shelter power actor first, then use its ID as `ShelterId` on barricades, workbenches and shared storage. Set a door's `BlockingBarricadeId` to the barricade in front of it. Stock keys are listed in `starter_seed`.
5. Read `LogSurvival`. A duplicate ID or broken link stops session setup and logs the reason.

Still missing for a full trial: an inventory and prompt widget (bind `OnChanged`, `OnInventoryVisibilityChanged` and `OnPromptChanged`), a flashlight, meshes, infected actors and a load menu (`LoadSnapshot` is callable from Blueprint). Saves go to `Saved/SaveGames/slice.json`.

### First Windows checks

| Check | Expected |
|---|---|
| Sprint, crouch, lean, freelook on both devices | Same behaviour. No trapped holds after closing the inventory |
| Controller X, R3 and A, tap and hold | Two separate actions |
| P or hold A | View switches. The placeholder body appears in chase view only |
| Chase view with your back to a wall, then in the truck | Camera moves in at once, eases out, never shows the inside of a wall |
| Chase view, aim past a corner you stand behind | The shot hits the corner |
| Mouse up and stick up | View goes up |
| Fire at a door and at empty air | No on-screen difference |
| Reload, then fire at once | The shot is refused until `Weapon().Step` returns to None |
| Inventory at 100%, then after `SetTabletPower(0)` | Same panels and actions, empty telemetry |
| Save, quit, restart, load | Position, items, boards and vehicle restored |

## Package 16 · Combat view (uncompiled)

`ASurvivalCharacter` now owns a `USurvivalCombatComponent`. Get it with `GetCombat()`. It only reads the session.

| Function | Use it for |
|---|---|
| `Weapon()` | Rounds, jam, handling step and progress, sights, recoil, suppressor and light meshes |
| `Threats(RadiusMetres)` | One row per infected or hostile, with a stable ID, position, yaw and tactic for an animation Blueprint |
| `Suppression()` | Low-pass cutoff and vignette while under fire. Tremor already reaches the bodycam |

None of them says whether a shot landed. Do not add that (D-008). The character also reports its aim heading, so rounds that pass a hostile suppress it. Hostiles, cover and walls come from `SliceSeed::tactics`, which the subsystem does not fill yet.

## Package 17 · integration checks still to run on Lenovo

Follow the [import instructions](../tools/ue_importer/README.md) after building the Editor. Use a new level for the pilot. Keep DataTable assets and test maps local. Verify the four row structs, signed coordinates, pipe lists, empty road-cut waterway, flags and template metadata after reloading the Editor. Check core versus surround marker counts and the manual heightmap step before judging alignment.

For the movement smoke test, add actor tags `surface=interior_wood` and `surface=gravel_trail` to two floor actors. Observe the subsystem's `OnSoundReady` cue keys and gains. No audio assets are included. Repeat the camera and inventory tests above in both views, including the spring-arm sweep against a wall and vehicle. These checks remain open.

The [co-op methods](Source/SurvivalGame/Public/SurvivalSimulationSubsystem.h) are C++ integration points for a future authenticated transport. A client world owns a filtered replica only. A server trial has a separate save slot. No RPC, simulated guest body or migration from solo is supplied. Do not treat multi-window PIE as evidence of co-op play.
