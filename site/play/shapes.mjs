// Cars, weapons and what stands in the streets, as meshes put together when the page loads.
// The measures come from Scripts/art/meshes.py, so they are in centimetres here and metres in the result. x is the front, y the right, z up.

/** What a surface is made of; the shader for props reads it. */
import {WEAR} from './wear.mjs';

export const OF = {matte: 0, metal: 1, glass: 2, lamp: 3, leaf: 4, wood: 5, paint: 6, tint: 7, head: 8, tail: 9, sirenL: 10, sirenR: 11, red: 12, yellow: 13, green: 14, bark: 15, blade: 16};
const DARK = [0.035, 0.037, 0.04], STEEL = [0.5, 0.5, 0.52], BLACK = [0.012, 0.012, 0.014], WOOD = [0.32, 0.17, 0.075];

const spin = (v, [rx, ry, rz]) => {
  let [x, y, z] = v, c, s;
  if (rx) { c = Math.cos(rx * Math.PI / 180); s = Math.sin(rx * Math.PI / 180); [y, z] = [y * c - z * s, y * s + z * c]; }
  if (ry) { c = Math.cos(ry * Math.PI / 180); s = Math.sin(ry * Math.PI / 180); [x, z] = [x * c - z * s, x * s + z * c]; }
  if (rz) { c = Math.cos(rz * Math.PI / 180); s = Math.sin(rz * Math.PI / 180); [x, y] = [x * c - y * s, x * s + y * c]; }
  return [x, y, z];
};
const ZERO = [0, 0, 0];

export class Model {
  pos = []; nrm = []; col = []; idx = [];
  add(p, n, color, of) { this.pos.push(p[0] / 100, p[1] / 100, p[2] / 100); this.nrm.push(...n); this.col.push(...color, of); return this.pos.length / 3 - 1; }
  /** A box with broken edges; at is its middle. */
  box(size, at, color, of = OF.matte, rot = ZERO, edge = 0) {
    const h = size.map(v => v / 2), e = Math.min(edge, ...h.map(v => v * 0.9)), put = (p, n) => this.add(spin(p, rot).map((v, k) => v + at[k]), spin(n, rot), color, of);
    const face = (points, n) => { const a = points.map(p => put(p, n)); for (let k = 2; k < a.length; ++k) this.idx.push(a[0], a[k - 1], a[k]); };
    const P = (axis, a, b, c) => { const p = [0, 0, 0]; p[axis] = a; p[(axis + 1) % 3] = b; p[(axis + 2) % 3] = c; return p; };
    for (let x = 0; x < 3; ++x) {
      const y = (x + 1) % 3, z = (x + 2) % 3, b = h[y] - e, c = h[z] - e;
      for (const s of [-1, 1]) {
        face([P(x, s * h[x], -b, -c), P(x, s * h[x], b, -c), P(x, s * h[x], b, c), P(x, s * h[x], -b, c)], P(x, s, 0, 0));
        if (e) for (const t of [-1, 1]) { const q = P(x, s * 0.7071, t * 0.7071, 0); face([P(x, s * h[x], t * b, -c), P(x, s * h[x], t * b, c), P(x, s * (h[x] - e), t * h[y], c), P(x, s * (h[x] - e), t * h[y], -c)], q); }
      }
    }
    return this;
  }
  /** A standing cylinder or cone; at is the middle of its foot. */
  cyl(r, height, at, color, of = OF.matte, {top = r, rot = ZERO, steps = 14, caps = true} = {}) {
    const slope = (r - top) / height, l = Math.hypot(1, slope), ring = [];
    for (let k = 0; k <= steps; ++k) {
      const a = k / steps * 2 * Math.PI, c = Math.cos(a), s = Math.sin(a), n = spin([c / l, s / l, slope / l], rot);
      ring.push([0, 1].map(t => this.add(spin([c * (t ? top : r), s * (t ? top : r), t * height], rot).map((v, i) => v + at[i]), n, color, of)));
    }
    for (let k = 0; k < steps; ++k) { const [a, b] = ring[k], [c, d] = ring[k + 1]; this.idx.push(a, c, b, c, d, b); }
    if (caps) for (const t of [0, 1]) {
      const R = t ? top : r;
      if (R < 0.1) continue;
      const n = spin([0, 0, t ? 1 : -1], rot), put = (x, y) => this.add(spin([x, y, t * height], rot).map((v, i) => v + at[i]), n, color, of), m = put(0, 0);
      let last = put(R, 0);
      for (let k = 1; k <= steps; ++k) { const a = k / steps * 2 * Math.PI, now = put(Math.cos(a) * R, Math.sin(a) * R); this.idx.push(m, last, now); last = now; }
    }
    return this;
  }
  /** rough: how far the surface leaves the ellipsoid, for leaves. */
  ball(r, at, color, of = OF.matte, {sides = 14, rings = 9, rough = 0, seed = 0} = {}) {
    const R = Array.isArray(r) ? r : [r, r, r], first = this.pos.length / 3;
    for (let i = 0; i <= rings; ++i) for (let k = 0; k <= sides; ++k) {
      const t = i / rings * Math.PI, a = (k % sides) / sides * 2 * Math.PI, u = [Math.sin(t) * Math.cos(a), Math.sin(t) * Math.sin(a), -Math.cos(t)], [x, y, z] = u;
      const f = rough ? 1 + rough * (Math.sin(x * 5.1 + z * 3.7 + seed) * Math.cos(y * 4.9 - z * 2.1 + seed * 1.7) + 0.6 * Math.sin(x * 11 + seed) * Math.sin(y * 10 + z * 9)) : 1;
      const n = u.map((v, j) => v / R[j]), l = Math.hypot(...n);
      this.add(u.map((v, j) => v * R[j] * f + at[j]), n.map(v => v / l), color, of);
    }
    const w = sides + 1;
    for (let i = 0; i < rings; ++i) for (let k = 0; k < sides; ++k) { const a = first + i * w + k; this.idx.push(a, a + 1, a + w, a + 1, a + w + 1, a + w); }
    return this;
  }
  /** Skins a body through stations [x, z bottom, z top, half width, half width at the top]. wheels: places of the wheel arches. */
  loft(stations, color, of, {n = 28, power = 4.6, wheels = [], smooth = 38} = {}) {
    let list = stations.map(s => [s[0], s[1], s[2], s[3], s[4] ?? s[3]]);
    if (wheels.length) {
      const at = x => { let k = 0; while (k < list.length - 2 && x > list[k + 1][0]) ++k; const a = list[k], b = list[k + 1], t = (x - a[0]) / (b[0] - a[0]); return a.map((v, i) => v + (b[i] - v) * t); };
      const R = 42, all = list.map(s => s.slice());
      for (const w of wheels) for (const d of [-R - 0.5, -R, -38, -31, -22, -11, 0, 11, 22, 31, 38, R, R + 0.5]) all.push(at(w + d));
      list = all.sort((a, b) => a[0] - b[0]).map(s => { for (const w of wheels) { const d = Math.abs(s[0] - w); if (d <= R) s[1] = Math.max(s[1], 35 + Math.sqrt(R * R - d * d)); } return s; });
    }
    const points = [], faces = [];
    for (const [x, zb, zt, w, top] of list) for (let k = 0; k < n; ++k) {
      const a = 2 * Math.PI * (k + 0.5) / n, c = Math.cos(a), s = Math.sin(a), cy = Math.sign(c) * Math.abs(c) ** (2 / power), cz = Math.sign(s) * Math.abs(s) ** (2 / power);
      points.push([x, cy * (w + (top - w) * (cz / 2 + 0.5)), (zb + zt) / 2 + cz * (zt - zb) / 2]);
    }
    const m = list.length;
    for (let i = 0; i + 1 < m; ++i) for (let k = 0; k < n; ++k) { const a = i * n + k, b = i * n + (k + 1) % n; faces.push([a, b, b + n, i], [a, b + n, a + n, i]); }
    for (const i of [0, m - 1]) { points.push([list[i][0], 0, (list[i][1] + list[i][2]) / 2]); for (let k = 0; k < n; ++k) faces.push([points.length - 1, i * n + k, i * n + (k + 1) % n, -1 - i]); }
    // Normals: the faces around a corner that are not turned away by more than the angle.
    const near = points.map(() => []), normals = faces.map(([a, b, c, row], f) => {
      const A = points[a], u = points[b].map((v, k) => v - A[k]), v = points[c].map((x, k) => x - A[k]);
      let q = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
      const l = Math.hypot(...q) || 1, s = row < 0 ? list[-1 - row] : list[row], out = row < 0 ? [row === -1 ? -1 : 1, 0, 0] : [0, (A[1] + points[c][1]) / 2, (A[2] + points[c][2]) / 2 - (s[1] + s[2]) / 2];
      if (q[0] * out[0] + q[1] * out[1] + q[2] * out[2] < 0) q = q.map(x => -x);
      for (const k of [a, b, c]) near[k].push(f);
      return {n: q.map(x => x / l), l};
    }), limit = Math.cos(smooth * Math.PI / 180);
    faces.forEach(([a, b, c], f) => {
      if (normals[f].l < 1e-3) return;
      this.idx.push(...[a, b, c].map(k => {
        const sum = [0, 0, 0], own = normals[f].n;
        for (const g of near[k]) { const o = normals[g]; if (o.n[0] * own[0] + o.n[1] * own[1] + o.n[2] * own[2] > limit) for (let i = 0; i < 3; ++i) sum[i] += o.n[i] * o.l; }
        const l = Math.hypot(...sum) || 1;
        return this.add(points[k], sum.map(v => v / l), color, of);
      }));
    });
    return this;
  }
}

// ---- cars --------------------------------------------------------------------------------------

const inside = (cabin, x) => { for (let k = 0; k + 1 < cabin.length; ++k) { const a = cabin[k], b = cabin[k + 1]; if (a[0] <= x && x <= b[0]) return a.map((p, i) => p + (b[i] - p) * (x - a[0]) / (b[0] - a[0])); } return cabin[cabin.length - 1].slice(); };
/** A painted band over the glass between two places. */
const pillar = (x0, x1, cabin, grow = 1.2) => [...new Set([x0, x1, ...cabin.map(s => s[0]).filter(x => x0 < x && x < x1)])].sort((a, b) => a - b).map(x => { const s = inside(cabin, x); return [x, s[1], s[2] + grow, s[3] + grow, s[4] + grow]; });

function car({body, cabin, pillars, roof, length, width, wheels = [138, -138], lamp = 74, grille = true, sign, tail, window}) {
  const m = new Model(), P = [1, 1, 1], G = [0.012, 0.016, 0.02], front = length / 2, rear = tail || -length / 2;
  m.loft(body, P, OF.paint, {power: 5.2, wheels});
  m.loft(cabin, G, OF.glass, {power: 4.6});
  for (const p of pillars) m.loft(p, P, OF.paint, {power: 4.6});
  if (roof) m.loft(roof, P, OF.paint, {power: 5});
  if (window) m.loft(pillar(window[0], window[1], cabin, 2.6).map(([x, , hi, a, b]) => [x, window[2], hi, a - 11, b - 11]), G, OF.glass, {power: 7});
  m.box([length * 0.84, width * 0.62, 22], [0, 0, 30], BLACK);
  for (const x of wheels) m.box([92, width * 0.66, 44], [x, 0, 50], BLACK);
  for (const s of [-1, 1]) {
    m.box([16, 40, 11], [front - 10, s * (width * 0.5 - 30), lamp], [1, 0.95, 0.86], OF.head, [0, 0, -s * 16], 3);
    if (tail) {
      m.box([5, 10, 44], [rear + 1, s * (width * 0.5 - 18), lamp + 22], [0.75, 0.012, 0.008], OF.tail, ZERO, 2);
      m.box([3, 52, 46], [rear - 0.3, s * 32, 156], G, OF.glass, ZERO, 1.2).box([2.4, 1.2, 130], [rear - 0.4, 0, 122], BLACK).box([4, 14, 3], [rear - 1, s * 10, 112], BLACK);
    } else m.box([9, 42, 12], [rear + 5, s * (width * 0.5 - 29), lamp + 9], [0.75, 0.012, 0.008], OF.tail, [0, 0, s * 10], 2);
    m.box([15, 20, 13], [62, s * (width * 0.5 + 8), 101], BLACK, OF.matte, ZERO, 4).box([16, 2, 3], [-8, s * (width * 0.5 + 0.2), 82], STEEL, OF.metal);
    m.box([length * 0.5, 4, 9], [0, s * (width * 0.5 - 3), 27], BLACK);
  }
  if (grille) { m.box([8, width * 0.48, 15], [front - 3, 0, lamp - 16], BLACK, OF.matte, ZERO, 2); for (let i = 0; i < 4; ++i) m.box([2, width * 0.46, 1.2], [front + 1.4, 0, lamp - 21 + i * 3.4], STEEL, OF.metal); }
  m.box([12, width * 0.8, 13], [front - 6, 0, 40], BLACK, OF.matte, ZERO, 3).box([12, width * 0.8, 13], [rear + 6, 0, 43], BLACK, OF.matte, ZERO, 3);
  m.box([1.5, 46, 12], [rear + 0.2, 0, 62], [0.78, 0.78, 0.74]).box([1.5, 46, 12], [front + 0.8, 0, 41], [0.78, 0.78, 0.74]);
  if (sign) m.box([24, 62, 16], [-20, 0, 157], [1, 0.72, 0.2], OF.lamp, ZERO, 4).box([28, 66, 3], [-20, 0, 148], BLACK);
  return m;
}
function cars() {
  const sedan = [[-226, 44, 78, 66], [-220, 34, 92, 80], [-200, 27, 99, 89], [-150, 23, 102, 92], [-60, 21, 99, 93], [60, 21, 97, 93], [130, 23, 92, 92], [180, 27, 85, 89], [212, 32, 76, 82], [226, 42, 66, 68]];
  const cab = [[-176, 92, 98, 74, 72], [-140, 90, 124, 80, 68], [-100, 90, 142, 82, 64], [-50, 90, 148, 83, 63], [0, 90, 146, 83, 63], [36, 90, 136, 82, 64], [72, 88, 116, 80, 68], [104, 86, 92, 76, 74]];
  const roof = [[-112, 134, 143, 62], [-100, 138, 146, 64], [-50, 142, 151, 64], [0, 141, 149.5, 64], [30, 134, 141, 63], [38, 131, 137, 61]];
  const one = {body: sedan, cabin: cab, pillars: [pillar(-176, -108, cab), pillar(-30, -20, cab), pillar(34, 41, cab)], roof, length: 452, width: 186, window: [-160, -117, 107]};
  const hatch = [[-196, 44, 82, 66], [-190, 34, 98, 80], [-172, 27, 104, 88], [-110, 23, 104, 90], [0, 21, 101, 91], [100, 23, 97, 90], [160, 27, 90, 87], [190, 32, 80, 80], [204, 42, 70, 66]];
  const cab1 = [[-186, 96, 112, 74, 70], [-172, 94, 136, 78, 66], [-130, 94, 152, 80, 64], [-60, 94, 157, 81, 63], [0, 94, 154, 81, 63], [34, 92, 142, 80, 64], [70, 90, 120, 78, 67], [98, 88, 96, 74, 72]];
  const suv = [[-222, 50, 96, 70], [-216, 38, 112, 84], [-196, 32, 118, 92], [-120, 30, 120, 95], [0, 28, 118, 95], [110, 30, 114, 95], [180, 34, 108, 92], [212, 40, 98, 86], [224, 50, 84, 72]];
  const cab2 = [[-212, 112, 128, 80, 76], [-200, 110, 160, 84, 72], [-150, 110, 174, 86, 70], [-50, 110, 178, 87, 70], [10, 110, 175, 87, 70], [48, 108, 160, 86, 71], [84, 106, 130, 84, 75], [104, 104, 110, 80, 78]];
  const van = [[-232, 46, 196, 84], [-228, 34, 210, 92], [-200, 30, 216, 96], [40, 28, 216, 96], [70, 28, 206, 96], [84, 28, 124, 96], [150, 30, 112, 94], [196, 34, 100, 88], [212, 44, 84, 74]];
  const cab3 = [[44, 110, 204, 93, 88], [70, 108, 200, 93, 87], [104, 106, 158, 91, 87], [136, 104, 112, 88, 86]];
  return {
    car0: car(one),
    car1: car({body: hatch, cabin: cab1, pillars: [pillar(-186, -140, cab1), pillar(-52, -42, cab1), pillar(30, 38, cab1)], roof: [[-168, 138, 146, 60], [-130, 146, 155, 64], [-60, 151, 160, 64], [0, 149, 157, 64], [26, 142, 149, 62], [34, 138, 145, 60]], length: 400, width: 182, wheels: [128, -122], lamp: 78, window: [-185, -170, 109]}),
    car2: car({body: suv, cabin: cab2, pillars: [pillar(-212, -196, cab2), pillar(-120, -108, cab2), pillar(-34, -22, cab2), pillar(44, 52, cab2)], roof: [[-200, 158, 168, 68], [-150, 168, 178, 70], [-50, 173, 183, 71], [10, 170, 180, 71], [42, 160, 168, 69], [50, 156, 163, 67]], length: 446, width: 190, lamp: 92, window: [-211, -194, 124]}),
    car3: car({body: van, cabin: cab3, pillars: [pillar(44, 58, cab3, 4), pillar(88, 94, cab3, 1.4)], length: 440, width: 192, lamp: 84, tail: -232}),
    car4: car({...one, sign: true})
  };
}
/** Axis along y, the rim outside at +y. */
function wheel() {
  const m = new Model(), rubber = [0.014, 0.014, 0.015];
  m.cyl(34.6, 19, [0, 9.5, 0], rubber, OF.matte, {rot: [90, 0, 0], steps: 26});
  m.cyl(23.5, 3, [0, 11.2, 0], [0.03, 0.03, 0.033], OF.metal, {rot: [90, 0, 0], steps: 22});
  for (let i = 0; i < 5; ++i) { const r = 72 * i * Math.PI / 180; m.box([19, 3, 5.4], [Math.cos(r) * 13, 12, Math.sin(r) * 13], [0.55, 0.56, 0.58], OF.metal, [0, 72 * i, 0], 1); }
  m.cyl(23.6, 2, [0, 11.6, 0], [0.5, 0.51, 0.53], OF.metal, {rot: [90, 0, 0], steps: 22, caps: false}).cyl(4.6, 4, [0, 14, 0], STEEL, OF.metal, {rot: [90, 0, 0], steps: 10});
  return m;
}

// ---- the street --------------------------------------------------------------------------------

function trees(leaf, bark, rows, trunk, far) {
  const m = new Model();
  m.cyl(trunk * 1.25, 60, [0, 0, -5], bark, OF.bark, {top: trunk, steps: far ? 6 : 10, caps: false}).cyl(trunk, 230, [0, 0, 55], bark, OF.bark, {top: trunk * 0.62, steps: far ? 6 : 10, caps: false});
  if (!far) for (const [a, l] of [[20, 130], [150, 120], [265, 125]]) m.cyl(trunk * 0.42, l, [0, 0, 215], bark, OF.bark, {top: trunk * 0.2, rot: [0, 42, a], steps: 6, caps: false});
  rows.forEach(([x, y, z, r, k], i) => m.ball([r, r, r * 0.86], [x, y, z], leaf.map(v => v * k), OF.leaf, {sides: far ? 8 : 16, rings: far ? 5 : 11, rough: 0.16, seed: i * 2.3 + trunk}));
  return m;
}
function street() {
  const warm = [1, 0.72, 0.4], M = OF.metal, all = {};
  all.lamp = new Model().cyl(15, 10, [0, 0, 0], DARK, M).cyl(8, 60, [0, 0, 8], DARK, M, {top: 6, steps: 10}).cyl(5.5, 700, [0, 0, 60], DARK, M, {top: 4, steps: 8}).box([190, 7, 6], [88, 0, 757], DARK, M, [0, 4, 0], 2).box([74, 24, 8], [176, 0, 763], DARK, M, ZERO, 3).box([60, 17, 2], [178, 0, 758], warm, OF.lamp);
  let m = all.bench = new Model();
  for (let i = 0; i < 5; ++i) m.box([8.5, 180, 4], [-18 + i * 10, 0, 45], WOOD, OF.wood, ZERO, 1);
  for (let i = 0; i < 3; ++i) m.box([4, 180, 9], [-27 - i * 3, 0, 58 + i * 12], WOOD, OF.wood, [0, 14, 0], 1);
  for (const y of [-72, 72]) m.box([46, 5, 4], [0, y, 41], DARK, M).box([5, 5, 41], [18, y, 20], DARK, M).box([5, 5, 90], [-26, y, 43], DARK, M, [0, 8, 0]);
  all.bin = new Model().cyl(26, 78, [0, 0, 4], [0.05, 0.12, 0.075], M, {top: 29}).cyl(31, 7, [0, 0, 82], DARK, M).cyl(20, 1, [0, 0, 89], [0.01, 0.01, 0.01]).cyl(22, 5, [0, 0, 0], DARK, M);
  const red = [0.55, 0.035, 0.025];
  all.hydrant = new Model().cyl(15, 6, [0, 0, 0], red).cyl(11, 52, [0, 0, 5], red).cyl(14, 4, [0, 0, 56], red).ball(11, [0, 0, 60], red).cyl(6, 40, [0, 20, 40], red, 0, {rot: [90, 0, 0]}).cyl(7.5, 19, [0, 0, 38], STEEL, M, {rot: [0, 90, 0]}).cyl(4, 6, [0, 0, 70], STEEL, M, {steps: 6});
  all.planter = new Model().box([150, 150, 46], [0, 0, 23], [0.33, 0.32, 0.3], 0, ZERO, 5).box([128, 128, 4], [0, 0, 45], [0.05, 0.035, 0.025]);
  for (let i = 0; i < 7; ++i) { const a = i * 2.4, r = 14 + i * 6; all.planter.ball(26, [Math.cos(a) * r, Math.sin(a) * r, 58], [0.06, 0.15, 0.035], OF.leaf, {sides: 9, rings: 6, rough: 0.2, seed: i}).ball(7, [Math.cos(a) * r, Math.sin(a) * r, 86], [[0.75, 0.15, 0.1], [0.85, 0.6, 0.1], [0.7, 0.3, 0.55]][i % 3], OF.matte, {sides: 7, rings: 5}); }
  m = all.unit = new Model().box([200, 120, 110], [0, 0, 62], [0.4, 0.41, 0.42], M, ZERO, 3);
  for (const x of [-48, 48]) m.cyl(42, 8, [x, 0, 116], DARK, M).cyl(36, 3, [x, 0, 123], [0.12, 0.12, 0.13], M);
  m = all.tank = new Model().cyl(130, 250, [0, 0, 150], [0.2, 0.115, 0.06], OF.wood, {steps: 20}).cyl(140, 80, [0, 0, 400], [0.1, 0.1, 0.1], M, {top: 8, steps: 20});
  for (const z of [180, 260, 350]) m.cyl(133, 6, [0, 0, z], DARK, M, {steps: 20});
  for (const x of [-80, 80]) for (const y of [-80, 80]) m.box([12, 12, 152], [x, y, 76], DARK, M);
  // Traffic light: the lamps face +x, the arm goes along +y.
  m = all.signal = new Model().cyl(13, 12, [0, 0, 0], DARK, M).cyl(7.5, 590, [0, 0, 10], DARK, M, {top: 6, steps: 8}).box([7, 350, 7], [0, 172, 585], DARK, M, ZERO, 2);
  for (const [y, z] of [[330, 560], [0, 330]]) {
    const x = y ? 0 : 12;
    m.box([20, 34, 96], [x, y, z], [0.03, 0.03, 0.032], 0, ZERO, 3).box([3, 48, 110], [x - 9, y, z], [0.015, 0.015, 0.016]);
    [[[1, 0.03, 0.01], OF.red], [[1, 0.5, 0.02], OF.yellow], [[0.05, 1, 0.35], OF.green]].forEach(([c, of], k) => m.cyl(11, 3, [x + 9, y, z + 30 - 30 * k], c, of, {rot: [0, -90, 0]}).box([13, 25, 1.6], [x + 16, y, z + 42.5 - 30 * k], [0.015, 0.015, 0.016]));
  }
  m = all.busstop = new Model();
  for (const y of [-190, 190]) m.box([8, 8, 250], [-55, y, 125], DARK, M).box([8, 8, 250], [45, y, 125], DARK, M);
  m.box([150, 420, 10], [0, 0, 254], DARK, M, ZERO, 2).box([3, 372, 190], [-57, 0, 130], [0.1, 0.13, 0.14], OF.glass).box([126, 17, 172], [0, 194, 128], DARK, M, ZERO, 2).box([40, 250, 5], [-32, 0, 46], WOOD, OF.wood, ZERO, 1).box([4, 10, 46], [-32, 0, 23], DARK, M).box([120, 12, 18], [0, -120, 244], [0.05, 0.25, 0.75], OF.lamp);
  m = all.billboard = new Model().box([14, 1024, 524], [-9, 0, 390], DARK, M, ZERO, 2).box([60, 1000, 5], [28, 0, 116], STEEL, M); // 10 m wide, the board looks to +X
  for (const y of [-420, -140, 140, 420]) m.box([12, 12, 400], [-22, y, 200], DARK, M).box([9, 9, 300], [-90, y, 130], DARK, M, [0, 26, 0]);
  for (const y of [-330, 0, 330]) m.box([84, 5, 5], [42, y, 128], DARK, M).box([16, 40, 9], [82, y, 132], DARK, M).box([4, 34, 5], [73, y, 136], [1, 0.86, 0.62], OF.lamp);
  all.hedge = new Model();
  for (let i = 0; i < 3; ++i) all.hedge.ball([38, 40, 50], [(i - 1) * 62, 0, 42], [0.05, 0.13, 0.03], OF.leaf, {sides: 10, rings: 7, rough: 0.14, seed: i * 1.7});
  // Ground floors of the houses (SIZES in houses.mjs): the front looks to +x, long along y.
  const PALE = [0.62, 0.6, 0.55], GOODS = [[0.5, 0.09, 0.06], [0.75, 0.5, 0.08], [0.08, 0.24, 0.36], [0.68, 0.64, 0.55], [0.1, 0.3, 0.14], [0.36, 0.12, 0.3]];
  const goods = (m, x, wide, z, high, turn, seed) => {
    for (let y = -wide / 2 + 6, k = seed; y < wide / 2 - 8; ++k) {
      const w = 9 + k * 7 % 13, h = high * (0.5 + (k * 5 % 9) / 20), c = GOODS[(k * 7 + (k >> 2)) % 6];
      if (k % 6 !== 5) m.box([20, w - 2, h], [x, y + w / 2, z + h / 2], c, k % 3 ? 0 : OF.tint);
      y += w;
    }
  };
  m = all.shelf = new Model().box([3, 200, 205], [-21, 0, 102], WOOD, OF.wood);
  for (const y of [-98.5, 98.5]) m.box([45, 3, 205], [0, y, 102], WOOD, OF.wood);
  for (const [k, z] of [4, 52, 100, 148, 203].entries()) { m.box([42, 194, 3], [1, 0, z], WOOD, OF.wood); if (k < 4) goods(m, 4, 194, z + 1.5, 36, 0, k * 11 + 3); }
  m = all.island = new Model().box([5, 200, 138], [0, 0, 76], PALE);
  for (const y of [-98, 98]) m.box([90, 4, 140], [0, y, 75], DARK, M);
  m.box([90, 200, 10], [0, 0, 5], DARK, M);
  for (const [k, z] of [10, 56, 102].entries()) for (const s of [-1, 1]) { m.box([40, 192, 3], [s * 23, 0, z], PALE, M); goods(m, s * 25, 190, z + 1.5, 36, 0, k * 17 + (s > 0 ? 5 : 9)); }
  m = all.counter = new Model().box([58, 210, 96], [-3, 0, 48], WOOD, OF.wood, ZERO, 1).box([70, 220, 6], [0, 0, 101], [0.16, 0.15, 0.14], 0, ZERO, 1.5).box([3, 200, 60], [27, 0, 50], [0.45, 0.45, 0.45], OF.tint);
  m.box([34, 30, 5], [-6, -62, 106], DARK, M).box([4, 34, 26], [2, -62, 122], DARK, 0, [0, -14, 0], 1).box([1, 30, 21], [-1, -62, 122], [0.25, 0.5, 0.55], OF.lamp, [0, -14, 0]).cyl(7, 14, [0, 48, 104], [0.6, 0.55, 0.4], 0, {steps: 10}).box([24, 34, 8], [2, 78, 108], GOODS[0]);
  m = all.table = new Model().cyl(4, 70, [0, 0, 2], DARK, M, {steps: 8}).cyl(26, 2, [0, 0, 0], DARK, M).cyl(40, 4, [0, 0, 72], WOOD, OF.wood, {steps: 18}).cyl(4, 9, [12, 10, 76], PALE, 0, {steps: 8}).cyl(4, 9, [-10, -14, 76], GOODS[0], 0, {steps: 8});
  for (const s of [-1, 1]) m.cyl(19, 7, [0, s * 73, 43], [0.4, 0.4, 0.4], OF.tint, {steps: 12}).cyl(3, 43, [0, s * 73, 0], DARK, M, {steps: 6}).cyl(17, 2, [0, s * 73, 0], DARK, M, {steps: 12}).box([4, 34, 30], [-17, s * 73, 66], [0.4, 0.4, 0.4], OF.tint, ZERO, 1);
  m = all.sofa = new Model().box([80, 186, 26], [2, 0, 25], [0.4, 0.4, 0.4], OF.tint, ZERO, 5).box([20, 186, 50], [-31, 0, 53], [0.4, 0.4, 0.4], OF.tint, [0, -8, 0], 6);
  for (const s of [-1, 1]) m.box([78, 20, 34], [2, s * 84, 44], [0.4, 0.4, 0.4], OF.tint, ZERO, 5).box([58, 70, 12], [10, s * 36, 43], [0.46, 0.46, 0.46], OF.tint, ZERO, 4);
  m.box([70, 170, 8], [0, 0, 8], DARK);
  m = all.crates = new Model();
  for (const [x, y, z, s, c] of [[0, -38, 0, 72, 0.9], [2, 39, 0, 70, 1.15], [-4, -30, 72, 66, 1.05], [8, 42, 70, 48, 0.8]]) {
    const t = WOOD.map(v => v * c * 1.25);
    m.box([s, s, s], [x, y, z + s / 2], t, OF.wood);
    for (const q of [-1, 1]) m.box([s + 3, 7, s + 1], [x, y + q * (s / 2 - 3), z + s / 2], WOOD, OF.wood).box([s + 2, s + 2, 7], [x, y, z + s / 2 + q * (s / 2 - 4)], WOOD, OF.wood);
  }
  m = all.plant = new Model().cyl(20, 44, [0, 0, 0], [0.55, 0.52, 0.48], 0, {top: 27}).cyl(24, 2, [0, 0, 42], [0.05, 0.035, 0.025]).cyl(2.5, 50, [0, 0, 44], [0.12, 0.08, 0.04], OF.bark, {steps: 6});
  for (let i = 0; i < 6; ++i) m.ball([20, 20, 24], [Math.cos(i * 2.4) * (i ? 12 : 0), Math.sin(i * 2.4) * (i ? 12 : 0), 92 + i * 7], [0.05, 0.15, 0.04], OF.leaf, {sides: 8, rings: 6, rough: 0.2, seed: i});
  m = all.bed = new Model().box([86, 196, 10], [0, 0, 42], [0.5, 0.52, 0.54], M, ZERO, 1).box([82, 190, 16], [0, 0, 55], [0.75, 0.77, 0.78], 0, ZERO, 5).box([84, 120, 5], [0, 34, 64], [0.22, 0.42, 0.45], 0, ZERO, 2).box([60, 36, 10], [0, -74, 67], [0.8, 0.8, 0.8], 0, ZERO, 4).box([88, 4, 42], [0, -99, 57], [0.6, 0.62, 0.64], M, ZERO, 1).box([88, 4, 26], [0, 99, 49], [0.6, 0.62, 0.64], M, ZERO, 1);
  for (const x of [-36, 36]) for (const y of [-84, 84]) m.cyl(3, 38, [x, y, 0], DARK, M, {steps: 6});
  m = all.locker = new Model().box([48, 200, 190], [0, 0, 99], [0.2, 0.26, 0.32], M).box([44, 196, 8], [0, 0, 4], DARK);
  for (let i = 0; i < 5; ++i) { const y = -80 + i * 40; m.box([3, 37, 182], [24, y, 99], [0.26, 0.33, 0.4], M, ZERO, 1).box([4, 3, 14], [26, y + 13, 100], STEEL, M); for (const z of [168, 173, 178]) m.box([1, 20, 2], [26, y, z], DARK); }
  // Stairs: 20 steps up towards -x, a rail on both sides and another one round the opening in the floor above.
  m = all.stairs = new Model();
  for (let i = 0; i < 20; ++i) m.box([28, 148, 17 * i + 13], [266 - 28 * i, 0, (17 * i + 13) / 2], [0.36, 0.35, 0.33]).box([31, 148, 4], [267 - 28 * i, 0, 17 * i + 15], WOOD, OF.wood);
  for (const s of [-1, 1]) {
    m.box([655, 5, 7], [0, s * 77, 264], WOOD, OF.wood, [0, -31.26, 0]).box([655, 5, 30], [0, s * 77, 166], DARK, M, [0, -31.26, 0]);
    for (let i = 0; i < 20; i += 2) m.box([3, 3, 92], [266 - 28 * i, s * 77, 17 * i + 60], DARK, M);
    m.box([560, 5, 7], [0, s * 77, 437], WOOD, OF.wood).box([560, 5, 4], [0, s * 77, 350], DARK, M);
    for (let i = 0; i < 21; ++i) m.box([3, 3, 94], [-277 + 27.7 * i, s * 77, 388], DARK, M);
  }
  m.box([5, 158, 7], [277, 0, 437], WOOD, OF.wood).box([5, 158, 4], [277, 0, 350], DARK, M);
  for (let i = 1; i < 6; ++i) m.box([3, 3, 94], [277, -77 + i * 25.7, 388], DARK, M);
  // Door: the frame covers the cut in the wall, two leaves of glass slide into the wall. x looks to the street, 0 is the outer face.
  m = all.doorframe = new Model();
  for (const s of [-1, 1]) m.box([42, 9, 251], [-15, s * 87, 125], DARK, M);
  m.box([42, 183, 9], [-15, 0, 249], DARK, M).box([44, 172, 3], [-14, 0, 1], [0.1, 0.1, 0.1], M).box([14, 120, 5], [13, 0, 249], [1, 0.8, 0.5], OF.lamp);
  m = all.doorleaf = new Model().box([3, 78, 226], [0, -40, 120], [0.1, 0.13, 0.14], OF.glass);
  for (const y of [-3, -79]) m.box([5, 7, 238], [0, y, 120], DARK, M);
  for (const z of [6, 235]) m.box([5, 80, 10], [0, -41, z], DARK, M);
  m.box([11, 4, 50], [0, -68, 112], STEEL, M);
  m = all.ceilinglamp = new Model().box([34, 150, 7], [0, 0, -4], [0.6, 0.6, 0.6], M, ZERO, 1).box([27, 144, 2], [0, 0, -8], [1, 0.93, 0.8], OF.lamp);
  const cross = [0.8, 0.03, 0.03];
  all.cross = new Model().box([10, 300, 100], [4, 0, 0], cross, OF.lamp, ZERO, 2).box([10, 100, 300], [5, 0, 0], cross, OF.lamp, ZERO, 2);
  all.canopy = new Model().box([240, 900, 24], [0, 0, 0], [0.6, 0.6, 0.58], 0, ZERO, 3).box([6, 900, 10], [118, 0, -8], DARK, M);
  for (const y of [-400, 400]) all.canopy.cyl(9, 300, [95, y, -305], STEEL, M);
  all.band = new Model().box([12, 1500, 150], [0, 0, 70], [0.02, 0.05, 0.22], 0, ZERO, 2);
  all.skid = new Model().box([10, 88, 12], [0, 0, 6], DARK, M, ZERO, 2).box([17, 42, 11], [0, -33, 12], [0.6, 0.02, 0.02], OF.sirenL, ZERO, 3).box([17, 42, 11], [0, 33, 12], [0.02, 0.05, 0.7], OF.sirenR, ZERO, 3); // light bar of a police car
  all.cap = new Model().ball([11.2, 10, 7.4], [-1, 0, 1], [1, 1, 1], OF.tint, {sides: 18, rings: 10}).cyl(11.4, 2.6, [-1, 0, -1.5], [0.35, 0.35, 0.35], OF.tint, {steps: 20}).box([9, 15, 1.2], [12, 0, -1.4], [0.3, 0.3, 0.3], OF.tint, [0, -12, 0], 0.5).box([1, 4, 3.4], [10.2, 0, 3], [0.8, 0.65, 0.2], M);
  const leaf = [0.082, 0.135, 0.040], broad = [[0, 0, 400, 150, 1], [95, 40, 340, 112, 0.9], [-80, 70, 350, 115, 0.95], [5, -100, 345, 112, 0.85], [15, 10, 490, 112, 1.14], [-65, -60, 420, 92, 1.0], [75, -60, 430, 88, 1.08]];
  const tall = [[0, 0, 330, 105, 0.85], [20, 10, 430, 108, 0.95], [-15, -10, 530, 92, 1.05], [5, 10, 615, 66, 1.16], [50, -45, 380, 70, 0.9], [-55, 40, 400, 72, 1.0]], wide = [[0, 0, 390, 132, 1], [130, 10, 370, 100, 0.92], [-120, 50, 375, 104, 0.96], [10, 125, 365, 98, 0.9], [-10, -125, 370, 102, 0.88], [60, 70, 455, 94, 1.12], [-60, -50, 460, 98, 1.1]];
  for (const far of [0, 1]) {
    const t = far ? 'far' : 'tree';
    all[t + 0] = trees(leaf, [0.14, 0.10, 0.07], broad, 16, far);
    all[t + 1] = trees([0.07, 0.145, 0.045], [0.18, 0.15, 0.12], tall, 13, far);
    all[t + 2] = trees([0.125, 0.18, 0.04], [0.11, 0.08, 0.06], wide, 17, far);
  }
  return all;
}

// ---- weapons: the origin is the grip, the barrel goes along x ----------------------------------

function weapons() {
  const gun = [0.03, 0.031, 0.034], mid = [0.09, 0.09, 0.1], grip = [0.02, 0.019, 0.018], M = OF.metal, all = {}, bar = (l, r, x, z, m, c = gun) => m.cyl(r, l, [x, 0, z], c, M, {rot: [0, -90, 0], steps: 12}), wood = [0.24, 0.11, 0.04];
  let m = all.gun0 = new Model();
  m.box([21, 3, 3.6], [9, 0, 6.2], mid, M, ZERO, 0.7).box([17, 2.7, 2.2], [7.5, 0, 3.4], gun, M, ZERO, 0.5).box([5.2, 2.9, 11.5], [-1.2, 0, -2.6], grip, 0, [0, 12, 0], 0.8).box([5.5, 0.9, 0.7], [4.5, 0, -0.6], gun, M).box([0.8, 0.9, 3], [7, 0, 0.8], gun, M).box([1, 0.8, 1.2], [18.5, 0, 8.4], gun, M).box([1, 2, 1.2], [0, 0, 8.4], gun, M);
  bar(3.5, 0.9, 19, 6.2, m);
  m = all.gun1 = new Model();
  m.box([30, 5, 7.5], [8, 0, 6], gun, M, ZERO, 1).box([12, 4.2, 5], [28, 0, 6], mid, M, ZERO, 1).box([4.8, 3.2, 12], [-1, 0, -3], grip, 0, [0, 10, 0], 0.8).box([4, 2.8, 19], [13, 0, -6.5], mid, M, [0, -6, 0], 0.5).box([19, 1.6, 2], [-16, 0, 8], gun, M).box([2, 3, 12], [-25.5, 0, 4], grip, 0, ZERO, 0.6).box([9, 2, 2.6], [8, 0, 11.4], gun, M, ZERO, 0.5);
  bar(11, 1.7, 34, 6.4, m);
  m = all.gun2 = new Model();
  bar(62, 1.75, 12, 7, m, mid); bar(46, 1.6, 12, 3.4, m); m.box([22, 4.6, 7.4], [4, 0, 5], gun, M, ZERO, 1).box([19, 5.2, 5], [29, 0, 3.2], wood, OF.wood, ZERO, 1.4).box([14, 3.6, 6], [-9, 0, 1.5], wood, OF.wood, [0, 14, 0], 1).box([25, 3.8, 10], [-26, 0, -2.4], wood, OF.wood, [0, 6, 0], 1.2).box([1, 0.8, 1.4], [72, 0, 9.4], STEEL, M);
  m = all.gun3 = new Model();
  const pale = [0.42, 0.43, 0.43];
  m.box([32, 4.6, 8], [4, 0, 5.4], pale, M, ZERO, 1).box([27, 4.6, 5.8], [32, 0, 6], gun, M, ZERO, 1).box([4.6, 3.2, 12], [-2, 0, -3], grip, 0, [0, 12, 0], 0.8).box([6, 2.8, 17], [9, 0, -6], gun, M, [0, -8, 0], 0.6).box([24, 3.8, 5], [-23, 0, 5.6], gun, M, ZERO, 1).box([4, 4.2, 12], [-34.5, 0, 2.8], pale, M, ZERO, 1).box([16, 3, 4], [5, 0, 12.4], gun, M, ZERO, 1).box([3, 2.2, 2.4], [13.6, 0, 12.4], [0.3, 0.02, 0.01], OF.glass);
  bar(24, 1.3, 45, 6.6, m); bar(7, 1.9, 64, 6.6, m);
  m = all.gun4 = new Model();
  m.box([13, 3, 3.6], [0, 0, 0], grip, 0, ZERO, 0.9).box([2, 5, 6.4], [7, 0, 0], gun, M, ZERO, 0.5).box([40, 0.8, 4.6], [28, 0, 0.6], [0.75, 0.78, 0.8], OF.blade, ZERO, 0.3).box([7, 0.7, 2.4], [51, 0, 1.4], [0.75, 0.78, 0.8], OF.blade, [0, 14, 0], 0.2);
  return all;
}

/** Clothing items from wear.mjs, in the space of the resting body. */
function wear() {
  const all = {}, white = [1, 1, 1];
  for (const [name, parts] of Object.entries(WEAR)) {
    const m = all['wear' + name] = new Model();
    for (const [kind, ...a] of parts) {
      if (kind === 'cyl') m.cyl(a[0], a[1], a[2], a[3] || white, a[3] ? OF.matte : OF.tint, {top: a[4], steps: 20});
      else if (kind === 'ball') { const small = Math.max(...a[0]) < 2; m.ball(a[0], a[1], a[2] || white, a[2] ? OF.matte : OF.tint, small ? {sides: 6, rings: 4} : {sides: 18, rings: 10}); }
      else m.box(a[0], a[1], a[2] || white, a[2] ? OF.matte : OF.tint, ZERO, a[3]);
    }
  }
  return all;
}
/** Middle of an item and how much it is enlarged where it lies: glasses are small. */
export const wearSize = name => {
  const low = [1e9, 1e9, 1e9], high = [-1e9, -1e9, -1e9];
  for (const [kind, ...a] of WEAR[name]) for (let k = 0; k < 3; ++k) {
    const at = kind === 'cyl' ? a[2] : a[1], r = kind === 'cyl' ? k < 2 ? Math.max(a[0], a[4]) : 0 : kind === 'ball' ? a[0][k] : a[0][k] / 2;
    low[k] = Math.min(low[k], at[k] - r); high[k] = Math.max(high[k], at[k] + (kind === 'cyl' && k === 2 ? a[1] : r));
  }
  return {middle: low.map((v, k) => (v + high[k]) / 200), size: Math.max(0.8, Math.min(2.2, 26 / Math.max(...low.map((v, k) => (high[k] - v) / 2))))};
};

export const buildProps = () => ({...cars(), wheel: wheel(), ...street(), ...weapons(), ...wear()});
