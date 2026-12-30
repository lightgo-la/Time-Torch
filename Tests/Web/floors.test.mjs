// Every floor of every house can be reached: up the stairs to the last one and down again, with things, people and solid floors on the way.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as C from '../../site/play/city.mjs';
import * as House from '../../site/play/houses.mjs';
import {Game} from '../../site/play/game.mjs';
import {ALWAYS, floorAt, homeOf} from '../../site/play/indoors.mjs';
import {Person} from '../../site/play/traffic.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
const houses = C.cityPlan().houses, cm = v => v / 100;
const game = (options = {}) => { const g = new Game({vault: 1, seed: 5, explorer: false, ...options}); g.events.length = 0; return g; };

test('the city has houses with 2 to 42 floors, more than 1500 of them above the ground floors', () => {
  const floors = houses.map(h => h.plan.floors);
  assert.ok(Math.min(...floors) >= 2 && Math.max(...floors) >= 30 && Math.max(...floors) <= 42, `${Math.min(...floors)} to ${Math.max(...floors)}`);
  assert.ok(floors.reduce((a, b) => a + b - 1, 0) > 1500, `${floors.reduce((a, b) => a + b - 1, 0)}`);
});

// A third of the houses each: they are tested side by side with other files, and a failure names its part.
for (let part = 0; part < 3; ++part) test(`somebody walks from the street to the last floor and back, part ${part + 1}`, () => {
  const g = game();
  let longest = 0;
  for (const h of houses) if (h.n % 3 === part) {
    const last = h.plan.floors - 1, d = h.doors[0], street = [cm(d.outside[0]) + d.ox * 1.5, cm(d.outside[1]) + d.oy * 1.5], goal = homeOf(h).on(last).lie[0].map(cm);
    for (const [from, to, z0, z1] of [[street, goal, C.KERB, floorAt(last)], [goal, street, floorAt(last), C.KERB]]) {
      const o = {x: from[0], y: from[1], z: z0}, seen = new Set();
      let steps = 0;
      while (Math.hypot(to[0] - o.x, to[1] - o.y) >= 0.5 || Math.abs(o.z - z1) >= 0.5) {
        assert.ok(++steps < 2600, `house ${h.n} with ${last + 1} floors: stuck at ${[o.x, o.y, o.z].map(v => v.toFixed(2))} on the way to ${to} on floor ${z1 > 1 ? last : 0}`);
        const here = g.indoors.at(o.x, o.y), level = here ? g.indoors.level(here, o.z) : 0;
        g.indoors.build(here, level);
        if (here) seen.add(level);
        const [x, y] = g.indoors.way(o.x, o.y, ...to, o.z, z1), far = Math.hypot(x - o.x, y - o.y) || 1, step = Math.min(far, 0.24), was = o.z;
        g.walls.move(o, (x - o.x) / far * step, (y - o.y) / far * step, 0.34);
        g.indoors.stand(o, 1 / 15);
        assert.ok(Math.abs(o.z - was) < 0.25, 'nobody falls or is lifted');
      }
      assert.equal(seen.size, last + 1, 'over every floor');
      longest = Math.max(longest, steps / 15);
    }
  }
  assert.ok(longest > 40 && longest < 130, `${longest} s`);
});

test('every floor carries and is closed: floor, ceiling, walls and the last roof; the stairs are open', () => {
  const g = game();
  let floors = 0;
  for (const h of houses) for (let level = 0; level < h.plan.floors; ++level) {
    g.indoors.build(h, level);
    ++floors;
    const part = House.partOf(h.plan, level), z = floorAt(level), room = homeOf(h).on(level);
    for (const [a, b] of room.lie.map(p => p.map(cm))) {
      assert.equal(g.indoors.floor(a, b, z), z);
      const up = g.walls.ray(a, b, z + 1.5, 0, 0, 1, 9), down = g.walls.ray(a, b, z + 1.5, 0, 0, -1, 9);
      assert.ok(Math.abs(up.t - 1.66) < 0.01 && Math.abs(down.t - 1.5) < (level ? 0.01 : 0.2), `house ${h.n}, floor ${level}: ceiling ${up.t}, floor ${down.t}`);
    }
    // The walls have openings where windows are, and nowhere else.
    for (const [ox, oy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) for (const up of [2.2, 2.9]) {
      const open = House.paneAt(h.plan, level, oy ? 1 : 0, 0, up * 100) >= 0, at = d => [h.x + ox * (part.sx / 200 + d), h.y + oy * (part.sy / 200 + d), z + up];
      assert.equal(g.walls.sees(...at(0.05), ...at(-0.295)), open || (level === 0 && h.doors.some(q => q.ox === ox && q.oy === oy && Math.hypot(cm(q.x) - at(0)[0], cm(q.y) - at(0)[1]) < 0.85 && up < 2.45)), `house ${h.n}, floor ${level}, ${ox} ${oy} at ${up}`);
    }
    // Whoever stands on a place has room for the body.
    for (const [a, b] of room.lie.map(p => p.map(cm))) { const o = {x: a, y: b, z}; g.walls.move(o, 0, 0, 0.34); assert.ok(Math.hypot(o.x - a, o.y - b) < 1e-9, `house ${h.n}, floor ${level}: something stands on a place`); }
    if (level + 1 < h.plan.floors) {
      const s = House.stairs(h.plan, level), foot = House.foot(s).map(cm), top = House.top(s).map(cm);
      assert.ok(g.walls.sees(...top, z + 3.4 + 1.6, ...foot, z + 1.5), `house ${h.n}, floor ${level}: up the stairs`);
      assert.ok(Math.abs(g.indoors.floor(cm(s.x), cm(s.y), z + 1.6) - z - 1.7) < 1e-9, 'half way up');
      assert.ok(part.sx >= h.plan.sx * House.NARROW - 1e-6);
    }
  }
  assert.ok(floors > 1700, `${floors}`);
  g.indoors.build(null, 0);
  assert.equal(g.indoors.built, null);
});

test('the solid floors come and go with the player and leave nothing behind', () => {
  const g = game(), p = g.player, count = () => g.walls.grid.reduce((n, l) => n + l.length, 0), before = count(), h = houses.find(q => q.plan.floors > 25), low = houses.find(q => q.plan.floors === 2);
  g.streets.walkers.length = 0;
  const go = (q, level) => { const [a, b] = homeOf(q).on(level).lie[0].map(cm); Object.assign(p, {x: a, y: b, z: floorAt(level), foot: floorAt(level)}); g.indoors.update(1); };
  go(h, 0);
  assert.deepEqual([g.indoors.built.from, g.indoors.built.to], [ALWAYS, 2]);
  go(h, 12);
  assert.deepEqual([g.indoors.built.from, g.indoors.built.to], [10, 14]);
  const twelve = count();
  go(h, h.plan.floors - 1);
  assert.equal(g.indoors.built.to, h.plan.floors, 'the roof as well');
  go(h, h.plan.floors);
  assert.deepEqual([g.indoors.built.from, g.indoors.built.to], [h.plan.floors - 2, h.plan.floors]);
  go(h, 12);
  assert.equal(count(), twelve);
  if (low) { go(low, 1); assert.equal(g.indoors.built, null); }
  Object.assign(p, {x: C.nodeX(0), y: C.nodeY(0), z: 0, foot: 0});
  g.indoors.update(1);
  assert.equal(count(), before);
});

test('things and people are on the floors around the player; what was taken stays away', () => {
  const g = game(), p = g.player, h = houses.find(q => q.plan.floors > 25), s = g.indoors.state[h.n], last = h.plan.floors - 1;
  g.streets.walkers.length = 0;
  const go = level => { const [a, b] = homeOf(h).on(level).lie[1].map(cm); Object.assign(p, {x: a, y: b, z: floorAt(level), foot: floorAt(level)}); for (let k = 0; k < 8; ++k) { g.indoors.update(0.5); g.folk.fill(); } };
  const lying = () => [...new Set(s.things.map((t, k) => t && !t.gone ? House.levelOfSpot(k) : -1))].filter(k => k > 1);
  let people = 0, things = 0;
  for (const level of [4, 9, 14, 20, last]) {
    go(level);
    assert.ok(lying().every(k => Math.abs(k - level) <= 2), `things on ${lying()} around ${level}`);
    const guests = g.traffic.people.filter(o => o.folk && o.house === h && o.level > 1);
    assert.ok(guests.every(o => Math.abs(o.level - level) <= 2 && Math.abs(o.z - floorAt(o.level)) < 0.01), 'guests stand on their floor');
    people += guests.length; things += lying().length;
  }
  assert.ok(people >= 5 && things >= 5, `${people} people, ${things} floors with things`);
  // On the last floor every place has something.
  const first = House.firstSpot(last), t = s.things[first];
  assert.ok(t && s.things[first + 1], 'the last floor pays');
  t.gone = true;
  go(4);
  assert.ok(!s.things[first + 1], 'cleared while nobody is there');
  go(last);
  assert.ok(!s.things[first] && s.things[first + 1], 'the taken one stays away, the other lies there again');
});

test('the player climbs a tower, the camera stays in the room, and an officer comes after them', () => {
  const g = game(), p = g.player, h = houses.filter(q => q.plan.floors > 18).reduce((a, b) => a.plan.floors < b.plan.floors ? a : b), low = House.lowFloors(h.plan.floors), d = h.doors[0], goal = homeOf(h).on(low + 1).lie[0].map(cm), z = floorAt(low + 1);
  const [a, b] = homeOf(h).on(low - 2).lie[0].map(cm);
  Object.assign(p, {x: a, y: b, z: floorAt(low - 2), foot: floorAt(low - 2)});
  let there = false;
  for (let n = 0; n < 30 * 40 && !there; ++n) {
    const [x, y] = g.indoors.way(p.x, p.y, ...goal, p.z, z);
    p.health = p.maxHealth = 1e6;
    g.update(1 / 30, {...STILL, forward: 1, yaw: Math.atan2(y - p.y, x - p.x)});
    assert.ok(Math.abs(p.z - g.indoors.floor(p.x, p.y, p.foot)) < 0.2, `feet at ${p.z}`);
    const eye = [g.cam.x * 100, g.cam.y * 100];
    assert.ok(House.contains(House.partOf(h.plan, g.indoors.level(h, p.z)), eye) || House.contains(h.plan, eye) && Math.abs(p.z - floorAt(low)) < 2, `the camera left the house at ${eye}`);
    there = Math.hypot(goal[0] - p.x, goal[1] - p.y) < 0.4 && Math.abs(p.z - z) < 0.2;
  }
  assert.ok(there, 'over the step of the tower');
  const cop = new Person(...homeOf(h).on(low - 1).lie[1].map(cm), true);
  Object.assign(cop, {engaged: true, block: C.blockOf(h.x, h.y), z: floorAt(low - 1)});
  g.traffic.people = [cop];
  let least = 99;
  for (let n = 0; n < 30 * 40 && least > 1.4; ++n) { g.traffic.level = 1; g.time += 1 / 30; g.traffic.chase(cop, 1 / 30); g.indoors.stand(cop, 1 / 30); if (Math.abs(cop.z - p.z) < 0.5) least = Math.min(least, Math.hypot(cop.x - p.x, cop.y - p.y)); }
  assert.ok(least <= 1.4, `an officer, ${least} m away`);
  assert.ok(d);
});
