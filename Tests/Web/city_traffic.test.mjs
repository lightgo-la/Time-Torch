// Ten minutes of traffic. A file of its own, so that it runs beside the other tests.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game} from '../../site/play/game.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};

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
    for (const o of T.people) for (const b of game.walls.near(o.x, o.y)) assert.ok(b.low > 1.9 || !(o.x > b.x0 && o.x < b.x1 && o.y > b.y0 && o.y < b.y1), 'nobody stands in a wall');
  }
  const share = (performance.now() - start) / 600000, mean = moved / samples;
  console.log(`  mean speed ${(mean * 3.6).toFixed(0)} km/h, longest stop ${Math.max(...stands.values())} s, ${(share * 100).toFixed(1)}% of one core`);
  assert.ok(T.cars.filter(c => c.driver && !c.police).length >= 20 && T.people.length >= 45);
  assert.ok(mean > 3 && share < 1, 'faster than real time, also on a slow computer that does other things');
});
