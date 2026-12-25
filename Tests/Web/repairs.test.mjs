// What was broken in 1.0.8 and has to stay repaired.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game, LESSONS} from '../../site/play/game.mjs';
import {Renderer} from '../../site/play/render.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};

test('the SMG fires as fast at 30 pictures per second as at 144', () => {
  for (const hz of [30, 60, 144]) {
    const g = new Game({level: 0, seed: 3, vault: 1, place: 'city', lesson: LESSONS.length}), input = {...STILL, fire: true};
    g.machines = [];
    g.player.owned[1] = true;
    g.select(1);
    g.player.ammo[1] = {mag: 1000, reserve: 0};
    for (let k = 0; k < hz; ++k) { g.player.health = 150; g.update(1 / hz, input); }
    const before = g.player.ammo[1].mag;
    for (let k = 0; k < hz * 3; ++k) { g.player.health = 150; g.update(1 / hz, input); }
    const rate = (before - g.player.ammo[1].mag) / 3;
    assert.ok(Math.abs(rate - 1 / 0.075) < 0.7, `${rate.toFixed(1)} shots per second at ${hz} Hz`);
  }
});

test('explorer mode right after a finished vault: the old crew is gone, the next vault opens', () => {
  const g = new Game({level: 5, seed: 3, vault: 1, place: 'gate', lesson: LESSONS.length});
  g.state = 'escaping';
  g.secure();
  assert.ok(g.machines.length > 0);
  g.setMode(true, false);
  assert.equal(g.machines.length + g.alive, 0);
  g.player.x = -9;
  for (let k = 0; k < 400; ++k) g.update(0.02, STILL);
  assert.equal(g.vault, 2);
  assert.equal(g.machines.length, 0);
  assert.equal(g.player.health, g.player.maxHealth);
});

test('BATTLE ROYALE: who is out hears nothing more about the match', () => {
  const g = new Game({level: 5, seed: 3, vault: 1, rivals: 50, lesson: LESSONS.length});
  g.update(0.05, STILL);
  g.hurtPlayer(1e6, {x: 0, y: 0});
  g.update(0.05, STILL);
  assert.ok(g.royale.over);
  g.events.length = 0;
  for (const what of ['closes', 'ten', 'last']) g.royale.happened({what, who: 0, whom: 0});
  assert.deepEqual(g.events, []);
});

test('a browser that limits the pictures keeps the sharp picture, a slow graphics card gets fewer dots', () => {
  const run = (cost, limit, seconds) => {
    const r = {scale: 1, slow: 0, frames: 0, good: 0, low: false};
    for (let t = 0; t < seconds;) { const s = Math.max(limit, cost(r.scale)); t += s; Renderer.prototype.adapt.call(r, s); }
    return r;
  };
  const limited = run(() => 0.004, 1 / 30, 60);
  assert.equal(limited.scale, 1);
  assert.ok(!limited.low);
  assert.ok(run(s => 0.05 * s * s, 1 / 60, 60).scale < 0.75, 'fewer dots');
  assert.equal(run(s => 0.2 * s * s, 1 / 60, 60).scale, 0.5);
  assert.equal(run(() => 0.004, 1 / 60, 60).scale, 1);
});
