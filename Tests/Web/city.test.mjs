// The city of the browser edition: equal rules as in C++, and an automatic driver goes through it.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import * as C from '../../site/play/city.mjs';
import {Game} from '../../site/play/game.mjs';
import {Car, steerTowards, throttleFor} from '../../site/play/traffic.mjs';

const golden = JSON.parse(fs.readFileSync(new URL('city.json', import.meta.url)));
const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
class Hash {
  h = 2166136261;
  add(...numbers) { for (const v of numbers) for (let k = 0; k < 4; ++k) this.h = Math.imul(this.h ^ (v >>> (8 * k) & 255), 16777619); return this; }
  at(p) { return this.add(Math.floor((p[0] - C.CX) * 100 + 0.5 + 1e-6), Math.floor(p[1] * 100 + 0.5 + 1e-6)); }
  get value() { return this.h >>> 0; }
}

test('streets, signals, routes, blocks and the rules of the police equal the C++ version', () => {
  const lanes = new Hash(), ways = new Hash(), signals = new Hash(), blocks = new Hash(), roads = new Hash(), numbers = new Hash(), crimes = new Hash();
  for (let i = 0; i < C.LINES; ++i) for (let j = 0; j < C.LINES; ++j) {
    const n = C.node(i, j);
    lanes.at([C.nodeX(n), C.nodeY(n)]);
    for (let d = 0; d < 4; ++d) {
      const b = C.step(n, d);
      if (b < 0) continue;
      lanes.at(C.lanePoint(n, b, 0.3, C.PARK)).at(C.entryPoint(n, b)).at(C.exitPoint(n, d)).add(...C.exits(b, d));
      for (let t = 0; t < 40; ++t) signals.add(C.signal(n, d, t * 0.7));
    }
    for (const p of C.waypoints(n, C.node((i * 5 + j) % C.LINES, (j * 7 + 3) % C.LINES))) ways.at(p);
  }
  for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) { C.blockLoop(i, j).forEach(p => blocks.at(p)); numbers.add(C.hash(i, j, 77), C.hash(i * 2 + 1, j * 2, 1337)); }
  for (let x = -260; x <= 260; x += 7) for (let y = -260; y <= 260; y += 3) roads.add(C.onRoad(x + C.CX, y) ? 1 : 0);
  for (let level = 0; level <= C.MAX_WANTED; ++level) {
    for (const crime of ['shots', 'assault', 'murder', 'carjack', 'hitPerson', 'copAssault', 'copKilled']) for (const seen of [false, true]) crimes.add(C.applyCrime(level, crime, seen));
    crimes.add(C.evadeSeconds(level), C.quota(level).officers, C.quota(level).cars);
  }
  for (const [name, h] of Object.entries({lanes, ways, signals, blocks, roads, numbers, crimes})) assert.equal(h.value, golden[name], name);
});

test('the city is built: houses, parks, trees, signals, and nothing solid stands on a lane', () => {
  const city = C.cityPlan();
  assert.ok(city.buildings.length > 200 && city.parks.length >= 3 && city.trees.length > 500 && city.signs.length > 300);
  for (const b of city.solids) if (C.inCity((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2)) assert.ok(!C.onRoad((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2), JSON.stringify(b));
});

/** Walks to a car, drives to the gate along the streets. */
function drive(game, seconds) {
  const p = game.player, input = {...STILL}, all = [], dt = 1 / 60;
  let way = null, at = 0, back = 0, slow = 0;
  for (let t = 0; t < seconds; t += dt) {
    Object.assign(input, {forward: 0, right: 0, use: false, sprint: true, brake: false, yaw: p.yaw});
    if (!p.car) {
      if (p.x > -30 && way) return {all, t};
      const car = game.traffic.cars.filter(c => !c.driver).sort((a, b) => Math.hypot(a.x - p.x, a.y - p.y) - Math.hypot(b.x - p.x, b.y - p.y))[0], d = Math.hypot(car.x - p.x, car.y - p.y);
      input.yaw = Math.atan2(car.y - p.y, car.x - p.x);
      if (d > 3.5) input.forward = 1; else input.use = Math.round(t * 10) % 2 === 0;
    } else {
      const c = p.car;
      if (!way) { way = C.waypoints(C.nearestNode(c.x + Math.cos(c.yaw) * 24, c.y + Math.sin(c.yaw) * 24), C.node(8, 4)); way.push([-19.5, 0]); at = 0; }
      while (at < way.length - 1 && Math.hypot(way[at][0] - c.x, way[at][1] - c.y) < 5) ++at;
      const [x, y] = way[at], d = Math.hypot(x - c.x, y - c.y), steer = steerTowards(c, x, y), jam = game.traffic.probe(c, 14, false);
      if (at === way.length - 1 && d < 6) { input.brake = true; input.use = c.fast < 1 && Math.round(t * 10) % 2 === 0; }
      else {
        slow = c.fast < 0.5 ? slow + dt : 0;
        if (slow > 4) { back = 1.5; slow = 0; }
        back -= dt;
        input.forward = back > 0 ? -0.8 : throttleFor(Math.min(d < 16 || Math.abs(steer) > 0.4 ? 6 : 15, jam ? Math.max(0, jam.d - 2) : 99), c.speed);
        input.right = back > 0 ? -steer : steer;
      }
    }
    game.update(dt, input);
    for (const v of [p.x, p.y, game.cam.x, game.cam.z]) assert.ok(Number.isFinite(v));
    all.push(...game.events.splice(0));
  }
  return {all, t: seconds};
}

test('from the start in the city to the gate by car', () => {
  const times = [];
  for (let k = 0; k < 8; ++k) {
    const game = new Game({level: 5, seed: 100 + k, place: 'city', explorer: k % 2 === 1});
    assert.ok(C.inCity(game.player.x, game.player.y) && !C.onRoad(game.player.x, game.player.y));
    const {t} = drive(game, 240);
    assert.ok(game.player.x > -32 && !game.player.car, `run ${k} ends at ${game.player.x.toFixed(0)}, ${game.player.y.toFixed(0)}`);
    assert.equal(game.lesson, 3, 'walked, ran and drove; the torch was never lit');
    times.push(t);
  }
  console.log(`  ${times.map(t => t.toFixed(0)).join(', ')} s`);
});

test('a car: top speed, brakes and a turn like the specification of the Windows version', () => {
  const car = new Car(0, 0, 0, false);
  car.brake = false; car.throttle = 1;
  for (let k = 0; k < 60 * 30; ++k) car.drive(1 / 60);
  assert.ok(car.fast > 35 && car.fast < 45, `${car.fast} m/s`);
  car.throttle = -1;
  let way = car.x;
  const from = car.fast;
  while (car.speed > 0.9) car.drive(1 / 60);
  way = car.x - way;
  assert.ok(way < from * from / 2 / 11 && way > from * from / 2 / 20, `${way} m to stop`);
  Object.assign(car, {x: 0, y: 0, yaw: 0, vx: 8, vy: 0, spin: 0, steer: 0, wheel: 1});
  for (let k = 0; k < 60; ++k) { car.throttle = throttleFor(8, car.speed); car.drive(1 / 60); }
  assert.ok(car.yaw > 0.6 && car.y > 1 && Math.abs(car.yaw) < 3, `right turn ${car.yaw}`);
});

test('ten minutes of traffic: it keeps moving, nobody stands in a wall, it costs little', () => {
  const game = new Game({level: 5, seed: 3, place: 'city'}), T = game.traffic, start = performance.now(), stands = new Map();
  let moved = 0, samples = 0, passes = 0;
  for (let k = 0; k < 60 * 600; ++k) {
    game.update(1 / 60, STILL);
    game.events.length = 0;
    if (k % 60) continue;
    for (const c of T.cars) {
      assert.ok(Number.isFinite(c.x + c.y + c.yaw + c.vx));
      if (!c.driver) continue;
      ++samples;
      moved += c.fast;
      passes += !!c.pass;
      stands.set(c, c.fast < 0.3 ? (stands.get(c) || 0) + 1 : 0);
    }
    for (const o of T.people) for (const b of game.walls.near(o.x, o.y)) assert.ok(!(o.x > b.x0 && o.x < b.x1 && o.y > b.y0 && o.y < b.y1), 'nobody stands in a wall');
  }
  const share = (performance.now() - start) / 600000, mean = moved / samples;
  console.log(`  mean speed ${(mean * 3.6).toFixed(0)} km/h, longest stop ${Math.max(...stands.values())} s, ${(share * 100).toFixed(1)}% of one core`);
  assert.ok(T.cars.filter(c => c.driver && !c.police).length >= 20 && T.people.length >= 45);
  assert.ok(mean > 3 && share < 0.2);
});

test('police: shots are reported, they come, a standing player is arrested and wakes up at the station', () => {
  const game = new Game({level: 5, seed: 3, place: 'city'}), T = game.traffic, p = game.player, all = [];
  Object.assign(T.people.find(o => !o.cop), {x: p.x + 6, y: p.y}); // a witness; waiting for one to come by could take for ever
  game.update(1 / 60, {...STILL, pitch: 0.4, fire: true});
  assert.equal(T.level, 1);
  assert.ok(T.people.some(o => o.state === 'flee'));
  let t = 0;
  for (; t < 240 && !all.some(e => e.type === 'arrested'); t += 1 / 60) { game.update(1 / 60, STILL); all.push(...game.events.splice(0)); if (!T.level) { T.report('shots', p.x, p.y); if (!T.level) T.level = 1; T.seenAt = game.time; } }
  assert.ok(all.some(e => e.type === 'arrested'), 'arrested');
  for (let k = 0; k < 60 * 4; ++k) game.update(1 / 60, STILL);
  assert.ok(T.level === 0 && Math.hypot(p.x - C.STATION_DOOR[0], p.y - C.STATION_DOOR[1]) < 3 && p.health === p.maxHealth);
});

test('police shoot from level 2 on; who goes down in the city wakes up at the hospital', () => {
  const game = new Game({level: 5, seed: 3, place: 'city'}), T = game.traffic, p = game.player;
  T.level = 3; T.seenAt = 0;
  let hurt = 0;
  for (let t = 0; t < 400 && !p.dead; t += 1 / 60) { T.seenAt = game.time; T.arrest = 0; game.update(1 / 60, STILL); hurt += game.events.splice(0).filter(e => e.type === 'hurt').length; }
  assert.ok(p.dead && hurt > 5, `${hurt} hits`);
  for (let k = 0; k < 60 * 4; ++k) game.update(1 / 60, STILL);
  assert.ok(Math.hypot(p.x - C.HOSPITAL_DOOR[0], p.y - C.HOSPITAL_DOOR[1]) < 3 && !p.dead && game.rewinds === 0);
});

test('hiding ends the chase; explorer mode has no police and hurts nobody', () => {
  const game = new Game({level: 5, seed: 4, place: 'city'}), T = game.traffic;
  T.level = 1; T.seenAt = game.time;
  T.people = []; T.cars = T.cars.filter(c => !c.driver); T.keep = T.force = 1e9; // nobody comes after
  game.player.x = C.SOUTH + 5;
  for (let k = 0; k < 60 * 14 && T.level; ++k) game.update(1 / 60, STILL);
  assert.equal(T.level, 0);
  const calm = new Game({level: 5, seed: 4, place: 'city', explorer: true}), o = calm.traffic.people[0], car = calm.traffic.cars[0];
  calm.traffic.take(car);
  Object.assign(car, {x: o.x - 4, y: o.y, yaw: 0, vx: 14, vy: 0});
  for (let k = 0; k < 60; ++k) calm.update(1 / 60, {...STILL, forward: 1});
  assert.ok(!o.down && o.health === 100 && calm.traffic.level === 0);
  assert.ok(calm.traffic.cars.every(c => !c.driver || (calm.player.x = c.x, calm.player.y = c.y, calm.player.car = null, calm.traffic.nearest() !== c)), 'cars with a driver are not taken');
});

test('a passer-by who is hit lies down and gets up again', () => {
  const game = new Game({level: 5, seed: 4, place: 'city'}), T = game.traffic, o = T.people.find(q => !q.cop);
  T.hurt(o, 500, o.x - 1, o.y, true, false);
  assert.ok(o.down > 3 && T.people.includes(o));
  for (let k = 0; k < 60 * 6; ++k) game.update(1 / 60, STILL);
  assert.ok(T.people.includes(o) && !o.down && o.health === 100);
});
