# Time Torch in the browser (Pixel Streaming 2)

The WebAssembly export of Unreal Engine 5.9 is still experimental and not part of the engine from the launcher.
So **this PC (or a server with a graphics card) runs and draws the game, and the browser only gets a video** by
Pixel Streaming. Keyboard, mouse and gamepad go from the browser straight to the game.

```
browser -- gate.mjs (access code and waiting line, 8080) -- signalling and web server (Node, this PC only, 8081) -- TimeTorch.exe (draws on the GPU)
```

## 1. Prepare once

1. **Plugin**: `TimeTorch.uproject` lists `PixelStreaming2` as *optional*. Check in the editor that
   **Edit > Plugins > "Pixel Streaming 2"** is on. If it is not, switch it on and restart the editor.
2. Install **Node.js LTS**. The signalling server is a Node app.
3. **Package the game**. The script finds the installed engine; the result lands in `C:\Projects\TimeTorch\Release`:
   ```powershell
   powershell -ExecutionPolicy Bypass -File Scripts\package_windows.ps1 -Release
   ```

## 2. Run

```powershell
powershell -ExecutionPolicy Bypass -File Web\start_web.ps1
```

What the script does:
1. The first time it downloads the branch of Epic's official repository that fits the engine (for example `UE5.8`) to
   `C:\Projects\TimeTorch\Web\PixelStreamingInfrastructure` and builds it.
2. It starts the signalling and web server (Node). Port 8888, where the game connects, is open to this PC only.
3. It makes `timetorch.html`, the standard player page with its buttons moved away from the HUD, and uses it as the first page.
4. It starts `TimeTorch.exe -PixelStreamingConnectionURL=ws://127.0.0.1:8888 -RenderOffScreen -ResX=1920 -ResY=1080 -MouseScale=0.5 -AskAge -NewProfile`.
   Pixel Streaming sends mouse movements twice as large; `-MouseScale` makes up for it. Change it if the view turns too fast or too slowly.
5. It starts `gate.mjs` with the access code and the waiting line on port 8080.
6. Open **http://localhost:8080** and click into the picture to lock the mouse. Ctrl+C in the script window stops everything.

### Access code and waiting line

- A browser on this PC needs no code. **Other devices need the 6-digit code from the script window.** It changes with every start.
  Choose your own with the environment variable `TIMETORCH_CODE` or `-AccessCode`, or open the game to all with `-NoCode`.
- **One person plays, the others wait in line.** When a player leaves, the game starts afresh (about 5 seconds) and the next one gets in by itself.
- While others wait, a turn lasts 15 minutes at most (`-TurnMinutes`, 0 for no limit).
- After 5 wrong codes the address has to wait for a minute.
- Every visitor starts from the beginning and nothing is saved. Use `-KeepProgress` to save.

## 3. Good to know

- **Age question**: every new visitor gets a new game and is asked for the year of birth (`-AskAge`).
- **The branch of the infrastructure has to fit the engine.** The script reads `Build.version` of the engine; `-EngineBranch` overrides it.
  If there is no branch for that version yet, it takes the nearest older one (UE 5.9 works with `UE5.8`).
- **Other devices in the same network**: open `http://<IP of this PC>:8080`. The Windows firewall has to allow node.exe and TimeTorch.exe.
  The access code travels over plain HTTP. In a network you do not trust, put HTTPS in front or switch it off when it is not in use.
- **Gamepad**: works in the browser too. Open the page and press any button of the pad. There are no touch controls for phones.
- **Beyond your own network**: STUN alone often cannot connect, so you need a TURN server.
- **Costs**: each player needs a graphics card (or a server instance) that runs the game. More players at once cost that much more.
- **Delay**: there is a delay between input and picture, usually some ten milliseconds in the same LAN. Driving and shooting feel less direct than on the PC itself.

Official documents: [Pixel Streaming 2 overview](https://dev.epicgames.com/documentation/unreal-engine/pixel-streaming-2-overview-in-unreal-engine),
[getting started](https://dev.epicgames.com/documentation/unreal-engine/getting-started-with-pixel-streaming-in-unreal-engine),
[reference of the arguments](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-pixel-streaming-reference)
