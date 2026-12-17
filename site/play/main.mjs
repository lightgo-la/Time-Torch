// The browser edition of Time Torch: menus, input, display and the loop. The rules are in game.mjs, the picture in render.mjs.
import {REGIONS} from './data.mjs';
import {LEVELS, JOBS, WEAPONS, RANKS, CELL, CHAPTERS, DX, DY, audienceFor, jobFor, linesFor} from './rules.mjs';
import {Game, LESSONS} from './game.mjs';
import {Renderer} from './render.mjs';
import {Sound} from './audio.mjs';

const $ = id => document.getElementById(id);
const canvas = $('view'), hud = $('hud'), menu = $('menu'), page = $('page'), sound = new Sound();
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const time = s => `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, '0')}`;
const safe = t => String(t).replace(/[&<>"]/g, c => `&#${c.charCodeAt(0)};`);

// ---- what is remembered, on this device only ---------------------------------------------------

const KEY = 'time-torch';
const state = {audience: '', warned: false, level: 0, explorer: false, volume: 0.8, speed: 1, invert: false, calm: matchMedia('(prefers-reduced-motion: reduce)').matches, taught: false, best: {}, run: null};
try { Object.assign(state, JSON.parse(localStorage.getItem(KEY) || '{}')); } catch { /* private window: nothing is remembered */ }
state.level = clamp(Math.trunc(Number(state.level) || 0), 0, LEVELS.length - 1);
const save = () => { try { localStorage.setItem(KEY, JSON.stringify(state)); } catch { /* as above */ } };
const isExplorer = () => state.audience !== 'oldEnough' || state.explorer;

let renderer, game, mode = 'menu', dead = false, pausedAt = 0;

// ---- pages -------------------------------------------------------------------------------------

const FLASH = 'Flashing lights can trigger seizures in people with photosensitive epilepsy. If you or somebody in your family ever had one, ask a doctor before you play.';
let back = null;
/** buttons: [text, action] */
function show(html, {deep = false, escape = null} = {}) {
  page.innerHTML = html;
  menu.hidden = false;
  menu.className = deep ? 'deep' : '';
  menu.scrollTop = 0;
  back = escape;
  const first = page.querySelector('[data-first]') || page.querySelector('button');
  if (first) first.focus({focusVisible: false, preventScroll: true});
}
const on = actions => { for (const [id, action] of Object.entries(actions)) { const b = $(id); if (b) b.onclick = () => { sound.start(); sound.event({type: 'click'}); action(); }; } };

function agePage() {
  const language = (navigator.language || '').toUpperCase(), guess = REGIONS.find(r => r.code === (language.split('-')[1] || '')) || REGIONS[REGIONS.length - 1];
  show(`<h2>Before you start</h2>
    <p>Please enter your year of birth. It decides which version of the game you see.</p>
    <form id="ageForm"><div class="field">
      <label for="year">Year of birth</label><input id="year" data-first type="number" inputmode="numeric" min="1900" max="2100" placeholder="YYYY" autocomplete="off" required>
      <label for="region">Where you live</label><select id="region">${REGIONS.map((r, k) => `<option value="${k}"${r === guess ? ' selected' : ''}>${safe(r.name)}</option>`).join('')}</select>
    </div>
    <p class="dim" id="ageNote"></p>
    <div class="row"><button class="main" type="submit">Continue</button></div></form>
    <p class="dim">The year is not stored or sent anywhere. The game only remembers the resulting age group on this device.</p>`, {deep: true});
  const note = () => { const r = REGIONS[$('region').value]; $('ageNote').textContent = `The author recommends the full game from ${r.age} years (${r.name}). This is not an official rating. Younger players get the same mazes without weapons and machines.`; };
  $('region').onchange = note;
  note();
  $('ageForm').onsubmit = e => {
    e.preventDefault();
    sound.start();
    const group = audienceFor(Number($('year').value), new Date().getFullYear(), REGIONS[$('region').value]);
    if (group === 'unknown') { $('ageNote').textContent = 'Please enter the four digits of your year of birth.'; $('year').focus(); return; }
    state.audience = group;
    save();
    title();
  };
}

function title() {
  if (!state.audience) { agePage(); return; }
  mode = 'menu';
  hud.hidden = true;
  if (!state.warned) {
    show(`<h2>Flashing lights</h2><p>${FLASH}</p>
      <div class="field"><label for="calm">Calm effects: no muzzle flashes, softer torch</label><input id="calm" type="checkbox"${state.calm ? ' checked' : ''}></div>
      <div class="row"><button id="go" class="main" data-first>Continue</button></div>`, {deep: true});
    on({go: () => { state.calm = $('calm').checked; state.warned = true; save(); title(); }});
    return;
  }
  const run = state.run && state.run.explorer === isExplorer() ? state.run : null;
  show(`<h1>Time Torch</h1><p>Burn a little time. Bring the coin home.</p>
    <p id="turn" class="warn">Turn the phone sideways to play.</p>
    <div class="list">
      ${run ? `<button id="go" data-first>Continue: vault ${run.vault}, ${LEVELS[run.level].name}</button>` : ''}
      <button id="new"${run ? '' : ' data-first'}>${run ? 'New game' : 'Play'}</button>
      <button id="set">Settings</button>
      <button id="keys">Controls</button>
      <button id="about">About this edition</button>
    </div>
    <p class="dim">Browser edition: the vault mazes of the game. The open city, cars and police are in the <a href="../">free Windows version</a>.</p>`);
  on({go: () => start(run), new: levels, set: () => settings(title), keys: () => controls(title), about});
}

function levels() {
  const tiers = ['Beginner', 'Normal', 'Hard', 'Very Hard', 'Master'], young = state.audience !== 'oldEnough';
  show(`<h2>Choose a level</h2>
    <div class="levels" role="group" aria-label="Levels">${tiers.map((t, i) => `<span>${t}</span>` + [0, 1, 2, 3, 4].map(k => { const n = i * 5 + k, b = state.best[n]; return `<button data-level="${n}" aria-label="${LEVELS[n].name}" aria-pressed="${n === state.level}">${k + 1}<small>${b ? RANKS[b.rank] : ''}</small></button>`; }).join('')).join('')}</div>
    <p id="levelText"></p>
    <div class="row"><input id="explorer" type="checkbox"${isExplorer() ? ' checked' : ''}${young ? ' disabled' : ''}><label for="explorer">Explorer mode: no weapons and no machines, only you and the clock</label></div>
    <div class="row"><button id="play" class="main" data-first>Start</button><button id="back">Back</button></div>`, {escape: title});
  const text = () => {
    const L = LEVELS[state.level], b = state.best[state.level];
    $('levelText').innerHTML = `<b>${L.name}</b><br>${$('explorer').checked ? `Level ${state.level + 1} of 25: a maze of ${L.cells} x ${L.cells}, against the clock.` : safe(L.text)}${b ? `<br>Best result: ${RANKS[b.rank]}, ${b.score} points` : ''}`;
  };
  for (const b of page.querySelectorAll('[data-level]')) b.onclick = () => {
    state.level = Number(b.dataset.level);
    page.querySelectorAll('[data-level]').forEach(o => o.setAttribute('aria-pressed', o === b));
    sound.start(); sound.event({type: 'click'});
    text();
  };
  $('explorer').onchange = text;
  text();
  on({play: () => { if (!young) state.explorer = $('explorer').checked; start(null); }, back: title});
}

function settings(from) {
  show(`<h2>Settings</h2><div class="field">
      <label for="volume">Volume</label><input id="volume" data-first type="range" min="0" max="1" step="0.05" value="${state.volume}">
      <label for="speed">Turning speed</label><input id="speed" type="range" min="0.2" max="3" step="0.05" value="${state.speed}">
      <label for="invert">Invert up and down</label><input id="invert" type="checkbox"${state.invert ? ' checked' : ''}>
      <label for="calm">Calm effects</label><input id="calm" type="checkbox"${state.calm ? ' checked' : ''}>
    </div>
    <p class="dim">Calm effects: no muzzle flashes and a softer torch. ${FLASH}</p>
    <div class="row"><button id="back" class="main">Back</button><button id="forget">Delete saved data</button></div>`, {deep: mode === 'pause', escape: from});
  $('volume').oninput = e => { state.volume = Number(e.target.value); sound.start(); sound.setVolume(state.volume); };
  $('volume').onchange = () => { sound.event({type: 'pickup'}); save(); };
  $('speed').oninput = e => { state.speed = Number(e.target.value); save(); };
  $('invert').onchange = e => { state.invert = e.target.checked; save(); };
  $('calm').onchange = e => { state.calm = e.target.checked; save(); };
  let sure = false;
  on({back: from, forget: () => {
    if (!sure) { sure = true; $('forget').textContent = 'Really delete level results and settings?'; return; }
    try { localStorage.removeItem(KEY); } catch { /* nothing was saved */ }
    location.reload();
  }});
}

const CONTROLS = [['Time Torch', 'Hold <kbd>Q</kbd>', 'Hold B'], ['Walk, run', '<kbd>W</kbd> <kbd>A</kbd> <kbd>S</kbd> <kbd>D</kbd>, <kbd>Shift</kbd>', 'Left stick, click it'], ['Look', 'Mouse or arrow keys', 'Right stick'],
  ['Aim, fire', 'Right, left mouse button', 'LT, RT'], ['Reload', '<kbd>R</kbd>', 'X'], ['Change weapon', '<kbd>1</kbd> to <kbd>4</kbd>, mouse wheel', 'LB, RB'], ['Menu', '<kbd>Esc</kbd> or <kbd>P</kbd>', 'Start']];
function controls(from) {
  show(`<h2>Controls</h2><table><tr><th></th><th>Keyboard, mouse</th><th>Gamepad</th></tr>${CONTROLS.map(r => `<tr>${r.map(c => `<td>${c}</td>`).join('')}</tr>`).join('')}</table>
    <p>Touch screen: drag on the left to walk, on the right to look. Buttons light the torch and fire.</p>
    <p>While the torch burns, the world slows to a third and you hardly do. The vault clock counts world time.</p>
    <div class="row"><button id="back" class="main">Back</button></div>`, {deep: mode === 'pause', escape: from});
  on({back: from});
}
function about() {
  show(`<h2>About this edition</h2>
    <p>This page has the vault mazes of Time Torch: the same 25 levels, jobs, guard machines and scores as the Windows version. Both are tested to build exactly the same mazes.</p>
    <p>It is a separate program in JavaScript and WebGL, without Unreal Engine and without any content of Epic Games. The open city, cars and police are only in the <a href="../">Windows version</a>.</p>
    <p>No image, sound or model file is loaded: the surfaces, figures and sounds are calculated. One developer directed one AI agent, Claude Code, which wrote the code.</p>
    <p>No account, no cookies, no tracking. Settings and results stay in this browser.</p>
    <p class="dim">Copyright 2026 The Time Torch authors. <a href="https://github.com/lightgo-la/Time-Torch">Source code</a> under the Apache License 2.0. All people and places are invented. The Bitcoin in the story is only a prop.</p>
    <div class="row"><button id="back" class="main" data-first>Back</button></div>`, {escape: title});
  on({back: title});
}
function pause() {
  if (mode !== 'play') return;
  mode = 'pause';
  pausedAt = performance.now();
  release();
  sound.pause();
  hud.hidden = true;
  pausePage();
}
function pausePage() {
  show(`<h2>Paused</h2><p>Vault ${game.vault}: ${game.job.name}. ${LEVELS[game.level].name}${game.explorer ? ', explorer mode' : ''}.</p>
    <div class="list"><button id="go" data-first>Continue</button><button id="again"${game.state === 'complete' ? ' disabled' : ''}>Start this vault again</button><button id="set">Settings</button><button id="keys">Controls</button><button id="quit">Back to the title</button></div>`, {deep: true, escape: resume});
  on({go: resume, again: () => { game.restart(); resume(); }, set: () => settings(pausePage), keys: () => controls(pausePage), quit: () => { release(); setStage(); title(); }});
}
function resume() {
  mode = 'play';
  menu.hidden = true;
  hud.hidden = false;
  sound.start();
  clearInput();
  canvas.focus();
  if (!touch.used) lock();
}
function trouble(text) {
  dead = true;
  mode = 'menu';
  hud.hidden = true;
  show(`<h1>Time Torch</h1><p>${safe(text)}</p><p>The game needs a current browser with WebGL 2 and a graphics card. There is also a <a href="../">Windows version</a>.</p><div class="row"><button id="again" class="main">Try again</button></div>`, {deep: true});
  on({again: () => location.reload()});
}

// ---- a run -------------------------------------------------------------------------------------

function start(run) {
  const explorer = isExplorer();
  const seed = run ? run.seed : (crypto.getRandomValues(new Uint32Array(1))[0] || 1);
  if (run) state.level = run.level;
  game = new Game({level: state.level, vault: run ? run.vault : 1, seed, explorer, lesson: state.taught ? LESSONS.length : 0});
  if (run) game.total = run.total || 0;
  remember();
  look.yaw = 0; look.pitch = -0.08;
  radio.queue = [];
  radio.until = 0;
  messageUntil = resultUntil = 0;
  $('result').classList.remove('show');
  resume();
  say(game.vault === 1 ? linesFor('intro', 1, explorer) : linesFor('vaultOpen', game.vault, explorer), true);
  if (game.vault === 1) say(linesFor('vaultOpen', 1, explorer));
}
const remember = () => { state.run = {level: game.level, vault: game.vault, seed: game.seed, explorer: game.explorer, total: game.total}; save(); };

/** The picture behind the title. */
function setStage() {
  game = new Game({level: 5, seed: 4, vault: 1});
  const p = game.player;
  Object.assign(p, {x: -5.6, y: -0.6, face: Math.PI + 0.55, pitch: 0, shotAt: -9, combat: true, weapon: 3});
  const pose = (m, x, y, yaw) => Object.assign(m, {x, y, yaw, aiming: false, hunting: true, speed: 0});
  const boss = game.machines.find(m => m.type === 4), others = game.machines.filter(m => m !== boss);
  pose(boss, -0.9, 0.05, Math.PI);
  pose(others[0], -1.3, -3.6, Math.PI - 0.3);
  pose(others[1], -1.5, 3.4, Math.PI + 0.3);
}
function stageLook() {
  const t = performance.now() / 1000 * (state.calm ? 0 : 1), wide = innerWidth / innerHeight, a = Math.sin(t * 0.13) * 0.05;
  const eye = [-9.3, -0.6 + Math.sin(t * 0.1) * 0.12, 1.42], yaw = (wide > 1.2 ? -0.30 : 0) + a * 0.4, pitch = 0.07, c = Math.cos(yaw), s = Math.sin(yaw), cp = Math.cos(pitch), sp = Math.sin(pitch);
  return {eye, forward: [c * cp, s * cp, sp], right: [-s, c, 0], up: [-c * sp, -s * sp, cp], fov: 52};
}

// ---- input -------------------------------------------------------------------------------------

const look = {yaw: 0, pitch: -0.08}, keys = new Set(), mouse = {fire: false, aim: false, tapped: false, wheel: 0};
const touch = {used: false, stick: null, view: null, x: 0, y: 0, torch: false, fire: false, gun: false};
let wantWeapon = -1, wantReload = false, padBefore = [], usingPad = false;
const clearInput = () => { keys.clear(); Object.assign(mouse, {fire: false, aim: false, tapped: false, wheel: 0}); Object.assign(touch, {stick: null, view: null, x: 0, y: 0, torch: false, fire: false}); document.querySelectorAll('#touch .on').forEach(b => b.classList.remove('on')); $('stick').style.opacity = 0; };
const locked = () => document.pointerLockElement === canvas;
function lock() {
  if (!canvas.requestPointerLock || locked()) return;
  // Refused shortly after Esc: the next click on the picture asks again.
  try { const p = canvas.requestPointerLock(); if (p && p.catch) p.catch(() => {}); } catch { /* the mouse also works without */ }
}
const release = () => { clearInput(); if (locked()) document.exitPointerLock(); };
let wasLocked = false;
document.addEventListener('pointerlockchange', () => { if (wasLocked && !locked() && mode === 'play') pause(); wasLocked = locked(); });
const turnBy = (dx, dy) => { look.yaw += dx; look.pitch = clamp(look.pitch - dy * (state.invert ? -1 : 1), -1.2, 1.1); };

addEventListener('keydown', e => {
  if (mode !== 'play') {
    // The same Esc that freed the mouse must not close the menu again.
    if (e.code === 'Escape' && back && !e.repeat && performance.now() - pausedAt > 300) { e.preventDefault(); back(); }
    if ((e.code === 'ArrowDown' || e.code === 'ArrowUp') && !menu.hidden && !/INPUT|SELECT/.test(document.activeElement.tagName)) { e.preventDefault(); step(e.code === 'ArrowDown' ? 1 : -1); }
    return;
  }
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  usingPad = false;
  if (/^(Space|Arrow|Key[A-Z]$|Digit|Tab|Shift|Quote|Slash)/.test(e.code)) e.preventDefault();
  if (e.repeat) return;
  keys.add(e.code);
  if (/^Digit[1-4]$/.test(e.code)) wantWeapon = Number(e.code[5]) - 1;
  if (e.code === 'KeyR') wantReload = true;
  if (e.code === 'Escape' || e.code === 'KeyP') pause();
});
addEventListener('keyup', e => keys.delete(e.code));
canvas.addEventListener('mousedown', e => {
  if (mode !== 'play' || touch.used) return;
  e.preventDefault();
  usingPad = false;
  sound.start();
  if (!locked()) { lock(); if (canvas.requestPointerLock && !canvas.dataset.tried) { canvas.dataset.tried = 1; return; } }
  if (e.button === 0) mouse.fire = mouse.tapped = true;
  if (e.button === 2) mouse.aim = true;
});
addEventListener('mouseup', e => { if (e.button === 0) mouse.fire = false; if (e.button === 2) mouse.aim = false; });
addEventListener('mousemove', e => {
  if (mode !== 'play' || touch.used) return;
  // Some systems report a jump when the mouse is caught.
  if (Math.abs(e.movementX) > 600 || Math.abs(e.movementY) > 600) return;
  const k = 0.0022 * state.speed * (mouse.aim ? 0.6 : 1);
  turnBy(e.movementX * k, e.movementY * k);
});
addEventListener('wheel', e => { if (mode === 'play') mouse.wheel = Math.sign(e.deltaY); }, {passive: true});
addEventListener('contextmenu', e => { if (mode === 'play') e.preventDefault(); });
addEventListener('blur', () => { clearInput(); if (mode === 'play' && !location.hash.includes('test')) pause(); });
document.addEventListener('visibilitychange', () => { if (document.hidden) pause(); });

const fingers = new Map();
canvas.addEventListener('touchstart', e => {
  if (mode !== 'play') return;
  e.preventDefault();
  for (const t of e.changedTouches) {
    const left = t.clientX < innerWidth * 0.45;
    if (left && touch.stick === null) {
      touch.stick = t.identifier;
      fingers.set(t.identifier, {x: t.clientX, y: t.clientY});
      Object.assign($('stick').style, {left: t.clientX + 'px', top: t.clientY + 'px', opacity: 1});
      $('stick').firstElementChild.style.transform = '';
    } else if (touch.view === null) { touch.view = t.identifier; fingers.set(t.identifier, {x: t.clientX, y: t.clientY}); }
  }
}, {passive: false});
canvas.addEventListener('touchmove', e => {
  e.preventDefault();
  for (const t of e.changedTouches) {
    const f = fingers.get(t.identifier);
    if (!f) continue;
    const dx = t.clientX - f.x, dy = t.clientY - f.y;
    if (t.identifier === touch.stick) {
      const l = Math.hypot(dx, dy), k = Math.min(1, 52 / (l || 1));
      touch.x = dx * k / 52; touch.y = -dy * k / 52;
      touch.run = l > 74;
      $('stick').firstElementChild.style.transform = `translate(${dx * k}px,${dy * k}px)`;
    } else if (t.identifier === touch.view) { turnBy(dx * 0.0055 * state.speed, dy * 0.0045 * state.speed); f.x = t.clientX; f.y = t.clientY; }
  }
}, {passive: false});
const lift = e => {
  for (const t of e.changedTouches) {
    fingers.delete(t.identifier);
    if (t.identifier === touch.stick) { touch.stick = null; touch.x = touch.y = 0; touch.run = false; $('stick').style.opacity = 0; }
    if (t.identifier === touch.view) touch.view = null;
  }
};
canvas.addEventListener('touchend', lift);
canvas.addEventListener('touchcancel', lift);
addEventListener('touchstart', () => { if (!touch.used) { touch.used = true; document.body.classList.add('touch'); $('touch').hidden = false; } }, {passive: true, capture: true});
for (const [id, name] of [['tTorch', 'torch'], ['tFire', 'fire'], ['tGun', 'gun'], ['tMenu', 'menu']]) {
  const b = $(id);
  b.addEventListener('touchstart', e => { e.preventDefault(); if (name === 'menu') pause(); else { touch[name] = true; b.classList.add('on'); } }, {passive: false});
  for (const type of ['touchend', 'touchcancel']) b.addEventListener(type, e => { e.preventDefault(); if (name !== 'gun') touch[name] = false; b.classList.remove('on'); }, {passive: false});
}

/** Moves through the buttons of a page. */
function step(by) {
  const all = [...page.querySelectorAll('button:not(:disabled),input:not(:disabled),select,a')], k = all.indexOf(document.activeElement);
  if (all.length) all[(k + by + all.length) % all.length].focus();
}
function readPad(dt) {
  const pad = [...(navigator.getGamepads ? navigator.getGamepads() : [])].find(p => p && p.connected && p.mapping === 'standard'), out = {x: 0, y: 0};
  if (!pad) return out;
  const b = pad.buttons.map(k => k.pressed || k.value > 0.4), hit = k => b[k] && !padBefore[k], dead2 = v => Math.abs(v) < 0.16 ? 0 : (v - Math.sign(v) * 0.16) / 0.84;
  if (b.some(Boolean) || pad.axes.some(a => Math.abs(a) > 0.4)) usingPad = true;
  if (mode === 'play') {
    Object.assign(out, {x: dead2(pad.axes[0]), y: -dead2(pad.axes[1]), torch: b[1], aim: b[6], fire: b[7], run: b[10]});
    const k = 2.9 * state.speed * dt * (b[6] ? 0.5 : 1), rx = dead2(pad.axes[2]), ry = dead2(pad.axes[3]);
    turnBy(rx * Math.abs(rx) * k, ry * Math.abs(ry) * k * 0.75);
    if (hit(2)) wantReload = true;
    if (hit(4)) mouse.wheel = -1;
    if (hit(5)) mouse.wheel = 1;
    if (hit(9)) pause();
  } else if (!menu.hidden) {
    if (hit(13)) step(1);
    if (hit(12)) step(-1);
    if (hit(0) && document.activeElement && page.contains(document.activeElement)) document.activeElement.click();
    if (hit(1) && back) back();
    if (hit(9) && mode === 'pause') resume();
  }
  padBefore = b;
  return out;
}
/** Turns a little towards a machine near the middle of the picture; only for thumbs. */
function assist(dt, strength) {
  let best = null, least = 0.34;
  for (const m of game.machines) {
    if (m.dead) continue;
    const dx = m.x - game.cam.x, dy = m.y - game.cam.y, d = Math.hypot(dx, dy), off = Math.atan2(Math.sin(Math.atan2(dy, dx) - look.yaw), Math.cos(Math.atan2(dy, dx) - look.yaw));
    if (d > 32 || Math.abs(off) > least || !game.walls.sees(game.player.x, game.player.y, 1.5, m.x, m.y, 1.1 * m.size)) continue;
    least = Math.abs(off);
    best = {off, pitch: Math.atan2(1.1 * m.size - game.cam.z, d)};
  }
  if (!best) return;
  const k = Math.min(1, strength * dt);
  look.yaw += best.off * k;
  look.pitch += (best.pitch - look.pitch) * k;
}
function readInput(dt) {
  const pad = readPad(dt), k = c => keys.has(c) ? 1 : 0;
  turnBy((k('ArrowRight') - k('ArrowLeft')) * 2.2 * state.speed * dt, (k('ArrowDown') - k('ArrowUp')) * (state.invert ? -1 : 1) * 1.3 * state.speed * dt);
  const p = game.player;
  let weapon = wantWeapon;
  if (mouse.wheel || touch.gun) { const by = mouse.wheel || 1; for (let n = 1; n <= 4; ++n) { const w = (p.weapon + by * n + 8) % 4; if (p.owned[w]) { weapon = w; break; } } }
  const fire = mouse.fire || mouse.tapped || pad.fire || touch.fire;
  if (touch.fire) assist(dt, 11); else if (pad.aim || pad.fire) assist(dt, 4);
  const out = {forward: k('KeyW') - k('KeyS') + pad.y + touch.y, right: k('KeyD') - k('KeyA') + pad.x + touch.x, yaw: look.yaw, pitch: look.pitch, weapon, reload: wantReload,
    sprint: k('ShiftLeft') || k('ShiftRight') || pad.run || touch.run, torch: k('KeyQ') || pad.torch || touch.torch, aim: mouse.aim || pad.aim || touch.fire, fire, assist: touch.fire};
  mouse.tapped = false; mouse.wheel = 0; touch.gun = false; wantWeapon = -1; wantReload = false;
  return out;
}

// ---- display -----------------------------------------------------------------------------------

const radio = {queue: [], until: 0};
let messageUntil = 0, resultUntil = 0, hitUntil = 0, hurtUntil = 0, hurtFrom = 0;
function say(lines, interrupt) { if (interrupt) { radio.queue = []; radio.until = 0; } radio.queue.push(...lines); }
const write = (id, text) => { const e = typeof id === 'string' ? $(id) : id; if (e.textContent !== text) e.textContent = text; };

function handle(e) {
  renderer.event(e);
  sound.event(e, {x: game.cam.x, y: game.cam.y, yaw: look.yaw});
  switch (e.type) {
    case 'message': write('message', e.text); $('message').className = e.tone; messageUntil = game.real + e.seconds; break;
    case 'radio': say(e.lines, e.interrupt); break;
    case 'hit': hitUntil = game.real + (e.killed ? 0.3 : 0.12); $('hitMark').className = e.killed ? 'kill' : ''; break;
    case 'hurt': hurtUntil = game.real + 1; hurtFrom = e.from; if (navigator.vibrate && touch.used) navigator.vibrate(40); break;
    case 'turn': look.yaw = e.yaw; look.pitch = e.pitch; break;
    case 'taught': state.taught = true; save(); break;
    case 'maze': remember(); resultUntil = Math.min(resultUntil, game.real + 2); break;
    case 'secured': {
      const b = state.best[e.level];
      if (!game.explorer && (!b || e.score > b.score)) state.best[e.level] = {score: e.score, rank: Math.max(e.rank, b ? b.rank : 0)};
      else if (!game.explorer && e.rank > b.rank) b.rank = e.rank;
      save();
      $('result').innerHTML = `<span class="rank">${RANKS[e.rank]}</span><h2>Vault ${e.vault} secured</h2><p>${safe(jobFor(e.vault).name)}, ${LEVELS[e.level].name}</p><dl><dt>Time</dt><dd>${time(e.seconds)}</dd><dt>Good time</dt><dd>${time(e.par)}</dd>${e.crew ? `<dt>Machines down</dt><dd>${e.sent} of ${e.crew}</dd>` : ''}<dt>Rewinds</dt><dd>${e.rewinds}</dd><dt>Score</dt><dd>${e.score}</dd>${e.vault > 1 ? `<dt>All vaults</dt><dd>${game.total}</dd>` : ''}</dl>${e.vault === CHAPTERS ? '<p style="margin-top:.8em">You finished the story. The vaults keep opening.</p>' : ''}`;
      resultUntil = game.real + 9;
      break;
    }
  }
}

const mapContext = $('map').getContext('2d');
function drawMap() {
  const g = mapContext, W = 440, p = game.player, m = game.maze, half = 45, k = W / 2 / half, X = y => W / 2 + (y - p.y) * k, Y = x => W / 2 - (x - p.x) * k;
  g.clearRect(0, 0, W, W);
  g.fillStyle = '#0c0f15';
  g.fillRect(0, 0, W, W);
  g.fillStyle = '#262c38';
  g.fillRect(X(-18), Y(0), 36 * k, 17 * k);
  g.strokeStyle = '#59606f';
  g.lineWidth = 2;
  g.strokeRect(X(m.minY), Y(m.size * CELL), m.size * CELL * k, m.size * CELL * k);
  const from = m.at(clamp(p.x - half, 0.1, m.size * CELL - 0.1), clamp(p.y - half, m.minY + 0.1, -m.minY - 0.1)), to = m.at(clamp(p.x + half, 0.1, m.size * CELL - 0.1), clamp(p.y + half, m.minY + 0.1, -m.minY - 0.1)), s = CELL * k;
  g.fillStyle = '#515b70';
  for (let i = m.i(from); i <= m.i(to); ++i) for (let j = m.j(from); j <= m.j(to); ++j) {
    const c = m.cell(i, j);
    if (!game.seen[c]) continue;
    const x = X(m.y(c)), y = Y(m.x(c)), w = s * 0.36;
    g.fillRect(x - w, y - w, 2 * w, 2 * w);
    for (let d = 0; d < 4; ++d) if (m.isOpen(c, d)) g.fillRect(x - w + DY[d] * s * 0.25, y - w - DX[d] * s * 0.25, 2 * w, 2 * w);
  }
  const mark = (x, y, color, size, shape) => {
    let a = X(y), b = Y(x);
    const e = 15, ex = clamp(a, e, W - e), ey = clamp(b, e, W - e);
    g.fillStyle = color;
    g.beginPath();
    if (shape === 'gate') g.rect(ex - size, ey - size * 0.45, size * 2, size * 0.9); else if (shape === 'dot') g.arc(ex, ey, size, 0, 7);
    else { g.moveTo(ex, ey - size); g.lineTo(ex + size, ey); g.lineTo(ex, ey + size); g.lineTo(ex - size, ey); }
    g.fill();
  };
  mark(0, 0, '#8fe0a8', 11, 'gate');
  if (game.state !== 'escaping' && game.state !== 'complete') for (const t of game.goals()) mark(t.x, t.y, '#ffc46b', 12);
  for (const r of game.machines) if (!r.dead && Math.hypot(r.x - p.x, r.y - p.y) < half && (r.hunting || r.skill.tactics === 0)) mark(r.x, r.y, r.hunting ? '#ff5a3c' : '#c98a7c', r.type === 4 ? 9 : 7, 'dot');
  // The player: an arrow in the direction of the view.
  g.save();
  g.translate(W / 2, W / 2);
  g.rotate(p.yaw);
  g.fillStyle = '#fff';
  g.strokeStyle = '#000';
  g.beginPath(); g.moveTo(0, -15); g.lineTo(10, 12); g.lineTo(0, 6); g.lineTo(-10, 12); g.closePath();
  g.stroke(); g.fill();
  g.restore();
}

const goalMarks = [];
function drawGoals() {
  const p = game.player, list = [];
  if (game.state === 'escaping') list.push({x: 0, y: 0, z: 2.6, gate: true});
  else if (game.state === 'goToMaze') list.push({x: 0, y: 0, z: 2.6});
  else if (game.state === 'searching') for (const g of game.goals()) list.push({x: g.x, y: g.y, z: 2.3});
  while (goalMarks.length < list.length) { const e = document.createElement('div'); e.className = 'goal'; e.innerHTML = '<i></i><span></span>'; $('goals').append(e); goalMarks.push(e); }
  goalMarks.forEach((e, k) => {
    const g = list[k];
    e.hidden = !g;
    if (!g) return;
    const s = renderer.project(g.x, g.y, g.z);
    let x = s.x, y = s.y;
    if (s.behind) { x = s.side > 0 ? 0.96 : 0.04; y = 0.55; }
    e.className = g.gate ? 'goal gate' : 'goal';
    e.style.left = clamp(x, 0.04, 0.96) * 100 + '%';
    e.style.top = clamp(y, 0.12, 0.8) * 100 + '%';
    write(e.lastChild, `${Math.round(Math.hypot(g.x - p.x, g.y - p.y))} m`);
  });
}
function drawHud() {
  const p = game.player, L = LESSONS[game.lesson], w = WEAPONS[p.weapon], a = p.ammo[p.weapon], clock = $('clock');
  write('jobName', `VAULT ${game.vault}: ${game.job.name}`);
  write('objective', game.objective());
  write(clock, time(game.runSeconds));
  clock.style.color = game.glow > 0.5 ? 'var(--gold)' : game.runSeconds > game.par ? 'var(--bad)' : '';
  write('par', `good time ${time(game.par)}`);
  write('foes', game.explorer ? '' : `${game.alive} of ${game.crewSize} machines`);
  $('health').querySelector('i').style.transform = `scaleX(${p.health / p.maxHealth})`;
  write($('health').lastElementChild, String(Math.ceil(p.health)));
  $('torch').querySelector('i').style.transform = `scaleX(${game.torch.fuel})`;
  write($('torch').lastElementChild, game.torch.lit ? 'BURNING' : game.torch.fuel < 0.12 ? 'EMPTY' : touch.used ? '' : usingPad ? 'B' : 'Q');
  $('gun').hidden = $('cross').hidden = game.explorer;
  write('gunName', w.name);
  write('mag', p.reloadEnd ? '...' : String(a.mag));
  write('reserve', p.reloadEnd ? 'reloading' : a.reserve < 0 ? '' : `/ ${a.reserve}`);
  $('cross').style.setProperty('--gap', `${3 + w.spread * (p.aiming ? 1.6 : 3.2)}px`);
  $('message').classList.toggle('show', game.real < messageUntil);
  $('hitMark').style.opacity = game.real < hitUntil ? 1 : 0;
  $('hurtFrom').style.opacity = clamp(hurtUntil - game.real, 0, 1);
  if (game.real < hurtUntil) $('hurtFrom').style.transform = `rotate(${hurtFrom - look.yaw}rad)`;
  $('result').classList.toggle('show', game.real < resultUntil);
  $('lesson').classList.toggle('show', !!L && game.real >= resultUntil);
  if (L) {
    const [small, head, text] = $('lesson').children;
    write(small, `Step ${game.lesson + 1} of ${LESSONS.length}`);
    write(head, L.title);
    write(text, (game.explorer && L.plain) || (touch.used && L.touch) || (usingPad && L.pad) || L.keys);
  }
  if (game.real > radio.until) {
    const next = radio.queue.shift();
    $('radio').classList.toggle('show', !!next);
    if (next) { $('radio').classList.remove('WICK', 'EMBER'); $('radio').classList.add(next[0]); write($('radio').firstElementChild, next[0]); write($('radio').lastElementChild, next[1]); radio.until = game.real + 1.6 + next[1].length * 0.052; }
  }
  drawGoals();
  drawMap();
}

// ---- the loop ----------------------------------------------------------------------------------

let last = 0, heat = 0, manual = false;
function tick(now) {
  if (dead) return;
  requestAnimationFrame(tick);
  if (!manual) advance(Math.min(0.25, (now - last) / 1000 || 0));
  last = now;
}
function advance(passed) {
  const dt = Math.min(passed, 0.1);
  try {
    renderer.calm = state.calm;
    if (mode === 'play') {
      game.update(dt, readInput(dt));
      for (const e of game.events.splice(0)) handle(e);
      const hunted = game.machines.some(m => m.hunting && !m.dead) || game.state === 'escaping';
      heat += ((hunted ? 1 : game.inMaze() ? 0.12 : 0) - heat) * Math.min(1, dt * 1.5);
      sound.update(heat, game.glow, game.gateLeft >= 0);
      renderer.adapt(passed);
      renderer.draw(game, dt);
      drawHud();
    } else {
      readPad(dt);
      if (mode === 'menu') { game.real += dt; renderer.adapt(passed); renderer.draw(game, dt, stageLook()); }
    }
  } catch (error) { console.error(error); trouble('Something went wrong: ' + error.message); }
}
canvas.tabIndex = -1;
canvas.addEventListener('webglcontextlost', e => { e.preventDefault(); if (!dead) trouble('The graphics card stopped the picture.'); });
addEventListener('resize', () => { if (mode === 'pause' && renderer) requestAnimationFrame(() => renderer.draw(game, 0)); });

sound.setVolume(state.volume);
try {
  renderer = new Renderer(canvas);
  setStage();
  title();
  requestAnimationFrame(tick);
} catch (error) { console.error(error); trouble(error.message); }

// For the automatic check of the page.
if (location.hash.includes('test')) window.timeTorch = {get game() { return game; }, get mode() { return mode; }, renderer, look, state, start, sound, advance, handle, set manual(v) { manual = v; }};
