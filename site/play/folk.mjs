// People with a task: keepers behind the counters, guests in the houses and characters in the streets; what the shops sell, and money.
// The rules are a port of Source/TimeTorch/TTFolkLogic.h (metres here, centimetres there); the tables come from data.mjs.
import {FOLK, ITEMS, SCRIPTS, SHOUTS} from './data.mjs';
import {BLOCKS, KERB, blockLoop, blockOf, isOpenGround, mapNow, mapNumber} from './city.mjs';
import {keeperAt, lookOf} from './houses.mjs';
import {floorAt, homeOf} from './indoors.mjs';
import {COFFEE, GOODS, KIT, MEAL, OIL, PILLS, VITAMINS, fits, whatWith} from './bag.mjs';
import {cost} from './laws.mjs';
import {Person} from './traffic.mjs';
import {againOf, cityTalk, hasTime, nameOf, patrolTalk, storyAt, storyFor, storyOnPatrol} from './talk.mjs';

export const QUARTER = Math.PI / 2;
const any = n => Math.floor(Math.random() * n), pick = list => list[any(list.length)];
export const purse = (has, more) => Math.max(0, Math.min(FOLK.most, has + more));
export const forVault = (level, rank) => 100 + 8 * level + 15 * rank;
export const priceOf = item => 80 + item * 13 % 6 * 25;
/** Upgrades stay for good. Two bits for each kind: how many steps the player has bought. */
export const WICK = 0, VEST = 1, STEPS = 3, WICK_SECONDS = 0.5, VEST_HEALTH = 10;
export const stepOf = (upgrades, which) => upgrades >> 2 * which & 3, upgradePrice = step => 250 * (step + 1);
export const upgraded = (upgrades, which) => stepOf(upgrades, which) < STEPS ? upgrades + (1 << 2 * which) : upgrades;
export const checkedUpgrades = v => Number.isInteger(v) && v >= 0 && v < 16 ? v : 0;
/** So much of the torch burns in one second, of 1 without the upgrade. */
export const burnScale = (upgrades, seconds = 5) => seconds / (seconds + WICK_SECONDS * stepOf(upgrades, WICK));
const LONGER = 'The Time Torch burns half a second longer, for good. There are three steps.';
const SHOP = 0, CAFE = 1, LOBBY = 2, STORE = 3, HOSPITAL = 4;

/** What is on the counter: {what, which, price, amount, name, about}. shop: the number of the house, found: the numbers of the clothing items the player has. */
export function offersOf(kind, shop, armed, wanted, found, upgrades = 0) {
  const all = [], stars = Math.max(1, wanted), add = (what, which, price, amount, name, about) => all.push({what, which, price: cost(price), amount, name, about});
  const clothes = (most, from, lost) => {
    for (let n = 0; n < ITEMS.count && most > 0; ++n) {
      const item = (shop * 5 + from + n * 7) % ITEMS.count;
      if (found.includes(item)) continue;
      add('clothes', item, lost ? 35 : priceOf(item), 0, '', lost ? 'Lost and found. Nobody has asked for it.' : 'You put it on at once, and it is yours for good.');
      --most;
    }
  };
  const better = (which, name, about) => { const step = stepOf(upgrades, which); if (step < STEPS) add('upgrade', which, upgradePrice(step), step + 1, name, about); };
  switch (kind) {
    case SHOP: clothes(3, 0, false); break;
    case CAFE:
      add('coffee', 0, 15, 90, 'COFFEE', 'You run a quarter faster for 90 seconds.');
      if (armed) add('meal', 0, 20, 40, 'SANDWICH', '+40 health.');
      break;
    case LOBBY: if (armed) add('police', 0, 70 * stars, 0, 'LAWYER', 'One call, and the police stop looking for you.'); break;
    case STORE:
      if (!armed) { better(WICK, 'LONGER WICK', LONGER); break; }
      add('kit', 0, 25, 50, 'FIRST-AID KIT', '+50 health.');
      // Every store has rockets and grenades, and one half of the other rounds or the other half.
      if (shop % 2) { add('rounds', 1, 45, 60, 'SMG ROUNDS', '60 rounds. The first box comes with the weapon.'); add('rounds', 3, 60, 50, 'RIFLE ROUNDS', '50 rounds. The first box comes with the weapon.'); }
      else { add('rounds', 2, 45, 16, 'SHOTGUN SHELLS', '16 shells. The first box comes with the weapon.'); add('rounds', 6, 80, 10, 'SNIPER ROUNDS', '10 rounds. The first box comes with the rifle and its telescope.'); }
      add('rounds', 5, 90, 1, 'ROCKET', 'For the bazooka, which comes with the first one.');
      add('rounds', 4, 60, 2, 'GRENADES', 'Two of them, to throw. They burst after two seconds.');
      better(WICK, 'LONGER WICK', LONGER);
      break;
    case HOSPITAL:
      if (armed) { add('treatment', 0, 40, 0, 'TREATMENT', 'Full health.'); add('pills', 0, 30, 90, 'PAINKILLERS', 'Half of the damage for 90 seconds.'); }
      add('vitamins', 0, 25, 180, 'VITAMINS', 'You run a quarter faster for three minutes.');
      return all;
    default:
      if (armed) { add('police', 0, 45 * stars, 0, 'PAY THE FINE', 'The police stop looking for you.'); better(VEST, 'BETTER VEST', '10 more health, for good. There are three steps. Not in a battle royale.'); }
      clothes(1, 3, true);
      return all;
  }
  add('torch', 0, 25, 0, 'TORCH OIL', 'The Time Torch is full again.');
  return all;
}
/** What can be carried away in the bag instead of being used at the counter; undefined = nothing of the kind. */
export const GOOD_OF = {kit: KIT, meal: MEAL, pills: PILLS, coffee: COFFEE, vitamins: VITAMINS, torch: OIL};
/** Why somebody would pay for nothing; empty = it is of use. health and torch: shares from 0 to 1. */
export const useless = (what, health, torch, wanted) => ['meal', 'kit', 'treatment'].includes(what) ? health >= 0.995 ? 'You are not hurt.' : '' : what === 'torch' ? torch >= 0.995 ? 'Your torch is full.' : ''
  : what === 'police' && wanted <= 0 ? 'The police are not looking for you.' : '';

const [CITIZEN, JOGGER, TOURIST, WORKER, ELDER, COURIER, OFFICE, BUSKER] = [0, 1, 2, 3, 4, 5, 6, 7];
const TURN = [CITIZEN, OFFICE, JOGGER, CITIZEN, TOURIST, COURIER, CITIZEN, ELDER, OFFICE, CITIZEN, WORKER, TOURIST, CITIZEN, JOGGER, OFFICE, CITIZEN, COURIER, ELDER, CITIZEN, TOURIST];
/** The role of a passer-by, for a number that goes up with every new one. */
export const roleOf = number => TURN[(number % 20 + 20) % 20];
/** So many are on a floor. Higher up there is nobody on every fourth one. */
export const guests = (kind, level) => level > 1 ? [0, 2, 1, 1][(level + kind) % 4] : (level ? [1, 2, 2, 1, 1, 1] : [2, 3, 1, 1, 2, 1])[kind];
export const guestOf = (kind, number) => [[CITIZEN, TOURIST, CITIZEN], [OFFICE, CITIZEN, TOURIST], [OFFICE, CITIZEN, OFFICE], [WORKER, CITIZEN, WORKER], [ELDER, CITIZEN, ELDER], [TOURIST, CITIZEN, OFFICE]][kind][(number % 3 + 3) % 3];
/** Where a street musician stands: on the pavement in front of a park, with the back to the trees. {x, y, turn, front} */
export function buskerAt(i, j) {
  const loop = blockLoop(i, j), side = (i * 3 + j) % 4, a = loop[side], b = loop[(side + 1) % 4], mid = [0, 1].map(k => (loop[0][k] + loop[2][k]) / 2), walk = [0, 1].map(k => a[k] * 0.42 + b[k] * 0.58), edge = [0, 1].map(k => (a[k] + b[k]) / 2 - mid[k]);
  const long = Math.hypot(...edge), out = edge.map(v => v / long);
  return {x: walk[0] - out[0] * 0.6, y: walk[1] - out[1] * 0.6, front: [walk[0] + out[0] * 0.6, walk[1] + out[1] * 0.6], turn: Math.abs(out[0]) > Math.abs(out[1]) ? out[0] > 0 ? 0 : 2 : out[1] > 0 ? 1 : 3};
}

/** Puts somebody into the clothes of a keeper or a role. HATS: shapes that sit on the head. */
const HATS = ['Beanie', 'HardHat', 'TopHat', 'Headphones', 'Shades', 'RoundGlasses', 'Goggles'];
export function clothe(o, look) {
  if (look.who) o.woman = look.who === 1;
  if (look.top) o.shirt = look.top;
  if (look.legs) o.pants = look.legs;
  if (look.hair) o.hair = look.hair;
  o.cap = look.cap;
  // As CUTS in the wardrobe: 1 open jacket, 8 short sleeves, 16 suit.
  if (look.top) { o.cut = 4 + [0, 1, 8, 16][look.cut]; o.open = false; }
  o.worn = look.worn.map(([shape, color]) => ({mesh: 'wear' + shape, color, head: HATS.includes(shape)}));
  return o;
}

const NEAR = 28, FAR = 44, MOST = 12;

export class Folk {
  constructor(game) {
    Object.assign(this, {game, money: 0, wait: 0, number: 0, greeted: null, said: {}, inside: null, heard: -9, tellers: new Map(), told: new Set()}); // who tells which story, and which ones are told
    this.places = [];
    for (let i = 0; i < BLOCKS; ++i) for (let j = 0; j < BLOCKS; ++j) if (isOpenGround(i, j)) this.places.push(buskerAt(i, j));
  }
  /** The modes ZOMBIES and BATTLE ROYALE have neither shops nor keepers. */
  get open() { return !this.game.empty; }
  get here() { return this.game.traffic.people; }

  earn(amount, quiet = false, always = false) {
    const g = this.game;
    if ((g.royale && !always) || !amount) return;
    this.money = purse(this.money, amount);
    g.tell('money', {amount, money: this.money});
    if (!quiet) { g.say(`+$${amount}`, 1.4, 'good'); g.tell('cash'); }
  }

  // ---- who is where ------------------------------------------------------------------------------

  add(o, more) { Object.assign(o, {folk: true, state: 'post', talk: 0, phone: false, turnTo: o.yaw, ...more}); this.here.push(o); return o; }
  /** Keepers and guests of the houses near the player; upstairs only in the house the player is in, on the floors around the player. */
  fill() {
    const g = this.game, p = g.player, home = g.indoors.at(p.x, p.y), mine = home ? g.indoors.level(home, p.foot ?? p.z) : 0;
    const drop = o => !o.folk || o.errand || (o.busker ? Math.hypot(o.x - p.x, o.y - p.y) < 95 : o.level ? o.house === home && Math.abs(o.level - mine) < 3 : Math.hypot(o.house.x - p.x, o.house.y - p.y) < FAR);
    g.traffic.people = this.here.filter(drop);
    const has = (h, level) => this.here.some(o => o.folk && o.house === h && o.level === level), near = h => h === home || Math.hypot(h.x - p.x, h.y - p.y) < NEAR;
    const [bi, bj] = blockOf(p.x, p.y);
    for (const h of g.indoors.houses) {
      const [i, j] = h.block ||= blockOf(h.x, h.y);
      if (Math.abs(i - bi) > 1 || Math.abs(j - bj) > 1 || !near(h)) continue;
      if (!has(h, 0) && this.here.filter(o => o.folk && !o.errand).length < MOST) {
        const post = keeperAt(h.plan), o = clothe(new Person(post.x / 100, post.y / 100), FOLK.keepers[h.kind].look);
        this.add(o, {house: h, level: 0, keeper: true, yaw: post.turn * QUARTER, post: post.turn * QUARTER, turnTo: post.turn * QUARTER, front: post.front.map(v => v / 100), z: KERB});
        this.invite(h, 0);
      }
      if (h === home) for (let level = Math.max(1, mine - 1); level <= Math.min(mine + 1, h.plan.floors - 1); ++level) if (!has(h, level)) this.invite(h, level);
    }
    for (const at of this.places) if (Math.hypot(at.x - p.x, at.y - p.y) < 80 && !this.here.some(o => o.busker && Math.hypot(o.x - at.x, o.y - at.y) < 25)) {
      this.add(clothe(new Person(at.x, at.y), FOLK.roles[BUSKER].look), {busker: true, role: BUSKER, post: at.turn * QUARTER, yaw: at.turn * QUARTER, turnTo: at.turn * QUARTER, z: KERB, tall: 1});
    }
  }
  invite(h, level) {
    const g = this.game, places = homeOf(h).on(level).lie, kind = lookOf(h.plan, level);
    if (g.tale && g.tale.empty(h, level)) return;
    for (let k = 0; k < guests(kind, level); ++k) {
      const role = guestOf(kind, k + this.number++), [x, y] = places[k % places.length], o = clothe(new Person(x / 100 + (k % 2) * 0.5, y / 100 + 0.4), FOLK.roles[role].look);
      this.add(o, {house: h, level, role, state: 'look', wait: 2 + Math.random() * 8, goal: null, pace: Math.min(1.5, FOLK.roles[role].pace || 1.4), z: floorAt(level)});
    }
  }
  /** What a guest does: goes from shelf to shelf, stands before the counter and looks at things. A fright sends it to the farthest corner. */
  live(o, dt) {
    const g = this.game, p = g.player, t = g.traffic, same = Math.abs(p.z - o.z) < 1.7;
    o.speed = 0;
    o.aiming = false;
    if (o.errand) { g.errands.live(o, dt); return; }
    if (o.keeper) o.z = KERB - (o.duck = Math.max(0, Math.min(0.72, (o.duck || 0) + (o.state === 'flee' ? 2.6 : -1.2) * dt)));
    const face = yaw => { o.yaw += Math.atan2(Math.sin(yaw - o.yaw), Math.cos(yaw - o.yaw)) * Math.min(1, 6 * dt); };
    if (o.state === 'flee') {
      if ((o.clock += dt) > 8) { o.state = o.keeper || o.busker ? 'back' : 'look'; o.wait = 1; o.goal = null; return; }
      if (o.keeper) return; // ducks behind the counter
      if (o.busker) { const dx = o.x - o.fromX, dy = o.y - o.fromY, l = Math.hypot(dx, dy) || 1; t.step(o, o.x + dx / l * 5, o.y + dy / l * 5, dt, o.run, o.z); return; }
      const lie = homeOf(o.house).on(o.level).lie.map(q => [q[0] / 100, q[1] / 100]);
      o.goal ||= lie.reduce((a, b) => Math.hypot(b[0] - o.fromX, b[1] - o.fromY) > Math.hypot(a[0] - o.fromX, a[1] - o.fromY) ? b : a);
      if (Math.hypot(o.goal[0] - o.x, o.goal[1] - o.y) > 0.7) t.step(o, ...o.goal, dt, o.run, o.z);
      return;
    }
    if (o.talk > 0) { o.talk -= dt; face(Math.atan2(p.y - o.y, p.x - o.x)); return; }
    if (o.keeper) {
      const yaw = Math.atan2(p.y - o.y, p.x - o.x), off = Math.atan2(Math.sin(yaw - o.post), Math.cos(yaw - o.post));
      face(same && !p.car && g.indoors.at(p.x, p.y) === o.house && Math.abs(off) < 1.3 ? yaw : o.post);
      return;
    }
    if (o.busker) {
      const at = this.places.reduce((a, b) => Math.hypot(b.x - o.x, b.y - o.y) < Math.hypot(a.x - o.x, a.y - o.y) ? b : a);
      if (Math.hypot(at.x - o.x, at.y - o.y) > 0.4) t.step(o, at.x, at.y, dt, 1.4, o.z); else { o.state = 'post'; face(o.post); }
      return;
    }
    if (o.goal) {
      const left = t.step(o, ...o.goal, dt, o.pace, o.z);
      o.held = o.speed < 0.2 ? (o.held || 0) + dt : 0;
      if (left < 0.6 || o.held > 1.5) { o.goal = null; o.held = 0; o.wait = 4 + Math.random() * 9; o.turnTo = Math.random() * 6; }
    } else if ((o.wait -= dt) <= 0) {
      const lie = homeOf(o.house).on(o.level).lie, keeper = !o.level && this.here.find(k => k.keeper && k.house === o.house), taken = q => this.here.some(k => k !== o && k.goal && Math.hypot(k.goal[0] - q[0], k.goal[1] - q[1]) < 1);
      const to = keeper && Math.random() < 0.3 ? keeper.front : pick(lie).map(v => v / 100);
      if (taken(to)) o.wait = 1; else o.goal = [...to];
    } else face(o.turnTo);
  }

  // ---- talking -----------------------------------------------------------------------------------

  /** Never the same line twice in a row. */
  turn(key, count) { const last = this.said[key]; let n = any(count); if (n === last) n = (n + 1) % count; this.said[key] = n; return n; }
  /** first: before the radio. chat: the words are on the screen already. asked: the player spoke to them just now, so they may interrupt the last one, but not the radio. */
  speak(o, name, who, text, first = false, chat = false, asked = false) { this.heard = this.game.real; o.spokeAt = this.game.real; this.game.tell('voice', {name, who, text, first, chat, asked, x: o.x, y: o.y, z: o.z}); }
  keeper(o, part) {
    const k = FOLK.keepers[o.house.kind], list = part === 'Hi' ? k.hi : part === 'Ty' ? k.ty : [k.no], n = this.turn(k.voice + part, list.length);
    this.speak(o, `${k.voice}${part}${n + 1}`, k.title, list[n]);
  }
  /** Somebody still has something to tell about themselves. Everybody with the same voice has the same story: only the first one tells it. */
  hasStory(o, n) { const who = this.tellers.get(n); return n >= 0 && !this.told.has(n) && (!who || who === o || !this.here.includes(who)); }
  /** The first part of a story, or all of it. The first time it is worth something. */
  tells(o, n, whole) {
    const g = this.game, s = SCRIPTS.stories[n];
    this.tellers.set(n, o);
    if (!whole || this.told.has(n)) return;
    this.told.add(n);
    const before = g.records.of('stories');
    if (before >> n & 1) return;
    g.count('stories', 1 << n);
    this.earn(SCRIPTS.pays, true);
    g.tell('story', {n});
  }
  /** At a counter: {label, say}, one part of the story after the other. */
  word(keeper) {
    const n = storyAt(keeper.house.kind), s = SCRIPTS.stories[n], part = this.told.has(n) ? 3 : this.tellers.has(n) ? 2 : 1, [name, text] = part === 3 ? againOf(n) : [`${s.voice}Who${part}`, part === 2 ? s.second : s.first];
    return {who: part > 1 ? s.name : FOLK.keepers[keeper.house.kind].title, label: ['', SCRIPTS.ask, s.asked, 'Have a word'][part].toUpperCase(), say: () => { this.speak(keeper, name, s.name, text); if (part < 3) this.tells(keeper, n, part === 2); }};
  }
  talkTo(o) {
    if (o.cop) {
      const n = storyOnPatrol(o.woman), again = againOf(n);
      if (this.hasStory(o, n)) this.game.talks.begin(o, 'OFFICER', patrolTalk(o.woman)); else { o.talk = 3; this.speak(o, again[0], this.tellers.get(n) === o ? SCRIPTS.stories[n].name : 'OFFICER', again[1], false, false, true); }
      return;
    }
    const r = FOLK.roles[o.role ?? CITIZEN], n = this.turn(r.voice + o.woman, 3), story = storyFor(o.role ?? CITIZEN, o.woman), known = this.told.has(story) && this.tellers.get(story) === o;
    if (o.role !== JOGGER && o.role !== COURIER) o.talk = 4;
    // On another map everybody has something to say about it now and then.
    const [id, text] = known ? againOf(story) : mapNumber() && this.turn('map', 3) === 0 ? [`N_Map${mapNumber()}${o.woman ? 'W' : 'M'}1`, mapNow().people[o.woman ? 0 : 1]] : [`${r.voice}${o.woman ? 'W' : 'M'}${n + 1}`, (o.woman ? r.woman : r.man)[n]];
    const tells = this.hasStory(o, story), title = known ? nameOf(story, r.title) : r.title;
    if (tells || hasTime(o.role ?? CITIZEN)) this.game.talks.begin(o, title, cityTalk(o.role ?? CITIZEN, o.woman, id, text, this.game.explorer, tells ? story : -1)); else this.speak(o, id, title, text, false, false, true);
  }
  /** What the use key does on foot: {shop: keeper} at a counter, {talk: person} next to somebody, or null. */
  near() {
    const g = this.game, p = g.player;
    if (!this.open || p.car || p.dead || g.respawn > 0) return null;
    const calm = o => !o.down && o.state !== 'flee' && Math.abs(o.z - p.z) < 1.7, far = o => Math.hypot(o.x - p.x, o.y - p.y);
    const keeper = this.here.find(o => o.keeper && calm(o) && Math.hypot(o.front[0] - p.x, o.front[1] - p.y) < FOLK.counter);
    if (keeper) return {shop: keeper};
    // Who belongs to a side job comes before the passers-by.
    const order = o => far(o) + (g.errands.prompt(o) ? 0 : 10);
    let best = null;
    for (const o of this.here) {
      if ((o.cop && (o.engaged || o.heist || g.traffic.level)) || o.keeper || !calm(o) || o.talk > 0 || far(o) > FOLK.reach || (best && order(o) > order(best))) continue;
      if (((o.x - p.x) * Math.cos(p.yaw) + (o.y - p.y) * Math.sin(p.yaw)) > 0.2 * far(o)) best = o;
    }
    return best && {talk: best};
  }
  /** The use key; true when it was for somebody here. A car next to the player comes before a talk. */
  use(car) {
    const n = this.near();
    if (!n || (car && !n.shop && !this.game.errands.prompt(n.talk))) return false;
    this.game.learn.note(n.talk ? 'talked' : 'shopped');
    if (n.talk) { if (!this.game.errands.talk(n.talk)) this.talkTo(n.talk); } else this.game.tell('shop', {keeper: n.shop});
    return true;
  }

  // ---- the counter -------------------------------------------------------------------------------

  offers(keeper) { const g = this.game; return offersOf(keeper.house.kind, keeper.house.n, !g.explorer, g.traffic.level, [...g.clothes.found], g.upgrades); }
  /** What happens to it at once: 'keep' = it goes into the bag, 'use', or undefined for what is not carried. */
  way(offer) {
    const g = this.game, p = g.player, good = GOOD_OF[offer.what];
    return good === undefined ? undefined : whatWith(good, p.maxHealth - p.health, offer.amount, g.torch.fuel, fits(g.bag.all, good, g.bag.room), true);
  }
  reason(offer) {
    const g = this.game, p = g.player, way = this.way(offer), no = way === 'keep' ? '' : useless(offer.what, p.health / p.maxHealth, g.torch.fuel, g.traffic.level);
    return no && way ? `${no} And you carry ${g.bag.count(GOOD_OF[offer.what])} already.` : no;
  }
  /** Pays and hands over: {ok, text}. */
  buy(keeper, offer) {
    const g = this.game, p = g.player, no = this.reason(offer);
    if (no) return {ok: false, text: no};
    if (this.money < offer.price) { this.keeper(keeper, 'No'); return {ok: false, text: `You have $${this.money}. That is not enough.`}; }
    this.money = purse(this.money, -offer.price);
    const good = GOOD_OF[offer.what], way = good === undefined ? '' : g.bag.take(good, {gives: offer.amount, paid: true});
    switch (offer.what) {
      case 'clothes': g.clothes.found.add(offer.which); g.tell('clothes', {id: offer.which}); break;
      case 'treatment': p.health = p.maxHealth; break;
      case 'rounds': g.takeRounds(offer.which, offer.amount); break;
      case 'police': g.traffic.clear(true); break;
      case 'upgrade': g.upgrade(offer.which); g.tell('unlocked'); break;
    }
    g.tell('money', {amount: -offer.price, money: this.money});
    g.tell('coins');
    this.keeper(keeper, 'Ty');
    return {ok: true, kept: !!way, text: way === 'keep' ? `${GOODS[good].name}: in your bag, ${g.bag.count(good)} of ${g.bag.room}.` : way ? `${GOODS[good].name}: used at once.` : 'Thank you!'};
  }

  // ---- one step ----------------------------------------------------------------------------------

  update(dt) {
    const g = this.game, p = g.player, h = p.car || p.x > 0 ? null : g.indoors.at(p.x, p.y);
    if (h !== this.inside) { if (h && this.open) g.tell('bell', {x: p.x, y: p.y}); this.inside = h; this.enteredAt = g.real; }
    if (!this.open) return;
    if (p.x < 30 && (this.wait -= dt) <= 0) { this.wait = 0.5; this.fill(); }
    this.remark(dt);
    // The keeper says hello, once for each visit.
    if (h && this.greeted !== h && g.real - this.enteredAt > 0.6 && !g.traffic.level) {
      const k = this.here.find(o => o.keeper && o.house === h && !o.down && o.state !== 'flee');
      if (k && Math.hypot(k.x - p.x, k.y - p.y) < 9 && Math.abs(k.z - p.z) < 2) { this.greeted = h; this.keeper(k, 'Hi'); }
    } else if (!h && this.greeted && Math.hypot(this.greeted.x - p.x, this.greeted.y - p.y) > 25) this.greeted = null;
  }
  /** Somebody has a word for the player who passes by; an officer on patrol talks into the radio. */
  remark(dt) {
    const g = this.game, p = g.player, [least, most] = SHOUTS.pass;
    if ((this.quiet = (this.quiet ?? least) - dt) > 0) return;
    this.quiet = 0.4;
    if (p.car || p.dead || g.respawn > 0 || g.traffic.level || g.real - this.heard < 4 || g.inMaze()) return;
    const far = o => Math.hypot(o.x - p.x, o.y - p.y), free = o => !o.down && !o.keeper && !o.errand && !o.heist && !o.engaged && o.state !== 'flee' && !(o.talk > 0) && !(g.real - o.passed < SHOUTS.again);
    const one = this.here.filter(o => free(o) && Math.abs((o.z || 0) - (p.z || 0)) < 1.7 && far(o) < (o.cop ? SHOUTS.chatReach : SHOUTS.passReach)).sort((a, b) => far(a) - far(b))[0];
    if (!one) return;
    one.passed = one.spokeAt = g.real;
    this.quiet = least + (most - least) * Math.random();
    g.traffic.shout(one, one.cop ? 'Chat' : 'Pass');
  }
  /** The nearest musician who plays, for the sound: {x, y} or null. */
  get music() {
    const p = this.game.player;
    return this.here.filter(o => o.busker && !o.down && o.state !== 'flee').sort((a, b) => Math.hypot(a.x - p.x, a.y - p.y) - Math.hypot(b.x - p.x, b.y - p.y))[0] || null;
  }
}
