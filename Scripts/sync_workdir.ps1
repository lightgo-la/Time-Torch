# Copies the project out of OneDrive so builds do not fight with file sync.
# Source, Config and Scripts are mirrored; build output in the work folder is kept.
# Usage:  powershell -ExecutionPolicy Bypass -File Scripts\sync_workdir.ps1 [-WorkDir C:\Projects\TimeTorch]
param([string]$WorkDir = 'C:\Projects\TimeTorch')
$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if ([IO.Path]::GetFullPath($WorkDir).TrimEnd('\') -eq $Root.TrimEnd('\')) { throw 'WorkDir is the project folder itself.' }

# Mirroring deletes extra files, so only touch a folder that is new, empty or already ours.
$Marker = Join-Path $WorkDir '.timetorch-workdir'
if ((Test-Path $WorkDir) -and -not (Test-Path $Marker) -and (Get-ChildItem $WorkDir -Force | Select-Object -First 1)) {
    throw "$WorkDir exists and is not a Time Torch work folder. Choose another -WorkDir."
}
New-Item -ItemType Directory -Force $WorkDir | Out-Null
if (-not (Test-Path $Marker)) { New-Item -ItemType File $Marker | Out-Null }

foreach ($Dir in 'Source', 'Config', 'Scripts', 'Tests') {
    robocopy (Join-Path $Root $Dir) (Join-Path $WorkDir $Dir) /MIR /NJH /NJS /NDL /NP
    if ($LASTEXITCODE -ge 8) { throw "robocopy $Dir failed ($LASTEXITCODE)" }
}
# The icon of the program.
New-Item -ItemType Directory -Force (Join-Path $WorkDir 'Build\Windows') | Out-Null
Copy-Item (Join-Path $Root 'Build\Windows\Application.ico') (Join-Path $WorkDir 'Build\Windows\Application.ico') -Force
# The shapes of the clothing items are shared with the browser edition.
Copy-Item (Join-Path $Root 'site\play\wear.mjs') (Join-Path $WorkDir 'Scripts\art\wear.mjs') -Force
# Recordings made with Scripts\voices.py and Scripts\sounds.py, if there are any.
foreach ($Dir in 'Voices', 'Sounds') {
    if (-not (Test-Path (Join-Path $Root $Dir))) { continue }
    robocopy (Join-Path $Root $Dir) (Join-Path $WorkDir $Dir) *.wav /MIR /XD raw /NJH /NJS /NDL /NP
    if ($LASTEXITCODE -ge 8) { throw "robocopy $Dir failed ($LASTEXITCODE)" }
}
robocopy (Join-Path $Root 'Textures') (Join-Path $WorkDir 'Textures') T_*.png /MIR /XD raw /NJH /NJS /NDL /NP
if ($LASTEXITCODE -ge 8) { throw "robocopy Textures failed ($LASTEXITCODE)" }
# Web holds the cloned signalling server in the work folder, so never delete extras there.
robocopy (Join-Path $Root 'Web') (Join-Path $WorkDir 'Web') /E /XD PixelStreamingInfrastructure /NJH /NJS /NDL /NP
if ($LASTEXITCODE -ge 8) { throw "robocopy Web failed ($LASTEXITCODE)" }
Copy-Item (Join-Path $Root 'TimeTorch.uproject'), (Join-Path $Root 'README.md'), (Join-Path $Root 'LICENSE') $WorkDir -Force
Write-Host "Work folder ready: $WorkDir"
exit 0
