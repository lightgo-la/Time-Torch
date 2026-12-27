// The houses while somebody plays: who is in which one, the way through the doors, doors that open, and things to find inside.
// As in TTHouses.cpp; the rules are in houses.mjs. Metres.
import {CX, HALF, PITCH, BLOCKS, KERB, blockOf, cityPlan, groundAt} from './city.mjs';
import {REFILL, SPOTS, STOREY, Home, Yard, between, eyeShare, lootAt, onStairs, rise} from './houses.mjs';

const NEAR = 45, FAR = 62; // things lie in the houses around the player
export const UPSTAIRS = KERB + STOREY / 100; // height of the upper floor
let byBlock = null;
function lists() {
  if (byBlock) return byBlock;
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
  }
  /** The house somebody is in, or closer to than more. */
  at(x, y, more = 0) {
    if (x < CX - HALF || x > CX + HALF || y < -HALF || y > HALF) return null;
    const [i, j] = blockOf(x, y);
    return lists()[i * BLOCKS + j].find(h => Math.abs(x - h.x) < h.sx / 2 + more && Math.abs(y - h.y) < h.sy / 2 + more) || null;
  }
  /** The height of the floor below somebody whose feet are at z. */
  floor(x, y, z) {
    const h = this.at(x, y);
    if (!h) return groundAt(x, y);
    const p = [x * 100, y * 100];
    return onStairs(h.stairs, p) ? KERB + rise(h.stairs, p) / 100 : z > KERB + STOREY / 200 ? UPSTAIRS : KERB;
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
  /** How much of the way to the eye behind somebody is on their side of the walls. */
  eyeShare(x, y, ex, ey) { const h = this.at(x, y) || this.at(ex, ey, 0.2); return h ? eyeShare(h.plan, [x * 100, y * 100], [ex * 100, ey * 100]) : 1; }
  /** In front of the door that is closest to a place. */
  door(h, x, y) {
    const far = d => Math.hypot(d.outside[0] / 100 - x, d.outside[1] / 100 - y);
    return h.doors.reduce((a, d) => far(d) < far(a) ? d : a).outside.map(v => v / 100);
  }
  note(s) { s.things.forEach((t, k) => { if (t && t.gone) { s.taken[k] = true; s.things[k] = null; } }); }
  /** The list of things begins anew: what was not taken is put down again. */
  refresh() {
    for (const s of this.state) if (s.things) { this.note(s); for (const t of s.things) if (t) t.gone = true; s.things = null; s.left = this.game.time; }
    this.wait = 0;
  }
  /** All houses are full again, for a new match. */
  clear() { this.refresh(); for (const s of this.state) { s.taken = []; s.round += 7; } }
  fill(h, s) {
    const g = this.game;
    if (s.taken.some(Boolean) && g.time - s.left > REFILL) { s.taken = []; ++s.round; }
    const home = homeOf(h);
    s.things = [...home.low.lie, ...home.high.lie].map(([x, y], k) => {
      const l = s.taken[k] ? null : lootAt(h.plan, k, s.round, !g.explorer, !!g.royale, g.level);
      if (!l) return null;
      const z = k < SPOTS ? KERB : UPSTAIRS;
      if (l.what === 'clothes') { g.clothes.put(x / 100, y / 100, undefined, {indoors: true, z}); return g.clothes.list[g.clothes.list.length - 1]; }
      const t = {kind: l.what, weapon: l.gun, amount: l.amount, x: x / 100, y: y / 100, z, indoors: true};
      g.things.push(t);
      return t;
    });
  }
  update(dt) {
    const g = this.game, p = g.player;
    // Doors open for everybody on foot and close again.
    const walkers = [];
    const add = o => { if (!o.dead && !o.down && (o.z || 0) < 1.7 && Math.abs(o.x - p.x) < 60 && Math.abs(o.y - p.y) < 60) walkers.push(o); };
    if (!p.car) add(p);
    g.everyMachine.forEach(add);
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
        if (far > FAR) { for (const t of s.things) if (t) t.gone = true; s.things = null; s.left = g.time; }
      } else if (far < NEAR) this.fill(h, s);
    }
    if (!this.told && !p.car && !p.dead && this.at(p.x, p.y, 3.5)) { this.told = true; g.say(g.explorer ? 'THE HOUSES ARE OPEN: CLOTHES INSIDE' : 'THE HOUSES ARE OPEN: SUPPLIES INSIDE', 3); }
  }
}
