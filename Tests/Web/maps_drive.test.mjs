// Life on the other maps: traffic keeps moving without the closed streets, and an automatic driver finds the way to the gate.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as C from '../../site/play/city.mjs';
import {MAPS} from '../../site/play/maps.mjs';
import {Game} from '../../site/play/game.mjs';
import {steerTowards, throttleFor} from '../../site/play/traffic.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
const others = MAPS.map((m, k) => k).slice(1);

test('traffic, people and police on every map for a minute and a half', () => {
  for (const k of others) {
    C.useMap(k);
    const game = new Game({level: 5, seed: 3 + k, place: 'city'}), T = game.traffic, stands = new Map(), note = MAPS[k].name;
    let moved = 0, samples = 0;
    for (let f = 0; f < 60 * 90; ++f) {
      game.update(1 / 60, STILL);
      game.events.length = 0;
      if (f % 60) continue;
      for (const c of T.cars) {
        assert.ok(Number.isFinite(c.x + c.y + c.yaw + c.vx), note);
        if (!c.driver) continue;
        ++samples; moved += c.fast;
        stands.set(c, c.fast < 0.3 ? (stands.get(c) || 0) + 1 : 0);
        for (const n of [c.from, c.to]) assert.ok(C.arms(C.nodeI(n), C.nodeJ(n)) > 0, `${note}: a car wants to a crossing without streets`);
        const way = C.cityPlan().ways.find(w => c.x > w.x0 + 1.5 && c.x < w.x1 - 1.5 && c.y > w.y0 + 1.5 && c.y < w.y1 - 1.5);
        assert.ok(!way, `${note}: a car on a street that is closed, ${JSON.stringify(way)}`);
      }
      for (const o of T.people) for (const b of game.walls.near(o.x, o.y)) assert.ok(b.low > 1.9 || !(o.x > b.x0 && o.x < b.x1 && o.y > b.y0 && o.y < b.y1), `${note}: somebody stands in a wall`);
    }
    const mean = moved / samples;
    console.log(`  ${note}: ${(mean * 3.6).toFixed(0)} km/h, longest stop ${Math.max(...stands.values())} s, ${T.people.length} people`);
    assert.ok(T.cars.filter(c => c.driver && !c.police).length >= 16 && T.people.length >= 40, note);
    assert.ok(mean > 2.5, `${note}: ${mean}`);
  }
  C.useMap(0);
});

/** The way to the gate without turning round in the street at once: over the crossing ahead, and from there to where the car may go on. */
function wayFrom(c) {
  const end = C.node(8, 4), ahead = C.nearestNode(c.x + Math.cos(c.yaw) * 24, c.y + Math.sin(c.yaw) * 24), here = C.nearestNode(c.x - Math.cos(c.yaw) * 24, c.y - Math.sin(c.yaw) * 24);
  if (here === ahead || ahead === end || C.dirBetween(here, ahead) < 0) return C.waypoints(ahead, end);
  const ways = C.exits(ahead, C.dirBetween(here, ahead)).map(d => ({d, n: C.step(ahead, d)})).map(({d, n}) => [C.exitPoint(ahead, d), C.entryPoint(ahead, n), ...(n === end ? [] : C.waypoints(n, end))]);
  return ways.sort((a, b) => a.length - b.length)[0];
}
/** Walks to a car, drives to the gate along the streets; as in city.test.mjs. */
function drive(game, seconds) {
  const p = game.player, input = {...STILL}, dt = 1 / 60;
  let way = null, at = 0, back = 0, slow = 0;
  for (let t = 0; t < seconds; t += dt) {
    Object.assign(input, {forward: 0, right: 0, use: false, sprint: true, brake: false, yaw: p.yaw});
    if (!p.car) {
      if (p.x > -30 && way) return t;
      const car = game.traffic.cars.filter(c => !c.driver).sort((a, b) => Math.hypot(a.x - p.x, a.y - p.y) - Math.hypot(b.x - p.x, b.y - p.y))[0], d = Math.hypot(car.x - p.x, car.y - p.y);
      const [ax, ay] = game.indoors.way(p.x, p.y, car.x, car.y);
      input.yaw = Math.atan2(ay - p.y, ax - p.x);
      if (d > 3.5) input.forward = 1; else input.use = Math.round(t * 10) % 2 === 0;
    } else {
      const c = p.car;
      if (!way) { way = wayFrom(c); way.push([-19.5, 0]); at = 0; }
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
    game.events.length = 0;
  }
  return seconds;
}
test('from the start in the city to the gate by car, on every map', () => {
  const times = [];
  for (const k of others) {
    C.useMap(k);
    const game = new Game({level: 5, seed: 100 + k, place: 'city', explorer: k % 2 === 1});
    assert.ok(C.inCity(game.player.x, game.player.y) && !C.onRoad(game.player.x, game.player.y));
    const t = drive(game, 240);
    assert.ok(game.player.x > -32 && !game.player.car, `${MAPS[k].name} ends at ${game.player.x.toFixed(0)}, ${game.player.y.toFixed(0)}`);
    times.push(t);
  }
  console.log(`  ${times.map(t => t.toFixed(0)).join(', ')} s`);
  C.useMap(0);
});

test('the battle royale and the zombies on every map: everybody begins on the ground and outside the walls', () => {
  for (const k of [0, ...others]) {
    C.useMap(k);
    for (const more of [{rivals: 300}, {zombies: true}]) {
      const game = new Game({level: 10, seed: 7 + k, place: 'city', ...more});
      for (let f = 0; f < 60 * 12; ++f) { game.update(1 / 60, STILL); game.events.length = 0; }
      for (const m of game.everyMachine) {
        assert.ok(Number.isFinite(m.x + m.y), MAPS[k].name);
        if (m.dead || !C.inCity(m.x, m.y)) continue;
        const wall = game.walls.near(m.x, m.y).find(b => !b.low && b.kind !== 'post' && m.x > b.x0 && m.x < b.x1 && m.y > b.y0 && m.y < b.y1);
        assert.ok(!wall, `${MAPS[k].name}: somebody in a wall ${JSON.stringify(wall)}`);
      }
    }
  }
  C.useMap(0);
});
