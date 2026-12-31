// Keepers, guests, characters in the streets, shops and money of the browser edition: equal rules as in C++, and a player who goes shopping.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import * as C from '../../site/play/city.mjs';
import * as F from '../../site/play/folk.mjs';
import {COFFEE, PILLS} from '../../site/play/bag.mjs';
import {GRENADE} from '../../site/play/blast.mjs';
import {Game} from '../../site/play/game.mjs';
import {FOLK, ITEMS, LEVELS, WEAPONS} from '../../site/play/data.mjs';
import {KINDS as KIND_NAMES, keeperAt} from '../../site/play/houses.mjs';
import {WEAR} from '../../site/play/wear.mjs';

const golden = JSON.parse(fs.readFileSync(new URL('city.json', import.meta.url)));
const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
const KINDS = KIND_NAMES.length, [SHOP, CAFE, , STORE, HOSPITAL, STATION] = KIND_NAMES.map((_, k) => k);
const WARES = ['clothes', 'coffee', 'meal', 'kit', 'rounds', 'torch', 'police', 'treatment', 'pills', 'vitamins', 'upgrade'];
class Hash {
  h = 2166136261;
  add(...numbers) { for (const v of numbers) for (let k = 0; k < 4; ++k) this.h = Math.imul(this.h ^ (v >>> (8 * k) & 255), 16777619); return this; }
  at(x, y) { return this.add(Math.floor((x - C.CX) * 100 + 0.5 + 1e-6), Math.floor(y * 100 + 0.5 + 1e-6)); }
  words(t) { return this.add(...Buffer.from(t), 0); }
  get value() { return this.h >>> 0; }
}
const run = (g, seconds, input = STILL) => { for (let k = 0; k < seconds * 30; ++k) g.update(1 / 30, {...STILL, ...input}); };
/** A game with the player at the counter of a house of this kind. */
function shopping(kind, options = {}) {
  const g = new Game({level: 3, lesson: 99, place: 'city', money: 500, ...options});
  g.traffic.people = [];
  g.traffic.cars = [];
  g.traffic.maintain = () => {};
  g.heist.update = () => {};
  const h = g.indoors.houses.find(q => q.kind === kind), post = keeperAt(h.plan), p = g.player;
  Object.assign(p, {x: post.front[0] / 100, y: post.front[1] / 100, z: C.KERB, vx: 0, vy: 0});
  g.traffic.level = 0;
  run(g, 1.5);
  const keeper = g.traffic.people.find(o => o.keeper && o.house === h);
  return {g, h, p, keeper, events: type => g.events.filter(e => e.type === type), offer: what => g.folk.offers(keeper).find(o => o.what === what)};
}

test('shops, roles, guests and places equal the C++ version', () => {
  const all = new Hash();
  for (let kind = 0; kind < KINDS; ++kind) for (let shop = 0; shop < 202; shop += 3) for (let way = 0; way < 6; ++way) {
    const bits = (way * 40503 + shop * 7919) % 2 ** ITEMS.count, found = Array.from({length: ITEMS.count}, (_, k) => k).filter(k => Math.floor(bits / 2 ** k) % 2);
    for (const o of F.offersOf(kind, shop, way % 2 > 0, way, found)) all.add(WARES.indexOf(o.what), o.which, o.price, o.amount).words(o.name).words(o.about);
  }
  for (const what of WARES) for (let v = 0; v < 8; ++v) all.words(F.useless(what, v & 1 ? 1 : 0.4, v & 2 ? 1 : 0.4, v & 4 ? 2 : 0));
  for (let v = -25; v < 60; ++v) all.add(F.roleOf(v));
  for (let kind = 0; kind < KINDS; ++kind) { for (let level = 0; level < 12; ++level) all.add(F.guests(kind, level)); for (let v = -4; v < 9; ++v) all.add(F.guestOf(kind, v)); }
  for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) { const b = F.buskerAt(i, j); all.at(b.x, b.y).at(...b.front).add(b.turn); }
  for (let level = 0; level < LEVELS.length; ++level) for (let rank = 0; rank < 5; ++rank) all.add(F.forVault(level, rank));
  for (const v of [-60, -10, 5, 9990]) all.add(F.purse(40, v));
  for (let upgrades = 0; upgrades < 16; ++upgrades) for (let kind = 0; kind < KINDS; ++kind) for (const o of F.offersOf(kind, 4, kind % 2 > 0, 0, [], upgrades)) all.add(o.price, o.amount);
  for (let v = -2; v < 20; ++v) all.add(F.checkedUpgrades(v));
  for (let v = 0; v < 16; ++v) all.add(F.upgraded(v, 0), F.upgraded(v, 1), Math.floor(F.burnScale(v) * 1e6));
  assert.equal(all.value, golden.folk);
});

test('every line has its recording, and the recordings are made from the same words', () => {
  const plan = fs.readFileSync(new URL('../../Scripts/sounds.py', import.meta.url), 'utf8').replace(/\[[a-z ,'-]+\] ?/gi, '');
  const need = (name, text) => {
    assert.ok(fs.existsSync(new URL(`../../site/play/sound/${name}.mp3`, import.meta.url)), name);
    assert.ok(fs.existsSync(new URL(`../../Sounds/${name}.wav`, import.meta.url)), name);
    if (text) assert.ok(plan.includes(text.replace(/'/g, "\\'")) || plan.includes(text), text);
  };
  for (const k of FOLK.keepers) {
    k.hi.forEach((t, n) => need(`${k.voice}Hi${n + 1}`, t));
    k.ty.forEach((t, n) => need(`${k.voice}Ty${n + 1}`, t));
    need(`${k.voice}No1`, k.no);
    need(k.music);
  }
  for (const r of FOLK.roles) for (const [who, lines] of [['W', r.woman], ['M', r.man]]) lines.forEach((t, n) => t && need(`${r.voice}${who}${n + 1}`, t));
  for (const name of ['A_Cafe', 'M_Busker', 'M_Royale', 'S_Cash', 'S_Coins', 'S_Bell', 'S_Drink']) need(name);
  for (const {look} of [...FOLK.keepers, ...FOLK.roles]) for (const [shape] of look.worn) assert.ok(WEAR[shape], shape);
});

test('a keeper stands behind every kind of counter, says hello once and sells', () => {
  for (let kind = 0; kind < KINDS; ++kind) {
    const s = shopping(kind);
    assert.ok(s.keeper, 'keeper ' + kind);
    assert.ok(Math.abs(s.keeper.z - s.p.z) < 0.05, 'stands on the floor');
    assert.equal(s.events('voice').length, 1, 'one hello');
    assert.equal(s.events('voice')[0].who, FOLK.keepers[kind].title);
    assert.equal(s.events('bell').length, 1);
    run(s.g, 5);
    assert.equal(s.events('voice').length, 1, 'only one');
    assert.ok(s.g.folk.near().shop === s.keeper);
    s.g.update(1 / 30, {...STILL, use: true});
    assert.equal(s.events('shop').length, 1, 'the use key opens the shop');
    assert.ok(s.g.folk.offers(s.keeper).length >= 2);
    assert.equal(s.g.traffic.people.filter(o => o.house === s.h && !o.keeper && !o.level).length, F.guests(kind, 0));
    assert.equal(s.g.traffic.people.filter(o => o.house === s.h && o.level === 1).length, F.guests(kind, 1));
  }
});

test('what is bought does what it says, and costs what it says', () => {
  const cafe = shopping(CAFE);
  let had = cafe.g.folk.money;
  const buy = (s, what) => { const o = s.offer(what), money = s.g.folk.money, r = s.g.folk.buy(s.keeper, o); assert.equal(s.g.folk.money, money - (r.ok ? o.price : 0)); return r.ok; };
  assert.ok(buy(cafe, 'coffee'));
  assert.equal(cafe.g.folk.money, had - 15);
  assert.ok(cafe.g.bag.count(COFFEE) === 1 && cafe.g.bag.use(COFFEE) && cafe.p.quickUntil > cafe.g.real + 80, 'it waits in the bag');
  cafe.g.bag.all = 0x30;
  assert.ok(!buy(cafe, 'meal'), 'not hurt, and three in the bag');
  cafe.p.health = 20;
  assert.ok(buy(cafe, 'meal'));
  assert.ok(cafe.p.health >= 60);
  cafe.g.folk.money = 3;
  cafe.g.events.length = 0;
  assert.ok(!buy(cafe, 'coffee'), 'too little money');
  assert.match(cafe.events('voice')[0].name, /^K_CafeNo1$/);

  const store = shopping(STORE), rounds = store.g.folk.offers(store.keeper).filter(o => o.what === 'rounds');
  assert.equal(rounds.length, 4);
  assert.ok(rounds.some(o => o.which === GRENADE) && rounds.some(o => o.which === 5), 'every store has grenades and rockets');
  for (const o of rounds) {
    const a = store.p.ammo[o.which], before = store.p.owned[o.which] ? a.reserve + a.mag : 0;
    store.g.folk.money = 500;
    assert.ok(store.g.folk.buy(store.keeper, o).ok);
    assert.ok(store.p.owned[o.which] && a.reserve + a.mag >= before + o.amount, WEAPONS[o.which].name);
  }
  store.g.torch.fuel = 0.2;
  assert.ok(buy(store, 'torch'));
  assert.equal(store.g.torch.fuel, 1);

  const hospital = shopping(HOSPITAL);
  hospital.p.health = 10;
  assert.ok(buy(hospital, 'treatment'));
  assert.equal(hospital.p.health, hospital.p.maxHealth);
  assert.ok(buy(hospital, 'pills') && hospital.g.bag.use(PILLS));
  const health = hospital.p.health;
  hospital.g.hurtPlayer(20, {x: hospital.p.x + 5, y: hospital.p.y});
  assert.ok(Math.abs(health - hospital.p.health - 10) < 0.01, 'half of the damage');

  const station = shopping(STATION);
  assert.ok(!buy(station, 'police'), 'nobody looks for the player');
  station.g.traffic.report('shots', station.p.x, station.p.y);
  assert.ok(station.g.traffic.level > 0);
  assert.ok(buy(station, 'police'));
  assert.equal(station.g.traffic.level, 0);

  const shop = shopping(SHOP), item = shop.offer('clothes');
  assert.ok(buy(shop, 'clothes'));
  assert.ok(shop.g.clothes.found.has(item.which));
  assert.ok(shop.events('clothes').some(e => e.id === item.which));
  assert.ok(!shop.g.folk.offers(shop.keeper).some(o => o.what === 'clothes' && o.which === item.which), 'sold only once');
});

test('a coffee makes the player faster', () => {
  const way = quick => { const g = new Game({level: 3, lesson: 99, place: 'city'}); g.traffic.people = []; g.traffic.cars = []; g.traffic.maintain = () => {}; const p = g.player; if (quick) p.quickUntil = 1e9; const x = p.x, y = p.y; run(g, 1.2, {forward: 1}); return Math.hypot(p.x - x, p.y - y); };
  const slow = way(false), fast = way(true);
  assert.ok(fast > slow * 1.15, `${slow} ${fast}`);
});

test('guests walk about, stay in their house and run from shots; the keeper hides', () => {
  const s = shopping(CAFE), guests = s.g.traffic.people.filter(o => o.house === s.h && !o.keeper), from = guests.map(o => [o.x, o.y]);
  s.p.x += 0; run(s.g, 40);
  assert.ok(guests.some((o, k) => Math.hypot(o.x - from[k][0], o.y - from[k][1]) > 1), 'they walk');
  for (const o of guests) assert.ok(Math.abs(o.x - s.h.x) < s.h.sx / 2 && Math.abs(o.y - s.h.y) < s.h.sy / 2 && Math.abs(o.z - (C.KERB + 3.4 * (o.level || 0))) < 0.3, `${o.x} ${o.y} ${o.z}`);
  s.g.traffic.panicAround(s.p.x, s.p.y, 30);
  assert.ok(guests.every(o => o.state === 'flee') && s.keeper.state === 'flee');
  assert.equal(s.g.folk.near(), null, 'nobody sells now');
  run(s.g, 12);
  for (const o of [...guests, s.keeper]) assert.notEqual(o.state, 'flee');
  for (const o of guests) assert.ok(Math.abs(o.x - s.h.x) < s.h.sx / 2 && Math.abs(o.y - s.h.y) < s.h.sy / 2, 'still inside');
  assert.ok(s.g.folk.near().shop, 'the shop is open again');
});

test('people go away behind the player, and there are none among zombies or in the battle royale', () => {
  const s = shopping(SHOP);
  s.p.x = C.START.x; s.p.y = C.START.y; s.p.z = C.groundAt(s.p.x, s.p.y);
  const far = s.g.indoors.houses.reduce((a, h) => Math.hypot(h.x - s.h.x, h.y - s.h.y) > Math.hypot(a.x - s.h.x, a.y - s.h.y) ? h : a);
  s.p.x = far.doors[0].outside[0] / 100; s.p.y = far.doors[0].outside[1] / 100;
  run(s.g, 1.5);
  assert.ok(!s.g.traffic.people.some(o => o.house === s.h));
  assert.ok(s.g.traffic.people.filter(o => o.folk).length <= 24);
  for (const options of [{zombies: true}, {rivals: 50}]) {
    const g = new Game({level: 3, lesson: 99, place: 'city', ...options});
    run(g, 2);
    assert.ok(!g.traffic.people.some(o => o.folk), JSON.stringify(options));
    assert.equal(g.folk.near(), null);
  }
});

test('passers-by have roles, talk, and joggers run on', () => {
  const g = new Game({level: 3, lesson: 99, place: 'city'}), p = g.player;
  run(g, 3);
  const roles = new Set(g.traffic.people.filter(o => !o.cop && !o.folk).map(o => o.role));
  assert.ok(roles.size >= 6, [...roles].join());
  for (const [role, stops] of [[2, true], [1, false]]) {
    const o = g.traffic.people.find(q => q.role === role && !q.folk);
    g.traffic.people = [o];
    g.traffic.cars = [];
    g.traffic.maintain = () => {};
    Object.assign(p, {x: o.x - 1.2, y: o.y, z: o.z, yaw: 0, vx: 0, vy: 0});
    Object.assign(o, {state: 'walk', phone: false});
    g.events.length = 0;
    assert.ok(g.folk.near().talk === o);
    g.update(1 / 30, {...STILL, use: true});
    const said = g.events.find(e => e.type === 'voice');
    assert.ok(said && said.text && said.who === FOLK.roles[role].title, JSON.stringify(said));
    if (!stops) { assert.equal(g.talks.view.answers.length, 2, 'only the story, or goodbye'); g.talks.close(); o.talk = 0; }
    const x = o.x, y = o.y;
    run(g, 1);
    assert.equal(Math.hypot(o.x - x, o.y - y) < 0.3, stops, FOLK.roles[role].title);
    g.traffic = new g.traffic.constructor(g);
    run(g, 3);
  }
});

test('a musician plays in front of every park', () => {
  const g = new Game({level: 3, lesson: 99, place: 'city'}), p = g.player, spot = g.folk.places[0];
  // No traffic and no robbery: a car that comes too near is a second fright, and the way back takes twice as long.
  g.traffic.cars = [];
  g.traffic.maintain = g.traffic.police = () => {};
  g.heist.update = () => {};
  assert.ok(g.folk.places.length >= 4, String(g.folk.places.length));
  for (const at of g.folk.places) { assert.ok(!C.onRoad(at.x, at.y), 'not in the road'); assert.ok(Math.abs(C.groundAt(at.x, at.y) - C.KERB) < 0.02); }
  Object.assign(p, {x: spot.front[0], y: spot.front[1], z: C.KERB, vx: 0, vy: 0});
  run(g, 1.5);
  const o = g.folk.music;
  assert.ok(o && Math.hypot(o.x - spot.x, o.y - spot.y) < 0.6 && o.worn.some(w => w.mesh === 'wearGuitar'));
  g.traffic.panicAround(o.x + 1, o.y, 20);
  run(g, 2);
  assert.ok(Math.hypot(o.x - spot.x, o.y - spot.y) > 3, 'runs away');
  assert.equal(g.folk.music, null);
  run(g, 45);
  assert.ok(Math.hypot(o.x - spot.x, o.y - spot.y) < 1, 'comes back');
});

test('money comes from houses, machines and robberies, and stays within its bounds', () => {
  const g = new Game({level: 3, lesson: 99, place: 'city'}), p = g.player;
  assert.equal(g.folk.money, FOLK.start);
  g.things.push({kind: 'cash', amount: 25, x: p.x, y: p.y, z: p.z});
  run(g, 0.2);
  assert.equal(g.folk.money, FOLK.start + 25);
  assert.ok(g.events.some(e => e.type === 'money' && e.amount === 25));
  g.folk.earn(1e6);
  assert.equal(g.folk.money, FOLK.most);
  const match = new Game({level: 3, lesson: 99, rivals: 50});
  match.folk.earn(100);
  assert.equal(match.folk.money, FOLK.start, 'no money in a match');
});
