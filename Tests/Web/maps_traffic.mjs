// Life on the other maps: traffic keeps moving without the closed streets. Used by maps_traffic1.test.mjs to maps_traffic3.test.mjs, which share the maps, so that they run at the same time.
import assert from 'node:assert/strict';
import * as C from '../../site/play/city.mjs';
import {MAPS} from '../../site/play/maps.mjs';
import {Game} from '../../site/play/game.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};

export function trafficOn(maps) {
  for (const k of maps) {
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
}
