// The others see, aim and strike like people: they need a moment, they miss, they turn only so fast, and a blow can be dodged. Better on every level.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game, LESSONS} from '../../site/play/game.mjs';
import * as C from '../../site/play/city.mjs';
import {HAND, handFor, wanderFor, burstFor, nextRound} from '../../site/play/mind.mjs';
import * as R from '../../site/play/rules.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, DT = 1 / 60;
/** One machine and the player on an open street, face to face; nothing else moves. */
function duel({level = 5, type = 0, far = 10, yaw = Math.PI, seed = 5} = {}) {
  const g = new Game({level, seed, vault: 1, place: 'city', lesson: LESSONS.length});
  g.traffic.cars.length = g.traffic.people.length = 0;
  g.traffic.update = () => {};
  const m = g.machines.find(o => o.type === type) || g.machines[0];
  g.machines = [m];
  g.walls.sees = () => true;
  Object.assign(g.player, {x: 0, y: 0, vx: 0, vy: 0});
  Object.assign(m, {x: far, y: 0, z: g.player.z, yaw, hunting: true, visible: true, known: {x: 0, y: 0}, lastSeen: 0, nextShot: 0});
  return {g, m};
}
/** Only the eyes, the hand and the weapon of the machine; what it hits is counted. */
function fight({g, m}, seconds, move = () => {}) {
  let shots = 0, hits = 0, first = -1;
  const attack = g.attack, p = g.player;
  g.hurtPlayer = () => { ++hits; };
  g.trace = (x, y, z, dx, dy, dz) => {
    const t = (p.x - x) * dx + (p.y - y) * dy, side = Math.hypot(x + dx * t - p.x, y + dy * t - p.y), up = z + dz * t - p.z;
    return {t, player: side < 0.35 && up > 0 && up < 1.8};
  };
  g.attack = function (...a) { const was = m.mag; attack.apply(this, a); if (m.mag < was) { ++shots; if (first < 0) first = this.time; } };
  g.time = 0;
  for (let t = 0; t < seconds; t += DT) {
    g.time += DT;
    move(p, t);
    p.x += p.vx * DT; p.y += p.vy * DT;
    const d = Math.hypot(p.x - m.x, p.y - m.y);
    g.watch(m, p, m.visible, DT);
    if (g.face(m, p.x, p.y, DT) && g.time >= m.nextShot) g.attack(m, d);
  }
  return {shots, hits, share: hits / Math.max(1, shots), first};
}
/** The same numbers in every run, so that the test never fails by bad luck. */
const dice = seed => () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
function mean(n, make) {
  const random = Math.random;
  let s = 0;
  try { for (let k = 0; k < n; ++k) { Math.random = dice(k + 1); s += make(k); } } finally { Math.random = random; }
  return s / n;
}

test('every level sees, turns and aims better than the one before, but never like a machine', () => {
  for (const zombie of [false, true]) for (let l = 1; l < 25; ++l) {
    const a = handFor(l - 1, zombie), b = handFor(l, zombie);
    assert.ok(b.again <= a.again && b.turn >= a.turn && b.first <= a.first && b.delay <= a.delay && b.lead >= a.lead && b.guess <= a.guess && b.raise <= a.raise, `level ${l}`);
    assert.ok(b.again >= 0.2 && b.turn <= 600 && b.delay >= 0.12 && b.lead < 1 && b.raise >= 0.2, `level ${l}: a person could do that`);
  }
});

test('whoever comes back into view has a moment before the next shot', () => {
  for (const level of [0, 12, 24]) {
    const waits = [];
    for (let k = 0; k < 40; ++k) {
      const s = duel({level, seed: k + 1});
      waits.push(fight(s, 3).first);
    }
    const h = handFor(level, false), least = Math.min(...waits), average = waits.reduce((a, b) => a + b) / waits.length;
    assert.ok(least >= 0.8 * h.again - 2 * DT, `level ${level}: ${least.toFixed(2)} s at least`);
    assert.ok(average < 1.4 * h.again + 0.1, `level ${level}: ${average.toFixed(2)} s on average`);
  }
  // Out of sight for longer than a blink: it starts again.
  const {g, m} = duel({level: 12});
  fight({g, m}, 1);
  const since = m.since;
  g.time += HAND.blink + 0.1;
  g.watch(m, g.player, false, DT);
  g.watch(m, g.player, true, DT);
  assert.ok(m.since > since && m.nextShot >= g.time + 0.8 * handFor(12, false).again, 'it has to find the player again');
});

test('they turn only as fast as people and do not shoot before they look there', () => {
  for (const level of [0, 24]) {
    const {g, m} = duel({level, yaw: 0}); // it looks away
    let t = 0;
    while (!g.face(m, 0, 0.001, DT) && t < 3) t += DT;
    const least = (180 - HAND.facing) / handFor(level, false).turn;
    assert.ok(t >= least - 3 * DT && t < least + 0.4, `level ${level}: ${t.toFixed(2)} s for half a turn, ${least.toFixed(2)} s at least`);
  }
});

test('somebody who keeps changing direction is hit less often than somebody who stands still, and the good ones hit more', () => {
  const zigzag = (p, t) => { p.vx = 0; p.vy = Math.floor(t / 0.45) % 2 ? 6 : -6; if (Math.abs(p.y) > 4) p.vy = -6 * Math.sign(p.y); };
  const share = (level, move) => mean(40, k => fight(duel({level, far: 14, seed: k + 1}), 25, move).share);
  const rows = [0, 10, 24].map(l => [share(l), share(l, zigzag)]);
  for (const [still, runs] of rows) assert.ok(runs < still * 0.8, `${rows.map(r => r.map(v => v.toFixed(2)).join(' / ')).join(', ')}`);
  assert.ok(rows[2][0] > rows[0][0] && rows[2][1] > rows[0][1], 'better on the last level');
  assert.ok(rows[2][0] < 0.97 && rows[0][0] > 0.05, `nobody is perfect, nobody is blind: ${rows.map(r => r[0].toFixed(2))}`);
});

test('the first shots are wide, and running makes them wider', () => {
  const h = handFor(8, false);
  assert.ok(wanderFor(h, 0.5, 0, 0, 0) > 1.5 * wanderFor(h, 0.5, 3, 0, 0));
  assert.ok(wanderFor(h, 0.5, 3, 4, 0) > wanderFor(h, 0.5, 3, 0, 0), 'the weapon climbs in a burst');
  assert.ok(wanderFor(h, 0.5, 3, 0, 6) > 1.5 * wanderFor(h, 0.5, 3, 0, 0));
});

test('bursts with a pause that makes up for them, single shots at somebody far away', () => {
  for (const level of [0, 12, 24]) for (const w of R.WEAPONS.slice(0, 4)) {
    const h = handFor(level, false), n = burstFor(h, w, 0.2);
    assert.equal(n, w.automatic ? h.burst : 1);
    assert.ok(burstFor(h, w, 0.9) <= Math.max(1, n / 2));
    let t = 0;
    for (let left = n - 1; left >= 0; --left) t += nextRound(w, 1, n, left, 1);
    assert.ok(t >= n * w.interval * 1.14, `${w.name}: ${n} rounds in ${t.toFixed(2)} s`);
  }
});

test('a blow can be dodged: whoever steps back while the arm is up is not hit', () => {
  for (const away of [false, true]) {
    const {g, m} = duel({level: 10, type: 3, far: 1.2});
    let hurt = 0;
    g.hurtPlayer = () => { ++hurt; };
    g.time = 1;
    g.attack(m, 1.2);
    assert.equal(hurt, 0, 'nothing has landed yet');
    if (m.blade) {
      assert.equal(g.blows.length, 1);
      if (away) g.player.x = -3;
      g.time += handFor(10, false).raise + 0.01;
      g.land();
      assert.equal(hurt, away ? 0 : 1);
      assert.equal(g.blows.length, 0);
    }
  }
});

test('who only hears of the player goes more or less there', () => {
  for (const level of [0, 24]) {
    const {g, m} = duel({level}), most = handFor(level, false).guess, off = [];
    for (let k = 0; k < 300; ++k) { const [x, y] = g.about(m, 3, 4); off.push(Math.hypot(x - 3, y - 4)); }
    assert.ok(Math.max(...off) <= most + 1e-9 && Math.max(...off) > 0.8 * most, `level ${level}: up to ${Math.max(...off).toFixed(1)} m`);
  }
});

test('an empty weapon is loaded, and with nobody in sight also a half empty one', () => {
  const {g, m} = duel({level: 20});
  g.gathers = () => false;
  m.mag = 1;
  m.visible = false;
  m.lastSeen = -5;
  g.time = 10;
  m.nextShot = 0;
  m.known = {x: m.x - 1, y: m.y};
  g.hunt(m, DT);
  assert.equal(m.mag, m.gun.mag, 'it used the quiet moment');
  assert.ok(m.nextShot > g.time);
});

test('two or three wait for each other around the last corner and then go in together', () => {
  const g = new Game({level: 18, seed: 9, vault: 1, place: 'city', lesson: LESSONS.length}), ms = g.machines.filter(m => !m.blade && m.type !== 4).slice(0, 3), mind = g.prowl.mind(ms[0]);
  assert.ok(mind.team >= 2);
  g.machines = ms;
  for (const m of ms) Object.assign(m, {hunting: true, visible: false, known: {x: ms[0].x + 8, y: ms[0].y}, looked: null, waited: 0});
  Object.assign(ms[1], {x: ms[0].x - 14, y: ms[0].y});
  Object.assign(ms[2], {x: ms[0].x - 15, y: ms[0].y});
  assert.ok(g.gathers(ms[0], DT, mind), 'the first one waits');
  Object.assign(ms[1], {x: ms[0].x - 2});
  Object.assign(ms[2], {x: ms[0].x - 3});
  assert.ok(!g.gathers(ms[0], DT, mind), 'all are there');
  Object.assign(ms[1], {x: ms[0].x - 14});
  Object.assign(ms[2], {x: ms[0].x - 15});
  let t = 0;
  while (g.gathers(ms[0], DT, mind) && t < 20) t += DT;
  assert.ok(t > 2 && t < 5, `and not for ever: ${t.toFixed(1)} s`);
});
