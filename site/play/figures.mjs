// Figures and things of one picture: people and machines from bodies.mjs, meshes from shapes.mjs, and small things made of round blocks.
// A frame is 12 numbers: the three axes and the place. Figures look along x, their right hand is at +y, z is up.

import {pose, skin} from './bodies.mjs';
import {WARDROBE} from './data.mjs';
import {placeOf} from './clothes.mjs';
import {wearSize} from './shapes.mjs';
import {greyed, row} from './faces.mjs';

// ---- meshes ------------------------------------------------------------------------------------

/** A round body: rings of [height, radius along x, radius along y], closed at both ends. */
function lathe(rings, sides = 18) {
  const pos = [], nrm = [], idx = [];
  rings.forEach(([z, rx, ry = rx], k) => {
    const a = rings[Math.max(0, k - 1)], b = rings[Math.min(rings.length - 1, k + 1)], dz = b[0] - a[0], dr = (b[1] + (b[2] ?? b[1]) - a[1] - (a[2] ?? a[1])) / 2;
    for (let s = 0; s <= sides; ++s) {
      const t = s / sides * 2 * Math.PI, c = Math.cos(t), d = Math.sin(t);
      pos.push(c * rx, d * ry, z);
      const n = [c * Math.abs(dz) * ry, d * Math.abs(dz) * rx, -dr * Math.sign(dz || 1) * Math.max(rx, ry)], l = Math.hypot(...n);
      if (l > 1e-7) nrm.push(n[0] / l, n[1] / l, n[2] / l); else nrm.push(0, 0, k ? Math.sign(dz || 1) : -Math.sign(dz || 1));
    }
  });
  const w = sides + 1;
  for (let k = 0; k + 1 < rings.length; ++k) for (let s = 0; s < sides; ++s) idx.push(k * w + s, k * w + s + 1, (k + 1) * w + s, k * w + s + 1, (k + 1) * w + s + 1, (k + 1) * w + s);
  return {pos, nrm, idx};
}
function ball(sides, rings) {
  const list = [];
  for (let k = 0; k <= rings; ++k) { const a = k / rings * Math.PI; list.push([-Math.cos(a) / 2, Math.sin(a) / 2]); }
  const m = lathe(list, sides);
  for (let k = 0; k < m.pos.length; k += 3) {
    const [x, y, z] = m.pos.slice(k, k + 3), l = Math.hypot(x, y, z) || 1;
    for (let i = 0; i < 3; ++i) m.nrm[k + i] = m.pos[k + i] / l;
  }
  return m;
}
/** A cube with broken edges. */
function block(e = 0.08) {
  const pos = [], nrm = [], idx = [], h = 0.5, i = h - e;
  const face = points => {
    const [a, b, c] = points, u = b.map((v, k) => v - a[k]), v = c.map((w, k) => w - a[k]);
    let n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
    const l = Math.hypot(...n), mid = [0, 1, 2].map(k => points.reduce((s, p) => s + p[k], 0)), s = n[0] * mid[0] + n[1] * mid[1] + n[2] * mid[2] < 0 ? -1 : 1, at = pos.length / 3;
    n = n.map(x => x / l * s);
    for (const p of points) { pos.push(...p); nrm.push(...n); }
    for (let k = 2; k < points.length; ++k) idx.push(at, at + k - 1, at + k);
  };
  const put = (axis, a, b, c) => { const p = [0, 0, 0]; p[axis] = a; p[(axis + 1) % 3] = b; p[(axis + 2) % 3] = c; return p; };
  for (let x = 0; x < 3; ++x) for (const s of [-1, 1]) {
    face([put(x, s * h, -i, -i), put(x, s * h, i, -i), put(x, s * h, i, i), put(x, s * h, -i, i)]);
    for (const t of [-1, 1]) face([put(x, s * h, t * i, -i), put(x, s * h, t * i, i), put(x, s * i, t * h, i), put(x, s * i, t * h, -i)]);
  }
  for (const x of [-1, 1]) for (const y of [-1, 1]) for (const z of [-1, 1]) face([[x * h, y * i, z * i], [x * i, y * h, z * i], [x * i, y * i, z * h]]);
  return {pos, nrm, idx};
}

/** Flat quads and triangles, seen from both sides. */
function plates(faces) {
  const pos = [], nrm = [], idx = [];
  for (const [n, ...points] of faces) { const l = Math.hypot(...n), at = pos.length / 3; for (const p of points) { pos.push(...p); nrm.push(...n.map(v => v / l)); } for (let k = 2; k < points.length; ++k) idx.push(at, at + k - 1, at + k); }
  return {pos, nrm, idx};
}
function slopes() {
  const h = 0.5, t = [0, 0, 1];
  return plates([[[2, 0, 1], [h, -h, 0], [h, h, 0], t], [[-2, 0, 1], [-h, -h, 0], [-h, h, 0], t], [[0, 2, 1], [-h, h, 0], [h, h, 0], t], [[0, -2, 1], [-h, -h, 0], [h, -h, 0], t], [[0, 0, -1], [-h, -h, 0], [h, -h, 0], [h, h, 0], [-h, h, 0]]]);
}
/** A container: folded walls, corner posts, doors at one end. */
function ribs() {
  const out = [], h = 0.5, n = 26, wave = [0.5, 0.5, 0.478, 0.478];
  const face = (a, b, c, d) => { const u = b.map((v, k) => v - a[k]), v = d.map((w, k) => w - a[k]), q = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]], m = [0, 1, 2].map(k => a[k] + b[k] + c[k] + d[k]), s = q[0] * m[0] + q[1] * m[1] + q[2] * m[2] < 0 ? -1 : 1; out.push([q.map(v => v * s), a, b, c, d]); };
  for (let i = 0; i < n; ++i) for (const s of [-1, 1]) {
    const x0 = -h + i / n, x1 = -h + (i + 1) / n, y0 = s * wave[i % 4], y1 = s * wave[(i + 1) % 4];
    face([x0, y0, -0.46], [x1, y1, -0.46], [x1, y1, 0.46], [x0, y0, 0.46]);
  }
  for (const s of [-1, 1]) for (const z of [-1, 1]) face([-h, s * h, z * 0.5], [h, s * h, z * 0.5], [h, s * h, z * 0.455], [-h, s * h, z * 0.455]);
  for (const s of [-1, 1]) { face([s * h, -h, -h], [s * h, h, -h], [s * h, h, h], [s * h, -h, h]); face([-h, -h, s * h], [h, -h, s * h], [h, h, s * h], [-h, h, s * h]); }
  return plates(out);
}

export const MESHES = {
  box: block(),
  ball: ball(20, 14),
  rod: lathe([[-0.5, 0], [-0.5, 0.46], [-0.47, 0.5], [0.47, 0.5], [0.5, 0.46], [0.5, 0]], 20),
  // Shapes of the landmarks (TTMap::Parts). The feet of cone and pyramid are at 0, the others have their middle there.
  cone: lathe([[0, 0], [0, 0.5], [1, 0.004]], 24),
  pyramid: slopes(),
  container: ribs()
};

// ---- frames ------------------------------------------------------------------------------------

export const frame = (x, y, z, yaw = 0, size = 1) => { const c = Math.cos(yaw) * size, s = Math.sin(yaw) * size; return [c, s, 0, -s, c, 0, 0, 0, size, x, y, z]; };
const at = (f, x, y, z) => [f[0] * x + f[3] * y + f[6] * z + f[9], f[1] * x + f[4] * y + f[7] * z + f[10], f[2] * x + f[5] * y + f[8] * z + f[11]];
const move = (f, x, y, z) => [...f.slice(0, 9), ...at(f, x, y, z)];
/** Tilts up (the nose of x towards z). */
const tilt = (f, a) => { const c = Math.cos(a), s = Math.sin(a), o = f.slice(); for (let k = 0; k < 3; ++k) { o[k] = f[k] * c + f[6 + k] * s; o[6 + k] = f[6 + k] * c - f[k] * s; } return o; };
const twist = (f, a) => { const c = Math.cos(a), s = Math.sin(a), o = f.slice(); for (let k = 0; k < 3; ++k) { o[k] = f[k] * c + f[3 + k] * s; o[3 + k] = f[3 + k] * c - f[k] * s; } return o; };
const roll = (f, a) => { const c = Math.cos(a), s = Math.sin(a), o = f.slice(); for (let k = 0; k < 3; ++k) { o[3 + k] = f[3 + k] * c + f[6 + k] * s; o[6 + k] = f[6 + k] * c - f[3 + k] * s; } return o; };

/** Collects the instances of a picture. */
export class Scene {
  constructor() { this.lists = Object.fromEntries(Object.keys(MESHES).map(k => [k, {data: new Float32Array(20 * 64), n: 0}])); }
  clear() { for (const k in this.lists) this.lists[k].n = 0; }
  put(mesh, f, x, y, z, sx, sy, sz, color, rough = 0.7, glow = NONE, metal = 0) {
    const l = this.lists[mesh];
    if ((l.n + 1) * 20 > l.data.length) { const d = new Float32Array(l.data.length * 2); d.set(l.data); l.data = d; }
    const d = l.data, o = l.n++ * 20;
    for (let k = 0; k < 3; ++k) {
      d[o + k] = f[k] * sx; d[o + 4 + k] = f[3 + k] * sy; d[o + 8 + k] = f[6 + k] * sz;
      d[o + 3 + 4 * k] = f[k] * x + f[3 + k] * y + f[6 + k] * z + f[9 + k];
      d[o + 12 + k] = color[k]; d[o + 16 + k] = glow[k];
    }
    d[o + 15] = rough; d[o + 19] = metal;
  }
  /** A straight beam between two points. */
  line(a, b, thick, color, glow) {
    const z = [a[0] - b[0], a[1] - b[1], a[2] - b[2]], l = Math.hypot(...z) || 1e-3;
    for (let k = 0; k < 3; ++k) z[k] /= l;
    let y = [-z[1] * z[0], 1 - z[1] * z[1], -z[1] * z[2]];
    const m = Math.hypot(...y) || 1;
    y = y.map(v => v / m);
    const x = [y[1] * z[2] - y[2] * z[1], y[2] * z[0] - y[0] * z[2], y[0] * z[1] - y[1] * z[0]];
    this.put('box', [...x, ...y, ...z, ...a], 0, 0, -l / 2, thick, thick, l, color, 0.5, glow);
  }
}
const NONE = [0, 0, 0];

// ---- instances of the meshes in shapes.mjs -----------------------------------------------------

/** Cars, trees, weapons: 12 numbers for the frame, a colour and a state for each. */
export class Props {
  clear_ = null; // another list like this one, for what one looks through
  constructor(names) { this.lists = Object.fromEntries(names.map(k => [k, {data: new Float32Array(16 * 16), n: 0}])); }
  clear() { for (const k in this.lists) this.lists[k].n = 0; }
  room(l) { if ((l.n + 1) * 16 > l.data.length) { const d = new Float32Array(l.data.length * 2); d.set(l.data); l.data = d; } return l.n++ * 16; }
  put(name, f, tint = WHITE, state = 0) { const l = this.lists[name], o = this.room(l); l.data.set(made(f, tint, state), o); }
  /** A row that was prepared with made(). */
  add(name, row) { const l = this.lists[name], o = this.room(l); l.data.set(row, o); }
}
const WHITE = [1, 1, 1];
export const made = (f, tint = WHITE, state = 0) => [f[0], f[1], f[2], f[9], f[3], f[4], f[5], f[10], f[6], f[7], f[8], f[11], tint[0], tint[1], tint[2], state];

// ---- people and machines -----------------------------------------------------------------------

const NOBODY = row(null);
export const ROW = 58, ROWS = 128; // texels for a body, bodies in a picture
const KINDS = ['woman', 'man', 'machine'];
/** Bodies of one picture: their bones go into a texture, a row for each, sorted by mesh. */
export class Crowd {
  constructor() { this.data = new Float32Array(ROW * 4 * ROWS); this.list = []; this.groups = []; this.n = 0; }
  clear() { this.list.length = 0; }
  get full() { return this.list.length >= ROWS; }
  /** colors: six times four numbers, see BODY_FS. far: the simple mesh is enough. face: seven times four from row() in faces.mjs. cut: of the hair, or what a machine has in front. */
  add(kind, far, place, bones, colors, face, cut = 0) { if (this.list.length < ROWS) this.list.push({key: KINDS.indexOf(kind) * 2 + (far ? 1 : 0), cut, place, bones, colors, face}); }
  finish() {
    this.list.sort((a, b) => a.key - b.key || a.cut - b.cut);
    this.groups = [];
    this.n = this.list.length;
    this.list.forEach((b, k) => {
      const at = k * ROW * 4;
      skin(this.data, at, b.place, b.bones);
      this.data.set(b.colors, at + 180);
      this.data.set(b.face || NOBODY, at + 204);
      // Bodies and faces go together by kind, hair and helmets by their cut as well.
      for (const cut of [undefined, b.cut]) {
        const last = this.groups.findLast(g => (g.cut === undefined) === (cut === undefined));
        if (last && last.key === b.key && last.cut === cut) ++last.n; else this.groups.push({key: b.key, cut, kind: KINDS[b.key >> 1], far: b.key & 1, first: k, n: 1});
      }
    });
  }
}
const inside = (p, b) => { // frame b in the frame p
  const o = [];
  for (let k = 0; k < 9; k += 3) for (let i = 0; i < 3; ++i) o.push(p[i] * b[k] + p[3 + i] * b[k + 1] + p[6 + i] * b[k + 2]);
  o.push(...at(p, b[9], b[10], b[11]));
  return o;
};
/** paint: 8 = the metal in this colour, 16 = dark metal with glowing cracks. */
const held = (props, f, j, gun, tint = WHITE, paint = 0, empty = false) => {
  if (!j.gun) return;
  const g = twist(tilt(move(f, ...j.gun.at), j.gun.pitch), j.gun.yaw);
  props.put('gun' + gun, g, tint, paint);
  if (gun === 5 && !empty) props.put('rocket', move(g, 0.34, 0, 0.11));
};
/** Falls on the back while down goes from 0 to 1. */
const fallen = (f, down) => down ? move(tilt(f, Math.min(1, down) * 1.5), 0.0, 0, 0.13 * Math.min(1, down)) : f;

/** The player, a woman or a man, in the clothes from dress() in wardrobe.mjs. */
/** On another world people wear space suits, whatever they have on below: white, with a stripe in the colour of their own shirt. Machines and the dead do without. */
const SUIT = [0.60, 0.60, 0.625], SHELL = [0.52, 0.52, 0.55], PUFF = 0.024;
export const suitOf = (own, cop = false) => cop ? [0.03, 0.07, 0.42] : Math.max(...own) > 0.12 ? own : own.map(v => 0.14 + v * 2);
function drawSuit(crowd, props, f, j, o, woman, stripe, skin, hair) {
  const h = o.head || {};
  crowd.add(woman ? 'woman' : 'man', o.far, f, j.bones, [...SUIT, 32, ...SHELL, 0, ...hair, PUFF, ...skin, 0, ...stripe, 0, 0, 0, 0, 0], h.row, woman ? 5 : 1);
  const head = move(inside(f, j.bones[2]), -0.01, 0, -1.60), chest = move(inside(f, j.bones[1]), 0, 0, -1.12);
  props.put('wearSpaceHelmet', head, stripe);
  if (!o.far2) { props.put('wearSpacePack', chest, stripe); props.put('wearSpaceChest', chest, stripe); if (props.clear_) props.clear_.put('wearSpaceVisor', head, [1, 1, 1]); }
}
export function drawPlayer(s, crowd, props, f, o) {
  f = o.ride ? f : o.flat ? move(tilt(f, (o.slope || 0) * o.flat), (o.slide || 0) * o.flat, 0, 0) : fallen(f, o.down); // who lies already does not fall
  const j = pose(o), c = o.look, h = o.head || {};
  if (o.space) drawSuit(crowd, props, f, j, o, !o.man, suitOf(c.shirt), c.skin, c.hair);
  else crowd.add(o.man ? 'man' : 'woman', o.far, f, j.bones, [...c.shirt, c.wears, ...c.pants, c.gloves, ...c.hair, 0, ...c.skin, 0, ...c.trim, c.glow, c.piping, c.shoes, 0, 0], h.row, h.cut);
  if (!o.space) for (const w of c.worn) if (!w.head || !o.helmet) props.put(w.mesh, w.head ? move(inside(f, j.bones[2]), -0.01, 0, -1.60) : move(inside(f, j.bones[1]), 0, 0, -1.12), w.color);
  if (o.helmet && !o.space) props.put('wearRideHelmet', move(inside(f, j.bones[2]), -0.01, 0, -1.60), o.helmet);
  if (c.cap && !o.space && !o.helmet) props.put('cap', move(inside(f, j.bones[2]), 0.0, 0, 0.098), c.cap, 8);
  if (!o.down && !o.ride) held(props, f, j, o.gun, c.gun || WHITE, c.gun ? c.gunGlow ? 16 : 8 : 0, o.empty);
  if (o.torch > 0.02) { // the burning hour glass in the left hand
    const g = o.torch * (o.calm ? 2 : 3), h = move(f, ...j.left);
    s.put('ball', h, 0.05, 0, 0.09, 0.085, 0.085, 0.08, [1, 0.6, 0.2], 0.4, [1.1 * g, 0.6 * g, 0.18 * g]);
    s.put('ball', h, 0.05, 0, 0.155, 0.085, 0.085, 0.08, [1, 0.6, 0.2], 0.4, [0.7 * g, 0.36 * g, 0.1 * g]);
    for (const z of [0.045, 0.2]) s.put('rod', h, 0.05, 0, z, 0.1, 0.1, 0.014, [0.5, 0.3, 0.08], 0.3, NONE, 0.8);
  }
}
/** A passer-by or an officer (Person in traffic.mjs). */
export function drawPerson(s, crowd, props, f, o, p) {
  if (!o.ride) f = fallen(f, o.down);
  const j = pose(o), wears = p.cop ? 2 : p.cut ?? (p.open ? 1 : 0), h = o.head || {}, hair = h.face ? greyed(p.hair, h.face) : p.hair;
  if (o.space) drawSuit(crowd, props, f, j, o, p.woman, suitOf(p.shirt, p.cop), p.skin, hair);
  else crowd.add(p.woman ? 'woman' : 'man', o.far, f, j.bones, [...p.shirt, wears, ...p.pants, 0, ...hair, 0, ...p.skin, 0, 0, 0, 0, 0, 0, 0, 0, 0], h.row, h.cut);
  if (p.cop && !o.far2 && !o.space) props.put('cap', move(inside(f, j.bones[2]), 0.0, 0, 0.098), [0.02, 0.035, 0.11]);
  if (o.helmet && !o.space) props.put('wearRideHelmet', move(inside(f, j.bones[2]), -0.01, 0, -1.60), o.helmet);
  if (p.cap && !o.far2 && !o.space && !o.helmet) props.put('cap', move(inside(f, j.bones[2]), 0.0, 0, 0.098), p.cap, 8);
  if (p.worn && !o.far2) for (const w of p.worn) if ((!o.space || w.mesh === 'wearGuitar') && !(o.helmet && w.head)) props.put(w.mesh, w.head ? move(inside(f, j.bones[2]), -0.01, 0, -1.60) : move(inside(f, j.bones[1]), 0, 0, -1.12), w.color);
  if (o.gun >= 0 && !o.down) held(props, f, j, o.gun);
  if (o.phone && !o.far) s.put('box', inside(f, j.bones[14]), 0.02, -0.02, -0.07, 0.012, 0.07, 0.14, [0.02, 0.02, 0.025], 0.2);
}

const CLOTHES = [[0.20, 0.20, 0.19], [0.10, 0.13, 0.12], [0.24, 0.15, 0.11], [0.09, 0.11, 0.17], [0.26, 0.24, 0.17], [0.13, 0.08, 0.09]];
/** A zombie: a person without colour whose eyes glow, red when it hunts. o.look (0 to 1) chooses the clothes. */
export function drawZombie(s, crowd, props, f, o) {
  const kind = o.type || 0, skin = kind === 5 ? [0.42, 0.44, 0.52] : kind === 6 ? [0.20, 0.42, 0.12] : kind === 7 ? [0.38, 0.40, 0.16] : [0.27, 0.32, 0.23];
  const h = o.head || {}, n = Math.floor(o.look * 997), pale = 0.75 + 0.3 * (n % 7) / 6, still = Math.sin((o.time || 0) * 0.9 + n);
  f = fallen(f, (o.off || 0) * 2.4);
  const j = pose({...o, gun: -1, nod: 0.16 + 0.05 * still, turn: 0.18 * Math.sin((o.time || 0) * 0.6 + n * 2)});
  crowd.add(n % 2 ? 'woman' : 'man', o.far, f, j.bones, [...CLOTHES[n % 6], n % 5 === 0 ? 1 : 0, ...CLOTHES[(n + 2) % 6].map(v => v * 0.5), 0, 0.07, 0.065, 0.055, 0, ...skin.map(v => v * pale), o.off ? 0.6 : o.hunting ? 2 : 1, 0, 0, 0, 0, 0, 0, 0, 0], h.row, h.cut);
}

export const GLOWS = [[0.06, 0.62, 1], [1, 0.36, 0.02], [0.1, 1, 0.28], [0.62, 0.1, 1], [1, 0.68, 0.14], [1, 0.14, 0.62], [0.78, 0.92, 0.04], [0.05, 0.95, 0.85], [0.9, 1, 0.95]]; // the light tells the weapon
const PLATES = [[0.60, 0.62, 0.65], [0.63, 0.59, 0.54], [0.55, 0.61, 0.56], [0.58, 0.55, 0.64], [0.030, 0.029, 0.031], [0.17, 0.19, 0.17], [0.44, 0.37, 0.19], [0.27, 0.31, 0.37], [0.90, 0.90, 0.88]], TRIMS = [[0.045, 0.07, 0.11], [0.11, 0.05, 0.02], [0.03, 0.09, 0.05], [0.07, 0.03, 0.11], [0.75, 0.47, 0.10], [0.09, 0.02, 0.05], [0.07, 0.08, 0.02], [0.03, 0.09, 0.09], [0.10, 0.42, 0.24]], GOLD = [0.95, 0.60, 0.14];
/** A guard machine. o.type as in ROBBERS; off is 0 to 1 after it went down. */
export function drawMachine(s, crowd, props, f, o) {
  const boss = o.type === 4, off = o.off || 0, power = off ? Math.max(0, 0.5 - off * 2) : 1, eye = off ? GLOWS[o.type].map(v => 0.02 + v * 2.5 * power) : o.hunting ? [7, 0.25, 0.1] : GLOWS[o.type].map(v => v * 4);
  f = fallen(f, off * 2.4);
  const j = pose(o);
  crowd.add('machine', o.far, f, j.bones, [...PLATES[o.type], 0, ...TRIMS[o.type], o.flash ? 1 : 0, 0, 0, 0, 0, 0, 0, 0, 0, ...GLOWS[o.type].map(v => v * 3.4 * power), 0, ...eye, boss ? 1 : 0], o.head?.row, o.head?.cut);
  if (boss) { // the crown
    const h = inside(f, j.bones[2]);
    for (let k = 0; k < 7; ++k) { const a = (k - 3) * 0.62, r = roll(tilt(twist(move(h, -0.004, 0, 0.145), a), -0.16), 0); s.put('box', r, 0.094, 0, 0.03, 0.014, 0.036, k % 2 ? 0.05 : 0.08, GOLD, 0.25, [0.16, 0.085, 0.01], 0.9); }
  }
  const chest = move(inside(f, j.bones[1]), 0, 0, -1.12), glow = GLOWS[o.type].map(v => v * 5 * power);
  if (o.type === 8) for (const x of [0.175, -0.2]) { s.put('box', chest, x, 0, 1.3, 0.02, 0.15, 0.05, [0.05, 0.5, 0.2], 0.4, [0.1, 1.6 * power, 0.5]); s.put('box', chest, x, 0, 1.3, 0.02, 0.05, 0.15, [0.05, 0.5, 0.2], 0.4, [0.1, 1.6 * power, 0.5]); }
  if (o.type === 6) for (let k = 0; k < 4; ++k) s.put('ball', chest, 0.165, -0.13 + 0.087 * k, 1.12 + 0.075 * k, 0.034, 0.034, 0.042, [0.10, 0.13, 0.05], 0.5); // what it throws
  if (o.type === 5) s.put('box', move(inside(f, j.bones[2]), 0, 0, 0), 0.10, -0.07, 0.10, 0.14, 0.05, 0.05, [0.05, 0.05, 0.05], 0.5, glow.map(v => v * 0.25));
  if (o.shield > 0 && !off) { // it is held out in front, and glows less the weaker it is
    const g = move(f, 0.5, 0.06, (o.low ? 0.72 : 1.02)), weak = [0.05 + 6 * (1 - o.shield), 5 * o.shield, 4.4 * o.shield], hit = o.struck || 0;
    s.put('box', g, 0, 0, 0, 0.035, 0.74, 1.22, [0.10 + hit * 0.5, 0.12 + hit * 0.5, 0.15 + hit * 0.5], 0.35);
    s.put('box', g, 0.022, 0, 0.30, 0.012, 0.5, 0.09, [0.02, 0.05, 0.06], 0.1);
    for (const y of [-0.345, 0.345]) s.put('box', g, 0.02, y, 0, 0.014, 0.03, 1.12, [0.05, 0.05, 0.05], 0.4, weak);
    s.put('box', g, 0.02, 0, -0.18, 0.014, 0.3, 0.03, [0.05, 0.05, 0.05], 0.4, weak);
  }
  if (!off) held(props, f, j, o.gun);
}

// ---- things ------------------------------------------------------------------------------------

const COIN = ['.#.#..', '####..', '.#..#.', '.#..#.', '.###..', '.#..#.', '.#..#.', '####..', '.#.#..'];
/** share: 0 for a whole coin, else the number of a piece (1 to 3). */
export function drawCoin(s, f, size, share = 0) {
  const flat = tilt(f, Math.PI / 2), glow = [0.75, 0.40, 0.06];
  if (!share) {
    s.put('rod', flat, 0, 0, 0, size, size, size * 0.12, GOLD, 0.25, glow, 0.9);
    COIN.forEach((row, r) => [...row].forEach((c, k) => { if (c === '#') for (const side of [-1, 1]) s.put('box', f, side * size * 0.07, (k - 2.4) * size * 0.1 * side, (4 - r) * size * 0.075, size * 0.02, size * 0.1, size * 0.078, [1, 0.95, 0.8], 0.4, [2.2, 1.7, 0.9]); }));
  } else for (let k = 0; k < 5; ++k) {
    const a = (share - 1) * 2.094 + k * 0.4 + 0.25;
    s.put('box', roll(f, a), 0, 0, size * 0.27, size * 0.12, size * 0.26, size * 0.42, GOLD, 0.25, glow, 0.9);
  }
}
export function drawCase(s, f, locked) {
  s.put('box', f, 0, 0, 0.2, 0.62, 0.95, 0.4, [0.32, 0.19, 0.04], 0.35, NONE, 0.8);
  for (const y of [-0.34, 0.34]) s.put('box', f, 0, y, 0.2, 0.65, 0.07, 0.43, GOLD, 0.3, [0.2, 0.1, 0.01], 0.9);
  const g = locked ? [5, 0.25, 0.08] : [3.4, 2.1, 0.5];
  s.put('box', f, -0.325, 0, 0.27, 0.03, 0.2, 0.09, [0.05, 0.05, 0.05], 0.4, g);
  s.put('box', f, 0.325, 0, 0.27, 0.03, 0.2, 0.09, [0.05, 0.05, 0.05], 0.4, g);
}
export function drawThing(s, props, t, time) {
  const f = frame(t.x, t.y, (t.z || 0) + 0.62 + Math.sin(time * 2.2 + t.x) * 0.06, time * 1.4 + t.y);
  if (t.kind === 'key') {
    s.put('box', f, 0, 0, 0.35, 0.03, 0.46, 0.3, GOLD, 0.25, [1.1, 0.62, 0.1], 0.8);
    for (const side of [-1, 1]) { s.put('box', f, side * 0.018, 0, 0.42, 0.01, 0.4, 0.05, [0.05, 0.04, 0.03], 0.5); s.put('box', f, side * 0.018, -0.12, 0.3, 0.01, 0.09, 0.07, [0.2, 0.2, 0.2], 0.3, [0.3, 1.6, 2.6]); }
  } else if (t.kind === 'piece') drawCoin(s, move(f, 0, 0, 0.35), 0.62, 1 + (Math.abs(Math.round(t.x + t.y)) % 3));
  else if (t.kind === 'health') {
    s.put('box', f, 0, 0, 0, 0.2, 0.38, 0.28, [0.85, 0.85, 0.82], 0.5, [0.1, 0.1, 0.1]);
    for (const side of [-1, 1]) { s.put('box', f, side * 0.1, 0, 0, 0.012, 0.2, 0.06, [0.7, 0.04, 0.03], 0.5, [1.4, 0.08, 0.05]); s.put('box', f, side * 0.1, 0, 0, 0.012, 0.06, 0.2, [0.7, 0.04, 0.03], 0.5, [1.4, 0.08, 0.05]); }
  } else if (t.kind === 'page') { // a sheet of music
    s.put('box', f, 0, 0, 0.2, 0.012, 0.3, 0.42, [0.86, 0.82, 0.7], 0.8, [0.3, 0.28, 0.22]);
    for (const side of [-1, 1]) for (let k = 0; k < 4; ++k) { s.put('box', f, side * 0.007, 0, 0.32 - k * 0.09, 0.003, 0.24, 0.012, [0.04, 0.04, 0.05], 0.8); s.put('box', f, side * 0.008, -0.08 + 0.05 * ((k * 3) % 4), 0.335 - k * 0.09, 0.004, 0.03, 0.03, [0.04, 0.04, 0.05], 0.8); }
  } else if (t.kind === 'torch') { // the Time Torch
    const u = tilt(move(f, 0, 0, 0.12), 0.35), glow = 2.4 + 0.5 * Math.sin(time * 9);
    s.put('rod', u, 0, 0, -0.05, 0.028, 0.028, 0.5, [0.2, 0.11, 0.05], 0.7);
    s.put('rod', u, 0, 0, 0.22, 0.05, 0.05, 0.1, GOLD, 0.3, [0.5, 0.3, 0.05], 0.8);
    s.put('ball', u, 0, 0, 0.34, 0.075, 0.075, 0.13, [1, 0.5, 0.08], 0.4, [glow, glow * 0.45, glow * 0.06]);
  } else if (t.kind === 'lantern') { // an old lantern that somebody has lit
    const g = frame(t.x, t.y, t.z || 0, 0.4), glow = 2 + 0.3 * Math.sin(time * 7);
    s.put('box', g, 0, 0, 0.03, 0.2, 0.2, 0.05, [0.08, 0.08, 0.09], 0.4, NONE, 0.6);
    s.put('box', g, 0, 0, 0.19, 0.13, 0.13, 0.24, [1, 0.62, 0.2], 0.4, [glow, glow * 0.55, glow * 0.12]);
    for (const [x, y] of [[-1, -1], [-1, 1], [1, -1], [1, 1]]) s.put('rod', g, x * 0.08, y * 0.08, 0.19, 0.01, 0.01, 0.28, [0.08, 0.08, 0.09], 0.4, NONE, 0.6);
    s.put('box', g, 0, 0, 0.35, 0.21, 0.21, 0.04, [0.08, 0.08, 0.09], 0.4, NONE, 0.6);
    s.put('rod', g, 0, 0, 0.42, 0.012, 0.012, 0.1, [0.08, 0.08, 0.09], 0.4, NONE, 0.6);
  } else if (t.kind === 'tape') { // a small recorder with a cassette that still turns
    const g = frame(t.x, t.y, t.z || 0, t.n * 1.3), red = [0.42, 0.06, 0.05];
    s.put('box', g, 0, 0, 0.05, 0.2, 0.34, 0.1, red, 0.35);
    s.put('box', g, 0, 0, 0.105, 0.17, 0.31, 0.012, [0.5, 0.48, 0.44], 0.3, NONE, 0.8);
    s.put('box', g, -0.02, 0, 0.113, 0.1, 0.17, 0.01, [0.03, 0.03, 0.035], 0.15, [0.05, 0.03, 0.02]);
    for (const side of [-1, 1]) for (let k = 0; k < 3; ++k) { const a = time * 2.4 + k * 2.094; s.put('box', g, -0.02 + Math.cos(a) * 0.014, side * 0.042 + Math.sin(a) * 0.014, 0.12, 0.012, 0.012, 0.006, [0.85, 0.82, 0.74], 0.5, [0.3, 0.28, 0.22]); }
    for (let k = 0; k < 5; ++k) s.put('box', g, 0.07, -0.1 + k * 0.05, 0.118, 0.028, 0.036, 0.018, k === 3 ? [0.75, 0.1, 0.06] : [0.12, 0.12, 0.13], 0.4);
    s.put('box', g, -0.115, 0, 0.13, 0.014, 0.3, 0.02, [0.12, 0.12, 0.13], 0.4);
    for (const side of [-1, 1]) s.put('box', g, -0.105, side * 0.15, 0.1, 0.02, 0.02, 0.07, [0.12, 0.12, 0.13], 0.4);
    const lit = time % 1.2 < 0.6 ? 5 : 0.8;
    s.put('ball', g, 0.03, 0.12, 0.116, 0.012, 0.012, 0.012, [0.3, 0.02, 0.02], 0.4, [lit, lit * 0.1, lit * 0.06]);
  } else if (t.kind === 'hand') { // the hand of a large clock
    s.put('box', f, 0, 0, 0.12, 0.02, 0.06, 0.62, GOLD, 0.25, [0.9, 0.5, 0.08], 0.9);
    s.put('box', f, 0, 0, 0.36, 0.021, 0.15, 0.08, GOLD, 0.25, [0.9, 0.5, 0.08], 0.9);
    s.put('ball', f, 0, 0, -0.16, 0.03, 0.09, 0.09, GOLD, 0.25, [0.9, 0.5, 0.08], 0.9);
  } else if (t.kind === 'card') { // a key card, as in the vaults
    s.put('box', f, 0, 0, 0.12, 0.03, 0.34, 0.22, [0.06, 0.07, 0.09], 0.35, NONE, 0.6);
    s.put('box', f, 0, 0, 0.17, 0.034, 0.35, 0.03, [0.05, 0.3, 0.4], 0.4, [0.2, 1.5, 2]);
    s.put('box', f, 0, -0.09, 0.08, 0.036, 0.08, 0.07, GOLD, 0.25, [0.5, 0.3, 0.05], 0.9);
    for (let k = 0; k < 3; ++k) s.put('box', f, 0, 0.07, 0.1 - k * 0.03, 0.035, 0.11, 0.014, [0.05, 0.3, 0.4], 0.4, [0.12, 0.9, 1.2]);
  } else if (t.kind === 'cup') { // somebody has put down a cup of tea: it stands on the floor, and it steams
    const g = frame(t.x, t.y, t.z || 0, 0.7), white = [0.82, 0.8, 0.74];
    s.put('rod', g, 0, 0, 0.012, 0.11, 0.11, 0.02, white, 0.3);
    s.put('rod', g, 0, 0, 0.075, 0.06, 0.06, 0.11, white, 0.25);
    s.put('rod', g, 0, 0, 0.128, 0.052, 0.052, 0.008, [0.35, 0.13, 0.03], 0.15, [0.12, 0.04, 0.01]);
    s.put('box', g, 0, 0.075, 0.08, 0.014, 0.045, 0.055, white, 0.3);
    for (let k = 0; k < 4; ++k) { const up = (time * 0.35 + k / 4) % 1, r = 0.012 + 0.02 * up; s.put('ball', g, Math.sin(time + k * 2) * 0.02, Math.cos(time * 0.8 + k) * 0.02, 0.15 + 0.3 * up, r, r, r * 1.8, [0.7, 0.7, 0.7], 1, [0.5 * (1 - up), 0.5 * (1 - up), 0.5 * (1 - up)]); }
  } else if (t.kind === 'photo') { // a photo in a frame: two people, a tall and a small one, and a window
    s.put('box', f, 0, 0, 0.15, 0.024, 0.4, 0.32, [0.12, 0.06, 0.03], 0.4);
    for (const side of [-1, 1]) {
      s.put('box', f, side * 0.013, 0, 0.15, 0.004, 0.34, 0.26, [0.62, 0.56, 0.44], 0.6, [0.2, 0.17, 0.12]);
      s.put('box', f, side * 0.016, 0.09, 0.2, 0.004, 0.09, 0.11, [0.8, 0.78, 0.66], 0.5, [0.5, 0.42, 0.24]);
      for (const [y, h] of [[-0.08, 0.17], [-0.01, 0.1]]) { s.put('box', f, side * 0.017, y, 0.02 + h / 2, 0.004, 0.05, h, [0.16, 0.1, 0.08], 0.7); s.put('ball', f, side * 0.017, y, 0.04 + h, 0.006, 0.022, 0.026, [0.3, 0.2, 0.14], 0.7); }
    }
  } else if (t.kind === 'clock') { // a clock from a wall that still runs
    s.put('ball', f, 0, 0, 0.16, 0.05, 0.23, 0.23, [0.05, 0.05, 0.06], 0.4, NONE, 0.6);
    for (const side of [-1, 1]) {
      s.put('ball', f, side * 0.03, 0, 0.16, 0.03, 0.2, 0.2, [0.86, 0.85, 0.8], 0.5, [0.4, 0.38, 0.32]);
      for (const [turn, long, wide] of [[1.186, 0.1, 0.02], [0.233, 0.15, 0.014], [time / 30 % 2, 0.16, 0.006]]) for (let k = 1; k < 7; ++k) { const r = long * k / 6; s.put('box', f, side * 0.062, -side * Math.sin(turn * Math.PI) * r, 0.16 + Math.cos(turn * Math.PI) * r, 0.004, wide, wide * 1.6, [0.03, 0.03, 0.03], 0.5); }
    }
  } else if (t.kind === 'beacon') { // a transmitter with an aerial
    const g = frame(t.x, t.y, t.z || 0), lit = time % 0.8 < 0.15 ? 9 : 0.6;
    s.put('box', g, 0, 0, 0.14, 0.24, 0.36, 0.26, [0.06, 0.07, 0.08], 0.5, NONE, 0.5);
    s.put('rod', g, 0, 0.12, 0.62, 0.02, 0.02, 0.8, [0.3, 0.3, 0.32], 0.3, NONE, 0.9);
    s.put('ball', g, 0, 0.12, 1.04, 0.045, 0.045, 0.045, [0.3, 0.02, 0.02], 0.4, [lit, lit * 0.08, lit * 0.04]);
    s.put('box', g, 0.122, -0.06, 0.17, 0.01, 0.16, 0.08, [0.02, 0.1, 0.05], 0.3, [0.1, 1.4, 0.4]);
  } else if (t.kind === 'bomb') { // an alarm clock between two cartridges of light
    const g = frame(t.x, t.y, t.z || 0, 0.6), lit = time % 1 < 0.5 ? 5 : 1.2;
    for (const y of [-0.17, 0.17]) s.put('rod', g, 0, y, 0.24, 0.11, 0.11, 0.42, [0.25, 0.12, 0.03], 0.4, [0.7, 0.3, 0.04], 0.6);
    s.put('box', g, 0, 0, 0.24, 0.12, 0.5, 0.05, [0.05, 0.05, 0.05], 0.5);
    s.put('ball', g, 0.02, 0, 0.32, 0.1, 0.15, 0.15, GOLD, 0.3, [0.3, 0.17, 0.03], 0.9);
    s.put('ball', g, 0.1, 0, 0.32, 0.04, 0.11, 0.11, [0.85, 0.82, 0.7], 0.5, [0.8, 0.75, 0.6]);
    const a = time * 2 * Math.PI / 4;
    s.put('box', g, 0.145, Math.sin(a) * 0.04, 0.32 + Math.cos(a) * 0.04, 0.012, 0.02, 0.09, [0.02, 0.02, 0.02], 0.5);
    s.put('ball', g, 0, 0, 0.5, 0.035, 0.035, 0.035, [0.3, 0.02, 0.02], 0.4, [lit, lit * 0.1, lit * 0.05]);
  } else if (t.kind === 'good') { // something for the bag, in the order of BAG.goods
    const u = move(f, 0, 0, 0.1), dim = c => c.map(v => v * 0.16);
    const rod = (z, r, h, c, y = 0) => s.put('rod', u, 0, y, z, r, r, h, c, 0.5, dim(c));
    if (t.good === 1) { // a sandwich
      rod(-0.07, 0.17, 0.07, [0.6, 0.33, 0.12]); rod(-0.01, 0.175, 0.04, [0.5, 0.12, 0.08]); rod(0.03, 0.19, 0.03, [0.25, 0.55, 0.16]);
      s.put('ball', u, 0, 0, 0.045, 0.17, 0.17, 0.1, [0.72, 0.42, 0.16], 0.6, dim([0.72, 0.42, 0.16]));
    } else if (t.good === 2) { // a bottle of pills
      rod(0, 0.095, 0.26, [0.75, 0.24, 0.04]); rod(0, 0.098, 0.13, [0.88, 0.86, 0.8]); rod(0.16, 0.07, 0.07, [0.85, 0.86, 0.9]);
    } else if (t.good === 3) { // a paper cup
      rod(-0.09, 0.075, 0.12, [0.88, 0.86, 0.8]); rod(0.03, 0.09, 0.14, [0.36, 0.2, 0.09]); rod(0.12, 0.1, 0.05, [0.88, 0.86, 0.8]); rod(0.16, 0.108, 0.035, [0.06, 0.38, 0.24]);
    } else if (t.good === 4) { // an orange with its leaf
      s.put('ball', u, 0, 0, 0, 0.15, 0.15, 0.15, [0.95, 0.45, 0.05], 0.5, dim([0.95, 0.45, 0.05]));
      s.put('rod', u, 0, 0, 0.17, 0.012, 0.012, 0.06, [0.25, 0.15, 0.06], 0.7); s.put('ball', u, 0, 0.06, 0.19, 0.03, 0.07, 0.012, [0.16, 0.5, 0.12], 0.6, dim([0.16, 0.5, 0.12]));
    } else { // an oil can with its spout
      const brass = [0.72, 0.45, 0.1];
      s.put('rod', u, 0, 0, 0, 0.15, 0.15, 0.2, brass, 0.3, dim(brass), 0.8); s.put('rod', u, 0, 0, 0.13, 0.09, 0.09, 0.08, brass, 0.3, dim(brass), 0.8); s.put('rod', u, 0, 0, 0.19, 0.045, 0.045, 0.06, [0.2, 0.12, 0.03], 0.5);
      s.put('rod', tilt(move(u, 0.19, 0, 0.1), 0.6), 0, 0, 0, 0.018, 0.018, 0.24, brass, 0.3, dim(brass), 0.8);
      s.put('ball', u, 0, 0, 0, 0.158, 0.158, 0.05, [1, 0.5, 0.08], 0.4, [1.6, 0.7, 0.1]);
    }
  } else if (t.kind === 'cash') { // two bundles of notes and a few coins
    for (const [z, a] of [[0, 0], [0.09, 0.3]]) {
      const g = twist(move(f, 0, 0, z), a);
      s.put('box', g, 0, 0, 0, 0.17, 0.36, 0.075, [0.2, 0.42, 0.22], 0.8, [0.03, 0.12, 0.04]);
      s.put('box', g, 0, 0, 0, 0.18, 0.06, 0.083, [0.8, 0.76, 0.62], 0.7, [0.1, 0.09, 0.06]);
    }
    for (const [x, y, z] of [[0.02, 0.1, 0.15], [-0.03, 0.06, 0.17], [0.04, -0.1, 0.15]]) s.put('box', f, x, y, z, 0.05, 0.05, 0.012, GOLD, 0.25, [0.5, 0.3, 0.05], 0.8);
  } else {
    const c = [[0.4, 0.4, 0.42], [0.1, 0.32, 0.85], [0.85, 0.4, 0.05], [0.18, 0.55, 0.14], [0.5, 0.52, 0.1], [0.6, 0.08, 0.05], [0.34, 0.12, 0.62]][t.weapon];
    s.put('box', f, 0, 0, -0.08, 0.22, 0.34, 0.18, c, 0.5, c.map(v => v * 0.5), 0.2);
    s.put('box', f, 0, 0, 0.02, 0.24, 0.36, 0.035, [0.06, 0.06, 0.06], 0.5);
    props.put('gun' + t.weapon, move(twist(f, Math.PI / 2), -0.08, 0, 0.16));
  }
}
/** A clothing item that lies in the street or in a vault. */
export function drawClothes(props, c, time) {
  const {slot, choice} = placeOf(c.id), w = WARDROBE[slot].choices[choice], {middle, size} = SIZES[w.shape] ||= wearSize(w.shape);
  props.put('wear' + w.shape, move(frame(c.x, c.y, c.z + 0.62 + Math.sin(time * 2.2 + c.x) * 0.08, time * 1.4 + c.y, size), -middle[0], -middle[1], -middle[2]), w.color);
}
const SIZES = {};
/** The same frame with everything in it larger or smaller. */
const grow = (f, k) => f.map((v, i) => i < 9 ? v * k : v);
export const put = {move, tilt, twist, roll, grow};
