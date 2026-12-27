// Builds the package for Ubuntu (.deb, 64-bit PC) with the browser edition in a window of its own. Runs on Ubuntu: npm ci --ignore-scripts && npm run build
// The program is the one of the Mac app (Mac/main.cjs), the version the one of the Windows game (Config/DefaultGame.ini).
import {execFileSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {chmodSync, cpSync, lstatSync, mkdirSync, readdirSync, readFileSync, renameSync, rmSync, symlinkSync, writeFileSync} from 'node:fs';
import {join} from 'node:path';
import {packager} from '@electron/packager';

const ELECTRON = '45.8.2', here = import.meta.dirname, root = join(here, '..'), work = join(here, 'work'), out = join(here, 'out'); // the same Electron as Mac/build.mjs
const version = readFileSync(join(root, 'Config/DefaultGame.ini'), 'utf8').match(/^ProjectVersion=(\S+)/m)[1];

rmSync(work, {recursive: true, force: true});
rmSync(out, {recursive: true, force: true});
const app = join(work, 'app'), deb = join(work, 'deb'), folder = join(deb, 'opt/time-torch'), about = join(deb, 'usr/share/doc/time-torch');
for (const f of [app, out, join(deb, 'DEBIAN'), join(deb, 'opt'), join(deb, 'usr/bin'), join(deb, 'usr/share/applications'), about]) mkdirSync(f, {recursive: true});
cpSync(join(root, 'site/play'), join(app, 'play'), {recursive: true});
cpSync(join(root, 'Mac/main.cjs'), join(app, 'main.cjs'));
cpSync(join(here, 'icon512.png'), join(app, 'icon.png'));
// desktopName ties the window to its entry in the list of programs, and so to its icon.
writeFileSync(join(app, 'package.json'), JSON.stringify({name: 'time-torch', productName: 'Time Torch', desktopName: 'time-torch.desktop', version, main: 'main.cjs', license: 'Apache-2.0'}));

const [made] = await packager({dir: app, out: work, name: 'Time Torch', executableName: 'time-torch', platform: 'linux', arch: 'x64', electronVersion: ELECTRON, overwrite: true, asar: true, prune: false, appCopyright: 'Copyright 2026 The Time Torch authors'});
renameSync(made, folder);
rmSync(join(folder, 'version'), {force: true});
renameSync(join(folder, 'LICENSE'), join(folder, 'LICENSE.electron.txt'));
cpSync(join(root, 'LICENSE'), join(folder, 'LICENSE.txt'));

symlinkSync('/opt/time-torch/time-torch', join(deb, 'usr/bin/time-torch'));
for (const size of [48, 128, 512]) {
  const icons = join(deb, `usr/share/icons/hicolor/${size}x${size}/apps`);
  mkdirSync(icons, {recursive: true});
  cpSync(join(here, `icon${size}.png`), join(icons, 'time-torch.png'));
}
writeFileSync(join(deb, 'usr/share/applications/time-torch.desktop'), `[Desktop Entry]
Type=Application
Name=Time Torch
Comment=A city heist against the clock
Exec=/opt/time-torch/time-torch
Icon=time-torch
Terminal=false
Categories=Game;ActionGame;
Keywords=heist;maze;battle royale;zombies;
StartupWMClass=time-torch
`);
writeFileSync(join(about, 'copyright'), `Time Torch, https://github.com/lightgo-la/Time-Torch
Copyright 2026 The Time Torch authors
Licensed under the Apache License 2.0: /usr/share/common-licenses/Apache-2.0
The voices, sound effects and music were made with ElevenLabs and are not under that licence; the terms of ElevenLabs apply.
Electron and Chromium, which show the game, come with licences of their own:
/opt/time-torch/LICENSE.electron.txt and /opt/time-torch/LICENSES.chromium.html
`);

// Folders and files as a package wants them. The helper of Chromium's sandbox belongs to root and runs as root: since 24.04 Ubuntu lets
// programs build a sandbox without it only when it knows them, and the game never runs without a sandbox.
let bytes = 0;
const tidy = at => {
  for (const name of readdirSync(at)) {
    const path = join(at, name), s = lstatSync(path);
    if (s.isSymbolicLink()) continue;
    if (s.isDirectory()) { chmodSync(path, 0o755); tidy(path); continue; }
    bytes += s.size;
    chmodSync(path, name === 'chrome-sandbox' ? 0o4755 : name === 'time-torch' || name === 'chrome_crashpad_handler' || /\.so(\.\d+)*$/.test(name) ? 0o755 : 0o644);
  }
};
chmodSync(deb, 0o755);
tidy(deb);
// Before the "|": the names since Ubuntu 24.04, after it those of 22.04.
writeFileSync(join(deb, 'DEBIAN/control'), `Package: time-torch
Version: ${version}
Architecture: amd64
Maintainer: The Time Torch authors <lightgo-la@users.noreply.github.com>
Installed-Size: ${Math.ceil(bytes / 1024)}
Depends: libc6 (>= 2.35), libgtk-3-0t64 | libgtk-3-0, libnss3, libasound2t64 | libasound2, libatspi2.0-0t64 | libatspi2.0-0, libgbm1, libgl1, libegl1, libnotify4, libxss1, libxtst6, xdg-utils
Section: games
Priority: optional
Homepage: https://lightgo-la.github.io/Time-Torch/
Description: A city heist against the clock
 Steal a coin back from a maze that is never the same twice, guarded by
 machines. Your torch slows the world, and the vault clock with it.
 .
 This is the browser edition of Time Torch in a window of its own. It plays
 without a network and needs a graphics card with WebGL 2.
`);
const name = `TimeTorch-${version}-Ubuntu.deb`;
execFileSync('dpkg-deb', ['--root-owner-group', '-Zxz', '--build', deb, join(out, name)], {stdio: 'inherit'});
const sum = createHash('sha256').update(readFileSync(join(out, name))).digest('hex');
writeFileSync(join(out, name + '.sha256'), `${sum}  ${name}\n`);
console.log(name, sum);
