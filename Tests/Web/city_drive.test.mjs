// An automatic driver goes through the city of the browser edition. A file of its own, so that it runs beside the other tests.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as C from '../../site/play/city.mjs';
import {Game} from '../../site/play/game.mjs';
import {Car, steerTowards, throttleFor} from '../../site/play/traffic.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};

/** Walks to a car, drives to the gate along the streets. */
function drive(game, seconds) {
  const p = game.player, input = {...STILL}, all = [], dt = 1 / 60;
  let way = null, at = 0, back = 0, slow = 0;
  for (let t = 0; t < seconds; t += dt) {
    Object.assign(input, {forward: 0, right: 0, use: false, sprint: true, brake: false, yaw: p.yaw});
    if (!p.car) {
      if (p.x > -30 && way) return {all, t};
      const car = game.traffic.cars.filter(c => !c.driver).sort((a, b) => Math.hypot(a.x - p.x, a.y - p.y) - Math.hypot(b.x - p.x, b.y - p.y))[0], d = Math.hypot(car.x - p.x, car.y - p.y);
      const [ax, ay] = game.indoors.way(p.x, p.y, car.x, car.y); // round the houses, not into them
      input.yaw = Math.atan2(ay - p.y, ax - p.x);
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
  const car = new Car(0, 0, 0, false, 0);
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
