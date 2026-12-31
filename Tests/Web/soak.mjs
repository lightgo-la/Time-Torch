// Long runs that nobody has written by hand, to find what the other tests do not ask for:
//   node Tests/Web/soak.mjs qc 1000      looks at 1000 things the game builds by itself: mazes, houses, counters, errands, scenes, matches ...
//   node Tests/Web/soak.mjs qa 1000      1000 sessions of a player who does everything at the wrong time, at any frame rate; after every step the
//                                        whole state has to make sense
// More: a third number is where to begin (the seed of the first run), SECONDS the length of a session, JOBS how many run at the same time.
// Every run can be repeated alone: node Tests/Web/soak.mjs qa 1 <seed>
import {spawn} from 'node:child_process';
import fs from 'node:fs';
import os from 'node:os';
import {fileURLToPath} from 'node:url';

const [, , kind = 'qa', count = '1000', from = '1', part = ''] = process.argv, SECONDS = +(process.env.SECONDS || 45);
if (!part) await lead(); else await work(...part.split('/').map(Number));

/** Shares the runs among processes and adds up what they found. */
async function lead() {
  const jobs = Math.min(+count, +(process.env.JOBS || Math.max(2, os.cpus().length - 4))), found = new Map(), seen = {}, begun = Date.now();
  let runs = 0, checks = 0, steps = 0;
  await Promise.all([...Array(jobs).keys()].map(k => new Promise(done => {
    const child = spawn(process.execPath, [fileURLToPath(import.meta.url), kind, count, from, `${k}/${jobs}`], {stdio: ['ignore', 'pipe', 'inherit'], env: {...process.env, SECONDS}});
    let rest = '';
    child.stdout.on('data', d => {
      const lines = (rest + d).split('\n');
      rest = lines.pop();
      for (const l of lines) if (l.startsWith('{')) {
        const r = JSON.parse(l);
        ++runs; checks += r.checks; steps += r.steps || 0;
        seen[r.what] = (seen[r.what] || 0) + 1;
        for (const [name, detail] of r.bad) { const f = found.get(name) || {times: 0, seeds: [], detail}; ++f.times; if (f.seeds.length < 6) f.seeds.push(r.seed); found.set(name, f); }
      } else console.log(l);
    });
    child.on('exit', code => { if (code) console.log(`part ${k} ended with ${code}`); done(); });
  })));
  console.log(`${kind}: ${runs} runs, ${checks} checks${steps ? `, ${steps} steps` : ''}, ${Math.round((Date.now() - begun) / 1000)} s`);
  console.log(Object.entries(seen).sort((a, b) => b[1] - a[1]).map(([w, n]) => `${w} ${n}`).join(', '));
  for (const [name, f] of [...found].sort((a, b) => b[1].times - a[1].times)) console.log(`FAULT ${f.times} x ${name}   e.g. ${f.detail}   seeds ${f.seeds.join(' ')}`);
  console.log(found.size ? `${found.size} kinds of faults` : 'no faults');
  process.exitCode = found.size ? 1 : 0;
}

async function work(mine, of) {
  const at = f => import(new URL(`../../site/play/${f}.mjs`, import.meta.url));
  const [{MAPS}, {WEAR}, D, C, House, Rules, {Game, LESSONS}, Blast, Talk, Tale, Cars, Faces, Indoors, Shapes, Laws, Folk, Bag] = await Promise.all(['maps', 'wear', 'data', 'city', 'houses', 'rules', 'game', 'blast', 'talk', 'tale', 'cars', 'faces', 'indoors', 'shapes', 'laws', 'folk', 'bag'].map(at));
  const sounds = new Set(fs.readdirSync(new URL('../../site/play/sound/', import.meta.url)).map(f => f.replace('.mp3', ''))), voices = new Set(fs.readdirSync(new URL('../../site/play/voice/', import.meta.url)).map(f => f.replace('.mp3', '')));
  for (let k = mine; k < +count; k += of) {
    const seed = +from + k, r = {seed, what: '', checks: 0, bad: []}, once = new Set();
    // The game rolls dice of its own: the same ones for the same seed.
    let a = seed * 2654435761 >>> 0;
    Math.random = () => { a = a + 0x6d2b79f5 | 0; let t = Math.imul(a ^ a >>> 15, 1 | a); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
    const any = n => Math.floor(Math.random() * n), pick = list => list[any(list.length)], chance = share => Math.random() < share;
    /** Each fault once for a run, with the first example. */
    const check = (ok, name, detail) => { ++r.checks; if (!ok && !once.has(name)) { once.add(name); r.bad.push([name, String(typeof detail === 'function' ? detail() : detail ?? '').slice(0, 220)]); } return ok; };
    try { await (kind === 'qc' ? inspect : play)({r, any, pick, chance, check}); } catch (e) { check(false, `error: ${e.message}`.slice(0, 160), (e.stack || '').split('\n').slice(1, 4).map(l => l.trim().replace(/file:.*\/play\//, '')).join(' < ')); }
    console.log(JSON.stringify(r));
  }

  /** Some of everything that fits into the bag. */
  function bagful(any) { let all = 0; for (let q = 0; q < Bag.GOODS.length; ++q) all += any(D.BAG.most + 1) << 4 * q; return Bag.checkedBag(all); }

  // ---- QC: one thing after the other ------------------------------------------------------------------------------------------------

  async function inspect({r, any, pick, chance, check}) {
    const map = any(MAPS.length), level = any(D.LEVELS.length), seed = 1 + any(1e6), explorer = chance(0.2);
    C.useMap(map);
    const finite = (list, name) => { for (const v of list) check(Number.isFinite(v), name, v); };
    const words = (text, name, most) => check(typeof text === 'string' && text.length > 0 && text.length <= most && !/undefined|NaN|null|\[object|  +$/.test(text), name, text);
    const free = (g, x, y, z, radius) => !g.walls.near(x, y).some(b => !(b.low > z + 1.7) && b.h > z + 0.45 && b.kind !== 'steps' && b.kind !== 'house' && Math.hypot(x - Math.max(b.x0, Math.min(b.x1, x)), y - Math.max(b.y0, Math.min(b.y1, y))) < radius);
    const jobs = {
      maze() {
        const vault = 1 + any(5), g = new Game({level, vault, seed, explorer, zombies: chance(0.3), lesson: 99}), m = g.maze, way = m.distances(m.entrance);
        check(way.every(d => d >= 0 && d < 1e6), 'maze: every cell can be reached', () => way.filter(d => !(d >= 0)).length);
        check(way[m.box] > 3, 'maze: the box is not at the door', way[m.box]);
        for (const q of g.machines) { check(q.post || q.street || m.at(q.x, q.y) >= 0, 'maze: machines stand inside', `${q.x} ${q.y}`); check(free(g, q.x, q.y, 0, 0.2), 'maze: nobody stands in a wall', `${q.x} ${q.y}`); finite([q.health, q.x, q.y, q.size], 'maze: numbers of a machine'); check(q.health > 0, 'maze: alive', q.health); }
        check(explorer ? g.machines.length === 0 : g.machines.length > 0, 'maze: machines only in the full game', g.machines.length);
        for (const t of g.things) check(m.at(t.x, t.y) >= 0 && way[m.at(t.x, t.y)] >= 0, 'maze: things can be reached', `${t.kind} ${t.x} ${t.y}`);
        words(g.objective(), 'maze: objective', 90);
      },
      house() {
        const g = new Game({level, seed, explorer, lesson: 99, place: 'city'}), h = pick(g.indoors.houses), floors = h.plan.floors, to = any(floors + 1), home = Indoors.homeOf(h), d = pick(h.doors), z1 = Indoors.floorAt(to);
        const goal = to === 0 ? House.keeperAt(h.plan).front.map(v => v / 100) : home.on(to).lie[0].map(v => v / 100), p = g.player;
        g.traffic.cars.length = g.traffic.people.length = 0; g.traffic.update = () => {}; g.folk.fill = () => {}; g.prowl.update = () => {};
        Object.assign(p, {x: d.outside[0] / 100, y: d.outside[1] / 100, z: C.KERB, foot: C.KERB, vx: 0, vy: 0}); g.indoors.update(1);
        let there = false;
        for (let n = 0; n < 30 * (22 + 12 * to) && !there; ++n) {
          const [x, y] = g.indoors.way(p.x, p.y, ...goal, p.z, z1);
          p.health = p.maxHealth;
          g.update(1 / 30, {forward: 1, right: 0, pitch: 0, weapon: -1, yaw: Math.atan2(y - p.y, x - p.x)});
          there = Math.hypot(goal[0] - p.x, goal[1] - p.y) < 0.6 && Math.abs(p.z - z1) < 0.15;
        }
        check(there, 'house: one can walk from the door to every floor', () => `map ${map} house ${h.n} floor ${to} of ${floors}: ${p.x.toFixed(1)} ${p.y.toFixed(1)} ${p.z.toFixed(1)}`);
        for (const q of home.on(to).lie) check(free(g, q[0] / 100, q[1] / 100, z1, 0.05), 'house: things do not lie in furniture', `map ${map} house ${h.n} floor ${to}`);
      },
      counter() {
        const upgrades = any(16), money = any(4) ? any(900) : 0, g = new Game({level, seed, explorer, lesson: 99, place: 'city', money, upgrades, bag: bagful(any)}), h = pick(g.indoors.houses.filter(q => q.kind < 6)), keeper = {keeper: true, house: h, x: h.x, y: h.y, z: 0};
        for (let n = 0; n < 12; ++n) {
          const all = g.folk.offers(keeper);
          for (const o of all) { check(o.price > 0 && Number.isInteger(o.price), 'counter: a price', JSON.stringify(o)); if (o.what !== 'clothes') { words(o.name, 'counter: name', 30); } words(o.about, 'counter: words', 140); }
          if (!all.length) break;
          const o = pick(all), before = g.folk.money, reason = g.folk.reason(o), got = g.folk.buy(keeper, o);
          check(got.ok ? g.folk.money === before - o.price : g.folk.money === before, 'counter: pays exactly what it costs', `${o.what} ${before} -> ${g.folk.money}, ${o.price}, ${reason}`);
          check(g.folk.money >= 0, 'counter: never below nothing', g.folk.money);
          words(got.text, 'counter: answer', 160);
          for (let q = 0; q < Bag.GOODS.length; ++q) check(g.bag.count(q) >= 0 && g.bag.count(q) <= g.bag.room, 'counter: the bag has room', `${q}: ${g.bag.count(q)} of ${g.bag.room}`);
        }
        g.folk.word(keeper).say(); g.folk.word(keeper).say();
        words(g.folk.word(keeper).label, 'counter: a word', 60);
        voiced(g, check);
      },
      errand() {
        const g = new Game({level, seed, explorer, lesson: 99, place: 'city'}), b = g.errands.board;
        g.heist.quest.left = 1e9;
        g.errands.board.left = 0;
        let t = 0;
        for (; t < 40 && !g.errands.asked; t += 1 / 30) { g.update(1 / 30, {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}); if (g.errands.posted && g.errands.post) { Object.assign(g.player, {x: g.errands.post.x ?? g.player.x, y: g.errands.post.y ?? g.player.y}); const o = g.errands.giver; if (o) { Object.assign(g.player, {x: o.x + 1, y: o.y, z: o.z, foot: o.z}); g.errands.talk(o); } } }
        if (g.errands.asked) {
          g.answer(true);
          const s = g.errands.status(); if (s) for (const v of [s].flat()) if (typeof v === 'string') words(v, 'errand: words', 120);
          for (const m of g.errands.marks() || []) finite([m.x, m.y], 'errand: places');
          for (let n = 0; n < 300; ++n) g.update(1 / 30, {forward: 1, right: 0, yaw: n / 40, pitch: 0, weapon: -1});
          check(Number.isFinite(g.folk.money), 'errand: money', g.folk.money);
        }
        check(b.which >= 0 && b.which < D.ERRAND.jobs.length, 'errand: a job of the list', b.which);
        voiced(g, check);
      },
      scene() {
        const act = any(5), scene = any(5), kept = any(D.TALKS.kept.all + 1) & D.TALKS.kept.all, g = new Game({seed, explorer, tale: {act, scene, kept}}), t = g.tale;
        check(g.indoors.at(g.player.x, g.player.y) || t.vault || scene > 0, 'scene: begins where it says', `${act + 1}.${scene + 1}`);
        words(g.objective(), 'scene: objective', 90);
        for (const s of t.things || []) finite([s.x, s.y, s.z ?? 0], 'scene: places');
        for (let n = 0; n < 240; ++n) { g.player.health = g.player.maxHealth; g.update(1 / 30, {forward: chance(0.5) ? 1 : 0, right: 0, yaw: n / 30, pitch: 0, weapon: -1}); }
        for (const m of g.everyMachine) finite([m.x, m.y, m.z || 0], 'scene: machines');
        voiced(g, check);
      },
      match() {
        const rivals = pick([50, 100, 150, 200, 300, 500, 1000, 1500]), g = new Game({level, seed, lesson: 99, place: 'city', rivals}), M = g.royale.match;
        check(M.rivals.length === rivals, 'match: everybody is there', M.rivals.length);
        for (const q of M.rivals) check(Number.isFinite(q.x + q.y) && Math.abs(q.x) <= 26000 && Math.abs(q.y) <= 26000, 'match: inside the city', `${q.x} ${q.y}`);
        for (const s of M.supplies) finite([s.x, s.y], 'match: supplies');
        let radius = Infinity, alive = rivals + 1;
        for (let n = 0; n < 60; ++n) { M.playerHealth = 1; M.update(2); const ring = M.ring || {}; if (ring.radius !== undefined) { check(ring.radius <= radius + 1e-6, 'match: the ring only closes', `${radius} -> ${ring.radius}`); radius = ring.radius; } check(M.alive <= alive, 'match: nobody comes back', M.alive); alive = M.alive; }
        check(M.alive < rivals, 'match: they fight', M.alive);
      },
      talk() {
        const role = any(D.FOLK.roles.length), woman = role === D.FOLK.roles.length - 1 ? false : chance(0.5), n = Talk.storyFor(role, woman);
        for (const list of [Talk.hasTime(role) || n >= 0 ? Talk.cityTalk(role, woman, D.FOLK.roles[role].voice + (woman ? 'W1' : 'M1'), 'Hello.', explorer, chance(0.7) ? n : -1) : null, Talk.patrolTalk(woman)]) if (list) {
          const c = new Talk.Chat(list);
          for (let k = 0; k < 40 && !c.left; ++k) { check(sounds.has(c.line[0]), 'talk: a recording', c.line[0]); words(c.line[1], 'talk: line', 140); check(c.open.length > 0 && c.open.length <= 5, 'talk: answers', c.open.length); for (const q of c.open) words(c.line[2][q][0], 'talk: answer', 60); c.choose(any(c.open.length)); }
        }
        const s = D.SCRIPTS.stories[any(D.SCRIPTS.stories.length)];
        for (const k of [1, 2, 3]) check(sounds.has(`${s.voice}Who${k}`), 'talk: a story is recorded', s.voice);
      },
      wear() {
        const look = D.WARDROBE.map(s => any(s.choices.length));
        for (const [k, s] of D.WARDROBE.entries()) { const c = s.choices[look[k]]; words(c.name, 'wear: name', 30); if (c.shape && WEAR[c.shape]) { const {middle, size} = Shapes.wearSize(c.shape); finite([...middle, size], `wear: size of ${c.shape}`); } }
        const face = Faces.ownFace(any(8), chance(0.5)); for (const v of Object.values(face)) if (typeof v === 'number') finite([v], 'wear: face');
        const g = new Game({level, seed, explorer, lesson: 99, place: 'city'});
        for (let n = 0; n < 60; ++n) g.update(1 / 30, {forward: 1, right: 0, yaw: 0, pitch: 0, weapon: -1});
        finite([g.player.x, g.player.y], 'wear: walks');
      },
      car() {
        const g = new Game({level, seed, explorer, lesson: 99, place: 'city'}), c = pick(g.traffic.cars);
        if (!check(!!c, 'car: there are cars', map)) return;
        for (let n = 0; n < 900; ++n) g.update(1 / 30, {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1});
        for (const q of g.traffic.cars) { finite([q.x, q.y, q.yaw, q.fast || 0], 'car: numbers'); check(C.inCity(q.x, q.y, 60) || q.x > C.CX, 'car: stays in the city', `${q.kind.name} ${q.x} ${q.y}`); }
        for (const o of g.traffic.people) finite([o.x, o.y, o.z || 0], 'car: people');
      },
      map() {
        const m = MAPS[map]; words(m.name, 'map: name', 30); words(m.note, 'map: note', 200);
        for (let n = 0; n < 30; ++n) { const x = C.CX + (Math.random() - 0.5) * 2 * C.EDGE, y = (Math.random() - 0.5) * 2 * C.EDGE; finite([C.groundAt(x, y)], 'map: ground'); }
        const a = any(81), b = any(81), way = C.arms(C.nodeI(a), C.nodeJ(a)) && C.arms(C.nodeI(b), C.nodeJ(b)) ? C.route(a, b) : [0];
        check(way && way.length > 0, 'map: streets lead everywhere', `map ${map}: ${a} to ${b}`);
        for (const name of [`A_Map${map}`, `M_Map${map}`]) if (map > 0) check(sounds.has(name) || !/A_/.test(name), 'map: air of its own', name);
      },
    };
    const names = Object.keys(jobs);
    r.what = names[r.seed % names.length];
    jobs[r.what]();
  }
  /** Whatever was said since the last time has words and a recording. */
  function voiced(g, check, man = false) {
    for (const e of g.events) {
      if (e.type === 'voice') { const name = man && /^T_(Elder|Coat)/.test(e.name) ? e.name + 'M' : man && e.name.startsWith('B_') ? 'BM' + e.name.slice(1) : e.name; check(sounds.has(name), 'a voice without a recording', name); check(!!e.text && !!e.who && !/undefined|NaN/.test(e.text + e.who), 'a voice without words', JSON.stringify(e).slice(0, 150)); check(Number.isFinite(e.x + e.y), 'a voice from nowhere', e.name); }
      if (e.type === 'message') check(!!e.text && !/undefined|NaN|null|\[object/.test(e.text), 'a message that makes no sense', e.text);
      if (e.type === 'radio') for (const l of e.lines || []) check(!l.id || voices.has(l.id) || voices.has(`${l.id}M`), 'a radio line without a recording', l.id);
    }
  }

  // ---- QA: somebody plays ---------------------------------------------------------------------------------------------------------------

  async function play({r, any, pick, chance, check}) {
    C.useMap(any(MAPS.length));
    const what = r.what = pick(['heist', 'heist', 'heist', 'city', 'city', 'city', 'zombies', 'match', 'match', 'explorer', 'tale', 'tale', 'lessons']), man = chance(0.5), tally = Array(D.FEATS.counts.length).fill(0);
    const options = {level: any(D.LEVELS.length), vault: 1 + any(5), seed: 1 + any(1e6), lesson: what === 'lessons' ? 0 : 99, place: what === 'heist' || what === 'lessons' ? 'gate' : 'city', explorer: what === 'explorer' || (what === 'tale' && chance(0.25)), zombies: what === 'zombies', man, tally,
      rivals: what === 'match' ? pick([50, 100, 200, 300, 500, 1000, 1500]) : 0, money: any(500), upgrades: any(16), bag: bagful(any), tale: what === 'tale' ? {act: any(5), scene: any(5), kept: any(64) & D.TALKS.kept.all} : null};
    const g = new Game(options), p = g.player, W = Rules.WEAPONS;
    if (what !== 'match' && what !== 'lessons' && chance(0.5)) p.owned = p.owned.map(() => true);
    if (chance(0.4)) { g.heist.quest.left = 1 + any(6); g.errands.board.left = 1 + any(12); }
    if (chance(0.3) && what !== 'tale' && what !== 'match') { // begins on some floor of some house
      const h = pick(g.indoors.houses), to = any(h.plan.floors + 1), [x, y] = Indoors.homeOf(h).on(to).lie[0], z = Indoors.floorAt(to);
      Object.assign(p, {x: x / 100, y: y / 100, z, foot: z}); g.indoors.update(1);
    }
    const base = pick([1 / 144, 1 / 60, 1 / 60, 1 / 30, 1 / 30, 1 / 20, 1 / 12]), input = {forward: 0, right: 0, yaw: Math.random() * 6 - 3, pitch: 0, weapon: -1};
    let goal = null, until = 0, turn = 0, slowest = 0, counted = 0, was = {x: p.x, y: p.y, z: p.z, car: null};
    const stuck = new Map();
    r.steps = 0;
    const bodies = () => g.everyMachine.length + g.traffic.people.length + g.traffic.cars.length;
    for (let t = 0; t < SECONDS;) {
      const dt = chance(0.004) ? 0.25 : base * (0.7 + Math.random() * 0.6);
      t += dt;
      // What to do next: something nearby, or anything at all.
      if (t > until) {
        until = t + 0.4 + Math.random() * 5;
        goal = pick([null, null, 'machine', 'machine', 'person', 'car', 'keeper', 'goal', 'thing', 'spin']);
        Object.assign(input, {forward: pick([1, 1, 1, 0, -1]), right: pick([0, 0, 0, 1, -1]), sprint: chance(0.4), aim: chance(0.3), torch: chance(0.25), assist: chance(0.1)});
        turn = (Math.random() - 0.5) * 3;
      }
      const near = list => { let best = null, far = 60; for (const o of list) { const d = Math.hypot(o.x - p.x, o.y - p.y); if (!o.dead && !o.gone && !o.down && d < far) { far = d; best = o; } } return best; };
      const o = goal === 'machine' ? near(g.everyMachine) : goal === 'person' ? near(g.traffic.people) : goal === 'car' ? near(g.traffic.cars) : goal === 'thing' ? near(g.things) : goal === 'keeper' ? near(g.traffic.people.filter(q => q.keeper).map(q => ({x: q.front[0], y: q.front[1]}))) : goal === 'goal' ? (([x]) => x && {x: x.x ?? x[0], y: x.y ?? x[1]})(g.goals() || []) : null;
      if (o && Number.isFinite(o.x)) { input.yaw = Math.atan2(o.y - p.y, o.x - p.x); input.pitch = goal === 'machine' ? Math.atan2((o.z || 0) + 1.1 - p.z - 1.5, Math.hypot(o.x - p.x, o.y - p.y)) : 0; } else input.yaw += turn * dt;
      input.fire = goal === 'machine' ? chance(0.6) : chance(0.03);
      input.use = chance(0.05); input.brake = chance(0.04); input.reload = chance(0.01); input.crouch = chance(0.01); input.lie = chance(0.004); input.weapon = chance(0.02) ? any(W.length) : -1;
      if (goal === 'spin') input.pitch = Math.sin(t * 3) * 1.3;
      if (g.talks.on && chance(0.05)) g.talks.choose(any(6));
      if ((g.heist.offered || g.errands.asked) && chance(0.05)) g.answer(chance(0.7));
      if (chance(0.004)) g.bag.use(any(Bag.GOODS.length));
      if (chance(0.004)) g.bag.putDown(any(Bag.GOODS.length));
      if (chance(0.002)) g.bag.heal();
      if (chance(0.0008) && what !== 'match' && what !== 'tale') g.restart(any(D.LEVELS.length));
      const began = performance.now();
      g.update(dt, input);
      slowest = Math.max(slowest, performance.now() - began);
      ++r.steps;
      // ---- does it all make sense?
      const at = () => `${what}, level ${options.level}, map ${C.mapNumber()}, ${t.toFixed(1)} s`;
      check(Number.isFinite(p.x + p.y + p.z + p.vx + p.vy + p.yaw + p.health), 'the player has no place', () => `${at()}: ${[p.x, p.y, p.z, p.vx, p.vy, p.yaw, p.health]}`);
      check(Number.isFinite(g.cam.x + g.cam.y + g.cam.z), 'the camera has no place', at);
      check(p.health <= p.maxHealth + 0.01 && (p.health > 0 || p.dead || g.royale), 'health out of its range', () => `${at()}: ${p.health} of ${p.maxHealth}, dead ${p.dead}`);
      check(!(options.explorer && p.dead), 'somebody falls in explorer mode', at);
      check(p.z > -3 && p.z < 140 && Math.abs(p.y) <= C.SIDE + 1 && p.x >= C.SOUTH - 1 && p.x <= g.walls.north + 1, 'outside of the world', () => `${at()}: ${p.x} ${p.y} ${p.z}`);
      check(Number.isInteger(g.folk.money) && g.folk.money >= 0, 'money out of its range', () => `${at()}: ${g.folk.money}`);
      check(p.ammo.every((q, k) => q.mag >= 0 && q.mag <= W[k].mag && (q.reserve >= 0 || q.reserve === W[k].reserve)), 'rounds out of their range', () => `${at()}: ${JSON.stringify(p.ammo)}`);
      check(p.owned[p.weapon] || p.weapon === 0, 'a weapon the player does not own', () => `${at()}: ${p.weapon}`);
      check(g.torch.fuel >= -1e-6 && g.torch.fuel <= 1 + 1e-6, 'the torch out of its range', () => `${at()}: ${g.torch.fuel}`);
      check(g.traffic.level >= 0 && g.traffic.level <= C.MAX_WANTED, 'stars out of their range', g.traffic.level);
      // Nobody is moved over a distance they cannot walk, except when time rewinds or a door leads somewhere else.
      const far = Math.hypot(p.x - was.x, p.y - was.y), moved = g.events.some(e => ['turn', 'maze', 'scene', 'rewind', 'arrested', 'hospital', 'royale', 'comeBack', 'act'].includes(e.type));
      if (!p.car && !was.car && !p.dead && g.respawn <= 0 && !moved && !g.tale) check(far < 14 * dt + 1.2, 'the player jumps to another place', () => `${at()}: ${far.toFixed(1)} m in ${dt.toFixed(3)} s, events ${[...new Set(g.events.map(e => e.type))]}`);
      if (process.env.TRACE && t > +process.env.TRACE - 0.6 && t < +process.env.TRACE + 0.1) console.log(t.toFixed(3), [p.x, p.y, p.z, p.foot, p.rise, p.vx, p.vy].map(v => (v ?? 0).toFixed(2)).join(' '), p.car ? p.car.kind.name : '', p.leap ? 'leap' : '', p.falls ? 'falls' : '', g.events.map(e => e.type).join());
      was = {x: p.x, y: p.y, z: p.z, car: p.car};
      if (r.steps % 10 === 0) {
        for (const m of g.everyMachine) { check(Number.isFinite(m.x + m.y + (m.z || 0) + m.yaw + m.health), 'a machine has no place', () => `${at()}: type ${m.type} ${[m.x, m.y, m.z, m.yaw, m.health]}`); check((m.z || 0) > -3 && (m.z || 0) < 140, 'a machine outside of the world', () => `${at()}: ${m.z}`); check(m.mag >= 0, 'a machine shoots without rounds', m.mag); }
        // Nobody stays inside something solid either.
        if (r.steps % 60 === 0) for (const m of [...g.everyMachine, ...g.traffic.people]) {
          const z = m.z || 0, b = Math.hypot(m.x - p.x, m.y - p.y) > 120 || m.dead || m.down || m.falls || m.leap || m.rides ? null : g.walls.near(m.x, m.y).find(b => !(b.low > z + 1.5) && b.h > z + 0.6 && !['steps', 'house', 'rim', 'rail'].includes(b.kind) && m.x > b.x0 + 0.03 && m.x < b.x1 - 0.03 && m.y > b.y0 + 0.03 && m.y < b.y1 - 0.03);
          const n = b ? (stuck.get(m) || 0) + 1 : 0;
          stuck.set(m, n);
          check(n < 3, m.type === undefined ? 'a person stands in something solid' : 'a machine stands in something solid', () => `${at()}: ${m.type ?? 'person ' + m.state} ${[m.x, m.y, z].map(v => v.toFixed(2))} in ${b.kind} ${[b.x0, b.x1, b.y0, b.y1, b.low, b.h].map(v => v === undefined ? '-' : v.toFixed(2))}${m.rival === undefined ? '' : ` held ${g.royale.match.rivals[m.rival].held}, speed ${m.speed.toFixed(1)} of ${g.royale.match.rivals[m.rival].speed}, visit ${!!m.visit}, hunts ${m.hunting}, ${Math.hypot(m.x - p.x, m.y - p.y).toFixed(0)} m away`}`);
        }
        for (const q of g.traffic.people) check(Number.isFinite(q.x + q.y + (q.z || 0) + q.yaw), 'a person has no place', () => `${at()}: role ${q.role} cop ${q.cop} ${q.state} ${[q.x, q.y, q.z, q.yaw]}`);
        for (const c of g.traffic.cars) check(Number.isFinite(c.x + c.y + c.yaw + (c.fast || 0)), 'a car has no place', () => `${at()}: ${c.kind.name} ${[c.x, c.y, c.yaw, c.fast]}`);
        check(!p.car || (Math.hypot(p.car.x - p.x, p.car.y - p.y) < 4 && g.traffic.cars.includes(p.car)), 'the player sits in no car', at);
        // Somebody on foot is never inside something solid.
        if (!p.car && !p.dead && !p.leap && !p.falls && g.respawn <= 0) {
          const z = p.rise ? p.z : p.foot ?? p.z, solid = g.walls.near(p.x, p.y).find(b => !(b.low > z + 1.6) && b.h > z + 0.6 && !['steps', 'house', 'rim', 'rail'].includes(b.kind) && p.x > b.x0 + 0.02 && p.x < b.x1 - 0.02 && p.y > b.y0 + 0.02 && p.y < b.y1 - 0.02);
          check(!solid, 'the player stands in something solid', () => `${at()}: ${solid.kind} ${[p.x, p.y, z].map(v => v.toFixed(2))} in ${[solid.x0, solid.x1, solid.y0, solid.y1, solid.low, solid.h].map(v => v === undefined ? '-' : v.toFixed(2))}`);
        }
        if (g.talks.on) { const v = g.talks.view; check(!!v.text && !!v.who && v.answers.every(Boolean) && v.answers.length <= 5, 'a talk without words', () => JSON.stringify(v)); }
        const line = g.objective(); check(typeof line === 'string' && !/undefined|NaN|null/.test(line), 'an objective that makes no sense', () => `${at()}: ${line}`);
        check(!g.heist.offered || !g.errands.asked, 'two questions at the same time', at);
        check(what === 'match' || bodies() < 700, 'too many bodies', () => `${at()}: ${bodies()}`);
        check(g.things.length < 700 && g.breaches.list?.length !== undefined ? (g.breaches.list?.length ?? 0) < 5000 : true, 'too many things', () => `${at()}: ${g.things.length}`);
      }
      const shop = g.events.find(e => e.type === 'shop');
      voiced(g, check, man);
      counted += g.events.length;
      check(g.events.length < 400, 'too many events in one step', () => `${at()}: ${g.events.length}`);
      g.events.length = 0;
      if (shop) for (let n = any(5); n > 0; --n) { const all = g.folk.offers(shop.keeper); if (chance(0.3)) g.folk.word(shop.keeper).say(); else if (all.length) g.folk.buy(shop.keeper, pick(all)); }
    }
    check(g.records.tally.every(v => Number.isInteger(v) && v >= 0), 'records out of their range', () => g.records.tally.join());
    check(slowest < 400, 'a step takes longer than 0.4 seconds', () => `${what}: ${Math.round(slowest)} ms`);
    check(counted > 0, 'nothing ever happens', what);
  }
}
