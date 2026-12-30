// Walls that break: the rules of C++, every weapon, ways through holes, and what makes walls whole again.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import * as B from '../../site/play/breach.mjs';
import * as C from '../../site/play/city.mjs';
import * as House from '../../site/play/houses.mjs';
import {BREACH, WALLS, WEAPONS} from '../../site/play/data.mjs';
import {Game, LESSONS} from '../../site/play/game.mjs';
import {ALWAYS, floorAt} from '../../site/play/indoors.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, golden = JSON.parse(fs.readFileSync(new URL('city.json', import.meta.url))), PISTOL = 0, SMG = 1, SHOTGUN = 2, RIFLE = 3, SNIPER = 6, GRENADE = 4, BAZOOKA = 5, BLADE = 7;
class Hash {
  h = 2166136261;
  add(...numbers) { for (const v of numbers) for (let k = 0; k < 4; ++k) this.h = Math.imul(this.h ^ (v >>> (8 * k) & 255), 16777619); return this; }
  cm(...p) { return this.add(...p.map(v => Math.floor(v + 0.5 + 1e-6))); }
}
const game = (options = {}) => { const g = new Game({vault: 1, seed: 5, level: 5, explorer: false, lesson: LESSONS.length, ...options}); g.events.length = 0; return g; };
const events = (g, type) => g.events.filter(e => e.type === type);
const alone = g => { g.traffic.people.length = g.traffic.cars.length = g.streets.walkers.length = g.things.length = 0; g.machines.length = 0; };
const arm = (g, weapon) => { const p = g.player; p.owned[weapon] = true; p.weapon = weapon; Object.assign(p.ammo[weapon], {mag: WEAPONS[weapon].mag, reserve: 999}); p.nextShot = p.reloadEnd = 0; };
/** A wall inside the maze between two cells that both have room, the wall looks along x: its cells and its middle. */
function mazeWall(g, need = () => true) {
  const m = g.maze;
  for (let c = 0; c < m.open.length; ++c) if (m.i(c) > 1 && m.i(c) < m.size - 3 && !m.isOpen(c, 0) && need(c)) return {c, next: m.step(c, 0), x: m.x(c) + 2.1, y: m.y(c)};
  throw new Error('no such wall');
}
/** The player stands before a place and shoots at it until done() or the time is over; returns the seconds. */
function shootAt(g, weapon, from, to, done, most = 60) {
  const p = g.player, yaw = Math.atan2(to[1] - from[1], to[0] - from[0]);
  arm(g, weapon);
  for (let k = 0; k < most * 30; ++k) {
    Object.assign(p, {x: from[0], y: from[1], vx: 0, vy: 0, health: p.maxHealth});
    p.ammo[weapon].reserve = 999;
    const eye = [p.x, p.y, 1.5 + p.z], pitch = Math.atan2(to[2] - eye[2], Math.hypot(to[0] - eye[0], to[1] - eye[1]));
    g.update(1 / 30, {...STILL, yaw, pitch, aim: true, fire: weapon === PISTOL || weapon === SHOTGUN || weapon >= GRENADE ? k % 2 === 0 : true});
    if (done()) return k / 30;
  }
  return Infinity;
}

test('panels, holes, damage of blasts and what is left of a wall equal the C++ version', () => {
  const all = new Hash(), int = v => v | 0;
  for (let K = 0; K < 3000; ++K) {
    const wide = 900 + K * 37 % 2500, along = (K * 71 % 997 / 997 - 0.5) * wide, up = K * 53 % 345, p = B.housePanelAt(wide, along, up), m = B.mazePanelAt((K * 71 % 997 / 997 - 0.5) * 420, K * 53 % 430), holes = [];
    for (const q of [p, m]) all.add(int(q ? q.column : -1), int(q ? q.row : -1));
    if (p) holes.push(B.houseRect(wide, p));
    if (m) holes.push(B.mazeRect(m));
    for (const q of B.rest({a0: -wide / 2, a1: wide / 2, z0: 0, z1: 340}, holes)) all.cm(q.a0, q.a1).cm(q.z0, q.z1);
    for (const w of [GRENADE, BAZOOKA]) all.add(Math.floor(B.blastOnWall(w, K * 0.11) * 100 + 0.5));
    all.add(B.stage(K / 2000 - 0.1));
  }
  assert.equal(all.h >>> 0, golden.breaches);
});

test('pistol and SMG crack a wall, shotgun and rifle break through, a rocket makes a hole at once, a blade does nothing', () => {
  const seconds = [PISTOL, SMG, SHOTGUN, RIFLE, BAZOOKA].map(weapon => {
    const g = game(), w = mazeWall(g);
    alone(g);
    const from = weapon === BAZOOKA ? [w.x - 6, w.y] : [w.x - 2.4, w.y], far = weapon === BAZOOKA && !g.walls.sees(w.x - 6, w.y, 1, w.x - 0.5, w.y, 1);
    const f = () => g.breaches.faces.get(`m${w.c}:0`);
    return shootAt(g, weapon, far ? [w.x - 2.4, w.y] : from, [w.x, w.y, 1.2], () => f() && f().holes.length > 0, 90);
  });
  assert.ok(seconds.every(Number.isFinite), seconds.join(' '));
  assert.ok(seconds[4] < 1.5 && Math.max(seconds[2], seconds[3]) * 1.8 < Math.min(seconds[0], seconds[1]), `pistol, SMG, shotgun, rifle, bazooka: ${seconds.map(s => s.toFixed(1)).join(' ')} s`);
  assert.equal(BREACH.share[BLADE], 0, 'the blades of machines');
});

test('harder walls of higher levels take longer, and the wall around the maze twice as long', () => {
  let last = 0;
  for (const [tier, level] of [0, 5, 10, 15, 20].entries()) {
    const g = game({level}), w = mazeWall(g), inner = g.breaches.faceOf(g.breaches.sideOf(w.c, 0)), edge = [...g.walls.sides.values()].find(b => b.maze.outer), outer = g.breaches.faceOf(edge);
    assert.equal(g.breaches.tier, tier);
    assert.ok(inner.full > last && outer.full === inner.full * BREACH.outer, `${inner.full} ${outer.full}`);
    assert.equal(inner.material, ['hedge', 'brick', 'stone', 'steel', 'obsidian'][tier]);
    last = inner.full;
  }
  assert.equal(BREACH.maze.length, WALLS.length);
});

test('a hole in a maze wall is a way: for the player, for the map and for the machines', () => {
  const g = game(), m = g.maze, w = mazeWall(g, c => m.path(c, m.step(c, 0)).length > 7), b = g.breaches, p = g.player, far = m.path(w.c, w.next).length;
  const machines = g.machines.slice();
  alone(g);
  const f = b.faceOf(b.sideOf(w.c, 0)), break1 = row => b.harm(f, {level: 0, column: 0, row}, 1e6, [w.x, w.y - 1.2, 0.5 + row], [-1, 0, 0]);
  break1(0);
  assert.ok(!m.isOpen(w.c, 0) && !f.gaps.length, 'one row is too low to walk through');
  assert.ok(g.walls.ray(w.x - 1, w.y - 1.25, 0.5, 1, 0, 0, 2).t >= 2 && g.walls.ray(w.x - 1, w.y - 1.25, 1.8, 1, 0, 0, 2).t < 2, 'but one can shoot through it');
  break1(1);
  assert.ok(m.isOpen(w.c, 0) && m.isOpen(w.next, 2), 'now the maze has another way');
  assert.equal(m.path(w.c, w.next).length, 2, `it was ${far}`);
  // Straight ahead is still wall; along the hole one walks through.
  for (const [y, through] of [[w.y + 0.2, false], [w.y - 1.27, true]]) {
    Object.assign(p, {x: w.x - 1.4, y, z: 0, foot: 0, vx: 0, vy: 0});
    for (let k = 0; k < 90; ++k) g.update(1 / 30, {...STILL, forward: 1});
    assert.equal(p.x > w.x + 0.4, through, `${p.x - w.x}`);
  }
  // Machines go to the other side: their way leads through the hole. (Nobody is there whom they could see and shoot at on the way.)
  Object.assign(p, {x: -300, y: 0});
  for (const q of machines.slice(0, 3)) {
    Object.assign(q, {x: w.x - 2.1, y: w.y, z: 0, hunting: false, path: []});
    g.pathTo(q, w.x + 2.1, w.y);
    let k = 0;
    while (k < 300 && q.x < w.x + 1.5) { g.follow(q, 1 / 30, 3); ++k; }
    assert.ok(k < 150, `${q.x - w.x}, ${q.y - w.y} after ${k} steps`);
  }
});

test('the way of machines goes through the gap and not through what still stands', () => {
  const g = game(), w = mazeWall(g), b = g.breaches, f = b.faceOf(b.sideOf(w.c, 0));
  for (const column of [2]) for (const row of [0, 1]) b.harm(f, {level: 0, column, row}, 1e6, [w.x, w.y, 1], [-1, 0, 0]);
  const way = b.points([w.c, w.next]);
  assert.equal(way.length, 4);
  for (let k = 1; k < way.length; ++k) assert.ok(g.walls.sees(...way[k - 1], 0.9, ...way[k], 0.9), `part ${k}`);
});

test('the two rifles hit who stands behind one wall, weaker; other guns do not', () => {
  for (const weapon of [PISTOL, SMG, SHOTGUN, RIFLE, SNIPER]) {
    const g = game({level: 20}), w = mazeWall(g), q = g.machines[0], lost = () => 1e6 - q.health;
    alone(g);
    g.machines.push(q);
    let shots = 0;
    arm(g, weapon);
    q.health = 1e6;
    for (let k = 0; k < 40 && !lost() && shots < 3; ++k) {
      Object.assign(q, {x: w.x + 1.4, y: w.y + 0.55, z: 0, stunned: 99, health: 1e6, maxHealth: 1e6, hunting: false});
      Object.assign(g.player, {x: w.x - 2.2, y: w.y, vx: 0, vy: 0});
      g.events.length = 0;
      g.update(1 / 30, {...STILL, yaw: Math.atan2(0, 1), pitch: -0.06, aim: true, fire: k > 5 && k % 3 === 0});
      shots += events(g, 'shot').length;
    }
    assert.ok(shots > 0);
    if (BREACH.pierce[weapon]) assert.ok(lost() > 0 && lost() < WEAPONS[weapon].damage * (weapon === RIFLE ? 2 : 1), `${lost()}`); else assert.equal(lost(), 0, WEAPONS[weapon].name);
  }
});

test('a rocket opens the front of a house: one walks in where no door is, and everything is there again later', () => {
  const g = game({place: 'city'}), p = g.player, b = g.breaches, count = g.walls.list.length;
  alone(g);
  const h = C.cityPlan().houses.find(q => q.plan.style === 2 && q.plan.floors > 2), front = h.fronts.find(s => !s.glass.top && s.glass.side === 0), sign = front.glass.sign;
  let f = b.faceOf(front);
  const at = d => h.x + sign * (f.out + d);
  let hole = null;
  for (let column = 1; column < B.columnsOf(f.wide) - 1 && !hole; ++column) {
    const r = B.houseRect(f.wide, {column, row: 0}), y = h.y + (r.a0 + r.a1) / 200;
    if (!h.doors.some(d => Math.hypot(d.x / 100 - at(0), d.y / 100 - y) < 3) && g.walls.sees(at(2), y, 1, at(0.3), y, 1) && !g.walls.near(at(-1), y).some(o => o.kind && Math.abs((o.x0 + o.x1) / 2 - at(-1)) < 1.2 && Math.abs((o.y0 + o.y1) / 2 - y) < 1)) hole = {column, y};
  }
  assert.ok(hole);
  assert.ok(g.walls.ray(at(1), hole.y, 0.4, -sign, 0, 0, 1.6).t < 1.6, 'a wall below the window');
  g.blasts.burst(BAZOOKA, at(0.15), hole.y, 1.0);
  f = b.faces.get(f.key);
  assert.ok(f.holes.length >= 2 && events(g, 'crumble').length === f.holes.length, `${f.holes.length} pieces fell`);
  assert.ok(g.walls.ray(at(1), hole.y, 0.4, -sign, 0, 0, 1.6).t >= 1.6 - 1e-6, 'open');
  Object.assign(p, {x: at(1.2), y: hole.y, z: C.KERB, foot: C.KERB, vx: 0, vy: 0});
  for (let k = 0; k < 45 && (at(0) - p.x) * sign < 0.6; ++k) { alone(g); g.update(1 / 30, {...STILL, yaw: sign > 0 ? Math.PI : 0, forward: 1}); }
  assert.ok(g.indoors.home && g.indoors.home.n === h.n, 'the player is in the house');
  // Far away and some time later nobody sees how it becomes whole.
  Object.assign(p, {x: h.x + 200 * -Math.sign(h.x - C.CX || 1), y: h.y, z: 0, foot: 0});
  for (let k = 0; k < 30 * 14; ++k) { alone(g); p.x = h.x + 200 * -Math.sign(h.x - C.CX || 1); p.health = p.maxHealth; g.update(1 / 30, STILL); }
  assert.equal(b.faces.size, 0);
  assert.ok(g.walls.ray(at(1), hole.y, 0.4, -sign, 0, 0, 1.6).t < 1.6, 'whole again');
  assert.equal(g.walls.list.length, count, 'no box is lost or left over');
});

test('high up a hole shows a room that is there, and goes when the house does', () => {
  const g = game({place: 'city'}), p = g.player, b = g.breaches, h = C.cityPlan().houses.find(q => q.plan.floors > 5), level = 4, front = h.fronts.find(s => s.glass.top === (level >= House.lowFloors(h.plan.floors)) && s.glass.side === 0), part = House.partOf(h.plan, level);
  let f = b.faceOf(front);
  alone(g);
  Object.assign(p, {x: h.x + front.glass.sign * (part.sx / 200 + 12), y: h.y, z: 0, foot: 0});
  g.blasts.burst(BAZOOKA, h.x + front.glass.sign * (part.sx / 200 + 0.2), h.y, floorAt(level) + 1.2);
  f = b.faces.get(f.key);
  assert.ok(f && f.holes.length > 0 && f.holes.every(q => q.level >= ALWAYS), `${f.holes.length}`);
  assert.ok(b.peeked && b.peeked.house === h && g.indoors.shown(h.n, level), 'the floor is built');
  for (let k = 0; k < 30; ++k) { alone(g); g.update(1 / 30, STILL); }
  assert.ok(g.indoors.shown(h.n, level) && f.holes.length > 0, 'and stays while one looks at it');
  p.x += 90;
  for (let k = 0; k < 90; ++k) { alone(g); Object.assign(p, {vx: 0, vy: 0, health: p.maxHealth}); g.update(1 / 30, STILL); }
  assert.ok(!b.peeked && !f.holes.length, 'far away it is over');
});

test('time rewinds: the maze is whole, its ways are those of the plan; the corners and the posts always stay', () => {
  const g = game(), b = g.breaches, before = [...g.maze.open], boxes = g.walls.list.length, m = g.maze;
  alone(g);
  for (let c = 5; c < m.open.length; c += 9) g.blasts.burst(BAZOOKA, m.x(c) + 1.7, m.y(c), 1);
  assert.ok([...b.faces.values()].some(f => f.gaps.length) && m.open.some((v, k) => v !== before[k]));
  for (const x of g.walls.list) assert.ok(x.x1 > x.x0 && x.y1 > x.y0 && x.h > (x.low || 0), JSON.stringify(x));
  assert.ok(g.walls.ray(m.x(0) + 2.1, m.y(0) + 2.1 + 3, 1, 0, -1, 0, 6).t < 6, 'a post');
  b.mendMaze();
  assert.equal(b.faces.size, 0);
  assert.deepEqual([...m.open], before);
  assert.equal(g.walls.list.length, boxes);
});

test('a blast breaks only what it can reach: not the wall behind the wall', () => {
  const g = game(), m = g.maze, b = g.breaches, w = mazeWall(g, c => m.step(c, 0) >= 0 && !m.isOpen(m.step(c, 0), 0));
  alone(g);
  g.blasts.burst(GRENADE, w.x - 0.5, w.y, 0.4);
  assert.ok(b.faces.has(`m${w.c}:0`), 'this one');
  assert.ok(!b.faces.has(`m${w.next}:0`) || w.next < 0, 'not the next one');
});

test('cars stay out of holes in the maze, and shots of others wear a wall slowly', () => {
  const g = game(), w = mazeWall(g), b = g.breaches, f = b.faceOf(b.sideOf(w.c, 0));
  alone(g);
  const hit = g.walls.ray(w.x - 1.5, w.y, 1, 1, 0, 0, 3);
  g.wallHit(hit, [w.x - 1.5 + hit.t, w.y, 1], PISTOL, 7);
  assert.ok(f.hurt.get('0:1:0') === undefined || f.hurt.get('0:1:0') > 0.98);
  const own = b.faces.get(f.key);
  assert.ok(own && [...own.hurt.values()][0] > 0.98);
  for (const row of [0, 1]) b.harm(own, {level: 0, column: 1, row}, 1e6, [w.x, w.y, 1], [-1, 0, 0]);
  assert.ok(own.solids.some(q => q.kind === 'bar'), 'a bar high up that only cars mind');
  assert.ok(g.walls.sees(w.x - 1, w.y, 1, w.x + 1, w.y, 1));
});

test('in the explorer mode no wall breaks', () => {
  const g = game({explorer: true, place: 'city'});
  for (let k = 0; k < 120; ++k) g.update(1 / 30, {...STILL, fire: true, aim: true});
  assert.equal(g.breaches.faces.size, 0);
});
