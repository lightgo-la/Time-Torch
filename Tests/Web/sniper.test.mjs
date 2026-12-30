// The sniper rifle: its telescope, what one shot does far away, and where it is found.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as C from '../../site/play/city.mjs';
import {offersOf} from '../../site/play/folk.mjs';
import * as House from '../../site/play/houses.mjs';
import {GUNS, HEARD, MAZE_SUPPLIES, ROYALE, WEAPONS, ZOOM} from '../../site/play/data.mjs';
import {Game, LESSONS} from '../../site/play/game.mjs';

const STORE = 3, SNIPER = 6, STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
const events = (g, type) => g.events.filter(e => e.type === type);
/** In the middle of a long street, with nobody else around. */
function street(options = {}) {
  const g = new Game({vault: 1, seed: 5, level: 5, explorer: false, lesson: LESSONS.length, place: 'city', ...options}), p = g.player, node = C.node(1, 4);
  g.traffic.people.length = g.traffic.cars.length = g.streets.walkers.length = g.things.length = g.events.length = 0;
  g.traffic.update = g.streets.update = () => {};
  g.machines.length = Math.min(1, g.machines.length);
  Object.assign(p, {x: C.nodeX(node) + 8, y: C.nodeY(node), z: 0, foot: 0, weapon: SNIPER, nextShot: 0, reloadEnd: 0});
  p.owned[SNIPER] = true;
  Object.assign(p.ammo[SNIPER], {mag: 5, reserve: 20});
  return g;
}
/** A machine that stands so many metres down the street. */
function target(g, far) {
  const m = g.machines[0];
  Object.assign(m, {x: g.player.x + far, y: g.player.y, z: 0, stunned: 99, hunting: false, dead: false});
  g.machines.length = 0; g.machines.push(m);
  return m;
}
const run = (g, seconds, input = {}, each) => { for (let k = 0; k < seconds * 60; ++k) { g.player.health = g.player.maxHealth; g.update(1 / 60, {...STILL, ...input}); if (each && each(k)) return k; } return -1; };

test('the telescope opens while one takes aim with this rifle, and only then', () => {
  const g = street(), p = g.player;
  assert.ok(ZOOM[SNIPER] === 5 && ZOOM.filter(z => z > 1).length === 1 && GUNS === 7);
  run(g, 0.5);
  assert.ok(!g.scoped && g.cam.zoom === 1);
  run(g, 0.5, {aim: true});
  assert.ok(g.scoped && g.cam.zoom === 5 && events(g, 'scope').length === 1, `${p.scope}`);
  assert.ok(Math.hypot(g.cam.x - p.x, g.cam.y - p.y) < 0.02 && g.cam.distance < 0.1, 'the eye of the player, who is not in the way');
  run(g, 0.1, {aim: true, yaw: 0.6});
  assert.ok(g.scopeFar() > 5 && g.scopeFar() < 300, `and it tells how far: ${g.scopeFar()}`);
  run(g, 0.1, {aim: true, pitch: 1});
  assert.equal(g.scopeFar(), 0, 'the sky');
  run(g, 0.2, {aim: true, weapon: 1});
  assert.ok(!g.scoped, 'other weapons have none');
  run(g, 0.5, {aim: true, weapon: SNIPER});
  assert.ok(g.scoped);
  p.ammo[SNIPER].mag = 2;
  run(g, 0.4, {aim: true, reload: true});
  assert.ok(!g.scoped, 'nobody looks through it while loading');
  const e = street({explorer: true});
  run(e, 0.5, {aim: true});
  assert.ok(!e.scoped, 'explorers carry no weapons');
});

test('one shot through the telescope sends a machine home from 120 m; from the hip hardly one of ten hits', () => {
  let hits = 0;
  for (const scoped of [true, false]) for (let n = 0; n < 10; ++n) {
    const g = street(), m = target(g, 120), full = m.health, input = {aim: scoped, pitch: Math.atan2(1.15 * m.size - 1.6, 120)};
    run(g, 0.6, input);
    if (!scoped) input.pitch = Math.atan2(1.15 * m.size - g.cam.z, 122), run(g, 0.1, input);
    g.update(1 / 60, {...STILL, ...input, fire: true});
    if (scoped) assert.ok(m.health <= full - WEAPONS[SNIPER].damage || m.dead, `shot ${n}: ${full} -> ${m.health}`);
    else hits += m.health < full;
  }
  assert.ok(hits < 5, `${hits} of 10 from the hip`);
});

test('the bolt has to be worked between two shots, and it is heard further than any other weapon', () => {
  const g = street(), heard = [];
  g.loud = (x, y, reach) => heard.push(reach);
  run(g, 0.5, {aim: true});
  run(g, 6, {aim: true}, k => { g.update(1 / 60, {...STILL, aim: true, fire: k % 2 === 0}); });
  const shots = events(g, 'shot').filter(e => e.weapon === SNIPER);
  assert.ok(shots.length >= 4 && shots.length <= 10, `${shots.length} shots in 12 s`);
  assert.ok(shots.filter(e => !e.left).length >= 1 && events(g, 'reload').length >= 1, 'the last one of the magazine is known');
  assert.equal(Math.max(...heard), HEARD[SNIPER]);
  assert.ok(HEARD.every((far, k) => k === SNIPER || far < HEARD[SNIPER]));
});

test('it lies in mazes, houses and the battle royale, every other store has its rounds, and every store has rockets', () => {
  assert.equal(MAZE_SUPPLIES.filter(s => s.weapon === SNIPER).length, 1);
  assert.equal(ROYALE.supplies.filter(s => s.weapon === SNIPER).length, 1);
  assert.ok(ROYALE.supplies.some(s => s.weapon === 5) && MAZE_SUPPLIES.some(s => s.weapon === 5));
  for (let shop = 0; shop < 6; ++shop) {
    const rounds = offersOf(STORE, shop, true, 0, []).filter(o => o.what === 'rounds').map(o => o.which);
    assert.ok(rounds.includes(5) && rounds.includes(4) && rounds.includes(SNIPER) === (shop % 2 === 0), `${shop}: ${rounds}`);
  }
  const found = {};
  for (const h of C.cityPlan().houses) for (let spot = 0; spot < 6; ++spot) { const l = House.lootAt(h.plan, spot, 0, true, false, 5); if (l && l.what === 'ammo') found[l.gun] = (found[l.gun] || 0) + 1; }
  assert.ok(found[SNIPER] > 5 && found[5] > 2 && found[SNIPER] < found[1], JSON.stringify(found));
});

test('in a battle royale the telescope also brings rivals that are too far away for others', () => {
  const g = new Game({rivals: 100, level: 5, seed: 7, place: 'city', lesson: LESSONS.length}), p = g.player, M = g.royale;
  assert.ok(ROYALE.scope > ROYALE.body);
  const list = M.bodies, far = list[0];
  for (const m of list) { m.x = p.x - 400; m.y = p.y - 400; }
  const put = () => { Object.assign(far, {x: p.x + 150 * Math.cos(p.yaw), y: p.y + 150 * Math.sin(p.yaw)}); M.choose = 0; };
  put(); M.update(1 / 60);
  assert.ok(!M.near.includes(far), 'too far');
  p.scope = 1; put(); M.update(1 / 60);
  assert.ok(M.near.includes(far), 'seen through the telescope');
  p.yaw += Math.PI / 2; Object.assign(far, {x: p.x + 150 * Math.sin(p.yaw), y: p.y - 150 * Math.cos(p.yaw)}); M.choose = 0; M.update(1 / 60);
  assert.ok(!M.near.includes(far), 'not to the side');
});
