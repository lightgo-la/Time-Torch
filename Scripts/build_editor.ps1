# Compiles the TimeTorch editor module without opening the editor.
# Run from OneDrive it first copies the project to -WorkDir and builds there.
# Usage:  powershell -ExecutionPolicy Bypass -File Scripts\build_editor.ps1 [-EngineDir "C:\Program Files\Epic Games\UE_5.8"] [-Open]
param(
    [string]$EngineDir = '',
    [string]$WorkDir = 'C:\Projects\TimeTorch',
    [switch]$Open
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')
$EngineDir = Resolve-UnrealEngine $EngineDir
$Root = Get-BuildRoot $WorkDir
$Project = Join-Path $Root 'TimeTorch.uproject'
Write-Host "Engine: $EngineDir`nProject: $Project"

& (Join-Path $EngineDir 'Engine\Build\BatchFiles\Build.bat') TimeTorchEditor Win64 Development "-Project=$Project" -WaitMutex -NoHotReloadFromIDE -DisableAdaptiveUnity   # the files in bundles, as in a fresh clone: much less to compile, and names that clash show up
if ($LASTEXITCODE -ne 0) { throw "Build failed with exit code $LASTEXITCODE" }
& (Join-Path $PSScriptRoot 'make_assets.ps1') -EngineDir $EngineDir -Root $Root
Write-Host "Editor build OK. Open $Project and press Play (Alt+P)."
if ($Open) { Start-Process (Join-Path $EngineDir 'Engine\Binaries\Win64\UnrealEditor.exe') "`"$Project`"" }
