// The browser edition of Time Torch: menus, input, display and the loop. The rules are in game.mjs, the picture in render.mjs.
import {BAG, COVER, ERRAND, FEATS, FOLK, HEIST, HERO, LEARN, MAP_RULES, PHOTO, REGIONS, ROYALE, SCRIPTS, SHARE, TALE, TALKS, TEACH, TEACH_AFTER, WARDROBE, ZOMBIES, ZOOM} from './data.mjs';
import {shareCard, shareLink, shareText} from './share.mjs';
import {BODY, PLACE, SELFIE, nextPose, photoCard, photoWords, stance} from './photo.mjs';
import {LEVELS, WEAPONS, RANKS, CELL, CHAPTERS, DX, DY, Music, audienceFor, cleanName, clock as time, jobFor, linesFor, nextSeed, personal, regionFor} from './rules.mjs';
import {Game, LESSONS, lowest} from './game.mjs';
import {GOOD_OF, checkedUpgrades} from './folk.mjs';
import * as Lessons from './lessons.mjs';
import * as Feats from './feats.mjs';
import * as Keys from './keys.mjs';
import {rule} from './laws.mjs';
import {SIGHTS, checkedSight, useSight} from './sight.mjs';
import {placeOf} from './clothes.mjs';
import {goodIcon, thingIcon, weaponIcon} from './street.mjs';
import {GOODS, KIT, MEAL, checkedBag, uselessGood} from './bag.mjs';
import {BACK, CAP, GUNS, THINGS, checkFound, checkLook, isThing, slotToEmpty, dress, isOpen, opened, nextChoice, slots, tiles, toggled} from './wardrobe.mjs';
import {ACTS, LAST, SCENES, TAPES, checkedTale, isPast, levelOfAct, nextAct, small, spoken as lineOf, tapeVoice, tapesTitle, textOf} from './tale.mjs';
import {crowdFor, crowdIndex, nextCrowd, outWord, royaleLines, whoFor} from './royale.mjs';
import * as C from './city.mjs';
import {MAPS, MAP_FAR, MAP_LATER} from './maps.mjs';
import {Renderer} from './render.mjs';
import {Sound} from './audio.mjs';

const $ = id => document.getElementById(id);
const canvas = $('view'), hud = $('hud'), menu = $('menu'), page = $('page'), sound = new Sound();
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const angle = a => Math.atan2(Math.sin(a), Math.cos(a));
const safe = t => String(t).replace(/[&<>"]/g, c => `&#${c.charCodeAt(0)};`);

// ---- what is remembered, on this device only ---------------------------------------------------

const KEY = 'time-torch';
const state = {audience: '', region: '', warned: false, chosen: false, man: false, name: HERO.names[0], level: 5, explorer: false, game: 'heist', map: 0, rivals: 50, money: FOLK.start, tale: {scene: 0, done: 0, kept: 0}, upgrades: 0, bag: 0, volume: 0.8, music: 1, speed: 1, text: 1, subtitles: true, invert: false, calm: matchMedia('(prefers-reduced-motion: reduce)').matches, taught: false, lessons: 0, tally: [], keys: [], sight: 0, best: {}, bestZombies: {}, bestRoyale: {}, look: [], ranks: {}, place: 0, found: [], cleared: 0, run: null};
try {
  // A damaged entry keeps its default, the others are taken over.
  const kept = JSON.parse(localStorage.getItem(KEY) || '{}') || {};
  for (const k of Object.keys(state)) if (k in kept && (k === 'run' ? kept.run && typeof kept.run === 'object' && kept.run.vault >= 1 && kept.run.seed > 0 : typeof kept[k] === typeof state[k] && kept[k] !== null)) state[k] = kept[k];
} catch { /* private window: nothing is remembered */ }
if (!['heist', 'zombies', 'royale'].includes(state.game)) state.game = 'heist';
state.map = clamp(Math.trunc(Number(state.map) || 0), 0, MAPS.length - 1);
state.name = cleanName(state.name);
state.level = clamp(Math.trunc(Number(state.level) || 0), 0, LEVELS.length - 1);
state.rivals = crowdFor(Number(state.rivals));
state.lessons = Lessons.checked(state.lessons);
state.upgrades = checkedUpgrades(state.upgrades);
state.bag = checkedBag(state.bag);
state.tale = checkedTale(state.tale);
state.money = clamp(Math.trunc(Number(state.money) || 0), 0, FOLK.most);
// Results from before there was a wardrobe count as well. state.ranks also holds those of explorer mode.
for (const [k, b] of Object.entries(state.best)) if (b && b.rank > (state.ranks[k] || 0)) state.ranks[k] = b.rank;
for (const crowd of Object.values(state.bestRoyale)) for (const b of Object.values(crowd || {})) if (b && b.place > 0 && (!state.place || b.place < state.place)) state.place = b.place;
state.found = checkFound(state.found);
state.keys = Keys.checked(state.keys);
useSight(state.sight = checkedSight(state.sight));
state.tally = state.tally.length ? Feats.checked(state.tally) : Feats.before(state);
const progress = () => ({vaults: state.cleared, ranks: {...state.ranks}, place: state.place, found: state.found});
state.look = checkLook(state.look, progress());
const save = () => { try { localStorage.setItem(KEY, JSON.stringify(state)); } catch { /* as above */ } };
const isExplorer = () => state.audience !== 'oldEnough' || state.explorer;
const isZombies = () => state.game === 'zombies' && !isExplorer(), isRoyale = () => state.game === 'royale' && !isExplorer();
/** Each game mode has its own best results, the battle royale also each number of rivals. */
const bests = (zombies = isZombies(), royale = isRoyale() && state.rivals) => royale ? state.bestRoyale[royale] ||= {} : zombies ? state.bestZombies : state.best;
const apply = () => { sound.setVolume(state.volume); sound.setMusic(state.music); if (mode === 'menu') sound.title(true); document.documentElement.style.setProperty('--text', state.text); };

let renderer, game, mode = 'menu', dead = false, pausedAt = 0;

// ---- pages -------------------------------------------------------------------------------------

const FLASH = 'CAUTION: flashing lights can trigger seizures in people with photosensitive epilepsy. If you or somebody in your family ever had one, ask a doctor before you play. Stop at once if you feel dizzy or see strangely.';
const region = () => REGIONS.find(r => r.code === state.region) || REGIONS[REGIONS.length - 1];
let items = [], back = null;
/**
 * A page of the menu. list: {label, value, act}. With a value the arrow keys and the signs at its sides call act with -1 or 1,
 * a click or Enter calls it with 0.
 */
function show(title, html, list, {big = false, wide = false, escape = null, at = 0, pose = false, look = ''} = {}) {
  items = list;
  back = escape;
  const was = framed;
  framed = pose && mode === 'pause' && canChange() ? framed || frameHero() : null;
  if (was && !framed && mode === 'pause') renderer.draw(game, 0); // the game as it was left
  const grid = list.map((i, k) => i.tile ? `${k && list[k - 1].tile.slot === i.tile.slot ? '' : `<b>${i.tile.row || WARDROBE[i.tile.slot].name}</b>`}<button class="item tile${i.tile.worn ? ' worn' : ''}${i.tile.owned ? '' : ' missing'}${i.tile.gun ? ' gun' : ''}" data-k="${k}" aria-pressed="${i.tile.worn}"><i class="icon" style="${i.tile.icon || thingIcon(i.tile.id)}">${i.tile.owned || i.tile.row ? '' : '?'}</i>${i.label}${i.tile.many ? `<small>${i.tile.many}</small>` : ''}</button>` : '').join('');
  // The same page with a new value stays where it is, also when it is higher than the screen.
  const stay = page.dataset.title === title ? [menu.scrollTop, page.scrollTop] : [0, 0];
  page.dataset.title = title;
  page.innerHTML = `<h1>${title}</h1>${html}${grid && `<div class="things">${grid}</div>`}<div class="items">${list.map((i, k) => i.tile ? '' : `<button class="item" data-k="${k}">${i.label}${i.price === undefined ? '' : `<span class="price">$${i.price}</span>`}${i.key === undefined ? '' : `<span class="key">${i.key}</span>`}${i.value === undefined ? '' : `<span><s data-by="-1">&lt;</s>${safe(i.value)}<s data-by="1">&gt;</s></span>`}</button>`).join('')}</div><div id="below"></div><p id="hint" class="dim"></p>`;
  menu.hidden = false;
  menu.className = (big ? '' : 'deep') + (wide ? ' wide' : '') + (framed ? ' pose' : '') + (grid ? ' grid' : '') + (pose ? ' body' : '') + (look && ` ${look}`);
  for (const b of page.querySelectorAll('.item')) {
    b.onclick = e => use(Number(b.dataset.k), Number(e.target.dataset && e.target.dataset.by) || 0);
    b.onpointermove = () => { if (document.activeElement !== b && !/INPUT|SELECT/.test(document.activeElement.tagName)) b.focus({preventScroll: true}); };
    b.onfocus = () => below(items[b.dataset.k]);
  }
  $('hint').textContent = usingPad ? 'D-pad: choose and change     A: confirm     B: back' : 'Arrow keys or mouse: choose and change     Enter: confirm     Esc: back';
  const first = page.querySelector('[data-first]') || page.querySelectorAll('.item')[at];
  if (first) first.focus({focusVisible: false, preventScroll: true});
  [menu.scrollTop, page.scrollTop] = stay; // now that the text about the chosen item is there
  if (first && at) first.scrollIntoView({block: 'nearest'});
}
const below = i => { const b = $('below'); if (b) b.innerHTML = i && i.more ? i.more() : ''; };
function use(k, by) {
  sound.start();
  sound.click();
  if (mode === 'menu') sound.title(true); // browsers allow it only after a click
  if (items[k]) items[k].act(by);
}
/** An item that changes something: the page is built again with the new value, and the item stays chosen, also when others came or went above it. */
const value = (label, text, change, again) => ({label, value: text, act: by => {
  const place = () => items.findIndex(i => i.label === label), at = place();
  change(by || 1);
  save();
  apply();
  again(at);
  const now = place(), button = now >= 0 && now !== at && page.querySelector(`.item[data-k="${now}"]`);
  if (button) button.focus({focusVisible: false, preventScroll: true});
}});
const percent = v => Math.round(v * 100) + ' %', onOff = v => v ? 'ON' : 'OFF', stepped = (v, by, size, a, b) => clamp(Math.round((v + by * size) / size) * size, a, b);

function agePage() {
  const guess = regionFor(navigator.language);
  const confirm = () => {
    const r = REGIONS[$('region').value], group = audienceFor(Number($('year').value), new Date().getFullYear(), r);
    if (group === 'unknown') { $('note').textContent = 'Please enter the four digits of your year of birth.'; $('year').focus(); return; }
    state.audience = group;
    state.region = r.code;
    save();
    title();
  };
  show('BEFORE YOU START', `<p>Please enter your year of birth. It decides which version of the game you see.</p>
    <form id="ageForm"><div class="field">
      <label for="year">YEAR OF BIRTH</label><input id="year" data-first type="number" inputmode="numeric" min="1900" max="2100" placeholder="YYYY" autocomplete="off" required>
      <label for="region">REGION</label><select id="region">${REGIONS.map((r, k) => `<option value="${k}"${r === guess ? ' selected' : ''}>${safe(r.name)}</option>`).join('')}</select>
    </div><p id="note"></p></form>
    <p class="dim">The year is not stored or sent anywhere. The game only remembers the resulting age group and the region on this device.</p>`, [{label: 'CONTINUE', act: confirm}]);
  $('ageForm').onsubmit = e => { e.preventDefault(); sound.start(); confirm(); };
}
/** ABOUT THIS GAME: what it shows, before it starts for the first time. */
function advice() {
  const r = region(), old = state.audience === 'oldEnough';
  show('ABOUT THIS GAME', (old ? `<p>This game shows fights with guns and blades against human-shaped guard machines, car theft and police chases, a mode with zombies and a battle royale against machines and zombies. There is no blood: who goes down vanishes in sparks. Passers-by and police officers are never killed.</p>
      <p>No bad language, no gambling, no online chat. The money in the shops is part of the game: nothing can be bought with real money. The Bitcoin in the story is only a prop.</p>
      <p class="gold">The author recommends the full game from ${r.age} years (${safe(r.name)}). This is not an official rating.</p>
      <p class="dim">You can switch off all fighting at any time: Settings, Explorer mode.</p>`
    : `<p>You will play in EXPLORER MODE: the whole city, the cars and every vault maze - without weapons, guard machines or police chases.</p>
      <p>Beat the clock: find the coin in the maze and bring it out. Your Time Torch slows the world down when you need it.</p>`) + `<p>${FLASH}</p>`,
  [{label: 'CONTINUE', act: () => { state.warned = true; save(); title(); }}, value('CALM EFFECTS', onOff(state.calm), () => { state.calm = !state.calm; }, advice), {label: 'AGE AND CONTENT', act: () => ratings(advice)}].map((i, k) => k === 1 ? {...i, more: () => '<p class="dim">No muzzle flashes, no blinking police lights, a softer torch.</p>'} : i), {wide: true});
}

/** YOUR CHARACTER: woman or man, and the name. Before the first start, and later from the menus. */
let posing = false;
function hero(from, at = 0) {
  const again = k => hero(from, k), name = () => $('heroName');
  const done = () => { state.name = cleanName(name().value); state.chosen = true; posing = false; save(); from(); };
  posing = mode === 'menu';
  show('YOUR CHARACTER', `<p>Who carries the Time Torch?</p>
    <form id="heroForm"><div class="field"><label for="heroName">NAME</label><input id="heroName" type="text" maxlength="${HERO.longest}" value="${safe(state.name)}" autocomplete="off" autocapitalize="words" spellcheck="false"></div></form>
    <p class="dim">Up to ${HERO.longest} letters. A nickname is enough: it stays on this device.</p>`, [
    value('CHARACTER', state.man ? 'MAN' : 'WOMAN', () => { state.man = !state.man; if (mode === 'pause') game.man = state.man; }, again),
    {label: 'SUGGEST A NAME', act: by => { state.name = HERO.names[(HERO.names.indexOf(state.name) + (by || 1) + HERO.names.length) % HERO.names.length]; name().value = state.name; }},
    {label: 'WARDROBE', act: () => { state.name = cleanName(name().value); wardrobe(() => hero(from, 2)); }},
    {label: 'CONTINUE', act: done}], {big: mode === 'menu', escape: done, at, pose: true});
  name().oninput = () => { state.name = name().value; };
  name().onfocus = () => name().select();
  $('heroForm').onsubmit = e => { e.preventDefault(); sound.start(); done(); };
}

/** On foot and awake: only then can something be put on the ground, and the player be seen. */
const canChange = () => { const p = game.player; return !p.dead && !p.car && !(game.respawn > 0); };
/** While the game waits the player turns to the camera: where the player looks, unless a wall is in the way. */
let framed = null;
function frameHero(from = game.player.face) {
  const p = game.player, best = {yaw: from, room: 0, time: 0};
  for (const turn of [0, 0.45, -0.45, 0.9, -0.9, 1.35, -1.35, 1.8, -1.8, 2.25, -2.25, 2.7, -2.7, Math.PI]) {
    const yaw = from + turn, room = Math.min(3, game.walls.ray(p.x, p.y, 1.25 + p.z, Math.cos(yaw), Math.sin(yaw), 0, 3).t);
    if (room > best.room + 0.1) Object.assign(best, {yaw, room});
    if (room > 2.9) break;
  }
  return best;
}
/** So far the camera can go back from the player, at most: that many metres. */
const roomTo = (yaw, most) => Math.min(most, game.walls.ray(game.player.x, game.player.y, 1.25 + game.player.z, Math.cos(yaw), Math.sin(yaw), 0, most).t);
/** The player stands in the middle of what the page leaves free. fov is that of the picture from top to bottom. */
const aside = fov => Math.atan(clamp(page.getBoundingClientRect().right / innerWidth, 0, 0.75) * Math.tan(fov * Math.PI / 360) * innerWidth / innerHeight);
/** The eye that looks at the whole body from the direction a. On a phone held upright the body stands below the buttons. */
function poseEye(p, a, far) {
  const wide = innerWidth / innerHeight > 1.2, z = p.z || 0, at = h => [p.x + Math.cos(a) * far, p.y + Math.sin(a) * far, h + z];
  if (innerWidth <= 700 && innerHeight > innerWidth) return eyeAt(at(2.34), a + Math.PI, 0, Math.atan(2.44 / far) * 360 / Math.PI);
  return eyeAt(at(1.25), a + Math.PI - (wide ? aside(52) : 0), wide ? -0.06 : 0.13, 52);
}
/** The eye of a photo. On a phone held upright the page covers the upper half, so the picture itself is taken without it: alone. */
function photoEye(p, a, alone) {
  const tall = innerHeight > innerWidth, z = p.z || 0, turn = tall ? 0 : aside(50), fov = tall ? 62 : 50, low = tall && !alone ? photo.view === SELFIE ? 0.32 : 0.12 : 0; // low: moves the player down into the free half
  if (photo.view === BODY) return tall && alone ? eyeAt([p.x + Math.cos(a) * 3, p.y + Math.sin(a) * 3, 1.15 + z], a + Math.PI, -0.02, 46) : poseEye(p, a, Math.min(innerWidth / innerHeight > 1.2 ? 2.7 : 4.6, Math.max(1.4, roomTo(a, 5) - 0.25)));
  const far = photo.view === SELFIE ? Math.min(tall ? 0.85 : 0.72, roomTo(a, 1.2) - 0.1) : Math.max(1.4, roomTo(a, 6.8) - 0.3), high = photo.view === SELFIE ? 1.77 : 1.5;
  return eyeAt([p.x + Math.cos(a) * far, p.y + Math.sin(a) * far, high + z], a + Math.PI - turn, (photo.view === SELFIE ? -0.1 : 0.05) + low, fov);
}
function drawFramed(dt, alone = false) {
  const p = game.player, was = {face: p.face, speed: p.speed, combat: p.combat, ready: p.ready, reloadEnd: p.reloadEnd, weapon: p.weapon, pitch: p.pitch}, real = game.real, wide = innerWidth / innerHeight > 1.2;
  framed.time += dt;
  game.outfit = dress(tried || state.look);
  // Only for this picture: the player stands and breathes, the game goes on later as it was.
  Object.assign(p, {face: framed.yaw + (behind ? 2.5 : 0), speed: 0, combat: armed, ready: false, reloadEnd: 0, pitch: 0});
  if (photo) { p.shows = stance(photo.pose, photo.view); p.face += p.shows.turn; p.combat = !!p.shows.weapon; }
  game.real += framed.time;
  const far = Math.min(wide ? 2.7 : 4.6, Math.max(1.4, framed.room - 0.25)), a = framed.yaw;
  try { renderer.draw(game, dt, photo ? photoEye(p, a, alone) : poseEye(p, a, far)); } finally { Object.assign(p, was); game.real = real; p.shows = null; }
}

/** TAKE A PHOTO: the game waits, and the player looks into the camera. What was chosen last stays for the next photo. */
let photo = null, album = {view: SELFIE, pose: 0, stamp: true};
function photoPage(from, at = 0) {
  photo ||= {...album, turn: 0};
  const again = k => photoPage(from, k), other = step => { photo.pose = nextPose(photo.pose, step, photo.view, game.explorer, !!game.royale); album = {view: photo.view, pose: photo.pose, stamp: photo.stamp}; };
  other(0);
  const done = () => { photo = null; from(); }, about = {VIEW: 'Your own arm, the whole body, or the street and the maze around you.', TURN: 'Turns you and the camera, to choose what is behind you.', STAMP: 'The proof: vault, level, date and time below the picture. Your name is not on it.'};
  show('TAKE A PHOTO', '<p class="dim">The game waits. Choose how the picture looks.</p>', [
    {label: 'TAKE THE PHOTO', act: () => takePhoto(from)},
    value('VIEW', PHOTO.views[photo.view], by => { photo.view = (photo.view + by + PHOTO.views.length) % PHOTO.views.length; }, again),
    value('POSE', PHOTO.poses[photo.pose].name, other, again),
    value('TURN', `${photo.turn * 360 / PHOTO.turns}°`, by => { photo.turn = (photo.turn + by + PHOTO.turns) % PHOTO.turns; }, again),
    value('STAMP', onOff(photo.stamp), () => { photo.stamp = !photo.stamp; }, again),
    {label: 'BACK', act: done}].map(i => about[i.label] ? {...i, more: () => `<p class="dim">${about[i.label]}</p>`} : i), {escape: done, at, pose: true});
  // The player looks at first where there is the most room, and turns from there.
  photo.yaw ??= framed.yaw;
  framed.yaw = photo.yaw + photo.turn / PHOTO.turns * 2 * Math.PI;
}
const moment = () => {
  const r = game.royale, secured = !r && !!won && !won.royale && game.state === 'complete';
  return {vault: secured ? won.vault : game.vault, level: secured ? won.level : game.level, maze: game.inMaze(), coin: game.state === 'escaping', zombies: game.zombies, explorer: game.explorer, secured, rank: secured ? won.rank : 0, points: secured ? won.score : 0,
    royale: !!r, alive: r ? r.alive : 0, crowd: r ? game.rivals : 0, won: !!r && !!r.result && r.result.place === 1};
};
function takePhoto(from) {
  game.learn.note('photos');
  game.count('photos');
  sound.shutter();
  if (!state.calm) { const f = $('flash'); f.classList.remove('go'); void f.offsetWidth; f.classList.add('go'); }
  drawFramed(0, true); // the picture is only there until the browser shows it: draw and copy at once
  // For a side job: what is behind the player, and how high up it is.
  const at = game.player, home = game.indoors.at(at.x, at.y);
  game.errands.picture(framed.yaw + Math.PI, home ? game.indoors.level(home, at.foot ?? at.z) : 0);
  const m = moment(), now = new Date(), two = n => String(n).padStart(2, '0'), kept = photo;
  offer({title: 'YOUR PHOTO', card: photoCard(canvas, m, photo.stamp, now), words: photoWords(m), alt: 'Photo of the player', lead: 'Keep it, or show where you have been.',
    name: `TimeTorch_Photo_${now.getFullYear()}${two(now.getMonth() + 1)}${two(now.getDate())}-${two(now.getHours())}${two(now.getMinutes())}${two(now.getSeconds())}.png`,
    more: [{label: 'TAKE ANOTHER ONE', act: () => { photo = kept; photoPage(from); }}]}, () => { photo = null; from(); });
}
/** From the game itself: V, or a click on the right stick. */
function openPhoto() {
  if (mode !== 'play') return;
  if (game.player.car) { handle({type: 'message', text: 'GET OUT OF THE CAR TO TAKE A PHOTO', seconds: 2, tone: NEWS}); return; }
  if (!canChange()) return;
  pause();
  photoPage(resume);
}

/** The character window: a tile for everything that lies around in the city, to put on, take off and put down. */
let layDown = null, windowKey = '', otherWindow = null;
/** The names of the two windows of the character, and the keys that open them. */
const tabs = k => `<p class="tabs">${[['ITEMS', 'I'], ['CLOTHES', 'C']].map(([name, key], n) => `<span${n === k ? ' class="on"' : ''}>${name}${touch.used || usingPad ? '' : ` [${key}]`}</span>`).join('')}${usingPad ? '<span>[LB] [RB]</span>' : ''}</p>`;
function things(from, at = 0) {
  if (mode === 'pause') game.learn.note('dressed');
  const now = progress(), all = tiles();
  const keep = () => { tried = null; behind = armed = false; layDown = null; game.outfit = dress(state.look); save(); };
  const done = () => { keep(); from(); };
  tried ||= state.look.slice();
  posing = mode === 'menu';
  let chosen = at < all.length ? at : -1;
  const down = () => {
    const t = all[chosen];
    if (!t) { $('below').innerHTML = '<p class="gold" role="status">Choose a thing first.</p>'; return; }
    const c = WARDROBE[t.slot].choices[t.choice], text = !state.found.includes(t.id) ? 'You do not have this yet.' : mode !== 'pause' || !canChange() ? 'Things can be put down while you are on foot in the game.' : `Put down: ${c.name}. Walk over it to take it again.`;
    if (state.found.includes(t.id) && mode === 'pause' && canChange()) { if (tried[t.slot] === t.choice) tried[t.slot] = 0; putDown(t.id); }
    sound.click();
    things(from, chosen);
    $('below').innerHTML = `<p class="gold" role="status">${text}</p>`;
  };
  const list = all.map((t, k) => {
    const c = WARDROBE[t.slot].choices[t.choice], owned = isOpen(c, now), worn = tried[t.slot] === t.choice;
    return {label: c.name, tile: {...t, owned, worn}, act: () => {
      // What is only tried on gives way to the player's own thing again.
      tried[t.slot] = !owned && worn ? state.look[t.slot] : toggled(tried[t.slot], t.choice);
      if (owned) { state.look[t.slot] = tried[t.slot]; lastPutOn = tried[t.slot] ? t.slot : -1; save(); }
      things(from, k);
    }, more: () => { behind = t.slot === BACK; chosen = k; return `<p class="${owned ? 'dim' : 'gold'}">${owned ? `${c.name}: ${worn ? 'you wear it' : 'yours'}.${mode === 'pause' && canChange() && !touch.used ? ` ${usingPad ? 'X' : 'G'} puts it on the ground.` : ''}` : `${worn ? 'Only tried on.' : 'Not found yet.'} ${c.how}`}</p>`; }};
  }), rest = () => { behind = false; return ''; };
  const toBag = () => { keep(); bagPage(from); }, both = mode === 'pause' && canChange() && !from.wardrobe;
  show('CHARACTER', `${both ? tabs(1) : ''}<p class="dim">${safe(state.name)} has found ${state.found.length} of ${all.length} things. Choose one to put it on or take it off.</p>`, [...list,
    ...(touch.used && mode === 'pause' ? [{label: 'PUT THE CHOSEN THING ON THE GROUND', act: down, more: rest}] : []),
    {label: 'TAKE EVERYTHING OFF', act: () => { for (const s of THINGS) { if (all.some(t => t.slot === s && t.choice === state.look[s])) state.look[s] = 0; tried[s] = state.look[s]; } save(); things(from, items.findIndex(i => i.label === 'TAKE EVERYTHING OFF')); }, more: rest},
    ...(both ? [{label: 'ITEMS', act: toBag, more: rest}] : []),
    ...(from.wardrobe ? [] : [{label: 'WARDROBE', act: () => { keep(); wardrobe(Object.assign(() => things(from), {things: true})); }, more: rest}]),
    {label: 'DONE', act: done, more: rest}], {big: mode === 'menu', escape: done, at, pose: true});
  if (!usingPad) $('hint').textContent = `Arrow keys or mouse: choose     Enter: put on, take off     ${mode === 'pause' ? `${Keys.keyOf(state.keys, 'putdown')}: put on the ground     ` : ''}Esc: back`;
  else $('hint').textContent = 'D-pad: choose     A: put on, take off     X: put on the ground     B: back';
  layDown = down;
  windowKey = 'KeyC';
  otherWindow = both ? toBag : null;
}

/** The bag: what is carried, to be used or put down, and the weapons. The game waits. A finger chooses first and uses with the second touch. */
let picked = -1;
function bagPage(from, at = 0, note = '') {
  const b = game.bag, p = game.player, room = b.room, royale = !!game.royale;
  game.learn.note('packed');
  tried = null;
  behind = armed = false;
  const leave = () => { layDown = otherWindow = null; picked = -1; }, done = () => { leave(); from(); }, again = (k, text) => { for (const e of game.events.splice(0)) handle(e); bagPage(from, k, text); };
  let chosen = 0;
  const hand = wantWeapon >= 0 ? wantWeapon : p.weapon;
  const goods = b.goods.map((good, k) => {
    const g = GOODS[good], many = b.count(good), no = () => uselessGood(good, p.health / p.maxHealth, game.torch.fuel);
    return {label: g.name, tile: {slot: good < BAG.healing ? 100 : 101, row: good < BAG.healing ? 'FOR YOUR HEALTH' : 'FOR THE WAY', icon: goodIcon(good), many: `${many} / ${Math.max(room, many)}`, owned: many > 0, worn: false},
      act: () => { sound.click(); if (touch.used && picked !== good) { picked = good; again(k); } else again(k, b.use(good) ? `${g.name}: used. ${g.about}` : many ? no() : 'You have none.'); },
      more: () => { chosen = k; return `<p class="${many && !no() ? 'dim' : 'gold'}">${g.about} ${!many ? 'You have none.' : no() || (touch.used ? picked === good ? 'Touch it again to use it.' : 'Touch it to choose it.' : `${usingPad ? 'A uses it, X' : 'Enter uses it, G'} puts it on the ground.`)}</p>`; }};
  });
  const guns = game.explorer ? [] : WEAPONS.slice(0, p.owned.length).map((w, n) => ({label: w.name, tile: {slot: 102, row: 'WEAPONS', gun: true, icon: weaponIcon(n), many: !p.owned[n] ? 'not found' : p.ammo[n].reserve < 0 ? `${p.ammo[n].mag} / unlimited` : `${p.ammo[n].mag} / ${p.ammo[n].reserve}`, owned: p.owned[n], worn: hand === n},
    act: () => { if (p.owned[n]) wantWeapon = n; again(goods.length + n, p.owned[n] ? `${w.name}: in your hand.` : 'Not found yet.'); },
    more: () => { chosen = -1; return `<p class="dim">${p.owned[n] ? hand === n ? 'In your hand.' : touch.used ? 'Touch it to take it into your hand.' : `${usingPad ? 'A' : 'Enter'} takes it into your hand.` : 'Not found yet.'}</p>`; }}));
  const down = () => {
    const good = touch.used ? picked : b.goods[chosen], place = b.goods.indexOf(good);
    if (place < 0) { if (touch.used) $('below').innerHTML = '<p class="gold" role="status">Touch something first to choose it.</p>'; return; }
    const ok = canChange() && b.putDown(good, framed ? framed.yaw : undefined, framed ? [1.9, -1.9, 2.5, -2.5, Math.PI] : undefined);
    sound.click();
    again(place, ok ? `Put down: ${GOODS[good].name}. Walk over it to take it again.` : 'You have none.');
  };
  const rest = () => { chosen = -1; return ''; }, share = v => clamp(v, 0, 1), toClothes = () => { leave(); things(from); };
  show('CHARACTER', `${tabs(0)}<p class="gauges"><span>HEALTH ${Math.ceil(p.health)}<s style="--c:#e0533a;--v:${share(p.health / p.maxHealth)}"></s></span>${royale ? '' : `<span>TORCH<s style="--c:var(--gold);--v:${share(game.torch.fuel)}"></s></span><span class="good">$${game.folk.money}</span>`}</p>
    <p class="dim">${royale ? `Up to ${room} kits. This bag is only for the match.` : `Up to ${room} of each kind${game.backpack ? ', with your backpack' : `, ${BAG.more} with a backpack`}. Shops sell them, and they lie in the houses.`}</p>`, [...goods, ...guns,
    ...(touch.used ? [{label: 'PUT IT ON THE GROUND', act: down}] : []),
    {label: 'CLOTHES', act: toClothes, more: rest}, {label: 'DONE', act: done, more: rest}], {escape: done, at, pose: true, look: 'bag'});
  if (note) $('below').innerHTML = `<p class="gold" role="status">${note}</p>`;
  $('hint').textContent = usingPad ? 'D-pad: choose     A: use     X: put on the ground     B: back' : `Arrow keys or mouse: choose     Enter: use     ${Keys.keyOf(state.keys, 'putdown')}: put on the ground     Esc: back`;
  layDown = down;
  windowKey = 'KeyI';
  otherWindow = toClothes;
}
/** From the game itself: I. */
function openBag() {
  if (mode !== 'play') return;
  if (game.player.car) { handle({type: 'message', text: 'GET OUT OF THE CAR TO OPEN YOUR BAG', seconds: 2, tone: NEWS}); return; }
  if (!canChange()) return;
  pause(true); // what is used can be heard
  sound.start();
  sound.event({type: 'bag'}, {x: 0, y: 0, yaw: 0});
  bagPage(resume);
}

/** Clothes and the colour of the weapons. Everything can be tried on, only what is owned is kept. */
let tried = null;
function wardrobe(from, at = 0) {
  const again = k => wardrobe(from, k), now = progress();
  const keep = () => { tried.forEach((c, s) => { if (isOpen(WARDROBE[s].choices[c], now)) state.look[s] = c; }); tried = null; armed = behind = false; if (mode === 'pause') game.outfit = dress(state.look); save(); };
  const done = () => { keep(); from(); };
  tried ||= state.look.slice();
  posing = mode === 'menu';
  const list = slots(isExplorer()).filter(s => !isThing(s) || s === CAP).map(s => {
    const c = WARDROBE[s].choices[tried[s]], open = isOpen(c, now);
    return {...value(WARDROBE[s].name, c.name + (open ? '' : ' (LOCKED)'), by => { tried[s] = nextChoice(s, tried[s], by, isExplorer()); }, again),
      more: () => { armed = s === GUNS; behind = s === BACK; return c.how ? `<p class="${open ? 'dim' : 'gold'}">${open ? 'Yours. ' : 'Locked. '}${c.how}</p>` : ''; }};
  }), rest = () => { armed = behind = false; return ''; };
  if (!from.things) list.push({label: 'HATS, BAGS AND MORE', act: () => { keep(); things(Object.assign(() => wardrobe(from, list.length - 1), {wardrobe: true})); }, more: rest});
  show('WARDROBE', '<p class="dim">Everything can be tried on. What is locked has to be earned first.</p>',
    [...list, {label: 'DONE', act: done, more: rest}], {big: mode === 'menu', escape: done, at, pose: true});
}
/** The weapon is shown while its colour is chosen, the back while something for it is chosen. */
let armed = false, behind = false;

/** Younger players always play in explorer mode, so there is nothing to choose. */
const MODES = {heist: ['HEIST', 'Armed guard machines in the maze, a living city with traffic, people and police.'],
  zombies: ['ZOMBIES', 'The clock has stopped, and everybody in the streets with it. Hordes instead of guard machines: they carry no weapons, but they come to noise and to the light of your torch. No traffic, no police.'],
  royale: ['BATTLE ROYALE', 'You against 50 to 1500 rivals, spread over the whole city: machines, from a thousand on 500 zombies as well, and in the largest match 500 people. They also fight each other, and nobody has a Time Torch. Find weapons, stay inside the closing ring, and be the last one standing. The level decides how well they aim, how much they take and how much they care about you.']};
/** During a game only the two modes with vaults can be changed; a match is started from the title. */
const openModes = () => mode === 'pause' ? ['heist', 'zombies'] : Object.keys(MODES);
const modeItem = again => isExplorer() || (mode === 'pause' && (game.royale || game.tale)) ? [] : [{...value('GAME MODE', MODES[state.game][0], by => {
  state.game = openModes()[(openModes().indexOf(state.game) + by + openModes().length) % openModes().length];
  if (mode === 'pause') { game.setMode(isExplorer(), isZombies()); remember(); } else setStage();
}, again), more: () => `<figure class="mode"><img src="pic/${state.game}.jpg" width="960" height="540" alt=""><figcaption>${MODES[state.game][0]}<span>${openModes().map(k => `<i${k === state.game ? ' class="on"' : ''}></i>`).join('')}</span></figcaption></figure><p>${MODES[state.game][1]}</p>${mode === 'pause' ? '<p class="gold">A change starts the vault again. BATTLE ROYALE starts from the title.</p>' : ''}`},
  ...(isRoyale() ? [{...value('RIVALS', String(state.rivals), by => { state.rivals = nextCrowd(state.rivals, by); }, again), more: () => `<p>${['A match of about 4 minutes.', 'A crowded city, a match of about 6 minutes, and half as many points again.', 'Somebody at every second corner, a match of about 7 minutes, and twice the points.', 'The whole city is full of them. A match of about 8 minutes, and two and a half times the points.', 'Three hundred. A match of about 9 minutes, and three times the points.', 'Five hundred: two at every corner. A match of about 11 minutes, and three and a half times the points.', 'A thousand: 500 machines and 500 zombies. A match of about 12 minutes, and four times the points.', 'Fifteen hundred: 500 machines, 500 zombies and 500 people. A match of about 12 minutes, and four and a half times the points.'][crowdIndex(state.rivals)]}</p>`}] : [])];
const levelItem = again => ({...value('DIFFICULTY', LEVELS[state.level].name, by => { state.level = (state.level + by + LEVELS.length) % LEVELS.length; }, again), more: () => {
  const b = bests()[state.level];
  return `<p>${isExplorer() ? `Level ${state.level + 1} of 25: a maze of ${LEVELS[state.level].cells} x ${LEVELS[state.level].cells}, against the clock.` : isRoyale() ? `Level ${state.level + 1} of 25: you against ${whoFor(state.rivals)}. ${safe(ROYALE.about[Math.floor(state.level / 5)])} You have ${LEVELS[state.level].own} health; theirs is at ${Math.round(LEVELS[state.level].health * 100)}%.` : safe(LEVELS[state.level].text)}</p>${b ? `<p class="dim">Best result: ${b.place ? `place ${b.place} of ${state.rivals + 1}, ` : ''}rank ${RANKS[b.rank]}, ${b.score} points</p>` : ''}${mode === 'pause' && game.level !== state.level ? `<p class="gold">${game.royale ? 'It counts from the next match.' : 'It counts from the next vault. To use it now, choose RESTART THE VAULT in the pause menu.'}</p>` : ''}`;
}});
/** The colours of a plan: blocks by their letters, and what is between them. */
const PLAN = {P: '#39602f', L: '#39602f', W: '#24452a', S: '#a08c66', Y: '#67594a', B: '#57432f', H: '#e8e4da', C: '#3a78e0', '=': '#a89878', '.': '#39602f', '~': '#2f6f92', street: '#4b4d52', water: '#2f6f92', ground: ['#1d3320', '#1d3a48', '#59616b', '#4f3d24', '#1d3320', '#1d3320', '#2a2120', '#14281a', '#1d3340', '#3b3b3e', '#5a2f1c']};
/** A map from above, drawn from its plan. North is up. */
function planOf(k) {
  const m = MAPS[k], out = [], box = (x, y, w, h, fill, more = '') => out.push(`<rect x="${x}" y="${y}" width="${w}" height="${h}" fill="${fill}"${more}/>`);
  box(0, 0, 100, 100, PLAN.ground[m.beyond]);
  box(4, 4, 92, 92, PLAN.street);
  // A crossing is 2.8 wide, a block 8.2.
  const at = i => 4 + (i >> 1) * 11.15 + (i & 1 ? 2.8 : 0), long = i => i & 1 ? 8.35 : 2.8;
  m.plan.forEach((line, r) => [...line].forEach((c, q) => {
    if (r % 2 && q % 2) {
      const tall = '123456'.indexOf(c), shade = c === '#' ? 46 : 40 + Math.max(0, tall) * 13;
      box(at(q), at(r), long(q), long(r), PLAN[c] || `rgb(${shade},${shade + 3},${shade + 9})`, ' rx="0.8"');
      if (c === 'L') out.push(`<circle cx="${at(q) + 4.2}" cy="${at(r) + 4.2}" r="2.4" fill="${PLAN.water}"/>`);
      if (c === 'H') out.push(`<path d="M${at(q) + 4.2} ${at(r) + 1.6}v5.2M${at(q) + 1.6} ${at(r) + 4.2}h5.2" stroke="#d8301f" stroke-width="1.7"/>`);
    } else if (PLAN[c]) box(at(q) - 0.1, at(r) - 0.1, long(q) + 0.2, long(r) + 0.2, PLAN[c]);
    else if (c === '+' && r > 0 && q > 0 && r < 16 && q < 16) { const around = [m.plan[r - 1][q], m.plan[r + 1][q], line[q - 1], line[q + 1]]; if (around.every(v => PLAN[v])) box(at(q), at(r), 2.8, 2.8, PLAN[around[0]]); }
  }));
  return `<svg viewBox="0 0 100 100" aria-hidden="true">${out.join('')}</svg>`;
}
const WEATHER = ['Clear sky', 'Snow', 'Rain', 'Falling blossom', 'Falling leaves', 'Dust in the wind', 'Falling ash'];
/** What is different on a map, for the way that is played now. */
const ruleOf = k => { const r = MAP_RULES[k], words = isExplorer() ? r.plain : r.text; return k && words ? `<b>${r.name}:</b> ${safe(words)}` : ''; };
const ruleLine = k => ruleOf(k) && `<br><span class="rule">${ruleOf(k)}</span>`;
const aboutMap = k => `<div class="plan">${planOf(k)}<p><b>${MAPS[k].name}</b><br>${safe(MAPS[k].note)}${ruleLine(k)}<br><span class="dim">${WEATHER[MAPS[k].air]}${MAPS[k].night ? ', night' : ''}</span></p></div>`;
let building = 0;
/** The city behind the title follows at once, but not every step of somebody who leafs through the maps. */
const chooseMap = k => { state.map = (k + MAPS.length) % MAPS.length; clearTimeout(building); building = setTimeout(() => { if (mode === 'menu' && !dead) setStage(); }, 220); };
/** The map item, where a click opens all of them. In a game the map stays. */
const mapItem = again => { const i = {...value('MAP', MAPS[state.map].name, by => chooseMap(state.map + by), again), more: () => aboutMap(state.map)}, act = i.act; return {...i, act: by => by ? act(by) : maps(() => again(0))}; };
function maps(from) {
  show('MAP', `<div class="maps" role="group" aria-label="Maps">${MAPS.map((m, k) => `<button data-map="${k}"${k === state.map ? ' data-first' : ''} aria-pressed="${k === state.map}">${planOf(k)}<small>${m.name}</small></button>`).join('')}</div>
    <div id="mapText"></div>`, [{label: 'DONE', act: from}], {escape: from, wide: true});
  const text = k => { $('mapText').innerHTML = `<p><b>${MAPS[k].name}</b><br>${safe(MAPS[k].note)} <span class="dim">${WEATHER[MAPS[k].air]}${MAPS[k].night ? ', night' : ''}.</span>${ruleLine(k)}</p>`; };
  for (const b of page.querySelectorAll('[data-map]')) {
    b.onfocus = b.onpointerenter = () => text(Number(b.dataset.map));
    b.onclick = () => {
      chooseMap(Number(b.dataset.map));
      save();
      page.querySelectorAll('[data-map]').forEach(o => o.setAttribute('aria-pressed', o === b));
      sound.start(); sound.click();
      text(state.map);
    };
  }
  text(state.map);
}
/** The level item, where a click opens all 25 levels. */
const levelLink = again => { const i = levelItem(again), act = i.act; return {...i, act: by => by ? act(by) : levels(() => again(0))}; };

function title(at = 0) {
  if (!state.audience) { agePage(); return; }
  if (!state.warned) { advice(); return; }
  if (!state.chosen) { hero(() => title()); return; }
  mode = 'menu';
  hud.hidden = true;
  sound.title(true);
  const run = state.run, best = bests()[state.level], again = k => title(typeof k === 'number' ? k : 0), city = run && run.place === 'gate' ? 'gate' : 'city';
  show('TIME TORCH', `<p class="sub">Burn a little time. Bring the coin home.</p>
    <p class="gold">The torch is carried by ${safe(state.name)}.</p>
    <p id="turn" class="gold">Turn the phone sideways to play.</p>
    <p class="${isExplorer() ? 'gold' : 'dim'}">${isExplorer() ? `EXPLORER MODE: no weapons, no guard machines, no chases.${state.audience === 'oldEnough' ? '' : ' It follows from the year of birth. SETTINGS, DELETE SAVED DATA asks for it again.'}` : `${isRoyale() ? `BATTLE ROYALE: you against ${whoFor(state.rivals)}. The last one standing wins.${best ? `<br>Best on this level: place ${best.place}, ${best.score} points` : ''}` : isZombies() ? 'ZOMBIES: the city has fallen asleep on its feet. Weapons, cars, nobody to help.' : 'FULL GAME: armed guard machines, weapons, cars and police.'}${state.cleared && !isRoyale() ? `<br>Vaults ${state.cleared}${best ? `, best rank on this level ${RANKS[best.rank]}, best score ${best.score}` : ''}` : ''}`}</p>`,
  [...(isRoyale() ? [{label: 'START THE MATCH', act: () => start(null), more: () => `<p>One life. ${state.rivals} rivals, ${LEVELS[state.level].name}. You begin somewhere in the city with a pistol; better weapons lie on the pavements.</p>`}] : [...(run ? [{label: `CONTINUE: VAULT ${run.vault}`, act: () => start(run, city)}] : []),
    {label: 'STORY CAMPAIGN', act: () => talePage(again), more: () => `<p><b>${TALE.name}</b><br>Five acts in five cities, from Beginner to Master. You wake up on a seventh floor, and an hour of your life is gone.</p>${state.tale.scene ? `<p class="gold">You are at ${sceneName(state.tale.scene)}.</p>` : ''}`},
    {label: 'START AT THE VAULT GATE', act: () => start(null, 'gate'), more: () => `<p>Straight to the maze.${isExplorer() ? '' : isZombies() ? ' They stand in front of the gate.' : ' Guard machines stand in front of you.'} The city lies behind you.</p>`},
    {label: 'START IN THE CITY', act: () => start(null, 'city'), more: () => isZombies() ? '<p>Find a car, drive north and find the vault maze. Whoever walks in the streets is not awake.</p>' : `<p>Take a car, drive north and find the vault maze. The streets have traffic, people and police.${isExplorer() ? '' : ' The guard machines wait at the maze, 270 m away.'}</p>`}]),
    ...(isExplorer() && state.audience === 'oldEnough' ? [{label: 'SWITCH TO THE FULL GAME', act: () => { state.explorer = false; save(); setStage(); title(); }, more: () => '<p>With weapons, guard machines and police.</p>'}] : []),
    ...modeItem(again), mapItem(again), levelLink(again), {label: 'YOUR CHARACTER', act: () => hero(again)},
    {label: 'TUTORIAL', act: () => tutorial(again)}, {label: 'RECORDS', act: () => records(again)}, {label: 'HOW TO PLAY', act: () => controls(again)}, {label: 'SETTINGS', act: () => settings(again)}, {label: 'AGE AND CONTENT', act: () => ratings(again)}, {label: 'CREDITS', act: () => credits(again)}], {big: true, at});
}

const ROMAN = ['I', 'II', 'III', 'IV', 'V'], tierOf = act => LEVELS[levelOfAct(act)].name.replace(/ \d$/, '');
const sceneName = n => { const act = Math.floor(n / SCENES), s = TALE.acts[act].scenes[n % SCENES]; return `${act + 1}.${n % SCENES + 1}  ${s.title}`; };
/** The story campaign: go on, or any act from its first scene. */
function talePage(from, at = 0) {
  const t = state.tale, all = t.done === (1 << ACTS) - 1;
  show(TALE.name, `<p class="sub">A story in five acts, one for each difficulty. ${isExplorer() ? 'In explorer mode nobody shoots: you search and you talk.' : 'What you say to people is remembered.'}</p>${all ? '<p class="gold">You have seen how it ends. There is another ending.</p>' : ''}`, [
    ...(t.scene ? [{label: `CONTINUE: ${sceneName(t.scene)}`, act: () => startTale(t.scene)}] : []),
    ...TALE.acts.map((a, k) => ({label: `ACT ${ROMAN[k]}: ${a.name}`, act: () => sceneMenu(k, () => talePage(from, k + (t.scene ? 1 : 0))), more: () => `<p><b>${tierOf(k)}, ${MAPS[a.map].name}</b>${t.done >> k & 1 ? ' <span class="gold">done</span>' : ''}<br>${a.about}</p>${starRow(k)}`})),
    ...(t.seen ? [{label: 'CASE FILE', act: () => caseFile(() => talePage(from, ACTS + (t.scene ? 1 : 0))), more: () => '<p>Whom you have met, what you said, and what was found.</p>'}] : []),
    {label: 'BACK', act: () => from()}], {escape: () => from(), at: at || (t.scene ? 0 : nextAct(t.done))});
}
const stars = () => state.tally[FEATS.counts.indexOf('stars')] || 0, tapes = () => state.tally[FEATS.counts.indexOf('tapes')] || 0;
const bitsOf = (bits, from, count) => Array.from({length: count}, (_, k) => bits >> from + k & 1), sum = list => list.reduce((a, b) => a + b, 0);
const starSign = has => `<span class="star${has ? ' has' : ''}" role="img" aria-label="${has ? 'star earned' : 'no star yet'}">${has ? '\u2605' : '\u2606'}</span>`;
const starRow = act => `<p>${bitsOf(stars(), act * SCENES, SCENES).map(starSign).join(' ')} &nbsp; <span class="dim">${small(tapesTitle(state.tale))}: ${sum(bitsOf(tapes(), act * TAPES, TAPES))} of ${TAPES}</span></p>`;
/** What the star of a scene asks for. The time depends on the city: it is told when the scene begins. */
const starFor = s => { const extra = isExplorer() ? s.plainExtra : s.extra; return extra === 'quick' ? 'BE QUICK' : textOf(extra, 0); };
/** Every scene that has been seen can be played again. */
function sceneMenu(act, from) {
  const t = state.tale, a = TALE.acts[act];
  show(`ACT ${ROMAN[act]}: ${a.name}`, `<p class="sub">${tierOf(act)}, ${MAPS[a.map].name}. ${a.about}</p>`, [
    ...a.scenes.map((s, k) => {
      const n = act * SCENES + k, open = !k || t.seen >> n & 1;
      return {label: `<span class="scene">${starSign(stars() >> n & 1)} &nbsp;${act + 1}.${k + 1} &nbsp;${open ? s.title : '. . .'}</span>`, act: () => { if (open) startTale(n); }, more: () => open ? `<p>${isExplorer() && s.plain ? s.plain : s.task}</p><p class="${stars() >> n & 1 ? 'gold' : 'dim'}">For the star: ${starFor(s)}</p>` : '<p class="dim">You have not come as far as this.</p>'};
    }),
    {label: 'BACK', act: from}], {escape: from});
}
/** CASE FILE: everything that is known, in the order of the story. */
function caseFile(from) {
  const t = state.tale, met = [...new Set(TALE.acts.flatMap((a, act) => a.scenes.map((s, k) => s.who >= 0 && isPast(t, act * SCENES + k) ? TALKS.cast[s.who].who : '')).filter(Boolean))];
  const known = TALE.acts.flatMap((a, k) => k && t.seen >> k * SCENES & 1 ? a.recap.map(id => lineOf(id)[1]) : []), said = TALE.choices.filter(c => isPast(t, c.scene)).map(c => t.kept & c.bit ? c.yes : c.no);
  const found = TALE.tapes.map(([title, [id]], n) => ({n, title, id})).filter(o => tapes() >> o.n & 1), list = l => l.length ? `<ul>${l.map(s => `<li>${safe(s)}</li>`).join('')}</ul>` : '<p class="dim">Nothing yet.</p>';
  show('CASE FILE', `<div id="records"><div><h2>WHAT YOU KNOW</h2>${list(known)}<h2>WHAT YOU SAID</h2>${list(said)}</div>
    <div><h2>WHOM YOU HAVE MET &nbsp; ${met.length}</h2>${list(met)}<h2>STARS &nbsp; ${sum(bitsOf(stars(), 0, LAST))} / ${LAST}</h2>${TALE.acts.map((a, k) => `<p>${bitsOf(stars(), k * SCENES, SCENES).map(starSign).join(' ')} &nbsp; ${a.name}</p>`).join('')}<h2>${tapesTitle(state.tale)} &nbsp; ${found.length} / ${TALE.tapes.length}</h2>${found.length ? '' : '<p class="dim">Two are hidden in the house of every act. Listen on the stairs, and look on the roof.</p>'}</div></div>`, [
    ...found.map(o => ({label: `TAPE ${o.n + 1}: ${o.title}`, act: () => sound.speak(o.id), more: () => `<p><i>${safe(lineOf(o.id)[1])}</i></p>`})),
    {label: 'BACK', act: () => { sound.hush(); from(); }}], {escape: () => { sound.hush(); from(); }, look: 'records', at: found.length});
}
/** An act is over: the next one is in another city. */
function actPage(act) {
  mode = 'pause';
  release();
  sound.pause();
  hud.hidden = true;
  const last = act === ACTS - 1, next = TALE.acts[act + 1], again = () => actPage(act);
  const report = `<p class="sub">THIS ACT</p>${starRow(act)}${TALE.choices.filter(c => Math.floor(c.scene / SCENES) === act).map(c => `<p>${state.tale.kept & c.bit ? c.yes : c.no}</p>`).join('')}`;
  show(last ? 'THE END' : `ACT ${ROMAN[act]} IS OVER`, (last ? `<p class="gold">${state.tale.kept & TALKS.kept.hour ? 'The city clock is one hour late. Nobody will ever know why.' : 'It is eight past seven, and all the clocks are running.'}</p><p>${TALE.name}: 25 scenes in five cities. Thank you for playing.</p><p class="dim">Other answers lead to another ending.</p>`
    : `${next.recap.map(id => `<p>${lineOf(id)[1]}</p>`).join('')}<p class="gold">ACT ${ROMAN[act + 1]}: <b>${next.name}</b></p><p>${next.about}</p><p class="dim">${tierOf(act + 1)}, ${MAPS[next.map].name}</p>`) + report, [
    ...(last ? [] : [{label: `GO ON WITH ACT ${ROMAN[act + 1]}`, act: () => startTale((act + 1) * SCENES)}]),
    {label: 'PLAY A SCENE OF THIS ACT AGAIN', act: () => sceneMenu(act, again)}, {label: 'CASE FILE', act: () => caseFile(again)},
    ...(won ? [{label: 'SHARE YOUR RESULT', act: () => sharePage(again)}] : []),
    ...(last ? [{label: 'CREDITS', act: () => credits(again)}] : []),
    {label: 'BACK TO THE TITLE', act: () => { release(); setStage(); title(); }}]);
}
function levels(from) {
  const tiers = ['BEGINNER', 'NORMAL', 'HARD', 'VERY HARD', 'MASTER'];
  show('DIFFICULTY', `<div class="levels" role="group" aria-label="Levels">${tiers.map((t, i) => `<span>${t}</span>` + [0, 1, 2, 3, 4].map(k => { const n = i * 5 + k, b = bests()[n]; return `<button data-level="${n}"${n === state.level ? ' data-first' : ''} aria-label="${LEVELS[n].name}" aria-pressed="${n === state.level}">${k + 1}<small>${b ? RANKS[b.rank] : ''}</small></button>`; }).join('')).join('')}</div>
    <div id="levelText"></div>`, [{label: 'DONE', act: from}], {escape: from});
  const text = () => { $('levelText').innerHTML = `<p><b>${LEVELS[state.level].name}</b></p>` + levelItem(from).more(); };
  for (const b of page.querySelectorAll('[data-level]')) b.onclick = () => {
    state.level = Number(b.dataset.level);
    save();
    page.querySelectorAll('[data-level]').forEach(o => o.setAttribute('aria-pressed', o === b));
    sound.start(); sound.click();
    text();
  };
  text();
}

let sure = false;
function settings(from, at = 0) {
  const again = k => settings(from, k), set = (label, text, change) => value(label, text, change, again);
  if (!at) sure = false;
  show('SETTINGS', '', [
    set('VOLUME', percent(state.volume), by => { state.volume = stepped(state.volume, by, 0.1, 0, 1); }),
    set('MUSIC', percent(state.music), by => { state.music = stepped(state.music, by, 0.1, 0, 1); }),
    set('LOOK SPEED', percent(state.speed), by => { state.speed = stepped(state.speed, by, 0.1, 0.2, 3); }),
    set('INVERT UP / DOWN', onOff(state.invert), () => { state.invert = !state.invert; }),
    ...(touch.used ? [] : [{label: 'CHANGE THE KEYS', act: () => keyPage(again)}]),
    set('TEXT SIZE', percent(state.text), by => { state.text = stepped(state.text, by, 0.25, 1, 1.5); }),
    set('RADIO SUBTITLES', onOff(state.subtitles), () => { state.subtitles = !state.subtitles; }),
    {...set('COLOR VISION', SIGHTS[state.sight], by => { useSight(state.sight = (state.sight + (by < 0 ? SIGHTS.length - 1 : 1)) % SIGHTS.length); }), more: () => '<p class="dim">Shifts colors which you tell apart badly to others. On the maps, every mark also has a shape of its own.</p>'},
    {...set('CALM EFFECTS', onOff(state.calm), () => { state.calm = !state.calm; }), more: () => '<p class="dim">No muzzle flashes, no blinking police lights, a softer torch.</p>'},
    ...modeItem(again), levelItem(again),
    // Younger players always play in explorer mode, so there is nothing to choose.
    ...(state.audience === 'oldEnough' && !(mode === 'pause' && (game.royale || game.tale)) ? [{...set('EXPLORER MODE (NO WEAPONS)', onOff(state.explorer), () => {
      state.explorer = !state.explorer;
      // A match is started from the title: here a vault goes on.
      if (mode === 'pause' && state.game === 'royale') state.game = 'heist';
      if (mode === 'pause') { game.setMode(isExplorer(), isZombies()); remember(); } else setStage();
    }), more: () => `<p class="dim">${mode === 'pause' ? 'A change starts the vault again.' : 'On: no weapons, no guard machines, no police chases.'}</p>`}] : []),
    {label: sure ? 'REALLY DELETE RESULTS AND SETTINGS?' : 'DELETE SAVED DATA', act: () => {
      if (!sure) { sure = true; again(items.length - 2); return; }
      try { localStorage.removeItem(KEY); } catch { /* nothing was saved */ }
      location.reload();
    }},
    {label: 'BACK', act: () => from()}], {escape: () => from(), at});
}

/** TUTORIAL: every part can be played again, as often as somebody likes. In the pause menu only those for what is played right now. */
function tutorial(from, at = 0) {
  const paused = mode === 'pause', now = paused ? Lessons.modeOf(game) : isRoyale() ? 3 : isZombies() ? 2 : isExplorer() ? 1 : 0;
  const parts = Lessons.PARTS.map((p, k) => k).filter(k => Lessons.offered(k, isExplorer()) && (!paused || (Lessons.fits(k, now) && !(k === Lessons.WEAPONS && game.state === 'complete')))), isDone = k => k === Lessons.HEIST ? state.taught : Lessons.finished(state.lessons, k);
  const act = k => {
    if (!paused) {
      if (!Lessons.fits(k, now)) { state.game = ['heist', 'heist', 'zombies', 'royale'][Lessons.PARTS[k].modes[0]]; save(); }
      start(null, k === Lessons.WEAPONS ? 'gate' : 'city', k);
      return;
    }
    if (k === Lessons.HEIST) { game.lesson = 0; game.deeds = {}; game.learn.begin(-1); state.taught = false; save(); } else {
      game.lesson = LESSONS.length;
      if (k === Lessons.WEAPONS) { game.restart(state.level); remember(); }
      game.learn.begin(k);
    }
    resume();
  };
  show('TUTORIAL', `<p>One thing at a time, while you play. A step ends when you have really done it.</p>${paused ? '<p class="dim">The parts about the other game modes start from the title.</p>' : ''}`, [
    ...parts.map(k => ({label: `${Lessons.PARTS[k].title}${isDone(k) ? '  -  DONE' : ''}`, act: () => act(k), more: () => `<p>${Lessons.PARTS[k].about}</p><p class="${isDone(k) ? 'dim' : 'gold'}">${Lessons.PARTS[k].size} steps${k && !isDone(k) ? `, and $${LEARN.prize} for the shops` : ''}</p>${paused && k === Lessons.WEAPONS ? '<p class="gold">The vault starts again, at its gate.</p>' : ''}`})),
    {label: 'BACK', act: () => from()}], {escape: () => from(), at: at || Math.max(0, parts.findIndex(k => !isDone(k)))});
}
function controls(from) {
  const K = keyFor, walk = ['forward', 'left', 'back', 'right'].map(K).join(' ');
  const rows = [['Walk, look', `${walk}, mouse or arrow keys`, 'Left stick, right stick'], ['Run, jump', `${K('run')}, ${K('jump')}`, 'Click left stick, A'], ['Crouch, take cover', K('crouch'), 'D-pad down'], ['Lie down, crawl', K('lie'), 'hold D-pad down'], ...(isRoyale() ? [] : [['Time Torch', `hold ${K('torch')}`, 'hold B', 1]]), ['Get in / out, talk, buy', K('use'), 'Y'], ['Drive', `${walk}, ${K('jump')} handbrake`, 'RT, LT, left stick, A'],
    ...(isZombies() || isRoyale() ? [] : [['Side quest: yes, no', `${K('yes')}, ${K('no')}`, 'D-pad up, down']]),
    ...(isExplorer() ? [] : [['Aim, fire', 'Right, left mouse button', 'LT, RT'], ['Reload, weapon', `${K('reload')}, 1-7 or mouse wheel`, 'X, LB / RB']]), ['Character: clothes and bags', K('things'), 'View'], ['Your items', K('items'), 'View, then RB'], ...(isExplorer() ? [] : [['Use a first-aid kit', K('heal'), 'D-pad up']]), ['Put down a clothing item', K('putdown'), 'D-pad left'], ['Take a photo', K('photo'), 'Click right stick'], ['Menu', 'Esc or P', 'Start']];
  show('HOW TO PLAY', `<table><tr><th></th><th>KEYBOARD AND MOUSE</th><th>GAMEPAD</th></tr>${rows.map(r => `<tr${r[3] ? ' class="mark"' : ''}><td>${r[0]}</td><td>${r[1]}</td><td>${r[2]}</td></tr>`).join('')}</table>
    <p>Touch screen: drag on the left to walk or drive, on the right to look. CAR gets in and out${isExplorer() ? '' : ', FIRE aims by itself'}. Hold CROUCH to lie down.</p>
    <p>${isRoyale() ? 'The Time Torch does not burn in this mode: everybody has the same time.' : 'The torch burns for 5 seconds and refills by itself. The vault clock slows down with the world, so a well used torch saves time and gives a better rank.'}</p>
    <p class="dim">${isRoyale() ? 'Battle royale: one life, no rewind. Outside the ring of light your health runs out. Whoever has red lights or red eyes is after you; the others fight each other.' : 'If you go down in a vault, time rewinds to its gate. It is the same maze again, but a rewind costs rank. From the third try on, the damage you do stays.'}</p>`, [{label: 'BACK', act: () => from()}], {wide: true, escape: () => from()});
}
function ratings(from) {
  const mine = region();
  show('AGE AND CONTENT', `<table><tr><th>REGION</th><th>RECOMMENDED AGE</th><th></th></tr>${REGIONS.map(r => `<tr${r === mine ? ' class="mark"' : ''}><td>${safe(r.name)}</td><td>${r.age}+</td><td>${r === mine ? 'your region' : ''}</td></tr>`).join('')}</table>
    <p class="gold">These ages are the author's own recommendation for the full game. No rating board has rated it.</p>
    <p>Why: realistic-looking weapons used against human-shaped machines and zombies, a battle royale among machines and zombies, car theft, police chases. No blood, no harm to passers-by, no bad language, no gambling, no purchases with real money, no contact with strangers.</p>
    <p class="dim">Now active: ${isExplorer() ? 'explorer mode, without weapons, machines and chases' : isZombies() ? 'full game, mode ZOMBIES' : isRoyale() ? 'full game, mode BATTLE ROYALE' : 'full game'}.</p><p class="dim">${FLASH}</p>`, [{label: 'BACK', act: () => from()}], {wide: true, escape: () => from()});
}
/** CHANGE THE KEYS: an action is chosen, then the next key belongs to it. */
let waitFor = null;
function keyPage(from, at = 0, note = 'Choose an action, then press its new key. If another action had that key, the two change places. The gamepad stays as it is.') {
  const list = Keys.ACTIONS.map((a, k) => ({...a, k})).filter(a => !a.weapons || !isExplorer()), again = (n, text) => keyPage(from, n, text), leave = () => { waitFor = null; from(); };
  show('CHANGE THE KEYS', `<p>${note}</p>`, [
    ...list.map((a, n) => ({label: a.title, key: waitFor && waitFor.k === a.k ? '...' : safe(state.keys[a.k]), act: () => {
      waitFor = {k: a.k, done: text => { waitFor = null; again(n, text); }};
      again(n, 'Press the new key. Esc: leave it as it is.');
    }})),
    {label: 'ALL KEYS AS IN THE BEGINNING', act: () => { waitFor = null; state.keys = Keys.first(); save(); again(list.length, 'Every key is as in the beginning.'); }},
    {label: 'BACK', act: leave}], {escape: leave, at, look: 'keys'});
}
/** The key that was waited for. */
function takeKey(code) {
  const name = Keys.nameOf(code), {k, done} = waitFor;
  if (code === 'Escape') { done(); return; }
  if (!name) { done('The game needs this key for something else.'); return; }
  state.keys = Keys.assign(state.keys, k, name);
  save();
  done(`${Keys.ACTIONS[k].title}: ${safe(name)}`);
}
/** A text with the [keys] as they are now; the words for gamepad and touch screen stay. */
const keyed = text => usingPad || touch.used ? text : Keys.written(text, state.keys);
const keyFor = id => safe(Keys.keyOf(state.keys, id));
/** RECORDS: what was counted on this device, and the achievements. */
function records(from) {
  const t = state.tally, feats = Feats.offered(isExplorer()), best = Object.values(state.best).reduce((most, b) => Math.max(most, b && b.score || 0), 0);
  show('RECORDS', `<div id="records"><div><h2>WHAT YOU HAVE DONE</h2><table>${Feats.lines(isExplorer()).map(l => `<tr><td>${l.title}</td><td>${Feats.value(l.what, t)}</td></tr>`).join('')}${best ? `<tr><td>Best score</td><td>${best}</td></tr>` : ''}</table></div>
    <div><h2>ACHIEVEMENTS &nbsp; ${feats.filter(f => Feats.has(f, t)).length} / ${feats.length}</h2><table class="feats">${feats.map(f => `<tr${Feats.has(f, t) ? ' class="has"' : ''}><td>${f.title}</td><td>${f.text}</td><td>${Feats.progress(f, t)}</td></tr>`).join('')}</table></div></div>`,
  [{label: `PEOPLE OF THE CITY   ${storiesHeard().length} / ${SCRIPTS.stories.length}`, act: () => people(() => records(from))}, {label: 'BACK', act: () => from()}], {escape: () => from(), look: 'records', at: 1});
}
const storiesHeard = () => SCRIPTS.stories.map((s, k) => k).filter(k => state.tally[FEATS.counts.indexOf('stories')] >> k & 1);
/** Everybody has a story. Those one has heard can be heard again; for the others it says where to look. */
function people(from) {
  const has = new Set(storiesHeard()), leave = () => { sound.quiet(); from(); };
  let part = 0, last = -1;
  show('PEOPLE OF THE CITY', `<p class="sub">Everybody lives in the same minute, and each of them knows a small piece of why. Stop next to somebody, talk, and ask who they are.</p>`, [
    ...SCRIPTS.stories.map((s, k) => ({label: has.has(k) ? s.name : '. . .', act: () => { if (!has.has(k)) return; part = last === k ? 1 - part : 0; last = k; sound.start(); sound.tell(`${s.voice}Who${part + 1}`); },
      more: () => has.has(k) ? `<p><i>${safe(s.first)}</i></p><p><b>${safe(s.asked)}</b></p><p><i>${safe(s.second)}</i></p>` : `<p class="dim">Not heard yet. ${safe(s.where)}</p>`})),
    {label: 'BACK', act: leave}], {escape: leave, look: 'people', at: SCRIPTS.stories.length});
}
/** One after the other, while the game goes on. */
let newFeats = [], featAt = -9, featFor = 5; // -1: the rule of the map
function showFeats() {
  const e = $('feat'), age = game.real - featAt;
  if (newFeats.length && (age > featFor || age < 0)) {
    const k = newFeats.shift(), f = k.head ? k : k < 0 ? {title: rule().name, text: game.explorer ? rule().plain : rule().text} : FEATS.feats[k];
    featAt = game.real;
    featFor = k < 0 ? 9 : 5;
    e.querySelector('h2').textContent = k.head || (k < 0 ? 'THE RULE OF THIS MAP' : 'ACHIEVEMENT');
    e.querySelector('b').textContent = f.title;
    e.querySelector('p').textContent = f.text;
    if (k >= 0) sound.event({type: 'unlocked'}, {x: 0, y: 0, yaw: 0});
    e.classList.add('out');
    e.hidden = false;
    void e.offsetWidth;
  }
  const now = game.real - featAt;
  e.classList.toggle('out', !(now >= 0 && now < featFor - 0.3));
  e.hidden = !(now >= 0 && now < featFor);
}
function credits(from) {
  show('CREDITS', `<p>Idea, direction and development: <b>lightgo-la</b>, <a href="https://github.com/lightgo-la" target="_blank" rel="noopener">github.com/lightgo-la</a>. Source code: <a href="https://github.com/lightgo-la/Time-Torch" target="_blank" rel="noopener">github.com/lightgo-la/Time-Torch</a></p>
    <p>Made for the <a href="https://starfieldlabs.ai/ai-hackathons/ultimate-ai-game-hackathon" target="_blank" rel="noopener">Ultimate AI Game Hackathon</a>, held online by Starfield Labs (before: lablab.ai) with ElevenLabs as a partner, from 30 November 2026 to 31 January 2027. One developer directed one AI agent.</p>
    <p>Code, shaders, figures, story and tests: written with Claude Code (Claude Opus 5.5 and 5.6, Anthropic). Voices, sound effects and music: made with ElevenLabs. No image or 3D generator was used.</p>
    <p>This browser edition is a separate program in JavaScript and WebGL, without Unreal Engine and without any content of Epic Games. It uses the same levels, jobs, city plan and scores as the <a href="../">Windows version</a>; both are tested to build exactly the same mazes and streets. Only text, sound recordings and pictures of maze walls, signs, posters and icons are loaded, and those were calculated or drawn by code as well: nothing comes from an image generator.</p>
    <p>No account, no cookies, no tracking. Settings and results stay in this browser.</p>
    <p class="dim">Copyright 2026 The Time Torch authors. Own code and art under the Apache License 2.0. All people, shops and places are invented. The Bitcoin in the story is only a prop.</p>`, [{label: 'BACK', act: () => from()}], {wide: true, escape: () => from()});
}
/** At a counter: the game waits, the shop goes on. What is chosen can be seen on the player. */
let keeperSays = '';
function shopPage(keeper, at = 0, note = '') {
  const folk = game.folk, k = FOLK.keepers[keeper.house.kind], offers = folk.offers(keeper), wear = o => { if (o && o.what === 'clothes') { const {slot, choice} = placeOf(o.which); tried = state.look.slice(); tried[slot] = choice; behind = slot === BACK; } else { tried = null; behind = false; } };
  const name = o => o.what === 'clothes' ? (({slot, choice}) => WARDROBE[slot].choices[choice].name)(placeOf(o.which)) : o.name;
  const buy = (o, n) => {
    const r = folk.buy(keeper, o);
    for (const e of game.events.splice(0)) handle(e);
    save();
    shopPage(keeper, Math.min(n, folk.offers(keeper).length), r.ok && !r.kept ? `${name(o)}: yours.` : r.text);
  };
  show(k.place, `<p class="gold">You have $${folk.money}.</p><p id="said" role="status"><b>${folk.word(keeper).who}</b> &nbsp;${safe(keeperSays || k.hi[0])}</p>${note ? `<p class="gold" role="status">${safe(note)}</p>` : ''}`, [
    ...offers.map((o, n) => ({label: name(o), price: o.price, act: () => buy(o, n), more: () => { wear(o); const no = folk.reason(o), good = GOOD_OF[o.what]; return `<p class="${no ? 'gold' : 'dim'}">${no || `${o.about}${good === undefined ? '' : folk.way(o) === 'keep' ? ` It goes into your bag: you carry ${game.bag.count(good)} of ${game.bag.room}.` : ' You use it at once.'}`}</p>`; }})),
    ...(word => [{label: word.label, act: () => { word.say(); for (const e of game.events.splice(0)) handle(e); save(); shopPage(keeper, offers.length); }, more: () => { wear(null); return ''; }}])(folk.word(keeper)),
    {label: 'LEAVE', act: resume, more: () => { wear(null); return offers.length ? '' : '<p class="dim">You have everything that is sold here.</p>'; }}], {escape: resume, at, pose: true});
}
function openShop(keeper) {
  if (mode !== 'play') return;
  pause(true);
  sound.start();
  if (canChange()) framed = frameHero(Math.atan2(keeper.y - game.player.y, keeper.x - game.player.x) + 2.6); // the counter is behind the player
  shopPage(keeper);
}
/** Somebody in the city says something. The radio comes first: then it is only read. But about a job Wick waits, and says his line again. */
function voice(e) {
  keeperSays = e.text;
  if (mode === 'play') {
    if (e.first) {
      if (radio.now && game.real < radio.until) radio.queue.unshift(radio.now);
      radio.now = null;
      sound.hush();
    } else if (radio.queue.length || (game.real < radio.until && (radio.now || !e.asked))) { handle({type: 'message', text: `${e.who}: ${e.text}`, seconds: 2.6, tone: 'pale'}); return; }
    $('radio').classList.remove('WICK', 'HERO', 'ELDER', 'ROSA');
    write($('radio').firstElementChild, e.who);
    write($('radio').lastElementChild, e.text);
    $('radio').classList.toggle('show', state.subtitles && !e.chat);
    radio.until = game.real + 1.2 + e.text.length * 0.055;
  }
  sound.says(state.man && e.name.startsWith('B_') ? 'BM' + e.name.slice(1) : state.man && /^T_(Elder|Coat)/.test(e.name) ? e.name + 'M' : e.name, e, {x: game.cam.x, y: game.cam.y, yaw: look.yaw});
}
/** The character window in the middle of the game. */
function openThings() {
  if (mode !== 'play') return;
  if (game.player.car) { handle({type: 'message', text: 'GET OUT OF THE CAR TO CHANGE CLOTHES', seconds: 2, tone: NEWS}); return; }
  if (!canChange()) return;
  pause();
  things(resume);
}
function pause(loud = false) {
  if (mode !== 'play') return;
  mode = 'pause';
  pausedAt = performance.now();
  release();
  sound.stays = loud;
  if (!loud) sound.pause();
  hud.hidden = true;
  if (!loud) pausePage();
}
/** SHARE YOUR RESULT: the last vault of this session. */
let taught = {step: -1, since: 0, said: false}; // the step of the tutorial Wick talks about
let won = null, cardUrl = '';
function sharePage(from) {
  const r = won;
  renderer.draw(game, 0); // as in takePhoto
  offer({title: 'SHARE YOUR RESULT', card: shareCard(canvas, r), words: shareText(r), alt: `${r.royale ? `Place ${r.place} of ${r.crowd + 1}` : `Vault ${r.vault} secured`}, rank ${RANKS[r.rank]}`, lead: 'Keep a picture of your result.',
    name: r.royale ? `TimeTorch_Place${r.place}.png` : `TimeTorch_Vault${r.vault}.png`}, from);
}
/** A picture to keep, and for who is old enough to post about it. */
async function offer({title, card, words, alt, lead, name, more = []}, from) {
  const old = state.audience === 'oldEnough', note = t => { if ($('note')) $('note').textContent = t; }, picture = new Promise(done => card.toBlob(done, 'image/png'));
  let file = null;
  const page = () => show(title, `<p>${old ? safe(words) : lead}</p><img id="card" alt="${alt}" style="aspect-ratio:${card.width}/${card.height}" src="${cardUrl}">
    ${old ? '<p class="dim">The game posts nothing by itself: it opens the page of the network, and you decide there. Save the picture first to add it to the post.</p>' : ''}<p id="note" class="gold" role="status"></p>`, [
    ...(old && navigator.canShare && navigator.canShare({files: [file]}) ? [{label: 'SHARE WITH THE PICTURE', act: () => navigator.share({files: [file], text: `${words} ${SHARE.page}`}).catch(e => { if (e.name !== 'AbortError') note('This device did not share it. SAVE THE PICTURE works as well.'); })}] : []),
    ...(old ? SHARE.sites.map(s => ({label: 'POST ON ' + s.name, act: () => { window.open(shareLink(s, words), '_blank', 'noopener'); note('Opened in a new tab. You decide there what is posted.'); }})) : []),
    ...(old ? [{label: 'COPY THE TEXT', act: async () => { try { await navigator.clipboard.writeText(`${words} ${SHARE.page}`); note('Copied, with the link to the game.'); } catch { note('The browser did not allow copying.'); } }}] : []),
    {label: 'SAVE THE PICTURE', act: () => { const a = document.createElement('a'); a.href = cardUrl; a.download = name; a.click(); note('Saved with your downloads.'); }},
    ...more, {label: 'BACK', act: from}], {escape: from});
  const blob = await picture;
  if (mode !== 'pause') return;
  URL.revokeObjectURL(cardUrl);
  cardUrl = URL.createObjectURL(blob);
  file = new File([blob], name, {type: 'image/png'});
  page();
}
function shareNow() {
  if (mode !== 'play' || !won || game.real >= resultUntil) return;
  pause();
  sharePage(resume);
}
/** After a match: what it was worth, and another one. */
function matchPage(at = 0) {
  const r = game.royale.result, again = () => matchPage();
  mode = 'pause';
  release();
  sound.pause();
  hud.hidden = true;
  show(r.place === 1 ? 'THE LAST ONE STANDING' : `PLACE ${r.place} OF ${r.crowd + 1}`, `<p>${r.crowd} rivals, ${LEVELS[r.level].name}</p>
    <p class="gold">Rank ${RANKS[r.rank]}, ${r.score} points${r.isBest ? ' - new best' : ''}</p>
    <p class="dim">${r.out} ${outWord(r.crowd)}, ${time(r.seconds)}</p>${r.fresh && r.fresh.length ? `<p class="gold">New in your wardrobe: ${r.fresh.join(', ')}</p>` : ''}`, [
    {label: 'PLAY AGAIN', act: () => start(null)}, {label: 'SHARE YOUR RESULT', act: () => sharePage(again)},
    ...(r.place === 1 && canChange() ? [{label: 'TAKE A PHOTO', act: () => photoPage(again)}] : []), levelItem(matchPage), {label: 'SETTINGS', act: () => settings(again)}, {label: 'BACK TO THE TITLE', act: () => { setStage(); title(); }}], {at});
}
function pausePage(at = 0) {
  const again = () => pausePage(), teaching = game.lesson < LESSONS.length || game.learn.on, story = game.tale;
  show('PAUSED', `<p>${game.tale ? `${game.tale.title}<br>Act ${ROMAN[game.tale.act]}: ${game.tale.now.name}` : game.royale ? `Battle royale - ${game.royale.alive} of ${game.rivals} rivals left` : `Vault ${game.vault} - ${game.job.name}`}<br><span class="dim">${LEVELS[game.level].name}${game.explorer ? ', explorer mode' : game.zombies ? ', zombies' : ''}, ${MAPS[C.mapNumber()].name}</span>${ruleLine(C.mapNumber())}</p>`, [
    {label: 'RESUME', act: resume},
    ...(canChange() ? [{label: 'TAKE A PHOTO', act: () => photoPage(again)}] : []),
    ...(won ? [{label: 'SHARE THE LAST RESULT', act: () => sharePage(again)}] : []),
    ...(game.royale ? [{label: 'START A NEW MATCH', act: () => start(null)}] : story && !story.vault ? [{label: 'BEGIN THIS SCENE AGAIN', act: () => { resume(); story.again(); }}] : game.state === 'complete' ? [] : [{label: 'RESTART THE VAULT', act: () => { game.restart(story ? game.level : state.level); remember(); resume(); }}]),
    ...(story ? [] : [teaching ? {label: 'SKIP THE TUTORIAL', act: () => { if (!game.royale) { game.lesson = LESSONS.length; state.taught = true; } game.deeds = {}; game.learn.stop(); state.lessons = game.learn.memory; save(); resume(); }} : {label: 'TUTORIAL', act: () => tutorial(again)}]),
    {label: 'YOUR CHARACTER', act: () => hero(again)}, ...(canChange() ? [{label: 'ITEMS', act: () => bagPage(again)}, {label: 'HATS, BAGS AND MORE', act: () => things(again)}] : []),
    {label: 'RECORDS', act: () => records(again)}, {label: 'HOW TO PLAY', act: () => controls(again)}, {label: 'SETTINGS', act: () => settings(again)}, {label: 'AGE AND CONTENT', act: () => ratings(again)}, {label: 'CREDITS', act: () => credits(again)},
    {label: 'BACK TO THE TITLE', act: () => { release(); setStage(); title(); }}], {escape: resume, at});
}
function resume() {
  framed = layDown = otherWindow = tried = photo = null;
  page.dataset.title = ''; // the next menu begins at its top
  armed = behind = false;
  game.outfit = dress(state.look);
  if (game.state === 'complete' && !game.royale && !game.tale && game.level !== state.level) { game.level = state.level; remember(); } // the next vault is the first of the new level
  mode = 'play';
  sound.stays = false;
  sound.title(false);
  menu.hidden = true;
  hud.hidden = false;
  sound.start(true);
  clearInput();
  canvas.focus();
  if (!touch.used) lock();
}
function trouble(text) {
  dead = true;
  mode = 'menu';
  release(); // the mouse is needed for the buttons
  hud.hidden = true;
  sound.pause();
  show('TIME TORCH', `<p>${safe(text)}</p><p>The game needs a current browser with WebGL 2 and a graphics card. There is also a <a href="../">Windows version</a>.</p>`, [{label: 'TRY AGAIN', act: () => location.reload()}, {label: 'DELETE SAVED DATA AND TRY AGAIN', act: () => { try { localStorage.removeItem(KEY); } catch { /* nothing was saved */ } location.reload(); }}]);
}

// ---- a run -------------------------------------------------------------------------------------

const startTale = scene => { state.tale.scene = scene; save(); start(null, 'city', -1, {act: Math.floor(scene / SCENES), scene: scene % SCENES, kept: state.tale.kept}); };
function start(run, place = 'city', part = -1, tale = null) {
  // Asked for at once: a browser gives the mouse only within some seconds of the click, and a slow computer builds the city for longer.
  if (!touch.used) lock();
  const explorer = isExplorer(), royale = isRoyale() && !tale, seed = run ? run.seed : (crypto.getRandomValues(new Uint32Array(1))[0] || 1);
  clearTimeout(building);
  C.useMap(tale ? TALE.acts[tale.act].map : part >= 0 ? 0 : run ? run.map || 0 : state.map); // the tutorial is at home in the first city
  spoken = {since: 0, far: 12};
  game = new Game({level: state.level, vault: run ? run.vault : 1, seed, explorer, zombies: isZombies() && !tale, tale, man: state.man, lesson: part === Lessons.HEIST ? 0 : part > 0 || state.taught || royale ? LESSONS.length : 0, place, rivals: royale ? state.rivals : 0, found: state.found, money: state.money, lessons: state.lessons, upgrades: state.upgrades, bag: state.bag, tally: state.tally});
  if (part > 0) game.learn.begin(part);
  game.place = place;
  game.man = state.man;
  game.outfit = dress(state.look);
  taught = {step: null, since: 0, said: true}; // no step at all, not even "none": the first look sets it
  if (run) game.total = run.total || 0;
  remember();
  look.yaw = game.player.yaw; look.pitch = -0.08;
  radio.queue = [];
  radio.until = 0;
  $('sceneCard').hidden = true; // of the scene before
  clock = null;
  sound.silence();
  sound.title(false);
  hunt = {piece: '', until: 0};
  // The clock of a new game begins at 0: nothing of the last one may wait for its time.
  messageUntil = resultUntil = hitUntil = hurtUntil = matchEnds = 0;
  newFeats = !tale && C.mapNumber() && (explorer ? rule().plain : rule().text) ? [-1] : [];
  featAt = -9;
  $('result').classList.remove('show');
  resume();
  if (royale) {
    say(royaleLines('open', matches++), true);
    game.say(`${game.royale.match.zombies ? whoFor(game.rivals).toUpperCase() : `${game.rivals} RIVALS`} - FIND A BETTER WEAPON BEFORE THEY FIND YOU`, 5);
    return;
  }
  if (tale) return; // it has its own words
  if (part > 0) { game.say(`TUTORIAL: ${Lessons.PARTS[part].title}`, 3); return; }
  say(game.vault === 1 ? linesFor('intro', 1, explorer, 0, game.zombies) : linesFor('vaultOpen', game.vault, explorer, 0, game.zombies), true);
  if (game.vault === 1) say(linesFor('vaultOpen', 1, explorer, 0, game.zombies));
  if (C.mapNumber()) say([C.mapNow().say[0]]);
  if (!explorer) game.say(game.zombies ? place === 'city' ? 'THE COIN IS IN THE VAULT MAZE - FOLLOW THE GOLD MARKER' : 'THEY COME TO NOISE AND TO LIGHT' : place === 'city' ? 'THE GUARD MACHINES ARE AT THE VAULT MAZE - FOLLOW THE GOLD MARKER' : touch.used ? 'GUARDS AHEAD - PRESS FIRE' : usingPad ? 'GUARD MACHINES AHEAD - [LT] AIMS, [RT] FIRES' : 'GUARD MACHINES AHEAD - RIGHT BUTTON AIMS, LEFT BUTTON FIRES', touch.used ? 3.5 : 5);
}
let matches = 0, matchEnds = 0, spoken = {since: 0, far: 12};
const remarks = new Set();
const CITY_FAR = 5; // recordings S_City1 to 5, and S_Dead1 to 5 of the city in which the clocks have stopped
/** What belongs to the map: a sound from far away now and then, and after a while in the streets a second line of Wick. */
function hearMap(dt, outside, busy) {
  const k = C.mapNumber();
  if (!outside) return;
  if ((spoken.far -= dt) < 0) { spoken.far = MAP_FAR[0] + (MAP_FAR[1] - MAP_FAR[0]) * Math.random(); const any = 1 + Math.floor(CITY_FAR * Math.random()); sound.far(game.zombies && (!k || Math.random() < 0.5) ? 'S_Dead' + any : k ? 'S_Map' + k : 'S_City' + any); }
  if (!k) return;
  if (game.royale || busy || remarks.has(k) || (spoken.since += dt) < MAP_LATER || radio.queue.length || game.real < radio.until) return;
  remarks.add(k);
  say([C.mapNow().say[1]]);
}
/** What CONTINUE goes on with. A finished vault stays finished, also when the player leaves before the next one opens. */
const remember = () => { if (game.royale || game.tale) return; const done = game.state === 'complete'; state.run = {level: game.level, vault: game.vault + done, seed: done ? nextSeed(game.seed) : game.seed, explorer: game.explorer, zombies: game.zombies, total: game.total, place: game.place, map: C.mapNumber()}; save(); };

/** The pictures behind the title: the gate with its guards, and the city from above the streets. */
let stage = null;
function setStage() {
  C.useMap(state.map);
  const zombies = isZombies(), gate = new Game({level: 5, seed: 4, vault: 1, zombies, lesson: LESSONS.length}), city = new Game({level: 5, seed: 4, vault: 1, zombies, lesson: LESSONS.length, place: 'city', explorer: !zombies}), p = gate.player;
  city.player.health = Infinity;
  city.maze = gate.maze;
  city.walls = gate.walls;
  Object.assign(p, {x: -5.6, y: -0.6, face: Math.PI + 0.55, pitch: 0, shotAt: -9, combat: true, weapon: 3});
  const pose = (m, x, y, yaw) => Object.assign(m, {x, y, yaw, aiming: false, hunting: true, reach: m.zombie, speed: 0});
  const boss = gate.machines.find(m => m.type === 4), others = gate.machines.filter(m => m !== boss).sort((a, b) => !!b.post - !!a.post);
  pose(boss, -0.9, 0.05, Math.PI);
  pose(others[0], -1.3, -3.6, Math.PI - 0.3);
  pose(others[1], -1.5, 3.4, Math.PI + 0.3);
  stage = {gate, city, at: stage ? stage.at : 0, crew: gate.machines};
  game = gate;
}
const eyeAt = (eye, yaw, pitch, fov, more) => { const c = Math.cos(yaw), s = Math.sin(yaw), cp = Math.cos(pitch), sp = Math.sin(pitch); return {eye, forward: [c * cp, s * cp, sp], right: [-s, c, 0], up: [-c * sp, -s * sp, cp], fov, ...more}; };
function stageLook(dt) {
  const t = stage.at += state.calm ? 0 : dt, wide = innerWidth / innerHeight, part = t % 36;
  for (const g of [stage.gate, stage.city]) { g.real += dt; g.glow = 0; }
  if (posing) {
    const p = stage.gate.player;
    game = stage.gate;
    game.man = state.man;
    game.outfit = dress(tried || state.look);
    game.explorer = !armed; // no weapon and no machines while the player looks at the character
    game.machines = [];
    p.combat = armed;
    p.weapon = armed ? 1 : 0;
    return poseEye(p, p.face + (behind ? 2.5 : 0), wide > 1.2 ? 2.7 : 4.6);
  }
  if (part > 14) {
    // Between the houses, above the traffic.
    const s = (part - 14) / 22, x = C.CX - 205 + 150 * s, ahead = {x: x + 60, y: 0};
    game = stage.city;
    Object.assign(game.player, ahead);
    game.time += dt;
    game.traffic.update(dt);
    game.streets.update(dt);
    game.events.length = 0;
    return eyeAt([x, -4 + 8 * s, 24 - 11 * s], (wide > 1.2 ? -0.16 : 0) + 0.1 * s, -0.10 - 0.05 * s, 56, {empty: true});
  }
  game = stage.gate;
  // Explorer mode shows neither weapons nor machines, also not here.
  game.man = state.man;
  game.outfit = dress(state.look);
  game.explorer = isExplorer();
  game.machines = game.explorer ? [] : stage.crew;
  game.player.combat = !game.explorer;
  game.player.weapon = 3;
  const a = Math.sin(t * 0.13) * 0.05;
  return eyeAt([-9.3, -0.6 + Math.sin(t * 0.1) * 0.12, 1.42], (wide > 1.2 ? -0.38 : 0) + a * 0.4, 0.07, 52);
}

// ---- input -------------------------------------------------------------------------------------

let atWindow = false; // on touch screens the button for cars jumps then
const look = {yaw: 0, pitch: -0.08}, keys = new Set(), mouse = {fire: false, aim: false, tapped: false, wheel: 0};
const touch = {used: false, stick: null, view: null, x: 0, y: 0, torch: false, fire: false, gun: false, car: false};
let wantWeapon = -1, wantReload = false, wantCrouch = false, wantLie = false, lowAt = {pad: 0, touch: 0}, holdsLow = false, padBefore = [], usingPad = false, lookedAt = -9;
const clearInput = () => { keys.clear(); lowAt.pad = lowAt.touch = 0; holdsLow = false; Object.assign(mouse, {fire: false, aim: false, tapped: false, wheel: 0}); Object.assign(touch, {stick: null, view: null, x: 0, y: 0, torch: false, fire: false, car: false}); document.querySelectorAll('#touch .on').forEach(b => b.classList.remove('on')); $('stick').style.opacity = 0; };
const locked = () => document.pointerLockElement === canvas;
function lock() {
  if (!canvas.requestPointerLock || locked()) return;
  // Refused shortly after Esc: the next click on the picture asks again.
  try { const p = canvas.requestPointerLock(); if (p && p.catch) p.catch(() => {}); } catch { /* the mouse also works without */ }
}
const release = () => { clearInput(); if (locked()) document.exitPointerLock(); };
let wasLocked = false;
document.addEventListener('pointerlockchange', () => {
  if (locked() && mode !== 'play') { document.exitPointerLock(); return; } // it came too late: a menu needs the mouse
  if (wasLocked && !locked() && mode === 'play') pause();
  wasLocked = locked();
});
/** Slower while the player takes aim, and as slow as the picture is large in a telescope. */
const lookShare = (aims, share) => game.scoped ? 1.2 / game.cam.zoom : aims ? share : 1;
const turnBy = (dx, dy) => { if (dx || dy) lookedAt = performance.now(); look.yaw += dx; look.pitch = clamp(look.pitch - dy * (state.invert ? -1 : 1), lowest(game.player), 1.1); };

addEventListener('keydown', e => {
  if (mode !== 'play') {
    if (waitFor) { e.preventDefault(); if (!e.repeat) takeKey(e.code); return; }
    const code = Keys.means(state.keys, e.code); // the keys that close a window which they have opened
    // The same Esc that freed the mouse must not close the menu again.
    if (e.code === 'Escape' && back && !e.repeat && performance.now() - pausedAt > 300) { e.preventDefault(); back(); }
    if (photo && framed && !e.repeat && !e.ctrlKey && !e.metaKey && !e.altKey && code === 'KeyV') { e.preventDefault(); back(); return; }
    if (layDown && !e.repeat && !e.ctrlKey && !e.metaKey && !e.altKey && ['KeyG', 'KeyC', 'KeyI'].includes(code)) { e.preventDefault(); if (code === 'KeyG') layDown(); else if (code === windowKey || !otherWindow) back(); else otherWindow(); return; }
    if ((e.code === 'ArrowDown' || e.code === 'ArrowUp') && !menu.hidden && document.activeElement.tagName !== 'SELECT') { e.preventDefault(); step(e.code === 'ArrowDown' ? 1 : -1); }
    if ((e.code === 'ArrowLeft' || e.code === 'ArrowRight') && !menu.hidden && change(e.code === 'ArrowRight' ? 1 : -1)) e.preventDefault();
    return;
  }
  if (e.ctrlKey || e.metaKey || e.altKey) return;
  usingPad = false;
  if (/^(Space|Arrow|Key[A-Z]$|Digit|Tab|Shift|Quote|Slash)/.test(e.code)) e.preventDefault();
  if (e.repeat) return;
  // From here on every key is the one that belongs to the same action from the start (keys.mjs).
  const code = Keys.means(state.keys, e.code);
  if (!code) return; // another key does its work now
  keys.add(code);
  if (/^Digit[1-7]$/.test(code)) { if (game.talks.on) { game.talks.choose(Number(code[5]) - 1); talkAt = 0; } else wantWeapon = Number(code[5]) - 1; }
  if (code === 'KeyR') wantReload = true;
  if (code === 'KeyX') wantCrouch = true;
  if (code === 'KeyZ') wantLie = true;
  if (code === 'KeyT') shareNow();
  if (code === 'KeyG') putDown();
  if (code === 'KeyV') { openPhoto(); return; }
  if (code === 'KeyH') game.bag.heal();
  if (code === 'KeyC') { openThings(); return; }
  if (code === 'KeyI') { openBag(); return; }
  if (code === 'KeyY' || code === 'KeyN') game.answer(code === 'KeyY');
  if (code === 'Escape' || code === 'KeyP') pause();
});
// On a Mac no key tells that it was released while Cmd is held.
addEventListener('keyup', e => { if (e.key === 'Meta') keys.clear(); else keys.delete(Keys.means(state.keys, e.code)); });
canvas.addEventListener('mousedown', e => {
  if (mode !== 'play' || touch.used) return;
  e.preventDefault();
  usingPad = false;
  sound.start(true);
  if (!locked()) lock();
  if (e.button === 0) mouse.fire = mouse.tapped = true;
  if (e.button === 2) mouse.aim = true;
});
addEventListener('mouseup', e => { if (e.button === 0) mouse.fire = false; if (e.button === 2) mouse.aim = false; });
addEventListener('mousemove', e => {
  if (mode !== 'play' || touch.used) return;
  // Some systems report a jump when the mouse is caught.
  if (Math.abs(e.movementX) > 600 || Math.abs(e.movementY) > 600) return;
  const k = 0.0022 * state.speed * lookShare(mouse.aim, 0.6);
  turnBy(e.movementX * k, e.movementY * k);
});
addEventListener('wheel', e => { if (mode === 'play') mouse.wheel = Math.sign(e.deltaY); }, {passive: true});
addEventListener('contextmenu', e => { if (mode === 'play') e.preventDefault(); });
addEventListener('blur', () => { clearInput(); if (mode === 'play' && !location.hash.includes('test')) pause(); });
document.addEventListener('visibilitychange', () => { if (mode === 'menu') sound.title(!document.hidden); if (document.hidden && sound.stays) sound.pause(); else if (document.hidden) pause(); else if (sound.stays) sound.start(); });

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
    } else if (t.identifier === touch.view) { const q = lookShare(false, 1); turnBy(dx * 0.0055 * state.speed * q, dy * 0.0045 * state.speed * q); f.x = t.clientX; f.y = t.clientY; }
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
// A laptop with a touch screen: whoever takes the mouse again plays with the mouse.
for (const type of ['pointerdown', 'pointermove']) addEventListener(type, e => {
  if (!touch.used || e.pointerType !== 'mouse') return;
  touch.used = false;
  Object.assign(touch, {stick: null, view: null, x: 0, y: 0, run: false, torch: false, fire: false});
  fingers.clear();
  document.body.classList.remove('touch');
  $('touch').hidden = true;
}, {capture: true});
// A tap crouches, holding the button lies down; the same on a pad.
const lowBy = (by, down) => {
  if (down && !lowAt[by]) lowAt[by] = performance.now();
  else if (down && lowAt[by] > 0 && performance.now() - lowAt[by] > COVER.flat.hold * 1000) { wantLie = true; lowAt[by] = -1; }
  else if (!down && lowAt[by]) { if (lowAt[by] > 0) wantCrouch = true; lowAt[by] = 0; }
};
$('tLow').addEventListener('touchstart', e => { e.preventDefault(); if (mode === 'play') { holdsLow = true; lowBy('touch', true); } }, {passive: false});
for (const type of ['touchend', 'touchcancel']) $('tLow').addEventListener(type, e => { e.preventDefault(); holdsLow = false; if (mode === 'play' && type === 'touchend') lowBy('touch', false); lowAt.touch = 0; }, {passive: false});
$('tHeal').addEventListener('touchstart', e => { e.preventDefault(); if (mode === 'play') game.bag.heal(); }, {passive: false});
for (const [id, name] of [['tTorch', 'torch'], ['tFire', 'fire'], ['tGun', 'gun'], ['tCar', 'car'], ['tMenu', 'menu']]) {
  const b = $(id);
  b.addEventListener('touchstart', e => { e.preventDefault(); if (name === 'menu') pause(); else { touch[name] = true; b.classList.add('on'); } }, {passive: false});
  for (const type of ['touchend', 'touchcancel']) b.addEventListener(type, e => { e.preventDefault(); if (name !== 'gun' && name !== 'car') touch[name] = false; b.classList.remove('on'); }, {passive: false});
}

// The finger that holds FIRE also turns the view, as one needs it for a telescope: that opens while the button is held, and the shot comes when it is let go.
let holds = null;
$('tFire').addEventListener('touchstart', e => { const t = e.changedTouches[0]; holds = {id: t.identifier, x: t.clientX, y: t.clientY}; }, {passive: true});
$('tFire').addEventListener('touchmove', e => {
  e.preventDefault();
  for (const t of e.changedTouches) if (holds && t.identifier === holds.id) { const q = lookShare(false, 1); turnBy((t.clientX - holds.x) * 0.0055 * state.speed * q, (t.clientY - holds.y) * 0.0045 * state.speed * q); holds.x = t.clientX; holds.y = t.clientY; }
}, {passive: false});
$('tFire').addEventListener('touchend', () => { if (mode === 'play' && !game.player.car && ZOOM[game.player.weapon] > 1) touch.shot = true; });

$('result').addEventListener('touchend', e => { const b = e.target.closest('button'); if (b) { e.preventDefault(); if ('photo' in b.dataset) openPhoto(); else shareNow(); } });
for (const [id, yes] of [['offerYes', true], ['offerNo', false]]) $(id).addEventListener('touchstart', e => { e.preventDefault(); game.answer(yes); }, {passive: false});

/** Moves through the buttons of a page. */
function step(by) {
  const all = [...page.querySelectorAll('button,input,select,a')], k = all.indexOf(document.activeElement), row = b => b && items[b.dataset.k] && items[b.dataset.k].tile ? items[b.dataset.k].tile.slot : -1;
  if (!all.length) return;
  // Tiles for the same place on the body are one row; everything else is a row by itself.
  const rows = [];
  for (const b of all) if (rows.length && row(b) >= 0 && row(b) === row(rows.at(-1)[0])) rows.at(-1).push(b); else rows.push([b]);
  const r = rows.findIndex(l => l.includes(all[k])), to = rows[(r + by + rows.length) % rows.length];
  to[Math.min(r < 0 ? 0 : rows[r].indexOf(all[k]), to.length - 1)].focus();
}
/** Changes the value of the chosen item; false if it has none. */
function change(by) {
  const k = Number(document.activeElement.dataset && document.activeElement.dataset.k), i = items[k];
  if (i && i.tile) {
    const same = [...page.querySelectorAll('.tile')].filter(b => items[b.dataset.k].tile.slot === i.tile.slot);
    same[(same.indexOf(document.activeElement) + by + same.length) % same.length].focus();
    return true;
  }
  if (document.activeElement.className !== 'item' || !i || i.value === undefined) return false;
  use(k, by);
  return true;
}
function readPad(dt) {
  const pad = [...(navigator.getGamepads ? navigator.getGamepads() : [])].find(p => p && p.connected && p.mapping === 'standard'), out = {x: 0, y: 0};
  if (!pad) return out;
  const b = pad.buttons.map(k => k.pressed || k.value > 0.4), hit = k => b[k] && !padBefore[k], dead2 = v => Math.abs(v) < 0.16 ? 0 : (v - Math.sign(v) * 0.16) / 0.84;
  if (b.some(Boolean) || pad.axes.some(a => Math.abs(a) > 0.4)) usingPad = true;
  if (mode === 'play') {
    Object.assign(out, {x: dead2(pad.axes[0]), y: -dead2(pad.axes[1]), torch: b[1], aim: b[6], fire: b[7], run: b[10], use: b[3], brake: b[0], gas: pad.buttons[7].value - pad.buttons[6].value});
    const k = 2.9 * state.speed * dt * lookShare(b[6], 0.5), rx = dead2(pad.axes[2]), ry = dead2(pad.axes[3]);
    turnBy(rx * Math.abs(rx) * k, ry * Math.abs(ry) * k * 0.75);
    if (game.talks.on && !game.talks.chat.over) { talkBy((hit(13) ? 1 : 0) - (hit(12) ? 1 : 0), hit(0)); padBefore = b; return {...out, brake: false, fire: false}; }
    if (hit(2)) wantReload = true;
    if (hit(4)) mouse.wheel = -1;
    if (hit(5)) mouse.wheel = 1;
    if (game.heist.offered || game.errands.asked) { if (hit(12) || hit(13)) game.answer(!!hit(12)); } else { if (hit(12)) game.bag.heal(); if (hit(13) || lowAt.pad) lowBy('pad', b[13]); }
    if (hit(15)) shareNow();
    if (hit(14)) putDown();
    if (hit(8)) openThings(); else if (hit(11)) openPhoto(); else if (hit(9)) pause();
  } else if (!menu.hidden) {
    if (hit(13)) step(1);
    if (hit(12)) step(-1);
    if (hit(15)) change(1);
    if (hit(14)) change(-1);
    if (hit(0) && document.activeElement && page.contains(document.activeElement)) document.activeElement.click();
    if (hit(2) && layDown) layDown();
    if ((hit(4) || hit(5)) && layDown && otherWindow) otherWindow();
    if ((hit(1) || (hit(8) && layDown) || (hit(11) && photo && framed)) && back) back();
    // Start closes all pages one after the other, so that each keeps what was chosen. After a match there is nothing to go back to.
    if (hit(9)) for (let n = 0; n < 8 && mode === 'pause' && back; ++n) back();
  }
  padBefore = b;
  return out;
}
/** Turns a little towards a machine near the middle of the picture; only for thumbs. */
function assist(dt, strength) {
  let best = null, least = 0.34;
  const reach = game.scoped ? 160 : 32;
  if (game.scoped) { least = 0.04; strength *= 0.25; }
  for (const m of game.everyMachine) {
    if (m.dead) continue;
    const dx = m.x - game.cam.x, dy = m.y - game.cam.y, d = Math.hypot(dx, dy), off = Math.atan2(Math.sin(Math.atan2(dy, dx) - look.yaw), Math.cos(Math.atan2(dy, dx) - look.yaw));
    if (d > reach || Math.abs(off) > least || !game.walls.sees(game.player.x, game.player.y, 1.5 + game.player.z, m.x, m.y, 1.1 * m.size + (m.z || 0))) continue;
    least = Math.abs(off);
    best = {off, pitch: Math.atan2(1.1 * m.size - game.cam.z, d)};
  }
  if (!best) return;
  const k = Math.min(1, strength * dt);
  look.yaw += best.off * k;
  look.pitch += (best.pitch - look.pitch) * k;
}
let talkAt = 0, talked = -9, usedKey = false;
/** Through the answers of a conversation, and gives the marked one. */
function talkBy(by, chosen) {
  const n = game.talks.view.answers.length;
  if (by) talkAt = (talkAt + Math.sign(by) + n) % n;
  if (chosen) { game.talks.choose(Math.min(talkAt, n - 1)); talkAt = 0; }
}
let shownTalk = '';
function drawTalk() {
  const v = game.talks.view, e = $('talk');
  e.hidden = !v;
  $('radio').classList.toggle('aside', !!v);
  if (!v) { shownTalk = ''; return; }
  const key = v.who + v.text + v.answers.length;
  if (key !== shownTalk) {
    shownTalk = key;
    talkAt = 0;
    write(e.children[0], v.who);
    write(e.children[1], v.text);
    e.children[2].innerHTML = v.answers.map((a, n) => `<button data-n="${n}"><b>${n + 1}</b>${safe(a)}</button>`).join('');
  }
  [...e.children[2].children].forEach((b, n) => b.classList.toggle('on', n === talkAt && !touch.used));
}
$('talk').addEventListener('touchstart', e => { const b = e.target.closest('button'); if (!b) return; e.preventDefault(); game.talks.choose(Number(b.dataset.n)); talkAt = 0; }, {passive: false});
/** The title of a scene over the picture; an act begins in the dark. */
let cardUntil = 0;
function showCard(e) {
  const c = $('sceneCard'), a = TALE.acts[e.act], wakes = e.first && (!e.scene || !!e.homeward);
  write(c.children[0], e.homeward ? TALE.name : e.scene ? `${e.act + 1}.${e.scene + 1}` : `ACT ${ROMAN[e.act]}  -  ${a.name}`);
  write(c.children[1], e.title);
  write(c.children[2], e.homeward ? 'For the last time.' : e.scene ? `FOR THE STAR: ${e.star}` : a.about);
  c.hidden = false;
  c.style.transition = 'none';
  c.className = wakes ? 'show wake' : '';
  void c.offsetWidth;
  c.style.transition = '';
  c.classList.add('show');
  cardUntil = game.real + (wakes ? 4.2 : 2.6);
  clock = null;
}
/** The very end: a black picture with the time, which goes on with one of the lines on the radio. */
let clock = null;
function showEnding(e) {
  const c = $('sceneCard');
  write(c.children[0], 'THE CITY CLOCK');
  write(c.children[1], e.from);
  write(c.children[2], '');
  c.hidden = false;
  c.className = 'wake';
  void c.offsetWidth;
  c.classList.add('show');
  cardUntil = Infinity;
  clock = e;
}
function turnClock() {
  if (!clock || !radio.now || !radio.now[2].startsWith(clock.with)) return;
  write($('sceneCard').children[1], clock.to);
  sound.event({type: 'lesson'}, {x: 0, y: 0, yaw: 0});
  clock = null;
}
function readInput(dt) {
  const pad = readPad(dt), k = c => keys.has(c) ? 1 : 0;
  turnBy((k('ArrowRight') - k('ArrowLeft')) * 2.2 * state.speed * dt, (k('ArrowDown') - k('ArrowUp')) * (state.invert ? -1 : 1) * 1.3 * state.speed * dt);
  const p = game.player;
  // While somebody waits for an answer the wheel goes through the answers, and a click or the use key gives the one that is marked.
  if (game.talks.on && !game.talks.chat.over) {
    talkBy(mouse.wheel, mouse.tapped || (k('KeyF') && !usedKey));
    mouse.tapped = mouse.fire = false;
    mouse.wheel = 0;
    talked = game.real;
  }
  usedKey = !!k('KeyF');
  if (holdsLow) lowBy('touch', true);
  let weapon = wantWeapon;
  if (mouse.wheel || touch.gun) { const by = mouse.wheel || 1, all = p.owned.length; for (let n = 1; n <= all; ++n) { const w = (p.weapon + (by + all) * n) % all; if (p.owned[w]) { weapon = w; break; } } }
  const zooms = ZOOM[p.weapon] > 1 && !p.car, fire = mouse.fire || mouse.tapped || pad.fire || (zooms ? touch.shot : touch.fire);
  if (p.car) {
    // The view goes back behind the car when nobody looks around.
    if (performance.now() - lookedAt > 1500 && Math.abs(p.car.speed) > 1.5) { const k2 = Math.min(1, 2.5 * dt); look.yaw += angle(p.car.yaw - look.yaw) * k2; look.pitch += (-0.21 - look.pitch) * k2; }
  } else if (touch.fire) assist(dt, 11); else if (pad.aim || pad.fire) assist(dt, 4);
  const out = {use: (k('KeyF') && game.real - talked > 0.4) || pad.use || (touch.car && !atWindow), brake: k('Space') || pad.brake || (p.car ? touch.fire : touch.car && atWindow), forward: k('KeyW') - k('KeyS') + (p.car ? pad.gas || 0 : pad.y) + touch.y, right: k('KeyD') - k('KeyA') + pad.x + touch.x, yaw: look.yaw, pitch: look.pitch, weapon, reload: wantReload, crouch: wantCrouch, lie: wantLie,
    sprint: k('ShiftLeft') || k('ShiftRight') || pad.run || touch.run, torch: k('KeyQ') || pad.torch || touch.torch, aim: mouse.aim || pad.aim || touch.fire || touch.shot, fire, assist: touch.fire && !zooms};
  touch.shot = false;
  mouse.tapped = false; mouse.wheel = 0; touch.gun = touch.car = false; wantWeapon = -1; wantReload = wantCrouch = wantLie = false;
  return out;
}

// ---- display -----------------------------------------------------------------------------------

const radio = {queue: [], until: 0};
const VOICE_WAIT = 1.5; // seconds a line waits for its recording
let farAt = 0, messageUntil = 0, resultUntil = 0, hitUntil = 0, hurtUntil = 0, hurtFrom = 0;
function say(lines, interrupt, wait = 0) { if (interrupt) { radio.queue = []; radio.until = game.real + wait; sound.hush(); } lines = lines.map(l => personal(l, state.name, state.man)); for (const line of lines) sound.loadVoice(line[2]); radio.queue.push(...lines); }
const write = (id, text) => { const e = typeof id === 'string' ? $(id) : id; if (e.textContent !== text) e.textContent = text; };

/** Taken from the ground: belongs to the player now and is worn at once. */
let lastPutOn = -1;
const NEWS = 'clothes';
function putOn(id) {
  const {slot, choice} = placeOf(id);
  if (!state.found.includes(id)) state.found.push(id);
  state.look[slot] = choice;
  lastPutOn = slot;
  game.outfit = dress(state.look);
  save();
  handle({type: 'message', text: `YOU PUT ON: ${WARDROBE[slot].choices[choice].name}${touch.used ? '' : usingPad ? '     [View] your things' : '     [C] your things     [G] put it down'}`, seconds: 3, tone: NEWS, icon: thingIcon(id)});
}
/** Takes the last item off and puts it on the ground. */
function putDown(item = -1) {
  const {slot, choice} = item >= 0 ? placeOf(item) : {slot: slotToEmpty(state.look, lastPutOn)};
  if (slot < 0 || !canChange()) return;
  const c = WARDROBE[slot].choices[choice ?? state.look[slot]], id = c.need[1];
  if (choice === undefined || state.look[slot] === choice) state.look[slot] = 0;
  state.found = state.found.filter(k => k !== id);
  lastPutOn = -1;
  game.outfit = dress(state.look);
  // In the character window it lies beside and behind the player, not between the camera and the player.
  if (framed) game.clothes.putDown(id, framed.yaw, [1.9, -1.9, 2.5, -2.5, Math.PI]); else game.clothes.putDown(id);
  save();
  handle({type: 'message', text: `YOU PUT DOWN: ${c.name}`, seconds: 2, tone: NEWS, icon: thingIcon(id)});
}

function handle(e) {
  renderer.event(e, game);
  sound.event(e, {x: game.cam.x, y: game.cam.y, yaw: look.yaw});
  switch (e.type) {
    case 'message': write('message', keyed(e.text)); $('message').className = e.tone + (e.icon ? ' found' + (e.wide ? ' wide' : '') : ''); $('message').style = e.icon || ''; messageUntil = game.real + e.seconds; break;
    case 'radio': say(e.lines, e.interrupt, e.wait); break;
    case 'hit': hitUntil = game.real + (e.killed ? 0.3 : 0.12); $('hitMark').className = e.killed ? 'kill' : ''; break;
    case 'hurt': hurtUntil = game.real + 1; hurtFrom = e.from; if (navigator.vibrate && touch.used) navigator.vibrate(40); break;
    case 'turn': look.yaw = e.yaw; look.pitch = e.pitch; lookedAt = performance.now(); break;
    case 'clothes': putOn(e.id); break;
    case 'money': state.money = e.money; if (Math.abs(e.amount) > FOLK.machine) save(); break;
    case 'bag': state.bag = e.all; save(); break;
    case 'packed': handle({type: 'message', text: `IN YOUR BAG: ${GOODS[e.good].name}  ${e.count} / ${game.bag.room}${touch.used ? '' : usingPad ? '     [View] [RB] your items' : `     [I] your items${e.good === KIT || e.good === MEAL ? '     [H] use' : ''}`}`, seconds: 2.5, tone: NEWS, icon: goodIcon(e.good)}); break;
    case 'used': sound.event({type: ['bandage', 'eat', 'pills', 'drink', 'pills', 'pour'][e.good]}, {x: 0, y: 0, yaw: 0}); break;
    case 'upgrades': state.upgrades = e.upgrades; save(); break;
    case 'voice': voice(e); break;
    case 'soon': for (const name of e.names) sound.want(state.man && /^T_(Elder|Coat)/.test(name) ? name + 'M' : name); break;
    case 'scene': state.tale.seen |= 1 << e.act * SCENES + e.scene; showCard(e); if (e.scene === 1 && C.mapNumber() && (game.explorer ? rule().plain : rule().text)) newFeats.push(-1); setTimeout(() => { if (mode === 'play' && game.tale && game.tale.scene === e.scene) game.say(e.task, 4); }, 2600); break;
    case 'sceneDone': state.tale = checkedTale({...state.tale, scene: (e.act * SCENES + e.scene + 1) % LAST, kept: e.kept}); save(); break;
    case 'actDone': state.tale.done |= 1 << e.act; save(); break; // the vault is won, whatever comes after it
    case 'ending': showEnding(e); break;
    case 'act': actPage(e.act); break;
    case 'tape': newFeats.push({head: `${tapesTitle(state.tale)}   ${sum(bitsOf(tapes(), 0, TALE.tapes.length))} / ${TALE.tapes.length}`, title: e.title, text: 'You can hear it again in the case file.'}); save(); break;
    case 'rewound': sound.event({type: 'rewind'}, {x: 0, y: 0, yaw: 0}); break;
    case 'shop': openShop(e.keeper); break;
    case 'bell': { const k = game.folk.inside && FOLK.keepers[game.folk.inside.kind]; if (k) for (const n of [1, 2, 3]) { sound.want(`${k.voice}Hi${n}`); sound.want(`${k.voice}Who${n}`); } break; }
    case 'taught': state.taught = true; save(); break;
    case 'learned': state.lessons = game.learn.memory; save(); game.say(`${Lessons.PARTS[e.part].title}: DONE${e.prize ? `   +$${e.prize}` : ''}`, 3, 'good'); break;
    case 'feat': newFeats.push(e.k); save(); break;
    case 'story': newFeats.push({head: `STORIES OF THE CITY   ${storiesHeard().length} / ${SCRIPTS.stories.length}`, title: SCRIPTS.stories[e.n].name, text: 'You can hear it again under RECORDS.'}); save(); break;
    case 'maze': remember(); resultUntil = Math.min(resultUntil, game.real + 2); break;
    case 'royale': {
      const best = bests(false, e.crowd), b = best[e.level];
      e.fresh = opened(progress, () => { state.place = state.place ? Math.min(state.place, e.place) : e.place; });
      e.isBest = !!b && e.score > b.score;
      if (!b || e.score > b.score) best[e.level] = {score: e.score, rank: e.rank, place: e.place};
      save();
      won = e;
      matchEnds = game.real + 4.5;
      break;
    }
    case 'secured': {
      const best = bests(game.zombies, false), b = best[e.level], isBest = !game.explorer && b && e.score > b.score;
      if (!game.explorer && (!b || e.score > b.score)) best[e.level] = {score: e.score, rank: Math.max(e.rank, b ? b.rank : 0)};
      else if (!game.explorer && e.rank > b.rank) b.rank = e.rank;
      const fresh = opened(progress, () => {
        if (!game.zombies) state.ranks[e.level] = Math.max(state.ranks[e.level] || 0, e.rank);
        ++state.cleared;
      });
      if (!game.tale) game.level = state.level; // a new choice counts from the next vault
      remember();
      won = {vault: e.vault, level: e.level, seconds: e.seconds, rank: e.rank, score: e.score};
      $('result').innerHTML = `<span class="rank">${RANKS[e.rank]}</span><h2>Vault ${e.vault} secured</h2><p>${safe(jobFor(e.vault).name)}, ${LEVELS[e.level].name}</p><dl><dt>Time</dt><dd>${time(e.seconds)}</dd><dt>Good time</dt><dd>${time(e.par)}</dd>${e.money ? `<dt>Money</dt><dd>+$${e.money}</dd>` : ''}${e.crew ? `<dt>${game.zombies ? 'Put to rest' : 'Machines down'}</dt><dd>${e.sent} of ${e.crew}</dd>` : ''}<dt>Rewinds</dt><dd>${e.rewinds}</dd>${e.vault > 1 ? `<dt>All vaults</dt><dd>${game.total}</dd>` : ''}</dl><p class="gold">${e.score} POINTS${isBest ? '   NEW BEST' : ''}</p>${fresh.length ? `<p class="gold">NEW IN YOUR WARDROBE: ${fresh.join(', ')}</p>` : ''}${e.vault === CHAPTERS ? '<p style="margin-top:.8em">You finished the story. The vaults keep opening.</p>' : ''}<button data-photo>${touch.used ? 'PHOTO' : usingPad ? '[Right stick]&nbsp; Photo' : '[V]&nbsp; Photo'}</button><button>${touch.used ? 'SHARE' : usingPad ? '[D-pad right]&nbsp; Share' : '[T]&nbsp; Share'}</button>`;
      resultUntil = game.real + 9;
      break;
    }
  }
}

const mapContext = $('map').getContext('2d');
let span = 45;
function drawMap(dt) {
  const g = mapContext, W = 440, p = game.player, m = game.maze, city = p.x < -2;
  span += ((city ? 65 : 45) - span) * (1 - Math.exp(-3.7 * dt));
  const half = span, k = W / 2 / half, X = y => W / 2 + (y - p.y) * k, Y = x => W / 2 - (x - p.x) * k, box = (x0, y0, x1, y1) => g.fillRect(X(y0), Y(x1), (y1 - y0) * k, (x1 - x0) * k);
  g.fillStyle = PLAN.ground[C.mapNow().beyond];
  g.fillRect(0, 0, W, W);
  if (p.x - half < C.CX + C.EDGE) { // streets and blocks
    g.fillStyle = '#4b4d52';
    box(C.CX - C.EDGE, -C.EDGE, C.CX + C.EDGE, C.EDGE);
    const w = C.PITCH - C.ROAD;
    for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) {
      const x = C.nodeX(C.node(i, j)) + C.ROAD / 2, y = C.nodeY(C.node(i, j)) + C.ROAD / 2;
      if (x > p.x + half || x + w < p.x - half || y > p.y + half || y + w < p.y - half) continue;
      g.fillStyle = '#8c8a84';
      box(x, y, x + w, y + w);
      const letter = C.blockAt(i, j);
      g.fillStyle = 'PLWSY'.includes(letter) ? PLAN[letter] : '#26282d';
      box(x + C.WALK, y + C.WALK, x + w - C.WALK, y + w - C.WALK);
      if (letter === 'L') { g.fillStyle = PLAN.water; g.beginPath(); g.arc(X(y + w / 2), Y(x + w / 2), C.POND * k, 0, 7); g.fill(); }
    }
    for (const w of C.cityPlan().ways) {
      if (w.x0 > p.x + half || w.x1 < p.x - half || w.y0 > p.y + half || w.y1 < p.y - half) continue;
      g.fillStyle = PLAN['+=.~'[w.kind]];
      box(w.x0, w.y0, w.x1, w.y1);
    }
  }
  g.fillStyle = '#8c8a84';
  box(C.CX + C.EDGE, -18, 0, 18);
  // The maze: what was walked is light.
  const from = m.at(clamp(p.x - half, 0.1, m.size * CELL - 0.1), clamp(p.y - half, m.minY + 0.1, -m.minY - 0.1)), to = m.at(clamp(p.x + half, 0.1, m.size * CELL - 0.1), clamp(p.y + half, m.minY + 0.1, -m.minY - 0.1)), s = CELL * k;
  g.fillStyle = '#5c4216';
  box(0, m.minY, m.size * CELL, -m.minY);
  g.fillStyle = '#c9c4b2';
  for (let i = m.i(from); i <= m.i(to); ++i) for (let j = m.j(from); j <= m.j(to); ++j) {
    const c = m.cell(i, j);
    if (!game.seen[c]) continue;
    const x = X(m.y(c)), y = Y(m.x(c)), w = s * 0.36;
    g.fillRect(x - w, y - w, 2 * w, 2 * w);
    for (let d = 0; d < 4; ++d) if (m.isOpen(c, d)) g.fillRect(x - w + DY[d] * s * 0.25, y - w - DX[d] * s * 0.25, 2 * w, 2 * w);
  }
  // corners: a mark with a shape of its own, so that nobody needs the color to know it. 3 = something to put on, 4 = an enemy, 10 = somebody needs help.
  const mark = (x, y, color, size, edge = true, rim = '#000', corners = 0) => {
    let a = X(y), b = Y(x);
    const e = size + 4;
    if (edge) { a = clamp(a, e, W - e); b = clamp(b, e, W - e); } else if (a < -e || b < -e || a > W + e || b > W + e) return null;
    if (corners) {
      const far = size * (corners > 4 ? 1.12 : 1.4);
      g.beginPath();
      for (let c = 0; c < corners; ++c) g.lineTo(a + Math.sin(2 * Math.PI * c / corners) * far, b - Math.cos(2 * Math.PI * c / corners) * far);
      g.closePath();
      g.lineWidth = 6; g.strokeStyle = rim; g.stroke();
      g.fillStyle = color; g.fill();
      return [a, b];
    }
    g.fillStyle = rim; g.fillRect(a - size - 3, b - size - 3, 2 * size + 6, 2 * size + 6);
    g.fillStyle = color; g.fillRect(a - size, b - size, 2 * size, 2 * size);
    return [a, b];
  };
  const hospital = mark(...C.HOSPITAL_DOOR, '#fff', 10, false), station = mark(...C.STATION_DOOR, '#3a78e0', 10, false);
  if (hospital) { g.fillStyle = '#d8301f'; g.fillRect(hospital[0] - 8, hospital[1] - 2.5, 16, 5); g.fillRect(hospital[0] - 2.5, hospital[1] - 8, 5, 16); }
  if (station) { g.fillStyle = '#fff'; g.font = '700 16px Roboto, sans-serif'; g.textAlign = 'center'; g.fillText('P', station[0], station[1] + 6); }
  if (game.heist.offered || game.heist.active) mark(game.heist.spot.x, game.heist.spot.y, '#ff5a3c', 9, true, '#fff8e0');
  for (const j of game.tale ? game.tale.marks() : game.errands.marks()) mark(j.x, j.y, '#6fe08a', 9, true, '#0b2a14', 10);
  if (game.royale) {
    const r = game.royale.ring, circle = (x, y, radius, color, dash) => { g.beginPath(); g.setLineDash(dash); g.lineWidth = 5; g.strokeStyle = color; g.arc(X(y), Y(x), radius * k, 0, 7); g.stroke(); g.setLineDash([]); };
    circle(r.x, r.y, r.radius, r.closes ? '#ff7a3c' : '#6cc4ff', []);
    if (r.next < r.radius) circle(r.nextX, r.nextY, r.next, '#fff8e0', [14, 10]);
    const w = game.royale.way();
    if (w.far) mark(w.x, w.y, '#ffc35c', 9);
  } else mark(0, 0, '#ffc35c', game.state === 'escaping' && Math.floor(game.real * 3) % 2 ? 14 : 10);
  if (game.state !== 'escaping' && game.state !== 'complete' && !city) for (const t of game.goals()) mark(t.x, t.y, '#ffc35c', 8, true, '#fff8e0');
  const T = game.traffic, red = Math.floor(game.real * 4) % 2;
  if (city) {
    for (const c of T.cars) if (!c.player && c.police) mark(c.x, c.y, T.level && c.siren ? red ? '#ff4030' : '#4b86ff' : '#4b86ff', 6, false); else if (!c.player && c.mode === 'parked') mark(c.x, c.y, '#d8d8dc', 4, false);
    for (const o of T.people) if (o.cop) mark(o.x, o.y, T.level && o.engaged && red ? '#ff4030' : '#4b86ff', 4, false);
  }
  for (const c of game.clothes.list) mark(c.x, c.y, '#cc6bff', 6, false, '#000', 3);
  for (const r of game.everyMachine) if (!r.dead && Math.hypot(r.x - p.x, r.y - p.y) < half && (r.hunting || r.skill.tactics === 0 || (game.royale ? game.time - r.shotAt < 2 : r.street))) mark(r.x, r.y, r.hunting ? '#ff3a22' : '#b5574a', r.type === 4 ? 8 : 6, false, '#000', 4);
  // The player from above: what they see, then shoulders, head and hair.
  g.save();
  g.translate(W / 2, W / 2);
  g.save();
  g.rotate(p.yaw);
  g.fillStyle = 'rgba(255,217,102,.30)';
  g.beginPath(); g.moveTo(0, 0); g.arc(0, 0, 80, -Math.PI / 2 - 0.58, -Math.PI / 2 + 0.58); g.closePath(); g.fill();
  g.restore();
  g.rotate(p.car ? p.car.yaw : p.face);
  g.strokeStyle = '#000'; g.lineWidth = 3;
  const shape = (color, draw) => { g.beginPath(); draw(); g.closePath(); g.stroke(); g.fillStyle = color; g.fill(); };
  if (p.car) { const w = 10 * Math.min(1.2, p.car.kind.wide / 0.95), l = 20 * Math.min(1.6, p.car.kind.long / 2.2); shape('#e8e9ee', () => g.roundRect ? g.roundRect(-w, -l, 2 * w, 2 * l, Math.min(6, w)) : g.rect(-w, -l, 2 * w, 2 * l)); }
  shape('#ffc35c', () => { g.moveTo(0, -30); g.lineTo(8, -17); g.lineTo(-8, -17); });
  shape('#f24e14', () => g.ellipse(0, 0, 18, 10.5, 0, 0, 7));
  shape('#e8b890', () => g.arc(0, -2, 8.5, 0, 7));
  g.fillStyle = '#8a2a12'; g.beginPath(); g.arc(0, 1, 7.6, 0, Math.PI); g.fill();
  g.restore();
  g.font = '700 24px Roboto, sans-serif'; g.textAlign = 'center';
  g.lineWidth = 5; g.strokeText('N', W / 2, 28); g.fillStyle = '#fff'; g.fillText('N', W / 2, 28);
}

const goalMarks = [];
function drawGoals() {
  const p = game.player, list = [];
  const story = game.tale && !game.tale.vault;
  if (story) for (const m of game.tale.marks()) list.push({...m, job: true});
  else if (game.state === 'escaping') list.push({x: 0, y: 0, z: 2.6, gate: true});
  else if (game.state === 'goToMaze') list.push({x: 0, y: 0, z: p.x < -30 ? 6 : 2.6});
  else if (game.state === 'searching') for (const g of game.goals()) list.push({x: g.x, y: g.y, z: 2.3});
  const way = game.royale && game.state !== 'complete' ? game.royale.way() : null;
  if (way && way.far) list.push({x: way.x, y: way.y, z: 2.6, ring: true});
  const h = game.heist, far = list.length ? Math.round(Math.min(...list.map(g => Math.hypot(g.x - p.x, g.y - p.y)))) : -1;
  if (h.offered || h.active) list.push({x: h.spot.x, y: h.spot.y, z: 3.2, heist: true});
  for (const j of game.errands.marks()) list.push({...j, job: true});
  if (game.learn.shown && game.learn.goal) list.push({...game.learn.goal, learn: true});
  while (goalMarks.length < list.length) { const e = document.createElement('div'); e.className = 'goal'; e.innerHTML = '<i></i><span></span>'; $('goals').append(e); goalMarks.push(e); }
  goalMarks.forEach((e, k) => {
    const g = list[k];
    e.hidden = !g;
    if (!g) return;
    const s = renderer.project(g.x, g.y, g.z);
    let x = s.x, y = s.y;
    if (s.behind) { x = s.side > 0 ? 0.96 : 0.04; y = 0.55; }
    e.className = g.heist ? 'goal heist' : g.job ? 'goal job' : g.learn ? 'goal learn' : g.gate ? 'goal gate' : 'goal';
    e.style.left = clamp(x, 0.04, 0.96) * 100 + '%';
    e.style.top = clamp(y, 0.12, 0.8) * 100 + '%';
    write(e.lastChild, `${g.heist ? 'ROBBERY ' : g.job ? g.text : g.ring ? 'RING ' : ''}${Math.round(Math.hypot(g.x - p.x, g.y - p.y))} m`);
  });
  return far;
}
let numbers = '';
function drawHud(dt) {
  const p = game.player, learn = game.learn, L = LESSONS[game.lesson] || (learn.shown ? learn.text : null), w = WEAPONS[p.weapon], a = p.ammo[p.weapon], T = game.traffic, far = drawGoals();
  const M = game.royale;
  write('jobName', game.tale ? game.tale.title : M ? `BATTLE ROYALE  -  ${LEVELS[game.level].name}` : `VAULT ${game.vault}${game.vault <= CHAPTERS ? ` OF ${CHAPTERS}` : ''}  -  ${game.job.name}`);
  write('objective', game.objective());
  const text = game.tale && !game.tale.vault ? `<span class="now">Act ${ROMAN[game.tale.act]}: ${game.tale.now.name}</span>${game.tale.wait > 0 || game.tale.homeward ? '' : `<span class="wish${game.tale.hasStar ? '' : ' lost'}">${game.tale.hasStar ? '\u2605' : '\u2606'} ${small(textOf(game.tale.extra, game.tale.par))}</span>`}` : M ? `<span class="now">${M.alive} of ${game.rivals} left</span><span>${M.match.playerOut} ${outWord(game.rivals)}</span><span class="${game.glow > 0.5 ? 'lit' : ''}">time ${time(M.match.time)}</span>` : `<span class="${game.glow > 0.5 ? 'lit' : game.runSeconds > game.par ? 'late' : 'now'}">time ${time(game.runSeconds)}</span><span>good time ${time(game.par)}</span>${game.explorer ? '' : `<span>${game.zombies ? 'zombies' : 'machines'} ${game.alive}${p.x < -40 ? ' at the maze' : ''}</span>`}${far >= 0 ? `<span>signal ${far} m</span>` : ''}`;
  if (text !== numbers) $('numbers').innerHTML = numbers = text;
  $('health').firstElementChild.style.transform = `scaleX(${p.health / p.maxHealth})`;
  const heal = game.bag.count(KIT) + game.bag.count(MEAL), kits = !game.explorer && heal > 0;
  $('kits').hidden = !kits;
  $('tHeal').hidden = !kits || p.health >= p.maxHealth;
  if (kits) { write($('kits').lastElementChild, touch.used ? `${heal}` : `${heal}  [${usingPad ? 'D-pad up' : 'H'}]`); const look = goodIcon(game.bag.count(KIT) ? KIT : MEAL); if ($('kits').dataset.t !== look) $('kits').firstElementChild.style = $('kits').dataset.t = look; }
  $('torch').hidden = $('tTorch').hidden = !!M && !ROYALE.torch;
  $('torch').firstElementChild.style.transform = `scaleX(${game.torch.fuel})`;
  const left = until => Math.ceil((until || 0) - game.real), purse = `$${game.folk.money}${left(p.quickUntil) > 0 ? `<small>FASTER ${left(p.quickUntil)} s</small>` : ''}${left(p.toughUntil) > 0 ? `<small>PAINKILLERS ${left(p.toughUntil)} s</small>` : ''}`;
  $('purse').hidden = !!M;
  if ($('purse').dataset.t !== purse) $('purse').innerHTML = $('purse').dataset.t = purse;
  write($('torch').lastElementChild, game.torch.lit ? 'BURNING' : game.torch.fuel < 0.12 ? '' : usingPad ? 'B' : 'Q');

  const armed = !game.explorer && !p.car, reload = armed && p.reloadEnd ? clamp(1 - (p.reloadEnd - p.own) / w.reload, 0, 1) : -1;
  $('gun').hidden = !armed;
  $('cross').hidden = !armed || reload >= 0 || game.scoped;
  const scope = armed ? clamp((p.scope - 0.5) * 2, 0, 1) : 0;
  $('scope').hidden = !scope;
  if (scope) {
    $('scope').style.opacity = scope;
    if (performance.now() - farAt > 120) { farAt = performance.now(); const far = game.scopeFar(); write('scopeFar', far ? `${far} m` : '- m'); write('scopeZoom', `${ZOOM[p.weapon]}x`); }
  }
  $('loading').style.opacity = reload >= 0 ? 1 : 0;
  if (reload >= 0) $('loading').firstElementChild.style.transform = `scaleX(${reload})`;
  write('gunName', w.name);
  write('mag', String(a.mag));
  write('reserve', a.reserve < 0 ? '/ unlimited' : `/ ${a.reserve}`);
  [...$('slots').children].forEach((e, k) => { e.className = 'icon' + (k === p.weapon ? ' on' : p.owned[k] ? ' has' : ''); });
  const cross = $('cross').style;
  cross.setProperty('--gap', p.aiming ? '4px' : '7px'); cross.setProperty('--len', p.aiming ? '9px' : '6px'); cross.setProperty('--a', p.aiming ? 0.95 : 0.6);

  $('car').hidden = !p.car;
  if (p.car) { write('speed', String(Math.round(p.car.fast * 3.6))); write('out', usingPad ? '[Y]  Get out' : keyed('[F]  Get out')); write('ride', p.car.kind.name); }
  const c = !p.car && !game.inMaze(p, 2) && game.respawn <= 0 ? T.nearest() : null;
  const near = game.folk.near(), talk = near && (near.talk && game.errands.prompt(near.talk) || near.shop ? near.talk ? game.errands.prompt(near.talk) : `${[0, 1, 3].includes(near.shop.house.kind) ? 'Buy something' : 'Ask for help'}: ${FOLK.keepers[near.shop.house.kind].place}` : c ? '' : 'Talk');
  const inside = p.car ? null : game.indoors.at(p.x, p.y), level = inside ? game.indoors.level(inside, p.foot ?? p.z) : 0;
  $('floor').hidden = !level;
  $('stance').hidden = p.car || !p.crouch;
  if (p.crouch) { write('stance', p.covers ? 'IN COVER' : p.lies ? 'LYING DOWN' : `CROUCHING${game.hasLain ? '' : touch.used ? '\nhold: lie down' : usingPad ? '\nhold [D-pad down]: lie down' : `\n${keyed('[Z]')}: lie down`}`); $('stance').className = p.covers ? 'safe' : ''; }
  $('tLow').hidden = !!p.car; $('tLow').classList.toggle('on', p.crouch);
  if (level) write('floor', level < inside.plan.floors ? `FLOOR ${level + 1} OF ${inside.plan.floors}` : 'ROOF');
  const jump = !c && !talk && inside && !game.inMaze(p, 2) ? game.leapHint(look.yaw) : '';
  $('prompt').hidden = !c && !talk && !jump;
  if (c || talk || jump) { const t = `<b>[${jump ? usingPad ? 'A' : keyFor('jump') : usingPad ? 'Y' : keyFor('use')}]</b>  ${jump ? jump : talk ? talk : c.police ? 'Take the police car' : `${c.driver ? 'Take' : c.kind.seat === 1 ? 'Get on' : 'Get in'}: ${c.kind.name}`}`; if ($('prompt').dataset.t !== t) $('prompt').innerHTML = $('prompt').dataset.t = t; }
  atWindow = touch.used && !p.car && !c && !talk && !game.inMaze(p, 2) && !['', 'deadly'].includes(game.leapAhead(look.yaw));
  $('tCar').hidden = !c && !p.car && !talk && !atWindow;
  write('tCar', p.car ? 'GET OUT' : atWindow ? 'JUMP' : near && near.shop ? 'SHOP' : c ? 'CAR' : 'TALK');
  $('tFire').hidden = game.explorer && !p.car;
  write('tFire', p.car ? 'BRAKE' : 'FIRE');
  $('tGun').hidden = !armed;

  const h = game.heist, job = game.errands, on = job.active && job.status();
  $('heist').hidden = !h.active && !on;
  $('heist').classList.toggle('job', !!on);
  if (on) {
    write($('heist').firstElementChild, `SIDE JOB  -  ${job.job.name}`);
    write($('heist').lastElementChild, `${on.text}${on.bars >= 0 ? `   ${'\u25AE'.repeat(on.bars)}${'\u25AF'.repeat(ERRAND.bars - on.bars)}` : ''}   ${time(Math.ceil(job.board.left))}`);
  } else if (h.active) {
    write($('heist').firstElementChild, 'SIDE QUEST  -  ROBBERY');
    write($('heist').lastElementChild, `Stop the robbers: ${h.standing} left   ${time(h.quest.left)}`);
  }
  $('offer').hidden = !h.offered && !job.asked;
  $('offer').classList.toggle('job', job.asked);
  if (h.offered || job.asked) {
    const [line, head, question] = $('offer').children;
    line.style.width = (h.offered ? h.quest.left / HEIST.offer : job.board.left / ERRAND.ask) * 100 + '%';
    write(head, h.offered ? `ROBBERY  ${Math.round(Math.hypot(h.spot.x - p.x, h.spot.y - p.y))} m AWAY` : `${job.job.name}   +$${job.job.pay}`);
    write(question, h.offered ? 'Help the police?' : job.job.question);
    write('offerYes', touch.used ? 'YES' : usingPad ? '[D-pad up]  Yes' : keyed('[Y]  Yes'));
    write('offerNo', touch.used ? 'NO' : usingPad ? '[D-pad down]  No' : keyed('[N]  No'));
  }

  $('wanted').hidden = !T.level;
  if (T.level) {
    const [line, warn] = $('wanted').children, blink = !T.evading || Math.floor(game.real * 3) % 2 || state.calm;
    write(line.firstElementChild, T.evading ? `EVADING ${Math.ceil((1 - T.evadeShare) * C.evadeSeconds(T.level))} s` : 'WANTED');
    [...line.querySelectorAll('i')].forEach((e, k) => { e.className = k < T.level && blink ? 'on' : ''; });
    write(warn, T.arrest > 0.15 ? 'BEING ARRESTED - RUN!' : '');
  }

  showFeats();
  $('message').classList.toggle('show', game.real < messageUntil && !h.offered && !job.asked);
  $('hitMark').style.opacity = game.real < hitUntil ? 1 : 0;
  $('hurtFrom').style.opacity = clamp(hurtUntil - game.real, 0, 1);
  if (game.real < hurtUntil) $('hurtFrom').style.transform = `rotate(${hurtFrom - look.yaw}rad)`;
  $('result').classList.toggle('show', game.real < resultUntil);
  $('lesson').classList.toggle('show', !!L && game.real >= resultUntil);
  if (L) {
    const [line, head, body] = $('lesson').children;
    const [n, of] = game.lesson < LESSONS.length ? [game.lesson + 1, LESSONS.length] : [learn.step + 1, Lessons.PARTS[learn.part].size];
    line.style.width = n / of * 100 + '%';
    write(head, `${L.title}   ${n} / ${of}`);
    write(body, (game.explorer && L.plain) || (touch.used && L.touch) || (usingPad && L.pad) || keyed(L.keys));
  }
  sound.man = state.man;
  const words = game.lesson < LESSONS.length ? TEACH[game.lesson] : L && L.say, nth = game.lesson < LESSONS.length ? game.lesson : L ? L.title + learn.part : -1;
  if (taught.step !== nth) {
    taught = {step: nth, since: game.real, said: !words || !words[2] || (game.zombies && ZOMBIES.silent.includes(nth))};
    if (!taught.said) sound.loadVoice(words[2]);
  }
  if (words && !taught.said && !radio.queue.length && game.real > radio.until + 0.6 && game.real > taught.since + TEACH_AFTER) { taught.said = true; radio.queue.push(words); }
  if (game.real > radio.until && (!radio.queue.length || sound.voiceReady(radio.queue[0][2]) || game.real > radio.until + VOICE_WAIT)) {
    const next = radio.now = radio.queue.shift();
    $('radio').classList.toggle('show', !!next && state.subtitles);
    if (next) { $('radio').classList.remove('WICK', 'HERO', 'ELDER', 'ROSA'); $('radio').classList.add(next[0]); write($('radio').firstElementChild, next[0] === 'HERO' ? state.name.toUpperCase() : next[0] === 'ROSA' ? tapeVoice(state.tale) : next[0]); write($('radio').lastElementChild, next[1]); turnClock(); const spoken = sound.speak(next[2]); radio.until = game.real + (spoken ? spoken + 0.5 : 1.6 + next[1].length * 0.052); }
  }
  drawTalk();
  if (!$('sceneCard').hidden) { $('sceneCard').classList.toggle('show', game.real < cardUntil - 1); if (game.real > cardUntil + 1.2) $('sceneCard').hidden = true; }
  drawMap(dt);
}

// ---- the loop ----------------------------------------------------------------------------------

let last = 0, heat = 0, hunt = {piece: '', until: 0}, manual = false;
const music = new Music();
function tick(now) {
  if (dead) return;
  requestAnimationFrame(tick);
  if (!manual) advance(Math.min(0.25, (now - last) / 1000 || 0));
  last = now;
}
let playedFor = 0;
function advance(passed) {
  const dt = Math.min(passed, 0.1);
  try {
    renderer.calm = state.calm;
    if (mode === 'play') {
      game.talking = game.real < radio.until || radio.queue.length > 0;
      game.update(dt, readInput(dt));
      if ((playedFor += dt) >= 30) { playedFor -= 30; game.count('seconds', 30); save(); }
      for (const e of game.events.splice(0)) handle(e);
      const T = game.traffic, prey = game.everyMachine.some(m => m.hunting && !m.dead), chased = prey || T.level > 0, few = game.royale && game.royale.alive <= 10, hunted = chased || game.state === 'escaping' || few, ear = {x: game.cam.x, y: game.cam.y, yaw: look.yaw};
      let siren = null, least = 160;
      for (const c of T.cars) if (c.siren) { const d = Math.hypot(c.x - ear.x, c.y - ear.y); if (d < least) { least = d; siren = c; } }
      sound.streets(game.player.car, siren, game.zombies ? 0 : clamp((-game.player.x - 4) / 30, 0, 1), ear);
      heat += ((hunted ? 1 : game.inMaze() ? 0.12 : 0) - heat) * Math.min(1, dt * 1.5);
      const land = C.mapNumber(), inMaze = game.inMaze(), home = game.indoors.at(game.player.x, game.player.y), roof = !!home && game.indoors.level(home, game.player.foot ?? game.player.z) >= home.plan.floors,
        house = game.folk.open && game.folk.inside && !roof ? FOLK.keepers[game.folk.inside.kind] : null;
      // A hunt in the city has a piece of its own; it goes on for some seconds after the last one gave up.
      if (T.level > 0) hunt = {piece: 'M_Wanted', until: game.real + 3}; else if (game.zombies && chased) hunt = {piece: 'M_Horde', until: game.real + 6};
      sound.update(heat, game.glow, game.gateLeft >= 0, music.update(dt, inMaze, !few && (inMaze || !game.zombies) && prey, game.state === 'escaping'), game.zombies,
        few ? 'M_Final' : game.royale ? 'M_Royale' : game.errands.song ? 'M_Song' + game.errands.song : game.real < hunt.until ? hunt.piece : house ? house.music : land && !game.zombies ? 'M_Map' + land : '');
      const p = game.player, city = game.zombies ? 0 : clamp((-p.x - 4) / 30, 0, 1), still = game.zombies ? clamp((-p.x - 4) / 30, 0, 1) : 0, room = house && house.air;
      hearMap(dt, p.x < -4 && !room, chased);
      sound.air({A_City: city * (room ? 0.15 : land ? 0.2 : 0.5), ...(land ? {['A_Map' + land]: Math.max(city, still * 0.7) * (room ? 0.12 : 0.6)} : {}), A_Still: still * 0.6, [['A_Hedge', 'A_Vault', 'A_Vault', 'A_Steel', 'A_Deep'][Math.floor(game.level / 5)]]: (1 - Math.max(city, still)) * 0.4, ...(room ? {[room]: 0.45} : {}), A_Roof: roof && !game.zombies ? 0.45 : 0,
        S_RingBurn: game.royale && !p.dead && !game.royale.over && game.royale.outside() ? 0.5 : 0, S_Heart: !p.dead && p.health < 0.3 * p.maxHealth ? 0.6 : 0});
      const busker = game.folk.music;
      sound.busker(busker && !game.errands.song && Math.hypot(busker.x - ear.x, busker.y - ear.y) < 60 ? busker : null, ear, game.errands.whole ? 'M_Song4' : 'M_Busker');
      const bomb = game.errands.ticking;
      sound.ticking(bomb, ear, bomb ? bomb.z - game.player.z : 0);
      renderer.adapt(passed);
      renderer.draw(game, dt);
      drawHud(dt);
      if (matchEnds && game.royale && game.real > matchEnds && ((!radio.queue.length && game.real > radio.until) || game.real > matchEnds + 9)) { matchEnds = 0; matchPage(); }
    } else {
      readPad(dt);
      if (mode === 'pause' && framed) drawFramed(dt);
      if (mode === 'menu') { const view = stageLook(dt); renderer.adapt(passed); renderer.draw(game, dt, view); }
    }
  } catch (error) { console.error(error); trouble('Something went wrong: ' + error.message); }
}
canvas.tabIndex = -1;
canvas.addEventListener('webglcontextlost', e => { e.preventDefault(); if (!dead) trouble('The graphics card stopped the picture.'); });
addEventListener('resize', () => { if (mode === 'pause' && renderer) requestAnimationFrame(() => renderer.draw(game, 0)); });

apply();
// The figures are calculated first, which takes a moment: the browser shows the page before.
requestAnimationFrame(() => setTimeout(() => {
  try {
    renderer = new Renderer(canvas);
    setStage();
    title();
    requestAnimationFrame(tick);
  } catch (error) { console.error(error); trouble(error.message); }
}, 30));

// For the automatic check of the page.
if (location.hash.includes('test')) window.timeTorch = {get game() { return game; }, get stage() { return stage; }, get mode() { return mode; }, get renderer() { return renderer; }, look, state, start, sound, advance, handle, set manual(v) { manual = v; }};
