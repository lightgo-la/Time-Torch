// The mode BATTLE ROYALE. Match is a port of Source/TimeTorch/TTRoyaleLogic.h: centimetres, the middle of the city at (0, 0).
// Tests/Web/royale.test.mjs compares whole matches with the C++ version. Royale below brings a match into the browser game.
import {LEVELS, ROYALE, ROYALE_LINES, SCRIPTS, VOICES} from './data.mjs';
import {Rng, WEAPONS, forVault, clock, zombieLoot} from './rules.mjs';
import {CX, groundAt} from './city.mjs';
import {clothe} from './folk.mjs';
import {rule} from './laws.mjs';
import {isOneOf, mindFor} from './mind.mjs';
import {Person} from './traffic.mjs';

const {stages: STAGES, kinds: KINDS, dead: DEAD, supplies: SUPPLIES, loot: LOOT, corners: CORNERS, beat: BEAT, first: FIRST} = ROYALE;
export const NOBODY = -1, PLAYER = -2, RING = -3;
const HALF = 24000, PITCH = 6000, WALL = 1100, EDGE = 900, BLOCKS = 8;
const len = (x, y) => Math.sqrt(x * x + y * y);

export const crowdFor = n => ROYALE.crowds.includes(n) ? n : ROYALE.crowds[0];
export const crowdIndex = n => ROYALE.crowds.indexOf(crowdFor(n));
export const nextCrowd = (n, by) => ROYALE.crowds[(crowdIndex(n) + by + ROYALE.crowds.length) % ROYALE.crowds.length];
export const cornerLine = k => -HALF + Math.trunc(k / 2) * PITCH + (k % 2 ? PITCH - EDGE : EDGE);
export function nearestLine(v) {
  let best = 0;
  for (let k = 1; k < CORNERS; ++k) if (Math.abs(cornerLine(k) - v) < Math.abs(cornerLine(best) - v)) best = k;
  return best;
}
const blockAt = v => Math.max(0, Math.min(BLOCKS - 1, Math.floor((v + HALF) / PITCH)));
/** Can two people in the streets see each other? The inside of every block counts as a house. */
export function sees(ax, ay, bx, by) {
  const dx = bx - ax, dy = by - ay, i0 = blockAt(Math.min(ax, bx)), i1 = blockAt(Math.max(ax, bx)), j0 = blockAt(Math.min(ay, by)), j1 = blockAt(Math.max(ay, by));
  for (let i = i0; i <= i1; ++i) for (let j = j0; j <= j1; ++j) {
    let from = 0, to = 1, miss = false;
    for (let axis = 0; axis < 2; ++axis) {
      const p = axis ? ay : ax, v = axis ? dy : dx, low = -HALF + (axis ? j : i) * PITCH + WALL, high = low + PITCH - 2 * WALL;
      if (Math.abs(v) < 1e-6) { miss ||= p <= low || p >= high; continue; }
      const s = (low - p) / v, e = (high - p) / v;
      from = Math.max(from, Math.min(s, e));
      to = Math.min(to, Math.max(s, e));
    }
    if (!miss && from < to) return false;
  }
  return true;
}

const timeScale = crowd => ROYALE.longer[crowdIndex(crowd)];
export const ringSeconds = crowd => STAGES.reduce((a, s) => a + (s.wait + s.close), 0) * timeScale(crowd);
export function ringAt(time, crowd, [fx, fy]) {
  const middle = r => [fx * (1 - r / FIRST), fy * (1 - r / FIRST)], ring = (radius, next, hurt, left, stage, closes) => ({radius, next, hurt, left, stage, closes, middle: middle(radius), nextMiddle: middle(next)});
  let before = FIRST, t = Math.max(0, time);
  for (let k = 0; k < STAGES.length; ++k) {
    const s = STAGES[k], wait = s.wait * timeScale(crowd), close = s.close * timeScale(crowd);
    if (t < wait + close) { const closes = t >= wait; return ring(closes ? before + (s.radius - before) * ((t - wait) / close) : before, s.radius, s.hurt, closes ? wait + close - t : wait - t, k, closes); }
    t -= wait + close;
    before = s.radius;
  }
  return ring(before, before, STAGES[STAGES.length - 1].hurt, 0, STAGES.length, false);
}

export function skillFor(level) {
  const l = Math.max(0, Math.min(LEVELS.length - 1, level)), d = forVault(1, l);
  return {...d, weight: 1.5 - 0.045 * l, truce: 14 - 0.25 * l, hearing: (2000 + 75 * l) * rule().noise,
    stroll: 200 + 5 * l, rest: 4.5 - 0.15 * l, early: l >= 5, dodge: l >= 5 ? 120 + 8 * l : 0, flee: l >= 5 ? 0.15 + 0.01 * l : 0, follow: l >= 10 ? 2500 + 120 * l : 0, weakest: l >= 15 ? 0.02 * l - 0.1 : 0,
    memory: 0.75 * mindFor(l, false).memory, foresee: 2 * mindFor(l, false).foresee};
}
const MIX = [0, 1, 0, 2, 3, 0, 1, 0, 2, 0];
export function typeFor(number, crowd, level) {
  if (number < Math.trunc(LEVELS[level].elites * crowd / ROYALE.crowds[0])) return 4;
  const t = MIX[number % 10];
  return t === 0 && number * 7 % 48 < level ? 2 : t;
}
/** The largest crowds are several crowds: machines, as many zombies, which go for everybody but each other, and as many people. */
export const zombiesFor = crowd => ROYALE.zombies[crowdIndex(crowd)], peopleFor = crowd => ROYALE.people[crowdIndex(crowd)], robotsFor = crowd => crowdFor(crowd) - zombiesFor(crowd) - peopleFor(crowd);
export const whoFor = crowd => peopleFor(crowd) ? `${robotsFor(crowd)} machines, ${zombiesFor(crowd)} zombies and ${peopleFor(crowd)} people` : zombiesFor(crowd) ? `${robotsFor(crowd)} machines and ${zombiesFor(crowd)} zombies` : `${crowd} machines`;
/** Which weapon one of the people has. */
export const personFor = (number, level) => { const t = ROYALE.characters[number % ROYALE.characters.length].type; return t === 0 && number * 7 % 48 < level ? 2 : t; };
const zombieFor = (number, zombies, level) => number < Math.trunc(LEVELS[level].elites * zombies / 100) ? 4 : number % 4 === 3 ? 3 : 0;
const specOf = r => (r.zombie ? DEAD : KINDS)[r.type];
export const suppliesFor = (level, crowd) => Math.trunc((34 - Math.trunc(level / 2)) * (3 + crowdIndex(crowd)) / 3);
const seeded = seed => new Rng((Math.imul(seed, 2654435761) + 7) >>> 0);
export function startFor(seed) {
  const r = seeded(seed);
  for (let k = 0; k < 3; ++k) r.next();
  const i = 2 + r.range(CORNERS - 4), j = 2 + r.range(CORNERS - 4);
  return [cornerLine(i), cornerLine(j)];
}
const other = k => k % 2 ? (k + 1 < CORNERS ? k + 1 : k - 1) : k > 0 ? k - 1 : k + 1;
/** Hit chance of a machine at a distance in cm (TTWeapons::HitChance). */
const hitChance = (s, distance) => distance > s.range ? 0 : s.accuracy * Math.max(0.3, Math.min(1, 1.2 - distance / s.range));

/** One match. events: {what: shot | atPlayer | down | closes | ten | last | won, who, whom, hit}; the game reads and clears them. */
export class Match {
  constructor(seed, crowd, level, [sx, sy]) {
    const r = this.rng = seeded(seed);
    for (let k = 0; k < 4; ++k) r.next();
    Object.assign(this, {crowd: crowdFor(crowd), level: Math.max(0, Math.min(LEVELS.length - 1, level)), time: 0, carry: 0, beats: 0, lastStage: -1, rivals: [], supplies: [], events: [], turns: [], zombies: zombiesFor(crowd), playerOut: 0, place: 0, player: {x: sx, y: sy}, playerThere: true, playerHealth: 1});
    this.skill = skillFor(this.level);
    this.was = [sx, sy];
    this.goes = [0, 0]; // cm/s
    const fi = r.range(5), fj = r.range(5);
    this.final = [(fi - 2) * PITCH, (fj - 2) * PITCH];
    this.ring = ringAt(0, this.crowd, this.final);
    const all = []; let free = [];
    for (let k = 0; k < CORNERS * CORNERS; ++k) if (len(cornerLine(Math.trunc(k / CORNERS)) - sx, cornerLine(k % CORNERS) - sy) > 7000) all.push(k);
    for (let n = 0; n < this.crowd; ++n) {
      if (!free.length) free = [...all];
      const pick = r.range(free.length), c = free[pick];
      free[pick] = free[free.length - 1];
      free.pop();
      const robots = robotsFor(this.crowd), person = n - robots - this.zombies, zombie = n >= robots && person < 0, type = person >= 0 ? personFor(person, this.level) : zombie ? zombieFor(n - robots, this.zombies, this.level) : typeFor(n, robots, this.level), i = Math.trunc(c / CORNERS), j = c % CORNERS, [x, y] = this.spot(n, i, j), spec = specOf({zombie, type}), health = spec.health * this.skill.health;
      this.rivals.push({number: n, type, zombie, who: person >= 0 ? person % ROYALE.characters.length : NOBODY, x, y, gx: x, gy: y, fx: 1, fy: 0, speed: 0, health, maxHealth: health, i, j, backI: i, backJ: j, target: NOBODY, wait: r.unit() * 4, nextShot: 0, hurtAt: -99, heardUntil: -1, fleeUntil: -1, braveUntil: -1, hx: 0, hy: 0,
        rounds: WEAPONS[spec.gun].mag, out: 0, dead: false, held: false, seesPlayer: false});
    }
    this.alive = this.crowd;
    const i = nearestLine(sx), j = nearestLine(sy);
    for (let k = 0; k < suppliesFor(this.level, this.crowd); ++k) {
      const a = k === 0 ? other(i) : k === 1 ? i : r.range(CORNERS), b = k === 0 ? j : k === 1 ? other(j) : r.range(CORNERS);
      this.supplies.push({...SUPPLIES[k % SUPPLIES.length], x: cornerLine(a), y: cornerLine(b)});
    }
  }
  spot(n, i, j) { return [cornerLine(i) + (n % 5 - 2) * 45, cornerLine(j) + (Math.trunc(n / 5) % 5 - 2) * 45]; }
  update(seconds) { for (this.carry += seconds; this.carry >= BEAT - 1e-9; this.carry -= BEAT) this.step(); }

  /** Returns true when it goes down. by: a rival, PLAYER or RING. */
  hurt(who, damage, by) {
    const r = this.rivals[who];
    if (r.dead || damage <= 0) return false;
    r.health -= damage;
    r.hurtAt = this.time;
    if (r.health > 0) {
      if (by !== RING && r.fleeUntil < this.time && r.target !== by && (r.target === NOBODY || by === PLAYER)) {
        if (r.target === NOBODY) r.nextShot = Math.max(r.nextShot, this.time + 0.5 * specOf(r).reaction * this.skill.reaction);
        r.target = by;
      }
      return false;
    }
    Object.assign(r, {health: 0, dead: true, speed: 0, target: NOBODY});
    --this.alive;
    if (r.zombie) --this.zombies;
    if (by === PLAYER) ++this.playerOut; else if (by >= 0) ++this.rivals[by].out;
    this.events.push({what: 'down', who, whom: by});
    if (this.alive === 10) this.events.push({what: 'ten'});
    if (this.alive === 1) this.events.push({what: 'last'});
    if (this.alive === 0 && !this.place) { this.place = 1; this.events.push({what: 'won'}); }
    return true;
  }
  playerFalls() { this.place ||= this.alive + 1; this.playerThere = false; }
  noise(x, y) { for (const r of this.rivals) if (!r.dead && r.target === NOBODY && r.fleeUntil < this.time && len(r.x - x, r.y - y) < this.skill.hearing) Object.assign(r, {hx: x, hy: y, heardUntil: this.time + 12}); }
  stuck(who) { const r = this.rivals[who]; r.i = nearestLine(r.x); r.j = nearestLine(r.y); [r.gx, r.gy] = this.spot(who, r.i, r.j); r.heardUntil = r.fleeUntil = -1; }
  outside(x, y) { return len(x - this.ring.middle[0], y - this.ring.middle[1]) > this.ring.radius; }
  /** cm to the next circle, 0 = is inside. */
  wayToRing(x, y) { return Math.max(0, len(x - this.ring.nextMiddle[0], y - this.ring.nextMiddle[1]) - this.ring.next); }
  planned() { const f = Math.max(0, 1 - this.time / ringSeconds(this.crowd)); return 1 + (this.crowd - 1) * f * (this.crowd > 500 ? 0.15 + 0.85 * f : 0.45 + 0.55 * f); }

  step() {
    this.time += BEAT;
    ++this.beats;
    // Which way the player goes. Somebody who comes from the hospital has not walked there.
    const {x, y} = this.player, wx = x - this.was[0], wy = y - this.was[1], keep = len(wx, wy) > 1500 * BEAT ? 0 : 1;
    this.goes = [keep * (this.goes[0] * 0.7 + wx * (0.3 / BEAT)), keep * (this.goes[1] * 0.7 + wy * (0.3 / BEAT))];
    this.was = [x, y];
    const ring = this.ring = ringAt(this.time, this.crowd, this.final);
    if (ring.closes && ring.stage !== this.lastStage) { this.lastStage = ring.stage; this.events.push({what: 'closes', who: ring.stage}); }
    const plan = this.planned(), pace = this.alive < plan ? Math.max(0.05, 1 - 6 * (plan - this.alive) / plan) : Math.min(4, 1 + 6 * (this.alive - plan) / plan);
    // Who stands in which block: nobody has to look at everybody.
    const cells = this.cells = Array.from({length: BLOCKS * BLOCKS}, () => []);
    for (const r of this.rivals) if (!r.dead) cells[blockAt(r.x) * BLOCKS + blockAt(r.y)].push(r);
    this.rivals.forEach((r, k) => {
      if (r.dead) return;
      if (this.outside(r.x, r.y) && this.hurt(k, ring.hurt * BEAT, RING)) return;
      if (this.time - r.hurtAt > 8) r.health = Math.min(r.maxHealth, r.health + 4 * BEAT);
      if ((this.beats + k) % 4 === 0) this.look(r);
      if (r.target !== NOBODY && !(r.target >= 0 ? !this.rivals[r.target].dead : this.playerThere)) r.target = NOBODY;
      if (r.target !== NOBODY) this.fight(r, pace); else this.walk(r);
      if (!r.held && r.speed > 0) {
        const dx = r.gx - r.x, dy = r.gy - r.y, d = len(dx, dy), go = r.speed * BEAT;
        if (d <= go) { r.x = r.gx; r.y = r.gy; } else { r.x += dx * (go / d); r.y += dy * (go / d); }
      }
    });
  }
  /** Time to go: beginners wait until the ring is on its way. */
  mustGo(x, y) { return len(x - this.ring.nextMiddle[0], y - this.ring.nextMiddle[1]) > this.ring.next && (this.skill.early || this.ring.closes || this.outside(x, y)); }
  /** Time for a look into a house: the ring does not call yet. */
  hasTime(x, y, seconds = 0) { return !this.outside(x, y) && (!this.mustGo(x, y) || (!this.ring.closes && this.ring.left > seconds)); }
  healthOf(who) { return who === PLAYER ? this.playerHealth : this.rivals[who].health / this.rivals[who].maxHealth; }
  placeOf(who) { return who === PLAYER ? this.player : this.rivals[who]; }
  look(r) {
    if (this.time < this.skill.truce || r.fleeUntil > this.time) return;
    const range = specOf(r).sight * this.skill.sight, before = r.target;
    let least = 1e12, best = NOBODY;
    const look = (who, weight) => {
      const o = this.placeOf(who), dx = o.x - r.x, dy = o.y - r.y, d = len(dx, dy), counts = d * weight * (who === before ? 0.7 : 1) * (1 - this.skill.weakest * (1 - this.healthOf(who)));
      if (d > (who === PLAYER ? range * (r.keen || 1) : range) || counts >= least) return;
      if (who !== before && d > 700 && dx * r.fx + dy * r.fy < 0.2 * d) return;
      if (who === PLAYER && r.held ? !r.seesPlayer : !sees(r.x, r.y, o.x, o.y)) return;
      least = counts;
      best = who;
    };
    if (this.playerThere) look(PLAYER, this.skill.weight);
    // Only those in the blocks around, with the same result. Nobody walks 2 m between two looks.
    const nearer = this.zombies ? Math.max(0.3, Math.min(1, this.tilt())) : 1;
    const far = range + 200, i1 = blockAt(r.x + far), j0 = blockAt(r.y - far), j1 = blockAt(r.y + far);
    for (let i = blockAt(r.x - far); i <= i1; ++i) for (let j = j0; j <= j1; ++j)
      for (const o of this.cells[i * BLOCKS + j]) if (!o.dead && o !== r && !(r.zombie && o.zombie) && Math.abs(o.x - r.x) <= range && Math.abs(o.y - r.y) <= range) look(o.number, !r.zombie && o.zombie ? nearer : 1);
    if (best === NOBODY && before === PLAYER && this.playerThere) Object.assign(r, {hx: this.player.x + this.goes[0] * this.skill.foresee, hy: this.player.y + this.goes[1] * this.skill.foresee, heardUntil: this.time + this.skill.memory}); // to where they were, or to where they must be soon
    r.target = best;
    if (best !== NOBODY && best !== before) r.nextShot = Math.max(r.nextShot, this.time + specOf(r).reaction * this.skill.reaction);
  }
  /** The living and the zombies thin out side by side: while there are too many zombies, the others leave each other alone and strike home more often. */
  tilt() { const all = zombiesFor(this.crowd), share = ((this.alive - this.zombies) * all / (this.crowd - all) + 1) / (this.zombies + 1); return Math.max(0.1, Math.min(2, share * share)); }
  fight(r, pace) {
    const s = specOf(r), w = WEAPONS[s.gun], o = this.placeOf(r.target), dx = o.x - r.x, dy = o.y - r.y, d = len(dx, dy);
    if (d > 1) { r.fx = dx * (1 / d); r.fy = dy * (1 / d); }
    // Badly hurt: away from here, around the next corners. Once, then it stands its ground for a while.
    if (w.mag && d > 500 && r.health < this.skill.flee * r.maxHealth && r.braveUntil < this.time && !this.outside(r.x, r.y)) {
      Object.assign(r, {hx: o.x, hy: o.y, heardUntil: -1, fleeUntil: this.time + 5, braveUntil: this.time + 20, target: NOBODY, i: nearestLine(r.x), j: nearestLine(r.y)});
      this.next(r, true);
      return;
    }
    const fires = r.target === PLAYER ? s.range * (r.keen || 1) : s.range, wanted = !w.mag ? 110 : r.type === 1 ? 600 : fires * 0.8; // keen: it knows at which window to look
    r.speed = 0;
    if (this.outside(r.x, r.y)) { [r.gx, r.gy] = this.spot(r.number, r.i, r.j); this.next(r, true); } else if (d > wanted) {
      r.gx = o.x; r.gy = o.y;
      r.speed = s.run * this.skill.speed;
      r.i = nearestLine(r.x);
      r.j = nearestLine(r.y);
    } else if (w.mag && this.skill.dodge > 0) {
      const side = (Math.trunc(this.beats / 12) + r.number) % 2 ? 200 : -200, x = r.x - r.fy * side, y = r.y + r.fx * side;
      if (sees(x, y, x, y) && Math.abs(x) < HALF && Math.abs(y) < HALF) { r.gx = x; r.gy = y; r.speed = this.skill.dodge; }
    }
    if (this.time < r.nextShot || this.time < this.skill.truce || d > (w.mag ? fires : ROYALE.blade)) return;
    if (r.target === PLAYER && w.mag && !this.mayShoot(r.number)) return;
    if (w.mag && r.rounds <= 0) { r.rounds = w.mag; r.nextShot = this.time + w.reload * Math.max(0.6, this.skill.cadence); return; }
    if (w.mag) --r.rounds;
    r.nextShot = this.time + w.interval * this.skill.cadence * (w.mag ? 2.5 * (0.8 + 0.5 * this.rng.unit()) : 1);
    if (r.target === PLAYER) { this.events.push({what: 'atPlayer', who: r.number, whom: PLAYER}); return; }
    const dead = this.rivals[r.target].zombie, sides = !this.zombies ? 1 : r.zombie ? this.tilt() : dead ? 1 / this.tilt() : Math.min(1, this.tilt());
    const chance = Math.min(0.95, hitChance(s, d) * this.skill.accuracy * pace * sides), whom = r.target;
    let damage = 0;
    for (let p = 0; p < w.pellets; ++p) if (this.rng.unit() < chance) damage += w.damage * s.damage * this.skill.damage * (w.mag ? 1 : 2) * ROYALE.among;
    this.events.push({what: 'shot', who: r.number, whom, hit: damage > 0});
    // The better ones know that who fights does not look around: every third of them comes. Zombies come to every noise.
    if (this.skill.follow > 0 || (this.zombies > 0 && w.mag > 0)) for (const q of this.rivals) if (!q.dead && q.target === NOBODY && q.heardUntil < this.time && q.fleeUntil < this.time && (q.number + r.number) % 3 === 0 && q.number !== whom && len(q.x - r.x, q.y - r.y) < (q.zombie ? w.mag > 0 ? ROYALE.ears : 0 : this.skill.follow)) Object.assign(q, {hx: r.x, hy: r.y, heardUntil: this.time + 8});
    if (damage > 0) this.hurt(whom, damage, r.number);
  }
  mayShoot(who) {
    this.turns = this.turns.filter(t => !(t.until < this.time || this.rivals[t.who].dead || this.rivals[t.who].target !== PLAYER));
    if (this.turns.some(t => t.who === who)) return true;
    if (this.turns.length >= this.skill.shooters) return false;
    this.turns.push({who, until: this.time + 2.2});
    return true;
  }
  hurrySpeed(r) { return Math.min(760, specOf(r).run * this.skill.speed); }
  strollSpeed(r) { return r.zombie ? ROYALE.stroll : this.skill.stroll; }
  walk(r) {
    const hurry = this.mustGo(r.x, r.y) || r.heardUntil > this.time || r.fleeUntil > this.time;
    if (r.wait > 0 && !hurry) { r.wait -= BEAT; r.speed = 0; return; }
    const dx = r.gx - r.x, dy = r.gy - r.y, d = len(dx, dy);
    if (d < 80) {
      r.speed = 0;
      if (!hurry && this.rng.unit() < 0.3) { r.wait = 0.3 + this.rng.unit() * this.skill.rest; return; }
      this.next(r, hurry);
      return;
    }
    r.fx = dx * (1 / d); r.fy = dy * (1 / d);
    r.speed = hurry ? this.hurrySpeed(r) : this.strollSpeed(r);
  }
  /** The next corner: into the next circle, towards a noise, or anywhere inside but not back. */
  next(r, hurry) {
    const {nextMiddle: [mx, my], next} = this.ring, out = this.mustGo(r.x, r.y);
    let i = r.i, j = r.j;
    if (!out && r.fleeUntil > this.time) {
      let most = -1;
      for (let w = 0; w < 4; ++w) {
        const a = r.i + (w === 0) - (w === 1), b = r.j + (w === 2) - (w === 3);
        if (a < 0 || b < 0 || a >= CORNERS || b >= CORNERS) continue;
        const x = cornerLine(a), y = cornerLine(b), far = len(x - r.hx, y - r.hy) * (sees(x, y, r.hx, r.hy) ? 1 : 2);
        if (far <= most || len(x - mx, y - my) > next) continue;
        most = far; i = a; j = b;
      }
    } else if (out || r.heardUntil > this.time) {
      const tx = (out ? mx : r.hx) - cornerLine(i), ty = (out ? my : r.hy) - cornerLine(j);
      if (Math.abs(tx) > 1000 && (Math.abs(ty) <= 1000 || this.rng.range(2) === 0)) i += tx > 0 ? 1 : -1;
      else if (Math.abs(ty) > 1000) j += ty > 0 ? 1 : -1;
      else r.heardUntil = -1;
    } else for (let t = 0; t < 6; ++t) {
      const w = this.rng.range(4), a = r.i + (w === 0) - (w === 1), b = r.j + (w === 2) - (w === 3);
      if (a < 0 || b < 0 || a >= CORNERS || b >= CORNERS || (a === r.backI && b === r.backJ && t < 4) || len(cornerLine(a) - mx, cornerLine(b) - my) > next * 0.95) continue;
      i = a; j = b;
      break;
    }
    i = Math.max(0, Math.min(CORNERS - 1, i));
    j = Math.max(0, Math.min(CORNERS - 1, j));
    Object.assign(r, {backI: r.i, backJ: r.j, i, j});
    [r.gx, r.gy] = this.spot(r.number, i, j);
    r.speed = hurry ? this.hurrySpeed(r) : this.strollSpeed(r);
  }
}

// ---- the result --------------------------------------------------------------------------------

export const rankFor = (place, crowd) => place <= 0 ? 0 : place === 1 ? 4 : place * 10 <= crowd ? 3 : place * 3 <= crowd ? 2 : 1;
export const scoreFor = (place, crowd, out, level) => Math.trunc(LEVELS[level].score * (1 + 0.5 * crowdIndex(crowd)) * (Math.trunc(2000 * (crowd + 1 - Math.max(1, place)) / crowd) + 100 * out + (place === 1 ? 1000 : 0)));
/** Machines are switched off, but not everybody in a large match is a machine. */
export const outWord = crowd => zombiesFor(crowd) + peopleFor(crowd) > 0 ? 'out' : 'switched off';
export const royaleText = r => `${r.place === 1 ? `I was the last one standing out of ${r.crowd + 1}` : `I took place ${r.place} out of ${r.crowd + 1}`} in the battle royale on ${LEVELS[r.level].name}: ${r.out} ${outWord(r.crowd)}, ${clock(r.seconds)}, ${r.score} points. Can you beat that? #TimeTorch`;
/** moment: open, ring, ten, last, won or out. */
export const royaleLines = (moment, turn) => { const all = ROYALE_LINES[moment]; return all[turn % all.length]; };

// ---- in the game -------------------------------------------------------------------------------

const X = cm => cm / 100 + CX, Y = cm => cm / 100, turn = (from, to, share) => from + Math.atan2(Math.sin(to - from), Math.cos(to - from)) * Math.min(1, share);

/** The match around the player: whoever is near walks around things and really looks; the others are only moved by the rules. */
export class Royale {
  constructor(game, crowd, makeMachine) {
    const start = startFor(game.seed);
    Object.assign(this, {game, near: [], fallen: 0, choose: 0, burn: 0, said: {}, over: false});
    this.match = new Match(game.seed, crowd, game.level, start);
    this.start = [X(start[0]), Y(start[1])];
    this.bodies = this.match.rivals.map(r => {
      const m = makeMachine(X(r.x), Y(r.y), r.number, r.type, r.zombie);
      Object.assign(m, {rival: r.number, street: true, z: groundAt(X(r.x), Y(r.y)), stuck: 0, aside: 0, who: r.who});
      if (r.who < 0) return m;
      // One of the people: the clothes tell who it is, but no two are quite the same.
      const o = m.person = clothe(new Person(m.x, m.y), ROYALE.characters[r.who].look), shade = 0.75 + 0.5 * (r.number * 7 % 11) / 10;
      o.shirt = o.shirt.map(v => v * shade);
      return Object.assign(m, {woman: o.woman, size: o.tall, radius: 0.32, height: 1.8 * o.tall});
    });
    this.numbered = [...this.bodies];
    game.indoors.clear();
    game.things = this.match.supplies.map(s => ({kind: s.kind, weapon: s.weapon, amount: s.amount, x: X(s.x), y: Y(s.y)}));
  }
  get alive() { return this.match.alive; }
  get ring() { const r = this.match.ring; return {x: X(r.middle[0]), y: Y(r.middle[1]), radius: r.radius / 100, nextX: X(r.nextMiddle[0]), nextY: Y(r.nextMiddle[1]), next: r.next / 100, left: r.left, closes: r.closes, stage: r.stage}; }
  /** Metres to the next circle, and the point where it begins. */
  way() {
    const p = this.game.player, r = this.ring, dx = p.x - r.nextX, dy = p.y - r.nextY, d = Math.hypot(dx, dy);
    return d <= r.next ? {far: 0} : {far: d - r.next, x: r.nextX + dx / d * (r.next - 4), y: r.nextY + dy / d * (r.next - 4)};
  }
  outside() { const p = this.game.player; return this.match.outside((p.x - CX) * 100, p.y * 100); }
  say(moment) { const n = this.said[moment] = (this.said[moment] ?? -1) + 1; this.game.tell('radio', {lines: royaleLines(moment, n), interrupt: moment !== 'ring'}); }
  noise(x, y) {
    const g = this.game, M = this.match;
    M.noise((x - CX) * 100, y * 100);
    // Shots out of a house: some of those around want to know who that is.
    for (const m of this.near) if (!m.dead && M.rivals[m.rival].target === NOBODY && !g.prowl.busy(m) && isOneOf(m.rival + 5, g.prowl.mind(m).storm) && Math.hypot(m.x - x, m.y - y) * 100 < M.skill.hearing) g.prowl.hear(m, x, y, g.player.z);
  }
  /** In the first seconds the people nearby call out who they are. */
  introduce() {
    const I = SCRIPTS.intro, g = this.game, t = this.match.time, p = g.player, n = this.called ??= new Set();
    if (n.size >= I.most || t < I.after + n.size * I.every || t > I.after + (I.most + 2) * I.every) return;
    const one = this.bodies.filter(m => !m.dead && m.who >= 0 && !n.has(m.who) && Math.hypot(m.x - p.x, m.y - p.y) < I.reach).sort((a, b) => Math.hypot(a.x - p.x, a.y - p.y) - Math.hypot(b.x - p.x, b.y - p.y))[0];
    if (!one) return;
    n.add(one.who);
    const k = Math.min(1, I.heard / Math.max(1, Math.hypot(one.x - p.x, one.y - p.y)));
    g.tell('voice', {name: `R${one.who}_Intro1`, who: ROYALE.characters[one.who].title, text: I.all[one.who], x: p.x + (one.x - p.x) * k, y: p.y + (one.y - p.y) * k, z: p.z || 0});
  }
  /** The player or a car of the player hits one of them. */
  hurt(m, damage) { return this.match.hurt(m.rival, damage, PLAYER); }

  update(dt) {
    const g = this.game, p = g.player, M = this.match;
    if (!this.over) { M.player = {x: (p.x - CX) * 100, y: p.y * 100}; M.playerThere = !p.dead; M.playerHealth = p.health / p.maxHealth; }
    if ((this.choose -= dt) <= 0) {
      this.choose = 0.5;
      // Who is seen through a telescope comes first, and from further away.
      const range = ROYALE.body / 100, c = Math.cos(p.yaw), s = Math.sin(p.yaw), far = m => {
        const x = m.x - p.x, y = m.y - p.y, d = Math.hypot(x, y), ahead = x * c + y * s;
        return g.scoped && d < ROYALE.scope / 100 && ahead > 0 && Math.abs(x * s - y * c) < ahead * 0.35 + 3 ? d * 0.4 : d;
      };
      this.near = this.bodies.filter(m => !m.dead && far(m) < range).sort((a, b) => far(a) - far(b)).slice(0, ROYALE.bodies[crowdIndex(M.crowd)]);
      for (const m of this.bodies) M.rivals[m.rival].held = false;
      for (const m of this.near) M.rivals[m.rival].held = true;
    }
    for (const m of this.near) if (!m.dead && (m.sightIn -= dt) <= 0) {
      m.sightIn = 0.2;
      M.rivals[m.rival].seesPlayer = !p.dead && Math.hypot(m.x - p.x, m.y - p.y) < m.spec.sight * m.skill.sight * g.prowl.reach(m) && g.sighted(m.x, m.y, 1.5 * m.size + m.z);
    }
    M.update(dt);
    // Those with nothing better to do look into the houses, but nobody whom the ring calls.
    g.prowl.update(dt, this.near, m => { const r = M.rivals[m.rival]; return r.held && r.target === NOBODY && r.fleeUntil < M.time && r.heardUntil < M.time && M.hasTime(r.x, r.y, 20); }, 0.5);
    this.introduce();
    for (const m of this.bodies) if (!m.dead) this.move(m, M.rivals[m.rival], dt);
    for (const e of M.events.splice(0)) this.happened(e);
    if (this.fallen) this.bodies = this.bodies.filter(m => { if (!m.dead || g.time - m.deadAt < 1.6) return true; g.tell('sentHome', {x: m.x, y: m.y, size: m.size}); this.numbered[m.rival] = null; --this.fallen; return false; });
    if (this.over) return;
    if (!p.dead && this.outside() && (this.burn += dt) >= 0.5) {
      const r = this.ring;
      g.hurtPlayer(M.ring.hurt * this.burn, {x: 2 * p.x - r.x, y: 2 * p.y - r.y, burns: true});
      this.burn = 0;
      if (g.real - (this.warned ?? -9) > 4) { this.warned = g.real; g.say('OUTSIDE THE RING - RUN', 2, 'bad'); }
    }
    if (p.dead) { M.playerFalls(); this.end(); }
  }
  body(number) { return this.numbered[number] || null; }
  move(m, r, dt) {
    const g = this.game, p = g.player, was = m.hunting;
    m.speed = 0;
    m.health = r.health;
    m.hunting = r.target === PLAYER;
    if (m.hunting && !was) g.tell('alert', g.voiced(m));
    // In the air, through a window.
    if (g.prowl.fly(m, dt)) { r.x = (m.x - CX) * 100; r.y = m.y * 100; m.walked += m.speed * dt; return; }
    if (m.hunting && r.seesPlayer) g.prowl.sees(m, p);
    r.keen = g.prowl.reach(m);
    if (!r.held) g.prowl.forget(m);
    // Shots from a roof or out of a window: it finds out from where, shoots back, takes cover or goes in, as long as the ring does not call.
    if (!p.dead && g.prowl.busy(m) && (r.target === NOBODY || (m.hunting && !r.seesPlayer)) && r.fleeUntil < this.match.time) {
      const more = this.match.hasTime(r.x, r.y) && g.prowl.chase(m, dt);
      if (!more) { g.prowl.forget(m); this.match.stuck(m.rival); } // and on from the nearest corner
      r.x = (m.x - CX) * 100; r.y = m.y * 100;
      g.indoors.stand(m, dt);
      m.walked += m.speed * dt;
      return;
    }
    // In the rooms the rules do not say where to step.
    const room = r.held && m.hunting && r.seesPlayer && !m.blade && !!g.indoors.at(m.x, m.y);
    if (room && g.prowl.withdraw(m, p, dt, Math.min(7.6, m.spec.speed * m.skill.speed))) { r.x = (m.x - CX) * 100; r.y = m.y * 100; g.indoors.stand(m, dt); m.walked += m.speed * dt; return; }
    if (r.target !== NOBODY || !r.held) m.visit = null;
    // It has lost the player in a house: it looks for them there.
    else if (was && !p.dead && g.indoors.at(p.x, p.y)) g.prowl.seek(m, p.x, p.y, p.z);
    // Whoever runs for its life hides in a house.
    if (r.held && !m.visit && !m.zombie && r.fleeUntil > this.match.time && m.hid !== r.fleeUntil && this.match.hasTime(r.x, r.y, 5)) { m.hid = r.fleeUntil; g.prowl.shelter(m); }
    if (m.visit && !this.match.hasTime(r.x, r.y)) { m.visit = null; this.match.stuck(m.rival); }
    // Far away nobody sees more than a place.
    if (!r.held && !m.hunting && Math.abs(m.x - p.x) + Math.abs(m.y - p.y) > 220) { m.x = X(r.x); m.y = Y(r.y); return; }
    const o = r.target >= 0 ? this.body(r.target) : m.hunting ? p : null, d = o ? Math.hypot(o.x - m.x, o.y - m.y) : 0;
    m.aiming = !!o && !m.blade && d < m.spec.range;
    if (!m.visit) m.reach = m.zombie && !!o && d < 10;
    if (r.held) g.watch(m, p, m.hunting && r.seesPlayer, dt);
    if (o) { m.faces = g.face(m, o.x, o.y, dt); m.pitch = Math.atan2(1.2 + (o.z || 0) - 1.4 * m.size - m.z, Math.max(1, d)); }
    if (!r.held) {
      // By the rules only, smoothly from one step to the next.
      const x = X(r.x), y = Y(r.y), k = Math.min(1, 12 * dt), dx = (x - m.x) * k, dy = (y - m.y) * k;
      m.x += dx; m.y += dy;
      m.speed = Math.min(8, Math.hypot(dx, dy) / dt);
      if (m.speed < 0.3) g.walls.move(m, 0, 0, Math.min(m.radius, 0.5)); // the rules know nothing of lamps and trees
      if (!o && r.speed) m.yaw = turn(m.yaw, Math.atan2(r.gy - r.y, r.gx - r.x), 10 * dt);
    } else if (m.visit) {
      m.aiming = false;
      if (!g.prowl.step(m, dt)) this.match.stuck(m.rival); // and on from the nearest corner
      r.x = (m.x - CX) * 100;
      r.y = m.y * 100;
    } else if (r.speed > 0) {
      let x = X(r.gx), y = Y(r.gy);
      if ((m.aside -= dt) > 0) { const a = Math.atan2(y - m.y, x - m.x) + m.bend; x = m.x + Math.cos(a) * 3; y = m.y + Math.sin(a) * 3; }
      // Up the stairs behind the player, and down again when the way leads somewhere else.
      const same = m.hunting && p.z > 1.7 && g.indoors.at(x, y) === g.indoors.at(p.x, p.y);
      if (m.hunting) g.prowl.go(m, x, y, same ? p.z : 0, dt, Math.min(7.6, r.speed / 100), false); else g.walk(m, x, y, dt, Math.min(7.6, r.speed / 100), !o);
      // Something in the way: around it, and after a while back to the pavement.
      if (m.speed < 0.35 * r.speed / 100) { m.stuck += dt; if (m.stuck > 0.5 && m.aside <= 0) { m.aside = 0.8; m.bend = (m.bend || 1) > 0 ? -1.2 : 1.2; } if (m.stuck > 2.5) { m.stuck = 0; this.match.stuck(m.rival); } } else m.stuck = Math.max(0, m.stuck - dt);
      r.x = (m.x - CX) * 100;
      r.y = m.y * 100;
    } else if (room && g.prowl.mind(m).weave) { g.weaves(m, dt, g.prowl.mind(m).weave); r.x = (m.x - CX) * 100; r.y = m.y * 100; }
    g.indoors.stand(m, dt);
    m.walked += m.speed * dt;
  }
  happened(e) {
    const g = this.game, p = g.player, m = this.body(e.who);
    switch (e.what) {
      case 'atPlayer':
        if (!m || p.dead || !m.faces) return; // still turning round
        m.mag = 99;
        g.attack(m, Math.hypot(p.x - m.x, p.y - m.y));
        if (p.dead && m.who >= 0) g.cry(m, 'Won');
        break;
      case 'shot': {
        const o = this.body(e.whom), far = m && Math.hypot(m.x - p.x, m.y - p.y);
        if (!m || !o || far > 160) return;
        m.shotAt = g.time;
        if (far < VOICES.ears) { if (e.hit) g.cry(o, 'Hurt', 0.5 * VOICES.hurt); else if (!m.blade) g.cry(m, 'Fire', 0.5 * VOICES.fire); }
        if (m.blade) { if (far < 40) g.tell('slash', {x: m.x, y: m.y, zombie: m.zombie}); if (e.hit) o.hitAt = g.time; return; }
        const a = Math.atan2(o.y - m.y, o.x - m.x), from = [m.x + Math.cos(a) * 0.6, m.y + Math.sin(a) * 0.6, 1.35 * m.size + m.z], off = () => e.hit ? 0 : (Math.random() - 0.5) * 2.4;
        g.tell('shot', {weapon: m.spec.gun, x: from[0], y: from[1], z: from[2]});
        if (far < 110) { const to = [o.x + off(), o.y + off(), 1.2 + o.z + off() / 2]; g.streak(from, to); if (far < 45) g.glassOn(from, to); if (e.hit) { o.hitAt = g.time; g.tell('impact', {x: to[0], y: to[1], z: to[2], n: [-Math.cos(a), -Math.sin(a), 0.2], machine: true, coat: o.zombie || o.who >= 0}); } }
        break;
      }
      case 'down': {
        if (!m) return;
        ++this.fallen;
        Object.assign(m, {dead: true, deadAt: g.time, aiming: false, hunting: false, speed: 0});
        // Whoever has won a fight near the player may say so.
        const by = e.whom >= 0 && this.body(e.whom);
        if (by && by.who >= 0 && Math.random() < 0.4) g.cry(by, 'Won');
        g.tell('down', {...g.voiced(m), size: m.size});
        const loot = m.zombie ? zombieLoot(m.number, m.type) : LOOT[m.type];
        if (loot.amount) g.things.push({...loot, x: m.x, y: m.y, z: m.z, until: g.time + 90});
        g.clothes.maybe(m.x, m.y, m.z);
        if (e.whom === PLAYER) g.say(`${this.match.playerOut} ${outWord(this.match.crowd).toUpperCase()} - ${this.alive} LEFT`, 1.6, 'good');
        break;
      }
      // Who is out hears nothing more about the match.
      case 'closes': if (this.over) break; g.say('THE RING IS CLOSING', 3); g.tell('ringCloses'); if (e.who < 3) this.say('ring'); break;
      case 'ten': if (this.over) break; g.say('TEN RIVALS LEFT', 2.5); this.say('ten'); break;
      case 'last': if (this.over) break; g.say('ONE LEFT', 2.5); this.say('last'); break;
      case 'won': if (!this.over) { this.say('won'); this.end(); } break;
    }
  }
  end() {
    const g = this.game, M = this.match, {place, crowd, playerOut: out, level} = M, r = {royale: true, place, crowd, out, level, seconds: M.time, rank: rankFor(place, crowd), score: scoreFor(place, crowd, out, level)};
    this.over = true;
    this.result = r;
    g.state = 'complete';
    g.doneAt = g.time;
    if (place > 1) { g.say(`PLACE ${place} OF ${crowd + 1}`, 4, 'bad'); this.say('out'); }
    g.count('matches');
    if (r.place === 1) g.count('crowns');
    g.tell('royale', r);
  }
}
