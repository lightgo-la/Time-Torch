// Starts the finished app and plays for some seconds: node test.mjs [path of the app] [folder for pictures]
// HALF=x86_64 plays the half for Intel processors; Rosetta runs it on an Apple processor. Rosetta translates the program
// while it runs, so that half gets more time for the same checks.
// On Ubuntu it starts the installed package. The machines of GitHub have no graphics processor there: SOFTWARE=1 lets the processor draw, with more time as well.
// One picture can take more than a minute there. Chromium takes that for a graphics process that hangs and ends it (exit code 512), so its watchdog is off in that case.
import {spawn} from 'node:child_process';
import {existsSync, mkdirSync, readdirSync, writeFileSync} from 'node:fs';
import {join} from 'node:path';

const linux = process.platform === 'linux', out = join(process.cwd(), 'out'), found = existsSync(out) && readdirSync(out).find(n => /-Mac$/.test(n)) || '';
const app = process.argv[2] || (linux ? '/usr/bin/time-torch' : join(out, found, 'Time Torch.app')), pictures = process.argv[3] || join(out, 'pictures'), wait = ms => new Promise(r => setTimeout(r, ms));
const half = process.env.HALF, slow = half || process.env.SOFTWARE, program = linux ? app : join(app, 'Contents/MacOS/Time Torch');
const options = ['--remote-debugging-port=9400', ...(process.env.SOFTWARE ? ['--use-angle=swiftshader', '--enable-unsafe-swiftshader', '--disable-gpu-watchdog'] : [])];
mkdirSync(pictures, {recursive: true});
const game = half ? spawn('arch', ['-' + half, program, ...options], {stdio: 'inherit'}) : spawn(program, options, {stdio: 'inherit'});
let failed = 0;
const check = (what, good, more = '') => { console.log(good ? 'ok  ' : 'FAIL', what, more); if (!good) ++failed; };
const stop = setTimeout(() => { console.log('FAIL too slow'); game.kill(); process.exit(1); }, slow ? 840000 : 300000);

let target;
for (let k = 0; k < 240 && !target; ++k) { await wait(500); try { target = (await (await fetch('http://127.0.0.1:9400/json')).json()).find(t => t.type === 'page' && t.url.startsWith('timetorch:')); } catch {} }
check('the window opens', !!target, target?.url);
if (!target) { game.kill(); process.exit(1); }
const socket = new WebSocket(target.webSocketDebuggerUrl), answers = new Map(), errors = [];
await new Promise(r => { socket.onopen = r; });
let last = 0;
const call = (method, params = {}) => new Promise(r => { answers.set(++last, r); socket.send(JSON.stringify({id: last, method, params})); });
socket.onmessage = ({data}) => {
  const m = JSON.parse(data);
  if (m.id) { answers.get(m.id)?.(m); answers.delete(m.id); }
  else if (m.method === 'Runtime.exceptionThrown') errors.push(m.params.exceptionDetails.exception?.description);
  else if (m.method === 'Runtime.consoleAPICalled' && m.params.type === 'error') errors.push(m.params.args.map(a => a.value || a.description).join(' '));
};
const evaluate = async expression => { const r = (await call('Runtime.evaluate', {expression, awaitPromise: true, returnByValue: true, userGesture: true})).result; if (r.exceptionDetails) errors.push(r.exceptionDetails.exception?.description); return r.result?.value; };
// Keeps a picture of the window, and looks whether there is something on it: how many of 4096 possible colours, and how bright.
const picture = async (name, colours) => {
  const {data} = (await call('Page.captureScreenshot', {format: 'png'})).result;
  writeFileSync(join(pictures, name + '.png'), Buffer.from(data, 'base64'));
  const [n, light] = await evaluate(`(async () => {
    const i = new Image(); i.src = 'data:image/png;base64,${data}'; await i.decode();
    const c = Object.assign(document.createElement('canvas'), {width: 320, height: 200}).getContext('2d'); c.drawImage(i, 0, 0, 320, 200);
    const p = c.getImageData(0, 0, 320, 200).data, seen = new Set(); let sum = 0;
    for (let k = 0; k < p.length; k += 4) { seen.add((p[k] >> 4) << 8 | (p[k + 1] >> 4) << 4 | p[k + 2] >> 4); sum += p[k] + p[k + 1] + p[k + 2]; }
    return [seen.size, sum / (p.length / 4 * 3)];
  })()`) || [0, 0];
  check('something is on the picture ' + name, n >= colours && light > 5 && light < 250, `${n} colours, brightness ${light.toFixed(0)}`);
};
const press = async label => {
  const at = await evaluate(`(() => { const b = [...document.querySelectorAll('.item')].find(b => b.textContent.startsWith(${JSON.stringify(label)})); if (!b) return null; b.scrollIntoView({block: 'center'}); const r = b.getBoundingClientRect(); return {x: r.x + 60, y: r.y + r.height / 2}; })()`);
  if (!at) { check('a line ' + label, false); return; }
  for (const type of ['mousePressed', 'mouseReleased']) await call('Input.dispatchMouseEvent', {type, ...at, button: 'left', clickCount: 1});
};
// Asks until the answer is yes, or the time is up.
const until = async (expression, seconds) => { for (const end = Date.now() + (slow ? 60 : seconds) * 1000; ;) { if (await evaluate(expression)) return true; if (Date.now() > end) return false; await wait(250); } };
const key = async (code, text) => { for (const type of ['keyDown', 'keyUp']) await call('Input.dispatchKeyEvent', {type, code, key: text, text: type === 'keyDown' ? text : undefined}); };
for (const domain of ['Runtime', 'Page']) await call(domain + '.enable');

check('the first page asks for the age', await evaluate(`new Promise(r => { let k = 0; const t = setInterval(() => { if (/YEAR OF BIRTH/.test(document.getElementById('page').innerText) || ++k > 60) { clearInterval(t); r(k <= 60); } }, 500); })`));
await picture('1_age', 8);
// With #test the page lets a test look into the game.
await evaluate(`localStorage.setItem('time-torch', JSON.stringify({audience: 'oldEnough', region: 'US', warned: true, chosen: true, taught: true, level: 5, name: 'Test', game: 'heist', rivals: 50}))`);
// The new address has to be there before the page is loaded again, or it comes back without #test.
await evaluate(`location.hash = 'test'`);
for (let k = 0; k < 20 && await evaluate('location.hash') !== '#test'; ++k) await wait(250);
await wait(500);
await call('Page.reload');
await wait(4000);
for (let k = 0; k < 120 && !await evaluate(`!!window.timeTorch && document.querySelectorAll('.item').length > 0`); ++k) await wait(500);
check('the page lets the test look into the game', await evaluate('!!window.timeTorch'), await evaluate('location.href'));
check('settings are remembered', await evaluate(`timeTorch.state.name`) === 'Test');
console.log('    ' + await evaluate(`(() => { const g = document.createElement('canvas').getContext('webgl2'), i = g && g.getExtension('WEBGL_debug_renderer_info'); return navigator.userAgent + ' | ' + (g ? i ? g.getParameter(i.UNMASKED_RENDERER_WEBGL) : 'WebGL 2' : 'no WebGL 2'); })()`));
await picture('2_title', 60);
await press('START IN THE CITY');
for (let k = 0; k < 60 && await evaluate('timeTorch.mode') !== 'play'; ++k) await wait(500);
await wait(2000);
check('the game runs', await evaluate('timeTorch.mode') === 'play', await evaluate('timeTorch.mode'));
check('the mouse belongs to the game', await until(`document.pointerLockElement === document.getElementById('view')`, 3));
const before = await evaluate('timeTorch.game.real'), begun = Date.now(), patience = slow ? 150000 : 3000; // without a graphics card one picture takes 4 to 7 seconds, and a second of the game needs ten
let passed = 0;
while (passed < 1 && Date.now() - begun < patience) { await wait(500); passed = await evaluate('timeTorch.game.real') - before; }
check('time goes on', passed >= 1, `${passed.toFixed(1)} s in ${((Date.now() - begun) / 1000).toFixed(1)} s`);
await picture('3_city', 60);
check('sound can be read', await evaluate(`fetch('sound/B_Down1.mp3').then(r => r.arrayBuffer()).then(b => new OfflineAudioContext(1, 1, 44100).decodeAudioData(b)).then(b => b.duration > 0, () => false)`));
await key('KeyV', 'v');
await wait(1500);
check('a photo can be taken', await until(`/^TAKE A PHOTO/.test(document.getElementById('page').innerText)`, 3));
await picture('4_photo', 60);
check('no errors', !errors.length, errors.slice(0, 5).join('\n'));
clearTimeout(stop);
game.kill();
console.log(failed ? `${failed} failed` : 'all well');
process.exit(failed ? 1 : 0);
