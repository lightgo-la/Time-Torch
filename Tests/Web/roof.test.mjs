// Up to the roof, out of the windows, down to the street, and shots from up there and back.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game, LESSONS} from '../../site/play/game.mjs';
import * as House from '../../site/play/houses.mjs';
import * as C from '../../site/play/city.mjs';
import {floorAt, homeOf} from '../../site/play/indoors.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, cm = v => v / 100, SIDES = [[1, 0], [-1, 0], [0, 1], [0, -1]];
const game = more => { const g = new Game({level: 5, seed: 4, vault: 1, place: 'city', lesson: LESSONS.length, ...more}); g.traffic.cars.length = g.traffic.people.length = 0; g.traffic.update = () => {}; return g; };
const place = (g, x, y, z) => { Object.assign(g.player, {x, y, z, foot: z, vx: 0, vy: 0, rise: 0, falls: false, leap: null, lean: 0}); g.indoors.update(1); };
const houses = C.cityPlan().houses;
/** A window with nothing before it: inside, and outside on the ground. */
function windowOf(g, h, level, far = 0) {
  const part = House.partOf(h.plan, level);
  for (const [ox, oy] of SIDES) {
    const side = oy ? 1 : 0, q = House.glassOf(h.plan, level, side);
    for (let k = 0; k < q.bays; ++k) {
      const along = cm((k + 0.5) * q.bay - q.wide / 2), at = d => [h.x + (side ? along : ox * (part.sx / 200 + d)), h.y + (side ? oy * (part.sy / 200 + d) : along)], i = at(-0.95), leap = g.indoors.leapAt(...i, floorAt(level), ox, oy);
      if (leap && leap.out && (!far || (!g.indoors.at(...at(far)) && g.walls.sees(...at(0.6), floorAt(level) + 1.5, ...at(far), 1.2)))) return {i, at, ox, oy, way: Math.atan2(oy, ox)};
    }
  }
  return null;
}

test('somebody walks from the street up to the roof of low houses and of a tower, and looks over the edge', () => {
  for (const h of [...houses.filter(q => q.plan.floors <= 4).slice(0, 6), houses.find(q => q.plan.floors > 18 && q.plan.floors < 24)]) {
    const g = game(), p = g.player, top = h.plan.floors, goal = homeOf(h).on(top).lie[0].map(cm), z = floorAt(top), d = h.doors[0];
    place(g, ...d.outside.map(cm), C.KERB);
    let there = false;
    for (let n = 0; n < 30 * (20 + 12 * top) && !there; ++n) {
      const [x, y] = g.indoors.way(p.x, p.y, ...goal, p.z, z);
      p.health = p.maxHealth;
      g.update(1 / 30, {...STILL, forward: 1, yaw: Math.atan2(y - p.y, x - p.x)});
      there = Math.hypot(goal[0] - p.x, goal[1] - p.y) < 0.5 && Math.abs(p.z - z) < 0.1;
    }
    assert.ok(there, `house ${h.n} with ${top} floors: ${p.x} ${p.y} ${p.z}`);
    assert.equal(g.indoors.level(h, p.z), top);
    // Without a jump the low wall holds them.
    const yaw = h.plan.signX > 0 ? 0 : Math.PI;
    for (let n = 0; n < 300; ++n) g.update(1 / 30, {...STILL, forward: 1, yaw});
    assert.ok(Math.abs(p.z - z) < 0.01 && g.indoors.at(p.x, p.y) === h, `the wall round the roof of house ${h.n} holds`);
  }
});

test('out of the windows of every floor, and what the fall costs', () => {
  let tried = 0;
  for (const [n, level, most] of [[4, 0, 0], [4, 1, 0.25], [4, 2, 0.5], [4, 3, 0.75], [3, 4, 1], [3, 6, 1]]) for (const h of houses.filter(q => q.plan.floors > level + 1).slice(3, 3 + n)) for (const explorer of [false, true]) {
    const g = game({explorer}), p = g.player;
    place(g, h.x, h.y, floorAt(level));
    const w = windowOf(g, h, level);
    if (!w) continue;
    place(g, ...w.i, floorAt(level));
    g.update(1 / 60, {...STILL, yaw: w.way});
    const before = p.health, hint = g.leapHint(w.way), ahead = g.leapAhead(w.way);
    assert.equal(g.leapHint(w.way + Math.PI), '', 'who looks into the room reads nothing');
    g.update(1 / 60, {...STILL, yaw: w.way, forward: 1, brake: true});
    assert.equal(g.leapHint(w.way), '', 'nor who is on the way already');
    assert.ok(p.leap && p.leap.out, `a jump out of floor ${level} of house ${h.n}`);
    let k = 0;
    while ((p.leap || p.falls) && ++k < 400) g.update(1 / 60, {...STILL, yaw: w.way});
    assert.ok(k < 400 && !g.indoors.at(p.x, p.y) && p.z < 0.3, `on the ground outside of house ${h.n}: ${p.x} ${p.y} ${p.z}`);
    assert.ok(g.broken.size === 1, 'the pane is gone');
    const lost = (before - p.health) / p.maxHealth;
    if (level === 0) assert.equal(lost, 0, 'nothing happens on the ground floor');
    else if (explorer) assert.ok(lost > 0.05 && p.health >= p.maxHealth * 0.0999 && !p.dead, `explorers live: ${p.health}`);
    else if (level < 4) assert.ok(lost > most - 0.17 && lost < most, `floor ${level} costs ${lost}`);
    else if (level === 6) assert.ok(p.dead, 'nobody survives six floors');
    assert.equal(hint, p.dead ? 'Too high to jump out' : lost > 0 ? 'Jump out: the fall will hurt' : 'Jump out of the window', `what the screen said on floor ${level}, and ${lost} was lost`);
    assert.equal(ahead, p.dead ? 'deadly' : lost > 0 ? 'hurts' : 'free', 'what the button of touch screens goes by');
    ++tried;
  }
  assert.ok(tried > 30, `${tried} jumps`);
});

test('over the edge of a roof somebody falls as deep as the house is high', () => {
  const g = game(), p = g.player, h = houses.find(q => q.plan.floors === 3 && !q.plan.hospital), s = h.plan.signX, z = floorAt(3);
  let ok = false;
  for (let k = -3; k <= 3 && !ok; ++k) {
    place(g, h.x + s * (h.sx / 2 - 0.75), h.y + k * 2, z);
    p.health = p.maxHealth; p.dead = false; g.respawn = 0;
    const yaw = s > 0 ? 0 : Math.PI;
    g.update(1 / 60, {...STILL, yaw});
    let n = 0;
    g.update(1 / 60, {...STILL, yaw, forward: 1, sprint: true, brake: true});
    while (++n < 300 && (p.z > 1 || p.falls)) g.update(1 / 60, {...STILL, yaw, forward: 1, sprint: true});
    ok = p.z < 1 && g.fell && g.fell.deep > 1000 && p.health < p.maxHealth * 0.45;
  }
  assert.ok(ok, `${p.z} ${JSON.stringify(g.fell)} ${p.health}`);
});

test('shots out of the windows and from the roof hit those below, near and far', () => {
  let shots = 0, hits = 0, leant = 0;
  for (const style of [0, 1, 2, 3]) for (const h of houses.filter(q => q.plan.style === style && q.plan.floors >= 4).slice(0, 3)) for (const level of [1, 2, 3, h.plan.floors < 9 ? h.plan.floors : 5]) {
    const g = game(), p = g.player;
    place(g, h.x, h.y, floorAt(level));
    let spot = null;
    if (level < h.plan.floors) spot = windowOf(g, h, level, 14); else {
      const [ox, oy] = h.plan.signY ? [0, h.plan.signY] : [h.plan.signX, 0], part = House.partOf(h.plan, level);
      for (const k of [-4, -2.5, 0, 2.5, 4]) { const at = d => [h.x + (oy ? k : ox * (part.sx / 200 + d)), h.y + (oy ? oy * (part.sy / 200 + d) : k)]; if (g.walls.sees(...at(0.5), floorAt(level) + 1.2, ...at(14), 1.2)) { spot = {i: at(-0.7), at, way: Math.atan2(oy, ox)}; break; } }
    }
    if (!spot) continue;
    const m = g.everyMachine[0];
    for (const far of [3, 6, 10, 14]) {
      const [x, y] = spot.at(far);
      if (!g.walls.sees(...spot.at(0.5), floorAt(level) + 1.5, x, y, 1.1)) continue;
      place(g, ...spot.i, floorAt(level));
      const hold = () => { Object.assign(m, {x, y, z: 0, health: 1e6, maxHealth: 1e6, speed: 0, path: [], hunting: false, nextShot: 1e9}); p.health = p.maxHealth; };
      const aim = () => { const c = g.cam || {x: p.x, y: p.y, z: p.z + 1.5}; return {yaw: Math.atan2(y - c.y, x - c.x), pitch: Math.atan2(1.1 - c.z, Math.hypot(x - c.x, y - c.y))}; };
      for (let n = 0; n < 40; ++n) { hold(); g.update(1 / 60, {...STILL, ...aim(), aim: true}); }
      leant += p.lean > 0.9;
      p.owned[0] = true; p.weapon = 0; p.ammo[0].mag = 9; p.nextShot = 0;
      hold();
      const before = m.health;
      g.update(1 / 60, {...STILL, ...aim(), aim: true, fire: true});
      ++shots;
      hits += m.health < before || g.events.some(e => e.type === 'hit');
      g.events.length = 0;
      g.update(1 / 60, {...STILL, ...aim(), aim: true});
    }
  }
  assert.ok(shots > 80 && leant > shots * 0.95 && hits >= shots * 0.95, `${hits} of ${shots} hit, ${leant} leant out`);
});

test('who leans out is seen from below and can be hit there; two steps back nobody sees them', () => {
  const g = game(), p = g.player, h = houses.find(q => q.plan.floors >= 4 && q.plan.style === 0);
  place(g, h.x, h.y, floorAt(2));
  const w = windowOf(g, h, 2, 8), [x, y] = w.at(8), m = g.everyMachine[0];
  place(g, ...w.i, floorAt(2));
  for (let n = 0; n < 40; ++n) g.update(1 / 60, {...STILL, yaw: w.way, pitch: -0.6, aim: true});
  Object.assign(m, {x, y, z: 0, yaw: w.way + Math.PI, type: 2, dead: false});
  assert.ok(p.lean > 0.9 && g.sighted(x, y, 1.6), 'seen');
  const {from, to} = g.aimed(m, p), d = to.map((v, k) => v - from[k]), l = Math.hypot(...d);
  assert.ok(g.trace(...from, ...d.map(v => v / l), 60, true, m).player, 'and hit');
  place(g, ...w.at(-3.2), floorAt(2));
  g.update(1 / 60, {...STILL, yaw: w.way, pitch: -0.6});
  assert.ok(!g.sighted(...w.at(4), 1.6), 'hidden behind the sill');
  // An officer upstairs shoots from upstairs.
  assert.ok(g.aimed({x: w.i[0], y: w.i[1], z: floorAt(2), yaw: w.way}, m).from[2] > floorAt(2) + 1);
});
