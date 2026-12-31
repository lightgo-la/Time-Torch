// The houses while somebody plays: who is in which one, the way through the doors, doors that open, and things to find inside.
// As in TTHouses.cpp; the rules are in houses.mjs. Metres.
import {CX, HALF, BLOCKS, KERB, blockOf, cityPlan, groundAt, storey} from './city.mjs';
import {REFILL, STOREY, Home, Yard, between, eyeShare, firstSpot, lootAt, partOf} from './houses.mjs';

const NEAR = 45, FAR = 62; // things lie in the houses around the player
export const ALWAYS = 2;   // so many floors of every house are always there; those above only around the player
const AROUND = 2, REACH = 1; // so many floors above and below the player are there, and so many have things to find
/** Height of a floor, 0 = the ground floor. */
export const floorAt = level => KERB + level * STOREY / 100;
export const UPSTAIRS = floorAt(1);
let byBlock = null, city = null;
function lists() {
  if (city === cityPlan()) return byBlock; // another map has other houses
  city = cityPlan();
  byBlock = Array.from({length: BLOCKS * BLOCKS}, () => []);
  for (const h of cityPlan().houses) { const [i, j] = blockOf(h.x, h.y); byBlock[i * BLOCKS + j].push(h); }
  return byBlock;
}
export const homeOf = h => h.home || (h.home = new Home(h.plan));
/** The ways between the houses around a place. */
function yardAt(x, y) {
  if (x < CX - HALF || x > CX + HALF || y < -HALF || y > HALF) return null;
  const [i, j] = blockOf(x, y), list = lists()[i * BLOCKS + j];
  return list.yard || (list.yard = new Yard(list.map(h => h.plan)));
}

export class Indoors {
  constructor(game) {
    this.game = game;
    this.houses = cityPlan().houses;
    this.state = this.houses.map(h => ({round: Math.floor(Math.random() * 1000), taken: [], things: null, left: -1e9, doors: h.doors.map(() => 0)}));
    this.wait = 0;
    this.told = false;
    this.home = null;  // the house the player is in
    this.built = null; // the upper floors that are there now: {house, from, to, walls, solids}
  }
  /** Is this floor there? The rooms behind the windows of the others are only painted. */
  shown(n, level) { return level < ALWAYS || (!!this.built && this.built.house.n === n && level >= this.built.from && level <= this.built.to); }
  /** The house somebody is in, or closer to than more. */
  at(x, y, more = 0) {
    if (x < CX - HALF || x > CX + HALF || y < -HALF || y > HALF) return null;
    const [i, j] = blockOf(x, y);
    return lists()[i * BLOCKS + j].find(h => Math.abs(x - h.x) < h.sx / 2 + more && Math.abs(y - h.y) < h.sy / 2 + more) || null;
  }
  /** The floor of a house that somebody is on whose feet are at z. */
  level(h, z) { return homeOf(h).levelAt((z - KERB) * 100); }
  /** Is that something that stands in a room, and not a wall? */
  wood(x, y, z) {
    const h = this.at(x, y), up = (z - KERB) * 100, level = Math.floor(up / STOREY);
    return !!h && level >= 0 && level < h.plan.floors && homeOf(h).on(level).onWood(x * 100, y * 100, up - level * STOREY);
  }
  /** The height of the floor below somebody whose feet are at z. */
  floor(x, y, z) {
    const h = this.at(x, y);
    return h ? KERB + homeOf(h).floor([x * 100, y * 100], (z - KERB) * 100) / 100 : groundAt(x, y);
  }
  /** Makes the floors around one of a house solid, from the third on, and the roof; those of the house before go. */
  build(h, level) {
    const g = this.game, from = h ? Math.max(ALWAYS, level - AROUND) : 0, to = h ? Math.min(h.plan.floors, level + AROUND) : -1, b = this.built;
    if (h && to >= from ? b && b.house === h && b.from === from && b.to === to && b.walls === g.walls : !b) return;
    if (b) b.walls.remove(b.solids);
    this.built = null;
    if (!h || to < from) return;
    const solids = [];
    for (let k = from; k <= to; ++k) solids.push(...storey(h.plan, k, homeOf(h).on(k).inside));
    for (const s of solids) g.walls.add(s);
    this.built = {house: h, from, to, walls: g.walls, solids};
  }
  /** Puts the feet of somebody on the floor: at once on the stairs, softly at a kerb. */
  stand(o, dt, quick = 12) {
    const f = this.floor(o.x, o.y, o.foot ?? o.z), d = f - o.z;
    o.z += f > KERB + 0.01 && Math.abs(d) < 0.6 ? d : d * Math.min(1, quick * dt);
  }
  /** The next point on the way from one place to another, as a pair. z0 and z1 are the heights there. */
  way(x0, y0, x1, y1, z0 = 0, z1 = 0) {
    const house = this.at(x0, y0) || this.at(x1, y1), p = [x0 * 100, y0 * 100], here = yardAt(x0, y0);
    let aim = [x1 * 100, y1 * 100];
    if (house) aim = homeOf(house).next(p, (z0 - KERB) * 100, aim, (z1 - KERB) * 100, yardAt(house.x, house.y));
    // On the way to another block: round the houses of this one first.
    if (here && !this.at(x0, y0) && !(house && yardAt(house.x, house.y) === here)) aim = here.way(p, aim).next;
    return [aim[0] / 100, aim[1] / 100];
  }
  /** The window that somebody jumps through who is at a place and moves in this direction, or null (houses.mjs). */
  leapAt(x, y, z, dx, dy) {
    const h = this.at(x, y, 1.4), l = Math.hypot(dx, dy), leap = h && l > 1e-6 ? homeOf(h).leapAt([x * 100, y * 100], (z - KERB) * 100, [dx / l, dy / l]) : null;
    if (!leap || !this.shown(h.n, leap.level)) return null;
    // Not into a tree or a wall that stands right outside.
    const to = {x: leap.to[0] / 100, y: leap.to[1] / 100, z: KERB + leap.sill / 100}, was = [to.x, to.y];
    if (leap.out) { this.game.walls.move(to, 0, 0, 0.3); if (Math.hypot(to.x - was[0], to.y - was[1]) > 0.25) return null; }
    return Object.assign(leap, {n: h.n, t: 0});
  }
  /** Where the eye of somebody is who leans out of a window or over the edge of a roof, or null. */
  leanAt(x, y, z, dx, dy) {
    const h = this.at(x, y), l = Math.hypot(dx, dy), eye = h && l > 1e-6 ? homeOf(h).leanAt([x * 100, y * 100], (z - KERB) * 100, [dx / l, dy / l]) : null;
    return eye && [eye[0] / 100, eye[1] / 100, KERB + eye[2] / 100];
  }
  /** How much of the way to the eye behind somebody whose feet are at z is on their side of the walls. */
  eyeShare(x, y, ex, ey, z = KERB) { const h = this.at(x, y) || this.at(ex, ey, 0.2); return h && this.level(h, z) < h.plan.floors ? eyeShare(partOf(h.plan, this.level(h, z)), [x * 100, y * 100], [ex * 100, ey * 100]) : 1; }
  /** In front of the door that is closest to a place. */
  door(h, x, y) {
    const far = d => Math.hypot(d.outside[0] / 100 - x, d.outside[1] / 100 - y);
    return h.doors.reduce((a, d) => far(d) < far(a) ? d : a).outside.map(v => v / 100);
  }
  note(s) { s.things.forEach((t, k) => { if (t && t.gone) { s.taken[k] = true; s.things[k] = null; } }); }
  /** The list of things begins anew: what was not taken is put down again. */
  refresh() {
    for (const s of this.state) if (s.things) { this.note(s); for (const t of s.things) if (t) t.gone = true; s.things = s.floors = null; s.left = this.game.time; }
    this.wait = 0;
  }
  /** All houses are full again, for a new match. */
  clear() { this.refresh(); for (const s of this.state) { s.taken = []; s.round += 7; } }
  fill(h, s) {
    const g = this.game;
    if (s.taken.some(Boolean) && g.time - s.left > REFILL) { s.taken = []; ++s.round; }
    s.things = [];
    s.floors = new Set();
    for (let level = 0; level < Math.min(ALWAYS, h.plan.floors); ++level) this.lay(h, s, level);
  }
  /** Puts the things of one floor down. */
  lay(h, s, level) {
    const g = this.game, first = firstSpot(level), z = floorAt(level);
    s.floors.add(level);
    homeOf(h).on(level).lie.forEach(([x, y], n) => {
      const k = first + n, l = s.taken[k] ? null : lootAt(h.plan, k, s.round, !g.explorer, !!g.royale, g.level);
      s.things[k] = null;
      if (!l || (g.tale && g.tale.holds(x / 100, y / 100, z))) return;
      if (l.what === 'clothes') { g.clothes.put(x / 100, y / 100, undefined, {indoors: true, z}); s.things[k] = g.clothes.list[g.clothes.list.length - 1]; return; }
      g.things.push(s.things[k] = {kind: l.what, weapon: l.gun, amount: l.amount, good: l.good, x: x / 100, y: y / 100, z, indoors: true});
    });
  }
  /** Takes them away again; what was collected stays away until the house is filled again. */
  lift(s, level) {
    for (let k = firstSpot(level); k < firstSpot(level + 1); ++k) if (s.things[k]) { s.things[k].gone = true; s.things[k] = null; }
    s.floors.delete(level);
  }
  update(dt) {
    const g = this.game, p = g.player;
    // Doors open for everybody on foot and close again.
    const walkers = [];
    const add = o => { if (!o.dead && !o.down && (o.z || 0) < 1.7 && Math.abs(o.x - p.x) < 60 && Math.abs(o.y - p.y) < 60) walkers.push(o); };
    const home = p.car ? null : this.at(p.x, p.y), mine = home ? this.level(home, p.foot ?? p.z) : 0;
    this.home = home;
    const peeked = g.breaches.peeked; // from the street one looks through a hole into a room high up
    if (home || !peeked) this.build(home, mine); else this.build(peeked.house, peeked.level);
    if (!p.car) add(p);
    g.closeMachines.forEach(add);
    g.traffic.people.forEach(add);
    this.close = this.houses.filter(h => Math.abs(h.x - p.x) < 70 && Math.abs(h.y - p.y) < 70);
    for (const h of this.close) h.doors.forEach((d, k) => {
      const s = this.state[h.n], x = d.x / 100, y = d.y / 100, was = s.doors[k], open = walkers.some(o => Math.abs(o.x - x) < 2.6 && Math.abs(o.y - y) < 2.6) || (!p.car && g.cam && between(d, [p.x * 100, p.y * 100], [g.cam.x * 100, g.cam.y * 100]));
      s.doors[k] = Math.max(0, Math.min(1, was + (open ? 3.2 : -1.6) * dt));
      if (open && !was) g.tell('shopDoor', {x, y});
    });
    if ((this.wait -= dt) > 0) return;
    this.wait = 0.4;
    for (const h of this.houses) {
      const s = this.state[h.n], far = Math.hypot(h.x - p.x, h.y - p.y);
      if (s.things) {
        this.note(s);
        if (far > FAR) {
          for (const t of s.things) if (t) t.gone = true;
          s.things = s.floors = null; s.left = g.time;
          for (const [key, w] of g.broken) if (w.n === h.n) g.broken.delete(key); // new glass as well
          continue;
        }
        // Higher up things lie only around the player.
        for (let level = ALWAYS; level <= h.plan.floors; ++level) {
          const off = h === home ? Math.abs(level - mine) : Infinity;
          if (off <= REACH && !s.floors.has(level)) this.lay(h, s, level); else if (off > REACH + 1 && s.floors.has(level)) this.lift(s, level);
        }
      } else if (far < NEAR) this.fill(h, s);
    }
    if (g.learn && g.learn.on) this.told = true; // the tutorial says it
    if (!this.told && !p.car && !p.dead && this.at(p.x, p.y, 3.5)) { this.told = true; g.say(g.explorer ? 'THE HOUSES ARE OPEN: CLOTHES INSIDE' : 'THE HOUSES ARE OPEN: SUPPLIES INSIDE', 3); }
  }
}
