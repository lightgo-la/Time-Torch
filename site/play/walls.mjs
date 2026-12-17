// The walls of a maze as rectangles: sliding along them, bullets and lines of sight.
import {CELL, WALL, WALL_HEIGHT} from './rules.mjs';

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
export const APRON = {x0: -17, x1: 0, y: 18}; // the paved ground in front of the gate
const PAD = 5; // cells around the maze that can also hold walls

export class Walls {
  constructor(maze) {
    this.n = maze.size + 2 * PAD;
    this.minY = maze.minY;
    this.grid = Array.from({length: this.n * this.n}, () => []);
    this.list = [];
    const half = CELL / 2, w = WALL / 2;
    const box = (x, y, sx, sy, h = WALL_HEIGHT, kind = 'wall') => this.add({x0: x - sx, x1: x + sx, y0: y - sy, y1: y + sy, h, kind});
    for (let c = 0; c < maze.open.length; ++c) {
      const x = maze.x(c), y = maze.y(c);
      if (!maze.isOpen(c, 0)) box(x + half, y, w, half);
      if (!maze.isOpen(c, 1)) box(x, y + half, half, w);
      if (maze.i(c) === 0 && !maze.isOpen(c, 2)) box(x - half, y, w, half);
      if (maze.j(c) === 0 && !maze.isOpen(c, 3)) box(x, y - half, half, w);
    }
    for (let i = 0; i <= maze.size; ++i) for (let j = 0; j <= maze.size; ++j) box(i * CELL, maze.minY + j * CELL, w, w);
    for (const s of [-1, 1]) {
      box(0, s * (half + 0.4), 0.4, 0.4, WALL_HEIGHT + 1.4, 'pillar');
      box(-0.7, s * 0.9, 0.11, 0.11, 0.95, 'bollard');
    }
    // A low wall around the ground in front of the gate.
    const A = APRON, mid = (A.x0 + A.x1) / 2, long = (A.x1 - A.x0) / 2, side = maze.size * CELL / 2;
    box(A.x0, 0, 0.25, A.y, 0.9, 'kerb');
    for (const s of [-1, 1]) {
      box(mid, s * A.y, long, 0.25, 0.9, 'kerb');
      if (side < A.y) box(0, s * (side + A.y) / 2, 0.25, (A.y - side) / 2, 0.9, 'kerb');
    }
  }
  add(b) {
    this.list.push(b);
    for (let i = this.ci(b.x0 - 0.6); i <= this.ci(b.x1 + 0.6); ++i)
      for (let j = this.cj(b.y0 - 0.6); j <= this.cj(b.y1 + 0.6); ++j) this.grid[i * this.n + j].push(b);
  }
  ci(x) { return clamp(Math.floor(x / CELL) + PAD, 0, this.n - 1); }
  cj(y) { return clamp(Math.floor((y - this.minY) / CELL) + PAD, 0, this.n - 1); }
  near(x, y) { return this.grid[this.ci(x) * this.n + this.cj(y)]; }

  /** Moves a circle and slides along what is in the way. */
  move(o, dx, dy, r) {
    const steps = Math.max(1, Math.ceil(Math.hypot(dx, dy) / 0.15));
    for (let s = 0; s < steps; ++s) {
      o.x += dx / steps;
      o.y += dy / steps;
      for (let pass = 0; pass < 2; ++pass) for (const b of this.near(o.x, o.y)) {
        const px = clamp(o.x, b.x0, b.x1), py = clamp(o.y, b.y0, b.y1), ex = o.x - px, ey = o.y - py, d = Math.hypot(ex, ey);
        if (d >= r) continue;
        if (d > 1e-6) { o.x = px + ex / d * r; o.y = py + ey / d * r; continue; }
        const out = [o.x - b.x0, b.x1 - o.x, o.y - b.y0, b.y1 - o.y], k = out.indexOf(Math.min(...out));
        if (k === 0) o.x = b.x0 - r; else if (k === 1) o.x = b.x1 + r; else if (k === 2) o.y = b.y0 - r; else o.y = b.y1 + r;
      }
    }
  }

  /** First wall or floor on a ray: {t, n: [x, y, z]}; t = max and n = null when nothing is hit. */
  ray(x, y, z, dx, dy, dz, max) {
    let t = max, n = null;
    if (dz < 0 && -z / dz < t) { t = -z / dz; n = [0, 0, 1]; }
    const flat = Math.hypot(dx, dy), stride = 0.5 / Math.max(flat, 1e-6);
    let last = null;
    // Walls also stand in the lists of cells 0.6 m away, so short steps miss none.
    for (let at = 0; at <= t + stride; at += stride) {
      const q = Math.min(at, t), list = this.near(x + dx * q, y + dy * q);
      if (list === last) { if (flat < 1e-6) break; continue; }
      last = list;
      for (const b of list) {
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
        if (Math.abs(dz) < 1e-9) { if (z < 0 || z > b.h) continue; } else {
          const t0 = ((dz > 0 ? 0 : b.h) - z) / dz, t1 = ((dz > 0 ? b.h : 0) - z) / dz;
          if (t0 > a) { a = t0; axis = 2; sign = dz > 0 ? -1 : 1; }
          if (t1 < e) e = t1;
        }
        if (axis >= 0 && a <= e && a < t) { t = a; n = [0, 0, 0]; n[axis] = sign; }
      }
      if (flat < 1e-6) break;
    }
    return {t, n};
  }
  sees(ax, ay, az, bx, by, bz) {
    const dx = bx - ax, dy = by - ay, dz = bz - az, l = Math.hypot(dx, dy, dz) || 1;
    return this.ray(ax, ay, az, dx / l, dy / l, dz / l, l).t >= l - 1e-6;
  }
}

/** Where a ray enters a standing body (a cylinder), or Infinity. */
export function rayBody(x, y, z, dx, dy, dz, b, radius, height) {
  const ex = x - b.x, ey = y - b.y, a = dx * dx + dy * dy, h = ex * dx + ey * dy, c = ex * ex + ey * ey - radius * radius, q = h * h - a * c;
  if (q < 0 || a < 1e-9) return Infinity;
  if (c < 0) return z >= 0 && z <= height ? 0.001 : Infinity; // starts inside
  const t = (-h - Math.sqrt(q)) / a, top = z + dz * t;
  return t > 0 && top >= 0 && top <= height ? t : Infinity;
}

/** A random direction in a cone around a unit vector. */
export function cone(dx, dy, dz, degrees) {
  const s = Math.tan(degrees * Math.PI / 180) * Math.sqrt(Math.random()), a = Math.random() * 2 * Math.PI, l = Math.hypot(dx, dy) || 1e-6;
  const u = Math.cos(a) * s, v = Math.sin(a) * s;
  const ox = dx - dy / l * u - dx * dz / l * v, oy = dy + dx / l * u - dy * dz / l * v, oz = dz + l * v, n = Math.hypot(ox, oy, oz);
  return [ox / n, oy / n, oz / n];
}
