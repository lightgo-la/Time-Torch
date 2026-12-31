// Walls that break: the fronts of all houses and the walls of the maze. The first part is a port of TTBreachLogic.h (cm), the second
// one is TTBreach.cpp: which walls have holes, who goes through them and when they are whole again. Metres there.
import {BREACH, LEVELS, SHOUTS, STEPS, WALLS, WEAPONS} from './data.mjs';
import {ALWAYS, floorAt} from './indoors.mjs';
import {KERB, cityPlan, groundAt} from './city.mjs';
import {CEILING, STOREY, WALL as THICK, glassOf, paneOf, lowFloors, partOf} from './houses.mjs';
import {CELL, WALL, WALL_HEIGHT} from './rules.mjs';

// ---- the rules ------------------------------------------------------------------------------------

export const PILLAR = 60, ROWS = 3, WALK_ROWS = 2, COLUMNS = 3;
const PANEL = 120, ROW_AT = [0, 113, 227, CEILING], HIGH = 420, HALF = 190; // of a wall between two posts of the maze
export const columnsOf = wide => Math.max(1, Math.floor((wide - 2 * PILLAR) / PANEL + 0.5));
/** The panel at a place of a front: along from its middle, up from the floor. {column, row} or null. */
export function housePanelAt(wide, along, up) {
  const half = wide * 0.5 - PILLAR;
  if (Math.abs(along) >= half || up < 0 || up >= CEILING) return null;
  const n = columnsOf(wide);
  return {column: Math.min(n - 1, Math.floor((along + half) / (2 * half / n))), row: up < ROW_AT[1] ? 0 : up < ROW_AT[2] ? 1 : 2};
}
export function houseRect(wide, {column, row}) {
  const half = wide * 0.5 - PILLAR, w = 2 * half / columnsOf(wide);
  return {a0: -half + column * w, a1: -half + (column + 1) * w, z0: ROW_AT[row], z1: ROW_AT[row + 1]};
}
export function mazePanelAt(along, up) {
  if (Math.abs(along) >= HALF || up < 0 || up >= HIGH) return null;
  return {column: Math.min(COLUMNS - 1, Math.floor((along + HALF) / (2 * HALF / COLUMNS))), row: Math.min(ROWS - 1, Math.floor(up / (HIGH / ROWS)))};
}
export function mazeRect({column, row}) {
  const w = 2 * HALF / COLUMNS;
  return {a0: -HALF + column * w, a1: -HALF + (column + 1) * w, z0: row * (HIGH / ROWS), z1: (row + 1) * (HIGH / ROWS)};
}
/** Where one walks through a wall with a hole in this column: from its middle. */
export const gapAlong = column => (column - (COLUMNS - 1) * 0.5) * 2 * HALF / COLUMNS;
/** Damage to a panel that is so far from the middle of the blast, cm. */
export function blastOnWall(weapon, distance) {
  const reach = BREACH.reach[weapon] * 100;
  return distance >= reach ? 0 : WEAPONS[weapon].damage * BREACH.share[weapon] * (1 - (distance / reach) * (distance / reach));
}
/** 0 whole, 1 cracked, 2 about to fall, 3 gone. */
export const stage = left => left <= 0 ? 3 : left < 0.34 ? 2 : left < 0.67 ? 1 : 0;
/** What is left of a part around holes: below, above and on both sides of each. */
export function rest(part, holes) {
  let now = [part];
  for (const q of holes) {
    const next = [];
    for (const p of now) {
      const a0 = Math.max(p.a0, q.a0), a1 = Math.min(p.a1, q.a1), z0 = Math.max(p.z0, q.z0), z1 = Math.min(p.z1, q.z1);
      if (!(a1 > a0 && z1 > z0)) { next.push(p); continue; }
      for (const r of [{a0: p.a0, a1: p.a1, z0: p.z0, z1: z0}, {a0: p.a0, a1: p.a1, z0: z1, z1: p.z1}, {a0: p.a0, a1: a0, z0, z1}, {a0: a1, a1: p.a1, z0, z1}]) if (r.a1 - r.a0 > 0.5 && r.z1 - r.z0 > 0.5) next.push(r);
    }
    now = next;
  }
  return now;
}

// ---- in the game ----------------------------------------------------------------------------------

const FRONTS = ['plaster', 'glass', 'brick', 'concrete'], TIERS = ['hedge', 'brick', 'stone', 'steel', 'obsidian'];
const FAR = 62, AROUND = 2; // so far away houses are whole again; so many floors around a hole are there
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));

/**
 * Every wall that was hit is a face: {key, maze or house, side: 0 looks along x, 1 along y, sign, top: the narrow part of a tower, wide, full: health of a panel,
 * soft, material, hurt: what is left of each panel, holes: [{level, column, row, a0, a1, z0, z1}] in cm from the middle and from the foot, whole and solids: its boxes}.
 */
export class Breaches {
  constructor(game) { Object.assign(this, {game, version: 0, faces: new Map(), peeked: null, wait: 0, said: false}); }
  /** The walls of another maze; all boxes are new. */
  open() {
    this.open0 = this.game.maze.open.slice();
    this.faces.clear();
    this.peeked = null;
    ++this.version;
  }
  get tier() { return Math.floor(this.game.level * WALLS.length / LEVELS.length); }

  // ---- which wall ------------------------------------------------------------------------------

  /** The face a box belongs to, or null. */
  faceOf(b) {
    if (b.maze) {
      const w = b.maze, key = `m${w.c}:${w.d}`, known = this.faces.get(key);
      if (known) return known;
      const wall = this.game.walls.sides.get(`${w.c}:${w.d}`), t = this.tier;
      return {key, maze: w, side: w.side, x: w.x, y: w.y, foot: 0, thick: WALL, wide: CELL * 100, full: BREACH.maze[t] * (w.outer ? BREACH.outer : 1), soft: BREACH.mazeSoft[t], material: TIERS[t], hurt: new Map(), holes: [], gaps: [], whole: [wall], solids: [wall], last: 0};
    }
    if (!b.glass) return null;
    const {plan, n, side, sign, top} = b.glass, key = `h${n}:${side}:${sign}:${top ? 1 : 0}`, known = this.faces.get(key);
    if (known) return known;
    const house = cityPlan().houses[n], part = partOf(plan, top ? plan.floors : 0), whole = house.fronts.filter(s => s.glass.side === side && s.glass.sign === sign && s.glass.top === top), k = plan.style || 0;
    return {key, house, plan, side, sign, top, x: plan.x / 100, y: plan.y / 100, foot: KERB, thick: THICK / 100, out: (side ? part.sy : part.sx) / 200, wide: side ? part.sx : part.sy, full: BREACH.house[k], soft: BREACH.houseSoft[k], material: FRONTS[k], hurt: new Map(), holes: [], whole, solids: whole, last: 0};
  }
  /** The panel at a place of a face: {level, column, row}, or null: corners, posts and the edges of floors stay. */
  panelAt(f, x, y, z) {
    const along = (f.side ? x - f.x : y - f.y) * 100, up = Math.max(0, (z - f.foot) * 100);
    if (f.maze) { const p = mazePanelAt(along, up); return p && {level: 0, ...p}; }
    const low = lowFloors(f.plan.floors), level = clamp(Math.floor(up / STOREY), f.top ? low : 0, (f.top ? f.plan.floors : low) - 1), p = housePanelAt(f.wide, along, up - level * STOREY);
    return p && {level, ...p};
  }
  rectOf(f, p) {
    if (f.maze) return mazeRect(p);
    const r = houseRect(f.wide, p), z = p.level * STOREY;
    return {...r, z0: r.z0 + z, z1: r.z1 + z};
  }
  /** Where a rectangle of a face is in the world: {x0, x1, y0, y1, z0, z1}, as thick as the wall. */
  boxOf(f, r) {
    const [n0, n1] = f.maze ? [-f.thick / 2, f.thick / 2] : f.sign > 0 ? [f.out - f.thick, f.out] : [-f.out, f.thick - f.out], z = [f.foot + r.z0 / 100, f.foot + r.z1 / 100];
    return f.side ? {x0: f.x + r.a0 / 100, x1: f.x + r.a1 / 100, y0: f.y + n0, y1: f.y + n1, z0: z[0], z1: z[1]} : {x0: f.x + n0, x1: f.x + n1, y0: f.y + r.a0 / 100, y1: f.y + r.a1 / 100, z0: z[0], z1: z[1]};
  }
  material(b) { return b && (b.maze ? TIERS[this.tier] : b.glass ? b.glass.plan.base ? 'steel' : FRONTS[b.glass.plan.style || 0] : undefined); }

  // ---- damage ----------------------------------------------------------------------------------

  /** A bullet has met the box b at a place; n: where the wall looks. Returns the face if it can break there. */
  shot(b, [x, y, z], n, weapon, damage) {
    const f = b && this.faceOf(b), p = f && this.panelAt(f, x, y, z);
    if (!p) return null;
    f.fell = this.harm(f, p, damage * BREACH.share[weapon], [x, y, z], n);
    return f;
  }
  /** A bullet went through a window: the wall around it suffers as well. */
  through({n, side, sign, way, level, x, y, z}, weapon, damage) {
    const h = cityPlan().houses[n], top = level >= lowFloors(h.plan.floors), b = h.fronts.find(s => s.glass.side === side && s.glass.sign === sign && s.glass.top === top), f = b && this.faceOf(b), p = f && this.panelAt(f, x, y, z);
    if (p) this.harm(f, p, damage * BREACH.share[weapon] * BREACH.pane, [x, y, z], side ? [0, -way, 0] : [-way, 0, 0]);
  }
  harm(f, p, damage, [x, y, z], n) {
    const id = `${p.level}:${p.column}:${p.row}`, was = f.hurt.get(id) ?? 1, g = this.game;
    if (!(damage > 0) || was <= 0) return false;
    let left = was - damage / f.full;
    if (left <= 0 && f.house && p.level >= ALWAYS && !this.peek(f.house, p.level)) left = Math.min(was, 0.01); // nobody could see the room behind it
    this.faces.set(f.key, f);
    f.hurt.set(id, Math.max(0, left));
    f.last = g.time;
    const now = stage(left);
    if (now === stage(was)) return false;
    ++this.version;
    if (now < 3) { g.tell('crack', {x, y, z, n, material: f.material, stage: now}); return false; }
    const hole = {...p, ...this.rectOf(f, p)}, box = this.boxOf(f, hole);
    f.holes.push(hole);
    this.shape(f);
    if (f.house) this.panes(f, hole);
    const mid = [(box.x0 + box.x1) / 2, (box.y0 + box.y1) / 2, (box.z0 + box.z1) / 2];
    g.tell('crumble', {x: mid[0], y: mid[1], z: mid[2], n, box, material: f.material, floor: f.maze ? 0 : p.level ? floorAt(p.level) : groundAt(mid[0], mid[1])});
    this.remark(f, mid);
    return true;
  }
  /** Who says something about a wall that has just fallen: the keeper of the house or the nearest machine, and the player. */
  remark(f, [x, y]) {
    const g = this.game, p = g.player, near = o => Math.hypot(o.x - x, o.y - y);
    g.boom = {x, y, at: g.real};
    if (f.maze) {
      const m = g.closeMachines.filter(m => !m.dead && !m.zombie && m.who < 0 && m.rival === undefined && near(m) < SHOUTS.wallRange).sort((a, b) => near(a) - near(b))[0];
      if (m) g.cry(m, 'Wall');
    } else {
      const keeper = g.traffic.people.find(o => o.keeper && o.house.n === f.house.n && !o.down);
      if (keeper) g.traffic.shout(keeper, 'Wall');
    }
    if (!p.dead && !p.car && near(p) < SHOUTS.breakRange && Math.random() < SHOUTS.broke) g.tell('call', {group: 'Break', own: true});
  }
  /** Pieces of a wall lie where somebody walks: below and beside a hole. Leaves make no noise of their own. */
  rubble(x, y, z) {
    for (const f of this.faces.values()) {
      if (!f.holes.length || f.material === 'hedge' || Math.abs(x - f.x) > 20 || Math.abs(y - f.y) > 20) continue;
      const along = (f.side ? x - f.x : y - f.y) * 100, off = f.side ? y - f.y : x - f.x, up = (z - f.foot) * 100, mid = f.maze ? 0 : f.sign * (f.out - f.thick / 2);
      if (Math.abs(off - mid) < STEPS.rubble && f.holes.some(h => along > h.a0 - 60 && along < h.a1 + 60 && Math.abs(up - (f.maze ? 0 : h.level * STOREY)) < 80)) return true;
    }
    return false;
  }
  /** A grenade or a rocket has burst: every panel close by that the blast can reach. People were hurt before, behind walls that still stood. */
  blast(weapon, x, y, z, share = 1) {
    const g = this.game, reach = BREACH.reach[weapon], up = z + 0.25, met = [], own = new Map();
    if (!reach) return 0;
    /** One front has several boxes and floors: all of them mean the same face, also when it is hit for the first time. */
    const face = b => { const f = this.faceOf(b); if (!own.has(f.key)) own.set(f.key, f); return own.get(f.key); };
    const look = (f, p) => {
      if ((f.hurt.get(`${p.level}:${p.column}:${p.row}`) ?? 1) <= 0) return;
      const b = this.boxOf(f, this.rectOf(f, p)), q = [clamp(x, b.x0, b.x1), clamp(y, b.y0, b.y1), clamp(up, b.z0 + 0.02, b.z1 - 0.02)], v = [q[0] - x, q[1] - y, q[2] - up], l = Math.hypot(...v);
      if (l >= reach) return;
      if (l > 0.05) { // nothing else may be between
        const hit = g.walls.ray(x, y, up, v[0] / l, v[1] / l, v[2] / l, l);
        if (hit.n && hit.t < l - 0.3 && !f.solids.includes(hit.b)) return;
      }
      met.push([f, p, blastOnWall(weapon, l * 100) * share, q, v.map(k => -k / (l || 1))]);
    };
    const m = g.maze, i0 = Math.floor(x / CELL), j0 = Math.floor((y - m.minY) / CELL), seen = new Set();
    for (let i = i0 - 1; i <= i0 + 1; ++i) for (let j = j0 - 1; j <= j0 + 1; ++j) for (let d = 0; d < 4; ++d) {
      if (i < 0 || j < 0 || i >= m.size || j >= m.size) continue;
      const w = this.sideOf(m.cell(i, j), d);
      if (!w || seen.has(w)) continue;
      seen.add(w);
      const f = face(w);
      for (let column = 0; column < COLUMNS; ++column) for (let row = 0; row < ROWS; ++row) look(f, {level: 0, column, row});
    }
    for (const h of cityPlan().houses) {
      if (Math.abs(h.x - x) > h.sx / 2 + reach || Math.abs(h.y - y) > h.sy / 2 + reach) continue;
      const floors = [-1, 0, 1].map(k => Math.floor((up - KERB) * 100 / STOREY) + k).filter(k => k >= 0 && k < h.plan.floors);
      for (const b of h.fronts) for (const level of floors) {
        const f = face(b);
        if (f.top !== level >= lowFloors(h.plan.floors) || seen.has(f.key + level)) continue;
        seen.add(f.key + level);
        for (let column = 0; column < columnsOf(f.wide); ++column) for (let row = 0; row < ROWS; ++row) look(f, {level, column, row});
      }
    }
    return met.reduce((sum, [f, p, damage, q, n]) => sum + this.harm(f, p, damage, q, n), 0);
  }
  /** Where a bullet leaves a wall it has entered at a place, or null when something else is behind it. */
  behind(b, [x, y, z], [dx, dy, dz]) {
    let e = 1.3;
    for (const [s, d, lo, hi] of [[x, dx, b.x0, b.x1], [y, dy, b.y0, b.y1], [z, dz, b.low || 0, b.h]]) if (Math.abs(d) > 1e-9) e = Math.min(e, ((d > 0 ? hi : lo) - s) / d);
    if (e >= 1.3 || e < 0) return null; // along the wall
    const q = [x + dx * (e + 0.02), y + dy * (e + 0.02), z + dz * (e + 0.02)];
    return this.game.walls.near(q[0], q[1]).some(o => o !== b && q[0] > o.x0 && q[0] < o.x1 && q[1] > o.y0 && q[1] < o.y1 && q[2] > (o.low || 0) && q[2] < o.h) ? null : q;
  }

  // ---- holes -----------------------------------------------------------------------------------

  /** The boxes of a face: whole, or what is left around its holes. */
  shape(f) {
    const w = this.game.walls;
    w.remove(f.solids);
    f.solids = f.holes.length ? f.whole.flatMap(b => this.pieces(f, b)) : f.whole;
    for (const b of f.solids) w.add(b);
    if (f.maze) this.passage(f);
  }
  /** A box of a face in the numbers of the face, and back. */
  rectIn(f, b) { return {a0: (f.side ? b.x0 - f.x : b.y0 - f.y) * 100, a1: (f.side ? b.x1 - f.x : b.y1 - f.y) * 100, z0: b.low ? (b.low - f.foot) * 100 : 0, z1: (b.h - f.foot) * 100}; }
  pieces(f, b) {
    return rest(this.rectIn(f, b), f.holes).map(r => ({...b, low: r.z0 > 0.01 ? f.foot + r.z0 / 100 : 0, h: f.foot + r.z1 / 100,
      ...(f.side ? {x0: f.x + r.a0 / 100, x1: f.x + r.a1 / 100} : {y0: f.y + r.a0 / 100, y1: f.y + r.a1 / 100})}));
  }
  /** The windows of a front that had their glass in a hole. */
  panes(f, hole) {
    const g = this.game, {level} = hole, front = glassOf(f.plan, level, f.side), up = level * STOREY, n = f.sign * f.out;
    for (let pane = 0; pane < front.bays; ++pane) {
      const q = paneOf(f.plan, front, pane), {mid} = q;
      if (mid + q.half <= hole.a0 || mid - q.half >= hole.a1 || up + q.z1 <= hole.z0 || up + q.z0 >= hole.z1) continue;
      const key = `${f.house.n}:${f.side}:${f.sign}:${level}:${pane}`, z = floorAt(level) + (q.z0 + q.z1) / 200;
      if (!g.broken.has(key)) g.broken.set(key, {n: f.house.n, side: f.side, sign: f.sign, level, pane, x: f.x + (f.side ? mid / 100 : n), y: f.y + (f.side ? n : mid / 100), z});
    }
  }
  /** The box of the wall between a cell and the next one, or undefined. */
  sideOf(c, d) {
    const next = d > 1 ? this.game.maze.step(c, d) : -1;
    return this.game.walls.sides.get(next >= 0 ? `${next}:${d - 2}` : `${c}:${d}`);
  }
  /** Two rows of a column are gone: then the maze has another way. */
  passage(f) {
    const g = this.game, m = g.maze, has = (column, row) => f.holes.some(h => h.column === column && h.row === row), way = c => has(c, 0) && has(c, 1);
    f.gaps = [0, 1, 2].filter(way);
    if (f.gaps.length && !m.isOpen(f.maze.c, f.maze.d)) { m.carve(f.maze.c, f.maze.d); g.flowTo = g.wayTo = -1; }
    // Cars ask nobody about heights: for them the wall still stands.
    if (f.gaps.length && !f.solids.some(b => b.kind === 'bar')) { const [b] = f.whole, bar = {...b, low: 900, h: 900.1, kind: 'bar'}; f.solids = [...f.solids, bar]; g.walls.add(bar); }
  }
  /** The points of a way through the maze, from a list of its cells. Where a wall fell it leads through the hole. */
  points(cells) {
    const m = this.game.maze, out = [];
    cells.forEach((c, k) => {
      const from = k ? cells[k - 1] : -1, d = from < 0 ? -1 : [0, 1, 2, 3].find(q => m.step(from, q) === c), w = d >= 0 && this.sideOf(from, d), f = w && this.faces.get(`m${w.maze.c}:${w.maze.d}`);
      if (f && f.gaps.length) {
        const off = gapAlong(f.gaps.includes(1) ? 1 : f.gaps[0]) / 100, s = d < 2 ? 0.85 : -0.85;
        if (off) for (const q of [-s, s]) out.push(f.side ? [f.x + off, f.y + q] : [f.x + q, f.y + off]);
      }
      out.push([m.x(c), m.y(c)]);
    });
    return out;
  }

  // ---- whole again -----------------------------------------------------------------------------

  /** Holes and cracks of a face go; keep: those of floors for which it is true stay. */
  mend(f, keep = () => false) {
    const g = this.game;
    f.holes = f.holes.filter(h => keep(h.level));
    for (const id of [...f.hurt.keys()]) if (!keep(parseInt(id, 10))) f.hurt.delete(id);
    if (f.house) for (const [key, w] of g.broken) if (w.n === f.house.n && w.side === f.side && w.sign === f.sign && !keep(w.level)) g.broken.delete(key);
    this.shape(f);
    if (!f.hurt.size) this.faces.delete(f.key);
    ++this.version;
  }
  /** Time rewinds: the maze is as it was. */
  mendMaze() {
    const g = this.game;
    for (const f of [...this.faces.values()]) if (f.maze) this.mend(f);
    g.maze.open.set(this.open0);
    g.flowTo = g.wayTo = -1;
  }
  /** The rooms behind a hole high up have to be there: from the street, for one house at a time. */
  peek(house, level) {
    const g = this.game, there = g.indoors.shown(house.n, level);
    if (!there && g.indoors.home) return false; // the rooms around the player come first
    this.peeked = {house, level};
    if (!there) g.indoors.build(house, level);
    return true;
  }
  update(dt) {
    if (!this.faces.size) { this.peeked = null; return; }
    if ((this.wait -= dt) > 0) return;
    this.wait = 0.5;
    const g = this.game, p = g.player, far = h => Math.hypot(h.x - p.x, h.y - p.y);
    if (this.peeked && (far(this.peeked.house) > FAR || (g.indoors.home && g.indoors.home !== this.peeked.house))) this.peeked = null;
    const q = this.peeked;
    for (const f of [...this.faces.values()]) {
      if (!f.house) continue;
      if (far(f.house) > FAR + 8 && g.time - f.last > 8) { this.mend(f); continue; }
      const keep = level => level < ALWAYS || (q && q.house === f.house && Math.abs(level - q.level) <= AROUND) || g.indoors.shown(f.house.n, level);
      if (f.holes.some(h => !keep(h.level))) this.mend(f, keep);
    }
  }
}
