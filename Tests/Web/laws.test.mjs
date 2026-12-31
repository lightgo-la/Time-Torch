// The rule of each map, and the colors for players who tell some of them apart badly.
import test from 'node:test';
import assert from 'node:assert/strict';
import {MAP_RULES} from '../../site/play/data.mjs';
import {MAPS} from '../../site/play/maps.mjs';
import * as C from '../../site/play/city.mjs';
import * as R from '../../site/play/rules.mjs';
import {cost, rule} from '../../site/play/laws.mjs';
import {offersOf} from '../../site/play/folk.mjs';
import {skillFor} from '../../site/play/royale.mjs';
import {Game} from '../../site/play/game.mjs';
import {SIGHTS, checkedSight, matrix, seen} from '../../site/play/sight.mjs';
import {fallShare} from '../../site/play/houses.mjs';
import {drawMachine, drawPerson, drawPlayer, drawZombie} from '../../site/play/figures.mjs';

const on = (k, act) => { C.useMap(k); try { return act(); } finally { C.useMap(0); } };

test('every map has a rule, and the first city none', () => {
  assert.equal(MAP_RULES.length, MAPS.length);
  assert.equal(rule(), MAP_RULES[0]);
  for (const [name, v] of Object.entries(MAP_RULES[0])) if (typeof v === 'number') assert.equal(v, 1, name);
  MAPS.forEach((_, k) => on(k, () => assert.equal(rule(), MAP_RULES[k])));
});
test('the monsters, the noise and the prices follow it', () => {
  const home = R.forVault(2, 12), dead = R.zombieSkill(2, 12), heard = skillFor(12).hearing;
  MAPS.forEach((_, k) => on(k, () => {
    const r = MAP_RULES[k], d = R.forVault(2, 12);
    for (const what of ['sight', 'health', 'speed', 'damage', 'accuracy', 'reaction']) assert.ok(Math.abs(d[what] - home[what] * r[what]) < 1e-9, what);
    assert.ok(Math.abs(R.zombieSkill(2, 12).health - dead.health * r.health) < 1e-9);
    assert.ok(Math.abs(skillFor(12).hearing - heard * r.noise) < 1e-6);
    assert.equal(cost(100), r.price === 1 ? 100 : 75);
  }));
  const price = k => on(k, () => offersOf(0, 3, true, 0, []).map(o => o.price));
  assert.ok(price(3).every((p, n) => p < price(0)[n]));
});
test('the player walks and burns time as the map says', () => {
  const run = k => on(k, () => {
    const g = new Game({level: 5, vault: 1, seed: 4, lesson: 9, explorer: true, place: 'city'}), p = g.player, at = [p.x, p.y];
    for (let n = 0; n < 60; ++n) g.update(1 / 60, {forward: 1, right: 0, torch: true, yaw: p.yaw, pitch: 0});
    return {far: Math.hypot(p.x - at[0], p.y - at[1]), burnt: 1 - g.torch.fuel};
  });
  const home = run(0), snow = run(1), dry = run(4);
  assert.ok(Math.abs(snow.far / home.far - 0.9) < 0.04, `${snow.far} ${home.far}`);
  assert.ok(Math.abs(dry.burnt / home.burnt - 1 / 1.4) < 0.03, `${dry.burnt} ${home.burnt}`);
});
test('on the Moon and on Mars one jumps higher, stays up longer and falls softer', () => {
  const run = k => on(k, () => {
    const g = new Game({level: 5, vault: 1, seed: 4, lesson: 9, explorer: true, place: 'city'}), p = g.player;
    for (let n = 0; n < 30; ++n) g.update(1 / 60, {yaw: p.yaw, pitch: 0});
    const ground = p.z, was = p.health;
    let high = 0, long = 0;
    for (let n = 0; n < 400; ++n) { g.update(1 / 60, {yaw: p.yaw, pitch: 0, brake: n < 2}); high = Math.max(high, p.z - ground); if (p.z > ground + 0.01) ++long; }
    assert.ok(Math.abs(p.z - ground) < 0.02 && p.health >= was, `map ${k}: lands without harm`);
    return {high, long: long / 60, fall: fallShare(1200)};
  });
  const home = run(0), moon = run(11), mars = run(12);
  assert.ok(home.high > 0.4 && moon.high > home.high * 2 && mars.high > home.high * 1.4 && mars.high < moon.high, [home, mars, moon].map(r => r.high.toFixed(2)).join(' '));
  assert.ok(moon.long > mars.long && mars.long > home.long);
  assert.ok(moon.fall < home.fall / 2 && mars.fall < home.fall && mars.fall > moon.fall);
  MAPS.forEach((_, k) => on(k, () => assert.equal(C.inSpace(), k > 10)));
});
test('people wear space suits there, machines and the dead do not', () => {
  const dressed = (draw, space, ...who) => {
    const put = [], bodies = [], props = {put: name => put.push(name), clear_: {put: name => put.push(name)}}, scene = {put() {}}, crowd = {add: (...a) => bodies.push(a)};
    draw(scene, crowd, props, [1, 0, 0, 0, 1, 0, 0, 0, 1, 0, 0, 0], {space, speed: 0, walked: 0, gun: -1, time: 1, type: 0, look: 0.3, look2: 0, down: 0, off: 0, ...who[0]}, ...who.slice(1));
    assert.equal(bodies.length, 1);
    return {helmet: put.includes('wearSpaceHelmet'), pack: put.includes('wearSpacePack'), other: put.filter(n => /^(cap|wear(?!Space))/.test(n)).length, suit: bodies[0][4][3] === 32};
  };
  const clothes = {shirt: [0.4, 0.1, 0.1], pants: [0.1, 0.1, 0.1], hair: [0.1, 0.1, 0.1], skin: [0.5, 0.4, 0.3], trim: [0, 0, 0], wears: 1, gloves: 0, glow: 0, piping: 0, shoes: 0, worn: [{mesh: 'wearGlasses', head: true, color: [0, 0, 0]}], cap: [1, 0, 0]};
  const walker = {...clothes, woman: true, worn: clothes.worn};
  for (const [draw, ...who] of [[drawPlayer, {look: clothes}], [drawPerson, {}, walker], [drawPerson, {}, {...walker, cop: true}]]) {
    assert.deepEqual(dressed(draw, true, ...who), {helmet: true, pack: true, other: 0, suit: true});
    const home = dressed(draw, false, ...who);
    assert.ok(!home.helmet && !home.pack && !home.suit && home.other > 0);
  }
  for (const draw of [drawZombie, drawMachine]) { const o = dressed(draw, true); assert.ok(!o.helmet && !o.pack && !o.suit); }
});
test('the color filter keeps grey as it is and makes marks easier to tell apart', () => {
  const linear = hex => [1, 3, 5].map(k => (parseInt(hex.slice(k, k + 2), 16) / 255) ** 2.2), hold = c => c.map(v => Math.max(0, Math.min(1, v)));
  const far = (a, b) => Math.hypot(...a.map((v, k) => v ** (1 / 2.2) - b[k] ** (1 / 2.2)));
  const pairs = {1: [['#ff3a22', '#6fe08a'], ['#ff3a22', '#ffc35c']], 2: [['#ff3a22', '#6fe08a'], ['#d8301f', '#2e8b3a']], 3: [['#4b86ff', '#6fe08a'], ['#ffc35c', '#cc6bff']]};
  for (let k = 1; k < SIGHTS.length; ++k) {
    const m = matrix(k), through = c => hold(m.map(row => row.reduce((sum, w, n) => sum + w * c[n], 0)));
    for (const row of m) assert.ok(Math.abs(row.reduce((a, b) => a + b) - 1) < 0.02, `grey ${row}`);
    let was = 0, now = 0;
    for (const [a, b] of pairs[k]) { was += far(hold(seen(k, linear(a))), hold(seen(k, linear(b)))); now += far(hold(seen(k, through(linear(a)))), hold(seen(k, through(linear(b))))); }
    assert.ok(now > was * 1.05, `${SIGHTS[k]}: ${was.toFixed(3)} -> ${now.toFixed(3)}`);
  }
  assert.deepEqual([checkedSight(2), checkedSight(9), checkedSight('x'), checkedSight(undefined)], [2, 0, 0, 0]);
});
