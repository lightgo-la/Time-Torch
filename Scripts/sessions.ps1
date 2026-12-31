# Plays many short sessions in the engine (Source/TimeTorch/Tests/TTSessionTest.cpp): without drawing, faster than real time, in several processes and at several frame rates.
# Usage:  powershell -ExecutionPolicy Bypass -File Scripts\sessions.ps1 [-Runs 1000] [-Seconds 20] [-Qc] [-Jobs 4] [-Seed 1] [-NoBuild] [-Packed folder]
# -Packed: the folder of a packed DEVELOPMENT game (BuildCookRun with -clientconfig=Development); it plays the same sessions, see Source/TimeTorch/TTPackedTests.cpp.
param(
    [string]$EngineDir = '',
    [string]$WorkDir = 'C:\Projects\TimeTorch',
    [int]$Runs = 1000,
    [int]$Seconds = 20,
    [int]$Jobs = 4,
    [int]$Seed = 1,
    [int]$Minutes = 170,
    [string]$Packed = '',
    [switch]$Qc,
    [switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')
if (-not $Packed) { $EngineDir = Resolve-UnrealEngine $EngineDir }
if (-not $NoBuild -and -not $Packed) { & (Join-Path $PSScriptRoot 'build_editor.ps1') -EngineDir $EngineDir -WorkDir $WorkDir | Out-Host }
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if ($Root -match '\\OneDrive') { $Root = $WorkDir }
$Kind = if ($Qc) { 'qc' } else { 'qa' }
if ($Packed) {
    $Root = (Resolve-Path $Packed).Path
    $Program = Get-ChildItem $Root -Recurse -Filter 'TimeTorch*.exe' | Where-Object { $_.DirectoryName -like '*\TimeTorch\Binaries\Win64' } | Select-Object -First 1 -ExpandProperty FullName
    if (-not $Program) { throw "No packed game in $Root" }
}
else { $Program = Join-Path $EngineDir 'Engine\Binaries\Win64\UnrealEditor.exe' }
New-Item -ItemType Directory -Force (Join-Path $Root 'Saved\Logs') | Out-Null
$Rates = 30, 60, 20, 30, 15, 45
$Each = [int][Math]::Ceiling($Runs / $Jobs)
$Games = for ($K = 0; $K -lt $Jobs; ++$K) {
    $Log = Join-Path $Root "Saved\Logs\Sessions-$Kind-$K.log"
    Remove-Item -LiteralPath $Log -ErrorAction SilentlyContinue
    # Every process has cities of its own.
    $Maps = (0..12 | Where-Object { $_ % $Jobs -eq $K }) -join ','
    $GameArgs = @("`"$Root\TimeTorch.uproject`"", '-game', '-nullrhi', '-unattended', '-nosplash', '-nosound', '-SkipIntro', '-benchmark', "-fps=$($Rates[$K % $Rates.Count])",
        "-SessionRuns=$Each", "-SessionSeed=$($Seed + $K * $Each)", "-SessionSeconds=$Seconds", "-SessionMaps=$Maps", '-ExecCmds="Automation RunTests TimeTorch.Sessions; Quit"', "-abslog=`"$Log`"")
    if ($Packed) { $GameArgs = $GameArgs[2..($GameArgs.Count - 1)] } # no project and no -game
    if ($Qc) { $GameArgs += '-SessionQc' }
    $Game = Start-Process $Program -ArgumentList $GameArgs -PassThru
    $null = $Game.Handle # otherwise its exit code is lost
    [pscustomobject]@{ Game = $Game; Log = $Log }
    Start-Sleep -Seconds 8
}
$End = (Get-Date).AddMinutes($Minutes)
foreach ($G in $Games) {
    $Left = [int][Math]::Max(1000, ($End - (Get-Date)).TotalMilliseconds)
    if (-not $G.Game.WaitForExit($Left)) { Stop-Process -Id $G.Game.Id -Force; Write-Host "TIMEOUT $($G.Log)" }
}
$Bad = $false
foreach ($G in $Games) {
    $Lines = Select-String -Path $G.Log -Pattern 'SESSIONS .*' | Where-Object { $_.Line -notmatch '\[log\]' } | ForEach-Object { $_.Matches[0].Value }
    $Lines | ForEach-Object { Write-Host $_ }
    if (-not ($Lines -match '^SESSIONS q')) { Write-Host "NOT FINISHED $($G.Log), exit code $($G.Game.ExitCode)" }
    Select-String -Path $G.Log -Pattern 'Fatal error.*|Assertion failed.*|Ensure condition failed.*|Accessed None.*' | Select-Object -First 5 | ForEach-Object { Write-Host "ENGINE $($_.Matches[0].Value)"; $Bad = $true }
    if (-not ($Lines -match 'SESSIONS no faults')) { $Bad = $true }
}
if ($Bad) { throw 'Some sessions showed faults.' }
Write-Host 'All sessions passed.'
