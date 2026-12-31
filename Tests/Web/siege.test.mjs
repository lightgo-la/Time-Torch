// Shots from a roof or out of a window: the others find out from where, shoot back, take cover or go in and up the stairs, better on every level.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game, LESSONS} from '../../site/play/game.mjs';
import * as House from '../../site/play/houses.mjs';
import * as C from '../../site/play/city.mjs';
import {floorAt, homeOf} from '../../site/play/indoors.mjs';
import {MIND, floorFor, goesIn, mindFor, nextFloor} from '../../site/play/mind.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, cm = v => v / 100, DT = 1 / 30;
const game = more => { const g = new Game({level: 5, seed: 4, vault: 1, place: 'city', lesson: LESSONS.length, ...more}); g.traffic.cars.length = g.traffic.people.length = 0; g.traffic.update = () => {}; return g; };
const place = (g, x, y, z) => { Object.assign(g.player, {x, y, z, foot: z, vx: 0, vy: 0, rise: 0, falls: false, leap: null, lean: 0}); g.indoors.update(1); };
const houses = C.cityPlan().houses, plain = houses.filter(h => !h.plan.hospital && !h.plan.station && h.plan.floors > 3 && h.plan.floors < 9);
const run = (g, seconds, until = () => false, input = STILL) => { let t = 0; for (; t < seconds && !until(); t += DT) { g.player.health = g.player.maxHealth; g.update(DT, input); } return t; };
/** The same numbers in every run, so that the test never fails by bad luck. */
const dice = seed => () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
const fixed = (seed, make) => { const was = Math.random; Math.random = dice(seed); try { return make(); } finally { Math.random = was; } };
/** Machines of a robbery in the street in front of a house, and the player on one of its floors. */
function robbery(h, level, floor, types, seed = 3) {
  const g = game({level, seed}), d = h.doors[0], [x, y] = homeOf(h).on(floor).lie[0].map(cm), out = [cm(d.outside[0]), cm(d.outside[1])];
  place(g, x, y, floorAt(floor));
  g.heist.crew = types.map((type, k) => {
    const at = [out[0] + d.ox * (9 + 2 * k) + d.oy * 3, out[1] + d.oy * (9 + 2 * k) + d.ox * 3], m = g.heist.makeMachine(...at, k, type);
    return Object.assign(m, {street: true, stand: at, z: C.groundAt(...at), yaw: 0});
  });
  Object.assign(g.heist, {fire: true, spot: {x: out[0], y: out[1], ax: 1, ay: 0}, solo: () => {}});
  g.heist.quest.now = 'active';
  g.heist.quest.left = 1e9;
  return g;
}

test('the rules: sooner, on the right floor, further, and more of them on every level', () => {
  for (const zombie of [false, true]) for (let l = 1; l < 25; ++l) {
    const a = mindFor(l - 1, zombie), b = mindFor(l, zombie);
    assert.ok(b.trace <= a.trace && b.astray <= a.astray && b.reach >= a.reach && b.storm >= a.storm && b.many >= a.many && b.pin >= a.pin, `level ${l}`);
  }
  const m = mindFor(0, false);
  assert.equal(floorFor(m, 3, 6, 0.99, 0), 3);
  assert.equal(floorFor(m, 3, 6, 0, 0.2), 2);
  assert.equal(floorFor(m, 3, 6, 0, 0.9), 4);
  assert.equal(floorFor(m, 0, 6, 0, 0.1), 1);
  assert.equal(floorFor(m, 6, 6, 0, 0.9), 5);
  // Nobody there: the floor above, and the better ones look at the one below as well.
  const low = mindFor(5, true), high = mindFor(24, false);
  assert.deepEqual([0, 1].map(k => nextFloor(low, 5, 6, k)), [6, -1]);
  assert.deepEqual([0, 1, 2].map(k => nextFloor(high, 5, 6, k)), [6, 4, -1]);
  assert.deepEqual([0, 1].map(k => nextFloor(high, 6, 6, k)), [5, -1]);
  assert.equal(nextFloor(high, 0, 0, 0), -1);
  assert.ok(goesIn(m, 5, true) && [...Array(20).keys()].filter(n => goesIn(m, n, false)).length < [...Array(20).keys()].filter(n => goesIn(mindFor(24, false), n, false)).length);
});

test('stairs have handrails: nobody walks off them or into the opening, but a jump leads across', () => {
  let off = 0;
  for (const h of plain.slice(0, 6)) {
    const s = House.stairs(h.plan, 0), rails = House.rails(s);
    assert.equal(rails.filter(b => b.z0 === House.STOREY && b.z1 === House.STOREY + House.RAIL_HIGH).length, 3, 'a railing on three sides of the opening in the floor above');
    const g = game(), p = g.player, on = [cm(s.x), cm(s.y)], along = House.foot(s).map((v, k) => cm(v) - on[k]), far = Math.hypot(...along), a = along.map(v => v / far);
    const walk = (from, z, way, until, more) => { place(g, ...from, z); run(g, 2, until, {...STILL, forward: 1, yaw: Math.atan2(way[1], way[0]), ...more}); };
    // Upstairs, from the end above the lowest step: the railing holds whoever walks, and lets through whoever jumps.
    const edge = [on[0] + a[0] * (cm(House.HALF_LONG) + 0.9), on[1] + a[1] * (cm(House.HALF_LONG) + 0.9)], down = () => p.z < floorAt(1) - 0.8;
    walk(edge, floorAt(1), a.map(v => -v), down);
    assert.ok(Math.abs(p.z - floorAt(1)) < 0.05, `house ${h.n}: the railing holds, now at ${p.z.toFixed(2)}`);
    walk(edge, floorAt(1), a.map(v => -v), down, {brake: true}); // at a run the jump leads across the whole opening
    assert.ok(down() && g.indoors.at(p.x, p.y) === h, `house ${h.n}: over the railing, now at ${p.z.toFixed(2)}`);
    // The handrail beside the flight, on the side that is not at the wall.
    const side = [-a[1], a[0]], low = on.map((v, k) => v + a[k] * 1.1), room = homeOf(h).on(0), open = [-1, 1].find(k => room.free(low.map((v, i) => (v + side[i] * k * 1.4) * 100)));
    if (!open) continue;
    ++off;
    const high = g.indoors.floor(...low, floorAt(0) + 1);
    walk(low, high, side.map(v => v * open), () => false);
    assert.ok(Math.abs(p.z - high) < 0.3 && Math.abs((p.x - on[0]) * side[0] + (p.y - on[1]) * side[1]) < 0.75, `house ${h.n}: the handrail holds, now at ${p.z.toFixed(2)}`);
  }
  assert.ok(off > 2, `${off} flights with a free side`);
});

test('hit out of a window or from a roof they need a moment, then they know the house, and more often the right floor', () => {
  const rows = [];
  for (const level of [0, 12, 24]) {
    let right = 0, waits = 0, n = 0;
    for (const [k, h] of plain.slice(0, 12).entries()) for (const floor of [2, h.plan.floors]) fixed(k * 7 + floor + level, () => {
      const g = robbery(h, level, floor, [0]), [m] = g.heist.crew, t0 = g.time;
      g.sighted = () => false;
      g.hurtMachine(m, 1);
      assert.ok(m.mark && m.mark.h === h && !m.mark.decided, 'it does not know at once');
      run(g, 6, () => m.mark && m.mark.decided);
      assert.ok(m.mark && m.mark.decided, 'but after a while');
      ++n;
      waits += g.time - t0;
      right += m.mark.level === floor;
      assert.ok(Math.abs(m.mark.level - floor) <= 1);
    });
    rows.push({level, seconds: +(waits / n).toFixed(2), right: +(right / n).toFixed(2)});
  }
  console.log('  ', JSON.stringify(rows));
  assert.ok(rows[0].seconds > 2 * rows[2].seconds && rows[2].seconds > 0.3 && rows[2].right > 0.85 && rows[0].right < rows[2].right, JSON.stringify(rows));
});

test('they come into the house, up to the player, and fight there', () => {
  const rows = [];
  for (const level of [0, 12, 24]) {
    let up = 0, hits = 0, n = 0;
    for (const [k, h] of plain.slice(0, 5).entries()) for (const floor of [1, 3, h.plan.floors]) fixed(k * 11 + floor + level, () => {
      const g = robbery(h, level, floor, [3, 0, 2, 1]), crew = g.heist.crew, mine = floorAt(floor);
      let hurt = 0, there = false;
      g.hurtPlayer = v => { hurt += v; };
      for (const m of crew) g.hurtMachine(m, 1);
      run(g, 30 + 10 * floor, () => { there ||= crew.some(m => g.indoors.at(m.x, m.y) === h && Math.abs(m.z - mine) < 1); return there && hurt > 0; });
      ++n;
      up += there;
      hits += hurt > 0;
    });
    rows.push({level, up: +(up / n).toFixed(2), hits: +(hits / n).toFixed(2)});
  }
  console.log('  ', JSON.stringify(rows));
  assert.ok(rows.every(r => r.up > 0.7 && r.hits > 0.6), JSON.stringify(rows));
});

test('who does not go in fires at the window or gets out of sight, from Normal on', () => {
  let pins = 0, ducks = 0, easy = 0;
  for (const level of [2, 14]) for (const [k, h] of plain.slice(0, 10).entries()) fixed(k + level, () => {
    const g = robbery(h, level, 2, [0, 0, 2, 2]), crew = g.heist.crew, visible = g.sighted;
    // The player steps back from the window: nobody sees them.
    g.sighted = () => false;
    let shots = 0, hid = 0;
    const attack = g.attack;
    g.attack = function (m, d, t, at) { if (at) ++shots; return attack.call(this, m, d, t, at); };
    for (const m of crew) g.hurtMachine(m, 1);
    run(g, 14, () => { hid += crew.some(m => m.ducks); return false; });
    g.sighted = visible;
    if (level === 2) easy += shots + hid; else { pins += shots > 0; ducks += hid > 0; }
  });
  assert.equal(easy, 0, 'beginners meet simple ones');
  assert.ok(ducks >= 8, `${ducks} of 10 crews took cover, ${pins} fired at the window`);
});

test('GATE: the guards answer somebody who shoots from a roof, go after them, and come back', () => {
  const near = houses.filter(h => Math.hypot(h.x + 1.6, h.y) < 75).sort((a, b) => Math.hypot(a.x, a.y) - Math.hypot(b.x, b.y)).slice(0, 4);
  let went = 0, back = 0, n = 0;
  for (const [k, h] of near.entries()) for (const level of [3, 13, 23]) fixed(k * 5 + level, () => {
    const g = game({level, seed: 6 + k, place: 'city'}), top = h.plan.floors, [x, y] = homeOf(h).on(top).lie[0].map(cm);
    place(g, x, y, floorAt(top));
    g.begin && g.begin();
    const guards = g.machines.filter(m => m.post);
    assert.ok(guards.length, 'somebody stands in front of the gate');
    g.hurtPlayer = () => {};
    for (const m of guards) { m.health = m.maxHealth = 1e4; g.hurtMachine(m, 1); }
    let out = false;
    run(g, 25, () => { out ||= g.machines.some(m => m.x < -20); return out; });
    ++n;
    went += out;
    if (!out) return;
    // The player is gone: after a while they are back.
    place(g, -400, -200, 0);
    run(g, 150, () => g.machines.every(m => m.dead || m.x > -3));
    back += g.machines.every(m => m.dead || m.x > -3);
  });
  console.log(`   ${went} of ${n} times somebody left the gate, ${back} times all came back`);
  assert.ok(went > n / 3 && back === went, `${went} ${back} ${n}`);
});

test('ZOMBIES come up to the roof after shots', () => {
  const rows = [0, 20].map(level => {
    let sum = 0, n = 0;
    for (const [k, h] of plain.slice(0, 6).entries()) fixed(k + level, () => {
      const g = game({zombies: true, level, seed: 4}), top = h.plan.floors, [x, y] = homeOf(h).on(top).lie[0].map(cm), d = h.doors[0];
      g.streets.fill = () => {};
      place(g, x, y, floorAt(top));
      const at = [cm(d.outside[0]) + d.ox * 10, cm(d.outside[1]) + d.oy * 10], m = g.streets.makeZombie(...at, 1, 0, {accuracy: 1, reaction: 1, damage: 1, size: 1, health: 1, speed: 1, cadence: 1, sight: 1, radio: 0, shooters: 3, tactics: 0});
      Object.assign(m, {street: true, wild: true, z: C.groundAt(...at), base: at, goal: at});
      g.streets.walkers = [m];
      g.hurtMachine(m, 1);
      const t = run(g, 150, () => { if (g.time % 6 < DT) g.streets.call(p(g).x, p(g).y, 100); return m.shotAt > 0; });
      assert.ok(m.shotAt > 0, `house ${h.n} with ${top} floors: it is at ${m.x.toFixed(1)} ${m.y.toFixed(1)} ${m.z.toFixed(1)} after ${t.toFixed(0)} s`);
      sum += t;
      ++n;
    });
    return sum / n;
  });
  console.log('   seconds to the roof:', rows.map(v => v.toFixed(1)).join(' '));
});
const p = g => g.player;

test('BATTLE ROYALE: rivals who are shot at from a roof come up or shoot back, and nobody stays outside the ring for it', () => {
  let up = 0, answers = 0, n = 0;
  for (const [k, level] of [4, 12, 22].entries()) for (const h of plain.slice(4, 8)) fixed(k * 3 + h.n, () => {
    const g = game({rivals: 100, level, seed: 9 + k}), M = g.royale.match, top = h.plan.floors, [x, y] = homeOf(h).on(top).lie[0].map(cm), d = h.doors[0];
    place(g, x, y, floorAt(top));
    M.skill.truce = 0;
    M.hasTime = () => true;
    M.outside = () => false;
    const some = M.rivals.slice(0, 5);
    for (const [q, r] of M.rivals.entries()) if (q >= 5) { r.dead = true; g.royale.bodies[q].dead = true; }
    some.forEach((r, q) => { const m = g.royale.bodies[r.number]; m.x = cm(d.outside[0]) + d.ox * (8 + q) + d.oy * q; m.y = cm(d.outside[1]) + d.oy * (8 + q) + d.ox * q; m.z = C.groundAt(m.x, m.y); r.x = (m.x - C.CX) * 100; r.y = m.y * 100; r.gx = r.x; r.gy = r.y; r.held = true; r.health = r.maxHealth = 1e5; });
    // They leave each other alone here.
    const look = M.look;
    M.look = function (r) { look.call(this, r); if (r.target >= 0) r.target = -1; };
    let shot = 0, there = false;
    g.hurtPlayer = () => { ++shot; };
    const attack = g.attack;
    g.attack = function (m, ...a) { ++shot; return attack.call(this, m, ...a); };
    g.royale.near = some.map(r => g.royale.bodies[r.number]);
    for (const m of g.royale.near) g.hurtMachine(m, 1);
    run(g, 45, () => { there ||= g.royale.near.some(m => g.indoors.at(m.x, m.y) === h && m.z > 2.5); return there && shot > 0; });
    ++n;
    up += there;
    answers += shot > 0;
  });
  console.log(`   in ${up} of ${n} matches somebody came up, in ${answers} somebody shot or struck`);
  assert.ok(up >= n * 0.7 && answers >= n * 0.6, `${up} ${answers} ${n}`);
});
