#requires -Version 5.1
[CmdletBinding()]
param(
    [string] $EngineRoot,
    [switch] $PassThru
)

$ErrorActionPreference = 'Stop'
if ($env:OS -ne 'Windows_NT' -or -not [Environment]::Is64BitProcess) {
    throw 'Run this inventory in 64-bit PowerShell on Windows.'
}

function Show-Check([string] $Label, [string] $Detail) {
    Write-Host ('{0,-20} {1}' -f $Label, $Detail)
}

Write-Host 'DEV-01 | read-only inventory'
Show-Check 'Workspace' (Split-Path -Parent $PSScriptRoot)
try {
    Show-Check 'CPU' (Get-CimInstance Win32_Processor | Select-Object -First 1).Name
    Show-Check 'RAM' ('{0:N1} GiB' -f ((Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory / 1GB))
} catch {
    Write-Warning "CPU/RAM inventory unavailable: $_"
}

# Report free space even if RAID, Storage Spaces or permissions hide the medium.
try {
    $physical = @()
    try { $physical = @(Get-PhysicalDisk -ErrorAction SilentlyContinue) }
    catch { Write-Verbose "No physical disk inventory: $_" }
    foreach ($volume in Get-CimInstance Win32_LogicalDisk -Filter 'DriveType=3') {
        $medium = 'media unknown'
        try {
            $disk = Get-Partition -DriveLetter $volume.DeviceID[0] | Get-Disk
            $match = @($physical | Where-Object { $disk.UniqueId -and $_.UniqueId -eq $disk.UniqueId })
            if ($match.Count -eq 1) { $medium = $match[0].MediaType }
        } catch { Write-Verbose "No physical disk mapping: $_" }
        Show-Check "Disk $($volume.DeviceID) $medium" ('{0:N1} GiB free / {1:N1} GiB' -f ($volume.FreeSpace / 1GB), ($volume.Size / 1GB))
    }
} catch {
    Write-Warning "Disk inventory incomplete: $_"
}

try {
    foreach ($gpu in Get-CimInstance Win32_VideoController) {
        Show-Check 'GPU / driver' "$($gpu.Name) / $($gpu.DriverVersion)"
    }
} catch { Write-Warning "GPU inventory unavailable: $_" }

# Win32_VideoController.AdapterRAM is 32-bit and cannot represent 8 GiB.
$smi = @("$env:SystemRoot\System32\nvidia-smi.exe", "$env:ProgramFiles\NVIDIA Corporation\NVSMI\nvidia-smi.exe") |
    Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
$vram = 'unknown (check dedicated GPU memory in Task Manager)'
if ($smi) {
    $gpuInfo = & $smi '--query-gpu=name,memory.total' '--format=csv,noheader'
    if ($LASTEXITCODE -eq 0 -and $gpuInfo) { $vram = $gpuInfo -join ' / ' }
}
Show-Check 'NVIDIA VRAM' $vram

foreach ($tool in 'git.exe', 'python.exe', 'cmake.exe') {
    $app = Get-Command $tool -CommandType Application -ErrorAction SilentlyContinue |
        Where-Object { $_.Source -notlike '*\Microsoft\WindowsApps\*' } | Select-Object -First 1
    if ($app) {
        Show-Check $tool "$($app.Source) $($app.FileVersionInfo.ProductVersion)"
    } else {
        Show-Check $tool 'not found on PATH (Store aliases excluded)'
    }
}

$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsReady = $false
if (Test-Path -LiteralPath $vswhere -PathType Leaf) {
    $vsArgs = @('-products', '*', '-version', '[17.0,18.0)', '-property', 'installationPath')
    $instances = @(& $vswhere @vsArgs)
    Show-Check 'VS 2022' $(if ($instances) { $instances -join ', ' } else { 'not detected' })
    foreach ($workload in 'NativeGame', 'NativeDesktop') {
        $cppArgs = @('-products', '*', '-version', '[17.8,18.0)', '-requires',
                     "Microsoft.VisualStudio.Workload.$workload", 'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
                     '-property', 'installationPath')
        $paths = @(& $vswhere @cppArgs)
        if ($LASTEXITCODE -eq 0 -and $paths) {
            Show-Check "$workload + MSVC" ($paths -join ', ')
            $vsReady = $true
        }
    }
} else { Show-Check 'VS 2022' 'vswhere missing, installation unknown' }
if (-not $vsReady) { Show-Check 'C++ workload' 'VS 2022 17.8+ with x64 C++ tools and Game or Desktop C++ workload not detected' }

$sdk = Get-ItemPropertyValue 'HKLM:\SOFTWARE\Microsoft\Windows Kits\Installed Roots' KitsRoot10 -ErrorAction SilentlyContinue
$sdks = @(if ($sdk) {
    Get-ChildItem -LiteralPath (Join-Path $sdk 'Include') -Directory -ErrorAction SilentlyContinue |
        Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName 'um\Windows.h') } |
        Select-Object -ExpandProperty Name
})
Show-Check 'Windows SDK headers' $(if ($sdks) { $sdks -join ', ' } else { 'not detected' })

function Find-EngineRoots {
    if ($EngineRoot) {
        (Resolve-Path -LiteralPath $EngineRoot).Path
        return
    }
    Get-ChildItem -LiteralPath "$env:ProgramFiles\Epic Games" -Filter 'UE_5.*' -Directory -ErrorAction SilentlyContinue |
        Select-Object -ExpandProperty FullName
    Get-ChildItem 'HKLM:\SOFTWARE\EpicGames\Unreal Engine' -ErrorAction SilentlyContinue |
        Where-Object { $_.PSChildName -like '5.*' } |
        ForEach-Object { $_.GetValue('InstalledDirectory') }
    $manifest = "$env:ProgramData\Epic\UnrealEngineLauncher\LauncherInstalled.dat"
    if (Test-Path -LiteralPath $manifest -PathType Leaf) {
        try {
            (Get-Content -LiteralPath $manifest -Raw | ConvertFrom-Json).InstallationList |
                Where-Object { $_.AppName -like 'UE_5.*' } | Select-Object -ExpandProperty InstallLocation
        } catch { Write-Warning "Cannot read Launcher inventory: $_" }
    }
}

$roots = @(Find-EngineRoots | Where-Object { $_ } | ForEach-Object { $_.TrimEnd('\') } | ForEach-Object { $_.TrimEnd('\', '/') } | Sort-Object -Unique)
$ready = @()
foreach ($root in $roots) {
    try {
        $version = Get-Content -LiteralPath "$root\Engine\Build\Build.version" -Raw | ConvertFrom-Json
        $release = "$($version.MajorVersion).$($version.MinorVersion)"
        Show-Check "UE $release.$($version.PatchVersion)" $root
        $required = @('Binaries\DotNET\UnrealBuildTool\UnrealBuildTool.exe',
                      'Binaries\Win64\UnrealEditor.exe', 'Build\BatchFiles\Build.bat', 'Build\BatchFiles\RunUAT.bat')
        $missing = @($required | Where-Object { -not (Test-Path -LiteralPath "$root\Engine\$_" -PathType Leaf) })
        if ($missing) { Show-Check 'Missing UE files' ($missing -join ', ') }
        elseif ($release -eq '5.5') { $ready += $root }
    } catch { Write-Warning "Cannot inspect engine at $root. $_" }
}
if (-not $ready) { Show-Check 'UE 5.5' 'No complete installation detected. For custom paths use -EngineRoot.' }
if ($PassThru) {
    [pscustomobject]@{ Engines = $ready; VisualCpp = $vsReady; SdkHeaders = ($sdks.Count -gt 0) }
}
