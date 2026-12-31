// The other parts of the tutorial: the city, the weapons, the zombies and the battle royale. A port of TTLessonLogic.h; the words are in data.mjs.
// The first part, a whole vault, is LESSONS in game.mjs.
import {LEARN} from './data.mjs';
import {KERB} from './city.mjs';
import {foot} from './houses.mjs';
import {floorAt, homeOf} from './indoors.mjs';

export const HEIST = 0, CITY = 1, WEAPONS = 2, ZOMBIES = 3, ROYALE = 4;
export const PARTS = LEARN.parts, STEPS = LEARN.steps;
const [INSIDE, CLIMB, TAKE, TALK, SHOP, BAG, DRESS, PHOTO, AIM, FIRE, RELOAD, CHANGE, BEAT, LIGHT, AWAY, NOISE, REST, ARM, COVER, RING, WIN] = STEPS.keys();
const SKIPPED = 8, ALL = (1 << PARTS.length) - 1;

/** What is remembered: a bit for every finished part, and eight places further one for every part that was skipped. */
export const finished = (memory, part) => (memory >> part & 1) !== 0;
export const settled = (memory, part) => finished(memory, part) || (memory >> (part + SKIPPED) & 1) !== 0;
export const finish = (memory, part) => memory | 1 << part;
export const skip = (memory, part) => finished(memory, part) ? memory : memory | 1 << (part + SKIPPED);
export const checked = memory => Math.trunc(Number(memory) || 0) & (ALL | ALL << SKIPPED);
export const SETTLED = ALL;

/** What is played: 0 the heist, 1 explorer mode, 2 zombies, 3 the battle royale. */
export const modeOf = g => g.royale ? 3 : g.zombies ? 2 : g.explorer ? 1 : 0;
export const fits = (part, mode) => PARTS[part].modes.includes(mode);
/** Explorer mode has no weapons, no zombies and no matches. */
export const offered = (part, explorer) => !explorer || part === HEIST || part === CITY;
/** The part that begins by itself: the first one for this mode that is not settled. The weapons only when they are chosen. -1 = none. */
export const next = (memory, mode) => PARTS.findIndex((p, k) => k !== WEAPONS && fits(k, mode) && !settled(memory, k));

export function done(step, d) {
  switch (step) {
    case INSIDE: case COVER: return !!d.inside;
    case CLIMB: return !!d.inside && d.level > 0;
    case TAKE: return d.taken > 0;
    case TALK: return d.talked > 0;
    case SHOP: return d.shopped > 0;
    case BAG: return d.packed > 0;
    case DRESS: return d.dressed > 0;
    case PHOTO: return d.photos > 0;
    case AIM: return d.aimed > LEARN.aim || d.fired > 0;
    case FIRE: return d.fired >= LEARN.shots;
    case RELOAD: return d.reloads > 0;
    case CHANGE: return d.changes > 0;
    case LIGHT: return d.torch > LEARN.torch;
    case AWAY: return d.ran > LEARN.run;
    case NOISE: return d.fired > 0;
    case BEAT: case REST: case WIN: return d.beaten > 0;
    case ARM: return !!d.armed;
    case RING: return !!d.inRing;
    default: return false;
  }
}

/** Where the player is in these parts. */
export class Learning {
  constructor(game, memory = SETTLED) {
    this.game = game;
    this.memory = memory;
    this.part = -1;
    this.step = 0;
    this.deeds = {};
    this.look = 0;     // until the next look for the goal
    this.age = 0;      // of the step
    this.goal = null;  // {x, y, z}: where the step can be done
  }
  get on() { return this.part > HEIST; }
  /** Steps of the city can wait while the player is in the maze. */
  get shown() { const g = this.game; return this.on && !g.player.dead && g.respawn <= 0 && !(this.part === CITY && g.inMaze()) && !(g.royale && g.royale.over) && !(g.tale && g.tale.homeward); }
  get text() { return STEPS[PARTS[this.part].first + this.step]; }
  /** The machines at the gate do nothing until the player has learned to shoot. */
  get practice() { return this.part === WEAPONS && PARTS[WEAPONS].first + this.step < LEARN.beat; }

  /** -1 ends it, without a word about it. */
  begin(part) { this.part = part; this.step = 0; this.deeds = {}; this.look = this.age = 0; this.goal = null; }
  /** The next part, when the one before is over and there is one for this mode. */
  follow() { const part = next(this.memory, modeOf(this.game)); if (part > HEIST) this.begin(part); }
  /** Nothing begins by itself any more in this mode. */
  stop() { const mode = modeOf(this.game); PARTS.forEach((p, k) => { if (k === this.part || (k !== WEAPONS && fits(k, mode))) this.memory = skip(this.memory, k); }); this.begin(-1); }
  note(what) { if (this.on) this.deeds[what] = (this.deeds[what] || 0) + 1; }

  update(dt, moved) {
    if (!this.on || !this.shown) return;
    const g = this.game, p = g.player, d = this.deeds, house = p.car ? null : g.indoors.at(p.x, p.y);
    d.aimed = (d.aimed || 0) + (p.aiming ? dt : 0);
    d.torch = (d.torch || 0) + (g.torch.lit ? dt : 0);
    d.ran = (d.ran || 0) + (p.sprinting && !p.car ? moved : 0);
    d.inside = !!house;
    d.level = house ? g.indoors.level(house, p.foot ?? p.z) : 0;
    d.armed = p.owned.some((has, k) => has && k > (g.rivals > 0 ? 0 : 1));
    d.inRing = !!g.royale && g.royale.way().far <= 0;
    if ((this.look -= dt) <= 0) { this.look = 0.4; this.goal = this.find(house, d.level); }
    if ((this.age += dt) < LEARN.least || !done(PARTS[this.part].first + this.step, d)) return;
    const slept = this.practice;
    this.deeds = {};
    this.look = this.age = 0;
    this.goal = null;
    g.tell('lesson');
    ++this.step;
    if (slept && !this.practice) g.alertNear(p.x, p.y, LEARN.wake, null, true);
    if (this.step < PARTS[this.part].size) return;
    const part = this.part, first = !finished(this.memory, part);
    this.memory = finish(this.memory, part);
    this.part = -1;
    if (first) g.folk.earn(LEARN.prize, true, true);
    g.tell('learned', {part, prize: first ? LEARN.prize : 0});
    this.follow();
  }

  /** The nearest place where the step can be done; null when there is none, or when it can be done anywhere. */
  find(house, level) {
    const g = this.game, p = g.player, step = PARTS[this.part].first + this.step;
    const nearest = (list, most = 1e9) => { let best = null, least = most; for (const o of list) { const d = Math.hypot(o.x - p.x, o.y - p.y); if (d < least) { least = d; best = o; } } return best && {x: best.x, y: best.y, z: best.z}; };
    const doors = list => nearest(list.flatMap(h => h.doors.map(d => ({x: d.outside[0] / 100, y: d.outside[1] / 100, z: 2.2}))));
    switch (step) {
      case INSIDE: case COVER: return house ? null : doors(g.indoors.houses);
      case CLIMB: { if (!house) return doors(g.indoors.houses); if (level) return null; const f = foot(homeOf(house).flights[0]); return {x: f[0] / 100, y: f[1] / 100, z: KERB + 1.2}; }
      case TAKE: {
        if (!house) return doors(g.indoors.houses);
        // On this floor, or else on another one of this house. When nothing is left the marker shows the next house, but never something behind the wall to the neighbours.
        const here = g.things.filter(t => !t.gone && g.indoors.at(t.x, t.y) === house).map(t => ({x: t.x, y: t.y, on: g.indoors.level(house, t.z || 0)})).map(t => ({...t, z: floorAt(t.on) + 0.9}));
        return nearest(here.filter(t => t.on === level)) || nearest(here) || doors(g.indoors.houses.filter(h => h !== house));
      }
      case TALK: {
        // In the same way: on this floor or in the street with the player, then in the rest of the house, then in the street.
        const all = g.folk.here.filter(o => !o.keeper && !o.cop && !o.down && o.state !== 'flee').map(o => ({x: o.x, y: o.y, z: o.z + 2.1, near: Math.abs(o.z - p.z) < 1.7, house: g.indoors.at(o.x, o.y)}));
        const here = all.filter(o => o.house === (house || null));
        return nearest(here.filter(o => o.near), 80) || nearest(here, 80) || nearest(all.filter(o => !o.house), 80);
      }
      case SHOP: {
        const at = house && !level && g.folk.here.find(o => o.keeper && o.house === house);
        return at ? {x: at.front[0], y: at.front[1], z: KERB + 1.6} : doors(g.indoors.houses.filter(h => h.kind < 2));
      }
      case ARM: return nearest(g.things.filter(t => !t.gone && t.kind === 'ammo' && t.weapon && !p.owned[t.weapon] && Math.abs((t.z || 0) - (p.foot ?? p.z)) < 1.7).map(t => ({x: t.x, y: t.y, z: (t.z || 0) + 1.1})), 160);
      default: return null;
    }
  }
}
