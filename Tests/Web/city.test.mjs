// The city of the browser edition: equal rules as in C++, and an automatic driver goes through it.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import * as C from '../../site/play/city.mjs';
import * as Houses from '../../site/play/houses.mjs';
import * as Street from '../../site/play/street.mjs';
import {Game, LESSONS} from '../../site/play/game.mjs';
import {Quest, crewFor, findSpot} from '../../site/play/heist.mjs';
import {CALLS, HEIST, LINES, ROYALE_LINES, SHARE, TEACH} from '../../site/play/data.mjs';
import {shareLink, shareText} from '../../site/play/share.mjs';
import {CHAPTERS, cleanName, linesFor, personal} from '../../site/play/rules.mjs';
import {Car, steerTowards, throttleFor} from '../../site/play/traffic.mjs';

const golden = JSON.parse(fs.readFileSync(new URL('city.json', import.meta.url)));
const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
class Hash {
  h = 2166136261;
  add(...numbers) { for (const v of numbers) for (let k = 0; k < 4; ++k) this.h = Math.imul(this.h ^ (v >>> (8 * k) & 255), 16777619); return this; }
  at(p) { return this.add(Math.floor((p[0] - C.CX) * 100 + 0.5 + 1e-6), Math.floor(p[1] * 100 + 0.5 + 1e-6)); }
  cm(p) { return this.add(Math.floor(p[0] + 0.5), Math.floor(p[1] + 0.5)); }
  get value() { return this.h >>> 0; }
}

test('streets, signals, routes, blocks and the rules of the police equal the C++ version', () => {
  const lanes = new Hash(), ways = new Hash(), signals = new Hash(), blocks = new Hash(), roads = new Hash(), numbers = new Hash(), crimes = new Hash();
  for (let i = 0; i < C.LINES; ++i) for (let j = 0; j < C.LINES; ++j) {
    const n = C.node(i, j);
    lanes.at([C.nodeX(n), C.nodeY(n)]);
    for (let d = 0; d < 4; ++d) {
      const b = C.step(n, d);
      if (b < 0) continue;
      lanes.at(C.lanePoint(n, b, 0.3, C.PARK)).at(C.entryPoint(n, b)).at(C.exitPoint(n, d)).add(...C.exits(b, d));
      for (let t = 0; t < 40; ++t) signals.add(C.signal(n, d, t * 0.7));
    }
    for (const p of C.waypoints(n, C.node((i * 5 + j) % C.LINES, (j * 7 + 3) % C.LINES))) ways.at(p);
  }
  for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) { C.blockLoop(i, j).forEach(p => blocks.at(p)); numbers.add(C.hash(i, j, 77), C.hash(i * 2 + 1, j * 2, 1337)); }
  for (let x = -260; x <= 260; x += 7) for (let y = -260; y <= 260; y += 3) roads.add(C.onRoad(x + C.CX, y) ? 1 : 0);
  for (let level = 0; level <= C.MAX_WANTED; ++level) {
    for (const crime of ['shots', 'assault', 'murder', 'carjack', 'hitPerson', 'copAssault', 'copKilled']) for (const seen of [false, true]) crimes.add(C.applyCrime(level, crime, seen));
    crimes.add(C.evadeSeconds(level), C.quota(level).officers, C.quota(level).cars);
  }
  const spread = new Hash(), heists = new Hash(), counts = Array(64).fill(0);
  for (let k = 0; k < 150; ++k) {
    const area = C.emptiest(counts, k * 7919);
    ++counts[area];
    if (k % 5 === 0) counts[k % 64] += 2;
    spread.add(area, C.crowded(counts, 3) + 1);
  }
  for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) spread.add(C.quarterOf(i, j));
  for (let v = 0; v < 9; ++v) for (let k = 0; k < 40; ++k) heists.add(...crewFor(v, Math.imul(k, 2654435761) >>> 0));
  for (let k = 0; k < 60; ++k) {
    const q = new Quest().shuffle(Math.imul(k, 2654435761) >>> 0), ms = () => Math.floor(q.left * 1000 + 0.5);
    heists.add(ms());
    q.vaultSecured();
    heists.add(ms(), +q.between);
    q.update(100, true, 0);
    q.answer(false);
    heists.add(ms());
  }
  for (let x = -240; x <= 240; x += 31) for (let y = -240; y <= 240; y += 37) {
    const s = findSpot(x + C.CX, y, x * 13 + y * 7 + 9000);
    if (s) { heists.at([s.x, s.y]); heists.add(Math.floor(s.ax * 100 + 0.5), Math.floor(s.ay * 100 + 0.5)); }
  }
  const heroes = new Hash();
  for (const moment of Object.keys(LINES)) for (let v = 1; v <= CHAPTERS + 1; ++v) for (let t = 0; t < 3; ++t) for (const l of linesFor(moment, v, false, t)) for (let k = 0; k < 4; ++k) {
    const [speaker, text, id] = personal(l, k & 1 ? 'Zoe' : 'Ember', k > 1);
    heroes.add(...Buffer.from(`${id}|${speaker}|${text}`));
  }
  const shares = new Hash();
  for (let l = 0; l < 25; ++l) for (const site of SHARE.sites) shares.add(...Buffer.from(shareLink(site, shareText({vault: l + 1, level: l, seconds: 37.6 * l, rank: l % 5, score: l * 777}))));
  const hangs = new Hash();
  for (let i = 0; i < 16; ++i) for (let j = 0; j < 16; ++j) {
    const house = C.hash(i, j, 1337);
    for (const side of [0, 1]) for (let bay = 0; bay < 4; ++bay) hangs.add(Street.shopAt(house, side, bay), Street.posterAt(house, side, bay), Street.stopPoster(house, side));
    hangs.add(...[3, 9, 10].map(floors => Street.boardAt(house, floors)), Street.boardSide(house));
  }
  const houses = new Hash(), H = Houses;
  for (let i = 0; i < 16; ++i) for (let j = 0; j < 16; ++j) {
    const h = {x: i * 1900 - 9000, y: j * 1900, sx: 1560 + i * 16, sy: 1800 - j * 16, signX: i % 2 ? 1 : -1, signY: j % 2 ? 1 : -1, pick: C.hash(i, j, 1337), floors: 2 + i * j % 30, hospital: i === 3 && j === 5, station: i === 5 && j === 3, style: (i + j) % 4}, r = new H.Room(h);
    for (const level of [0, 1, H.lowFloors(h.floors), h.floors - 1]) for (const side of [0, 1]) for (let k = 0; k < 40; ++k) houses.add(H.paneAt(h, level, side, (k - 20) * 47, k * 97 % 340) + 1);
    for (const p of r.inside) { houses.add(p.what, p.turn); houses.cm([p.x, p.y]); }
    for (const b of H.walls(h, 18, H.WALL, H.CEILING)) { houses.cm([b.x0, b.y0]); houses.cm([b.x1, b.y1]); houses.add(b.z1); }
    r.lie.forEach((p, s) => {
      houses.cm(p);
      for (const round of [0, 1]) for (const way of [0, 1, 2]) { const l = H.lootAt(h, s, round, way > 0, way > 1, round * 25); houses.add(l ? {ammo: 1, health: 2, clothes: 3, cash: 4, good: 5}[l.what] : 0, l ? l.amount : 0, l && l.what === 'ammo' ? l.gun : 0, (l && l.good) || 0); }
      const from = [h.x + h.signX * (h.sx * 0.5 + 300), h.y + (s - 1) * h.sy * 0.6];
      houses.cm(r.next(from, p)); houses.cm(r.next(p, from)); houses.cm(r.next(r.open[s % r.open.length].inside, p));
    });
    const home = new H.Home(h), boxes = all => { for (const b of all) { houses.cm([b.x0, b.y0]); houses.cm([b.x1, b.y1]); houses.add(b.z0, b.z1); } }, low = H.lowFloors(h.floors);
    for (let level = 1; level < h.floors; ++level) { // every floor above
      const inside = H.furniture(h, level);
      for (const p of inside) { houses.add(p.what, p.turn); houses.cm([p.x, p.y]); }
      houses.add(H.lookOf(h, level));
      boxes(H.rails(H.stairs(h, level - 1)));
      boxes(H.slabs(h, level, 18));
      H.spotsOf(h, inside, level).forEach((p, s) => { houses.cm(p); const l = H.lootAt(h, H.firstSpot(level) + s, i, j % 4 > 0, j % 4 > 2, j * 5); houses.add(l ? {ammo: 1, health: 2, clothes: 3, cash: 4, good: 5}[l.what] : 0, l ? l.amount : 0, (l && l.good) || 0); });
    }
    boxes(H.slabs(h, low, 18, true)); boxes(H.slabs(h, h.floors, 18)); boxes(H.shell(h, 18));
    if (low < h.floors) boxes(H.shell(h, 18, true));
    const post = H.keeperAt(h);
    houses.cm([post.x, post.y]); houses.cm(post.front);
    const place = k => [h.x + (k % 5 - 2) * h.sx * 0.23, h.y + (Math.floor(k / 5) - 2) * h.sy * 0.23];
    for (let a = 0; a < 32; ++a) { // the ways between the first two floors, and between any two
      const from = place(a % 25), to = place((a * 7 + i) % 25), here = a < 25 ? a % 2 : (a * 5 + j) % h.floors, there = a < 25 ? Math.floor(a / 2) % 2 : (a * 11 + i) % h.floors, z = here * 340, toZ = there * 340 + (a % 3 === 2 ? 150 : 0);
      houses.cm(home.next(from, z, to, toZ)); houses.add(Math.floor(home.floor(from, z) + 0.5));
    }
  }
  for (let i = 0; i < 12; ++i) { // the ways between four houses that stand close together
    const four = [0, 1, 2, 3].map(k => ({x: k % 2 * (1900 + i * 7) - 3000, y: Math.floor(k / 2) * (1890 - i * 5) + 1000, sx: 1700 - (k * 37 + i * 11) % 90, sy: 1720 - (k * 53 + i * 17) % 110, signX: k % 2 ? 1 : -1, signY: k > 1 ? 1 : -1, pick: C.hash(i, k, 1337), floors: 4, hospital: false, station: false}));
    const yard = new H.Yard(four), room = new H.Room(four[i % 4]);
    for (let a = 0; a < 24; ++a) for (let b = 0; b < 24; ++b) {
      const from = [-4150 + a * 180, -100 + a * 7 % 24 * 173], to = [-4150 + b * 5 % 24 * 180, -100 + b * 173], path = yard.way(from, to);
      houses.cm(path.next); houses.add(Math.floor(Math.min(path.far, 1e6) + 0.5)); houses.cm(room.next(from, room.lie[b % room.lie.length], yard));
    }
  }
  for (const [name, h] of Object.entries({houses, hangs, lanes, ways, signals, blocks, roads, numbers, crimes, spread, heists, heroes, shares})) assert.equal(h.value, golden[name], name);
});

test('the name of the player: cleaned like in C++, and every take of every line was recorded', () => {
  for (const [raw, name] of [['', 'Ember'], ['  \u202e \n', 'Ember'], ['  A   b ', 'A b'], ['abcdefghijklmnop', 'abcdefghijkl'], ['abcdefghijk mn', 'abcdefghijk'], ['\ubbfc\uc900', '\ubbfc\uc900'], [undefined, 'Ember']]) assert.equal(cleanName(raw), name);
  assert.equal(personal(['WICK', 'Hello, Ember.', 'X'], "$& <b>", true)[1], 'Hello, $& <b>.', 'the name is only text');
  for (const explorer of [false, true]) for (const moment of Object.keys(LINES)) for (let v = 1; v <= CHAPTERS + 1; ++v) for (let t = 0; t < 3; ++t) for (const l of [...linesFor(moment, v, explorer, t), ...linesFor(moment, v, explorer, t, true)]) for (let k = 0; k < 4; ++k) {
    const id = personal(l, k & 1 ? 'Zoe' : 'Ember', k > 1)[2];
    assert.ok(fs.existsSync(new URL(`../../site/play/voice/${id}.mp3`, import.meta.url)), id);
  }
});

test('every line of the battle royale was recorded', () => {
  let n = 0;
  for (const l of Object.values(ROYALE_LINES).flat(2)) for (let k = 0; k < 4; ++k, ++n) {
    const id = personal(l, k & 1 ? 'Zoe' : 'Ember', k > 1)[2];
    assert.ok(fs.existsSync(new URL(`../../site/play/voice/${id}.mp3`, import.meta.url)), id);
  }
  assert.ok(n >= 40);
});

test('the steps of the tutorial and all calls have their sounds', () => {
  assert.equal(TEACH.length, LESSONS.length);
  for (const [, text, id] of TEACH) if (id) assert.ok(text && fs.existsSync(new URL(`../../site/play/voice/${id}.mp3`, import.meta.url)), id);
  for (const [group, count] of [...Object.entries(CALLS).map(([group, [count]]) => [group, count]), ...['S_Claw', 'M_Still', 'M_Title', 'M_Final', 'M_Wanted', 'M_Horde', 'M_Hospital', 'M_Station', 'A_Hospital', 'A_Station', 'A_Office', 'A_Still', 'A_Hedge', 'A_Steel', 'A_Deep'].map(name => [name, ''])]) for (let k = 1; k <= (count || 1); ++k) assert.ok(fs.existsSync(new URL(`../../site/play/sound/${group}${count && k}.mp3`, import.meta.url)), group + k);
});

test('the city is built: houses, parks, trees, signals, and nothing solid stands on a lane', () => {
  const city = C.cityPlan();
  assert.ok(city.buildings.length > 200 && city.parks.length >= 3 && city.trees.length > 500 && city.signs.length === 2);
  const hung = kind => city.panels.filter(p => p.kind === kind);
  assert.ok(hung('shop').length > 300 && hung('window').length > 150 && hung('board').length > 20 && hung('lit').length > 40);
  for (const [kind, n] of [['shop', Street.SHOPS], ['board', Street.BOARDS], ['window', Street.POSTERS]]) assert.equal(new Set(hung(kind).map(p => p.k)).size, n, `every ${kind} hangs somewhere`);
  for (const p of city.panels) assert.ok(Object.values(p).every(v => typeof v === 'string' || Number.isFinite(v)) && p.w > 0.9 && !C.onRoad(p.x, p.y));
  for (const b of city.solids) if (C.inCity((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2)) assert.ok(!C.onRoad((b.x0 + b.x1) / 2, (b.y0 + b.y1) / 2), JSON.stringify(b));
});

/** Walks to a car, drives to the gate along the streets. */
function drive(game, seconds) {
  const p = game.player, input = {...STILL}, all = [], dt = 1 / 60;
  let way = null, at = 0, back = 0, slow = 0;
  for (let t = 0; t < seconds; t += dt) {
    Object.assign(input, {forward: 0, right: 0, use: false, sprint: true, brake: false, yaw: p.yaw});
    if (!p.car) {
      if (p.x > -30 && way) return {all, t};
      const car = game.traffic.cars.filter(c => !c.driver).sort((a, b) => Math.hypot(a.x - p.x, a.y - p.y) - Math.hypot(b.x - p.x, b.y - p.y))[0], d = Math.hypot(car.x - p.x, car.y - p.y);
      const [ax, ay] = game.indoors.way(p.x, p.y, car.x, car.y); // round the houses, not into them
      input.yaw = Math.atan2(ay - p.y, ax - p.x);
      if (d > 3.5) input.forward = 1; else input.use = Math.round(t * 10) % 2 === 0;
    } else {
      const c = p.car;
      if (!way) { way = C.waypoints(C.nearestNode(c.x + Math.cos(c.yaw) * 24, c.y + Math.sin(c.yaw) * 24), C.node(8, 4)); way.push([-19.5, 0]); at = 0; }
      while (at < way.length - 1 && Math.hypot(way[at][0] - c.x, way[at][1] - c.y) < 5) ++at;
      const [x, y] = way[at], d = Math.hypot(x - c.x, y - c.y), steer = steerTowards(c, x, y), jam = game.traffic.probe(c, 14, false);
      if (at === way.length - 1 && d < 6) { input.brake = true; input.use = c.fast < 1 && Math.round(t * 10) % 2 === 0; }
      else {
        slow = c.fast < 0.5 ? slow + dt : 0;
        if (slow > 4) { back = 1.5; slow = 0; }
        back -= dt;
        input.forward = back > 0 ? -0.8 : throttleFor(Math.min(d < 16 || Math.abs(steer) > 0.4 ? 6 : 15, jam ? Math.max(0, jam.d - 2) : 99), c.speed);
        input.right = back > 0 ? -steer : steer;
      }
    }
    game.update(dt, input);
    for (const v of [p.x, p.y, game.cam.x, game.cam.z]) assert.ok(Number.isFinite(v));
    all.push(...game.events.splice(0));
  }
  return {all, t: seconds};
}

test('from the start in the city to the gate by car', () => {
  const times = [];
  for (let k = 0; k < 8; ++k) {
    const game = new Game({level: 5, seed: 100 + k, place: 'city', explorer: k % 2 === 1});
    assert.ok(C.inCity(game.player.x, game.player.y) && !C.onRoad(game.player.x, game.player.y));
    const {t} = drive(game, 240);
    assert.ok(game.player.x > -32 && !game.player.car, `run ${k} ends at ${game.player.x.toFixed(0)}, ${game.player.y.toFixed(0)}`);
    assert.equal(game.lesson, 3, 'walked, ran and drove; the torch was never lit');
    times.push(t);
  }
  console.log(`  ${times.map(t => t.toFixed(0)).join(', ')} s`);
});

test('a car: top speed, brakes and a turn like the specification of the Windows version', () => {
  const car = new Car(0, 0, 0, false);
  car.brake = false; car.throttle = 1;
  for (let k = 0; k < 60 * 30; ++k) car.drive(1 / 60);
  assert.ok(car.fast > 35 && car.fast < 45, `${car.fast} m/s`);
  car.throttle = -1;
  let way = car.x;
  const from = car.fast;
  while (car.speed > 0.9) car.drive(1 / 60);
  way = car.x - way;
  assert.ok(way < from * from / 2 / 11 && way > from * from / 2 / 20, `${way} m to stop`);
  Object.assign(car, {x: 0, y: 0, yaw: 0, vx: 8, vy: 0, spin: 0, steer: 0, wheel: 1});
  for (let k = 0; k < 60; ++k) { car.throttle = throttleFor(8, car.speed); car.drive(1 / 60); }
  assert.ok(car.yaw > 0.6 && car.y > 1 && Math.abs(car.yaw) < 3, `right turn ${car.yaw}`);
});

test('ten minutes of traffic: it keeps moving, nobody stands in a wall, it costs little', () => {
  const game = new Game({level: 5, seed: 3, place: 'city'}), T = game.traffic, start = performance.now(), stands = new Map();
  let moved = 0, samples = 0, passes = 0;
  for (let k = 0; k < 60 * 600; ++k) {
    game.update(1 / 60, STILL);
    game.events.length = 0;
    if (k % 60) continue;
    for (const c of T.cars) {
      assert.ok(Number.isFinite(c.x + c.y + c.yaw + c.vx));
      if (!c.driver) continue;
      ++samples;
      moved += c.fast;
      passes += !!c.pass;
      stands.set(c, c.fast < 0.3 ? (stands.get(c) || 0) + 1 : 0);
    }
    for (const o of T.people) for (const b of game.walls.near(o.x, o.y)) assert.ok(b.low > 1.9 || !(o.x > b.x0 && o.x < b.x1 && o.y > b.y0 && o.y < b.y1), 'nobody stands in a wall');
  }
  const share = (performance.now() - start) / 600000, mean = moved / samples;
  console.log(`  mean speed ${(mean * 3.6).toFixed(0)} km/h, longest stop ${Math.max(...stands.values())} s, ${(share * 100).toFixed(1)}% of one core`);
  assert.ok(T.cars.filter(c => c.driver && !c.police).length >= 20 && T.people.length >= 45);
  assert.ok(mean > 3 && share < 1, 'faster than real time, also on a slow computer that does other things');
});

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

test('side quest: a robbery between two vaults, at a time, a place and with machines that chance decides', () => {
  const places = new Set(), crews = new Set(), waits = new Set();
  let came = 0;
  const N = 24;
  for (let k = 0; k < N; ++k) {
    const g = new Game({level: 5, seed: 4 + k, place: 'gate', lesson: 99});
    g.heist.quest.left = 1e3; // no other one is due
    g.begin();
    g.update(1 / 30, STILL);
    assert.ok(!g.heist.quest.between);
    Object.assign(g.player, {x: -2.5, maxHealth: 1e6, health: 1e6}); // out of the gate with the coin, the machines behind
    g.secure();
    const start = g.time;
    for (let t = 0; t < 45 && !g.heist.offered; t += 1 / 30) { g.update(1 / 30, STILL); if (g.time - start < 9.5) assert.ok(!g.heist.offered, 'not over the result'); }
    if (!g.heist.offered) continue;
    ++came;
    const s = g.heist.spot, far = Math.hypot(s.x - g.player.x, s.y - g.player.y);
    assert.ok(far >= HEIST.near - 1 && far <= HEIST.far + 1);
    waits.add(Math.round(g.time - start));
    places.add(`${s.x} ${s.y}`);
    crews.add(g.heist.crew.map(m => m.type).join());
    g.player.x = 2; // into the next maze: that is a no
    g.update(1 / 30, STILL);
    assert.ok(!g.heist.offered && !g.heist.quest.between);
  }
  console.log(`  between two vaults: ${came} of ${N}, ${places.size} places, ${crews.size} crews, after ${Math.min(...waits)} to ${Math.max(...waits)} s`);
  assert.ok(Math.max(...waits) < 25, 'before the player has gone into the next vault');
  assert.ok(came >= N * 0.35 && came < N && places.size > came / 3 && crews.size > 2);
});

test('side quest: the police alone rarely win, and the machines hurt who comes near', () => {
  let won = 0, hurt = 0;
  const N = 12;
  for (let k = 0; k < N; ++k) {
    const g = new Game({level: 5, seed: 4 + k, place: 'city', lesson: 99});
    for (let t = 0; t < 40 && !g.heist.offered; t += 1 / 30) g.update(1 / 30, STILL);
    g.heist.answer(true);
    const s = g.heist.spot;
    const out = C.onRoad(s.x - s.ay * 6, s.y + s.ax * 6) ? 11 : -11; // across the street
    Object.assign(g.player, {x: s.x - s.ay * out, y: s.y + s.ax * out, maxHealth: 1e6, health: 1e6});
    for (let t = 0; t < 40 && g.heist.active; t += 1 / 30) g.update(1 / 30, STILL);
    hurt += 1e6 - g.player.health;
    won += g.heist.quest.stopped;
  }
  console.log(`  police alone: ${won} of ${N} in 40 s, the player loses ${(hurt / N).toFixed(0)} health`);
  assert.ok(won <= N / 2 && hurt > 0);
});
