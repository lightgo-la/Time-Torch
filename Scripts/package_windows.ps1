# Builds, cooks and packages a Windows build into Packaged\ (in -WorkDir when run from OneDrive).
# -Release makes the build to give away: Shipping, no debug files, zipped with its checksum in Release\.
# Usage:  powershell -ExecutionPolicy Bypass -File Scripts\package_windows.ps1 [-EngineDir "C:\Program Files\Epic Games\UE_5.8"]
param(
    [string]$EngineDir = '',
    [string]$WorkDir = 'C:\Projects\TimeTorch',
    [string]$Configuration = 'Development',
    [switch]$Release
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')
$EngineDir = Resolve-UnrealEngine $EngineDir
$Root = Get-BuildRoot $WorkDir
$Project = Join-Path $Root 'TimeTorch.uproject'
$Out = Join-Path $Root 'Packaged'
$Extra = @()
if ($Release) {
    $Configuration = 'Shipping'
    $Out = Join-Path $Root 'Release'
    $Extra = @('-nodebuginfo', '-prereqs')
}

# The asset generator runs in the editor, so the editor module is built first.
& (Join-Path $EngineDir 'Engine\Build\BatchFiles\Build.bat') TimeTorchEditor Win64 Development "-Project=$Project" -WaitMutex -NoHotReloadFromIDE
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }
& (Join-Path $PSScriptRoot 'make_assets.ps1') -EngineDir $EngineDir -Root $Root

& (Join-Path $EngineDir 'Engine\Build\BatchFiles\RunUAT.bat') BuildCookRun "-project=$Project" -noP4 -platform=Win64 "-clientconfig=$Configuration" `
    -build -cook -stage -pak -archive "-archivedirectory=$Out" -utf8output @Extra
if ($LASTEXITCODE -ne 0) { throw "Packaging failed with exit code $LASTEXITCODE" }

$Exe = Get-ChildItem -Path $Out -Recurse -Filter "TimeTorch.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $Exe) { throw "Packaging finished but TimeTorch.exe was not found under $Out" }
Write-Host "Packaged: $($Exe.FullName)"

if ($Release) {
    $Version = (Select-String -Path (Join-Path $Root 'Config\DefaultGame.ini') -Pattern '^ProjectVersion=(.+)$').Matches[0].Groups[1].Value.Trim()
    $Folder = Split-Path $Exe.FullName
    & (Join-Path $PSScriptRoot 'release\finish_release.ps1') -Folder $Folder -EngineDir $EngineDir
    # The tests run in the editor build, so make sure that this one starts as well (no window, no change to the saved game).
    $Game = Start-Process (Join-Path $Folder 'TimeTorch\Binaries\Win64\TimeTorch-Win64-Shipping.exe') -PassThru `
        -ArgumentList '-RenderOffScreen -ResX=1280 -ResY=720 -ForceRes -nosound -unattended -NewProfile'
    $null = $Game.Handle
    if ($Game.WaitForExit(40000)) { throw "The release build stopped by itself (exit code $($Game.ExitCode)). Look into %LOCALAPPDATA%\TimeTorch\Saved\Crashes" }
    $Game.Kill()
    $Game.WaitForExit()
    Write-Host 'The release build starts and keeps running.'
    $Zip = Join-Path $Out "TimeTorch-$Version-Windows.zip"
    # A virus scanner may still hold the new exe for a moment.
    for ($Try = 1; ; $Try++) {
        try { Compress-Archive -Path (Join-Path $Folder '*') -DestinationPath $Zip -Force -ErrorAction Stop; break }
        catch { if ($Try -ge 10) { throw }; Start-Sleep -Seconds 6 }
    }
    $Hash = (Get-FileHash $Zip -Algorithm SHA256).Hash.ToLower()
    Set-Content -Path "$Zip.sha256" -Value "$Hash  $(Split-Path $Zip -Leaf)`n" -NoNewline -Encoding ascii   # one plain line end: sha256sum -c reads it
    Write-Host ("Release: {0} ({1:N0} MB)" -f $Zip, ((Get-Item $Zip).Length / 1MB))
}
