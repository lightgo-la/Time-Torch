// The parts of the tutorial after the first vault: the city, the weapons, the zombies and the battle royale.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import {Game, LESSONS} from '../../site/play/game.mjs';
import * as L from '../../site/play/lessons.mjs';
import {LEARN} from '../../site/play/data.mjs';
import {homeOf, floorAt} from '../../site/play/indoors.mjs';
import {foot, top} from '../../site/play/houses.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
const make = more => {
  const g = new Game({level: 5, seed: 4, place: 'city', lesson: LESSONS.length, lessons: 0, ...more}), all = [];
  const run = (seconds, input = {}) => { for (let t = 0; t < seconds; t += 1 / 40) { g.player.health = g.player.maxHealth; g.update(1 / 40, {...STILL, ...input}); all.push(...g.events.splice(0)); } };
  return {g, all, run, put: (x, y, z = 0.15) => Object.assign(g.player, {x, y, z, foot: z}), title: () => g.learn.on ? g.learn.text.title : '-', told: type => all.filter(e => e.type === type)};
};

test('every step is explained for keys, gamepad and touch, and Wick says something to it', () => {
  assert.equal(L.STEPS.length, 21);
  assert.equal(L.PARTS.slice(1).reduce((n, p) => n + p.size, 0), L.STEPS.length);
  assert.equal(L.PARTS[L.HEIST].size, LESSONS.length);
  for (const s of L.STEPS) {
    for (const k of ['title', 'keys', 'pad', 'touch']) assert.ok(s[k].length > 2, `${s.title} ${k}`);
    assert.ok(fs.existsSync(new URL(`../../site/play/voice/${s.say[2]}.mp3`, import.meta.url)), s.say[2]);
  }
  for (const [n] of L.STEPS.entries()) assert.ok(!L.done(n, {}), `step ${n} does not end by itself`);
});

test('the marker never shows a thing or somebody behind the wall to the neighbours', () => {
  const {g, run, put} = make();
  run(1);
  const seen = {things: 0, people: 0, elsewhere: 0};
  for (const house of g.indoors.houses.filter((_, k) => k % 7 === 0)) {
    for (let level = 0; level < Math.min(3, homeOf(house).floors); ++level) {
      const p = homeOf(house).on(level).lie[0];
      if (!p) continue;
      put(p[0] / 100, p[1] / 100, floorAt(level)); run(0.3);
      for (const title of ['TAKE SOMETHING', 'TALK TO SOMEBODY']) {
        g.learn.step = L.STEPS.findIndex(s => s.title === title) - L.PARTS[L.CITY].first;
        const goal = g.learn.find(house, level), where = goal && g.indoors.at(goal.x, goal.y);
        if (!goal) continue;
        assert.ok(where === house || !where, `${title}: in this house, or outside`);
        if (where) ++seen[title[1] === 'A' && title[2] === 'K' ? 'things' : 'people']; else ++seen.elsewhere;
      }
      g.learn.step = 0;
    }
  }
  assert.ok(seen.things > 20 && seen.people > 5, JSON.stringify(seen));
});

test('the part about the city: a house, the stairs, a thing, a talk, a shop, the bag, clothes and a photo', () => {
  const {g, run, put, title, told} = make(), money = g.folk.money;
  assert.equal(title(), 'GO INSIDE', 'it begins by itself after the first vault');
  run(1);
  const goal = g.learn.goal, house = g.indoors.houses.find(h => h.doors.some(d => Math.hypot(d.outside[0] / 100 - goal.x, d.outside[1] / 100 - goal.y) < 0.01));
  assert.ok(house, 'the marker stands in front of a door');
  const home = homeOf(house), at = (p, level) => put(p[0] / 100, p[1] / 100, floorAt(level));
  at(foot(home.flights[0]), 0); run(1.4);
  assert.equal(title(), 'GO UP');
  assert.ok(Math.hypot(g.learn.goal.x - g.player.x, g.learn.goal.y - g.player.y) < 1, 'the marker stands at the stairs');
  at(top(home.flights[0]), 1); run(1.4);
  assert.equal(title(), 'TAKE SOMETHING');
  for (let level = 0; level < 3 && title() === 'TAKE SOMETHING'; ++level) for (const p of home.on(level).lie) { at(p, level); run(0.6); }
  assert.equal(title(), 'TALK TO SOMEBODY');
  // Somebody in the street, or a guest in a house: the marker shows who.
  put(g.indoors.houses[0].doors[0].outside[0] / 100, g.indoors.houses[0].doors[0].outside[1] / 100); run(3);
  const who = g.folk.here.filter(o => !o.keeper && !o.cop && !o.down && Math.abs(o.z - 0.15) < 1).sort((a, b) => Math.hypot(a.x - g.player.x, a.y - g.player.y) - Math.hypot(b.x - g.player.x, b.y - g.player.y))[0];
  assert.ok(who, 'somebody is there');
  put(who.x - 1.2, who.y); run(0.05); run(0.1, {use: true}); run(1.4);
  assert.equal(title(), 'GO SHOPPING', 'a talk ends the step');
  const shop = g.indoors.houses.find(h => h.kind === 0);
  put(shop.x, shop.y); run(2);
  const keeper = g.folk.here.find(o => o.keeper && o.house === shop);
  put(...keeper.front); run(0.1, {use: true}); run(1.4);
  assert.equal(told('shop').length, 1);
  assert.equal(title(), 'YOUR ITEMS');
  g.learn.note('packed'); run(1.4); // both windows belong to the page
  assert.equal(title(), 'YOUR CHARACTER');
  g.learn.note('dressed'); run(1.4);
  assert.equal(title(), 'TAKE A PHOTO');
  g.learn.note('photos'); run(1.4);
  assert.equal(title(), '-');
  assert.deepEqual(told('learned').map(e => [e.part, e.prize]), [[L.CITY, LEARN.prize]]);
  assert.ok(g.folk.money >= money + LEARN.prize);
  assert.ok(L.finished(g.learn.memory, L.CITY));
  g.learn.begin(L.CITY);
  g.learn.step = 7; g.learn.note('photos'); run(1.4);
  assert.equal(told('learned')[1].prize, 0, 'the prize is there once');
});

test('the part about the weapons: the machines at the gate sleep until the player can shoot, and then wake up', () => {
  const {g, run, title} = make({place: 'gate', lessons: 1 << L.CITY});
  assert.equal(title(), '-', 'it does not begin by itself');
  g.learn.begin(L.WEAPONS);
  run(4);
  const near = g.machines.filter(m => m.distance < 20);
  assert.ok(near.length > 0 && !g.machines.some(m => m.hunting), 'they stand there and do nothing');
  assert.equal(title(), 'AIM');
  run(1.4, {aim: true});
  assert.equal(title(), 'FIRE THREE SHOTS');
  for (let k = 0; k < 3; ++k) { run(0.1, {aim: true, fire: true}); run(0.6, {aim: true}); }
  assert.equal(title(), 'RELOAD');
  assert.ok(!g.machines.some(m => m.hunting), 'also when they hear shots');
  assert.equal(g.traffic.level, 0, 'nobody calls the police at the gate');
  run(0.1, {reload: true}); run(1.4);
  assert.equal(title(), 'CHANGE YOUR WEAPON');
  run(1); run(0.1, {weapon: 1}); run(0.3);
  assert.equal(title(), 'SWITCH ONE OFF');
  assert.ok(g.machines.some(m => m.hunting), 'now they are awake');
  g.hurtMachine(g.machines.find(m => !m.dead), 9999); run(1.4);
  assert.equal(title(), '-');
  assert.ok(L.finished(g.learn.memory, L.WEAPONS));
});

test('the part about the zombies is true: light and shots call them, and the player is faster than all of them', () => {
  const {g, run, title} = make({zombies: true});
  assert.equal(title(), 'LIGHT CALLS THEM');
  run(1.5, {torch: true});
  assert.equal(title(), 'GET AWAY');
  let fastest = 0;
  run(1, {forward: 1, sprint: true}); fastest = g.player.speed;
  for (let k = 0; k < 8 && title() === 'GET AWAY'; ++k) run(1, {forward: 1, sprint: true, yaw: k * Math.PI / 2});
  assert.equal(title(), 'NOISE CALLS THEM');
  assert.ok(g.machines.every(m => m.spec.speed < Math.max(fastest, 6)), `faster than all of them: ${fastest}`);
  run(0.1, {fire: true}); run(1.4);
  assert.equal(title(), 'PUT ONE TO REST');
  g.hurtMachine(g.machines[0], 9999); run(1.4);
  assert.equal(title(), '-');
});

test('the part about the battle royale: a better weapon, cover, the ring and a rival', () => {
  const {g, run, put, title} = make({rivals: 50});
  assert.equal(title(), 'FIND A BETTER WEAPON');
  run(0.5);
  assert.ok(g.learn.goal, 'the marker shows one');
  put(g.learn.goal.x, g.learn.goal.y); run(1.3);
  assert.equal(title(), 'TAKE COVER');
  const h = g.indoors.houses[0]; put(h.x, h.y); run(1.3);
  assert.equal(title(), 'STAY IN THE RING', 'every step can be read, also when it is done already');
  const r = g.royale.ring; put(r.nextX, r.nextY); run(1.3);
  assert.equal(title(), 'SWITCH ONE OFF');
  g.hurtMachine(g.everyMachine.find(m => m.rival !== undefined && !m.dead), 9999); run(1.4);
  assert.equal(title(), '-');
});

test('skipping is for good, and nothing begins that does not fit the mode', () => {
  const {g, run, title} = make();
  g.learn.stop(); run(1);
  assert.equal(title(), '-');
  assert.ok(L.settled(g.learn.memory, L.CITY) && !L.finished(g.learn.memory, L.CITY));
  assert.ok(!L.settled(g.learn.memory, L.ZOMBIES), 'the zombies are still new');
  assert.equal(L.next(L.checked(g.learn.memory) | 1, 0), -1);
  g.setMode(false, true); run(0.2);
  assert.equal(title(), 'LIGHT CALLS THEM', 'another mode has its own part');
  g.setMode(true, false); run(0.2);
  assert.equal(title(), '-', 'no zombies in explorer mode');
  assert.deepEqual(L.PARTS.map((p, k) => L.offered(k, true)), [true, true, false, false, false]);
  assert.equal(L.checked('x'), 0);
  assert.ok(!new Game({level: 5, seed: 4, lesson: LESSONS.length}).learn.on, 'without a memory there is nothing to learn');
  const fresh = new Game({level: 5, seed: 4, lesson: 0, lessons: 0});
  assert.ok(!fresh.learn.on, 'the first vault comes first');
  fresh.lesson = LESSONS.length - 1; fresh.deeds.secured = true; fresh.update(1 / 40, STILL);
  assert.equal(fresh.learn.part, L.CITY, 'and then the city');
});
