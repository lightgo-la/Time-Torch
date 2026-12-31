// Everything solid as rectangles: the walls of the maze and the houses, trunks and posts of the city.
// Sliding along them, bullets and lines of sight.
import {CELL, WALL, WALL_HEIGHT, Rng, barriers} from './rules.mjs';
import {COVER} from './data.mjs';
import {cityPlan, KERB, SOUTH, SIDE} from './city.mjs';
import {STOREY, paneAt} from './houses.mjs';

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
export const APRON = {x0: -16, x1: 0, y: 18}; // the paved ground between the last street and the gate
const X0 = SOUTH - 12, Y0 = -SIDE - 12, NONE = [];

/** Trees in the green around a maze. */
export function parkTrees(maze) {
  const r = new Rng(4711 + maze.size), out = [], half = maze.size * CELL / 2, far = maze.size * CELL, count = 60 + maze.size * 2;
  for (let k = 0; k < count; ++k) {
    const x = -14 + r.unit() * (far + 36), y = (r.unit() * 2 - 1) * (SIDE - 4), size = 0.9 + 0.55 * r.unit(), turn = r.unit() * 6.28, tone = 0.8 + 0.5 * r.unit(), kind = r.range(3);
    if (x < far + 4 && Math.abs(y) < Math.max(half, APRON.y) + 4) continue;
    out.push({x, y, z: 0, size, turn, tone, kind});
  }
  return out;
}

export class Walls {
  constructor(maze) {
    this.north = maze.size * CELL + 24;
    this.nx = Math.ceil((this.north + 12 - X0) / CELL);
    this.ny = Math.ceil(-2 * Y0 / CELL);
    this.grid = new Array(this.nx * this.ny).fill(NONE);
    this.list = []; // of the maze; the city has its own list
    this.sides = new Map(); // its walls between two posts, which can break (breach.mjs)
    this.shown = (n, level) => level < 2; // which floors of a house are there; the others are only painted behind their windows (indoors.mjs)
    this.trees = parkTrees(maze);
    const half = CELL / 2, w = WALL / 2;
    const box = (x, y, sx, sy, h = WALL_HEIGHT, kind = 'wall') => { const b = {x0: x - sx, x1: x + sx, y0: y - sy, y1: y + sy, h, kind}; this.list.push(b); this.add(b); return b; };
    /** d: the side of the cell; what the wall is one of and where its middle is. */
    const side = (c, d, x, y) => { const along = d & 1, b = along ? box(x, y, half, w) : box(x, y, w, half); b.maze = {c, d, x, y, side: along, outer: maze.step(c, d) < 0}; this.sides.set(`${c}:${d}`, b); };
    for (let c = 0; c < maze.open.length; ++c) {
      const x = maze.x(c), y = maze.y(c);
      if (!maze.isOpen(c, 0)) side(c, 0, x + half, y);
      if (!maze.isOpen(c, 1)) side(c, 1, x, y + half);
      if (maze.i(c) === 0 && !maze.isOpen(c, 2)) side(c, 2, x - half, y);
      if (maze.j(c) === 0 && !maze.isOpen(c, 3)) side(c, 3, x, y - half);
    }
    for (let i = 0; i <= maze.size; ++i) for (let j = 0; j <= maze.size; ++j) box(i * CELL, maze.minY + j * CELL, w, w);
    // Low walls to hide behind.
    this.barriers = barriers(maze);
    for (const b of this.barriers) { const [long, deep, high] = COVER.barrier; box(b.x, b.y, (b.alongX ? long : deep) / 2, (b.alongX ? deep : long) / 2, high, 'barrier'); }
    for (const s of [-1, 1]) {
      box(0, s * (half + 0.4), 0.4, 0.4, WALL_HEIGHT + 1.4, 'pillar');
      box(-0.7, s * 0.9, 0.11, 0.11, 0.95, 'bollard');
    }
    // A low wall on both sides of the ground in front of the gate.
    const A = APRON, mid = (A.x0 + A.x1) / 2 + 0.5, long = (A.x1 - A.x0) / 2 - 0.5, edge = maze.size * CELL / 2;
    for (const s of [-1, 1]) {
      box(mid, s * A.y, long, 0.25, 0.9, 'kerb');
      if (edge < A.y) box(0, s * (edge + A.y) / 2, 0.25, (A.y - edge) / 2, 0.9, 'kerb');
    }
    for (const b of cityPlan().solids) this.add(b);
    for (const t of this.trees) { const q = 0.18 * t.size; this.add({x0: t.x - q, x1: t.x + q, y0: t.y - q, y1: t.y + q, h: 3, kind: 'post'}); }
  }
  add(b) {
    for (let i = this.ci(b.x0 - 0.6); i <= this.ci(b.x1 + 0.6); ++i) for (let j = this.cj(b.y0 - 0.6); j <= this.cj(b.y1 + 0.6); ++j) {
      const k = i * this.ny + j;
      if (this.grid[k] === NONE) this.grid[k] = [b]; else this.grid[k].push(b);
    }
  }
  /** Takes solids away again. */
  remove(list) {
    const gone = new Set(list), cells = new Set();
    for (const b of list) for (let i = this.ci(b.x0 - 0.6); i <= this.ci(b.x1 + 0.6); ++i) for (let j = this.cj(b.y0 - 0.6); j <= this.cj(b.y1 + 0.6); ++j) cells.add(i * this.ny + j);
    for (const k of cells) this.grid[k] = this.grid[k].filter(b => !gone.has(b));
  }
  ci(x) { return clamp(Math.floor((x - X0) / CELL), 0, this.nx - 1); }
  cj(y) { return clamp(Math.floor((y - Y0) / CELL), 0, this.ny - 1); }
  near(x, y) { return this.grid[this.ci(x) * this.ny + this.cj(y)]; }

  /** Moves a round body and slides along what it touches. The hedge around the world holds everybody. What is over the head or below the knee does not count. */
  move(o, dx, dy, r) {
    const feet = o.foot ?? o.z ?? 0, head = Math.max(feet, o.z ?? 0) + 1.7, knee = feet + 0.45, over = (o.z ?? 0) + 0.45;
    const steps = Math.max(1, Math.ceil(Math.hypot(dx, dy) / (r * 0.7)));
    for (let s = 0; s < steps; ++s) {
      o.x = clamp(o.x + dx / steps, SOUTH + 1, this.north - 1);
      o.y = clamp(o.y + dy / steps, -SIDE + 1, SIDE - 1);
      for (let pass = 0; pass < 2; ++pass) for (const b of this.near(o.x, o.y)) {
        if (b.low > head || b.h < (b.kind === 'rim' || b.kind === 'rail' ? over : knee) || b.kind === 'steps' || b.kind === 'house') continue; // a jump leads over the edge of a roof and over the railing of the stairs
        const px = clamp(o.x, b.x0, b.x1), py = clamp(o.y, b.y0, b.y1), ex = o.x - px, ey = o.y - py, d = Math.hypot(ex, ey);
        if (d >= r) continue;
        if (d > 1e-6) { o.x = px + ex / d * r; o.y = py + ey / d * r; continue; }
        const out = [o.x - b.x0, b.x1 - o.x, o.y - b.y0, b.y1 - o.y], k = out.indexOf(Math.min(...out));
        if (k === 0) o.x = b.x0 - r; else if (k === 1) o.x = b.x1 + r; else if (k === 2) o.y = b.y0 - r; else o.y = b.y1 + r;
      }
    }
  }

  /** How high the feet of a round body can get before the head touches what is above it: the wood over a door. */
  room(x, y, feet, r) {
    let most = Infinity;
    for (const b of this.near(x, y)) if (b.low > feet + 1.7 && Math.hypot(x - clamp(x, b.x0, b.x1), y - clamp(y, b.y0, b.y1)) < r) most = Math.min(most, b.low - 1.75);
    return Math.max(most, feet);
  }

  /** The window through which a ray goes that meets the wall b of a house at a, or null. It has to come out of the same one. */
  window(b, x, y, z, dx, dy, dz, a, axis) {
    const {plan, n, side} = b.glass;
    if (axis !== side) return null;
    const c = axis ? dy : dx, end = ((c > 0 ? (axis ? b.y1 : b.x1) : (axis ? b.y0 : b.x0)) - (axis ? y : x)) / c;
    const at = t => { const up = (z + dz * t - KERB) * 100, level = Math.floor(up / STOREY); return [level, paneAt(plan, level, side, axis ? (x + dx * t) * 100 - plan.x : (y + dy * t) * 100 - plan.y, up - level * STOREY)]; };
    const [level, pane] = at(a), [other, last] = at(end);
    return pane < 0 || pane !== last || level !== other || !this.shown(n, level) ? null : {n, side, sign: b.glass.sign, way: Math.sign(c), level, pane, t: a, x: x + dx * a, y: y + dy * a, z: z + dz * a};
  }
  /** First wall or floor on a ray: {t, n: [x, y, z], b: its box, if it is none of the ground}; t = max and n = null when nothing is hit. Windows are open for it, except for the camera (thin = false). panes: a list for those it goes through. */
  ray(x, y, z, dx, dy, dz, max, thin = true, panes = null) {
    let t = max, n = null, met = null;
    if (dz < 0 && -z / dz < t) { t = -z / dz; n = [0, 0, 1]; }
    const flat = Math.hypot(dx, dy), stride = 0.5 / Math.max(flat, 1e-6);
    let last = null;
    // Walls also stand in the lists of cells 0.6 m away, so short steps miss none.
    for (let at = 0; at <= t + stride; at += stride) {
      const q = Math.min(at, t), list = this.near(x + dx * q, y + dy * q);
      if (list === last) { if (flat < 1e-6) break; continue; }
      last = list;
      for (const b of list) {
        if ((!thin && b.kind === 'post') || b.kind === 'house') continue;
        const low = b.low || 0;
        let a = 0, e = t, axis = -1, sign = 0;
        if (Math.abs(dx) < 1e-9) { if (x < b.x0 || x > b.x1) continue; } else {
          const t0 = ((dx > 0 ? b.x0 : b.x1) - x) / dx, t1 = ((dx > 0 ? b.x1 : b.x0) - x) / dx;
          if (t0 > a) { a = t0; axis = 0; sign = dx > 0 ? -1 : 1; }
          if (t1 < e) e = t1;
        }
        if (Math.abs(dy) < 1e-9) { if (y < b.y0 || y > b.y1) continue; } else {
          const t0 = ((dy > 0 ? b.y0 : b.y1) - y) / dy, t1 = ((dy > 0 ? b.y1 : b.y0) - y) / dy;
          if (t0 > a) { a = t0; axis = 1; sign = dy > 0 ? -1 : 1; }
          if (t1 < e) e = t1;
        }
        if (Math.abs(dz) < 1e-9) { if (z < low || z > b.h) continue; } else {
          const t0 = ((dz > 0 ? low : b.h) - z) / dz, t1 = ((dz > 0 ? b.h : low) - z) / dz;
          if (t0 > a) { a = t0; axis = 2; sign = dz > 0 ? -1 : 1; }
          if (t1 < e) e = t1;
        }
        if (axis >= 0 && a <= e && a < t) {
          const open = thin && b.glass ? this.window(b, x, y, z, dx, dy, dz, a, axis) : null;
          if (!open) { t = a; n = [0, 0, 0]; n[axis] = sign; met = b; } else if (panes && !panes.some(q => q.n === open.n && q.side === open.side && q.sign === open.sign && q.pane === open.pane && q.level === open.level)) panes.push(open);
        }
      }
      if (flat < 1e-6) break;
    }
    if (panes) for (let k = panes.length - 1; k >= 0; --k) if (panes[k].t > t) panes.splice(k, 1); // behind the wall that was hit
    return {t, n, b: met};
  }
  sees(ax, ay, az, bx, by, bz) {
    const dx = bx - ax, dy = by - ay, dz = bz - az, l = Math.hypot(dx, dy, dz) || 1;
    return this.ray(ax, ay, az, dx / l, dy / l, dz / l, l).t >= l - 1e-6;
  }
}

/** Where a ray enters a standing body (a cylinder), or Infinity. */
export function rayBody(x, y, z, dx, dy, dz, b, radius, height) {
  z -= b.z || 0;
  const ex = x - b.x, ey = y - b.y, a = dx * dx + dy * dy, h = ex * dx + ey * dy, c = ex * ex + ey * ey - radius * radius, q = h * h - a * c;
  if (a < 1e-9) return c < 0 && dz < 0 && z > height ? z - height : Infinity; // straight down
  if (q < 0) return Infinity;
  if (c < 0 && z >= 0 && z <= height) return 0.001; // starts inside
  const t = (-h - Math.sqrt(q)) / a, top = z + dz * t;
  if (t > 0 && top >= 0 && top <= height) return t;
  // From above, through the top of the head.
  const down = dz < 0 && top > height ? (height - z) / dz : 0;
  return down > 0 && down <= (-h + Math.sqrt(q)) / a ? down : Infinity;
}

/** A random direction in a cone around a unit vector. */
export function cone(dx, dy, dz, degrees) {
  const s = Math.tan(degrees * Math.PI / 180) * Math.sqrt(Math.random()), a = Math.random() * 2 * Math.PI, l = Math.hypot(dx, dy) || 1e-6;
  const u = Math.cos(a) * s, v = Math.sin(a) * s;
  const ox = dx - dy / l * u - dx * dz / l * v, oy = dy + dx / l * u - dy * dz / l * v, oz = dz + l * v, n = Math.hypot(ox, oy, oz);
  return [ox / n, oy / n, oz / n];
}
