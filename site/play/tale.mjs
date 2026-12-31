// The story campaign THE SEVENTH FLOOR: five acts, one for each difficulty, with five scenes each. Every act begins in the same room on
// the seventh floor of a house in another city and ends in a vault; after the last one everybody comes home. The rules above the class are a port of Source/TimeTorch/TTTaleLogic.h
// (Tests/Web compares them, lengths in centimetres as there); the words come from data.mjs.
import {FOLK, TALE, TALE_SAID, TALKS} from './data.mjs';
import * as C from './city.mjs';
import {HOSPITAL, Room, STATION, furniture, kindOf, spotsOf} from './houses.mjs';
import {floorAt, homeOf} from './indoors.mjs';
import {forVault} from './rules.mjs';
import {placeIn, travel} from './errands.mjs';
import {COFFEE, KIT} from './bag.mjs';
import {ownFace} from './faces.mjs';

export const ACTS = TALE.acts.length, SCENES = TALE.acts[0].scenes.length, LAST = ACTS * SCENES;
const NOWHERE = {house: -1, level: 0, at: [0, 0]};
const far = (a, b) => Math.hypot(a[0] - b[0], a[1] - b[1]);

export const sceneOf = (act, scene) => TALE.acts[act].scenes[scene];
const fights = what => what === 'beat' || what === 'hold';
/** Explorers look for something where the others fight. */
export const goalFor = (s, explorer) => explorer && fights(s.what) ? 'take' : s.what;
export const taskFor = (s, explorer) => explorer && s.plain ? s.plain : s.task;
export const levelOf = (act, scene) => act * SCENES + scene, levelOfAct = act => levelOf(act, SCENES - 1);
/** Indexes of ROBBERS. */
export const typeOf = letter => ({T: 0, S: 1, R: 2, K: 3, B: 4, N: 5, G: 6, H: 7, M: 8})[letter] ?? 0;
const {coat: COAT, elder: ELDER, roof: ROOF} = TALKS;
/** Who was let go in the fourth act opens a door in the last one: two of the machines are not there. */
export const crewOf = (act, scene, kept) => { const s = sceneOf(act, scene); return s.who === ELDER && kept & TALKS.kept.twelve ? s.crew.slice(0, -2) : s.crew; };
/** Who waits in this scene. At the end it depends: whoever asked Rosa to come along finds her on the roof. */
export const whoIn = (act, scene, kept) => { const {who} = sceneOf(act, scene); return who === TALKS.table && kept & TALKS.kept.asked ? ROOF : who; };
/** Who else comes to her at the end: the old guard, and the machine in the coat if it was free to go home. */
export const companyOf = kept => kept & TALKS.kept.twelve ? [ELDER, COAT] : [ELDER];
/** The crew of the vault in this act. In the last one the old guard is on the side of the player: others stand at the coin. */
export const vaultCrewOf = (act, crew) => act === ACTS - 1 ? crew.map(type => type === 4 ? 7 : type) : crew;
/** Before the truth is told nobody knows whose voice is on the tapes. */
export const knowsRosa = t => isPast(t, TALE.truth);
export const tapesTitle = t => TALE.titles[+knowsRosa(t)], tapeVoice = t => TALE.voices[+knowsRosa(t)];
/** The lines of the radio: [[speaker, text, recording]]. */
export function linesOf(act, scene, when, explorer = false, kept = 0) {
  const {said} = sceneOf(act, scene), ids = (explorer && said[when + 'Plain']) || said[when + (kept || '')] || said[when] || [];
  return ids.map(spoken);
}
export const spoken = id => [...TALE_SAID[id], id];

// ---- places ----------------------------------------------------------------------------------------

export function homeIn(houses, gate) {
  let best = -1, least = 1e12;
  houses.forEach((h, k) => {
    if (h.floors < TALE.seventh + 2 || [HOSPITAL, STATION].includes(kindOf(h))) return;
    const d = Math.abs(far([h.x, h.y], gate) - 17000) + 600 * (h.floors - TALE.seventh - 2);
    if (d < least) { least = d; best = k; }
  });
  return best;
}
export const spotsAt = (h, level) => spotsOf(h, furniture(h, level), level);
const on = (houses, house, level, which) => { const h = houses[house], spots = spotsAt(h, level); return {house, level, at: spots.length ? spots[which % spots.length] : [h.x, h.y]}; };
/** Where the player wakes up. */
export const roomIn = (houses, home) => on(houses, home, TALE.seventh, 0);
/** Another house near the first one, with a floor (or the roof) to go to. Later acts climb higher. */
export function otherIn(houses, home, act, scene, roof, not = []) {
  const dice = 7919 * (act + 1) + 104729 * (scene + 1), without = [...not, home], from = [houses[home].x, houses[home].y];
  if (!roof) {
    const p = placeIn(houses, from, 5000, 13000, 1 + Math.floor(act / 2), 3 + act, dice, without);
    return p.house >= 0 ? p : placeIn(houses, from, 0, 1e9, 1, 3 + act, dice, without);
  }
  let best = -1, least = 1e12;
  houses.forEach((h, k) => {
    if (without.includes(k) || h.floors < 3 || !spotsAt(h, h.floors).length) return;
    const d = Math.abs(far([h.x, h.y], from) - 9000) + 1500 * Math.abs(h.floors - (4 + Math.floor(act / 2)));
    if (d < least) { least = d; best = k; }
  });
  return best < 0 ? NOWHERE : on(houses, best, houses[best].floors, 0);
}
/** What the player has to go to: the things to take, or where the crew comes to. */
export function placesFor(houses, home, act, scene, explorer = false) {
  const s = sceneOf(act, scene), what = goalFor(s, explorer);
  if (home < 0 || s.what === 'vault' || s.what === 'leave') return [];
  const each = Array.from({length: s.count}, (_, k) => k);
  switch (s.at) {
    case 'room': return [on(houses, home, TALE.seventh, 1)];
    case 'house': return what === 'take' ? each.map(k => on(houses, home, Math.max(1, TALE.seventh - (s.count === 1 ? 2 : 0) - k * (act >= 3 ? 2 : 1)), 1 + k)) : [roomIn(houses, home)];
    case 'roof': return [on(houses, home, houses[home].floors, 0)];
    case 'town': { const out = []; for (const k of each) out.push(otherIn(houses, home, act, scene + k, false, out.map(p => p.house))); return out; }
    default: return [otherIn(houses, home, act, scene, s.at === 'otherRoof')];
  }
}
/** Where whoever the scene is about waits. Rosa lives below the room, the others are where the rest of the scene is. */
export function personIn(houses, home, act, scene, kept = 0) {
  const s = sceneOf(act, scene);
  if (home < 0 || s.who < 0) return NOWHERE;
  if (s.what === 'vault') return on(houses, home, whoIn(act, scene, kept) === ROOF ? houses[home].floors : TALE.sixth, 1);
  if (s.at === 'house') return on(houses, home, TALE.sixth, 1);
  if (s.at === 'otherRoof') { const p = otherIn(houses, home, act, scene, true); return on(houses, p.house, p.level, 1); }
  return otherIn(houses, home, act, scene, false);
}
const WAYS = [[1, 0], [-0.7, 0.7], [0, -1], [0.7, 0.7], [-1, 0], [0.7, -0.7], [0, 1], [-0.7, -0.7]]; // the first ones not side by side
/** Where the others stand at the end: a step away from her, wherever the floor is free. */
export function besideIn(houses, home, kept, k) {
  const her = personIn(houses, home, ACTS - 1, SCENES - 1, kept);
  if (her.house < 0) return NOWHERE;
  const floor = new Room(houses[home], her.level), at = WAYS.map(([x, y]) => [her.at[0] + x * 135, her.at[1] + y * 135]).filter(p => floor.free(p))[k];
  return at ? {house: home, level: her.level, at} : NOWHERE;
}
/** The time for a scene that has a clock: what somebody needs who runs, and less to spare in every act. */
export function secondsFor(act, scene, from, to, explorer = false) {
  const s = sceneOf(act, scene);
  if (s.seconds <= 0 || goalFor(s, explorer) !== s.what) return 0;
  if (s.what === 'hold') return s.seconds;
  let way = s.what === 'leave' ? travel(from, {house: -1, level: 0, at: from.at}) + 8 : 0, at = from;
  for (const p of to) { way += travel(at, p); at = p; }
  return 25 + (1.9 - 0.12 * act) * way;
}

// ---- stars -----------------------------------------------------------------------------------------

/** One more thing in every scene, for those who want it. Explorers do not fight: they are quick. In a vault that is the time for the rank S. */
export const extraOf = (act, scene, explorer = false) => sceneOf(act, scene)[explorer ? 'plainExtra' : 'extra'];
/** The time for 'quick': for the way, or for the crew. */
export function parFor(act, scene, from, to, explorer = false) {
  const s = sceneOf(act, scene), what = goalFor(s, explorer);
  if (what === 'beat') return 20 + 11 * s.crew.length;
  if (what === 'hold') return s.seconds + 1;
  let way = what === 'leave' ? travel(from, {house: -1, level: 0, at: from.at}) + 8 : 0, at = from;
  for (const p of to) { way += travel(at, p); at = p; }
  return Math.max(30, Math.floor(18 + 1.35 * way));
}
export const earned = (extra, run, par) => ({whole: run.hurt < TALE.mostHurt, quick: run.took <= par, quiet: !run.shots, steady: !run.falls})[extra];
export const textOf = (extra, par) => ({whole: 'LOSE LESS THAN A THIRD OF YOUR HEALTH', quick: `WITHIN ${par} SECONDS`, quiet: 'WITHOUT FIRING A SHOT', steady: 'WITHOUT GOING DOWN'})[extra];

// ---- Rosa's tapes ----------------------------------------------------------------------------------

export const TAPES = 2;
/** The one with this number (0 or 1) of an act: on one of the floors between, and on the roof or where Rosa is not at home. */
export function tapeIn(houses, home, act, k) {
  if (home < 0) return NOWHERE;
  const level = k === 0 ? 1 + (act * 2 + 1) % 4 : act % 2 ? TALE.sixth : houses[home].floors, not = [];
  const avoid = p => { if (p.house === home && p.level === level) not.push(p.at); };
  for (let scene = 0; scene < SCENES; ++scene) { for (const plain of [false, true]) placesFor(houses, home, act, scene, plain).forEach(avoid); for (const kept of [0, TALKS.kept.all]) avoid(personIn(houses, home, act, scene, kept)); }
  for (let which = 3; which < 12; ++which) { const p = on(houses, home, level, which); if (not.every(q => far(q, p.at) >= 150)) return p; }
  return on(houses, home, level, 3);
}

// ---- how a scene goes ------------------------------------------------------------------------------

export const together = act => 2 + Math.floor((act + 1) / 2), sendGap = act => 7 - 0.8 * act;
export class Run {
  constructor() { this.over = true; this.falls = this.shots = this.took = this.hurt = 0; }
  get scene() { return sceneOf(this.act, this.number); }
  get what() { return this.meets ? 'talk' : goalFor(this.scene, this.explorer); }
  /** Who comes next. A house that has to be held gets them again and again. */
  get nextType() { return this.crew ? typeOf(this.crew[this.sent % this.crew.length]) : 0; }
  begin(act, scene, explorer, seconds, kept) {
    Object.assign(this, {act, number: scene, explorer, crew: explorer ? '' : crewOf(act, scene, kept), got: 0, sent: 0, shots: 0, left: seconds, all: seconds, next: 1.5, took: 0, hurt: 0, half: false, heard: false, over: false});
    this.meets = this.scene.what === 'talk';
  }
  /** The task is done: now it is about the person, if somebody waits. The vault says this from outside. */
  reach() {
    if (this.scene.who < 0) return this.end('done');
    this.meets = true;
    this.left = 0;
    return 'meet';
  }
  /** The conversation has begun: no clock any more. Then it is finished. */
  hear() { this.heard = true; }
  hearEnd() { return this.meets && !this.over ? this.end('done') : ''; }
  /** One step. alive: the machines that stand; inside: the player is in the house of the scene. */
  update(dt, alive, inside) {
    if (this.over) return '';
    const what = this.what, seeks = this.meets && this.scene.what !== 'talk'; // the task is done, only the person is left
    this.next -= dt;
    if (!seeks) this.took += dt;
    if (what === 'hold') { if (inside) this.left -= dt; } else if (!this.heard && this.left > 0 && (this.left -= dt) <= 0) return this.end('failed');
    if ((what === 'take' && this.got >= this.scene.count) || (what === 'leave' && !inside) || (what === 'hold' && this.left <= 0) || (what === 'beat' && this.sent >= this.crew.length && alive <= 0)) return this.reach();
    if (!this.half && (what === 'take' && this.scene.count > 1 ? this.got * 2 >= this.scene.count : what === 'beat' ? this.sent * 2 > this.crew.length : what === 'hold' ? this.left < this.all * 0.5 : !seeks && this.took > 14)) {
      this.half = true;
      return 'half';
    }
    const more = what === 'hold' ? inside && this.left > 6 : (what === 'beat' || (inside && (what === 'take' || what === 'leave'))) && this.sent < this.crew.length;
    if (more && alive < together(this.act) && this.next <= 0) { ++this.sent; this.next = sendGap(this.act); return 'send'; }
    return '';
  }
  end(event) { this.over = true; return event; }
}
/** What is saved: the scene that comes next (0 to 24), a bit for every act that is done, and what is remembered. */
export const checkedTale = v => {
  const whole = (n, below) => Number.isInteger(n) && n >= 0 && n < below ? n : 0, t = v && typeof v === 'object' ? v : {};
  const scene = whole(t.scene, LAST), done = whole(t.done, 1 << ACTS);
  return {scene, done, kept: whole(t.kept, TALKS.kept.all + 1), seen: whole(t.seen, 1 << LAST) | seenBy(scene, done)};
};
/** The scenes that somebody has seen who has come as far as this: a bit for each. */
export function seenBy(scene, done) {
  let bits = 0;
  for (let n = 0; n < LAST; ++n) if (done >> Math.floor(n / SCENES) & 1 || (n <= scene && Math.floor(n / SCENES) === Math.floor(scene / SCENES))) bits |= 1 << n;
  return scene || done ? bits : 0;
}
export const isPast = (t, n) => !!(t.done >> Math.floor(n / SCENES) & 1) || (n % SCENES < SCENES - 1 && !!(t.seen >> n + 1 & 1));
/** The next act that has not been played, or the first one. */
export const nextAct = done => Math.max(0, TALE.acts.findIndex((a, k) => !(done >> k & 1)));

// ---- in the city -----------------------------------------------------------------------------------

const THINGS = ['torch', 'page', 'lantern', 'beacon', 'bomb', 'hand', 'card', 'cup', 'photo', 'clock'], cm = v => v / 100;
export const small = text => text[0] + text.slice(1).toLowerCase().replace(' rosa', ' Rosa'); // a name keeps its big letter
const NEAR_ROOF = 45, REACH = 1.3;
/** Seconds: how long the result of a vault stands there, and the longest that somebody may still be talking after it. */
const RESULT = 9, HEARS_OUT = 60;

export class Tale {
  constructor(game, {act = 0, scene = 0, kept = 0} = {}) {
    Object.assign(this, {game, act, scene, kept, run: new Run(), things: [], person: null, company: [], wait: 0, late: 0, homeward: false, ending: false, fell: false, finished: false, back: null, par: 0, health: 0, heard: 0, tapes: []});
    this.houses = game.indoors.houses;
    this.plans = this.houses.map(h => h.plan);
    this.home = homeIn(this.plans, [0, 0]);
  }
  /** After everything else is there. */
  start() {
    const p = this.game.player;
    // The first three scenes begin in the room, the others in front of the house.
    if (this.scene < 3) this.back = this.spot(roomIn(this.plans, this.home));
    else { const [x, y] = this.game.indoors.door(this.houses[this.home], 0, 0); this.back = {x, y, z: C.groundAt(x, y)}; }
    Object.assign(p, this.back, {foot: this.back.z});
    const found = this.game.records.of('tapes');
    for (let k = 0; k < TAPES; ++k) { const n = this.act * TAPES + k, at = tapeIn(this.plans, this.home, this.act, k); if (!(found >> n & 1)) this.tapes.push({kind: 'tape', n, level: at.level, ...this.spot(at)}); }
    this.begin(this.scene, true);
  }
  /** Nothing else lies where something of the story is. */
  holds(x, y, z) { return this.shown.some(t => Math.abs(t.z - z) < 1 && Math.hypot(t.x - x, t.y - y) < 1.2); }
  /** Everything that lies there for the player. */
  get shown() { return this.tapes.length ? [...this.things, ...this.tapes] : this.things; }
  spot(place) { return {x: cm(place.at[0]), y: cm(place.at[1]), z: floorAt(place.level)}; }
  get now() { return TALE.acts[this.act]; }
  get it() { return sceneOf(this.act, this.scene); }
  /** This scene is played in the maze, by the rules of every vault. */
  get vault() { return this.it.what === 'vault' && !this.homeward; }
  get who() { return whoIn(this.act, this.scene, this.kept); }
  /** The torch has not been found yet. */
  get dark() { return !this.act && !this.scene && !this.run.got; }
  get crew() { return this.game.heist.crew; }
  /** Nobody lives on the seventh floor, and nobody walks about where a scene is played. */
  empty(h, level) { return h === this.houses[this.home] && (level === TALE.seventh || (this.it.who >= 0 && level === TALE.sixth) || (this.who === ROOF && level === h.plan.floors)) || h === this.house && this.places.some(p => p.level === level); }
  /** The house it is about; null in the vault. */
  get house() {
    const at = this.places[0] || (this.it.what === 'leave' ? {house: this.home} : null), p = this.game.player;
    if (!at) return null;
    if (this.it.at !== 'town') return this.houses[at.house];
    const here = this.game.indoors.at(p.x, p.y); // several houses: the one where the player is
    return this.places.some(q => this.houses[q.house] === here) ? here : this.houses[at.house];
  }

  begin(scene, first = false) {
    const g = this.game, p = g.player;
    this.scene = scene;
    this.places = placesFor(this.plans, this.home, this.act, scene, g.explorer);
    if (!first) this.back = {x: p.x, y: p.y, z: p.z};
    this.run.falls = 0;
    this.set();
    g.tell('scene', {act: this.act, scene, first, title: this.it.title, task: this.vault ? this.it.task : taskFor(this.it, g.explorer), star: textOf(this.extra, this.par)});
    this.say('start', first && !scene ? this.now.recap : []);
  }
  /** After the last vault: once more the room where everything began, and from there to her. */
  goHome() {
    const g = this.game;
    this.homeward = this.fell = true;
    this.back = this.spot(roomIn(this.plans, this.home));
    g.wake = [this.back.x, this.back.y];
    g.comeBack();
    this.health = g.player.health;
    this.invite();
    g.tell('scene', {act: this.act, scene: this.scene, first: true, homeward: true, title: 'SEVEN PAST SEVEN', task: TALKS.cast[this.who].prompt.toUpperCase(), star: ''});
  }
  /** What everybody in every vault says, but not here: the player knows better by then, and the guard of a scene is not the one of a vault. */
  unsaid(moment) { return TALE.unsaid[this.act].includes(moment) || (!this.vault && moment.startsWith('guard')); }
  /** Everything as at the beginning of the scene. */
  set() {
    const g = this.game, s = this.it, from = roomIn(this.plans, this.home);
    this.run.begin(this.act, this.scene, g.explorer, secondsFor(this.act, this.scene, from, this.places, g.explorer), this.kept);
    this.par = this.vault ? Math.floor(g.par) : parFor(this.act, this.scene, from, this.places, g.explorer);
    this.health = g.player.health;
    this.fell = false;
    g.heist.crew = [];
    g.heist.fire = true;
    this.things = this.run.what === 'take' ? this.places.map(at => ({kind: THINGS[g.explorer ? s.plainThing : s.thing], level: at.level, ...this.spot(at)})) : [];
    for (const t of g.things) if (t.indoors && this.holds(t.x, t.y, t.z)) t.gone = true;
    this.leave();
    if (s.what === 'talk') this.invite();
  }
  get extra() { return extraOf(this.act, this.scene, this.game.explorer); }
  /** False as soon as the star of this scene cannot be had any more. */
  get hasStar() { return earned(this.extra, this.run, this.par); }
  say(when, before = []) { const lines = [...before.map(spoken), ...linesOf(this.act, this.scene, when, this.game.explorer, this.kept)]; if (lines.length) this.game.tell('radio', {lines, interrupt: when === 'start', wait: when === 'start' ? 0.8 : 0}); }

  // ---- people ------------------------------------------------------------------------------------

  /** Whoever the scene is about comes to their place; at the end she is not alone. */
  invite() {
    this.person = this.bring(this.who, personIn(this.plans, this.home, this.act, this.scene, this.kept));
    if (this.homeward) this.company = companyOf(this.kept).map((who, k) => [who, besideIn(this.plans, this.home, this.kept, k)]).filter(([, at]) => at.house >= 0).map(([who, at]) => this.bring(who, at));
  }
  bring(who, at) {
    const g = this.game, cast = TALKS.cast[who], q = this.spot(at), o = g.errands.hire('tale', q.x, q.y, 0, cast.look, {level: at.level, house: this.houses[at.house], z: q.z, home: q.z, tale: true});
    g.errands.cast.pop(); // not one of a side job
    [o.faceSeed, o.age] = cast.face;
    if (who === ELDER) { // somebody the player knows well
      o.woman = !g.man;
      o.face = {...ownFace(g.outfit?.face || 0, o.woman), age: o.age};
      o.skin = g.outfit?.skin || o.skin;
    }
    return o;
  }
  leave() {
    if (!this.person) return;
    for (const o of [this.person, ...this.company]) { o.errand = 'gone'; this.game.errands.leaving.push(o); }
    this.person = null;
    this.company = [];
  }
  prompt(o) { return o === this.person && this.run.what === 'talk' && !this.run.over ? TALKS.cast[this.who].prompt : ''; }
  talk(o) {
    if (!this.prompt(o)) return false;
    const g = this.game, cast = TALKS.cast[this.who];
    this.run.hear();
    g.talks.begin(o, cast.who, cast.all, kept => {
      this.kept = this.kept & ~this.asks(cast) | kept;
      if (cast.gift) g.bag.take(g.explorer ? COFFEE : KIT);
      this.come(this.run.hearEnd());
    });
    return true;
  }
  /** Everything that this conversation can leave behind: who plays an act again decides again. */
  asks(cast) { return cast.all.reduce((bits, [, , to]) => to.reduce((b, a) => b | a[2], bits), 0); }

  // ---- machines ----------------------------------------------------------------------------------

  /** In the house of the scene; for a roof also in the street in front of it, so that they can be seen up there. */
  get there() {
    const p = this.game.player, h = this.house;
    if (!h) return false;
    return this.game.indoors.at(p.x, p.y) === h || (this.run.what === 'beat' && this.it.at === 'otherRoof' && Math.hypot(h.x - p.x, h.y - p.y) < NEAR_ROOF);
  }
  /** They come through time: on the roof of the scene, or some floors below the player, and from there on foot. */
  send(type) {
    const g = this.game, p = g.player, h = this.house, plan = h.plan, inside = g.indoors.at(p.x, p.y) === h, mine = inside ? g.indoors.level(h, p.z) : 0, roof = this.it.at === 'otherRoof';
    const waiting = this.act === 3 && !this.scene; // these are in the house already
    const level = roof ? plan.floors : waiting ? Math.max(1, mine - 1 - this.run.sent % 3) : Math.max(0, mine - 3);
    const taken = q => this.crew.some(m => !m.dead && Math.hypot(m.x - q[0], m.y - q[1]) < 1.2 && Math.abs(m.z - floorAt(level)) < 1.7);
    const spots = spotsAt(plan, level).map(q => q.map(cm)).filter(q => !taken(q)).sort((a, b) => Math.hypot(b[0] - p.x, b[1] - p.y) - Math.hypot(a[0] - p.x, a[1] - p.y));
    const [x, y] = spots[level === mine ? 0 : Math.floor(Math.random() * Math.min(3, spots.length))] || g.indoors.door(h, p.x, p.y);
    const m = g.heist.makeMachine(x, y, this.run.sent, type, forVault(g.vault, levelOf(this.act, this.scene)));
    if (levelOf(this.act, this.scene) === TALE.rewinds.scene && this.run.sent === 1) Object.assign(m, {had: 0, past: []});
    Object.assign(m, {street: true, tale: true, stand: [x, y], z: floorAt(level), hunting: true, nextShot: g.time + 1.5, yaw: Math.atan2(p.y - y, p.x - x)});
    this.crew.push(m);
    g.tell('sentHome', {x, y, z: m.z, size: 1});
    if (this.run.sent === 1) g.tell('alert', {x, y});
  }
  /** The guard of the last roof knows the torch as well: twice time goes back for it, but not all the way. */
  rewindGuard(m) {
    const g = this.game, r = TALE.rewinds;
    if (!m.past.length || g.time - m.past.at(-1).t > 0.2) m.past.push({t: g.time, x: m.x, y: m.y, z: m.z});
    while (m.past.length > 1 && g.time - m.past[1].t >= r.back) m.past.shift();
    if (m.had >= r.at.length || m.health <= 0 || m.health >= m.maxHealth * r.at[m.had]) return;
    g.tell('sentHome', {x: m.x, y: m.y, z: m.z, size: m.size});
    const {x, y, z} = m.past[0];
    Object.assign(m, {x, y, z, health: m.health + m.maxHealth * r.gives, past: [], nextShot: g.time + 1.2});
    g.tell('sentHome', {x, y, z, size: m.size});
    g.tell('rewound', {x, y, z});
    g.tell('radio', {lines: [spoken(r.said[m.had++])], interrupt: true, wait: 0});
    g.say(`TIME GOES BACK FOR IT - ${r.at.length - m.had || 'NOT ONE'} MORE`, 2.6);
  }
  /** It does not fall before both times are used up. */
  bears(m, damage) { return m.had < TALE.rewinds.at.length ? Math.min(damage, Math.max(0, m.health - 1)) : damage; }
  /** A machine that sees nobody: up or down to the player, floor by floor. */
  hunt(m, dt) {
    const g = this.game, p = g.player, h = g.indoors.at(p.x, p.y);
    if (p.dead || g.respawn > 0) return;
    if (h && g.time > (m.seekAt || 0)) { m.seekAt = g.time + 8; if (g.prowl.start(m, h, {z: p.z})) return; }
    g.prowl.go(m, p.x, p.y, p.z, dt, Math.min(4.5, m.spec.speed * m.skill.speed), true);
  }
  /** Shots at the machines of a scene are nobody's business. */
  excuses(x, y) { const h = this.house, p = this.game.player; return this.crew.some(m => Math.hypot(m.x - p.x, m.y - p.y) < 70) || (!!h && fights(this.it.what) && Math.hypot(h.x - x, h.y - y) < 60); }

  // ---- one step ----------------------------------------------------------------------------------

  update(dt, own) {
    const g = this.game, p = g.player;
    if (this.finished || g.respawn > 0 || p.dead) return;
    if (this.wait > 0) {
      if (g.talks.on || (this.wait -= own) > 0) return;
      // After a vault and at the very end the words come first: the page about the act would cut them off.
      if (this.scene + 1 === SCENES && g.talking && (this.late += own) < HEARS_OUT) { this.wait = 0.001; return; }
      this.late = 0;
      if (this.vault && this.run.meets) this.goHome();
      else if (this.scene + 1 < SCENES) this.begin(this.scene + 1);
      else { this.finished = true; g.tell('act', {act: this.act}); }
      return;
    }
    this.run.hurt += Math.max(0, this.health - p.health) / p.maxHealth;
    this.health = p.health;
    if (this.vault) {
      this.run.falls = Math.max(this.run.falls, g.rewinds);
      this.run.took = g.runSeconds;
      if (g.state === 'complete' && !this.run.over) this.come(this.run.reach());
      return;
    }
    if (!p.car) for (const t of this.things) if (Math.hypot(t.x - p.x, t.y - p.y) < REACH && Math.abs(t.z - p.z) < 1.7) {
      t.gone = true;
      ++this.run.got;
      g.tell(t.kind === 'bomb' || t.kind === 'beacon' ? 'unlocked' : 'token');
      if (this.run.got < this.it.count) g.say(`${this.run.got} OF ${this.it.count}`, 1.6);
    }
    this.things = this.things.filter(t => !t.gone);
    this.listen();
    for (const m of this.crew) if (m.past && !m.dead) this.rewindGuard(m);
    // Whoever has come as far as the other house begins there again.
    const h = this.house;
    if (h && this.places[0] && this.places[0].house !== this.home && g.indoors.at(p.x, p.y) === h) { const [x, y] = g.indoors.door(h, p.x, p.y); this.back = {x, y, z: C.groundAt(x, y)}; }
    const event = this.run.update(own, g.heist.standing, this.it.what === 'leave' ? g.indoors.at(p.x, p.y) === this.houses[this.home] : this.there);
    if (event === 'send') this.send(typeOf(this.run.crew[(this.run.sent - 1) % this.run.crew.length])); else this.come(event);
  }
  /** Rosa's tapes: whoever comes close hears that something is running there. */
  listen() {
    const g = this.game, p = g.player;
    if (p.car) return;
    for (const t of this.tapes) {
      const d = Math.hypot(t.x - p.x, t.y - p.y);
      if (Math.abs(t.z - p.z) > 1.7 || d > TALE.tapeHeard) continue;
      if (!(this.heard >> t.n & 1)) { this.heard |= 1 << t.n; g.say('A TAPE IS RUNNING SOMEWHERE ON THIS FLOOR', 3); g.tell('tapeNear', {x: t.x, y: t.y}); }
      if (d > REACH) continue;
      this.tapes = this.tapes.filter(q => q !== t);
      const [title, [id]] = TALE.tapes[t.n];
      g.tell('token');
      g.tell('tape', {n: t.n, title});
      g.tell('radio', {lines: [spoken(id)], interrupt: false, wait: 0.3});
      g.count('tapes', 1 << t.n);
      return;
    }
  }
  come(event) {
    const g = this.game;
    if (event === 'half') this.say('half');
    if (event === 'meet') {
      this.say('meet');
      if (this.vault) { this.reward(); this.wait = RESULT; return; }
      this.invite();
      g.say(TALKS.cast[this.who].prompt.toUpperCase(), 3);
      g.tell('token');
    }
    if (event === 'failed') this.again('TOO LATE - TIME REWINDS');
    if (event !== 'done') return;
    if (this.homeward) {
      // The picture is black, and somebody tells how it was. With the second line the clock goes on.
      const lines = linesOf(this.act, this.scene, 'end', g.explorer, this.kept);
      this.ending = true;
      this.wait = 6;
      g.tell('ending', {from: TALE.end.clock[0], to: TALE.end.clock[this.kept & TALKS.kept.hour ? 2 : 1], with: lines[TALE.end.turns][2]});
      this.say('end');
      g.tell('sceneDone', {act: this.act, scene: this.scene, kept: this.kept});
      return;
    }
    for (const m of this.crew) if (!m.dead) g.tell('sentHome', {x: m.x, y: m.y, size: m.size});
    g.heist.crew = this.crew.filter(m => m.dead);
    this.things = [];
    this.leave();
    this.say('end');
    this.wait = this.vault ? RESULT : TALE.pause;
    this.reward();
    g.tell('sceneDone', {act: this.act, scene: this.scene, kept: this.kept});
  }
  /** The star of the scene, and with the vault the act is won. */
  reward() {
    const g = this.game, star = this.hasStar;
    if (star) g.count('stars', 1 << levelOf(this.act, this.scene));
    if (this.vault) { g.folk.earn(this.now.prize); g.count('acts', 1 << this.act); g.tell('actDone', {act: this.act}); } else g.say(star ? 'DONE  -  STAR EARNED' : 'DONE', star ? 2.4 : 1.6, 'good');
  }
  /** The player went down, or the time is over: the scene begins once more. False: this belongs to the rules of the vault. */
  again(text = 'TIME REWINDS') {
    const g = this.game;
    if (g.respawn > 0) return false;
    ++this.run.falls;
    if (this.vault) return false;
    this.fell = true;
    g.torch.refill(1);
    g.respawn = 2.2;
    g.wake = [this.back.x, this.back.y];
    g.say(text, 2.2);
    g.tell('rewind');
    return true;
  }
  /** Back at the beginning of the scene. */
  returned() {
    if (!this.fell) return;
    Object.assign(this.game.player, this.back, {foot: this.back.z});
    if (this.homeward) this.fell = false; else this.set();
  }

  // ---- what the screen shows ---------------------------------------------------------------------

  get title() { return `${TALE.name}  -  ${this.act + 1}.${this.scene + 1}  ${this.it.title}`; }
  /** Empty in the vault: there it is as always. */
  objective() {
    const r = this.run, s = this.it, clock = r.left > 0 && !r.heard ? ` - ${Math.ceil(r.left)} s` : '', task = small(taskFor(s, this.game.explorer));
    if (this.wait > 0) return this.vault ? '' : '...';
    if (this.vault) return '';
    switch (r.what) {
      case 'take': return `${task}${s.count > 1 ? ` (${r.got} of ${s.count})` : ''}${clock}`;
      case 'beat': return `${task} (${r.crew.length - r.sent + this.game.heist.standing} left)`;
      case 'hold': return this.there ? `${task}${clock}` : 'Get back into the building';
      case 'talk': return `${TALKS.cast[this.who].prompt}${clock}`;
      default: return `${task}${clock}`;
    }
  }
  /** Where to go: {x, y, z, text}. */
  marks() {
    const g = this.game, r = this.run, p = g.player;
    if (this.wait > 0 || this.vault) return [];
    const at = (o, text = '') => ({x: o.x, y: o.y, z: o.z + 1.6, text: Math.abs(o.z - p.z) > 1.7 ? `FLOOR ${Math.max(1, Math.round((o.z - floorAt(0)) / (floorAt(1) - floorAt(0))) + 1)} ` : text});
    switch (r.what) {
      case 'take': return this.things.map(t => at(t));
      case 'talk': return this.person ? [at(this.person)] : [];
      case 'leave': { const [x, y] = g.indoors.door(this.houses[this.home], p.x, p.y); return [{x, y, z: C.groundAt(x, y) + 2, text: 'WAY OUT '}]; }
      default: {
        const up = this.crew.filter(m => !m.dead).map(m => at(m, 'MACHINE '));
        return up.length && this.there ? up : [at(this.spot(this.places[0]))];
      }
    }
  }
}
