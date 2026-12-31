// The story campaign and the conversations: the same rules as in the Windows edition, and somebody plays all 25 scenes.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import * as C from '../../site/play/city.mjs';
import * as T from '../../site/play/tale.mjs';
import {Chat, cityTalk, hasTime} from '../../site/play/talk.mjs';
import {FOLK, TALE, TALE_SAID, TALKS} from '../../site/play/data.mjs';
import {WEAR} from '../../site/play/wear.mjs';
import {Game} from '../../site/play/game.mjs';
import {floorAt, homeOf} from '../../site/play/indoors.mjs';
import {gateSeconds} from '../../site/play/rules.mjs';

const golden = JSON.parse(fs.readFileSync(new URL('./city.json', import.meta.url), 'utf8'));
const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, X = C.CX * 100, EVENTS = ['', 'send', 'meet', 'done', 'failed', 'half'];
class Hash {
  h = 2166136261;
  add(...numbers) { for (const v of numbers) for (let k = 0; k < 4; ++k) this.h = Math.imul(this.h ^ (v >>> (8 * k) & 255), 16777619); return this; }
  place(p) { this.add(p.house, p.level); const [x, y] = p.house < 0 ? [X, 0] : p.at; return this.add(Math.floor(x - X + 0.5 + 1e-6), Math.floor(y + 0.5 + 1e-6)); }
  get value() { return this.h >>> 0; }
}

test('the places, the times and the course of every scene are those of the Windows edition', () => {
  const all = new Hash(), town = [];
  for (let i = 0; i < 14; ++i) for (let j = 0; j < 14; ++j) town.push({x: i * 3000 - 19500 + X, y: j * 3000 - 19500, sx: 1560 + i * 16, sy: 1800 - j * 16, signX: i % 2 ? 1 : -1, signY: j % 2 ? 1 : -1,
    pick: C.hash(i, j, 1337), floors: 1 + i * j % 30, hospital: i === 3 && j === 5, station: i === 5 && j === 3});
  for (let turn = 0; turn < 6; ++turn) {
    const some = town.slice(turn * 9), home = T.homeIn(some, [26300 - turn * 900 + X, turn * 700]);
    all.add(home);
    if (home < 0) continue;
    const room = T.roomIn(some, home);
    all.place(room);
    for (let n = 0; n < T.LAST; ++n) for (const plain of [false, true]) {
      const act = Math.floor(n / T.SCENES), scene = n % T.SCENES, to = T.placesFor(some, home, act, scene, plain);
      for (const p of to) all.place(p);
      all.place(T.personIn(some, home, act, scene));
      const seconds = T.secondsFor(act, scene, room, to, plain), run = new T.Run();
      all.add(Math.floor(seconds * 1000 + 0.5 + 1e-6));
      all.add(Math.floor(T.parFor(act, scene, room, to, plain) + 0.5));
      if (scene < T.TAPES) all.place(T.tapeIn(some, home, act, scene));
      run.begin(act, scene, plain, seconds, turn);
      let alive = 0;
      for (let k = 0; k < 1200 && !run.over; ++k) {
        if (k % 9 === 8 && alive > 0) --alive;
        if (k % 40 === 39) ++run.got;
        if (run.what === 'talk' && k % 60 === 50) { run.hear(); all.add(EVENTS.indexOf(run.hearEnd())); }
        const e = run.update(0.25, alive, k % 100 < 90 && !(turn > 2 && k > 200));
        if (e === 'send') { ++alive; all.add(run.nextType); }
        all.add(EVENTS.indexOf(e));
      }
      all.add(run.sent);
      all.add(Math.floor(run.took * 4 + 0.5));
    }
    for (const kept of [0, TALKS.kept.all]) {
      all.place(T.personIn(some, home, T.ACTS - 1, T.SCENES - 1, kept));
      for (const k of [0, 1, 2]) all.place(T.besideIn(some, home, kept, k));
    }
  }
  assert.equal(all.value, golden.tale);
});

test('every way through a conversation comes to an end, and everything can be heard', () => {
  const walk = (all, picks, heard, kept) => {
    const c = new Chat(all);
    for (const k of picks) assert.ok(c.choose(k));
    heard.add(c.at);
    assert.ok(picks.length < 12, 'it ends');
    if (c.over) { kept.add(c.kept); return; }
    assert.ok(c.open.length >= 1 && c.open.length <= 4 && !c.choose(4) && !c.choose(-1));
    c.open.forEach((_, k) => walk(all, [...picks, k], heard, kept));
  };
  const K = TALKS.kept, bits = {0: 0, 4: K.asked, 6: K.twelve, 7: K.forgave, 9: K.hour};
  TALKS.cast.forEach((c, n) => {
    const heard = new Set(), kept = new Set();
    walk(c.all, [], heard, kept);
    assert.equal(heard.size, c.all.length, c.who);
    assert.deepEqual([...kept].sort((a, b) => a - b), bits[n] ? [0, bits[n]] : [0], c.who);
    for (const [shape] of c.look.worn) assert.ok(WEAR[shape], shape);
  });
  FOLK.roles.forEach((r, k) => { if (hasTime(k)) for (const woman of [false, true]) for (const explorer of [false, true]) { const heard = new Set(); walk(cityTalk(k, woman, 'x', 'Hello.', explorer), [], heard, new Set()); assert.equal(heard.size, explorer ? 3 : 4); } });
});

test('all five cities have a house with a seventh floor, and every place of the story can be reached on foot', () => {
  for (const [act, a] of TALE.acts.entries()) {
    C.useMap(a.map);
    const houses = C.cityPlan().houses, plans = houses.map(h => h.plan), home = T.homeIn(plans, [0, 0]);
    assert.ok(home >= 0 && plans[home].floors >= 8, a.name);
    const free = p => assert.ok(homeOf(houses[p.house]).on(p.level).free(p.at) || p.level === plans[p.house].floors, `${a.name} ${p.house} ${p.level}`);
    free(T.roomIn(plans, home));
    for (let scene = 0; scene < T.SCENES; ++scene) for (const plain of [false, true]) {
      for (const p of T.placesFor(plans, home, act, scene, plain)) { assert.ok(p.house >= 0 && p.level <= plans[p.house].floors); free(p); }
      const who = T.personIn(plans, home, act, scene);
      if (T.sceneOf(act, scene).who >= 0) free(who);
    }
    if (act === T.ACTS - 1) for (let kept = 0; kept <= TALKS.kept.all; ++kept) {
      const her = T.personIn(plans, home, act, T.SCENES - 1, kept), beside = T.companyOf(kept).map((_, k) => T.besideIn(plans, home, kept, k));
      assert.equal(her.level, kept & TALKS.kept.asked ? plans[home].floors : TALE.sixth, 'at her table, or on the roof');
      for (const p of [her, ...beside]) free(p);
      for (const p of beside) assert.ok(p.level === her.level && Math.hypot(p.at[0] - her.at[0], p.at[1] - her.at[1]) < 140, 'next to her');
    }
  }
  C.useMap(0);
});

// ---- somebody plays them ----------------------------------------------------------------------------

/** A player who is where the story wants them to be: goes there in one step, but does everything else by the rules. */
function play(act, {scene = 0, kept = 0, explorer = false, pick = () => 0, seconds = 400} = {}) {
  C.useMap(TALE.acts[act].map);
  const g = new Game({seed: 7 + act, explorer, tale: {act, scene, kept}}), t = g.tale, p = g.player, heard = [], done = [], said = new Set();
  const step = (input = {}) => {
    g.update(1 / 30, {...STILL, ...input});
    for (const e of g.events.splice(0)) {
      if (e.type === 'radio') heard.push(...e.lines.map(l => l[2]));
      if (e.type === 'voice') said.add(e.name);
      if (e.type === 'sceneDone') done.push(e);
      if (e.type === 'act') done.act = true;
      if (e.type === 'actDone') done.won = true;
      if (e.type === 'ending') done.ending = e;
    }
  };
  const put = (x, y, z) => { Object.assign(p, {x, y, z, vx: 0, vy: 0, rise: 0, leap: null, falls: false}); g.indoors.update(0); };
  return {g, t, p, heard, done, said, step, put, run() {
    for (let k = 0; k < seconds * 30 && !t.finished; ++k) {
      p.health = p.maxHealth;
      const r = t.run, m = t.marks()[0];
      if (t.wait > 0 || !m && !t.vault) { step(); continue; }
      if (t.vault) { if (g.state !== 'complete') { g.state = 'complete'; g.doneAt = g.time; } step(); continue; }
      if (r.what === 'take' && k % 10 === 0) { const q = t.things[0]; put(q.x, q.y, q.z); }
      if (r.what === 'leave') put(m.x, m.y, C.groundAt(m.x, m.y));
      if ((r.what === 'beat' || r.what === 'hold') && !t.there) { const q = t.spot(t.places[0]); put(q.x, q.y, q.z); }
      if (k % 25 === 0) for (const o of g.heist.crew) if (!o.dead) { g.hurtMachine(o, 1e6, false); break; }
      if (r.what === 'talk') {
        const o = t.person;
        if (!g.talks.on) {
          const a = k * 0.7, near = [o.x + Math.cos(a) * 1.3, o.y + Math.sin(a) * 1.3];
          if (homeOf(o.house).on(Math.min(o.level, o.house.plan.floors - 1)).free(near.map(v => v * 100)) || o.level === o.house.plan.floors) put(...near, o.z);
          step({yaw: Math.atan2(o.y - p.y, o.x - p.x), use: k % 2 === 0});
          continue;
        }
        if (k % 8 === 0) g.talks.choose(pick(g.talks.view, t.scene));
      }
      step();
    }
    return this;
  }};
}

for (const explorer of [false, true]) test(`all 25 scenes one after the other${explorer ? ' in explorer mode' : ''}: every act is finished, and everybody has spoken`, () => {
  let kept = 0;
  const heard = new Set(), said = new Set();
  for (let act = 0; act < T.ACTS; ++act) {
    const one = play(act, {kept, explorer}).run();
    assert.ok(one.t.finished && one.done.act, `act ${act + 1}, scene ${one.t.scene + 1}: ${one.g.objective()}`);
    assert.deepEqual(one.done.map(d => d.scene), [0, 1, 2, 3, 4]);
    assert.equal(one.g.level, act * 5 + 4);
    assert.equal(one.g.vault, act + 1);
    if (explorer) assert.equal(one.g.heist.crew.length, 0);
    kept = one.t.kept;
    for (const id of one.heard) heard.add(id);
    for (const id of one.said) said.add(id);
  }
  TALKS.cast.forEach((c, k) => assert.equal(said.has(c.all[0][0]), k !== TALKS.roof, c.who)); // she was not asked to come along
  assert.ok(heard.has('Tale55j'));
  // The first answer everywhere: the machine goes home, Wick is forgiven, and the clock runs.
  const K = TALKS.kept;
  assert.equal(kept, K.twelve | K.forgave);
  C.useMap(0);
});

test('two endings, and what was said before is remembered', () => {
  const K = TALKS.kept, end = kept => T.linesOf(4, 4, 'end', false, kept).map(l => l[2]);
  assert.notEqual(end(0)[0], end(K.hour)[0]);
  assert.notEqual(end(0).at(-2), end(K.forgave).at(-2));
  assert.equal(T.crewOf(4, 3, K.twelve).length, T.crewOf(4, 3, 0).length - 2);
  const one = play(4, {scene: 3, pick: v => v.answers.length - 1}).run();
  assert.equal(one.t.kept, K.hour);
  assert.ok(one.heard.includes('Tale55b') && !one.heard.includes('Tale55e'));
  // Whoever plays the scene again decides again.
  const two = play(4, {scene: 3, kept: K.hour | K.forgave}).run();
  assert.equal(two.t.kept, K.forgave);
  C.useMap(0);
});

test('the end: home to Rosa after the last vault, not alone, and the clock goes on', () => {
  const K = TALKS.kept, X_ = TALE.end.clock;
  for (const [kept, level, company, clock, first] of [[0, TALE.sixth, 1, X_[1], 'T_Rosa4a'], [K.asked | K.twelve | K.hour, -1, 2, X_[2], 'T_Rosa5a']]) for (const explorer of [false, true]) {
    const one = play(4, {scene: 4, kept, explorer}), {g, t, p} = one;
    one.step();
    assert.ok(t.vault && !g.machines.some(m => m.type === 4), 'the old guard is no enemy any more');
    assert.equal(g.machines.length, explorer ? 0 : g.crewSize);
    g.guard(false);
    g.radio('secured');
    one.step();
    assert.ok(!one.heard.some(id => id.startsWith('Guard')) && one.heard.includes('Done5'));
    // The gate is held open for longer.
    g.state = 'searching';
    Object.assign(p, {x: g.maze.x(g.maze.box), y: g.maze.y(g.maze.box)});
    g.takeCoin();
    assert.ok(Math.abs(g.gateTotal / gateSeconds(g.maze.path(g.maze.box, g.maze.entrance).length, g.level) - 1.5) < 1e-9);
    g.state = 'complete';
    g.machines = [];
    [p.x, p.y] = [-8, 0];
    one.step();
    assert.ok(one.done.won && t.wait > 0 && !one.done.length && one.heard.includes('Tale55l'), 'the act is won, and it goes on');
    for (let k = 0; k < 11 * 30 && !t.homeward; ++k) one.step();
    const home = t.houses[t.home];
    assert.ok(t.homeward && !t.vault && g.indoors.at(p.x, p.y) === home && g.indoors.level(home, p.z) === TALE.seventh, 'in the room where it began');
    assert.equal(g.indoors.level(home, t.person.z), level < 0 ? home.plan.floors : level);
    assert.equal(t.company.length, company);
    assert.equal(t.marks().length, 1);
    // Whoever falls down on the way begins this way again, not the vault.
    p.health = 0.1;
    g.hurtPlayer(1e6, {x: p.x + 1, y: p.y});
    for (let k = 0; k < 120; ++k) one.step();
    assert.ok(!p.dead && t.homeward && t.person && Math.abs(p.z - floorAt(TALE.seventh)) < 0.5);
    one.run();
    assert.ok(t.finished && one.done.act && one.said.has(first) && one.said.has('T_Rosa4e'));
    assert.deepEqual([one.done.ending.from, one.done.ending.to], [X_[0], clock]);
    assert.ok(one.heard.includes(one.done.ending.with) && one.heard.includes('Tale55j'));
    assert.deepEqual(one.done.map(d => d.scene), [4]);
  }
  // While somebody is still talking the page does not come.
  const slow = play(4, {scene: 4});
  slow.g.talking = true;
  slow.run();
  assert.ok(slow.t.finished, 'but not for ever');
  C.useMap(0);
});

test('what the player knows by then is not said again, and nobody knows the voice on the tapes before the truth', () => {
  const fourth = play(3, {scene: 4});
  fourth.g.radio('enter');
  fourth.g.radio('secured');
  fourth.g.radio('guard');
  fourth.step();
  assert.ok(!fourth.heard.includes('Enter4') && !fourth.heard.includes('Done4') && fourth.heard.includes('Guard4'));
  const roof = play(4, {scene: 3});
  roof.g.guard(false);
  roof.step();
  assert.ok(!roof.heard.some(id => id.startsWith('Guard')), 'the guard of a scene has its own words');
  const before = T.checkedTale({scene: 18, done: 7}), after = T.checkedTale({scene: 19, done: 7});
  assert.deepEqual([T.tapeVoice(before), T.tapesTitle(before)], ['A WOMAN ON A TAPE', 'THE TAPES']);
  assert.deepEqual([T.tapeVoice(after), T.tapesTitle(after)], ['ROSA', "ROSA'S TAPES"]);
  // Two of the vaults ask for speed: the time for the rank S.
  const quick = play(1, {scene: 4});
  assert.ok(quick.t.extra === 'quick' && quick.t.par === Math.floor(quick.g.par) && quick.t.hasStar);
  C.useMap(0);
});

test('explorers have a task and words of their own in every scene without a fight', () => {
  const said = new Set(), tasks = new Set(), things = new Set();
  let scenes = 0;
  TALE.acts.forEach((a, act) => a.scenes.forEach((s, scene) => {
    if (T.goalFor(s, true) === s.what) return;
    ++scenes;
    said.add(s.said.startPlain.at(-1));
    tasks.add(s.plain);
    things.add(s.plainThing);
  }));
  assert.equal(T.small(TALE.acts[4].scenes[1].plain), 'Find the letter to Rosa');
  assert.ok(scenes === 10 && said.size === 10 && tasks.size === 10 && things.size >= 6);
});

test('the campaign begins on the seventh floor without the torch, and time rewinds to the beginning of a scene', () => {
  const one = play(0), {g, t, p} = one;
  assert.equal(g.indoors.level(g.indoors.at(p.x, p.y), p.z), 6);
  for (let k = 0; k < 30; ++k) one.step({torch: true});
  assert.ok(!g.torch.lit, 'the torch has to be found first');
  one.put(t.things[0].x, t.things[0].y, t.things[0].z);
  for (let k = 0; k < 40; ++k) one.step();
  for (let k = 0; k < 10; ++k) one.step({torch: true});
  assert.ok(g.torch.lit, 'now it burns');
  while (t.scene === 0) one.step();
  const {x, y} = t.back;
  for (let k = 0; k < 90; ++k) one.step();
  assert.ok(g.heist.standing > 0, 'they come up');
  const m = g.heist.crew[0];
  assert.ok(g.indoors.at(m.x, m.y) === t.houses[t.home] && m.z < p.z - 3, 'from below');
  g.hurtPlayer(1e6, m);
  for (let k = 0; k < 90 && g.respawn > 0; ++k) one.step();
  assert.ok(!p.dead && t.scene === 1 && Math.hypot(p.x - x, p.y - y) < 1 && Math.abs(p.z - floorAt(6)) < 0.5, 'back in the room');
  assert.equal(t.run.sent, 0);
  // A scene with a clock: whoever is too slow begins again.
  const late = play(2, {scene: 2}), before = late.t.run.left;
  for (let k = 0; k < (before + 5) * 30 && late.t.run.left <= before && !late.t.fell; ++k) { late.p.health = late.p.maxHealth; late.step(); }
  assert.ok(late.t.fell || late.g.respawn > 0, 'too late');
  C.useMap(0);
});

test('machines come up the stairs to a player who waits, and fight there', () => {
  let hits = 0, near = 0;
  for (const act of [1, 4]) {
    const one = play(act), {g, t, p} = one;
    for (let k = 0; k < 40 * 30 && !(hits && near); ++k) {
      const was = p.health;
      p.health = Math.max(p.health, p.maxHealth * 0.9);
      one.step();
      if (p.health < Math.min(was, p.maxHealth * 0.9) - 0.1) ++hits;
      if (g.heist.crew.some(m => !m.dead && Math.abs(m.z - p.z) < 1 && Math.hypot(m.x - p.x, m.y - p.y) < 9)) ++near;
    }
    assert.ok(near > 0, `act ${act + 1}: somebody comes to the seventh floor`);
    assert.ok(hits > 0, `act ${act + 1}: and hits the player`);
    hits = near = 0;
    assert.ok(t.things.length === 0);
  }
  C.useMap(0);
});

test('stars: earned by the rules, counted once, and lost by a shot, a fall or a slow way', () => {
  const quiet = play(1, {scene: 1}), {t, g} = quiet;
  assert.equal(t.extra, 'quiet');
  while (t.scene === 1 && !quiet.done.length) { quiet.put(t.things[0].x, t.things[0].y, t.things[0].z); quiet.step(); }
  assert.ok(g.records.of('stars') === 1 << 6);
  const loud = play(1, {scene: 1});
  loud.g.fire(loud.g.weaponSpec || {range: 10, damage: 1, pellets: 1, spread: 0});
  assert.ok(loud.t.run.shots > 0 && !loud.t.hasStar, 'one shot is enough');
  const hurt = play(0, {scene: 1});
  hurt.step();
  hurt.g.hurtPlayer(hurt.p.maxHealth * 0.4, {x: hurt.p.x + 1, y: hurt.p.y});
  hurt.step();
  assert.ok(hurt.t.extra === 'whole' && !hurt.t.hasStar, 'too much health');
  const late = play(0);
  late.t.run.took = late.t.par + 1;
  assert.ok(late.t.extra === 'quick' && !late.t.hasStar);
  const fell = play(4, {scene: 3});
  fell.step();
  fell.g.hurtPlayer(1e6, {x: fell.p.x + 1, y: fell.p.y});
  for (let k = 0; k < 120; ++k) fell.step();
  assert.ok(fell.t.extra === 'steady' && !fell.t.hasStar && !fell.p.dead, 'also after time went back');
  // The time for a star is enough for somebody who runs, in all five cities.
  for (const [act, a] of TALE.acts.entries()) {
    C.useMap(a.map);
    const plans = C.cityPlan().houses.map(h => h.plan), home = T.homeIn(plans, [0, 0]), room = T.roomIn(plans, home);
    for (let scene = 0; scene < T.SCENES; ++scene) for (const plain of [false, true]) {
      const to = T.placesFor(plans, home, act, scene, plain), par = T.parFor(act, scene, room, to, plain), clock = T.secondsFor(act, scene, room, to, plain);
      assert.ok(par >= 20 && par < 600, `${act + 1}.${scene + 1}: ${par}`);
      if (clock && T.sceneOf(act, scene).what !== 'hold') assert.ok(par < clock, 'quicker than the clock');
    }
  }
  C.useMap(0);
});

test('two tapes in the house of every act: they can be reached, are heard once, and stay found', () => {
  for (let act = 0; act < T.ACTS; ++act) {
    const one = play(act), {t, g, p} = one, lying = [...t.tapes];
    assert.equal(lying.length, T.TAPES);
    one.step();
    for (const q of lying) {
      const h = t.houses[t.home];
      assert.ok(q.level === h.plan.floors || homeOf(h).on(q.level).free([q.x * 100, q.y * 100]), `act ${act + 1}, floor ${q.level + 1}`);
      p.health = p.maxHealth;
      one.put(q.x, q.y, q.z);
      for (let k = 0; k < 3; ++k) one.step();
      assert.ok(one.heard.includes(`TaleTape${q.n + 1}`), `tape ${q.n + 1}`);
      assert.ok(!g.things.some(o => o.indoors && Math.hypot(o.x - q.x, o.y - q.y) < 1 && Math.abs(o.z - q.z) < 1), 'nothing else lies there');
    }
    assert.equal(g.records.of('tapes'), 3 << act * 2);
    const again = new Game({seed: 3, tale: {act, scene: 0, kept: 0}, tally: g.records.tally});
    if (again.records.of('tapes')) assert.equal(again.tale.tapes.length, 0, 'never twice');
  }
  C.useMap(0);
});

test('the guard of the last roof goes back in time twice, and falls only then', () => {
  const one = play(4, {scene: 3}), {t, g, p} = one, q = t.spot(t.places[0]);
  let m = null;
  for (let k = 0; k < 600 && !m; ++k) { p.health = p.maxHealth; one.put(q.x, q.y, q.z); one.step(); m = g.heist.crew.find(o => o.past); }
  assert.ok(m && m.type === 4, 'the first one is the guard');
  for (let k = 0; k < 40; ++k) { p.health = p.maxHealth; one.step(); }
  for (const had of [1, 2]) {
    g.hurtMachine(m, 1e6);
    assert.ok(!m.dead && m.health > 0, 'not yet');
    p.health = p.maxHealth;
    one.step();
    assert.equal(m.had, had);
    assert.ok(m.health > m.maxHealth * TALE.rewinds.gives, 'some of its health is back');
    assert.ok(one.heard.includes(TALE.rewinds.said[had - 1]));
  }
  g.hurtMachine(m, 1e6);
  assert.ok(m.dead, 'then it is over');
  C.useMap(0);
});

test('machines get in the way where something has to be found, and somebody speaks in the middle', () => {
  const one = play(2), {t, g, p} = one;
  assert.equal(t.run.what, 'take');
  for (let k = 0; k < 30 * 25 && t.run.sent < 2; ++k) { p.health = p.maxHealth; one.step(); }
  assert.ok(t.run.sent >= 2 && g.heist.standing > 0);
  assert.ok(one.heard.includes('Tale30') && one.heard.indexOf('Tale30') < one.heard.indexOf('Tale31a'), 'first what happened before');
  for (const _ of [0, 1]) { const q = t.things[0]; one.put(q.x, q.y, q.z); p.health = p.maxHealth; one.step(); one.step(); }
  assert.equal(one.heard.filter(id => id === 'Tale31m').length, 1);
  C.useMap(0);
});

test('what was played can be read from an older save, and nothing else can', () => {
  assert.deepEqual(T.checkedTale({scene: 6, done: 1, kept: 3}), {scene: 6, done: 1, kept: 3, seen: 0x7f});
  assert.deepEqual(T.checkedTale({scene: 0, done: 0, kept: 0, seen: 5}), {scene: 0, done: 0, kept: 0, seen: 5});
  assert.deepEqual(T.checkedTale({scene: 99, done: -1, kept: 'x', seen: 1 << 26}), {scene: 0, done: 0, kept: 0, seen: 0});
  const t = T.checkedTale({scene: 6, done: 1});
  assert.ok(T.isPast(t, 4) && T.isPast(t, 5) && !T.isPast(t, 6));
});

test('one can talk to the people of the city', () => {
  C.useMap(0);
  const g = new Game({level: 5, seed: 3, lesson: 99, place: 'city'}), p = g.player, names = [];
  g.errands.board.left = g.heist.quest.left = 1e9;
  let o = null;
  for (let k = 0; k < 600 && !o; ++k) { g.update(1 / 30, STILL); o = g.traffic.people.find(q => !q.cop && !q.keeper && !q.folk && hasTime(q.role ?? 0) && !q.down && q.state !== 'flee'); }
  assert.ok(o, 'somebody is in the street');
  Object.assign(p, {x: o.x + 1, y: o.y, z: o.z || 0});
  g.folk.talkTo(o);
  assert.equal(g.talks.view.answers.length, 5);
  const at = [o.x, o.y];
  for (let k = 0; k < 60; ++k) { g.update(1 / 30, STILL); names.push(...g.events.splice(0).filter(e => e.type === 'voice').map(e => e.name)); }
  assert.ok(Math.hypot(o.x - at[0], o.y - at[1]) < 0.5, 'stands still');
  g.talks.choose(2);
  assert.match(g.talks.view.text, /./);
  assert.equal(g.talks.view.answers.length, 4);
  g.talks.choose(3);
  assert.ok(!g.talks.on, 'goodbye');
  g.folk.talkTo(o);
  p.x += 6;
  g.update(1 / 30, STILL);
  assert.ok(!g.talks.on, 'who walks away ends it');
});

test('every word of the story is recorded, from the same words', () => {
  const plan = fs.readFileSync(new URL('../../Scripts/sounds.py', import.meta.url), 'utf8').replace(/\[[a-z ,'-]+\] ?/gi, ''), missing = [];
  const need = (name, text) => {
    if (!fs.existsSync(new URL(`../../site/play/sound/${name}.mp3`, import.meta.url)) || !fs.existsSync(new URL(`../../Sounds/${name}.wav`, import.meta.url))) missing.push(name);
    if (!plan.includes(text.replace(/'/g, "\\'")) && !plan.includes(text)) missing.push(text);
  };
  for (const c of TALKS.cast) for (const [id, text] of c.all) { need(id, text); if (c.who === 'THE OLD GUARD' || id.startsWith('T_Coat')) need(id + 'M', text); }
  FOLK.roles.forEach((r, k) => { if (hasTime(k)) for (const w of r.woman[0] ? ['W', 'M'] : ['M']) TALKS.answers[k].forEach((text, n) => need(`${r.voice}${w}Ask${n + 1}`, text)); });
  for (const id of Object.keys(TALE_SAID)) if (!fs.existsSync(new URL(`../../site/play/voice/${id}.mp3`, import.meta.url))) missing.push(id);
  assert.deepEqual(missing, []);
});
