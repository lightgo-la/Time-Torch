# Makes the Content folder: copies Epic's mannequin and weapons from the installed engine, then generates
# every other mesh, material and sound from the Python code in Scripts\art. Skipped when nothing changed.
# Needs a finished editor build. Called by the other scripts.
# Usage:  powershell -ExecutionPolicy Bypass -File Scripts\make_assets.ps1 [-EngineDir ...] [-Root folder] [-Force]
param(
    [string]$EngineDir = '',
    [string]$Root = '',
    [string]$WorkDir = 'C:\Projects\TimeTorch',
    [switch]$Force
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')
$EngineDir = Resolve-UnrealEngine $EngineDir
if (-not $Root) { $Root = Get-BuildRoot $WorkDir }
$Content = Join-Path $Root 'Content'
$Art = Join-Path $Root 'Scripts\art'

# The shapes of the clothing items, of the vehicles and of the houses in space are shared with the browser edition; sync_workdir.ps1 puts copies next to the scripts.
$Wear = @('wear.mjs', 'cars.mjs', 'base.mjs' | ForEach-Object { (Join-Path $Art $_), (Join-Path $Root "site\play\$_") | Where-Object { Test-Path $_ } | Select-Object -First 1 | Get-Item })
$Inputs = @(Get-ChildItem $Art -Filter *.py) + $Wear + @(Get-ChildItem (Join-Path $Root 'Textures') -Filter T_*.png) + @('Voices', 'Sounds' | ForEach-Object { Get-ChildItem (Join-Path $Root $_) -Filter *.wav -ErrorAction SilentlyContinue }) + @(Get-Item $PSCommandPath)
$Stamp = (($Inputs | Sort-Object Name | ForEach-Object { (Get-FileHash $_.FullName -Algorithm SHA256).Hash }) -join '') + (Get-EngineBranch $EngineDir)
$StampFile = Join-Path $Content 'TT\made_by.txt'
if (-not $Force -and (Test-Path $StampFile) -and ((Get-Content $StampFile -Raw).Trim() -eq $Stamp)) { Write-Host 'Assets are up to date.'; return }

# Epic template content: licensed for use in the game, so it is taken from the engine and never stored in the repository.
$Templates = Join-Path $EngineDir 'Templates\TemplateResources'
foreach ($Pair in @(
        @{ From = 'High\Characters\Content\Mannequins'; To = 'Characters\Mannequins' },
        @{ From = 'Standard\Weapons\Content'; To = 'Weapons' })) {
    $From = Join-Path $Templates $Pair.From
    if (-not (Test-Path $From)) { throw "Template content not found: $From. Install the engine with the option 'Templates and Feature Packs'." }
    # Blueprints, rigs and blend spaces of the templates are not used.
    robocopy $From (Join-Path $Content $Pair.To) *.uasset /E /XF ABP_* BS_* AO_* CR_* /NJH /NJS /NDL /NFL /NP | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "robocopy $From failed ($LASTEXITCODE)" }
}

$Log = Join-Path $Root 'Saved\Logs\MakeAssets.log'
Write-Host 'Generating meshes, materials and sounds (some minutes)...'
# The generator starts by deleting the old files: from now on nothing is up to date until it is done.
Remove-Item -LiteralPath $StampFile -ErrorAction SilentlyContinue
$Cmd = Join-Path $EngineDir 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
# The engine starts a shader compiler for nearly every core, and each takes about 0.35 GB: only as many as fit into the free memory beside the editor.
$Cores = [Environment]::ProcessorCount
$Windows = Get-CimInstance Win32_OperatingSystem
$FreeGB = [Math]::Min($Windows.FreeVirtualMemory / 1MB, $Windows.FreePhysicalMemory / 1MB)   # with room in the page file alone the PC only swaps
$Workers = [Math]::Max(2, [Math]::Min($Cores - 3, [Math]::Floor(($FreeGB - 4) / 0.35)))
Write-Host ("{0:N1} GB of memory free: {1} shader compilers" -f $FreeGB, $Workers)
# With little memory one kind of asset after the other, each in an editor of its own that uses few cores: that needs about 3 GB instead of 6.
$Runs = if ($FreeGB -lt 10) { 'materials', 'meshes', 'audio' } else { '' }
$Few = if ($FreeGB -lt 10) { @('-corelimit=4') } else { @() }
$Made = Join-Path $Content 'TT'
if ($Runs[0] -and (Test-Path $Made)) { Get-ChildItem $Made -Recurse -Filter *.uasset | Remove-Item -Force }   # the generated files, as in a single run
try {
    foreach ($Run in $Runs) {
        $env:TT_ART_ONLY = $Run
        & $Cmd (Join-Path $Root 'TimeTorch.uproject') -run=pythonscript "-script=$(Join-Path $Art 'make_assets.py')" -unattended -nosplash -nopause -AllowCommandletRendering "-ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=$($Cores - $Workers)" "-abslog=$Log" @Few | Out-Null
        if ($LASTEXITCODE -ne 0 -or -not (Select-String -Path $Log -Pattern 'TTART done' -Quiet)) { throw "Asset generation failed. See $Log" }
    }
}
finally { Remove-Item Env:\TT_ART_ONLY -ErrorAction SilentlyContinue }
Set-Content $StampFile $Stamp
$Count = @(Get-ChildItem (Join-Path $Content 'TT') -Recurse -Filter *.uasset).Count
Write-Host "Assets ready: $Count generated files in $Content\TT"
