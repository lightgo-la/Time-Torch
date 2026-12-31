// The city of the browser edition: equal rules as in C++.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import * as C from '../../site/play/city.mjs';
import * as Houses from '../../site/play/houses.mjs';
import {roundsIn} from '../../site/play/mind.mjs';
import * as Street from '../../site/play/street.mjs';
import {LESSONS} from '../../site/play/game.mjs';
import {Quest, crewFor, findSpot} from '../../site/play/heist.mjs';
import {CALLS, LINES, ROYALE_LINES, SHARE, TEACH} from '../../site/play/data.mjs';
import {shareLink, shareText} from '../../site/play/share.mjs';
import {CHAPTERS, cleanName, linesFor, personal} from '../../site/play/rules.mjs';
import {accentOf, accentsOf, falls, hullOf, trimsOf} from '../../site/play/trims.mjs';

const golden = JSON.parse(fs.readFileSync(new URL('city.json', import.meta.url)));
const VOICES = new Set(fs.readdirSync(new URL('../../site/play/voice/', import.meta.url)));
class Hash {
  h = 2166136261;
  add(...numbers) { for (const v of numbers) for (let k = 0; k < 4; ++k) this.h = Math.imul(this.h ^ (v >>> (8 * k) & 255), 16777619); return this; }
  at(p) { return this.add(Math.floor((p[0] - C.CX) * 100 + 0.5 + 1e-6), Math.floor(p[1] * 100 + 0.5 + 1e-6)); }
  cm(p) { return this.add(Math.floor(p[0] + 0.5), Math.floor(p[1] + 0.5)); }
  get value() { return this.h >>> 0; }
}

test('streets, signals, routes, blocks and the rules of the police equal the C++ version', () => {
  const lanes = new Hash(), ways = new Hash(), signals = new Hash(), blocks = new Hash(), roads = new Hash(), numbers = new Hash(), crimes = new Hash();
  for (let i = 0; i < C.LINES; ++i) for (let j = 0; j < C.LINES; ++j) {
    const n = C.node(i, j);
    lanes.at([C.nodeX(n), C.nodeY(n)]);
    for (let d = 0; d < 4; ++d) {
      const b = C.step(n, d);
      if (b < 0) continue;
      lanes.at(C.lanePoint(n, b, 0.3, C.PARK)).at(C.entryPoint(n, b)).at(C.exitPoint(n, d)).add(...C.exits(b, d));
      for (let t = 0; t < 40; ++t) signals.add(C.signal(n, d, t * 0.7));
    }
    for (const p of C.waypoints(n, C.node((i * 5 + j) % C.LINES, (j * 7 + 3) % C.LINES))) ways.at(p);
  }
  for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) { C.blockLoop(i, j).forEach(p => blocks.at(p)); numbers.add(C.hash(i, j, 77), C.hash(i * 2 + 1, j * 2, 1337)); }
  for (let x = -260; x <= 260; x += 7) for (let y = -260; y <= 260; y += 3) roads.add(C.onRoad(x + C.CX, y) ? 1 : 0);
  for (let level = 0; level <= C.MAX_WANTED; ++level) {
    for (const crime of ['shots', 'assault', 'murder', 'carjack', 'hitPerson', 'copAssault', 'copKilled']) for (const seen of [false, true]) crimes.add(C.applyCrime(level, crime, seen));
    crimes.add(C.evadeSeconds(level), C.quota(level).officers, C.quota(level).cars);
  }
  const spread = new Hash(), heists = new Hash(), counts = Array(64).fill(0);
  for (let k = 0; k < 150; ++k) {
    const area = C.emptiest(counts, k * 7919);
    ++counts[area];
    if (k % 5 === 0) counts[k % 64] += 2;
    spread.add(area, C.crowded(counts, 3) + 1);
  }
  for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) spread.add(C.quarterOf(i, j));
  for (let v = 0; v < 9; ++v) for (let k = 0; k < 40; ++k) heists.add(...crewFor(v, Math.imul(k, 2654435761) >>> 0));
  for (let k = 0; k < 60; ++k) {
    const q = new Quest().shuffle(Math.imul(k, 2654435761) >>> 0), ms = () => Math.floor(q.left * 1000 + 0.5);
    heists.add(ms());
    q.vaultSecured();
    heists.add(ms(), +q.between);
    q.update(100, true, 0);
    q.answer(false);
    heists.add(ms());
  }
  for (let x = -240; x <= 240; x += 31) for (let y = -240; y <= 240; y += 37) {
    const s = findSpot(x + C.CX, y, x * 13 + y * 7 + 9000);
    if (s) { heists.at([s.x, s.y]); heists.add(Math.floor(s.ax * 100 + 0.5), Math.floor(s.ay * 100 + 0.5)); }
  }
  const heroes = new Hash();
  for (const moment of Object.keys(LINES)) for (let v = 1; v <= CHAPTERS + 1; ++v) for (let t = 0; t < 3; ++t) for (const l of linesFor(moment, v, false, t)) for (let k = 0; k < 4; ++k) {
    const [speaker, text, id] = personal(l, k & 1 ? 'Zoe' : 'Ember', k > 1);
    heroes.add(...Buffer.from(`${id}|${speaker}|${text}`));
  }
  const shares = new Hash();
  for (let l = 0; l < 25; ++l) for (const site of SHARE.sites) shares.add(...Buffer.from(shareLink(site, shareText({vault: l + 1, level: l, seconds: 37.6 * l, rank: l % 5, score: l * 777}))));
  const hangs = new Hash();
  for (let i = 0; i < 16; ++i) for (let j = 0; j < 16; ++j) {
    const house = C.hash(i, j, 1337);
    for (const side of [0, 1]) for (let bay = 0; bay < 4; ++bay) hangs.add(Street.shopAt(house, side, bay), Street.posterAt(house, side, bay), Street.stopPoster(house, side));
    hangs.add(...[3, 9, 10].map(floors => Street.boardAt(house, floors)), Street.boardSide(house));
  }
  const houses = new Hash(), trims = new Hash(), H = Houses;
  for (let i = 0; i < 16; ++i) for (let j = 0; j < 16; ++j) {
    const h = {x: i * 1900 - 9000, y: j * 1900, sx: 1560 + i * 16, sy: 1800 - j * 16, signX: i % 2 ? 1 : -1, signY: j % 2 ? 1 : -1, pick: C.hash(i, j, 1337), floors: 2 + i * j % 30, hospital: i === 3 && j === 5, station: i === 5 && j === 3, style: (i + j) % 4, base: (i * 5 + j * 3) % 7 < 2}, r = new H.Room(h);
    for (const level of [0, 1, H.lowFloors(h.floors), h.floors - 1]) for (const side of [0, 1]) for (let k = 0; k < 40; ++k) houses.add(H.paneAt(h, level, side, (k - 20) * 47, k * 97 % 340) + 1);
    for (const o of trimsOf(h)) { trims.add(o.what, o.side, o.sign > 0 ? 1 : 0, o.level, o.paint, falls(o, o.level, o.along - 60, o.along + 60, 113, 227) ? 1 : 0); trims.cm([o.along, o.up]); trims.cm([o.wide, o.high]); }
    for (const mars of [false, true]) { const [r, g, b] = hullOf(h, mars); trims.cm([r * 1000, g * 1000]); trims.cm([b * 1000, accentOf(h)]); }
    for (let level = 0; level < Math.min(9, h.floors); ++level) for (const a of accentsOf(h, level, H.furniture(h, level))) { trims.add(a.what, a.turn); trims.cm([a.x, a.y]); trims.cm([a.wide * 100, a.deep * 100]); trims.cm([a.up, a.high * 100]); }
    for (const p of r.inside) { houses.add(p.what, p.turn); houses.cm([p.x, p.y]); }
    for (const b of H.walls(h, 18, H.WALL, H.CEILING)) { houses.cm([b.x0, b.y0]); houses.cm([b.x1, b.y1]); houses.add(b.z1); }
    r.lie.forEach((p, s) => {
      houses.cm(p);
      for (const round of [0, 1]) for (const way of [0, 1, 2]) { const l = H.lootAt(h, s, round, way > 0, way > 1, round * 25); houses.add(l ? {ammo: 1, health: 2, clothes: 3, cash: 4, good: 5}[l.what] : 0, l ? l.amount : 0, l && l.what === 'ammo' ? l.gun : 0, (l && l.good) || 0); }
      const from = [h.x + h.signX * (h.sx * 0.5 + 300), h.y + (s - 1) * h.sy * 0.6];
      houses.cm(r.next(from, p)); houses.cm(r.next(p, from)); houses.cm(r.next(r.open[s % r.open.length].inside, p));
    });
    const home = new H.Home(h), boxes = all => { for (const b of all) { houses.cm([b.x0, b.y0]); houses.cm([b.x1, b.y1]); houses.add(b.z0, b.z1); } }, low = H.lowFloors(h.floors);
    for (let level = 1; level <= h.floors; ++level) { // every floor above, and the roof
      const inside = H.furniture(h, level);
      for (const p of inside) { houses.add(p.what, p.turn); houses.cm([p.x, p.y]); }
      houses.add(H.lookOf(h, level));
      boxes(H.rails(H.stairs(h, level - 1)));
      boxes(H.slabs(h, level, 18));
      H.spotsOf(h, inside, level).forEach((p, s) => { houses.cm(p); const l = H.lootAt(h, H.firstSpot(level) + s, i, j % 4 > 0, j % 4 > 2, j * 5); houses.add(l ? {ammo: 1, health: 2, clothes: 3, cash: 4, good: 5}[l.what] : 0, l ? l.amount : 0, (l && l.good) || 0); });
    }
    boxes(H.slabs(h, low, 18, true)); boxes(H.hut(h)); boxes(H.rim(H.partOf(h, h.floors))); boxes(H.shell(h, 18));
    if (low < h.floors) boxes(H.shell(h, 18, true));
    for (let a = 0; a < 96; ++a) { // through the windows, out of them and down
      const level = a < 16 ? 0 : a * 7 % (h.floors + 1), side = a % 2, sign = Math.floor(a / 2) % 2 ? 1 : -1, part = H.partOf(h, level), half = (side ? part.sy : part.sx) * 0.5;
      const far = half + (a < 16 || level === low ? 90 - a * 37 % 220 : -40 - a * 23 % 130), along = (a * 13 % 41 / 41 - 0.5) * (side ? part.sx : part.sy), p = side ? [h.x + along, h.y + sign * far] : [h.x + sign * far, h.y + along];
      const t = [side ? Math.cos(a * 0.4) * 0.3 : sign, side ? sign : Math.sin(a * 0.4) * 0.3], size = Math.hypot(...t) * (far > half ? -1 : 1), to = t.map(v => v / size), l = home.leapAt(p, level * 340 + a % 3 * 20, to), eye = home.leanAt(p, level * 340, to);
      houses.add(l ? 1 + l.pane + 100 * l.side + 1000 * (l.sign > 0) + 10000 * l.out : 0);
      if (l) { const at = H.leapWay(l, a / 96); houses.cm(at); houses.add(Math.floor(at[2] + 0.5)); }
      houses.add(eye ? 1 : 0);
      if (eye) { houses.cm(eye); houses.add(Math.floor(eye[2] + 0.5)); }
      houses.add(Math.floor(H.fallShare(a * 25) * 1000 + 0.5));
    }
    // Windows to jump through, the shorter way through one, and what a monster does in the house.
    const mark = w => w.pane + 100 * w.side + 1000 * (w.sign > 0);
    for (let level = 0; level < Math.min(h.floors, 7); ++level) for (const w of home.windowsOn(level)) { houses.add(mark(w) + 10000 * w.goes + 20000 * w.comes); houses.cm(w.in); houses.cm(w.out); }
    for (let a = 0; a < 24; ++a) {
      const inner = [h.x + (a % 5 - 2) * h.sx * 0.18, h.y + (a % 7 - 3) * h.sy * 0.12], outer = [h.x + Math.cos(a * 0.7) * 2600, h.y + Math.sin(a * 0.7) * 2600], w = a % 2 ? home.shortcut(inner, a % 4 * 340, outer, 0, 2) : home.shortcut(outer, 0, inner, a % 4 * 340, 2);
      houses.add(w ? 1 + mark(w) : 0);
    }
    for (let seed = 0; seed < 4; ++seed) for (const s of roundsIn(home, seed * 77 + i, seed * j % (h.floors + 1), 1 + seed, h.floors - seed % 2)) { houses.add(s.level); houses.cm(s.at); houses.add(s.window ? s.window.pane + 1 : 0); }
    const post = H.keeperAt(h);
    houses.cm([post.x, post.y]); houses.cm(post.front);
    const place = k => [h.x + (k % 5 - 2) * h.sx * 0.23, h.y + (Math.floor(k / 5) - 2) * h.sy * 0.23];
    for (let a = 0; a < 32; ++a) { // the ways between the first two floors, and between any two
      const from = place(a % 25), to = place((a * 7 + i) % 25), here = a < 25 ? a % 2 : (a * 5 + j) % (h.floors + 1), there = a < 25 ? Math.floor(a / 2) % 2 : (a * 11 + i) % (h.floors + 1), z = here * 340, toZ = there * 340 + (a % 3 === 2 ? 150 : 0);
      houses.cm(home.next(from, z, to, toZ)); houses.add(Math.floor(home.floor(from, z) + 0.5));
    }
  }
  for (let i = 0; i < 12; ++i) { // the ways between four houses that stand close together
    const four = [0, 1, 2, 3].map(k => ({x: k % 2 * (1900 + i * 7) - 3000, y: Math.floor(k / 2) * (1890 - i * 5) + 1000, sx: 1700 - (k * 37 + i * 11) % 90, sy: 1720 - (k * 53 + i * 17) % 110, signX: k % 2 ? 1 : -1, signY: k > 1 ? 1 : -1, pick: C.hash(i, k, 1337), floors: 4, hospital: false, station: false}));
    const yard = new H.Yard(four), room = new H.Room(four[i % 4]);
    for (let a = 0; a < 24; ++a) for (let b = 0; b < 24; ++b) {
      const from = [-4150 + a * 180, -100 + a * 7 % 24 * 173], to = [-4150 + b * 5 % 24 * 180, -100 + b * 173], path = yard.way(from, to);
      houses.cm(path.next); houses.add(Math.floor(Math.min(path.far, 1e6) + 0.5)); houses.cm(room.next(from, room.lie[b % room.lie.length], yard));
    }
  }
  for (const [name, h] of Object.entries({houses, trims, hangs, lanes, ways, signals, blocks, roads, numbers, crimes, spread, heists, heroes, shares})) assert.equal(h.value, golden[name], name);
});

test('the name of the player: cleaned like in C++, and every take of every line was recorded', () => {
  for (const [raw, name] of [['', 'Ember'], ['  \u202e \n', 'Ember'], ['  A   b ', 'A b'], ['abcdefghijklmnop', 'abcdefghijkl'], ['abcdefghijk mn', 'abcdefghijk'], ['\ubbfc\uc900', '\ubbfc\uc900'], [undefined, 'Ember']]) assert.equal(cleanName(raw), name);
  assert.equal(personal(['WICK', 'Hello, Ember.', 'X'], "$& <b>", true)[1], 'Hello, $& <b>.', 'the name is only text');
  for (const explorer of [false, true]) for (const moment of Object.keys(LINES)) for (let v = 1; v <= CHAPTERS + 1; ++v) for (let t = 0; t < 3; ++t) for (const l of [...linesFor(moment, v, explorer, t), ...linesFor(moment, v, explorer, t, true)]) for (let k = 0; k < 4; ++k) {
    const id = personal(l, k & 1 ? 'Zoe' : 'Ember', k > 1)[2];
    assert.ok(VOICES.has(`${id}.mp3`), id);
  }
});

test('every line of the battle royale was recorded', () => {
  let n = 0;
  for (const l of Object.values(ROYALE_LINES).flat(2)) for (let k = 0; k < 4; ++k, ++n) {
    const id = personal(l, k & 1 ? 'Zoe' : 'Ember', k > 1)[2];
    assert.ok(VOICES.has(`${id}.mp3`), id);
  }
  assert.ok(n >= 40);
});

test('the steps of the tutorial and all calls have their sounds', () => {
  assert.equal(TEACH.length, LESSONS.length);
  for (const [, text, id] of TEACH) if (id) assert.ok(text && VOICES.has(`${id}.mp3`), id);
  for (const [group, count] of [...Object.entries(CALLS).map(([group, [count]]) => [group, count]), ...['S_Claw', 'M_Still', 'M_Title', 'M_Final', 'M_Wanted', 'M_Horde', 'M_Hospital', 'M_Station', 'A_Hospital', 'A_Station', 'A_Office', 'A_Still', 'A_Hedge', 'A_Steel', 'A_Deep'].map(name => [name, ''])]) for (let k = 1; k <= (count || 1); ++k) assert.ok(fs.existsSync(new URL(`../../site/play/sound/${group}${count && k}.mp3`, import.meta.url)), group + k);
});

test('the city is built: houses, parks, trees, signals, and nothing solid stands on a lane', () => {
  const city = C.cityPlan();
  assert.ok(city.buildings.length > 200 && city.parks.length >= 3 && city.trees.length > 500 && city.signs.length === 2);
  const hung = kind => city.panels.filter(p => p.kind === kind);
  assert.ok(hung('shop').length > 300 && hung('window').length > 150 && hung('board').length > 20 && hung('lit').length > 40);
  for (const [kind, n] of [['shop', Street.SHOPS], ['board', Street.BOARDS], ['window', Street.POSTERS]]) assert.equal(new Set(hung(kind).map(p => p.k)).size, n, `every ${kind} hangs somewhere`);
  for (const p of city.panels) assert.ok(Object.values(p).every(v => typeof v === 'string' || Number.isFinite(v)) && p.w > 0.9 && !C.onRoad(p.x, p.y));
  for (const b of city.solids) if (C.inCity((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2)) assert.ok(!C.onRoad((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2), JSON.stringify(b));
});
