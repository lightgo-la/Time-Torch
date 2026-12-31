// The special kinds (site/play/kinds.mjs): sniper, grenadier, shield bearer, medic; screamer, spitter, bloater.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game, LESSONS} from '../../site/play/game.mjs';
import {BLAST, KIND, LEVELS} from '../../site/play/data.mjs';
import {crewFor, hordeFor, zombieKind} from '../../site/play/rules.mjs';
import {burstAt, GRENADIER, MEDIC, SHIELD, SNIPER, stops, throwPitch, throwShare} from '../../site/play/kinds.mjs';
import {GRENADE, launch} from '../../site/play/blast.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, DT = 1 / 30;
const run = (g, seconds, input = {}, each = () => {}) => { for (let t = 0; t < seconds; t += DT) { g.update(DT, {...STILL, ...input}); each(t); } };
/** One machine of a kind, the player some metres in front of it on a free meadow of the test: no walls, no others. */
function duel(type, away, more = {}) {
  const g = new Game({level: 12, seed: 4, vault: 3, place: 'gate', lesson: LESSONS.length, ...more}), hurts = [];
  g.traffic.cars.length = g.traffic.people.length = 0;
  g.traffic.update = () => {};
  g.streets.fill = () => {};
  const m = g.machines.find(m => m.type === type && !m.dead);
  assert.ok(m, `there is a ${type}`);
  for (const o of g.machines) if (o !== m) { o.dead = true; o.deadAt = -99; }
  // A long straight stretch of the maze.
  const maze = g.maze, D = [[1, 0], [0, 1]];
  let best = null;
  for (let c = 0; c < maze.open.length; ++c) for (const [dx, dy] of D) {
    let far = 0;
    while (far < 26 && g.walls.sees(maze.x(c), maze.y(c), 1.2, maze.x(c) + dx * (far + 2), maze.y(c) + dy * (far + 2), 1.2)) far += 2;
    if (!best || far > best.far) best = {far, c, dx, dy};
  }
  assert.ok(best.far >= away, `${best.far} m`);
  Object.assign(m, {x: maze.x(best.c), y: maze.y(best.c), z: 0, yaw: Math.atan2(best.dy, best.dx), path: [], post: null});
  const p = Object.assign(g.player, {x: m.x + best.dx * away, y: m.y + best.dy * away, z: 0, vx: 0, vy: 0, yaw: Math.atan2(-best.dy, -best.dx)});
  g.hurtPlayer = (damage, from) => hurts.push({damage, from, t: g.time});
  g.alert(m, p.x, p.y, false);
  return {g, m, p, hurts, side: [-best.dy, best.dx], way: [best.dx, best.dy]};
}

test('the kinds come one after the other, and the first vault of the first level has none', () => {
  assert.ok(crewFor(1, 0).every(t => t < 5) && hordeFor(1, 0).every(t => t < 5));
  for (let level = 0; level < LEVELS.length; ++level) for (let vault = 1; vault < 9; ++vault) {
    const n = t => new Set(t.filter(t => t > 4)).size;
    assert.ok(n(crewFor(vault, level)) <= 4 && n(hordeFor(vault, level)) <= 3);
  }
  assert.deepEqual([...new Set(crewFor(3, 20))].sort(), [0, 1, 2, 3, 4, 5, 6, 7, 8]);
  assert.deepEqual([...new Set(Array.from({length: 60}, (_, k) => zombieKind(k, 3, 20)))].sort(), [0, 3, 5, 6, 7]);
});

test('a grenade that is thrown with this aim comes down there', () => {
  const k = BLAST.kinds[GRENADE];
  for (let far = KIND.throwNear; far <= KIND.throwFar; far += 0.5) {
    const a = throwPitch(), s = throwShare(far, -1), f = launch(GRENADE, [0, 0, 0], [Math.cos(a), 0, Math.sin(a)]);
    let x = f.x, z = f.z, vz = f.vz * s, least = 99;
    for (let t = 0; t < 3 && x < far + 1; t += 1 / 240) { x += f.vx * s / 240; z += vz / 240; vz -= k.gravity / 240; least = Math.min(least, Math.hypot(x - far, z + 1)); }
    assert.ok(least < 0.6, `${far}: ${least}`);
  }
});

test('SNIPER: first a beam, then the shot where the beam stood; one step aside is enough', () => {
  const still = duel(SNIPER, 14);
  let beam = 0;
  run(still.g, 8, {}, () => { beam += still.g.kinds.beams.length > 0; });
  assert.ok(beam * DT > KIND.beam[12] * 0.8, 'the beam is seen');
  assert.ok(still.hurts.length > 0, 'whoever stands still is hit');
  let hits = 0, shots = 0;
  for (let k = 0; k < 5; ++k) {
    const {g, m, p, hurts, side} = duel(SNIPER, 14);
    let was = false, to = 1;
    run(g, 7, {}, () => {
      const b = m.beam;
      if (was && !b) { ++shots; to = -to; }
      // Out of it as soon as it stands still.
      if (b && b.until - g.time < KIND.still) { p.x += side[0] * to * 5 * DT; p.y += side[1] * to * 5 * DT; }
      was = !!b;
    });
    hits += hurts.length;
  }
  assert.ok(shots >= 5 && hits < shots * 0.35, `${hits} hits of ${shots}`);
});

test('GRENADIER: throws at whoever hides or stands still, with a warning, and the crew is not hurt', () => {
  const {g, m, p, hurts} = duel(GRENADIER, 12);
  let warned = 0, thrown = 0, burst = null;
  const tell = g.tell.bind(g);
  g.tell = (type, more) => { if (type === 'throw') { ++thrown; warned ||= g.time; } if (type === 'blast' && !burst) burst = {...more, t: g.time}; tell(type, more); };
  const friend = g.machines.find(o => o !== m);
  Object.assign(friend, {dead: false, x: p.x + 1, y: p.y + 1, health: 1000, maxHealth: 1000});
  g.think = (o, dt) => { if (o === m) Object.getPrototypeOf(g).think.call(g, o, dt); };
  run(g, 14);
  assert.ok(thrown >= 1 && burst, `${thrown} thrown`);
  assert.ok(Math.hypot(burst.x - p.x, burst.y - p.y) < 4, `it lies ${Math.hypot(burst.x - p.x, burst.y - p.y).toFixed(1)} m away`);
  assert.ok(burst.t - warned > 1, 'there is time to run');
  assert.ok(hurts.some(h => h.damage > 3) && friend.health === 1000);
});

test('SHIELD: nothing from the front until it breaks, everything from behind; it turns slowly', () => {
  assert.ok(stops(0, 1) && !stops(0, 1.2) && stops(3.1, -3.1) && !stops(0, Math.PI));
  const {g, m, p, way} = duel(SHIELD, 10), full = m.shield, had = m.health;
  g.hurtMachine(m, 50);
  assert.ok(m.health === had && Math.abs(m.shield - (full - 50)) < 1e-9);
  g.hurtMachine(m, 20, true, {x: m.x - way[0] * 5, y: m.y - way[1] * 5});
  assert.equal(m.health, had - 20);
  g.hurtMachine(m, full);
  assert.ok(m.shield === 0 && Math.abs(m.health - (had - 20 - 50)) < 1e-9, 'what is too much for it gets through');
  const turned = type => { const d = duel(type, 10); d.m.yaw += 3; const from = d.m.yaw; for (let k = 0; k < 6; ++k) d.g.face(d.m, d.p.x, d.p.y, DT); return Math.abs(Math.atan2(Math.sin(d.m.yaw - from), Math.cos(d.m.yaw - from))); };
  assert.ok(turned(SHIELD) < turned(0) * 0.7);
});

test('MEDIC: goes to the worst one and repairs it', () => {
  const {g, m, way} = duel(MEDIC, 20), o = g.machines.find(o => o !== m && o.type === 0);
  Object.assign(o, {dead: false, x: m.x + way[0] * 7, y: m.y + way[1] * 7, z: 0, path: []});
  o.health = o.maxHealth * 0.3;
  g.think = (x, dt) => { if (x === m) Object.getPrototypeOf(g).think.call(g, x, dt); };
  g.sighted = () => false;
  let line = 0, far = 0;
  run(g, 12, {}, () => { if (g.kinds.beams.length) { ++line; far = Math.max(far, Math.hypot(o.x - m.x, o.y - m.y)); } });
  assert.ok(o.health > o.maxHealth * 0.95, `${o.health} of ${o.maxHealth}`);
  assert.ok(line > 10 && far < KIND.healStands + 0.1, `${line} ${far}`);
});

test('SCREAMER calls the others, SPITTER spits from afar and can be dodged, BLOATER bursts', () => {
  const s = duel(KIND.screamer, 9, {zombies: true}), far = s.g.machines.find(o => o !== s.m);
  Object.assign(far, {dead: false, hunting: false});
  Object.assign(far, {x: s.p.x + 20, y: s.p.y});
  s.g.think = (o, dt) => { if (o === s.m) Object.getPrototypeOf(s.g).think.call(s.g, o, dt); };
  run(s.g, 1);
  assert.ok(far.hunting && s.m.screams > 0, 'the others come');

  const spit = moves => { const d = duel(KIND.spitter, 10, {zombies: true}); let n = 0; run(d.g, 12, {}, t => { n = Math.max(n, d.g.kinds.spits.length ? n + 1 : n); if (moves) { const a = Math.sin(t * 2.2) * 4.5 * DT; d.p.x += d.side[0] * a; d.p.y += d.side[1] * a; } }); assert.ok(n > 0, 'it spits'); return d.hurts.length; };
  const hit = spit(false), dodged = spit(true);
  assert.ok(hit >= 2 && dodged < hit, `${dodged} instead of ${hit}`);

  const b = duel(KIND.bloater, 3, {zombies: true}), near = b.g.machines.find(o => o !== b.m);
  Object.assign(near, {dead: false, x: b.m.x + b.way[0] * 1.5, y: b.m.y + b.way[1] * 1.5, health: 300, maxHealth: 300});
  b.g.hurtMachine(b.m, 1e4);
  assert.ok(near.health < 300 && b.hurts.length === 1 && b.hurts[0].damage > 5, 'everybody around is hurt');
  assert.ok(burstAt(100, 0) === 100 && burstAt(100, KIND.burst) === 0);
});
