# Lets an imperfect automatic player try all five vaults on the first step of every tier and on the last level (without drawing, one process per level)
# and prints how often it succeeds.
# Usage:  powershell -ExecutionPolicy Bypass -File Scripts\balance_test.ps1 [-Runs 3] [-Tries 8] [-Levels 0,5,10,15,20,24] [-Vault 3] [-NoBuild]
param(
    [string]$EngineDir = '',
    [string]$WorkDir = 'C:\Projects\TimeTorch',
    [int]$Runs = 3,
    [int]$Tries = 8,
    [int[]]$Levels = @(0, 5, 10, 15, 20, 24),
    [int]$Vault = 0,   # 1 to 5: only this one
    [switch]$NoBuild
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')
$EngineDir = Resolve-UnrealEngine $EngineDir
if (-not $NoBuild) { & (Join-Path $PSScriptRoot 'build_editor.ps1') -EngineDir $EngineDir -WorkDir $WorkDir | Out-Host }
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if ($Root -match '\\OneDrive') { $Root = $WorkDir }

$Games = foreach ($Level in $Levels) {
    $Log = Join-Path $Root "Saved\Logs\Balance$Level.log"
    Remove-Item $Log -ErrorAction SilentlyContinue
    $GameArgs = @("`"$Root\TimeTorch.uproject`"", '-game', '-nullrhi', '-unattended', '-nosplash', '-nosound', '-SkipIntro', '-benchmark', '-fps=40', "-ModelContextProtocolPort=$(8100 + $Level)", "-BalanceLevel=$Level", "-BalanceRuns=$Runs", "-BalanceTries=$Tries", "-BalanceVault=$Vault",
        '-ExecCmds="Automation RunTests TimeTorch.Balance; Quit"', "-abslog=`"$Log`"")
    [pscustomobject]@{ Log = $Log; Process = Start-Process (Join-Path $EngineDir 'Engine\Binaries\Win64\UnrealEditor.exe') -ArgumentList $GameArgs -PassThru }
}
$Bad = @()
try {
    foreach ($Game in $Games) {
        if (-not $Game.Process.WaitForExit(7200000)) { throw "The balance test did not finish within two hours. See $($Game.Log)" }
        Select-String -Path $Game.Log -Pattern 'BALANCE .*' | Where-Object { $_.Line -notmatch '\[log\]' } | ForEach-Object { Write-Host $_.Matches[0].Value }
        # A level nobody can clear, or a game that never came to its result.
        if (-not (Select-String -Path $Game.Log -Pattern 'Test Completed\. Result=\{Success\}.*TimeTorch\.Balance' -Quiet)) { $Bad += $Game.Log }
    }
}
finally {
    $Games | Where-Object { -not $_.Process.HasExited } | ForEach-Object { Stop-Process -Id $_.Process.Id -Force }
}
if ($Bad) { throw "Balance test failed. See $($Bad -join ', ')" }
