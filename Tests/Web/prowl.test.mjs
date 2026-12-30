// Monsters go into the houses, rage there, find the player on every floor and come out again, also through the windows.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game, LESSONS} from '../../site/play/game.mjs';
import * as House from '../../site/play/houses.mjs';
import * as C from '../../site/play/city.mjs';
import {floorAt, homeOf} from '../../site/play/indoors.mjs';
import {mindFor, isOneOf} from '../../site/play/mind.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, cm = v => v / 100;
const game = more => { const g = new Game({level: 5, seed: 4, vault: 1, place: 'city', lesson: LESSONS.length, ...more}); g.traffic.cars.length = g.traffic.people.length = 0; g.traffic.update = () => {}; return g; };
const place = (g, x, y, z) => { Object.assign(g.player, {x, y, z, foot: z, vx: 0, vy: 0, rise: 0, falls: false, leap: null, lean: 0}); g.indoors.update(1); };
const houses = C.cityPlan().houses, plain = houses.filter(h => !h.plan.hospital && !h.plan.station);
/** One zombie alone at a place. */
function one(g, x, y, z = C.groundAt(x, y), type = 0) {
  g.streets.fill = () => {};
  const m = g.streets.makeZombie(x, y, 1, type, {accuracy: 1, reaction: 1, damage: 1, size: 1, health: 1, speed: 1, cadence: 1, sight: 1, radio: 0, shooters: 3, tactics: 0});
  Object.assign(m, {street: true, wild: true, z, base: [x, y], goal: [x, y]});
  g.streets.walkers = [m];
  return m;
}
const run = (g, seconds, until = () => false) => { let t = 0; for (; t < seconds && !until(); t += 1 / 30) { g.player.health = g.player.maxHealth; g.update(1 / 30, STILL); } return t; };

test('a zombie goes into a house, rages in the rooms, breaks windows and comes out again', () => {
  let glass = 0, blows = 0, out = 0, upstairs = 0, tried = 0;
  for (const [k, h] of plain.filter((q, n) => n % 17 === 3).slice(0, 8).entries()) for (const level of [0, 12]) {
    const g = game({zombies: true, level, seed: 7 + k}), d = h.doors[0], [x, y] = d.outside.map(cm), m = one(g, x + d.ox * 6, y + d.oy * 6);
    place(g, x + d.ox * 38, y + d.oy * 38, C.KERB); // far enough not to be seen
    g.sighted = () => false;
    g.prowl.wait = 1e9;
    assert.ok(g.prowl.start(m, h), 'it goes in');
    ++tried;
    let inside = false, up = false;
    const t = run(g, 150, () => { const at = g.indoors.at(m.x, m.y) === h; inside ||= at; up ||= at && m.z > 2.5; for (const e of g.events.splice(0)) if (e.type === 'rage') ++blows; return !m.visit && !m.leap && !m.falls; });
    assert.ok(inside, `it was in house ${h.n}`);
    glass += g.broken.size;
    upstairs += up;
    if (g.indoors.at(m.x, m.y) !== h && m.z < 0.4) ++out;
    assert.ok(t < 150 && !m.dead && m.health > 0, 'it lives');
  }
  assert.ok(blows > tried * 2 && glass > tried / 3 && upstairs > tried / 4, `${blows} blows, ${glass} windows, ${upstairs} times upstairs in ${tried} visits`);
  assert.ok(out >= tried - 2, `${out} of ${tried} came out again`);
});

test('a hunting zombie finds the player on every floor, and on the roof', () => {
  for (const [k, h] of plain.filter(q => q.plan.floors > 3 && q.plan.floors < 7).slice(0, 3).entries()) for (const level of [0, 1, 2, h.plan.floors]) {
    const g = game({zombies: true, seed: 3 + k, level: k % 2 ? 0 : 8}), [x, y] = homeOf(h).on(level).lie[0].map(cm), d = h.doors[0];
    place(g, x, y, floorAt(level));
    const m = one(g, cm(d.outside[0]) + d.ox * 9, cm(d.outside[1]) + d.oy * 9);
    g.streets.notice(m, x, y);
    const t = run(g, 40 + 25 * level, () => { m.lastSeen = g.time; return m.shotAt > 0; });
    assert.ok(m.shotAt > 0, `floor ${level} of house ${h.n}: it is at ${m.x.toFixed(1)} ${m.y.toFixed(1)} ${m.z.toFixed(1)}, the player at ${x.toFixed(1)} ${y.toFixed(1)} after ${t.toFixed(0)} s`);
  }
});

test('the cleverer ones jump out of a window after the player, and a fall never finishes them', () => {
  let leaps = 0, stairs = 0, hurt = 0;
  for (const level of [0, 8]) for (const h of plain.filter(q => q.plan.floors > 3).slice(5, 17)) {
    const g = game({zombies: true, level, seed: 5}), z = floorAt(1), [x, y] = homeOf(h).on(1).lie[0].map(cm), m = one(g, x, y, z);
    place(g, h.x + h.plan.signX * (h.sx / 2 + 5), h.y - h.plan.signY * h.sy * 0.3, C.KERB); // in the street, not at the door
    m.health = m.maxHealth = 75;
    let jumped = false;
    g.streets.notice(m, g.player.x, g.player.y);
    run(g, 25, () => { m.lastSeen = g.time; m.known = {x: g.player.x, y: g.player.y, z: g.player.z}; jumped ||= !!m.leap; return m.z < 0.4 && !m.falls && !m.leap && !g.indoors.at(m.x, m.y); });
    if (jumped) { ++leaps; hurt += m.health < 75; assert.ok(m.health > 40, 'it lives'); assert.ok(level === 8, 'beginners meet zombies that take the stairs'); } else ++stairs;
  }
  assert.ok(leaps > 5 && hurt > leaps / 2 && stairs > 5, `${leaps} jumped, ${hurt} of them limp, ${stairs} took the stairs`);
});

test('the streets of the dead: after a while some of them are in the houses, more of them on the harder levels', () => {
  const count = level => {
    let seen = 0, looks = 0, high = 0;
    for (const seed of [1, 2, 3]) {
      const g = game({zombies: true, level, seed}), h = plain[60 + seed * 9], [x, y] = h.doors[0].outside.map(cm);
      place(g, x, y, C.KERB);
      g.sighted = () => false;
      run(g, 45, () => { if (g.time > 15 && Math.floor(g.time * 30) % 30 === 0) { ++looks; for (const m of g.streets.walkers) if (g.indoors.at(m.x, m.y)) { ++seen; high += m.z > 2.5; } } return false; });
    }
    return {seen: seen / looks, high: high / looks};
  }, easy = count(0), hard = count(20);
  console.log('  in the houses:', JSON.stringify({easy, hard}));
  assert.ok(easy.seen > 0.7 && hard.seen > 0.7 && easy.high + hard.high > 0.3, JSON.stringify({easy, hard}));
});

test('rivals of the battle royale look into the houses, follow the player there, and leave them when the ring calls', () => {
  const were = [];
  let inside = 0, deep = 0;
  for (const [level, rivals, seed] of [[0, 200, 3], [10, 200, 11], [20, 200, 5], [10, 1000, 4]]) {
    const g = game({rivals, level, seed}), M = g.royale.match, seen = new Set();
    run(g, 80, () => {
      for (const m of g.royale.near) if (!m.dead && g.indoors.at(m.x, m.y)) { seen.add(m.rival); if (m.visit) { ++inside; const r = M.rivals[m.rival]; if (M.outside(r.x, r.y)) ++deep; } }
      return false;
    });
    were.push(seen.size);
  }
  console.log('  rivals that were in houses:', were.join(' '));
  assert.ok(were.reduce((a, b) => a + b) > 12 && Math.min(...were) > 0 && inside > 600, `${were} rivals`);
  assert.ok(deep < inside / 10, 'nobody rages on outside of the ring');
});

test('MAZE: they search around the place where the player was, and the badly hurt ones take cover', () => {
  assert.ok(mindFor(24, false).memory > mindFor(0, false).memory && mindFor(5, false).cover > 0 && mindFor(4, false).cover === 0 && isOneOf(0, 0.5) && !isOneOf(0, 0));
  let looked = 0, hid = 0, most = 0;
  for (const seed of [3, 9]) {
    const g = game({level: 12, seed, place: 'gate'}), maze = g.maze, p = g.player, m = g.machines.find(o => o.type === 0 && !o.post);
    g.machines = [m];
    const at = maze.at(m.x, m.y), near = maze.within(at, 1).find(c => c !== at);
    Object.assign(p, {x: maze.x(near), y: maze.y(near), z: 0, foot: 0});
    g.begin();
    run(g, 4, () => m.visible && m.hunting);
    // Hurt: away from here.
    m.health = 0.2 * m.maxHealth;
    run(g, 8, () => { hid += !!m.hide; return false; });
    // And now nobody is there any more.
    Object.assign(p, {x: maze.x(maze.box), y: maze.y(maze.box)});
    m.home = at;
    run(g, 30, () => { if (m.looked) { looked = Math.max(looked, m.looked.length); most = Math.max(most, g.time - m.lastSeen); } return !m.hunting; });
    assert.ok(!m.hunting, 'it gives up in the end');
  }
  assert.ok(looked > 1 && hid > 10, `${looked} places, ${hid} steps in cover, ${most} s`);
});
