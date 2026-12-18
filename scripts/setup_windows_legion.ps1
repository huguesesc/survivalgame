#requires -Version 5.1
[CmdletBinding(SupportsShouldProcess)]
param([string] $EngineRoot)

$ErrorActionPreference = 'Stop'
$repo = Split-Path -Parent $PSScriptRoot
$project = Join-Path $repo 'unreal\SurvivalGame.uproject'
$descriptor = Get-Content -LiteralPath $project -Raw | ConvertFrom-Json
if ($descriptor.EngineAssociation -ne '5.5') { throw 'Expected the M0 UE 5.5 project. Review setup before upgrading.' }

$check = & "$PSScriptRoot\verify_toolchain.ps1" -EngineRoot $EngineRoot -PassThru
if ($check.Engines.Count -ne 1) {
    throw 'Select one complete UE 5.5 installation with -EngineRoot. No engine was installed or changed.'
}
if (-not ($check.VisualCpp -and $check.SdkHeaders)) {
    throw 'Check the VS 2022 C++ workload, MSVC x64 tools and Windows SDK listed above.'
}

$engine = $check.Engines[0]
$ubt = "$engine\Engine\Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe"
if ($PSCmdlet.ShouldProcess($project, "Generate VS 2022 project files via $ubt")) {
    & $ubt -ProjectFiles "-Project=$project" -Game -Engine -2022
    if ($LASTEXITCODE -ne 0) { throw "UnrealBuildTool exited with code $LASTEXITCODE." }
    $solution = Join-Path $repo 'unreal\SurvivalGame.sln'
    if (-not (Test-Path -LiteralPath $solution -PathType Leaf)) { throw "Expected solution missing: $solution" }
    Write-Host "Solution: $solution"
}

# Print literal PowerShell commands. Only project generation runs above.
$quotedRoot = $engine.Replace("'", "''")
$quotedProject = $project.Replace("'", "''")
$archive = (Join-Path $repo 'artifacts\Win64').Replace("'", "''")
Write-Host @"
Run manually, one command at a time. Stop on failure and close the editor before packaging.
& '$quotedRoot\Engine\Build\BatchFiles\Build.bat' SurvivalGameEditor Win64 Development '-Project=$quotedProject' -WaitMutex
& '$quotedRoot\Engine\Binaries\Win64\UnrealEditor.exe' '$quotedProject' -log
& '$quotedRoot\Engine\Build\BatchFiles\RunUAT.bat' BuildCookRun '-project=$quotedProject' -noP4 -platform=Win64 -clientconfig=Development -build -cook -map=/Engine/Maps/Entry -stage -pak -archive '-archivedirectory=$archive'
"@
