// Clothing items that lie around: where they are, who takes them and what is put down again. As in TTStoryDirector.cpp.
import {ITEMS, ROYALE, WARDROBE} from './data.mjs';
import {CX, groundAt} from './city.mjs';
import {cornerLine} from './royale.mjs';

const FOUND = 4, any = n => Math.floor(Math.random() * n);
/** Slot and choice of an item. */
export const placeOf = id => { for (let slot = 0; slot < WARDROBE.length; ++slot) { const choice = WARDROBE[slot].choices.findIndex(c => c.need[0] === FOUND && c.need[1] === id); if (choice >= 0) return {slot, choice}; } return null; };
/** Which item is put down next: one that is neither owned nor lying around, else any that is not owned, else any. */
export function nextItem(found, lying, roll) {
  const all = Array.from({length: ITEMS.count}, (_, k) => k);
  for (const not of [[...found, ...lying], [...found], []]) { const left = all.filter(k => !not.includes(k)); if (left.length) return left[roll % left.length]; }
  return 0;
}

export class Clothes {
  constructor(game, found = []) { Object.assign(this, {game, found: new Set(found), list: [], wait: 0, first: true, laid: 0}); }
  choose() { return nextItem(this.found, this.list.map(c => c.id), any(1e6)); }
  /** held: the player has just put it there and has to step away before it can be taken again. */
  put(x, y, id = this.choose(), more = {}) { this.list.push({id, x, y, z: groundAt(x, y), ...more}); }
  /** One lies in every maze, away from what the player has to find. */
  inMaze() {
    const g = this.game, m = g.maze;
    this.list = this.list.filter(c => !c.maze);
    for (let n = 0; n < 40; ++n) {
      const c = any(m.open.length), x = m.x(c), y = m.y(c);
      if (c === m.box || c === m.entrance || g.things.some(t => Math.hypot(t.x - x, t.y - y) < 1)) continue;
      this.put(x, y, undefined, {maze: true});
      break;
    }
  }
  /** One machine in a few carries one. */
  maybe(x, y, z) { if (any(ITEMS.machine) === 0) this.put(x - 0.9, y, undefined, {until: this.game.time + 120, ...(z > 1.7 ? {z} : {})}); }
  /** Keeps the streets supplied: the first ones near the player, later ones out of sight. */
  supply(dt) {
    if ((this.wait -= dt) > 0) return;
    this.wait = 15;
    const g = this.game, p = g.player, count = () => this.list.filter(c => c.street).length;
    for (let n = 0; n < 400 && count() < ITEMS.city; ++n) {
      const x = cornerLine(any(ROYALE.corners)) / 100 + CX, y = cornerLine(any(ROYALE.corners)) / 100, far = Math.hypot(x - p.x, y - p.y), near = this.first && count() < 3;
      if (far < (near ? 6 : 60) || (near && far > 90 && n < 200) || [...g.things, ...this.list].some(t => Math.hypot(t.x - x, t.y - y) < 3)) continue;
      this.put(x, y, undefined, {street: true});
      if (!this.first) break; // one after the other
    }
    this.first = false;
  }
  step(dt, walks) {
    const g = this.game, p = g.player;
    this.supply(dt);
    for (const c of this.list) {
      const far = Math.hypot(c.x - p.x, c.y - p.y);
      if (c.until && g.time > c.until) c.gone = true;
      if (c.held && far > 2.2) c.held = false;
      if (c.gone || c.held || !walks || far > 1.15 || Math.abs(c.z - p.z) > 1.7) continue;
      c.gone = true;
      this.found.add(c.id);
      g.learn.note('taken');
      g.tell('clothes', {id: c.id});
      g.tell('pickup');
    }
    if (this.list.some(c => c.gone)) this.list = this.list.filter(c => !c.gone);
  }
  /** Where something is put down: in front of the feet, or right here when there is a wall. */
  place(face = this.game.player.face, fan = [0, 0.6, -0.6, 1.2, -1.2]) {
    // Several in a row do not lie in each other.
    const g = this.game, p = g.player, a = face + fan[this.laid++ % fan.length], x = p.x + Math.cos(a) * 1.6, y = p.y + Math.sin(a) * 1.6, free = g.walls.sees(p.x, p.y, 1.2 + p.z, x, y, 1.2 + p.z);
    const at = free ? {x: p.x + Math.cos(a) * 1.2, y: p.y + Math.sin(a) * 1.2} : {x: p.x, y: p.y};
    return {...at, z: p.z > 1.7 ? g.indoors.floor(p.x, p.y, p.z) : groundAt(at.x, at.y)};
  }
  putDown(id, face, fan) {
    const {x, y, z} = this.place(face, fan);
    this.found.delete(id);
    this.put(x, y, id, {held: true, z});
    this.game.tell('dropped');
  }
}
