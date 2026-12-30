# Plays the game automatically (no window) and checks everything: the city, the menus, the radio, zombies, walls, battle royale, movements,
# the character window, houses, shops, the tutorial, the side jobs, grenades, rockets and shots through windows, walls that break, and what people call out. One group after the other.
# Usage:  powershell -ExecutionPolicy Bypass -File Scripts\play_test.ps1 [-EngineDir path] [-NoBuild]
param(
    [string]$EngineDir = '',
    [string]$WorkDir = 'C:\Projects\TimeTorch',
    [switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')
$EngineDir = Resolve-UnrealEngine $EngineDir
if (-not $NoBuild) { & (Join-Path $PSScriptRoot 'build_editor.ps1') -EngineDir $EngineDir -WorkDir $WorkDir | Out-Host }
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if ($Root -match '\\OneDrive') { $Root = $WorkDir }

# The world test starts right in the game, the menu test like a new player. The voice test plays the radio aloud and records it.
foreach ($Run in @{ Test = 'TimeTorch.Play'; Profile = '-SkipIntro', '-nosound' }, @{ Test = 'TimeTorch.Menu'; Profile = '-NewProfile', '-nosound' },
    @{ Test = 'TimeTorch.Voice'; Profile = '-SkipIntro', "-RadioWav=`"$Root\Saved\Radio.wav`"" }, @{ Test = 'TimeTorch.Repairs'; Profile = '-SkipIntro', '-nosound' },
    @{ Test = 'TimeTorch.Motion'; Profile = '-SkipIntro', '-nosound' }, @{ Test = 'TimeTorch.Character'; Profile = '-SkipIntro', '-nosound' },
    @{ Test = 'TimeTorch.Zombies'; Profile = '-SkipIntro', '-nosound' }, @{ Test = 'TimeTorch.Walls'; Profile = '-SkipIntro', '-nosound' },
    @{ Test = 'TimeTorch.Street'; Profile = '-SkipIntro', '-nosound' }, @{ Test = 'TimeTorch.Houses'; Profile = '-SkipIntro', '-nosound' },
    @{ Test = 'TimeTorch.Folk'; Profile = '-SkipIntro', '-nosound' }, @{ Test = 'TimeTorch.Lessons'; Profile = '-SkipIntro', '-nosound' },
    @{ Test = 'TimeTorch.Errands'; Profile = '-SkipIntro', '-nosound' }, @{ Test = 'TimeTorch.Blast'; Profile = '-SkipIntro', '-nosound' }, @{ Test = 'TimeTorch.Breach'; Profile = '-SkipIntro', '-nosound' }, @{ Test = 'TimeTorch.Roofs'; Profile = '-SkipIntro', '-nosound' }, @{ Test = 'TimeTorch.Shouts'; Profile = '-SkipIntro', '-nosound' }, @{ Test = 'TimeTorch.Royale'; Profile = '-SkipIntro', '-nosound' }) {
$Log = Join-Path $Root "Saved\Logs\PlayTest-$($Run.Test).log"
Remove-Item $Log -ErrorAction SilentlyContinue

$GameArgs = @("`"$Root\TimeTorch.uproject`"", '-game', '-RenderOffscreen', '-unattended', '-nosplash', '-ResX=640', '-ResY=360', '-ForceRes',
    "-ExecCmds=`"Automation RunTests $($Run.Test); Quit`"", "-abslog=`"$Log`"") + $Run.Profile
$Game = Start-Process (Join-Path $EngineDir 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList $GameArgs -PassThru
if (-not $Game.WaitForExit(900000)) { Stop-Process -Id $Game.Id -Force; throw "The play test did not finish within 15 minutes. See $Log" }

$Lines = @(Select-String -Path $Log -Pattern 'PLAYTEST (ok  |FAIL): .*' | Where-Object { $_.Line -notmatch '\[log\]' } | ForEach-Object { $_.Matches[0].Value })
$Lines | Write-Host
$Failed = @($Lines -match 'PLAYTEST FAIL').Count
if (-not (Select-String -Path $Log -Pattern ('Test Completed\. Result=\{Success\}.*' + [regex]::Escape($Run.Test) + '\.') -Quiet) -or $Failed -gt 0 -or $Lines.Count -eq 0) {
    throw "Play test failed ($Failed of $($Lines.Count) checks). See $Log"
}
Write-Host "$($Run.Test) passed: $($Lines.Count) checks."
}
