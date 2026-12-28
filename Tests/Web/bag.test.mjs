// The bag of the browser edition: equal rules as in C++, and a player who finds, buys, uses and puts down.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import * as B from '../../site/play/bag.mjs';
import * as C from '../../site/play/city.mjs';
import {GOOD_OF} from '../../site/play/folk.mjs';
import {Game} from '../../site/play/game.mjs';
import {BAG} from '../../site/play/data.mjs';
import {KINDS, keeperAt} from '../../site/play/houses.mjs';
import {BACK, dress} from '../../site/play/wardrobe.mjs';
import {WARDROBE} from '../../site/play/data.mjs';

const golden = JSON.parse(fs.readFileSync(new URL('city.json', import.meta.url)));
const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
const run = (g, seconds, input = STILL) => { for (let k = 0; k < seconds * 30; ++k) g.update(1 / 30, {...STILL, ...input}); };
const said = g => g.events.filter(e => e.type === 'message').map(e => e.text);
/** A quiet street, away from everybody. */
function street(options = {}) {
  const g = new Game({level: 3, lesson: 99, place: 'city', ...options});
  g.traffic.people = []; g.traffic.cars = []; g.traffic.maintain = () => {};
  g.heist.update = () => {};
  g.clothes.supply = () => {};
  run(g, 0.2);
  g.indoors.update = () => {}; // nothing else lies around
  g.things = [];
  return g;
}
const lay = (g, thing) => g.things.push({weapon: 0, x: g.player.x, y: g.player.y, z: g.player.z, ...thing});

test('the rules equal the C++ version', () => {
  let h = 2166136261;
  const add = v => { for (let k = 0; k < 4; ++k) h = Math.imul(h ^ (v >>> (8 * k) & 255), 16777619); };
  for (const what of ['clothes', 'coffee', 'meal', 'kit', 'rounds', 'torch', 'police', 'treatment', 'pills', 'vitamins', 'upgrade']) add((GOOD_OF[what] ?? -1) + 1);
  for (const v of [-1, 0, 5, 0x555555, 0x555556, 0x600000, 0x1000000, 0x123450]) add(B.checkedBag(v));
  const WAYS = ['leave', 'use', 'keep'];
  B.GOODS.forEach((_, good) => {
    let all = 0x012012;
    for (let v = 0; v < 4; ++v) { add(+B.offered(good, !!(v & 1), !!(v & 2))); add(B.roomFor(!!(v & 1), !!(v & 2))); add(+B.fits(all, good, 3)); all = B.plus(all, good); add(all); }
    for (let v = 0; v < 6; ++v) { all = B.minus(all, good); add(all); add(B.countOf(all, good)); }
    for (const missing of [0, 10, 24.9, 25, 70]) for (const torch of [0.2, 0.5, 0.8, 1]) for (let v = 0; v < 4; ++v) add(WAYS.indexOf(B.whatWith(good, missing, 50, torch, !!(v & 1), !!(v & 2))));
    for (let v = 0; v < 4; ++v) for (const c of Buffer.from(B.uselessGood(good, v & 1 ? 1 : 0.4, v & 2 ? 1 : 0.4))) add(c);
  });
  for (const all of [0, 1, 0x10, 0x11, 0x32]) for (const missing of [0, 5, 40, 41, 90]) add(B.toHeal(all, missing) + 1);
  assert.equal(h >>> 0, golden.bag);
});

test('a kit heals who is hurt, waits in the bag for who is not, and stays when the bag is full', () => {
  const g = street(), p = g.player;
  p.health = 30;
  lay(g, {kind: 'health', amount: 40});
  run(g, 0.1);
  assert.ok(p.health >= 70 && p.health < 75 && !g.bag.all && !g.things.length, `used at once ${p.health}`);
  p.health = p.maxHealth;
  for (let n = 1; n <= BAG.most; ++n) {
    lay(g, {kind: 'health', amount: 40});
    run(g, 0.1);
    assert.equal(g.bag.count(B.KIT), n);
    assert.equal(g.things.length, 0);
  }
  lay(g, {kind: 'health', amount: 40});
  run(g, 0.1);
  assert.equal(g.things.length, 1, 'the fourth one stays');
  assert.equal(g.bag.count(B.KIT), 3);
  assert.ok(said(g).some(t => /YOU CARRY 3 ALREADY/.test(t)));
  assert.equal(g.events.filter(e => e.type === 'bag').at(-1).all, g.bag.all, 'the page is told what to remember');
});

test('with the backpack there is more room', () => {
  const g = street(), look = Array(14).fill(0);
  look[BACK] = WARDROBE[BACK].choices.findIndex(c => c.name === 'BACKPACK');
  g.outfit = dress(look);
  assert.equal(g.bag.room, 5);
  for (let n = 0; n < 6; ++n) { lay(g, {kind: 'good', good: B.COFFEE, amount: 1}); run(g, 0.1); }
  assert.equal(g.bag.count(B.COFFEE), 5);
  g.outfit = dress(Array(14).fill(0));
  assert.equal(g.bag.room, 3);
  assert.equal(g.bag.count(B.COFFEE), 5, 'what is in it stays');
  g.outfit = null;
  assert.equal(new Game({level: 3, rivals: 50}).bag.room, 3, 'a match gives everybody the same');
});

test('everything in the bag does what it says, and nothing is used for nothing', () => {
  const g = street({bag: 0x111111}), p = g.player, b = g.bag;
  assert.ok(!b.use(B.KIT) && !b.use(B.MEAL) && b.count(B.KIT) === 1, 'not hurt');
  assert.ok(!b.use(B.OIL), 'the torch is full');
  p.health = 20;
  assert.ok(b.use(B.MEAL) && p.health === 60);
  assert.ok(b.use(B.KIT) && p.health === Math.min(p.maxHealth, 110));
  g.torch.fuel = 0.1;
  assert.ok(b.use(B.OIL) && g.torch.fuel === 1);
  assert.ok(b.use(B.COFFEE) && Math.abs(p.quickUntil - g.real - 90) < 1e-6);
  assert.ok(b.use(B.VITAMINS) && Math.abs(p.quickUntil - g.real - 270) < 1e-6, 'one after the other lasts longer');
  assert.ok(b.use(B.PILLS) && Math.abs(p.toughUntil - g.real - 90) < 1e-6);
  assert.equal(b.all, 0);
  assert.ok(!b.use(B.COFFEE) && b.reason(B.COFFEE) === 'You have none.');
  assert.equal(g.events.filter(e => e.type === 'used').length, 6);
});

test('one key heals: the smaller thing when it is enough', () => {
  const g = street({bag: 0x11}), p = g.player;
  assert.ok(!g.bag.heal() && said(g).at(-1) === 'YOU ARE NOT HURT');
  p.health = p.maxHealth - 30;
  assert.ok(g.bag.heal() && g.bag.all === 1, 'the sandwich');
  p.health = 10;
  assert.ok(g.bag.heal() && g.bag.all === 0 && p.health === 60, 'the kit');
  assert.ok(!g.bag.heal() && /NO FIRST-AID KIT/.test(said(g).at(-1)));
  const still = street({explorer: true, bag: 0x11});
  still.player.health = 10;
  assert.ok(!still.bag.heal(), 'not in explorer mode');
});

test('what is put down lies on the ground, and is taken again after some steps', () => {
  const g = street({bag: 0x1001}), p = g.player, at = {x: p.x, y: p.y};
  assert.ok(g.bag.putDown(B.COFFEE) && g.bag.putDown(B.KIT) && !g.bag.putDown(B.OIL));
  assert.equal(g.bag.all, 0);
  assert.deepEqual(g.things.map(t => t.kind), ['good', 'health']);
  run(g, 1);
  assert.equal(g.bag.all, 0, 'it is not taken at once');
  Object.assign(p, {x: at.x + 6, y: at.y});
  run(g, 0.1);
  for (const t of [...g.things]) { Object.assign(p, {x: t.x, y: t.y}); run(g, 0.1); }
  assert.equal(g.bag.all, 0x1001);
});

test('a counter fills the bag; when it is full the thing is used, or not sold', () => {
  const at = (kind, options) => {
    const g = street({money: 900, ...options}), h = g.indoors.houses.find(q => q.kind === KINDS.indexOf(kind)), post = keeperAt(h.plan), p = g.player;
    Object.assign(p, {x: post.front[0] / 100, y: post.front[1] / 100, z: C.KERB});
    run(g, 1.5);
    const keeper = g.traffic.people.find(o => o.keeper && o.house === h);
    return {g, p, buy: what => g.folk.buy(keeper, g.folk.offers(keeper).find(o => o.what === what))};
  };
  const cafe = at('cafe');
  for (let n = 1; n < 4; ++n) assert.match(cafe.buy('coffee').text, new RegExp(`in your bag, ${n} of 3`));
  assert.ok(!cafe.p.quickUntil);
  assert.match(cafe.buy('coffee').text, /used at once/);
  assert.ok(cafe.p.quickUntil > 60 && cafe.g.bag.count(B.COFFEE) === 3);
  const store = at('store', {bag: 3}), money = store.g.folk.money;
  assert.match(store.buy('kit').text, /not hurt.*carry 3/);
  assert.equal(store.g.folk.money, money, 'nothing is paid for nothing');
  store.p.health = 20;
  assert.match(store.buy('kit').text, /used at once/);
  assert.ok(store.p.health >= 70 && store.g.bag.count(B.KIT) === 3);
});

test('a battle royale begins with an empty bag, and the one of the city is not touched', () => {
  const g = new Game({level: 3, rivals: 50, bag: 0x333333}), p = g.player;
  assert.equal(g.bag.all, 0);
  assert.deepEqual(g.bag.goods, [B.KIT]);
  g.events.length = 0;
  p.health = p.maxHealth;
  g.bag.take(B.KIT);
  assert.equal(g.bag.count(B.KIT), 1);
  assert.ok(!g.events.some(e => e.type === 'bag'), 'nothing is remembered');
  p.health = 5;
  assert.ok(g.bag.heal() && p.health === 55);
});
