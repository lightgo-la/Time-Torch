// The battle royale: is the JavaScript port equal to the C++ rules? A file of its own, so that it runs beside the other tests.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {ROYALE} from '../../site/play/data.mjs';
import {Match, PLAYER, startFor, rankFor, scoreFor} from '../../site/play/royale.mjs';

const golden = JSON.parse(fs.readFileSync(new URL('royale.json', import.meta.url)));
const hash = numbers => {
  let h = 2166136261;
  for (const v of numbers) for (let k = 0; k < 4; ++k) h = Math.imul(h ^ (v >>> (8 * k) & 255), 16777619);
  return h >>> 0;
};
const whole = v => Math.floor(v + 0.5);

test('whole matches with 50 to 1500 rivals on many levels equal the C++ version', () => {
  assert.equal(golden.length, 7 * ROYALE.crowds.length);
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
