// The battle royale: is the JavaScript port equal to the C++ rules, and does a match in the browser game work?
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {Game} from '../../site/play/game.mjs';
import {playRoyale} from './royale_bot.mjs';
import {Match, PLAYER, startFor, rankFor, scoreFor, ringAt, sees} from '../../site/play/royale.mjs';

const golden = JSON.parse(fs.readFileSync(new URL('royale.json', import.meta.url)));
const hash = numbers => {
  let h = 2166136261;
  for (const v of numbers) for (let k = 0; k < 4; ++k) h = Math.imul(h ^ (v >>> (8 * k) & 255), 16777619);
  return h >>> 0;
};
const whole = v => Math.floor(v + 0.5);

test('whole matches with 50 to 1000 rivals on many levels equal the C++ version', () => {
  assert.equal(golden.length, 49);
  for (const g of golden) {
    const at = `level ${g.level}, ${g.crowd} rivals`, start = startFor(g.seed), m = new Match(g.seed, g.crowd, g.level, start), steps = [];
    assert.deepEqual(start, g.start, at);
    assert.equal(hash(m.supplies.flatMap(s => [whole(s.x), whole(s.y), s.amount])), g.supplies, `${at}: supplies`);
    let shots = 0, aimed = 0;
    for (let k = 1; k <= 4000 && m.alive > 0; ++k) {
      m.update(0.1);
      for (const e of m.events.splice(0)) { shots += e.what === 'shot'; aimed += e.what === 'atPlayer'; }
      const p = m.player;
      if (g.level % 8 === 0 && m.wayToRing(p.x, p.y) > 0) { const dx = m.ring.nextMiddle[0] - p.x, dy = m.ring.nextMiddle[1] - p.y, l = Math.sqrt(dx * dx + dy * dy); m.player = {x: p.x + dx / l * 50, y: p.y + dy / l * 50}; }
      m.playerHealth = 1 - (k % 100) * 0.01;
      if (k % 5 === 0) {
        let best = -1, least = 3000;
        for (const r of m.rivals) if (!r.dead) { const dx = r.x - m.player.x, dy = r.y - m.player.y, d = Math.sqrt(dx * dx + dy * dy); if (d < least) { least = d; best = r.number; } }
        if (best >= 0) { m.hurt(best, 26, PLAYER); m.noise(m.player.x, m.player.y); }
      }
      if (k % 400 === 0) steps.push([m.alive, m.playerOut, shots, aimed, hash(m.rivals.flatMap(r => [whole(r.x), whole(r.y), r.target, r.out]))]);
    }
    assert.deepEqual(steps, g.steps, at);
    assert.equal(rankFor(1 + g.level * 3, g.crowd), g.rank, at);
    assert.equal(scoreFor(1 + g.level * 3, g.crowd, g.level, g.level), g.score, at);
  }
});

test('BATTLE ROYALE in the browser: every match ends, the first levels can be won, a higher level is harder', () => {
  const places = {}, hits = {};
  for (const [level, rivals] of [[0, 50], [0, 100], [5, 50], [12, 100], [24, 50], [24, 100], [5, 200], [24, 200], [5, 500], [5, 1000]]) {
    let sum = 0, hurt = 0;
    for (const seed of [11, 22, 33, 44]) {
      const {game, events, result: r} = playRoyale({level, rivals, seed, skill: 0.3}), at = `level ${level}, ${rivals} rivals, seed ${seed}`;
      assert.ok(r, `${at}: the match ends`);
      assert.ok(r.place >= 1 && r.place <= rivals + 1 && r.seconds < 860, `${at}: place ${r.place} after ${r.seconds} s`);
      assert.equal(events.filter(e => e.type === 'royale').length, 1, `${at}: one result`);
      assert.ok(r.place > 1 === game.player.dead, `${at}: who stands has won`);
      assert.equal(game.royale.alive, r.place - 1, at);
      for (const p of [game.player, ...game.royale.bodies]) assert.ok(Number.isFinite(p.x + p.y + p.z), `${at}: numbers stay finite`);
      sum += r.place;
      hurt += events.filter(e => e.type === 'hurt').length;
    }
    places[`${level}/${rivals}`] = sum / 4;
    hits[level] = (hits[level] || 0) + hurt / 4;
  }
  console.log(' ', JSON.stringify(places));
  assert.ok(places['0/50'] < 5 && places['0/100'] < 8, 'BEGINNER 1 is friendly');
  // The place depends on luck, even over four matches; how often the player is hit does not.
  assert.ok(hits[24] / 3 > 2 * hits[0] / 2, `MASTER 5 is harder: hit ${hits[24] / 3} times instead of ${hits[0] / 2}`);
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
  assert.deepEqual(p.owned, [true, false, false, false]);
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
