// Shots through windows in both directions, grenades and the bazooka.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as C from '../../site/play/city.mjs';
import * as House from '../../site/play/houses.mjs';
import {BAZOOKA, GRENADE, damageAt, isBlast, launch, step} from '../../site/play/blast.mjs';
import {BLAST, GUNS, MAZE_SUPPLIES, WEAPONS} from '../../site/play/data.mjs';
import {Game} from '../../site/play/game.mjs';
import {ALWAYS, floorAt, homeOf} from '../../site/play/indoors.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, cm = v => v / 100, houses = C.cityPlan().houses, SIDES = [[1, 0], [-1, 0], [0, 1], [0, -1]];
const game = (options = {}) => { const g = new Game({vault: 1, seed: 5, explorer: false, ...options}); g.events.length = 0; return g; };
const events = (g, type) => g.events.filter(e => e.type === type);
/** A window of a house and a place on both sides of it, or null when something stands there. */
function windowOf(g, h, level, need = 3) {
  const part = House.partOf(h.plan, level);
  for (const [ox, oy] of SIDES) {
    const side = oy ? 1 : 0, glass = House.glassOf(h.plan, level, side);
    for (let k = 0; k < glass.bays; ++k) {
      const along = (k + 0.5) * glass.bay - glass.wide / 2, up = Math.min(150, (glass.z0 + glass.z1) / 2);
      if (House.paneAt(h.plan, level, side, along + 20, up) !== k) continue;
      const at = d => [h.x + (side ? cm(along + 20) : ox * (part.sx / 200 + d)), h.y + (side ? oy * (part.sy / 200 + d) : cm(along + 20))], z = floorAt(level) + cm(up), outside = at(need), inside = at(-1.6), panes = [];
      g.walls.ray(...outside, z, -ox, -oy, 0, need + 1.6, true, panes);
      if (panes.length === 1 && g.walls.sees(...outside, z, ...inside, z) && !g.indoors.at(...outside)) return {side, sign: ox + oy, pane: k, z, outside, inside, way: [-ox, -oy, 0], wall: at(0)};
    }
  }
  return null;
}
/** The player looks from a place at another one. */
function look(g, from, to) {
  const p = g.player, input = {...STILL, yaw: Math.atan2(to[1] - from[1], to[0] - from[0]), pitch: Math.atan2(to[2] - from[2], Math.hypot(to[0] - from[0], to[1] - from[1]))};
  Object.assign(p, {x: from[0], y: from[1], z: from[2] - 1.4, foot: from[2] - 1.4, vx: 0, vy: 0});
  return input;
}
const arm = (g, weapon, amount = 9) => { const p = g.player; p.owned[weapon] = true; p.weapon = weapon; Object.assign(p.ammo[weapon], {mag: WEAPONS[weapon].mag, reserve: amount}); p.nextShot = 0; p.reloadEnd = 0; };

test('nearly every house can be seen and shot into through a window of its first two floors, and out of it', () => {
  const g = game();
  let open = 0;
  for (const h of houses) for (let level = 0; level < ALWAYS; ++level) {
    const w = windowOf(g, h, level, 1);
    if (!w) continue;
    ++open;
    const panes = [], out = [], back = w.way.map(v => -v);
    const into = g.walls.ray(...w.outside, w.z, ...w.way, 2.5, true, panes);
    assert.ok(into.t >= 2.5 - 1e-6 && panes.length === 1 && panes[0].pane === w.pane && panes[0].n === h.n && panes[0].level === level, `house ${h.n}, floor ${level}`);
    assert.ok(g.walls.ray(...w.inside, w.z, ...back, 2.5, true, out).t >= 2.5 - 1e-6 && out.length === 1, 'and out');
    assert.ok(g.walls.ray(...w.inside, w.z, ...back, 2.5, false).t < 1.7, 'the camera stays in the house');
    assert.ok(g.walls.ray(...w.outside, w.z, ...w.way, 2.5, false).t < 1.1, 'or outside of it');
  }
  assert.ok(open > houses.length * 2 * 0.93, `${open} of ${houses.length * 2}`);
});

test('between the windows and on floors that nobody has built a wall is a wall', () => {
  const g = game();
  let walls = 0;
  for (const h of houses) for (const [ox, oy] of SIDES) for (const level of [0, 1, 2]) {
    if (level >= h.plan.floors) continue;
    const side = oy ? 1 : 0, part = House.partOf(h.plan, level), z = floorAt(level) + 1.6;
    for (let k = 0; k < 24; ++k) {
      const along = (k / 23 - 0.5) * ((side ? part.sx : part.sy) - 80), x = h.x + (side ? cm(along) : ox * (part.sx / 200 + 0.05)), y = h.y + (side ? oy * (part.sy / 200 + 0.05) : cm(along));
      if (level === 0 && h.doors.some(d => Math.hypot(cm(d.x) - x, cm(d.y) - y) < 1.4)) continue;
      const through = g.walls.ray(x, y, z, -ox, -oy, 0, 0.345).t >= 0.345, pane = House.paneAt(h.plan, level, side, along, 160);
      assert.equal(through, level < ALWAYS && pane >= 0, `house ${h.n}, floor ${level}, ${along.toFixed(0)} cm from the middle`);
      if (!through) ++walls;
    }
  }
  assert.ok(walls > 3000, `${walls}`);
});

test('the player shoots a machine behind a window, from the street and from the room; the glass breaks once', () => {
  for (const inwards of [true, false]) {
    const g = game({place: 'city', lesson: 99}), p = g.player, h = houses.find(q => windowOf(g, q, 0)), w = windowOf(g, h, 0), [from, to] = inwards ? [w.outside, w.inside] : [w.inside, w.outside], m = g.everyMachine[0];
    arm(g, 3, 200);
    g.walls.trees.length = 0;
    m.health = m.maxHealth = 1e6;
    let shots = 0;
    for (let k = 0; k < 90; ++k) {
      Object.assign(m, {x: to[0], y: to[1], z: C.KERB, hunting: false, stunned: 9});
      p.health = p.maxHealth;
      const input = look(g, [...from, C.KERB + 1.4], [...to, C.KERB + 1.1]);
      g.update(1 / 30, {...input, fire: true, aim: true});
      shots += events(g, 'shot').filter(e => e.own).length;
      if (k < 89) g.events = g.events.filter(e => e.type === 'glass');
    }
    assert.ok(shots > 8, `${shots} shots`);
    assert.ok(m.health < 1e6 - 100, `${inwards ? 'into' : 'out of'} the house: ${1e6 - m.health} damage`);
    const broken = events(g, 'glass');
    assert.ok(broken.length === g.broken.size && broken.length >= 1 && broken.length <= 2, `${broken.length} windows`);
  }
});

test('machines see and shoot through windows as well', () => {
  const g = game({place: 'city', lesson: 99}), p = g.player, h = houses.find(q => windowOf(g, q, 0)), w = windowOf(g, h, 0), m = g.everyMachine.find(q => q.spec.range > 10) || g.everyMachine[0];
  let hurt = 0, glass = 0;
  for (let k = 0; k < 600 && !(hurt && glass); ++k) {
    Object.assign(p, {x: w.inside[0], y: w.inside[1], z: C.KERB, foot: C.KERB, health: p.maxHealth});
    Object.assign(m, {x: w.outside[0], y: w.outside[1], z: C.KERB});
    if (!m.hunting) g.alert(m, p.x, p.y, false);
    g.update(1 / 30, STILL);
    if (p.health < p.maxHealth) ++hurt;
    glass += events(g, 'glass').length;
    g.events.length = 0;
  }
  assert.ok(g.walls.sees(m.x, m.y, 1.5, p.x, p.y, 1.4), 'a free view');
  assert.ok(hurt > 0 && glass > 0, `hurt ${hurt}, glass ${glass}`);
});

test('grenades and rockets hurt less with the distance and nothing beyond it', () => {
  for (const w of [GRENADE, BAZOOKA]) {
    const k = BLAST.kinds[w];
    assert.ok(isBlast(w) && damageAt(w, 0) === WEAPONS[w].damage && damageAt(w, k.radius) === 0);
    for (let d = 0, last = 1e9; d < k.radius; d += 0.1) { const now = damageAt(w, d); assert.ok(now <= last && now > 0); last = now; }
  }
  assert.ok(!isBlast(3) && !isBlast(6) && !isBlast(7) && GUNS === 7);
  assert.deepEqual([...new Set(MAZE_SUPPLIES.filter(s => s.kind === 'ammo').map(s => s.weapon))].sort(), [1, 2, 3, 4, 5, 6], 'the maze has all of them');
});

test('a grenade flies in an arc, rolls and bursts after its time; a rocket flies straight and bursts where it hits', () => {
  const f = launch(GRENADE, [0, 0, 1.4], [1, 0, 0]);
  let top = 0;
  while (f.z > 0 && f.age < 5) { [f.x, f.y, f.z] = step(f, 1 / 60); top = Math.max(top, f.z); }
  assert.ok(f.x > 9 && f.x < 22 && top > 1.6 && Math.abs(f.y) < 1e-9, `${f.x} m far, ${top} m high`);
  for (const weapon of [GRENADE, BAZOOKA]) {
    const g = game({place: 'city', lesson: 99}), p = g.player, from = [C.nodeX(C.node(4, 4)) + 2, C.nodeY(C.node(4, 4)) + 7 - 7, 1.4 + 0];
    g.traffic.people.length = g.traffic.cars.length = g.streets.walkers.length = 0;
    arm(g, weapon, 3);
    let burst = null, at = 0;
    for (let k = 0; k < 160 && !burst; ++k) {
      g.traffic.people.length = g.traffic.cars.length = 0;
      const input = k < 2 ? look(g, from, [from[0] + 60, from[1], 1.0]) : {...STILL, yaw: p.yaw, pitch: p.pitch};
      g.update(1 / 40, {...input, aim: true, fire: k === 1});
      if (k === 1) assert.ok(p.ammo[weapon].mag === 0 && g.blasts.flying.length === 1 && events(g, 'tracer').length === 0);
      burst = events(g, 'blast')[0];
      at = k / 40;
    }
    assert.ok(burst && burst.weapon === weapon && g.blasts.flying.length === 0, 'it bursts');
    if (weapon === GRENADE) assert.ok(Math.abs(at - BLAST.kinds[4].fuse) < 0.12 && events(g, 'knock').length > 0 && burst.z < 0.4, `after ${at} s, ${burst.z} m high`);
    else assert.ok(at < 2.5, `${at}`);
    assert.ok(Math.hypot(burst.x - from[0], burst.y - from[1]) > 8, 'far enough away');
  }
});

test('a blast hurts everybody around, less far away; walls protect, windows do not', () => {
  const g = game({place: 'city', lesson: 99}), p = g.player, h = houses.find(q => windowOf(g, q, 0, 1.2)), w = windowOf(g, h, 0, 1.2), all = g.everyMachine.slice(0, 3);
  const put = (m, [x, y], z = C.KERB) => Object.assign(m, {x, y, z, health: 1e5, maxHealth: 1e5});
  Object.assign(p, {x: -60, y: 5000});
  const lost = m => 1e5 - m.health, back = w.way.map(v => -v);
  put(all[0], w.inside);
  g.blasts.burst(GRENADE, ...w.outside, 1.2);
  assert.ok(lost(all[0]) > 20, `through the window: ${lost(all[0])}`);
  // At the same distance behind the wall between two windows.
  const glass = House.glassOf(h.plan, 0, w.side), aside = cm(glass.bay / 2 - 20), wall = p2 => w.side ? [p2[0] + aside, p2[1]] : [p2[0], p2[1] + aside];
  if (glass.bays > 1 && !g.walls.sees(...wall(w.outside), 1.45, ...wall(w.inside), 1.5)) {
    put(all[0], wall(w.inside));
    const near = wall(w.wall).map((v, k) => v + back[k] * 0.12);
    g.blasts.burst(GRENADE, ...near, 1.2);
    assert.equal(lost(all[0]), 0, 'the wall protects');
  }
  const road = [C.nodeX(C.node(3, 3)), C.nodeY(C.node(3, 3))];
  put(all[0], [road[0] + 1, road[1]]); put(all[1], [road[0] + 4.5, road[1]]); put(all[2], [road[0] + 9, road[1]]);
  g.blasts.burst(BAZOOKA, ...road, 0.4);
  assert.ok(lost(all[0]) > lost(all[1]) && lost(all[1]) > 0 && lost(all[2]) === 0, all.map(lost).join(' '));
});

test('the own grenade hurts less than half, breaks no rule of the car and is over with the vault', () => {
  const g = game({place: 'city', lesson: 99}), p = g.player;
  p.health = p.maxHealth;
  g.blasts.burst(GRENADE, p.x + 0.5, p.y, 0.3);
  const lost = p.maxHealth - p.health;
  assert.ok(lost > 0 && lost <= WEAPONS[GRENADE].damage * BLAST.own + 1e-6, `${lost}`);
  g.blasts.fire(GRENADE, [p.x, p.y, 1.4], [1, 0, 0]);
  g.blasts.clear();
  assert.equal(g.blasts.flying.length, 0);
});

test('the way in the picture is the way the grenade takes', () => {
  const g = game({place: 'city', lesson: 99}), p = g.player, from = [C.nodeX(C.node(4, 4)) + 2, C.nodeY(C.node(4, 4)), 1.4];
  g.everyMachine.forEach(m => Object.assign(m, {x: -400, y: 200}));
  arm(g, GRENADE, 3);
  const input = {...look(g, from, [from[0] + 20, from[1], 1.6]), aim: true};
  for (let k = 0; k < 3; ++k) { g.traffic.people.length = g.traffic.cars.length = 0; g.update(1 / 60, input); }
  const way = g.throwWay();
  assert.ok(way && way.length > 10);
  g.update(1 / 60, {...input, fire: true});
  assert.equal(g.throwWay(), null, 'only with a grenade in the hand');
  let worst = 0;
  for (let k = 0; k < 70; ++k) {
    g.traffic.people.length = g.traffic.cars.length = 0;
    g.update(1 / 60, input);
    const f = g.blasts.flying[0];
    if (f) worst = Math.max(worst, Math.min(...way.map(([x, y, z]) => Math.hypot(x - f.x, y - f.y, z - f.z))));
  }
  assert.ok(worst < 0.75, `${worst} m beside it`);
  assert.ok(events(g, 'knock').length < 14, 'nobody hears the picture');
});

test('found grenades and rockets are carried, shown and used up; then another weapon comes into the hand', () => {
  const g = game({place: 'city', lesson: 99}), p = g.player;
  for (const [weapon, amount] of [[GRENADE, 2], [BAZOOKA, 1]]) {
    g.things.push({kind: 'ammo', weapon, amount, x: p.x, y: p.y, z: p.z});
    g.update(1 / 30, STILL);
    assert.ok(p.owned[weapon] && p.ammo[weapon].mag + p.ammo[weapon].reserve === amount, `${WEAPONS[weapon].name}: ${JSON.stringify(p.ammo[weapon])}`);
  }
  assert.ok(events(g, 'message').some(e => /NEW WEAPON: BAZOOKA {2}\[6\]/.test(e.text)));
  Object.assign(p.ammo[0], {mag: 12});
  g.update(1 / 30, {...STILL, weapon: GRENADE});
  assert.equal(p.weapon, GRENADE);
  let thrown = 0;
  for (let k = 0; k < 300; ++k) { p.health = p.maxHealth; g.events.length = 0; g.update(1 / 30, {...STILL, pitch: 0.5, fire: k % 4 === 0}); thrown += events(g, 'shot').filter(e => e.weapon === GRENADE).length; if (p.weapon !== GRENADE) break; }
  assert.ok(thrown === 2 && p.weapon !== GRENADE, `${thrown} thrown, then ${WEAPONS[p.weapon].name}`);
});

test('what lies in the houses, falls from zombies and is dropped over the city has them too', () => {
  const found = {}, of = w => { found[w] = (found[w] || 0) + 1; };
  for (const h of houses) for (let level = 0; level < h.plan.floors; ++level) homeOf(h).on(level).lie.forEach((_, k) => { for (let round = 0; round < 2; ++round) { const l = House.lootAt(h.plan, House.firstSpot(level) + k, round, true, false, 5); if (l && l.what === 'ammo') of(l.gun); } });
  assert.ok(found[GRENADE] > 20 && found[BAZOOKA] > 5 && found[BAZOOKA] < found[1], JSON.stringify(found));
});
