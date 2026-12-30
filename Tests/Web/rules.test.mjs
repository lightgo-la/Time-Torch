// node --test Tests/Web/*.test.mjs : is the JavaScript port equal to the C++ rules?
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import * as R from '../../site/play/rules.mjs';
import {handFor, wanderFor, readOn, beside, burstFor, nextRound} from '../../site/play/mind.mjs';

const golden = JSON.parse(fs.readFileSync(new URL('golden.json', import.meta.url)));
const hash = numbers => {
  let h = 2166136261;
  for (const v of numbers) for (let k = 0; k < 4; ++k) h = Math.imul(h ^ (v >>> (8 * k) & 255), 16777619);
  return h >>> 0;
};
const near = (a, b, what) => assert.ok(Math.abs(a - b) <= 1e-9 * Math.max(1, Math.abs(b)), `${what}: ${a} instead of ${b}`);

test('100 mazes with crews, supplies, key cards and results equal the C++ version', () => {
  assert.equal(golden.length, 100);
  for (const g of golden) {
    const at = `seed ${g.seed} level ${g.level} vault ${g.vault}`, m = R.mazeFor(g.seed, g.level), job = R.jobFor(g.vault);
    const cells = list => list.flatMap(c => [m.i(c), m.j(c)]);
    assert.equal(hash(m.open), g.walls, `${at}: walls`);
    assert.deepEqual([m.i(m.box), m.j(m.box)], g.box, `${at}: box`);
    const types = R.crewFor(g.vault, g.level), spots = R.placeRobbers(m, types.length, g.seed);
    assert.equal(hash([...cells(spots), ...types]), g.crew, `${at}: crew`);
    const heard = R.linesFor('vaultOpen', g.vault + golden.indexOf(g) % 4 * 7, false, 0, true);
    assert.equal(hash([...R.hordeFor(g.vault, g.level), ...heard.flatMap(l => [...Buffer.from(l[2])])]), g.horde, `${at}: horde and its words`);
    const tokens = R.placeTokens(m, job.keys + job.pieces);
    assert.equal(hash([...cells(R.placeSupplies(m, R.suppliesFor(g.level))), ...cells(tokens)]), g.things, `${at}: supplies and key cards`);
    const steps = R.tourSteps(m, job.pieces ? [...tokens, m.box] : tokens, m.box);
    assert.equal(steps, g.steps, `${at}: round trip`);
    const par = R.parSeconds(steps, spots.length, g.level, tokens.length), k = golden.indexOf(g) % 4, d = R.forVault(g.vault, g.level), seconds = par * (0.5 + 0.4 * k);
    near(par, g.par, `${at}: par`);
    near(R.gateSeconds(Math.trunc(steps / 2), g.level), g.gate, `${at}: gate`);
    near(R.coinAlarm(g.vault, g.level) * 100, g.alarm, `${at}: alarm of the coin`);
    for (const key of ['accuracy', 'reaction', 'damage']) near(d[key], g[key], `${at}: ${key}`);
    assert.equal(R.rankFor(seconds, par, k % 3), g.rank, `${at}: rank`);
    assert.equal(R.scoreFor(g.vault, seconds, par, k, k % 3, g.level), g.score, `${at}: score`);
    near(R.hitChance(k % 4, 3 * (k + 1)), g.hit, `${at}: hit chance`);
    const h = handFor(g.level, k % 2 === 1), moves = [1.2 * k, 3 - 0.9 * k], read = readOn(h, [0.5 * k, -0.8], moves, 0.1 + 0.2 * k), w = R.WEAPONS[k % 4], burst = burstFor(h, w, 0.25 * k), cadence = R.forVault(g.vault, g.level).cadence;
    [wanderFor(h, 0.3 + 0.1 * k, 0.4 * k, k, 0.9 * k), read[0], beside(h, read, moves)[1], burst, nextRound(w, cadence, burst, 0, 0.8 + 0.1 * k), nextRound(w, cadence, burst, 1, 1)].forEach((v, n) => assert.ok(Math.abs(v - g.hand[n]) < 2e-3, `${at}: hand ${n}: ${v}, ${g.hand[n]}`));
  }
});

test('the torch burns 5 seconds, goes out by itself and needs the key released', () => {
  const t = new R.Torch();
  let s = 0;
  while (t.update(0.01, true) || t.lit) s += 0.01;
  assert.ok(Math.abs(s - 5) < 0.05, `${s}`);
  for (let k = 0; k < 600; ++k) t.update(0.01, true);
  assert.ok(!t.lit, 'still held: stays out');
  t.update(0.01, false);
  t.update(0.01, true);
  assert.ok(t.lit);
});

test('the suggested region follows the language', () => {
  for (const [language, code] of [['en-US', 'US'], ['en-CA', 'US'], ['fr-CA', 'US'], ['en-NZ', 'AU'], ['en-AU', 'AU'], ['ja', 'JP'], ['ko', 'KR'], ['ko-KR', 'KR'], ['de', 'DE'], ['de-AT', 'EU'], ['fr', 'EU'], ['en-GB', 'EU'], ['pt-BR', 'BR'], ['pt-PT', 'EU'], ['zh-Hant-TW', '*'], ['', '*'], [undefined, '*'], ['x!', '*']]) assert.equal(R.regionFor(language).code, code, String(language));
});

test('ages', () => {
  const korea = {age: 15};
  assert.equal(R.audienceFor(2026 - 16, 2026, korea), 'oldEnough');
  assert.equal(R.audienceFor(2026 - 15, 2026, korea), 'younger');
  assert.equal(R.audienceFor(2026, 2026, korea), 'unknown');
  assert.equal(R.audienceFor(NaN, 2026, korea), 'unknown');
});

test('music and words change with what happens', () => {
  const m = new R.Music();
  assert.equal(m.update(0.1, false, false, false), 'city');
  assert.equal(m.update(0.1, true, false, false), 'vault');
  assert.equal(m.update(0.1, true, true, false), 'chase');
  assert.equal(m.update(R.CALM - 0.5, true, false, false), 'chase');
  assert.equal(m.update(1, true, false, false), 'vault');
  assert.equal(m.update(0.1, true, true, true), 'escape');
  assert.equal(m.update(R.CALM, false, false, true), 'city');
  for (const moment of ['rewind', 'wanted', 'arrested', 'guardDown']) {
    assert.equal(new Set([0, 1, 2].map(k => R.linesFor(moment, 2, false, k)[0][2])).size, 3);
    assert.equal(R.linesFor(moment, 2, false, 3)[0][2], R.linesFor(moment, 2, false, 0)[0][2]);
  }
  assert.equal(R.linesFor('guard', 9, false, 4)[0][2], 'GuardEndless');
});
