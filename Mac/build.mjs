// Builds "Time Torch.app" for Apple and Intel processors and packs it. Runs on a Mac: npm ci --ignore-scripts && npm run build
// The version is the one of the Windows game (Config/DefaultGame.ini). The app is not notarized: that needs a paid Apple account.
import {execFileSync} from 'node:child_process';
import {createHash} from 'node:crypto';
import {cpSync, mkdirSync, readFileSync, renameSync, rmSync, writeFileSync} from 'node:fs';
import {join} from 'node:path';
import {packager} from '@electron/packager';

const ELECTRON = '45.8.2', here = import.meta.dirname, root = join(here, '..'), work = join(here, 'work'), out = join(here, 'out');
const version = readFileSync(join(root, 'Config/DefaultGame.ini'), 'utf8').match(/^ProjectVersion=(\S+)/m)[1];
const run = (what, ...how) => execFileSync(what, how, {stdio: 'inherit'});

rmSync(work, {recursive: true, force: true});
rmSync(out, {recursive: true, force: true});
const app = join(work, 'app'), icons = join(work, 'icon.iconset');
mkdirSync(app, {recursive: true});
mkdirSync(icons);
mkdirSync(out);
cpSync(join(root, 'site/play'), join(app, 'play'), {recursive: true});
cpSync(join(here, 'main.cjs'), join(app, 'main.cjs'));
writeFileSync(join(app, 'package.json'), JSON.stringify({name: 'time-torch', productName: 'Time Torch', version, main: 'main.cjs', license: 'Apache-2.0'}));
for (const size of [16, 32, 128, 256, 512]) for (const [scale, mark] of [[1, ''], [2, '@2x']]) run('sips', '-z', `${size * scale}`, `${size * scale}`, join(here, 'icon.png'), '--out', join(icons, `icon_${size}x${size}${mark}.png`));
run('iconutil', '-c', 'icns', icons, '-o', join(work, 'icon.icns'));

const [made] = await packager({
  dir: app, out: work, name: 'Time Torch', platform: 'darwin', arch: 'universal', electronVersion: ELECTRON, overwrite: true, asar: true, prune: false,
  icon: join(work, 'icon.icns'), appBundleId: 'io.github.lightgo-la.time-torch', appCategoryType: 'public.app-category.action-games', appCopyright: 'Copyright 2026 The Time Torch authors',
});
// Apple processors start nothing without a signature; this one carries no name.
run('codesign', '--force', '--deep', '--sign', '-', join(made, 'Time Torch.app'));
run('codesign', '--verify', '--deep', '--strict', join(made, 'Time Torch.app'));

const name = `TimeTorch-${version}-Mac`, folder = join(out, name);
renameSync(made, folder);
rmSync(join(folder, 'version'), {force: true});
renameSync(join(folder, 'LICENSE'), join(folder, 'LICENSE.electron.txt'));
cpSync(join(root, 'LICENSE'), join(folder, 'LICENSE.txt'));
cpSync(join(here, 'READ ME.txt'), join(folder, 'READ ME.txt'));
run('ditto', '-c', '-k', '--sequesterRsrc', '--keepParent', folder, join(out, name + '.zip'));
const sum = createHash('sha256').update(readFileSync(join(out, name + '.zip'))).digest('hex');
writeFileSync(join(out, name + '.zip.sha256'), `${sum}  ${name}.zip\n`);
run('plutil', '-extract', 'LSMinimumSystemVersion', 'raw', join(folder, 'Time Torch.app/Contents/Info.plist'));
run('lipo', '-archs', join(folder, 'Time Torch.app/Contents/MacOS/Time Torch'));
console.log(name, sum);
