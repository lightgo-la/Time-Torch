# Lets the city run for an hour of game time (without drawing, as fast as the PC can) and checks traffic jams and memory.
# Usage:  powershell -ExecutionPolicy Bypass -File Scripts\soak_test.ps1 [-Minutes 60] [-NoBuild]
param(
    [string]$EngineDir = '',
    [string]$WorkDir = 'C:\Projects\TimeTorch',
    [int]$Minutes = 60,
    [switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')
$EngineDir = Resolve-UnrealEngine $EngineDir
if (-not $NoBuild) { & (Join-Path $PSScriptRoot 'build_editor.ps1') -EngineDir $EngineDir -WorkDir $WorkDir | Out-Host }
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if ($Root -match '\\OneDrive') { $Root = $WorkDir }
$Log = Join-Path $Root 'Saved\Logs\SoakTest.log'
Remove-Item $Log -ErrorAction SilentlyContinue

$GameArgs = @("`"$Root\TimeTorch.uproject`"", '-game', '-nullrhi', '-unattended', '-nosplash', '-nosound', '-SkipIntro', '-benchmark', '-fps=30', "-SoakMinutes=$Minutes",
    '-ExecCmds="Automation RunTests TimeTorch.Soak; Quit"', "-abslog=`"$Log`"")
$Game = Start-Process (Join-Path $EngineDir 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList $GameArgs -PassThru
if (-not $Game.WaitForExit(3600000)) { Stop-Process -Id $Game.Id -Force; throw "The soak test did not finish within an hour. See $Log" }

Select-String -Path $Log -Pattern 'SOAK .*' | Where-Object { $_.Line -notmatch '\[log\]' } | ForEach-Object { Write-Host $_.Matches[0].Value }
if (-not (Select-String -Path $Log -Pattern 'Test Completed\. Result=\{Success\}.*TimeTorch\.Soak\.City' -Quiet)) { throw "Soak test failed. See $Log" }
Write-Host 'Soak test passed.'
