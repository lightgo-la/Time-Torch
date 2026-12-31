// Side jobs of the city: somebody in the street needs help, and whoever says yes has some time for it. The rules are those of
// Source/TimeTorch/TTErrandLogic.h (centimetres, as there; Tests/Web compares them). Below: the jobs while somebody plays, in metres.
import * as C from './city.mjs';
import {ERRAND, FOLK} from './data.mjs';
import {clothe} from './folk.mjs';
import {furniture, kindOf, spotsOf} from './houses.mjs';
import {floorAt} from './indoors.mjs';
import {nextSeed} from './rules.mjs';
import {Person} from './traffic.mjs';

const roll = (dice, sides) => (dice >>> 12) % sides, far = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1]);
export const [PARCEL, PHOTO, SIGNAL, DISGUISE, BOMBS, SCORE] = [0, 1, 2, 3, 4, 5], KINDS = 6;
const LEFT = 17000, HOSPITAL = 4, STATION = 5;
export const NEAREST = 3000, FARTHEST = 8500;

// ---- one after the other -------------------------------------------------------------------------

/** TTErrand::Board: quiet, posted (somebody waits), asked (the question is on the screen), active. */
export class Board {
  now = 'quiet'; which = 0; left = 12; dice = 1; had = 0; done = Array(KINDS).fill(0);
  shuffle(seed) { this.dice = nextSeed(seed); return this; }
  next() { return this.dice = nextSeed(this.dice); }
  roll(sides) { return roll(this.next(), sides); }
  update(seconds, free, away) {
    switch (this.now) {
      case 'quiet':
        if (free) this.left -= seconds;
        if (this.left > 0 || !free) return '';
        this.which = this.draw();
        this.now = 'posted';
        return 'posted';
      case 'posted':
        if (away <= LEFT) return '';
        this.had &= ~(1 << this.which); // the same job comes again
        this.now = 'quiet';
        this.left = 3;
        return 'moved';
      case 'asked':
        this.left -= seconds;
        return this.left <= 0 || !free || away > ERRAND.askReach * 100 ? this.answer(false) : '';
      default:
        this.left -= seconds;
        return this.left <= 0 ? this.end('lost') : '';
    }
  }
  ask() {
    if (this.now !== 'posted') return false;
    this.now = 'asked';
    this.left = ERRAND.ask;
    return true;
  }
  /** Who says no may still come back: somebody goes on waiting. */
  answer(yes, limit = 0) {
    if (this.now !== 'asked') return '';
    this.now = yes ? 'active' : 'posted';
    this.left = limit;
    return yes ? '' : 'refused';
  }
  win() { if (this.now !== 'active') return ''; ++this.done[this.which]; return this.end('won'); }
  leave() { return this.now === 'quiet' ? '' : this.end(this.now === 'active' ? 'lost' : 'moved'); }
  end(event) { this.now = 'quiet'; this.left = 20 + 30 * this.roll(1001) / 1000; return event; }
  /** Every kind comes once before one comes again. */
  draw() {
    if (this.had === (1 << KINDS) - 1) this.had = 1 << this.which; // not the same one twice in a row
    const all = Array.from({length: KINDS}, (_, k) => k).filter(k => !(this.had >> k & 1)), k = all[this.roll(all.length)];
    this.had |= 1 << k;
    return k;
  }
}

// ---- places ----------------------------------------------------------------------------------------

/** One side of a block: a place on the pavement with the back to the houses. t: from its first corner to the second. */
function post(loop, s, t) {
  const a = loop[s], b = loop[(s + 1) % 4], walk = [0, 1].map(k => a[k] * (1 - t) + b[k] * t), edge = [0, 1].map(k => (a[k] + b[k]) / 2 - (loop[0][k] + loop[2][k]) / 2), long = Math.hypot(...edge), out = edge.map(v => v / long);
  return {at: walk.map((v, k) => v - out[k] * 90), front: walk.map((v, k) => v + out[k] * 60), turn: Math.abs(out[0]) > Math.abs(out[1]) ? out[0] > 0 ? 0 : 2 : out[1] > 0 ? 1 : 3, walk};
}
const loopOf = (i, j) => C.blockLoop(i, j).map(p => p.map(v => v * 100));
export function postsAround(from, least, most) {
  const all = [];
  for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) for (let s = 0, loop = loopOf(i, j); s < 4; ++s) { const p = post(loop, s, 0.26), d = far(p.walk, from); if (d >= least && d <= most) all.push(p); }
  return all;
}
export const nearestOf = (posts, from) => posts.reduce((best, p, k) => best < 0 || far(p.at, from) < far(posts[best].at, from) ? k : best, -1);

/** On a floor from lowest to highest of a house that is neither too near nor too far; house -1 = there is none. */
export function placeIn(houses, from, least, most, lowest, highest, dice, not = []) {
  const good = [];
  houses.forEach((h, k) => { const d = far([h.x, h.y], from); if (d >= least && d <= most && h.floors > lowest && !not.includes(k)) good.push(k); });
  if (!good.length) return {house: -1, level: 0, at: [0, 0]};
  dice = nextSeed(dice);
  const first = roll(dice, good.length);
  for (let n = 0; n < good.length; ++n) {
    const k = good[(first + n) % good.length], h = houses[k];
    dice = nextSeed(dice);
    const level = lowest + roll(dice, Math.min(highest, h.floors - 1) - lowest + 1), spots = spotsOf(h, furniture(h, level), level);
    if (spots.length) return {house: k, level, at: spots[dice % spots.length]};
  }
  return {house: -1, level: 0, at: [0, 0]};
}
/** Seconds somebody needs who runs along the streets and up and down the stairs. */
export const travel = (a, b) => (Math.abs(a.at[0] - b.at[0]) + Math.abs(a.at[1] - b.at[1])) / 560 + 5 * (a.house >= 0 && a.house === b.house ? Math.abs(a.level - b.level) : a.level + b.level);
const street = at => ({house: -1, level: 0, at});

export function parcelFor(houses, from, done, dice) {
  const high = Math.min(12, 3 + 2 * done), p = placeIn(houses, from, 5000, 13000, Math.min(8, 1 + done), high, dice);
  return p.house >= 0 ? p : placeIn(houses, from, 0, 1e9, 1, high, dice);
}
export const parcelSeconds = (from, to) => 12 + 1.1 * travel(street(from), to);

/** Something to be seen behind the player: the tallest tower, the hospital, the police station or the gate, whatever is not here already. */
export function sightFor(houses, gate, from, pick) {
  const sights = [{name: 'THE GATE OF THE VAULT MAZE', at: gate, reach: 7000, half: 900}], half = h => 0.5 * Math.min(h.sx, h.sy);
  let tall = 0;
  houses.forEach((h, k) => {
    if (h.floors > houses[tall].floors) tall = k;
    if (kindOf(h) === HOSPITAL) sights.push({name: 'THE CITY HOSPITAL', at: [h.x, h.y], reach: 6000, half: half(h)});
    if (kindOf(h) === STATION) sights.push({name: 'THE POLICE STATION', at: [h.x, h.y], reach: 6000, half: half(h)});
  });
  if (houses.length) sights.push({name: 'THE TALLEST TOWER', at: [houses[tall].x, houses[tall].y], reach: 7000, half: half(houses[tall])});
  const good = sights.filter(s => far(s.at, from) > 5000);
  return good.length ? good[pick % good.length] : sights[0];
}
/** Is it in a picture that is taken from in front of the player? look: where the camera looks. */
export function inPicture(player, look, s) {
  const d = far(s.at, player), off = Math.atan2(s.at[1] - player[1], s.at[0] - player[0]) - look;
  return d <= s.reach && d >= s.half && Math.abs(Math.atan2(Math.sin(off), Math.cos(off))) < 0.35 + Math.asin(Math.min(1, s.half / d));
}

export function signalFor(houses, from, done, dice) {
  const p = placeIn(houses, from, 2500, 8500, 0, Math.min(8, 2 + done), dice);
  return p.house >= 0 ? p : placeIn(houses, from, 0, 1e9, 0, 2, dice);
}
/** How loud the transmitter is, 0 to 1. The ceilings swallow more than the streets do. */
export const strength = (dx, dy, dz) => Math.max(0, 1 - Math.sqrt(dx * dx + dy * dy + 9 * dz * dz) / 7500);
export const barsOf = loud => Math.min(ERRAND.bars, Math.ceil(loud * ERRAND.bars));
export const beepGap = loud => 1.6 - 1.42 * loud;

const SUSPECTS = 6, WITNESSES = 3;
/** Who stands round the block: looks [top, hat, extra], machine: the only one all three clues are true for, places, clues and women. */
export function partyFor(dice) {
  const next = sides => { dice = nextSeed(dice); return roll(dice, sides); }, [tops, hats, extras] = ERRAND.clues.map(c => c.length);
  const t = [next(tops), next(hats), next(extras)], top = (t[0] + 1 + next(tops - 1)) % tops, hat = (t[1] + 1 + next(hats - 1)) % hats, extra = 1 - t[2];
  const all = [t, [t[0], t[1], extra], [t[0], hat, t[2]], [top, t[1], t[2]], [top, hat, t[2]], [top, hat, extra]], order = [0, 1, 2, 3, 4, 5];
  for (let k = SUSPECTS - 1; k > 0; --k) { const n = next(k + 1); [order[k], order[n]] = [order[n], order[k]]; }
  const places = [...order.map((_, k) => k + Math.floor((k + 2) / 2)), 0, 3, 6], first = next(WITNESSES), clues = [0, 1, 2].map(k => (first + k) % WITNESSES);
  return {looks: order.map(k => all[k]), machine: order.indexOf(0), places, clues, women: places.map(() => next(2) === 1)};
}
export function partyPlaces(i, j) {
  const loop = loopOf(i, j);
  return [0.26, 0.58, 1.26, 1.58, 2.08, 2.42, 2.88, 3.26, 3.58].map(t => { const s = Math.floor(t); return post(loop, s, t - s); });
}

export function bombsFor(houses, from, done, dice) {
  const out = [];
  let here = from;
  for (let k = 0; k < 4; ++k) {
    dice = nextSeed(dice);
    let p = street(here);
    if (k % 2 === 0) { const posts = postsAround(here, 3000, 7000); if (posts.length) p = street(posts[roll(dice, posts.length)].front); }
    else { const q = placeIn(houses, here, 1000, 6500, 1, Math.min(6, 2 + done), dice); if (q.house >= 0) p = q; }
    out.push(p);
    here = p.at;
  }
  return out;
}
export const bombSeconds = (from, to, number) => 10 - number + (1.4 - 0.05 * number) * travel(from, to) + ERRAND.still;

export function pagesFor(houses, from, dice) {
  const out = [];
  for (let k = 0; k < 3; ++k) {
    dice = nextSeed(dice);
    const p = placeIn(houses, from, 0, 11000, 1, 2 + k, dice, out.map(q => q.house));
    if (p.house < 0) break;
    out.push(p);
  }
  return out;
}

// ---- while somebody plays ----------------------------------------------------------------------------

const QUARTER = Math.PI / 2, SAYS = 6;

export class Errands {
  constructor(game) {
    Object.assign(this, {game, board: new Board().shuffle(Math.floor(Math.random() * 2 ** 32)), post: null, giver: null, cast: [], leaving: [], task: null, song: 0, words: null});
    this.plans = game.indoors.houses.map(h => h.plan);
  }
  get asked() { return this.board.now === 'asked'; }
  get active() { return this.board.now === 'active'; }
  get posted() { return this.board.now === 'posted'; }
  /** Then there is no robbery. */
  get busy() { return this.asked || this.active; }
  get job() { return ERRAND.jobs[this.board.which]; }
  get here() { const p = this.game.player; return [p.x * 100, p.y * 100]; }

  /** Not hunted, nothing else going on, and the way of driving is known. In explorer mode too: nobody shoots there. */
  free() {
    const g = this.game, p = g.player;
    return !g.empty && !g.tale && !p.dead && g.respawn <= 0 && p.x < -40 && !g.traffic.level && g.lesson >= 6 && !g.learn.on && ['goToMaze', 'complete'].includes(g.state) && g.heist.quest.now === 'quiet' && !g.heist.quest.between;
  }

  // ---- people ------------------------------------------------------------------------------------

  /** Somebody who belongs to a job: stands at a place until it is over. */
  hire(kind, x, y, turn, look, more = {}) {
    const o = clothe(new Person(x, y), look), yaw = turn * QUARTER;
    if (more.woman !== undefined) o.woman = more.woman;
    Object.assign(o, {folk: true, errand: kind, state: 'post', talk: 0, phone: false, yaw, post: yaw, at: [x, y], z: C.KERB, home: C.KERB, ...more});
    this.game.traffic.people.push(o);
    this.cast.push(o);
    return o;
  }
  /** Everybody goes their way; nobody disappears before the eyes of the player. */
  dismiss() {
    for (const o of this.cast) { o.errand = 'gone'; if (o.home > 1.7) continue; o.folk = false; if (!o.down && o.state !== 'flee') this.game.traffic.settle(o); }
    this.leaving.push(...this.cast);
    this.cast = [];
    this.giver = null;
  }
  tidy() {
    if (!this.leaving.length) return;
    const g = this.game, p = g.player, gone = this.leaving.filter(o => !g.traffic.people.includes(o) || Math.hypot(o.x - p.x, o.y - p.y) > 45 || Math.abs(o.z - p.z) > 5);
    if (!gone.length) return;
    g.traffic.people = g.traffic.people.filter(o => !gone.includes(o));
    this.leaving = this.leaving.filter(o => !gone.includes(o));
  }
  /** What somebody of a job does: stands there, looks at the player who talks, and comes back after a fright. */
  live(o, dt) {
    const g = this.game, t = g.traffic, p = g.player, face = yaw => { o.yaw += Math.atan2(Math.sin(yaw - o.yaw), Math.cos(yaw - o.yaw)) * Math.min(1, 6 * dt); };
    if (o.state === 'flee') {
      if ((o.clock += dt) > 8) { o.state = 'post'; return; }
      if (o.home > 1.7) return;
      const dx = o.x - o.fromX, dy = o.y - o.fromY, l = Math.hypot(dx, dy) || 1;
      t.step(o, o.x + dx / l * 5, o.y + dy / l * 5, dt, o.run, o.z);
    } else if (o.talk > 0) { o.talk -= dt; face(Math.atan2(p.y - o.y, p.x - o.x)); }
    else if (Math.hypot(o.at[0] - o.x, o.at[1] - o.y) > 0.5) t.step(o, ...o.at, dt, 1.6, o.home);
    else face((o.errand === 'giver' || o.errand === 'tale') && Math.abs(p.z - o.z) < 1.7 && Math.hypot(p.x - o.x, p.y - o.y) < 14 ? Math.atan2(p.y - o.y, p.x - o.x) : o.post);
  }
  /** What the use key says next to somebody; empty = as always. */
  prompt(o) { return o.tale ? this.game.tale.prompt(o) : this.isGiver(o) && this.posted ? 'Ask: ' + this.job.name : o.errand === 'witness' && !o.told ? 'Ask: who was it?' : o.errand === 'suspect' && !o.cleared ? 'Accuse: you are the machine!' : ''; }
  isGiver(o) { return o === this.giver || (this.post && this.board.which === SCORE && !!o.busker && Math.hypot(o.x - this.post.at[0] / 100, o.y - this.post.at[1] / 100) < 6); }
  /** The use key next to somebody; true when it belongs to a job. */
  talk(o) {
    const g = this.game, folk = g.folk, job = this.job, part = this.task;
    if (o.tale) return g.tale.talk(o);
    if (this.isGiver(o) && this.posted && this.free()) {
      this.board.ask();
      o.talk = SAYS;
      folk.speak(o, job.voice + 'Ask', FOLK.roles[job.role].title, job.ask, true);
      return true;
    }
    if (o.errand === 'witness') {
      const which = o.knows, clue = this.clue(which);
      part.known[which] = clue.short;
      o.told = true;
      o.talk = 3;
      folk.speak(o, ['E_Top', 'E_Hat', 'E_Extra'][which] + (part.party.looks[part.party.machine][which] + 1), 'WITNESS', clue.text, true);
      g.tell('token');
      return true;
    }
    if (o.errand !== 'suspect') return o.errand === 'taker' || o.errand === 'giver';
    if (o.machine) { this.unmask(o); return true; }
    if (o.cleared) return false;
    o.cleared = true;
    o.talk = 3;
    folk.speak(o, 'E_Wrong' + (o.woman ? 'W' : 'M'), 'PASSER-BY', ERRAND.wrong[+o.woman], true);
    this.board.left = Math.max(1, this.board.left - ERRAND.penalty);
    g.say(`WRONG: ${ERRAND.penalty} SECONDS LOST`, 2, 'bad');
    return true;
  }
  clue(which) { const {party} = this.task; return ERRAND.clues[which][party.looks[party.machine][which]]; }
  /** Somebody who is not here speaks: over the radio, in the ear of the player. */
  phone(name, who, text) { const c = this.game.cam || this.game.player; this.game.tell('voice', {name, who, text, first: true, x: c.x, y: c.y, z: c.z}); }

  // ---- begin and end -----------------------------------------------------------------------------

  /** Somebody comes who needs help. */
  begin() {
    const g = this.game, b = this.board, role = FOLK.roles[this.job.role];
    if (b.which === SCORE) {
      const places = g.folk.places.map(a => ({at: [a.x * 100, a.y * 100], turn: a.turn}));
      this.post = places[nearestOf(places, this.here)];
      if (far(this.post.at, this.here) > LEFT - 500) { this.post = null; b.leave(); b.left = 1; return; } // no musician near: another job
    } else {
      const posts = postsAround(this.here, NEAREST, FARTHEST);
      if (!posts.length) { b.leave(); return; }
      this.post = posts[b.roll(posts.length)];
      this.giver = this.hire('giver', this.post.at[0] / 100, this.post.at[1] / 100, this.post.turn, role.look, {role: this.job.role, woman: this.job.woman});
    }
    if (!this.told) { this.told = true; g.say('SOMEBODY NEEDS HELP: FOLLOW THE GREEN MARK', 3.5, 'good'); }
    g.tell('errand', {x: this.post.at[0] / 100, y: this.post.at[1] / 100, kind: b.which});
  }
  answer(yes) {
    if (!this.asked) return;
    if (!yes) { this.board.answer(false); return; }
    this.board.answer(true, 1);
    this.board.left = this.start();
    this.game.say(this.job.name, 2.5, 'good');
  }
  /** The player said yes; returns the seconds for it. */
  start() {
    const g = this.game, b = this.board, done = b.done[b.which], here = this.here, thing = (kind, p) => ({kind, x: p.at[0] / 100, y: p.at[1] / 100, z: floorAt(p.level), level: p.level, house: p.house, place: p});
    const t = this.task = {things: [], known: ['', '', ''], still: 0};
    switch (b.which) {
      case PARCEL: {
        const p = parcelFor(this.plans, here, done, b.next()), z = floorAt(p.level);
        t.taker = this.hire('taker', p.at[0] / 100, p.at[1] / 100, b.roll(4), FOLK.roles[6].look, {role: 6, woman: false, z, home: z, level: p.level});
        return parcelSeconds(here, p);
      }
      case PHOTO: t.sight = sightFor(this.plans, [0, 0], here, b.next() >>> 12); return ERRAND.photo;
      case SIGNAL: t.things = [thing('beacon', signalFor(this.plans, here, done, b.next()))]; t.beep = 0.5; return ERRAND.signal;
      case DISGUISE: {
        const party = t.party = partyFor(b.next()), [i, j] = C.blockOf(this.post.at[0] / 100, this.post.at[1] / 100), places = partyPlaces(i, j), plain = {who: 0, cut: 0, top: null, legs: null, hair: null, cap: null, worn: []};
        party.places.forEach((at, k) => {
          const q = places[at], suspect = k < SUSPECTS, [top, hat, extra] = suspect ? party.looks[k].map((n, w) => ERRAND.clues[w][n]) : [];
          this.hire(suspect ? 'suspect' : 'witness', q.at[0] / 100, q.at[1] / 100, q.turn, suspect ? {...plain, top: top.color, worn: [[hat.shape, hat.color], [extra.shape, extra.color]]} : plain,
            {role: 0, woman: suspect ? party.women[k] : party.clues[k - SUSPECTS] !== 1, machine: suspect && k === party.machine, knows: suspect ? -1 : party.clues[k - SUSPECTS]});
        });
        // Who asked for help stands among them.
        const q = this.giver;
        if (q) for (const o of this.cast) if (o !== q && Math.hypot(o.x - q.x, o.y - q.y) < 1.5) { q.at = [q.at[0] + Math.cos(q.post + QUARTER) * 2.2, q.at[1] + Math.sin(q.post + QUARTER) * 2.2]; }
        return ERRAND.disguise;
      }
      case BOMBS: {
        t.bombs = bombsFor(this.plans, here, done, b.next()).map(p => thing('bomb', p));
        t.number = 0;
        t.things = [t.bombs[0]];
        return bombSeconds(street(here), t.bombs[0].place, 0);
      }
      default: t.things = pagesFor(this.plans, this.post.at, b.next()).map(p => thing('page', p)); t.pages = t.things.length; this.song = 1; return ERRAND.score;
    }
  }
  win() { this.finish(this.board.win()); }
  /** Down, arrested, in the vault or in another mode. */
  stop() { this.finish(this.board.leave()); }
  finish(event) {
    if (!event || event === 'refused') return;
    const g = this.game, p = g.player, job = this.job, who = FOLK.roles[job.role].title, giver = this.giver, near = giver && !giver.down && Math.hypot(giver.x - p.x, giver.y - p.y) < 10;
    const says = part => {
      const text = part === 'Ty' ? job.ty : job.no;
      this.words = {at: g.real + (this.wait || 0), say: () => { if (near) { giver.talk = 4; g.folk.speak(giver, job.voice + part, who, text, true); } else this.phone(job.voice + part, who, text); }};
      this.wait = 0;
    };
    if (event === 'won') {
      g.torch.refill(1);
      g.folk.earn(job.pay, true);
      g.say(`${job.name}: DONE   +$${job.pay}`, 3.5, 'good');
      g.count('errands');
      g.tell('errandWon', {kind: this.board.which, pay: job.pay});
      says('Ty');
      this.song = this.board.which === SCORE ? 4 : 0;
      if (this.song) { this.whole = true; this.songUntil = g.real + 25; }
    } else if (event === 'lost') {
      if (!p.dead && g.respawn <= 0) { g.say(`${job.name}: TOO LATE`, 3, 'bad'); g.tell('errandLost', {froze: job.name === 'CLOCK BOMBS'}); says('No'); }
      this.song = 0;
    }
    if (this.fight) { this.fight = false; g.heist.stop(); }
    this.task = this.post = null;
    this.dismiss();
  }

  // ---- one step ------------------------------------------------------------------------------------

  /** world: seconds of the world, slow in torch light; own: those of the player. */
  update(world, own) {
    const g = this.game, p = g.player, b = this.board;
    this.tidy();
    if (this.words && g.real >= this.words.at) { const w = this.words; this.words = null; w.say(); }
    if (this.song === 4 && !this.active && g.real > this.songUntil) this.song = 0;
    if (g.empty || p.dead || g.respawn > 0 || p.x > -14) { if (b.now !== 'quiet') this.stop(); return; }
    // While the question is on the screen the player listens.
    const event = b.update(world, this.asked ? !g.traffic.level && !g.heist.offered : this.free(), this.post ? far(this.post.at, this.here) : 0);
    if (event === 'posted') this.begin(); else this.finish(event);
    if (this.active) this[['parcel', 'photo', 'signal', 'disguise', 'bombs', 'score'][b.which]](world, own);
  }
  reaches(o, more = 0) { const p = this.game.player; return !p.car && Math.abs(p.z - o.z) < 1.7 && Math.hypot(p.x - o.x, p.y - o.y) < ERRAND.hand + more; }

  parcel() {
    const o = this.task.taker;
    if (o.down || !this.reaches(o)) return;
    o.talk = 4;
    this.game.folk.speak(o, 'E_Handed', 'OFFICE WORKER', ERRAND.handed, true);
    this.game.tell('paper');
    this.wait = 4.4; // one after the other
    this.win();
  }
  photo() {}
  /** A picture was taken; look: where the camera looks, high: on which floor the player is. */
  picture(look, level) {
    const t = this.task, g = this.game;
    if (!this.active || this.board.which !== PHOTO) return;
    if (!t.first) {
      if (!inPicture(this.here, look, t.sight)) { g.say(far(this.here, t.sight.at) > t.sight.reach ? `GO NEARER TO ${t.sight.name}` : `TURN UNTIL ${t.sight.name} IS BEHIND YOU`, 3.5, 'bad'); return; }
      t.first = true;
      g.say('ONE OF TWO. NOW ONE FROM HIGH UP', 3.5, 'good');
      g.tell('token');
    } else if (level >= ERRAND.high) this.win(); else g.say(`HIGHER: FLOOR ${ERRAND.high + 1} OR ABOVE, IN ANY HOUSE`, 3.5, 'bad');
  }
  signal(world) {
    const t = this.task, g = this.game, p = g.player, o = t.things[0];
    t.loud = strength((o.x - p.x) * 100, (o.y - p.y) * 100, (o.z - p.z) * 100);
    if ((t.beep -= world) <= 0) { t.beep = beepGap(t.loud); if (t.loud > 0) g.tell('beep', {x: o.x, y: o.y, loud: 0.15 + 0.85 * t.loud}); }
    if (this.reaches(o)) { g.tell('unlocked'); this.win(); }
  }
  disguise() { /* the player talks to people; see talk() */ }
  /** The right one: a machine steps out of the clothes. */
  unmask(o) {
    const g = this.game;
    this.cast = this.cast.filter(q => q !== o);
    g.traffic.people = g.traffic.people.filter(q => q !== o);
    this.phone('B_Found', 'MACHINE', ERRAND.found);
    this.task.found = true;
    if (g.explorer) { g.tell('sentHome', {x: o.x, y: o.y, size: 1}); this.wait = 2.6; this.win(); return; }
    this.fight = true;
    this.board.left = Math.max(this.board.left, ERRAND.unmask);
    g.heist.single(o.x, o.y, event => { this.fight = false; if (event === 'won') this.win(); });
    g.traffic.panicAround(o.x, o.y, 25);
    g.say('THE MACHINE IS FOUND - SWITCH IT OFF', 2.5, 'police');
  }
  bombs(world, own) {
    const t = this.task, g = this.game, p = g.player, o = t.things[0];
    t.still = this.reaches(o) && p.speed < 0.6 ? t.still + own : 0;
    if (t.still < ERRAND.still) return;
    t.still = 0;
    g.tell('unlocked');
    if (++t.number === t.bombs.length) { this.win(); return; }
    t.things = [t.bombs[t.number]];
    this.board.left = bombSeconds(o.place, t.things[0].place, t.number);
    g.torch.refill(0.35);
    g.say(`${t.number} OF ${t.bombs.length} STOPPED`, 2, 'good');
  }
  score() {
    const t = this.task, g = this.game, o = t.things.find(q => this.reaches(q));
    if (!o) return;
    t.things = t.things.filter(q => q !== o);
    this.song = 1 + t.pages - t.things.length;
    g.tell('paper');
    if (!t.things.length) { this.win(); return; }
    g.say(['', '', 'THE BASS JOINS IN', 'THE DRUMS JOIN IN'][this.song] || 'ONE MORE PAGE', 2.5, 'good');
  }

  // ---- what the screen shows -------------------------------------------------------------------------

  /** Marks in the world and on the map: {x, y, z, text}. */
  marks() {
    const t = this.task, g = this.game;
    if (this.posted || this.asked) return [{x: this.post.at[0] / 100, y: this.post.at[1] / 100, z: 2.5, text: 'JOB '}];
    if (!this.active) return [];
    const at = (o, text = '') => ({x: o.x, y: o.y, z: (o.z || 0) + 2.2, text: o.level ? `FLOOR ${o.level + 1} ` : text});
    switch (this.board.which) {
      case PARCEL: return [at(t.taker)];
      case PHOTO: return t.first ? [] : [{x: t.sight.at[0] / 100, y: t.sight.at[1] / 100, z: 8, text: 'PHOTO '}];
      case DISGUISE: return this.fight ? g.heist.crew.filter(m => !m.dead).map(m => at(m, 'MACHINE ')) : this.cast.filter(o => o.errand === 'witness' && !o.told).map(o => at(o, 'WITNESS '));
      case SIGNAL: return [];
      default: return t.things.map(o => at(o, 'BOMB '));
    }
  }
  /** The line of the panel. bars: how many of six, or -1. */
  status() {
    const t = this.task;
    switch (this.board.which) {
      case PARCEL: return {text: `Bring it to floor ${t.taker.level + 1}`, bars: -1};
      case PHOTO: return {text: t.first ? `A picture from floor ${ERRAND.high + 1} or higher` : `A picture with ${t.sight.name.toLowerCase()} behind you`, bars: -1};
      case SIGNAL: return {text: 'Follow the beeping', bars: barsOf(t.loud || 0)};
      case DISGUISE: return {text: t.found ? 'Switch it off' : t.known.some(Boolean) ? `Wanted: ${t.known.map(k => k || '?').join(', ')}` : 'Ask the three witnesses', bars: -1};
      case BOMBS: return {text: t.still > 0 ? 'Stand still...' : `Bomb ${t.number + 1} of ${t.bombs.length}: stand still beside it`, bars: -1};
      default: return {text: `Pages: ${t.pages - t.things.length} of ${t.pages}`, bars: -1};
    }
  }
  /** The bomb that can be heard, or null. */
  get ticking() { return this.active && this.board.which === BOMBS ? this.task.things[0] : null; }
  get things() { return this.task ? this.task.things : []; }
}
