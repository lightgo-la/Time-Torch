// What one hears of the others, of a fall and of things that are hit; and that an ordinary speaker can play the recordings.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {Game, LESSONS} from '../../site/play/game.mjs';
import * as C from '../../site/play/city.mjs';
import {STEPS} from '../../site/play/data.mjs';
import {STAIRS, space} from '../../site/play/houses.mjs';
import {floorAt, homeOf} from '../../site/play/indoors.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, cm = v => v / 100;
const game = more => { const g = new Game({level: 5, seed: 4, vault: 1, place: 'city', lesson: LESSONS.length, ...more}); g.traffic.cars.length = g.traffic.people.length = 0; g.traffic.update = () => {}; g.machines = []; g.heist.crew = []; g.streets.walkers = []; g.streets.update = () => {}; return g; };
const heard = (g, type) => g.events.splice(0).filter(e => e.type === type);
const tell = (g, o, metres, far) => { // somebody walks past the player
  const p = g.player;
  Object.assign(o, {x: p.x + far, y: p.y, z: p.z, dead: false, down: 0});
  g.events.length = 0;
  let steps = [];
  for (let n = 0; n < metres * 20; ++n) { o.y += 0.05; g.real += 0.02; g.treads(0.02); steps.push(...heard(g, 'tread')); }
  return steps;
};

test('machines, zombies and people are heard walking, near and on the next floor, and not from far away', () => {
  const g = game();
  for (const [who, more, step] of [['machine', {who: -1}, 'S_BotStep'], ['zombie', {who: -1, zombie: true}, 'S_Drag'], ['person', {who: 3}, null]]) {
    const one = {...more};
    g.machines = [one];
    const steps = tell(g, one, 6, 3), t = STEPS.tread[who];
    assert.ok(Math.abs(steps.length - 6 / t.stride) <= 1.5, `${who}: ${steps.length} steps on six metres`);
    assert.ok(steps.every(e => e.step === (step || g.under(e)) && e.loud === t.loud), who);
    assert.equal(tell(g, one, 6, STEPS.ears + 1).length, 0, `${who} from far away`);
    one.stepX = undefined;
    one.dead = true;
    g.treads(0.02);
    assert.equal(heard(g, 'tread').length, 0);
  }
  const above = {who: -1};
  g.machines = [above];
  Object.assign(above, {x: g.player.x + 2, y: g.player.y, z: g.player.z + 3.4});
  let steps = [];
  for (let n = 0; n < 100; ++n) { above.y += 0.05; g.treads(0.02); steps.push(...heard(g, 'tread')); }
  assert.ok(steps.length > 3 && steps.every(e => Math.abs(e.loud - STEPS.tread.machine.loud * STEPS.throughFloor) < 1e-9), 'softer through the ceiling');
});

test('a crowd rustles and does not drum', () => {
  const g = game(), p = g.player;
  g.machines = Array.from({length: 60}, (_, k) => ({who: -1, zombie: true, x: p.x + 2 + k % 8, y: p.y - 4 + k / 8, z: p.z, trod: k % 13 / 20}));
  let n = 0;
  for (let k = 0; k < 200; ++k) { for (const m of g.machines) m.y += 0.05; g.treads(0.02); n += heard(g, 'tread').length; }
  assert.ok(n > 15 && n <= 4 / STEPS.gap + 1, `${n} steps in four seconds`);
});

test('wood is what stands in a room', () => {
  const g = game();
  let things = 0;
  for (const h of C.cityPlan().houses.slice(0, 12)) for (const level of [0, 1]) for (const f of homeOf(h).on(level).inside) {
    const b = space(f), z = up => floorAt(level) + cm(up);
    if (f.what === STAIRS || f.what === 6) continue;
    ++things;
    assert.ok(g.indoors.wood(cm(b.x0), cm(f.y), z(b.z1 / 2)) && !g.indoors.wood(cm(f.x), cm(f.y), z(b.z1 + 30)) && !g.indoors.wood(cm(f.x), cm(f.y), z(0)), `thing ${f.what} in house ${h.n}`);
  }
  assert.ok(things > 60);
  assert.equal(g.indoors.wood(g.player.x, g.player.y, 1), false, 'the street is no room');
});

test('the wind of a fall begins on the way down and ends on the ground, and the flame says when it goes out soon', () => {
  const g = game(), p = g.player, h = C.cityPlan().houses.find(q => q.plan.floors > 5), seen = [];
  Object.assign(p, {x: h.x + h.sx / 2 + 1.2, y: h.y, z: floorAt(3), foot: floorAt(3), falls: true, rise: -0.01, vx: 0, vy: 0});
  for (let n = 0; n < 200; ++n) { g.update(1 / 60, STILL); seen.push(...g.events.splice(0).filter(e => ['rush', 'land'].includes(e.type))); }
  assert.deepEqual(seen.map(e => e.type), ['rush', 'land']);
  assert.ok(seen[1].hurts);
  const t = game();
  t.update(1 / 60, {...STILL, torch: true});
  let low = 0;
  for (let n = 0; n < 600; ++n) { t.update(1 / 60, {...STILL, torch: true}); low += heard(t, 'torchLow').length; }
  assert.equal(low, 1);
});

test('an ordinary speaker can play every effect', () => {
  const folder = new URL('../../Sounds/', import.meta.url), quiet = [];
  for (const name of fs.readdirSync(folder).filter(f => /^[SA]_.*\.wav$/.test(f))) {
    const b = fs.readFileSync(new URL(name, folder)), rate = b.readUInt32LE(24), at = b.indexOf('data') + 8, d = new Int16Array(b.buffer.slice(b.byteOffset + at, b.byteOffset + at + ((b.length - at) & ~1)));
    // Without everything below 150 Hz: four simple filters one after the other. The loudest twentieth of a second counts.
    const k = 1 / (1 + 2 * Math.PI * 100 / rate), x = [0, 0, 0, 0], y = [0, 0, 0, 0], w = Math.round(rate / 20);
    let sum = 0, best = 0;
    for (let n = 0; n < d.length; ++n) {
      let v = d[n] / 32768;
      for (let f = 0; f < 4; ++f) { const o = k * (y[f] + v - x[f]); x[f] = v; y[f] = o; v = o; }
      sum += v * v;
      if ((n + 1) % w === 0) { best = Math.max(best, sum / w); sum = 0; }
    }
    if (10 * Math.log10(best + 1e-12) < -31) quiet.push(`${name} ${(10 * Math.log10(best + 1e-12)).toFixed(1)} dB`);
  }
  assert.deepEqual(quiet, []);
});
