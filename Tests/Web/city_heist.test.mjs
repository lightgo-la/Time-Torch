// The side quest: help the police against the machines at a shop. A file of its own, so that it runs beside the other tests.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game} from '../../site/play/game.mjs';
import {Quest} from '../../site/play/heist.mjs';
import {HEIST} from '../../site/play/data.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};

test('side quest: asked, refused, forgotten, accepted, won, lost; never in explorer mode', () => {
  const q = new Quest();
  assert.ok(q.update(1000, false, 0) === '' && q.now === 'quiet' && q.answer(true) === '');
  const make = (more = {}) => { const g = new Game({level: 5, seed: 4, place: 'city', lesson: 99, ...more}), all = []; return {g, all, run(seconds, input = STILL, until = () => false) { for (let t = 0; t < seconds && !until(); t += 1 / 30) { g.update(1 / 30, input); all.push(...g.events.splice(0)); } }}; };
  const offered = (more, setup) => { const m = make(more); setup?.(m.g); m.run(40, STILL, () => m.g.heist.offered); assert.ok(m.g.heist.offered, 'the question comes'); return m; };

  let {g, all, run} = offered();
  const far = Math.hypot(g.heist.spot.x - g.player.x, g.heist.spot.y - g.player.y);
  assert.ok(far >= HEIST.near - 1 && far <= HEIST.far + 1 && g.heist.crew.length >= 3 && g.heist.crew.length <= 4 && g.heist.cops.length === 2 && all.some(e => e.type === 'radio'));
  const crew = [...g.heist.crew];
  run(5);
  assert.ok(crew.every(m => m.health === m.maxHealth) && g.heist.cops.every(o => o.health === 120), 'nobody shoots before the answer');
  g.heist.answer(false);
  assert.ok(!g.heist.offered && !g.heist.crew.length && g.traffic.people.every(o => !o.heist) && g.heist.quest.left >= HEIST.gap && g.heist.quest.left <= HEIST.gap + HEIST.gapMore);

  ({g, run} = offered());
  run(HEIST.offer + 1);
  assert.equal(g.heist.quest.now, 'quiet');

  // Accepted: the player stands beside, helps with shots, is not wanted for them, and gets the reward.
  ({g, all, run} = offered());
  g.heist.answer(true);
  run(3);
  assert.ok(g.heist.active && !g.heist.fire, 'they wait for the player');
  const s = g.heist.spot, side = [s.x - s.ax * 20, s.y - s.ay * 20];
  Object.assign(g.player, {x: side[0], y: side[1], maxHealth: 1e6, health: 5e5});
  g.torch.fuel = 0.2;
  g.traffic.people = g.traffic.people.filter(o => o.cop); // nobody walks into the line of fire
  g.traffic.keep = 1e9;
  for (let t = 0; t < 110 && g.heist.active; t += 1 / 30) {
    const m = g.heist.crew.find(o => !o.dead), p = g.player;
    // An officer in the line of fire: wait, for shooting one down stays a crime.
    const yaw = m ? Math.atan2(m.y - p.y, m.x - p.x) : 0, c = Math.cos(yaw), n = Math.sin(yaw);
    const clear = m && g.traffic.people.every(o => !o.cop || o.down || (o.x - p.x) * c + (o.y - p.y) * n < 0 || Math.abs((o.y - p.y) * c - (o.x - p.x) * n) > 1.6);
    const aim = m ? {yaw, pitch: 0, aim: true, assist: true, fire: clear} : {};
    g.update(1 / 30, {...STILL, ...aim});
    all.push(...g.events.splice(0));
  }
  assert.ok(all.some(e => e.type === 'heistWon') && g.heist.quest.stopped === 1, 'won');
  // The last shots of the helper are no crime either, later ones are.
  assert.ok(g.heist.excuses('shots', g.heist.spot.x, g.heist.spot.y) && !g.heist.excuses('shots', g.heist.spot.x + 200, g.heist.spot.y));
  const now = g.time;
  g.time += 6;
  assert.ok(!g.heist.excuses('shots', g.heist.spot.x, g.heist.spot.y));
  g.time = now;
  assert.ok(g.traffic.level === 0 && !all.some(e => e.type === 'wanted'), 'shots for the police are no crime');
  assert.ok(g.player.health === g.player.maxHealth && g.torch.fuel > 0.95);
  assert.ok(g.clothes.list.some(c => Math.hypot(c.x - s.x, c.y - s.y) < 1), 'something to put on lies there');
  run(3);
  assert.ok(!g.heist.crew.length && g.alive === g.crewSize, 'the crew of the vault is untouched');

  // Nobody comes: the machines get away. Going down loses it as well.
  ({g, all, run} = offered());
  g.heist.answer(true);
  run(HEIST.limit + 1);
  assert.ok(!g.heist.active && all.some(e => e.type === 'message' && e.text === 'THE ROBBERS ESCAPED'));
  ({g, run} = offered());
  g.heist.answer(true);
  g.hurtPlayer(1e4, {x: 0, y: 0});
  run(1);
  assert.equal(g.heist.quest.now, 'quiet');

  // The walk through the city with police behind, the first lessons, the vault and explorer mode are left alone.
  for (const more of [{explorer: true}, {lesson: 2}, {place: 'gate'}]) { const m = make(more); m.run(40); assert.equal(m.g.heist.quest.now, 'quiet'); }
});
