// The police and the people of the city. A file of its own, so that it runs beside the other tests.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as C from '../../site/play/city.mjs';
import {Game} from '../../site/play/game.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};

test('police: shots are reported, they come, a standing player is arrested and wakes up at the station', () => {
  const game = new Game({level: 5, seed: 3, place: 'city'}), T = game.traffic, p = game.player, all = [];
  Object.assign(T.people.find(o => !o.cop), {x: p.x + 6, y: p.y}); // a witness; waiting for one to come by could take for ever
  game.update(1 / 60, {...STILL, pitch: 0.4, fire: true});
  assert.equal(T.level, 1);
  assert.ok(T.people.some(o => o.state === 'flee'));
  let t = 0;
  for (; t < 240 && !all.some(e => e.type === 'arrested'); t += 1 / 60) { game.update(1 / 60, STILL); all.push(...game.events.splice(0)); if (!T.level) { T.report('shots', p.x, p.y); if (!T.level) T.level = 1; T.seenAt = game.time; } }
  assert.ok(all.some(e => e.type === 'arrested'), 'arrested');
  for (let k = 0; k < 60 * 4; ++k) game.update(1 / 60, STILL);
  assert.ok(T.level === 0 && Math.hypot(p.x - C.STATION_DOOR[0], p.y - C.STATION_DOOR[1]) < 3 && p.health === p.maxHealth);
});

test('police shoot from level 2 on; who goes down in the city wakes up at the hospital', () => {
  const game = new Game({level: 5, seed: 3, place: 'city'}), T = game.traffic, p = game.player;
  T.level = 3; T.seenAt = 0;
  let hurt = 0;
  for (let t = 0; t < 400 && !p.dead; t += 1 / 60) { T.seenAt = game.time; T.arrest = 0; game.update(1 / 60, STILL); hurt += game.events.splice(0).filter(e => e.type === 'hurt').length; }
  assert.ok(p.dead && hurt > 5, `${hurt} hits`);
  for (let k = 0; k < 60 * 4; ++k) game.update(1 / 60, STILL);
  assert.ok(Math.hypot(p.x - C.HOSPITAL_DOOR[0], p.y - C.HOSPITAL_DOOR[1]) < 3 && !p.dead && game.rewinds === 0);
});

test('hiding ends the chase; explorer mode has no police and hurts nobody', () => {
  const game = new Game({level: 5, seed: 4, place: 'city'}), T = game.traffic;
  T.level = 1; T.seenAt = game.time;
  T.people = []; T.cars = T.cars.filter(c => !c.driver); T.keep = T.force = 1e9; // nobody comes after
  game.player.x = C.SOUTH + 5;
  for (let k = 0; k < 60 * 14 && T.level; ++k) game.update(1 / 60, STILL);
  assert.equal(T.level, 0);
  const calm = new Game({level: 5, seed: 4, place: 'city', explorer: true}), o = calm.traffic.people[0], car = calm.traffic.cars[0];
  calm.traffic.take(car);
  Object.assign(car, {x: o.x - 4, y: o.y, yaw: 0, vx: 14, vy: 0});
  for (let k = 0; k < 60; ++k) calm.update(1 / 60, {...STILL, forward: 1});
  assert.ok(!o.down && o.health === 100 && calm.traffic.level === 0);
  assert.ok(calm.traffic.cars.every(c => !c.driver || (calm.player.x = c.x, calm.player.y = c.y, calm.player.car = null, calm.traffic.nearest() !== c)), 'cars with a driver are not taken');
});

test('a passer-by who is hit lies down and gets up again', () => {
  const game = new Game({level: 5, seed: 4, place: 'city'}), T = game.traffic, o = T.people.find(q => !q.cop);
  T.hurt(o, 500, o.x - 1, o.y, true, false);
  assert.ok(o.down > 3 && T.people.includes(o));
  for (let k = 0; k < 60 * 6; ++k) game.update(1 / 60, STILL);
  assert.ok(T.people.includes(o) && !o.down && o.health === 100);
});

test('people and police are spread evenly over the map, also after a while and after a panic', () => {
  const game = new Game({level: 5, seed: 3, place: 'city', lesson: 0}), T = game.traffic;
  const blocks = () => T.blockCounts(), quarters = () => T.quarterCounts(T.officers);
  assert.ok(T.people.filter(o => !o.cop).length === 64 && Math.max(...blocks()) <= 2 && blocks().filter(n => !n).length <= 2, `at the start ${blocks()}`);
  assert.deepEqual(quarters(), [1, 1, 1, 1]);
  const run = seconds => { for (let k = 0; k < 30 * seconds; ++k) { game.update(1 / 30, STILL); game.events.length = 0; } };
  run(60);
  const later = blocks();
  assert.ok(later.filter(n => !n).length <= 12 && Math.max(...later) <= 4, `after a minute ${later}`);
  assert.deepEqual(quarters(), [1, 1, 1, 1]);
  // Everybody runs into one corner of the city, all officers come to one quarter.
  T.people.forEach((o, k) => { const [x, y] = C.blockLoop(k % 2, 0)[k % 4]; Object.assign(o, {x: x + k % 5 * 0.4, y}); T.settle(o); });
  run(150);
  const after = blocks();
  assert.ok(Math.max(...after) <= 5 && after.filter(n => !n).length <= 12, `after the panic ${after}`);
  assert.deepEqual(quarters(), [1, 1, 1, 1]);
});
