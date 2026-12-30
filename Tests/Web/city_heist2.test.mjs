// The side quest between two vaults. A file of its own, so that it runs beside the other tests.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game} from '../../site/play/game.mjs';
import {HEIST} from '../../site/play/data.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};

test('side quest: a robbery between two vaults, at a time, a place and with machines that chance decides', () => {
  const places = new Set(), crews = new Set(), waits = new Set();
  let came = 0;
  const N = 24;
  for (let k = 0; k < N; ++k) {
    const g = new Game({level: 5, seed: 4 + k, place: 'gate', lesson: 99});
    g.heist.quest.left = 1e3; // no other one is due
    g.begin();
    g.update(1 / 30, STILL);
    assert.ok(!g.heist.quest.between);
    Object.assign(g.player, {x: -2.5, maxHealth: 1e6, health: 1e6}); // out of the gate with the coin, the machines behind
    g.secure();
    const start = g.time;
    for (let t = 0; t < 45 && !g.heist.offered; t += 1 / 30) { g.update(1 / 30, STILL); if (g.time - start < 9.5) assert.ok(!g.heist.offered, 'not over the result'); }
    if (!g.heist.offered) continue;
    ++came;
    const s = g.heist.spot, far = Math.hypot(s.x - g.player.x, s.y - g.player.y);
    assert.ok(far >= HEIST.near - 1 && far <= HEIST.far + 1);
    waits.add(Math.round(g.time - start));
    places.add(`${s.x} ${s.y}`);
    crews.add(g.heist.crew.map(m => m.type).join());
    g.player.x = 2; // into the next maze: that is a no
    g.update(1 / 30, STILL);
    assert.ok(!g.heist.offered && !g.heist.quest.between);
  }
  console.log(`  between two vaults: ${came} of ${N}, ${places.size} places, ${crews.size} crews, after ${Math.min(...waits)} to ${Math.max(...waits)} s`);
  assert.ok(Math.max(...waits) < 25, 'before the player has gone into the next vault');
  assert.ok(came >= N * 0.35 && came < N && places.size > came / 3 && crews.size > 2);
});
