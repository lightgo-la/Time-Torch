# Starts the Pixel Streaming signalling/web server and the packaged game, then prints the browser URL.
# Press Ctrl+C (or close the window) to stop both.
#
# Prerequisites (see Web\README.md): a packaged game (Scripts\package_windows.ps1), Node.js, git.
# The first run clones and builds Epic's Pixel Streaming Infrastructure for your engine version.
#
# Usage:  powershell -ExecutionPolicy Bypass -File Web\start_web.ps1 [-GameExe path] [-EngineBranch UE5.8] [-PlayerPort 8080] [-AccessCode 123456 | -NoCode] [-TurnMinutes 15]
param(
    [string]$WorkDir = 'C:\Projects\TimeTorch',
    [string]$GameExe = '',
    [string]$InfraDir = '',
    [string]$EngineBranch = '',
    [int]$StreamerPort = 8888,
    [int]$PlayerPort = 8080,
    [int]$InnerPort = 8081,
    [string]$AccessCode = $env:TIMETORCH_CODE,   # empty: a new six-digit code for every start
    [switch]$NoCode,
    [switch]$KeepProgress,                      # one saved game for everybody, as on the desktop
    [int]$TurnMinutes = 15,                      # only counts while others wait, 0 = no limit
    [int]$ResX = 1920,
    [int]$ResY = 1080,
    [switch]$NoGame        # only the web server (for testing)
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot '..\Scripts\common.ps1')
$Root = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if ($Root -match '\\OneDrive') { $Root = $WorkDir }
if (-not $InfraDir) { $InfraDir = Join-Path $Root 'Web\PixelStreamingInfrastructure' }

function Invoke-Checked([string]$Dir, [string]$What, [scriptblock]$Command) {
    Push-Location $Dir
    try { & $Command; if ($LASTEXITCODE -ne 0) { throw "$What failed ($LASTEXITCODE)" } } finally { Pop-Location }
}

# --- game executable ---------------------------------------------------------------------
if (-not $NoGame) {
    if (-not $GameExe) {
        $Found = Get-ChildItem -Path (Join-Path $Root 'Release'), (Join-Path $Root 'Packaged') -Recurse -Filter 'TimeTorch.exe' -ErrorAction SilentlyContinue | Select-Object -First 1
        if (-not $Found) { throw "TimeTorch.exe not found under $Root. Run Scripts\package_windows.ps1 -Release first or pass -GameExe." }
        $GameExe = $Found.FullName
    }
    if (-not (Test-Path $GameExe)) { throw "Game executable not found: $GameExe" }
}
if (-not (Get-Command node -ErrorAction SilentlyContinue)) { throw 'Node.js is required (https://nodejs.org).' }

# --- signalling + web server: clone and build once ------------------------------------------
if (-not (Test-Path (Join-Path $InfraDir 'package.json'))) {
    if (-not $EngineBranch) {
        $EngineBranch = Get-EngineBranch (Resolve-UnrealEngine '')
        # Epic adds the branch for a new engine some time after its release; use the newest older one until then.
        $Branches = @(git ls-remote --heads https://github.com/EpicGamesExt/PixelStreamingInfrastructure.git 'UE5.*' | ForEach-Object { ($_ -split 'refs/heads/')[-1] } | Where-Object { $_ -match '^UE5\.\d+$' })
        $EngineBranch = Select-InfraBranch $EngineBranch $Branches
        Write-Host "Infrastructure branch: $EngineBranch"
    }
    git clone --depth 1 --branch $EngineBranch https://github.com/EpicGamesExt/PixelStreamingInfrastructure.git $InfraDir
    if ($LASTEXITCODE -ne 0) { throw "git clone failed (does branch '$EngineBranch' exist?)" }
}
$Server = Join-Path $InfraDir 'SignallingWebServer'
$Www = Join-Path $Server 'www'
if (-not (Test-Path (Join-Path $Server 'dist\index.js')) -or -not (Test-Path (Join-Path $Www 'player.html'))) {
    Write-Host 'Building the web server (first run only)...'
    Invoke-Checked $InfraDir 'npm install' { npm install --no-audit --no-fund --include-workspace-root -w Common -w Signalling -w SignallingWebServer -w Frontend/library -w Frontend/ui-library -w Frontend/implementations/typescript }
    Invoke-Checked "$InfraDir\Common" 'Common build' { npm run build:cjs; if ($LASTEXITCODE -eq 0) { npm run build:esm } }
    Invoke-Checked "$InfraDir\Signalling" 'Signalling build' { npm run build:cjs }
    Invoke-Checked "$InfraDir\Frontend\library" 'Frontend library build' { npm run build:esm }
    Invoke-Checked "$InfraDir\Frontend\ui-library" 'Frontend ui-library build' { npm run build:esm }
    $env:WEBPACK_OUTPUT_PATH = $Www
    Invoke-Checked "$InfraDir\Frontend\implementations\typescript" 'Player page build' { npm run build:dev }
    Invoke-Checked $Server 'Server build' { npm run build }
}

# Our page is Epic's player page with its buttons moved out of the way of the game's HUD.
$Page = [IO.File]::ReadAllText((Join-Path $Www 'player.html')).Replace('<title>Pixel Streaming</title>', '<title>Time Torch</title>')
$Style = '<style>#connection{display:none!important} #controls{left:auto!important;right:1%!important;top:16%!important;opacity:.45} #controls:hover{opacity:1}</style>'
[IO.File]::WriteAllText((Join-Path $Www 'timetorch.html'), $Page.Replace('</head>', "$Style</head>"))

foreach ($Port in $StreamerPort, $PlayerPort, $InnerPort) {
    if (Get-NetTCPConnection -State Listen -LocalPort $Port -ErrorAction SilentlyContinue) { throw "Port $Port is already in use. Pass -PlayerPort / -InnerPort / -StreamerPort." }
}

if ($NoCode) { $AccessCode = '' }
elseif (-not $AccessCode) { $AccessCode = [string](Get-Random -Minimum 100000 -Maximum 1000000 -SetSeed ([BitConverter]::ToInt32([guid]::NewGuid().ToByteArray(), 0) -band 0x7fffffff)) }
$FreshFile = Join-Path $Root 'Saved\web_fresh_game'
New-Item -ItemType Directory -Force (Split-Path $FreshFile) | Out-Null

function Start-Game {
    $GameArgs = @("-PixelStreamingConnectionURL=ws://127.0.0.1:$StreamerPort", '-RenderOffScreen', "-ResX=$ResX", "-ResY=$ResY", '-ForceRes', '-AudioMixer', '-MouseScale=0.5', '-AskAge')
    # Every visitor starts from the beginning; nothing is saved.
    if (-not $KeepProgress) { $GameArgs += '-NewProfile' }
    Write-Host "Starting game: $GameExe $($GameArgs -join ' ')"
    Start-Process -FilePath $GameExe -ArgumentList $GameArgs -PassThru
}
# TimeTorch.exe is a launcher stub that starts the real game as a child, so stop the tree.
function Stop-Game($Process) {
    $ErrorActionPreference = 'Continue'   # taskkill complains when the game has gone already
    if ($Process -and -not $Process.HasExited) { taskkill /PID $Process.Id /T /F 2>&1 | Out-Null }
}

$Node = $null; $Gate = $null; $Game = $null
try {
    # Run the server directly: Epic's start.bat also downloads its own Node and a TURN server and looks up the public IP.
    # loopback.cjs keeps it on this PC; visitors come through gate.mjs.
    $NodeArgs = @('-r', "`"$(Join-Path $PSScriptRoot 'loopback.cjs')`"", 'dist\index.js', '--no_config', '--serve', '--http_root', 'www', '--homepage', 'timetorch.html', '--player_port', $InnerPort,
        '--streamer_port', $StreamerPort, '--streamer_host', '127.0.0.1', '--sfu_host', '127.0.0.1')
    $Node = Start-Process node -ArgumentList $NodeArgs -WorkingDirectory $Server -PassThru -NoNewWindow
    $Ready = $false
    foreach ($I in 1..30) {
        if ($Node.HasExited) { throw "Web server stopped with exit code $($Node.ExitCode)." }
        try { Invoke-WebRequest "http://127.0.0.1:$InnerPort/" -UseBasicParsing -TimeoutSec 2 | Out-Null; $Ready = $true; break } catch { Start-Sleep -Milliseconds 500 }
    }
    if (-not $Ready) { throw "Web server did not answer on port $InnerPort." }

    if ($NoGame) { Remove-Item $FreshFile -ErrorAction SilentlyContinue }
    else {
        Set-Content $FreshFile 'first'   # nobody is let in before the game answers
        $Game = Start-Game
    }
    $env:GATE_PORT = $PlayerPort; $env:GATE_TARGET_PORT = $InnerPort; $env:GATE_CODE = $AccessCode; $env:GATE_MINUTES = $TurnMinutes
    $env:GATE_FRESH_FILE = if ($NoGame) { '' } else { $FreshFile }
    $Gate = Start-Process node -ArgumentList "`"$(Join-Path $PSScriptRoot 'gate.mjs')`"" -PassThru -NoNewWindow
    $env:GATE_CODE = $null

    Write-Host "`nOpen http://localhost:$PlayerPort in Chrome/Edge. Click the video to lock the mouse. Ctrl+C here stops everything."
    Write-Host "Other machines can open http://<this-PC-IP>:$PlayerPort if the firewall allows node.exe."
    if ($AccessCode) { Write-Host "Access code for them: $AccessCode (a browser on this PC needs none)" } else { Write-Host 'No access code: everybody who reaches this PC can play.' }

    $Waiting = [bool]$Game; $Since = Get-Date
    while (-not $Node.HasExited -and -not $Gate.HasExited -and (-not $Game -or -not $Game.HasExited)) {
        Start-Sleep -Milliseconds 500
        if (-not $Game -or -not (Test-Path $FreshFile)) { continue }
        if (-not $Waiting) {
            # The gate asks for a new game: the last player has left.
            Stop-Game $Game
            $Gone = Get-Date
            while ((Get-NetTCPConnection -State Established -LocalPort $StreamerPort -ErrorAction SilentlyContinue) -and ((Get-Date) - $Gone).TotalSeconds -lt 10) { Start-Sleep -Milliseconds 300 }
            $Game = Start-Game
            $Waiting = $true; $Since = Get-Date
        }
        elseif (Get-NetTCPConnection -State Established -LocalPort $StreamerPort -ErrorAction SilentlyContinue) {
            Start-Sleep -Seconds 2   # the game has just connected to the web server; let the first picture come
            Remove-Item $FreshFile -ErrorAction SilentlyContinue
            $Waiting = $false
            Write-Host "The game is ready ($([int]((Get-Date) - $Since).TotalSeconds) s)."
        }
        elseif (((Get-Date) - $Since).TotalSeconds -gt 180) { throw 'The game did not connect to the web server within 3 minutes.' }
    }
}
finally {
    $ErrorActionPreference = 'Continue'
    Stop-Game $Game
    foreach ($P in $Gate, $Node) { if ($P -and -not $P.HasExited) { Stop-Process -Id $P.Id -Force -ErrorAction SilentlyContinue } }
    Remove-Item $FreshFile -ErrorAction SilentlyContinue
}
