// Records and achievements of the browser edition: what is counted while somebody plays, and what follows from it.
import test from 'node:test';
import assert from 'node:assert/strict';
import {FEATS} from '../../site/play/data.mjs';
import {MAPS} from '../../site/play/maps.mjs';
import * as F from '../../site/play/feats.mjs';
import {Game, LESSONS} from '../../site/play/game.mjs';

const at = name => FEATS.counts.indexOf(name), titled = t => FEATS.feats.findIndex(f => f.title === t);
const make = more => new Game({level: 5, seed: 7, vault: 1, lesson: LESSONS.length, ...more});

test('the tables fit together', () => {
  assert.equal(new Set(FEATS.feats.map(f => f.title)).size, FEATS.feats.length);
  for (const f of FEATS.feats) { assert.ok(FEATS.counts[f.what], f.title); assert.ok(f.need > 0); assert.ok(f.text.length <= 52, f.text); }
  assert.equal(FEATS.feats.find(f => f.title === 'WORLD TOUR').need, MAPS.length);
  // Whoever plays without weapons finds only what can be reached that way.
  const calm = F.offered(true);
  assert.ok(calm.length >= 8 && calm.length < F.offered(false).length);
  assert.ok(calm.every(f => !['machines', 'zombies', 'rivals', 'walls', 'hits'].includes(FEATS.counts[f.what])));
});
test('an achievement comes once, when its number is reached', () => {
  const r = new F.Records();
  assert.deepEqual(r.add('vaults'), [titled('FIRST COIN')]);
  assert.deepEqual(r.add('vaults'), []);
  assert.deepEqual(r.add('vaults', 7), []);
  assert.deepEqual(r.add('vaults'), [titled('KEEPER OF TIME')]);
  assert.deepEqual(r.add('photos', 0), []);
  assert.deepEqual(r.add('photos', -3), []);
  assert.equal(r.of('photos'), 0);
  assert.throws(() => r.add('nonsense'));
});
test('maps count once each', () => {
  const r = new F.Records();
  for (const k of [0, 0, 3, 3]) assert.deepEqual(r.add('maps', 1 << k), []);
  assert.deepEqual(r.add('maps', 1 << 10), [titled('TRAVELLER')]);
  assert.equal(F.value(at('maps'), r.tally), '3');
  for (let k = 0; k < MAPS.length; ++k) r.add('maps', 1 << k);
  assert.ok(F.has(FEATS.feats[titled('WORLD TOUR')], r.tally));
});
test('the words on the page', () => {
  const r = new F.Records(), long = FEATS.feats[titled('FULL SHIFT')];
  assert.equal(F.value(at('hits'), r.tally), '-');
  r.add('shots', 3); r.add('hits', 2);
  assert.equal(F.value(at('hits'), r.tally), '67 %');
  r.add('seconds', 7300);
  assert.equal(F.value(at('seconds'), r.tally), '2 h 1 min');
  assert.equal(F.progress(long, r.tally), '2 / 5 h');
  assert.equal(F.progress(FEATS.feats[titled('SAY CHEESE')], r.tally), '0 / 5');
  r.add('photos', 9);
  assert.equal(F.progress(FEATS.feats[titled('SAY CHEESE')], r.tally), 'DONE');
});
test('a damaged list does no harm, and older results count', () => {
  assert.deepEqual(F.checked(null), FEATS.counts.map(() => 0));
  assert.equal(F.checked([-5, 'x', 2.9])[2], 2);
  assert.equal(F.checked([1e30])[0], 1e9);
  const t = F.before({cleared: 12, ranks: {3: 4, 20: 2, 24: 1, 22: 0}, place: 1});
  assert.equal(t[at('vaults')], 12); assert.equal(t[at('masters')], 2); assert.equal(t[at('crowns')], 1);
});
test('the game counts who falls, shots, hits and a vault without a scratch', () => {
  const g = make(), p = g.player, near = g.machines.find(m => m.type !== 4 && m.type < 5);
  g.hurtMachine(near, 9999);
  assert.equal(g.records.of('machines'), 1);
  const guard = g.machines.find(m => m.type === 4);
  if (guard) { Object.assign(guard, {x: p.x + 70, y: p.y}); g.hurtMachine(guard, 99999); assert.equal(g.records.of('guards'), 1); assert.equal(g.records.of('far'), 1); }
  // Not by the player: nobody counts it.
  const n = g.records.of('machines');
  g.hurtMachine(g.machines.find(m => !m.dead), 99999, false);
  assert.equal(g.records.of('machines'), n);
  g.secure();
  assert.equal(g.records.of('vaults'), 1); assert.equal(g.records.of('unhurt'), 1); assert.equal(g.records.of('masters'), 0); assert.equal(g.records.of('maps'), 1);
  assert.ok(g.events.some(e => e.type === 'feat' && e.k === titled('UNTOUCHED')));
  const h = make({level: 21});
  h.hurtPlayer(1, {x: 0, y: 0});
  h.secure();
  assert.equal(h.records.of('unhurt'), 0); assert.equal(h.records.of('masters'), 1);
  const calm = make({explorer: true, level: 21});
  calm.secure();
  assert.equal(calm.records.of('vaults'), 1); assert.equal(calm.records.of('unhurt') + calm.records.of('masters'), 0);
});
test('shots and hits of the player are counted while playing', () => {
  const g = make(), p = g.player;
  p.yaw = 0;
  for (let k = 0; k < 60 * 3; ++k) g.update(1 / 60, {yaw: 0, pitch: 0, fire: k % 30 < 3, aim: true}); // a pistol fires once each time it is pulled
  assert.ok(g.records.of('shots') > 2, `${g.records.of('shots')} shots`);
  assert.ok(g.records.of('hits') <= g.records.of('shots'));
});
