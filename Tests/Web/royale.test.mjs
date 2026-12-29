// The battle royale: does a match in the browser game work? The rules alone are compared in royale_rules.test.mjs.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game} from '../../site/play/game.mjs';
import {ROYALE} from '../../site/play/data.mjs';
import {fourMatches} from './matches.mjs';
import {playRoyale} from './royale_bot.mjs';

test('BATTLE ROYALE in the browser: every match ends, the first levels can be won, a higher level is harder', () => {
  const places = {}, danger = {};
  for (const [level, rivals] of [[0, 50], [0, 100], [5, 50], [12, 100], [24, 50], [24, 100], [5, 200], [24, 200]]) {
    const four = fourMatches(level, rivals);
    places[`${level}/${rivals}`] = four.place;
    (danger[level] ||= []).push(four.danger);
  }
  console.log(' ', JSON.stringify(places), JSON.stringify(danger));
  assert.ok(places['0/50'] < 5 && places['0/100'] < 8, 'BEGINNER 1 is friendly');
  // The place depends on luck, even over four matches; how fast the player loses health does not.
  const mean = l => danger[l].reduce((x, y) => x + y) / danger[l].length;
  assert.ok(mean(24) > 2 * mean(0), `MASTER 5 is harder: ${mean(24).toFixed(2)} of the health per minute instead of ${mean(0).toFixed(2)}`);
});

test('BATTLE ROYALE: who looks into the houses finds weapons there', () => {
  let found = 0, inside = 0;
  for (const seed of [3, 4, 5, 6]) {
    const {game, events, result} = playRoyale({level: 5, rivals: 50, seed, skill: 0.5, farm: true, each: g => { inside += g.indoors.at(g.player.x, g.player.y) ? 1 / 40 : 0; }});
    assert.ok(result, `seed ${seed}: the match ends`);
    found += events.filter(e => e.type === 'pickup').length;
    for (const v of [game.player.x, game.player.y]) assert.ok(Number.isFinite(v));
  }
  console.log(`  ${found} things in four matches, ${inside.toFixed(0)} s in houses`);
  assert.ok(found > 12 && inside > 20, `${found} things, ${inside.toFixed(0)} s in houses`);
});

test('BATTLE ROYALE: only rivals and parked cars, one pistol, no second try, the ring hurts', () => {
  const game = new Game({level: 5, rivals: 100, seed: 5, place: 'city', lesson: 99}), p = game.player, still = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, run = s => { for (let t = 0; t < s; t += 1 / 40) game.update(1 / 40, still); };
  assert.ok(game.everyMachine.length === 100 && !game.machines.length && !game.traffic.people.length && game.traffic.cars.every(c => !c.driver));
  assert.deepEqual(p.owned, [true, false, false, false, false, false]);
  assert.ok(game.things.length > 30 && game.things.every(t => Number.isFinite(t.x + t.y)));
  assert.ok(game.everyMachine.every(m => Math.hypot(m.x - p.x, m.y - p.y) > 60), 'nobody next to the player');
  run(6);
  assert.equal(game.royale.alive, 100, 'the truce');
  assert.equal(p.health, p.maxHealth);
  game.events.length = 0;
  const from = game.time, real = game.real;
  for (let t = 0; t < 2; t += 1 / 40) game.update(1 / 40, {...still, torch: true});
  assert.ok(!game.torch.lit && game.glow === 0 && Math.abs(game.time - from - (game.real - real)) < 1e-9, 'the torch does not burn');
  assert.equal(game.events.filter(e => e.type === 'message' && /NO TIME TORCH/.test(e.text)).length, 1, 'said once');
  Object.assign(p, {x: 60, y: 200, maxHealth: 1e6, health: 1e6}); // far outside
  run(60);
  assert.ok(p.health < 1e6 && /RING/.test(game.objective()), game.objective());
  p.health = 1;
  for (let k = 0; k < 400 && !p.dead; ++k) run(0.1);
  assert.ok(p.dead && game.state === 'complete' && game.royale.result.place === game.royale.alive + 1);
  const place = game.royale.result.place;
  run(30);
  assert.ok(p.dead && game.royale.result.place === place, 'no second try');
  assert.equal(new Game({rivals: 50, explorer: true}).royale, null, 'explorer mode comes first');
});

test('BATTLE ROYALE: nobody gets stuck: who has to go into the ring arrives there', () => {
  const game = new Game({level: 5, rivals: 100, seed: 8, place: 'city', lesson: 99}), p = game.player;
  Object.assign(p, {maxHealth: 1e9, health: 1e9});
  for (let t = 0; t < 400; t += 1 / 40) { game.update(1 / 40, {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}); for (const m of game.royale.bodies) if (!m.dead) for (const b of game.walls.near(m.x, m.y)) if (game.royale.match.rivals[m.rival].held) assert.ok(b.low > 1.9 || !(m.x > b.x0 && m.x < b.x1 && m.y > b.y0 && m.y < b.y1), 'nobody stands in a wall'); }
  assert.ok(game.royale.alive <= 2, `${game.royale.alive} left`);
});
