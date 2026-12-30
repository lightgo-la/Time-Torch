// Every house of the city can be entered: the player walks in and finds things, others follow through the doors.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as C from '../../site/play/city.mjs';
import * as House from '../../site/play/houses.mjs';
import {Game} from '../../site/play/game.mjs';
import {UPSTAIRS} from '../../site/play/indoors.mjs';
import {Person} from '../../site/play/traffic.mjs';
import {Rng, zombieSkill} from '../../site/play/rules.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
const houses = C.cityPlan().houses;
const cm = v => v / 100;
const game = (options = {}) => { const g = new Game({vault: 1, seed: 5, explorer: false, ...options}); g.events.length = 0; return g; };
/** Walks with the collision of the player along the ways of the houses; seconds, or -1. */
function go(g, x0, y0, x1, y1, z0 = C.KERB, z1 = C.KERB, radius = 0.34) {
  const o = {x: x0, y: y0, z: z0};
  let aside = 0; // round a lamp post or a tree, as people do who get stuck
  for (let n = 0; n < 900; ++n) {
    if (Math.hypot(x1 - o.x, y1 - o.y) < 0.5 && Math.abs(o.z - z1) < 0.5) return n / 15;
    const [x, y] = g.indoors.way(o.x, o.y, x1, y1, o.z, z1), d = Math.hypot(x - o.x, y - o.y) || 1, step = Math.min(d, 3.6 / 15);
    const {x: wasX, y: wasY} = o;
    if (--aside > 0) g.walls.move(o, -(y - o.y) / d * step, (x - o.x) / d * step, radius); else g.walls.move(o, (x - o.x) / d * step, (y - o.y) / d * step, radius);
    g.indoors.stand(o, 1 / 15);
    if (aside <= 0 && Math.hypot(o.x - wasX, o.y - wasY) < Math.min(0.01, step / 2)) aside = 4;
  }
  return -1;
}

test('the city has houses in every block without a park, and all have doors to the street', () => {
  let blocks = 0;
  for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) if (!C.isPark(i, j)) ++blocks;
  assert.equal(houses.length, (blocks - 2) * 4 + 2);
  assert.equal(new Set(houses.map(h => h.kind)).size, House.KINDS.length, 'every kind of house');
  for (const h of houses) for (const d of h.doors) {
    const [x, y] = d.outside.map(cm);
    assert.ok(C.inCity(x, y) && !C.onRoad(x, y), 'a door leads to the pavement');
  }
});

test('everybody gets from the street to every place in every house and out again', () => {
  const g = game();
  let longest = 0;
  for (const h of houses) {
    h.home = h.home || new House.Home(h.plan);
    assert.equal(h.home.on(0).lie.length, House.SPOTS);
    h.home.on(0).lie.forEach(([a, b], k) => {
      const d = h.doors[k % h.doors.length], x = cm(d.outside[0]) + d.ox * 1.5, y = cm(d.outside[1]) + d.oy * 1.5, into = go(g, x, y, cm(a), cm(b)), out = go(g, cm(a), cm(b), x, y);
      assert.ok(into > 0 && out > 0, `house ${h.n}, place ${k}: ${into} ${out}`);
      longest = Math.max(longest, into, out);
    });
  }
  assert.ok(longest < 20, `${longest} s`);
});

test('everybody gets up the stairs of every house, to everything that lies there, and down again', () => {
  const g = game();
  let longest = 0;
  for (const h of houses) {
    h.home = h.home || new House.Home(h.plan);
    assert.equal(h.home.on(1).lie.length, House.SPOTS_UP);
    h.home.on(1).lie.forEach(([a, b], k) => {
      const d = h.doors[k % h.doors.length], x = cm(d.outside[0]) + d.ox * 1.5, y = cm(d.outside[1]) + d.oy * 1.5, into = go(g, x, y, cm(a), cm(b), C.KERB, UPSTAIRS), out = go(g, cm(a), cm(b), x, y, UPSTAIRS);
      // The biggest machines get up as well.
      const big = go(g, x, y, cm(a), cm(b), C.KERB, UPSTAIRS, 0.55);
      assert.ok(into > 0 && out > 0 && big > 0, `house ${h.n}, place ${k}: ${into} ${out} ${big}`);
      longest = Math.max(longest, into, out);
    });
    assert.ok(House.furniture(h.plan, 1).length > 12, 'upstairs is furnished');
  }
  assert.ok(longest < 30, `${longest} s`);
});

test('the floor upstairs carries, hides and stops bullets; the opening above the stairs does not', () => {
  const g = game();
  for (const h of houses) {
    g.indoors.build(h, 1);
    const s = h.stairs, [tx, ty] = House.top(s).map(cm), [fx, fy] = House.foot(s).map(cm), k = C.KERB;
    assert.equal(g.indoors.floor(tx, ty, UPSTAIRS), UPSTAIRS);
    assert.equal(g.indoors.floor(fx, fy, k), k);
    assert.ok(Math.abs(g.indoors.floor(cm(s.x), cm(s.y), k) - k - 1.7) < 1e-9, 'half way up');
    const up = g.walls.ray(tx, ty, UPSTAIRS + 1.5, 0, 0, 1, 50), down = g.walls.ray(tx, ty, UPSTAIRS + 1.5, 0, 0, -1, 50);
    assert.ok(Math.abs(up.t - 1.66) < 0.01 && Math.abs(down.t - 1.5) < 0.01, `ceiling ${up.t} and floor ${down.t} upstairs`);
    assert.ok(!g.walls.sees(tx, ty, UPSTAIRS + 1.5, tx, ty, k + 1.5), 'not through the floor');
    assert.ok(g.walls.sees(tx, ty, UPSTAIRS + 1.6, fx, fy, k + 1.5), 'down the stairs');
    // The walls have openings where windows are, and nowhere else.
    for (const [ox, oy] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) for (const up of [2.2, 2.9]) {
      const open = House.paneAt(h.plan, 1, oy ? 1 : 0, 0, up * 100) >= 0, at = d => [h.x + ox * (h.plan.sx / 200 + d), h.y + oy * (h.plan.sy / 200 + d), UPSTAIRS + up];
      assert.equal(g.walls.sees(...at(0.05), ...at(-0.295)), open, `house ${h.n}, floor ${1}, ${ox} ${oy} at ${up}`);
    }
  }
});

test('the player walks up, takes what lies there, and is on that floor; who hunts them comes after', () => {
  for (const mode of ['police', 'zombies', 'royale']) {
    const g = game(mode === 'zombies' ? {zombies: true} : mode === 'royale' ? {rivals: 100, level: 5, place: 'city', lesson: 99} : {}), p = g.player, h = houses.find(q => q.kind === 1 && q.doors.length === 2), s = h.stairs, d = h.doors[0];
    h.home = h.home || new House.Home(h.plan);
    const walkTo = (x, y, z, most) => {
      for (let n = 0; n < most * 30; ++n) {
        if (Math.hypot(x - p.x, y - p.y) < 0.4 && Math.abs(p.z - z) < 0.3) return true;
        const [a, b] = g.indoors.way(p.x, p.y, x, y, p.z, z);
        p.health = p.maxHealth = 1e6;
        if (mode === 'zombies') g.streets.walkers = []; // they come into houses too, and would stand in the way of somebody who does not shoot
        g.update(1 / 30, {...STILL, forward: 1, yaw: Math.atan2(b - p.y, a - p.x)});
        assert.ok(p.z > 0 && p.z < UPSTAIRS + 0.05 && Math.abs(p.z - g.indoors.floor(p.x, p.y, p.foot)) < 0.2, `feet at ${p.z}`);
      }
      return false;
    };
    Object.assign(p, {x: cm(d.outside[0]), y: cm(d.outside[1]), z: C.KERB});
    const [a, b] = h.home.on(1).lie[0].map(cm);
    g.things.push({kind: 'ammo', weapon: 1, amount: 30, x: a, y: b, z: UPSTAIRS});
    assert.ok(walkTo(a, b, UPSTAIRS, 25), `${mode}: up the stairs`);
    g.things.push({kind: 'ammo', weapon: 2, amount: 8, x: a, y: b, z: C.KERB}); // below the feet, on the other floor
    for (let n = 0; n < 10; ++n) g.update(1 / 30, STILL);
    assert.ok(!g.things.some(t => t.weapon === 1 && t.x === a && t.y === b) && g.things.some(t => t.weapon === 2 && t.x === a && t.y === b), 'only what lies on this floor');
    assert.ok(g.cam.z > UPSTAIRS + 0.2 && g.cam.z < UPSTAIRS + 3.16 && House.contains(h.plan, [g.cam.x * 100, g.cam.y * 100]), 'so does the camera');
    if (mode === 'royale') {
      const m = g.royale.bodies[0], r = g.royale.match.rivals[m.rival];
      Object.assign(m, {x: cm(d.outside[0]), y: cm(d.outside[1])});
      let least = 9;
      for (let n = 0; n < 30 * 20 && least > 1.6; ++n) { r.held = true; r.target = -2; g.time += 1 / 30; m.hunting = true; const same = p.z; g.walk(m, p.x, p.y, 1 / 30, 5, true, same); g.indoors.stand(m, 1 / 30); if (Math.abs(m.z - p.z) < 0.5) least = Math.min(least, Math.hypot(m.x - p.x, m.y - p.y)); }
      assert.ok(least <= 1.6, `a rival, ${least} m away`);
    } else if (mode === 'zombies') {
      const m = g.streets.makeZombie(cm(d.outside[0]), cm(d.outside[1]), 1, 0, zombieSkill(1, 5));
      Object.assign(m, {street: true, wild: true, z: C.KERB, base: [m.x, m.y], goal: [m.x, m.y]});
      g.streets.walkers = [m];
      g.streets.notice(m, p.x, p.y);
      let least = 9;
      p.health = 1e6;
      for (let n = 0; n < 30 * 30 && least > 1.6; ++n) { g.time += 1 / 30; m.lastSeen = g.time; g.streets.think(m, 1 / 30); if (Math.abs(m.z - p.z) < 0.5) least = Math.min(least, Math.hypot(m.x - p.x, m.y - p.y)); }
      assert.ok(least <= 1.6, `a zombie, ${least} m away`);
    } else {
      const cop = new Person(cm(d.outside[0]) + d.ox * 3, cm(d.outside[1]) + d.oy * 3, true);
      Object.assign(cop, {engaged: true, block: C.blockOf(h.x, h.y)});
      g.traffic.people.push(cop);
      let least = 9;
      for (let n = 0; n < 30 * 20 && least > 1.4; ++n) { g.traffic.level = 1; g.time += 1 / 30; g.traffic.chase(cop, 1 / 30); g.indoors.stand(cop, 1 / 30); if (Math.abs(cop.z - p.z) < 0.5) least = Math.min(least, Math.hypot(cop.x - p.x, cop.y - p.y)); }
      assert.ok(least <= 1.4, `an officer, ${least} m away`);
      // An officer on the floor below does not arrest anybody.
      Object.assign(cop, {x: p.x, y: p.y, z: C.KERB});
      g.traffic.arrest = 0;
      p.speed = 0;
      g.traffic.people = [cop];
      g.traffic.hold(0.5);
      assert.equal(g.traffic.arrest, 0);
      cop.z = p.z;
      g.traffic.hold(0.5);
      assert.ok(g.traffic.arrest > 0);
      g.traffic.clear(false);
      g.traffic.people = [];
      assert.ok(walkTo(cm(d.outside[0]), cm(d.outside[1]), C.KERB, 25), 'and down again');
    }
  }
});

test('whoever goes round the houses of a block, or into the next one, arrives; also at somebody who leans on a wall', () => {
  const g = game(), random = new Rng(77), lost = [];
  const beside = (h, more) => {
    const side = random.range(4), u = random.unit() - 0.5, s = side % 2 ? 1 : -1;
    return side < 2 ? [h.x + s * (h.sx / 2 + more), h.y + u * h.sy] : [h.x + u * h.sx, h.y + s * (h.sy / 2 + more)];
  };
  let walks = 0;
  for (const h of houses) for (const o of houses) {
    const [a, b] = C.blockOf(h.x, h.y), [c, d] = C.blockOf(o.x, o.y);
    if (Math.abs(a - c) + Math.abs(b - d) > 1) continue;
    const from = beside(h, 0.5 + random.unit() * 2), to = beside(o, random.unit() < 0.5 ? 0.35 : 0.5 + random.unit() * 2);
    if (g.indoors.at(...from, 0.34) || g.indoors.at(...to, 0.34)) continue;
    ++walks;
    if (go(g, ...from, ...to) < 0) lost.push([...from, ...to].map(v => v.toFixed(2)).join(' '));
  }
  assert.ok(walks > 1500, `${walks} walks`);
  assert.deepEqual(lost, []);
});

test('the camera comes in with the player and goes out with them', () => {
  const g = game();
  for (const h of houses) for (const d of h.doors) {
    const at = out => [d.x + d.ox * out, d.y + d.oy * out], near = (a, b) => Math.abs(a - b) < 1e-6;
    assert.ok(near(House.eyeShare(h.plan, at(-330), at(50)) * 380, 280) && near(House.eyeShare(h.plan, at(150), at(-230)) * 380, 130), 'on the side of the player');
    assert.ok(near(House.eyeShare(h.plan, at(-40), at(340)) * 380, 110) && House.eyeShare(h.plan, at(110), at(490)) === 1 && House.eyeShare(h.plan, at(-440), at(-60)) === 1, 'not too close, and not without a wall');
  }
  // In the game: three metres behind a door, looking into the room.
  const h = houses[7], d = h.doors[0], p = g.player;
  Object.assign(p, {x: cm(d.x - d.ox * 300), y: cm(d.y - d.oy * 300), yaw: Math.atan2(-d.oy, -d.ox), pitch: 0});
  for (let k = 0; k < 30; ++k) g.update(0.03, {...STILL});
  assert.ok(House.contains({...h.plan, sx: h.plan.sx - 80, sy: h.plan.sy - 80}, [g.cam.x * 100, g.cam.y * 100]), 'the camera is in the room');
});

test('walls, ceiling and furniture stop bullets, eyes and the camera; the door does not', () => {
  const g = game();
  for (const h of houses) {
    const d = h.doors[0], [x, y] = d.outside.map(cm), [a, b] = d.inside.map(cm);
    assert.ok(g.walls.sees(x, y, 1.5, a, b, 1.5), 'through the door');
    assert.ok(!g.walls.sees(x, y, 3.0, a, b, 3.0), 'not above the door');
    assert.ok(!g.walls.sees(x, y, 1.5, h.x, h.y, 5), 'not through the ceiling');
    const up = g.walls.ray(a, b, 1.5, 0, 0, 1, 50);
    assert.ok(Math.abs(up.t + 1.5 - C.KERB - House.CEILING / 100) < 0.01, 'the ceiling');
    const back = r => [h.x - d.ox * (h.sx / 2 + r), h.y - d.oy * (h.sy / 2 + r)], side = d.oy ? 1 : 0;
    assert.ok(!g.walls.sees(h.x, h.y, 2.8, ...back(1), 2.8), 'the wall behind is closed above the window');
    if (!h.doors.some(q => q.side === side && q !== d)) assert.equal(g.walls.sees(...back(0.05), 2.5, ...back(-0.295), 2.5), House.paneAt(h.plan, 0, side, 0, 235) >= 0, 'a window is not');
  }
});

test('things lie in the houses close by, are found once and are put down again later', () => {
  const g = game(), p = g.player, h = houses.find(q => q.doors.length === 2 && q.kind === 0);
  Object.assign(p, {x: cm(h.doors[0].outside[0]), y: cm(h.doors[0].outside[1])});
  g.indoors.state[h.n].round = 0;
  g.indoors.update(1);
  const near = houses.filter(q => Math.hypot(q.x - p.x, q.y - p.y) < 45), lying = () => g.things.filter(t => t.indoors && !t.gone).length + g.clothes.list.filter(t => t.indoors && !t.gone).length;
  assert.ok(lying() >= near.length, `${lying()} things in ${near.length} houses`);
  const s = g.indoors.state[h.n], first = s.things.findIndex(Boolean), t = s.things[first];
  assert.ok(t);
  const before = lying();
  t.gone = true;
  g.things = g.things.filter(q => !q.gone);
  g.indoors.update(1);
  assert.equal(lying(), before - 1);
  // Away and back: what was taken stays away, for some minutes.
  const back = [p.x, p.y];
  Object.assign(p, {x: p.x + (p.x > C.CX ? -200 : 200)});
  g.indoors.update(1);
  g.things = g.things.filter(q => !q.gone); g.clothes.list = g.clothes.list.filter(q => !q.gone);
  Object.assign(p, {x: back[0], y: back[1]});
  g.indoors.update(1);
  assert.equal(s.things[first], null);
  Object.assign(p, {x: p.x + (p.x > C.CX ? -200 : 200)});
  g.indoors.update(1);
  g.time += House.REFILL + 1;
  Object.assign(p, {x: back[0], y: back[1]});
  const round = s.round;
  g.indoors.update(1);
  assert.equal(s.round, round + 1, 'filled again');
});

test('explorer mode: only clothes, money and what is good for the way; the harder, the emptier', () => {
  const count = (armed, royale, level) => houses.reduce((n, h) => n + [0, 1, 2].filter(k => { const l = House.lootAt(h.plan, k, 0, armed, royale, level); if (l && !armed) assert.ok(l.what === 'clothes' || l.what === 'cash' || (l.what === 'good' && l.good >= 3)); if (royale) assert.ok(!l || (l.what !== 'cash' && l.what !== 'good')); return l; }).length, 0) / houses.length / 3;
  const [explorer, easy, hard, royale] = [count(false, false, 0), count(true, false, 0), count(true, false, 39), count(true, true, 0)];
  assert.ok(explorer > 0.2 && easy > hard && royale > easy && hard > 0.15, [explorer, easy, hard, royale].join(' '));
});

test('the player walks through the door, and it opens', () => {
  const g = game(), p = g.player, h = houses.find(q => q.doors.length === 2), d = h.doors[0];
  Object.assign(p, {x: cm(d.outside[0]) + d.ox * 1.2, y: cm(d.outside[1]) + d.oy * 1.2, yaw: Math.atan2(-d.oy, -d.ox)});
  g.streets.walkers.length = 0;
  g.streets.fill = () => {}; // nobody else comes to the door
  let behind = 0;
  for (let n = 0; n < 90; ++n) {
    g.update(1 / 30, {...STILL, forward: 1, yaw: p.yaw});
    const out = o => (o.x - cm(d.x)) * d.ox + (o.y - cm(d.y)) * d.oy;
    if (out(p) < 0 && out(g.cam) > -0.3) { ++behind; assert.ok(g.indoors.state[h.n].doors[0] > 0.95, 'the door does not shut in front of the camera'); }
    if (out(p) < -2.7) assert.ok(out(g.cam) < -0.3, `the frame of the door does not hide the room (${out(g.cam)})`);
  }
  assert.ok(behind > 0, 'the camera comes in after the player');
  assert.equal(g.indoors.at(p.x, p.y), h, 'inside');
  for (let n = 0; n < 90; ++n) g.update(1 / 30, {...STILL, forward: n < 30 ? 1 : 0, yaw: p.yaw});
  assert.equal(g.indoors.state[h.n].doors[0], 0, 'and shuts when both are in');
  assert.ok(g.cam.z < C.KERB + House.CEILING / 100, 'the camera stays below the ceiling');
  assert.ok(g.events.some(e => e.type === 'shopDoor' || e.name === 'shopDoor' || e[0] === 'shopDoor'), 'the door is heard');
});

test('the police follow into a house, and cars stay outside', () => {
  const g = game(), p = g.player, h = houses.find(q => q.doors.length === 2 && q.kind === 0);
  h.home = h.home || new House.Home(h.plan);
  const [a, b] = h.home.on(0).lie[0].map(cm), d = h.doors[0];
  Object.assign(p, {x: a, y: b});
  const cop = new Person(cm(d.outside[0]) + d.ox * 3 + d.oy * 9, cm(d.outside[1]) + d.oy * 3 + d.ox * 9, true);
  Object.assign(cop, {engaged: true, block: C.blockOf(h.x, h.y)});
  g.traffic.people.push(cop);
  g.traffic.level = 1;
  let least = Infinity;
  for (let n = 0; n < 30 * 14 && least > 1.4; ++n) { g.traffic.level = 1; g.time += 1 / 30; g.traffic.chase(cop, 1 / 30); least = Math.min(least, Math.hypot(cop.x - p.x, cop.y - p.y)); }
  assert.ok(least <= 1.4 && g.indoors.at(cop.x, cop.y) === h, `${least} m away`);
});

test('a car that drives at a house or its door is stopped', () => {
  const g = game(), h = houses.find(q => q.doors.length === 2), c = g.traffic.cars[0];
  for (const d of h.doors) {
    Object.assign(c, {x: cm(d.x) + d.ox * 5, y: cm(d.y) + d.oy * 5, yaw: Math.atan2(-d.oy, -d.ox), player: true});
    for (let n = 0; n < 40; ++n) { c.x -= d.ox * 0.4; c.y -= d.oy * 0.4; g.traffic.collide(); }
    assert.ok(Math.abs(c.x - h.x) > h.sx / 2 || Math.abs(c.y - h.y) > h.sy / 2, 'the car is outside');
  }
});
