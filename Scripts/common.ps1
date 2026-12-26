# Shared helpers (dot-source this file).

# Finds an installed engine: the -EngineDir argument, then the launcher's install list or registry entry, then the default folders.
# The version named in TimeTorch.uproject comes first.
function Resolve-UnrealEngine([string]$EngineDir) {
    $Candidates = @()
    if ($EngineDir) {
        $Candidates = @($EngineDir)
    } else {
        $Dat = Join-Path $env:ProgramData 'Epic\UnrealEngineLauncher\LauncherInstalled.dat'
        if (Test-Path $Dat) {
            $List = (Get-Content $Dat -Raw | ConvertFrom-Json).InstallationList
            $Candidates += @($List | Where-Object { $_.AppName -match '^UE_5\.\d+$' } |
                Sort-Object { [version]($_.AppName -replace '^UE_', '') } -Descending | ForEach-Object { $_.InstallLocation })
        }
        # The newer launcher registers its engines here instead ('5.9' -> folder); source builds use a GUID as the name.
        $Key = Get-Item 'HKCU:\SOFTWARE\Epic Games\Unreal Engine\Builds' -ErrorAction SilentlyContinue
        if ($Key) {
            $Candidates += @($Key.GetValueNames() | Where-Object { $_ -match '^5\.\d+$' } |
                Sort-Object { [version]$_ } -Descending | ForEach-Object { $Key.GetValue($_) })
        }
        $Candidates += @(Get-ChildItem 'C:\Program Files\Epic Games', (Join-Path $env:USERPROFILE 'Epic Games') -Directory -Filter 'UE_5.*' -ErrorAction SilentlyContinue |
            Sort-Object { [version]($_.Name -replace '^UE_', '') } -Descending | ForEach-Object { $_.FullName })
    }
    $Found = @($Candidates | Where-Object { Test-Path (Join-Path $_ 'Engine\Build\BatchFiles\Build.bat') })
    if ($EngineDir -and $Found) { return $Found[0] }
    $Wanted = (Get-Content (Join-Path $PSScriptRoot '..\TimeTorch.uproject') -Raw | ConvertFrom-Json).EngineAssociation
    foreach ($C in $Found) {
        if ((Get-EngineBranch $C) -eq "UE$Wanted") { return $C }
    }
    if ($Found) {
        Write-Warning "Unreal Engine $Wanted is not installed. Using $(Get-EngineBranch $Found[0]) in $($Found[0])."
        return $Found[0]
    }
    throw "Unreal Engine not found ($($Candidates -join ', ')). Install it from the Epic Games Launcher or pass -EngineDir."
}

# 'UE5.8' for the engine in $EngineDir (matches the Pixel Streaming Infrastructure branch names).
function Get-EngineBranch([string]$EngineDir) {
    $V = Get-Content (Join-Path $EngineDir 'Engine\Build\Build.version') -Raw | ConvertFrom-Json
    "UE$($V.MajorVersion).$($V.MinorVersion)"
}

# The wanted branch if it exists, otherwise the newest one that is older than it.
function Select-InfraBranch([string]$Wanted, [string[]]$Available) {
    $V = [version]($Wanted -replace '^UE', '')
    $Best = $Available | Where-Object { [version]($_ -replace '^UE', '') -le $V } | Sort-Object { [version]($_ -replace '^UE', '') } | Select-Object -Last 1
    if (-not $Best) { throw "No infrastructure branch for $Wanted (available: $($Available -join ', '))." }
    return $Best
}

# Copies the project to the work folder when this script runs from OneDrive; returns the folder to build in.
function Get-BuildRoot([string]$WorkDir) {
    $Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
    if ($Root -notmatch '\\OneDrive') { return $Root }
    & (Join-Path $PSScriptRoot 'sync_workdir.ps1') -WorkDir $WorkDir | Out-Host
    return $WorkDir
}
