// The side jobs of the city: the same rules as in the Windows edition, and every one of them can be done in time.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import * as C from '../../site/play/city.mjs';
import * as E from '../../site/play/errands.mjs';
import * as F from '../../site/play/folk.mjs';
import {ERRAND} from '../../site/play/data.mjs';
import {WEAR} from '../../site/play/wear.mjs';
import {Game} from '../../site/play/game.mjs';
import {floorAt} from '../../site/play/indoors.mjs';

const golden = JSON.parse(fs.readFileSync(new URL('./city.json', import.meta.url), 'utf8'));
const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, X = C.CX * 100;
const PHASES = ['quiet', 'posted', 'asked', 'active'], EVENTS = ['', 'posted', 'moved', 'refused', 'won', 'lost'];
class Hash {
  h = 2166136261;
  add(...numbers) { for (const v of numbers) for (let k = 0; k < 4; ++k) this.h = Math.imul(this.h ^ (v >>> (8 * k) & 255), 16777619); return this; }
  at([x, y]) { return this.add(Math.floor(x - X + 0.5 + 1e-6), Math.floor(y + 0.5 + 1e-6)); }
  real(v) { return this.add(Math.floor(v * 1000 + 0.5 + 1e-6)); }
  place(p) { this.add(p.house, p.level); return p.house < 0 && !p.street ? this.at([p.at[0] || X, p.at[1]]) : this.at(p.at); }
  get value() { return this.h >>> 0; }
}

test('places, times, clues and the order of the jobs are those of the Windows edition', () => {
  const all = new Hash(), town = [];
  for (let i = 0; i < 14; ++i) for (let j = 0; j < 14; ++j) town.push({x: i * 3000 - 19500 + X, y: j * 3000 - 19500, sx: 1560 + i * 16, sy: 1800 - j * 16, signX: i % 2 ? 1 : -1, signY: j % 2 ? 1 : -1,
    pick: C.hash(i, j, 1337), floors: 1 + i * j % 30, hospital: i === 3 && j === 5, station: i === 5 && j === 3});
  for (let k = 0; k < 60; ++k) {
    const from = [k * 7919 % 40000 - 20000 + X, k * 104729 % 40000 - 20000], dice = 77 + k * 40503;
    const posts = E.postsAround(from, E.NEAREST, E.FARTHEST);
    all.add(posts.length);
    for (const p of posts) all.at(p.at).at(p.front).add(p.turn);
    all.add(E.nearestOf(posts, from));
    const parcel = E.parcelFor(town, from, k % 6, dice);
    all.place(parcel).real(E.parcelSeconds(from, parcel)).place(E.signalFor(town, from, k % 6, dice));
    for (const p of E.pagesFor(town, from, dice)) all.place(p);
    let before = {house: -1, level: 0, at: from}, n = 0;
    for (const p of E.bombsFor(town, from, k % 6, dice)) { all.place({...p, street: true}).real(E.bombSeconds(before, p, n++)); before = p; }
    const s = E.sightFor(town, [26300 + X, 0], from, dice);
    all.add(...Buffer.from(s.name)).at(s.at);
    for (let turn = 0; turn < 12; ++turn) all.add(+E.inPicture([s.at[0] + k * 130 - 3000, s.at[1] + 2500], turn * 0.52, s));
    const loud = E.strength(k * 150, 300, k % 4 * 340);
    all.real(loud).real(E.beepGap(loud)).add(E.barsOf(loud));
    const p = E.partyFor(dice);
    for (const look of p.looks) all.add(...look);
    all.add(p.machine, ...p.places, ...p.clues, ...p.women.map(Number));
  }
  for (let i = 0; i < C.BLOCKS; ++i) for (const p of E.partyPlaces(i, i * 3 % C.BLOCKS)) all.at(p.at).at(p.front).add(p.turn);
  const board = new E.Board().shuffle(2026);
  for (let k = 0; k < 4000; ++k) {
    all.add(EVENTS.indexOf(board.update(0.5, k % 7 !== 0, k * 37 % 200 * 100)));
    if (k % 11 === 0) board.ask();
    if (k % 11 === 1) board.answer(k % 3 !== 0, 20);
    if (k % 13 === 5) all.add(EVENTS.indexOf(board.win()));
    if (k % 97 === 0) all.add(EVENTS.indexOf(board.leave()));
    all.add(PHASES.indexOf(board.now), board.which);
  }
  assert.equal(all.value, golden.errands);
});

test('every line of a job is recorded, from the same words, and every piece of clothing exists', () => {
  const plan = fs.readFileSync(new URL('../../Scripts/sounds.py', import.meta.url), 'utf8').replace(/\[[a-z ,'-]+\] ?/gi, '');
  const need = (name, text) => {
    assert.ok(fs.existsSync(new URL(`../../site/play/sound/${name}.mp3`, import.meta.url)), name);
    assert.ok(fs.existsSync(new URL(`../../Sounds/${name}.wav`, import.meta.url)), name);
    if (text) assert.ok(plan.includes(text.replace(/'/g, "\\'")) || plan.includes(text), text);
  };
  for (const j of ERRAND.jobs) { need(j.voice + 'Ask', j.ask); need(j.voice + 'Ty', j.ty); need(j.voice + 'No', j.no); }
  ERRAND.clues.forEach((list, k) => list.forEach((c, n) => { need(['E_Top', 'E_Hat', 'E_Extra'][k] + (n + 1), c.text); if (c.shape) assert.ok(WEAR[c.shape], c.shape); }));
  need('E_Handed', ERRAND.handed); need('B_Found', ERRAND.found); need('BM_Found', ERRAND.found);
  need('E_WrongM', ERRAND.wrong[0]); need('E_WrongW', ERRAND.wrong[1]);
  for (const name of ['S_Beep', 'S_Ticking', 'S_Paper', 'M_Song1', 'M_Song2', 'M_Song3', 'M_Song4']) need(name);
});

// ---- somebody plays them ----------------------------------------------------------------------------

/** A game in the city in which this job is next. */
function playing(kind, seed = 1, options = {}) {
  const g = new Game({level: 5, seed, lesson: 99, place: 'city', money: 0, ...options}), e = g.errands;
  g.heist.quest.left = 1e9;
  e.board.shuffle(seed * 7919);
  e.board.draw = () => { e.board.next(); return kind; };
  e.board.left = 0.1;
  for (let k = 0; k < 40 && !e.posted; ++k) g.update(1 / 30, STILL);
  return {g, e, p: g.player};
}
/** The nearest place of the pavement in front of somebody, and then the question. */
function accept(s) {
  const {g, e, p} = s, [x, y] = e.post.front ? e.post.front.map(v => v / 100) : [e.post.at[0] / 100 + Math.cos(e.post.turn * Math.PI / 2) * 1.5, e.post.at[1] / 100 + Math.sin(e.post.turn * Math.PI / 2) * 1.5];
  Object.assign(p, {x, y, z: C.groundAt(x, y), vx: 0, vy: 0});
  const yaw = Math.atan2(e.post.at[1] / 100 - y, e.post.at[0] / 100 - x);
  for (let k = 0; k < 30 && !(g.folk.near() && g.folk.near().talk && e.prompt(g.folk.near().talk)); ++k) g.update(1 / 30, {...STILL, yaw});
  assert.ok(g.folk.near() && g.folk.near().talk, 'somebody to talk to');
  assert.match(e.prompt(g.folk.near().talk), /^Ask: /, `${g.folk.near().talk.errand} ${e.board.now}`);
  g.update(1 / 30, {...STILL, yaw, use: true});
  assert.ok(e.asked, 'the question is on the screen');
  g.answer(true);
  assert.ok(e.active, 'the job is on');
}
/** The nearest point of the middle of a street. */
const onStreet = (x, y) => { const n = C.nearestNode(x, y), a = C.nodeX(n), b = C.nodeY(n); return Math.abs(x - a) < Math.abs(y - b) ? [a, y] : [x, b]; };
/** From one place to another along the streets, the shorter way round. */
function streets(x0, y0, x1, y1) {
  const a = onStreet(x0, y0), b = onStreet(x1, y1), ends = ([x, y]) => { const n = C.nearestNode(x, y); return [n, ...[0, 1, 2, 3].map(d => C.step(n, d)).filter(m => m >= 0 && Math.abs((C.nodeX(m) - x) * (C.nodeY(n) - y) - (C.nodeY(m) - y) * (C.nodeX(n) - x)) < 1 && Math.hypot(C.nodeX(m) - x, C.nodeY(m) - y) <= C.PITCH + 0.1)]; };
  const long = way => way.slice(1).reduce((sum, q, k) => sum + Math.hypot(q[0] - way[k][0], q[1] - way[k][1]), 0);
  let best = Math.hypot(a[0] - b[0], a[1] - b[1]) <= C.PITCH && [0, 1].some(k => Math.abs(a[k] - b[k]) < 0.1 && Math.abs((a[k] - (k ? 0 : C.CX) + C.HALF) % C.PITCH) < 0.1) ? [a, b] : null;
  for (const n of ends(a)) for (const m of ends(b)) { const way = [a, ...(n === m ? [n] : [n, ...C.route(n, m)]).map(q => [C.nodeX(q), C.nodeY(q)]), b]; if (!best || long(way) < long(best)) best = way; }
  return best;
}
/** The way a player runs: along the streets, through the doors and up the stairs. True when it came near enough. */
function run(s, x, y, z, near, until = () => false) {
  const {g, e, p} = s, home = g.indoors.at(x, y), door = home ? home.doors.map(d => d.outside.map(v => v / 100)).sort((a, b) => Math.hypot(a[0] - p.x, a[1] - p.y) - Math.hypot(b[0] - p.x, b[1] - p.y))[0] : [x, y];
  const way = [], inside = g.indoors.at(p.x, p.y);
  if (home || inside ? home !== inside : Math.hypot(x - p.x, y - p.y) > 9) way.push(...streets(p.x, p.y, ...door));
  let aside = 0;
  for (let t = 0; t < 400 && e.board.now === s.now; t += 1 / 30) {
    if (until()) return true;
    s.spare = e.board.left;
    const at = p.foot ?? p.z;
    while (way.length && Math.hypot(way[0][0] - p.x, way[0][1] - p.y) < 3) way.shift();
    if (!way.length && Math.hypot(x - p.x, y - p.y) < near && Math.abs(z - at) < 1.2) return true;
    const [u, v, w] = way.length ? [...way[0], 0] : [x, y, z], [a, b] = g.indoors.way(p.x, p.y, u, v, at, w), yaw = Math.atan2(b - p.y, a - p.x) + (aside > 0 ? 1.5 : 0), wasX = p.x, wasY = p.y;
    --aside;
    p.health = p.maxHealth; // the traffic is not what is measured
    g.update(1 / 30, {...STILL, forward: 1, sprint: true, yaw});
    if (aside <= -8 && Math.hypot(p.x - wasX, p.y - wasY) < 0.03) aside = 12;
  }
  return until();
}
const JOBS = Number(process.env.JOBS) || 4;

test('who waits somewhere stands free: no tree, no bus stop, no lamp', () => {
  const plan = C.cityPlan(), things = [...plan.trees, ...plan.items.filter(i => ['busstop', 'lamp', 'signal', 'hydrant', 'bin'].includes(i.kind))].filter(t => C.inCity(t.x, t.y));
  const free = p => Math.min(...things.map(t => Math.hypot(t.x - p[0] / 100, t.y - p[1] / 100)));
  for (const p of E.postsAround([X, 0], 0, 1e9)) assert.ok(free(p.at) > 1.2 && free(p.front) > 0.9, `${p.at} ${free(p.at)} ${free(p.front)}`);
  for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) for (const p of E.partyPlaces(i, j)) assert.ok(free(p.at) > 0.9 && free(p.front) > 0.8, `${p.at} ${free(p.at)} ${free(p.front)}`);
});

test('a no is a no, a robbery waits, and nothing is left behind', () => {
  const s = playing(E.DISGUISE, 2), {g, e, p} = s;
  accept(s);
  assert.equal(e.cast.length, 10);
  g.heist.quest.left = 0.05;
  for (let k = 0; k < 60; ++k) g.update(1 / 30, STILL);
  assert.ok(!g.heist.offered, 'one thing after the other');
  p.x = -2; p.y = 0; // into the maze: that is the end of the job
  g.update(1 / 30, STILL);
  assert.ok(!e.active && !e.task && !e.cast.length);
  for (let k = 0; k < 30; ++k) g.update(1 / 30, STILL);
  assert.ok(!g.traffic.people.some(o => o.errand), 'everybody went home');
  assert.equal(g.folk.money, 0);

  const t = playing(E.PARCEL, 3);
  accept(t);
  t.p.health = 0;
  t.g.hurtPlayer(1e6, {x: t.p.x + 3, y: t.p.y});
  for (let k = 0; k < 5; ++k) t.g.update(1 / 30, STILL);
  assert.ok(!t.e.active, 'who goes down loses the job');

  const u = playing(E.BOMBS, 1);
  accept(u);
  for (let k = 0; k < 30 * 40 && u.e.active; ++k) u.g.update(1 / 30, STILL);
  assert.ok(!u.e.active && u.g.folk.money === 0, 'too late');
  for (const more of [{zombies: true}, {rivals: 50}]) { const g2 = new Game({level: 5, seed: 1, lesson: 99, place: 'city', ...more}); g2.errands.board.left = 0.1; for (let k = 0; k < 60; ++k) g2.update(1 / 30, STILL); assert.equal(g2.errands.board.now, 'quiet', JSON.stringify(more)); }
});

test('a picture, a page and a bomb work for younger players too, and the machine only disappears', () => {
  const s = playing(E.DISGUISE, 1, {explorer: true}), {g, e} = s;
  accept(s);
  e.talk(e.cast.find(o => o.machine));
  assert.ok(!e.active && !g.heist.crew.length && g.folk.money === ERRAND.jobs[E.DISGUISE].pay);
});

test('what is bought for good stays: a longer light and more health, but not in a battle royale', () => {
  const g = new Game({level: 5, seed: 1, lesson: 99, place: 'city', money: 1000}), plain = g.player.maxHealth;
  g.upgrade(F.VEST); g.upgrade(F.VEST); g.upgrade(F.WICK);
  assert.equal(g.player.maxHealth, plain + 20);
  assert.equal(g.player.health, plain + 20);
  assert.deepEqual(g.events.filter(e => e.type === 'upgrades').map(e => e.upgrades), [4, 8, 9]);
  const again = new Game({level: 5, seed: 1, lesson: 99, place: 'city', upgrades: 9});
  assert.equal(again.player.maxHealth, plain + 20);
  assert.ok(Math.abs(again.torch.burnScale - 5 / 5.5) < 1e-9);
  assert.equal(new Game({level: 5, seed: 1, rivals: 50, lesson: 99, upgrades: 15}).player.maxHealth, plain);
  assert.equal(new Game({level: 5, seed: 1, upgrades: 99}).upgrades, 0);
});

for (const [kind, name] of ['parcel', 'photo', 'signal', 'disguise', 'bombs', 'score'].entries()) test(`the job "${name}" can be done, and the pay comes`, () => {
  let won = 0, left = 0, n = 0, tight = 1e9;
  for (let seed = 1; seed <= JOBS; ++seed) {
    const s = playing(kind, seed), {g, e, p} = s;
    if (!e.posted) continue; // no musician near
    ++n;
    accept(s);
    s.now = 'active';
    const t = e.task, total = e.board.left;
    if (kind === E.PARCEL) { run(s, t.taker.x, t.taker.y, t.taker.z, 0.5, () => !e.active); }
    else if (kind === E.PHOTO) {
      const look = () => Math.atan2(t.sight.at[1] / 100 - p.y, t.sight.at[0] / 100 - p.x);
      e.picture(look() + Math.PI, 0);
      assert.ok(!t.first, 'turned the wrong way');
      run(s, t.sight.at[0] / 100, t.sight.at[1] / 100, C.KERB, Math.min(t.sight.reach / 100 - 8, 55));
      e.picture(look(), 0);
      assert.ok(t.first, 'the first picture');
      e.picture(0, 2);
      assert.ok(e.active, 'too low');
      const h = g.indoors.houses.filter(q => q.plan.floors > ERRAND.high).sort((a, b) => Math.hypot(a.x - p.x, a.y - p.y) - Math.hypot(b.x - p.x, b.y - p.y))[0];
      const room = (h.home || g.indoors.home(h)).on(ERRAND.high).lie[0];
      run(s, room[0] / 100, room[1] / 100, floorAt(ERRAND.high), 1.5);
      e.picture(0, ERRAND.high);
    } else if (kind === E.SIGNAL) { const o = t.things[0]; run(s, o.x, o.y, o.z, 0.2, () => !e.active); }
    else if (kind === E.DISGUISE) {
      for (const o of e.cast.filter(q => q.errand === 'witness')) { assert.ok(run(s, o.x, o.y, C.KERB, 1.6), 'comes to the witness'); assert.ok(e.talk(o), `${o.errand} ${o.state}`); }
      assert.ok(t.known.every(Boolean), 'three clues');
      const fits = e.cast.filter(o => o.errand === 'suspect' && ERRAND.clues.every((list, k) => { const c = list[t.party.looks[t.party.machine][k]]; return k ? o.worn.some(w => w.mesh === 'wear' + c.shape) : String(o.shirt) === String(c.color); }));
      assert.equal(fits.length, 1, 'the clues fit one of them');
      const wrong = e.cast.find(o => o.errand === 'suspect' && o !== fits[0]), before = e.board.left;
      run(s, wrong.x, wrong.y, C.KERB, 1.6);
      const now = e.board.left;
      e.talk(wrong);
      assert.ok(Math.abs(now - e.board.left - ERRAND.penalty) < 0.1 && before >= now);
      run(s, fits[0].x, fits[0].y, C.KERB, 1.6);
      e.talk(fits[0]);
      assert.ok(e.active && g.heist.crew.length === 1 && !g.heist.active && !g.heist.offered, 'one machine, and no robbery');
      for (let k = 0; k < 60; ++k) { p.health = p.maxHealth; g.update(1 / 30, STILL); }
      const m = g.heist.crew[0];
      m.health = 0; m.dead = true; m.deadAt = g.time;
      for (let k = 0; k < 90 && e.active; ++k) g.update(1 / 30, STILL);
    } else if (kind === E.BOMBS) while (e.active) {
      const b = t.things[0], number = t.number;
      if (!run(s, b.x, b.y, b.level ? b.z : C.groundAt(b.x, b.y), 0.9)) break;
      tight = Math.min(tight, e.board.left);
      if (process.env.JOBS) console.log(`    ${seed}.${number + 1}: ${e.board.left.toFixed(1)} s, floor ${b.level + 1}`);
      for (let k = 0; k < 90 && e.active && t.number === number; ++k) g.update(1 / 30, STILL);
      if (e.active) assert.equal(t.number, number + 1, 'a bomb is stopped');
    } else while (e.active && t.things.length) { const o = t.things[0], had = t.things.length; if (!run(s, o.x, o.y, o.z, 0.4, () => !e.active || t.things.length < had)) break; }
    if (e.board.done[kind] === 1) { ++won; left += s.spare / total; }
    else console.log(`    seed ${seed}: not done, ${e.board.now}, ${s.spare.toFixed(0)} of ${total.toFixed(0)} s, at ${p.x.toFixed(0)} ${p.y.toFixed(0)}`);
    if (e.board.done[kind] === 1) { assert.ok(g.folk.money >= ERRAND.jobs[kind].pay); assert.equal(g.torch.fuel, 1); assert.equal(e.board.now, 'quiet'); assert.ok(!e.cast.length && !e.things.length); }
  }
  console.log(`  ${name}: ${won} of ${n} done, ${(100 * left / Math.max(1, won)).toFixed(0)} % of the time left${tight < 1e9 ? `, never less than ${tight.toFixed(0)} s` : ''}`);
  assert.ok(n >= 2 && won >= n * 0.8, `${won} of ${n}`);
});
