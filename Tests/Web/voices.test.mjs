// Voices of everybody in the streets, and the sounds of walls, steps, weapons and cars: every name that can be asked for has its recording, and it is asked for at the right moment.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import * as C from '../../site/play/city.mjs';
import {CALLS, FOLK, SHOUTS, STEPS, WEAPONS} from '../../site/play/data.mjs';
import {Game, LESSONS} from '../../site/play/game.mjs';
import {Person} from '../../site/play/traffic.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, RIFLE = 3, GRENADE = 4, BAZOOKA = 5;
const has = name => fs.existsSync(new URL(`../../site/play/sound/${name}.mp3`, import.meta.url));
const game = (options = {}) => { const g = new Game({vault: 1, seed: 5, level: 5, lesson: LESSONS.length, ...options}); g.traffic.maintain = () => {}; g.heist.update = () => {}; g.events.length = 0; return g; };
const calls = g => g.events.filter(e => e.type === 'call').map(e => (e.own ? 'H_' : '') + e.group), sounds = (g, type) => g.events.filter(e => e.type === type);
const source = fs.readFileSync(new URL('../../site/play/audio.mjs', import.meta.url), 'utf8');

test('every shout, step and sound of a wall has its recordings', () => {
  for (const [group, [count]] of Object.entries(CALLS)) for (let k = 1; k <= count; ++k) assert.ok(has(group + k), group + k);
  for (const [name, count] of [...source.match(/const TAKES = (\{[^}]*\})/)[1].matchAll(/(S_\w+): (\d)/g)].map(m => [m[1], Number(m[2])])) for (let k = 1; k <= count; ++k) assert.ok(has(k > 1 ? name + k : name), name + k);
  for (const name of source.match(/const FILES = (\[[^\]]*\])/)[1].matchAll(/'(\w+)'/g)) assert.ok(has(name[1]), name[1]);
  for (const step of [...STEPS.maze, ...STEPS.house, ...STEPS.street, ...STEPS.lawn, 'S_Rubble']) assert.ok(has(step) && source.includes(`'${step}'`), step);
  for (let k = 1; k <= 5; ++k) assert.ok(has('S_City' + k));
});

test('every role, every keeper and both kinds of officers have words for every moment', () => {
  for (const r of FOLK.roles) for (const sex of ['W', 'M']) if (sex === 'M' || r.woman[0]) for (const what of ['Fear', 'Hurt', 'Down', 'Boom', 'Pass']) assert.ok(CALLS[r.voice + sex + what], r.voice + sex + what);
  for (const k of FOLK.keepers) for (const what of ['Fear', 'Hurt', 'Down', 'Wall']) assert.ok(CALLS[k.voice + what], k.voice + what);
  for (const what of ['Halt', 'Lost', 'Got', 'Fire', 'Hurt', 'Down', 'Boom', 'Chat']) for (const sex of ['W', 'M']) assert.ok(CALLS[`P_${what}${sex}`], what + sex);
  for (const what of ['Throw', 'Break', 'Reload']) for (const who of ['H_', 'HM_']) assert.ok(CALLS[who + what], who + what);
});

test('people cry out with the voice of their role: frightened, hit, and when something bursts', () => {
  const g = game({place: 'city'}), t = g.traffic, [x, y] = [g.player.x, g.player.y], groups = new Set();
  t.cars.length = 0;
  for (let n = 0; n < 40; ++n) {
    const o = new Person(x + 6, y, false);
    Object.assign(o, {role: n % 7, woman: n % 2 === 0});
    t.people = [o];
    const own = FOLK.roles[o.role].voice + (o.woman ? 'W' : 'M');
    g.events.length = 0;
    t.panicAround(x, y, 35);
    const [fear] = calls(g);
    assert.ok(fear === own + 'Fear' || fear === 'C_Fear' + (o.woman ? 'W' : 'M'), fear);
    groups.add(fear);
    g.events.length = 0;
    t.hurt(o, 10, x, y, false, false);
    t.hurt(o, 1000, x, y, false, false);
    assert.deepEqual(calls(g).filter(c => !c.endsWith('Fear')), [own + 'Hurt', own + 'Down']);
  }
  assert.ok(groups.size > 10);
  const o = Object.assign(new Person(x + 9, y, false), {role: 2, woman: true}), cop = Object.assign(new Person(x + 9, y + 2, true), {woman: false});
  t.people = [o, cop];
  let police = 0;
  for (let n = 0; n < 30; ++n) {
    o.state = 'walk'; o.down = 0; o.health = 100; cop.health = 120; cop.down = 0;
    g.events.length = 0;
    g.blasts.burst(GRENADE, x + 9, y + 24, 0.2);
    assert.ok(calls(g).includes('N_TouristWBoom'), calls(g).join());
    police += calls(g).includes('P_BoomM');
  }
  assert.ok(police > 4 && police < 27);
});

test('a keeper minds the wall of the house, a machine the wall of the maze, and the player has a word for it', () => {
  const g = game({place: 'city'}), p = g.player, h = g.indoors.houses.find(q => q.kind === 0);
  g.traffic.cars.length = 0;
  g.traffic.people.length = 0;
  Object.assign(p, {x: h.x, y: h.y, z: C.KERB});
  for (let k = 0; k < 40; ++k) g.update(1 / 30, STILL);
  assert.ok(g.traffic.people.some(o => o.keeper && o.house.n === h.n));
  let broke = 0, minds = 0;
  const b = C.cityPlan().houses[h.n].fronts.find(f => f.glass.side === 0 && !f.glass.top), f = g.breaches.faceOf(b), rows = [0, 1, 2], columns = [...Array(Math.min(4, Math.round((f.wide - 120) / 120))).keys()];
  for (const column of columns) for (const row of rows) {
    const q = {level: 0, column, row}, box = g.breaches.boxOf(f, g.breaches.rectOf(f, q));
    g.events.length = 0;
    assert.ok(g.breaches.harm(f, q, 1e6, [box.x0, (box.y0 + box.y1) / 2, (box.z0 + box.z1) / 2], [1, 0, 0]));
    minds += calls(g).includes('K_ShopWall');
    broke += calls(g).includes('H_Break');
  }
  assert.equal(minds, rows.length * columns.length);
  assert.ok(broke > 0);
  // Pieces lie before the hole, and one walks on them; on the other side of the house it is quiet.
  const at = g.breaches.boxOf(f, g.breaches.rectOf(f, {level: 0, column: 0, row: 0}));
  assert.ok(g.breaches.rubble((at.x0 + at.x1) / 2 + 0.6, (at.y0 + at.y1) / 2, C.KERB));
  assert.ok(!g.breaches.rubble(h.x * 2 - (at.x0 + at.x1) / 2, h.y, C.KERB) && !g.breaches.rubble((at.x0 + at.x1) / 2, (at.y0 + at.y1) / 2, C.KERB + 3.6));

  const m = game(), maze = m.maze, c = [...maze.open.keys()].find(k => maze.i(k) > 1 && maze.i(k) < maze.size - 3 && !maze.isOpen(k, 0)), wall = {x: maze.x(c) + 2.1, y: maze.y(c)}, one = m.machines[0];
  m.traffic.people.length = 0;
  Object.assign(m.player, {x: wall.x - 5, y: wall.y});
  m.update(1 / 30, STILL);
  Object.assign(one, {x: wall.x + 3, y: wall.y, dead: false});
  m.events.length = 0;
  const face = m.breaches.faceOf(m.breaches.sideOf(c, 0));
  assert.ok(m.breaches.harm(face, {level: 0, column: 1, row: 0}, 1e6, [wall.x, wall.y, 0.7], [-1, 0, 0]));
  const said = calls(m).find(q => q.endsWith('Wall'));
  assert.ok(said && CALLS[said], calls(m).join());
});

test('who the player passes has a word, officers talk into the radio, and neither all the time', () => {
  const g = game({place: 'city'}), p = g.player, t = g.traffic;
  t.cars.length = 0;
  const o = Object.assign(new Person(p.x + 2, p.y, false), {role: 4, woman: false}), cop = Object.assign(new Person(p.x, p.y + 5, true), {woman: true});
  const pass = (list, seconds) => { g.events.length = 0; for (let k = 0; k < seconds * 10; ++k) { t.people = list; g.real += 0.1; g.folk.remark(0.1); } return calls(g); };
  assert.deepEqual(pass([o], 30), ['N_ElderMPass'], 'once a minute');
  assert.deepEqual(pass([cop], 30), ['P_ChatW']);
  g.real += 100;
  t.level = 1;
  assert.deepEqual(pass([o, cop], 40), [], 'not while the police are looking for the player');
  t.level = 0;
  o.state = 'flee';
  assert.deepEqual(pass([o], 40), []);
});

test('a bullet that passes the head is heard, one that comes from the own gun or stays away is not', () => {
  const g = game({place: 'city'}), p = g.player, heard = (from, to) => { g.events.length = 0; g.streak(from, to); return sounds(g, 'whizz').length; };
  assert.equal(heard([p.x - 20, p.y + 0.8, 1.4], [p.x + 20, p.y + 0.8, 1.7]), 1);
  assert.equal(heard([p.x - 20, p.y + 5, 1.4], [p.x + 20, p.y + 5, 1.7]), 0);
  assert.equal(heard([p.x - 20, p.y, 1.4], [p.x, p.y, 1.4]), 0, 'it has met the player');
  assert.equal(heard([p.x + 1, p.y, 1.4], [p.x + 40, p.y, 1.4]), 0);
});

test('steps tell the ground; jumping, landing, loading and getting into a car are heard', () => {
  const g = game({place: 'city'}), p = g.player;
  g.traffic.people.length = 0;
  assert.equal(g.ground, 'S_Step');
  for (const [kind, step] of [[0, 'S_Wood'], [2, 'S_Tile'], [4, 'S_Tile'], [5, 'S_Tile']]) { const h = g.indoors.houses.find(q => q.kind === kind); Object.assign(p, {x: h.x, y: h.y, z: C.KERB}); assert.equal(g.ground, step); }
  [p.x, p.y] = C.START; p.z = C.groundAt(p.x, p.y);
  g.events.length = 0;
  for (let k = 0; k < 60; ++k) g.update(1 / 60, {...STILL, brake: k < 5});
  assert.equal(sounds(g, 'jump').length, 1);
  assert.equal(sounds(g, 'land').length, 1);
  p.owned[RIFLE] = true; p.weapon = RIFLE; Object.assign(p.ammo[RIFLE], {mag: 1, reserve: 60});
  g.reload();
  assert.equal(sounds(g, 'reload').at(-1).weapon, RIFLE);
  const car = g.traffic.cars[0];
  if (car) { g.events.length = 0; g.traffic.take(car); assert.equal(sounds(g, 'drive').length, 1); }
  const tiers = [0, 5, 10, 15, 20].map(level => { const m = game({level}); const k = [...m.maze.open.keys()][20]; Object.assign(m.player, {x: m.maze.x(k), y: m.maze.y(k)}); return m.ground; });
  assert.deepEqual(tiers, STEPS.maze);
  for (let k = 0; k < STEPS.street.length; ++k) assert.ok(STEPS.street[k] && STEPS.lawn[k]);
  assert.equal(WEAPONS.length > BAZOOKA, true);
});
