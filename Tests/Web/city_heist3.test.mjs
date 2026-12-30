// The side quest: the police alone. A file of its own, so that it runs beside the other tests.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as C from '../../site/play/city.mjs';
import {Game} from '../../site/play/game.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};

test('side quest: the police alone rarely win, and the machines hurt who comes near', () => {
  let won = 0, hurt = 0;
  const N = 12;
  for (let k = 0; k < N; ++k) {
    const g = new Game({level: 5, seed: 4 + k, place: 'city', lesson: 99});
    for (let t = 0; t < 40 && !g.heist.offered; t += 1 / 30) g.update(1 / 30, STILL);
    g.heist.answer(true);
    const s = g.heist.spot;
    const out = C.onRoad(s.x - s.ay * 6, s.y + s.ax * 6) ? 11 : -11; // across the street
    Object.assign(g.player, {x: s.x - s.ay * out, y: s.y + s.ax * out, maxHealth: 1e6, health: 1e6});
    for (let t = 0; t < 40 && g.heist.active; t += 1 / 30) g.update(1 / 30, STILL);
    hurt += 1e6 - g.player.health;
    won += g.heist.quest.stopped;
  }
  console.log(`  police alone: ${won} of ${N} in 40 s, the player loses ${(hurt / N).toFixed(0)} health`);
  assert.ok(won <= N / 2 && hurt > 0);
});
