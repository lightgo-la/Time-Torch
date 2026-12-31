// Cars, weapons and what stands in the streets, as meshes put together when the page loads.
// The measures come from Scripts/art/meshes.py, so they are in centimetres here and metres in the result. x is the front, y the right, z up.

/** What a surface is made of; the shader for props reads it. */
import {WEAR} from './wear.mjs';
import {SHAPES} from './cars.mjs';
import {BASE} from './base.mjs';

export const OF = {matte: 0, metal: 1, glass: 2, lamp: 3, leaf: 4, wood: 5, paint: 6, tint: 7, head: 8, tail: 9, sirenL: 10, sirenR: 11, red: 12, yellow: 13, green: 14, bark: 15, blade: 16, visor: 17, coat: 18};
const DARK = [0.035, 0.037, 0.04], STEEL = [0.5, 0.5, 0.52], BLACK = [0.012, 0.012, 0.014], WOOD = [0.32, 0.17, 0.075], BRASS = [0.62, 0.44, 0.16], EASTWARD = [0, -90, 0];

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
    // The eight corners between the broken edges.
    if (e) for (let k = 0; k < 8; ++k) { const s = [k & 1 ? 1 : -1, k & 2 ? 1 : -1, k & 4 ? 1 : -1]; face([0, 1, 2].map(i => s.map((v, j) => v * (h[j] - (i === j ? 0 : e)))), s.map(v => v * 0.5774)); }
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
  /** A ring around the axis z: R to the middle of its tube, r the tube. */
  ring(R, r, at, color, of = OF.matte, {rot = ZERO, steps = 28, sides = 7} = {}) {
    const first = this.pos.length / 3, w = sides + 1;
    for (let i = 0; i <= steps; ++i) for (let k = 0; k <= sides; ++k) {
      const a = i / steps * 2 * Math.PI, b = k / sides * 2 * Math.PI, c = Math.cos(a), s = Math.sin(a), out = R + r * Math.cos(b);
      this.add(spin([c * out, s * out, r * Math.sin(b)], rot).map((v, j) => v + at[j]), spin([c * Math.cos(b), s * Math.cos(b), Math.sin(b)], rot), color, of);
    }
    for (let i = 0; i < steps; ++i) for (let k = 0; k < sides; ++k) { const a = first + i * w + k; this.idx.push(a, a + w, a + 1, a + 1, a + w, a + w + 1); }
    return this;
  }
  /** A profile of [radius, place on the axis] turned around the axis x or z; the left side of its way is the outside. wide: how far the ring reaches along the two other axes. */
  lathe(axis, profile, at, color, of = OF.matte, {wide = [1, 1], steps = 28} = {}) {
    const first = this.pos.length / 3, last = profile.length - 1;
    for (let i = 0; i <= last; ++i) {
      const a = profile[Math.max(0, i - 1)], b = profile[Math.min(last, i + 1)], [r, t] = profile[i];
      let nr = a[1] - b[1], nt = b[0] - a[0];
      const l = Math.hypot(nr, nt) || 1; nr /= l; nt /= l;
      for (let k = 0; k <= steps; ++k) {
        const q = k / steps * 2 * Math.PI, c = Math.cos(q), s = Math.sin(q), n = [nr * c / wide[0], nr * s / wide[1]], m = Math.hypot(...n, nt) || 1, turn = ([along, u, v]) => axis === 'x' ? [along, u, v] : [u, v, along];
        this.add(turn([t, r * c * wide[0], r * s * wide[1]]).map((v, j) => v + at[j]), turn([nt / m, n[0] / m, n[1] / m]), color, of);
      }
    }
    const w = steps + 1;
    for (let i = 0; i < last; ++i) for (let k = 0; k < steps; ++k) { const a = first + i * w + k; this.idx.push(a, a + 1, a + w, a + 1, a + w + 1, a + w); }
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
      const long = Math.hypot(...q), l = long || 1, s = row < 0 ? list[-1 - row] : list[row], out = row < 0 ? [row === -1 ? -1 : 1, 0, 0] : [0, (A[1] + points[c][1]) / 2, (A[2] + points[c][2]) / 2 - (s[1] + s[2]) / 2];
      if (q[0] * out[0] + q[1] * out[1] + q[2] * out[2] < 0) q = q.map(x => -x);
      for (const k of [a, b, c]) near[k].push(f);
      return {n: q.map(x => x / l), l: long}; // two stations at one place make faces without a size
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
const pillar = (x0, x1, cabin, grow = 1.2) => [...new Set([x0, x1, ...cabin.map(s => s[0]).filter(x => x0 < x && x < x1)])].sort((a, b) => a - b).map(x => { const s = inside(cabin, x); return [x === cabin[0][0] ? x - grow : x, s[1] - grow, s[2] + grow, s[3] + grow, s[4] + grow]; }); // the end does not lie in the same plane as the glass

function car({body, cabin, pillars, roof, length, width, wheels = [138, -138], lamp = 74, grille = true, sign, tail, window}) {
  const m = new Model(), P = [1, 1, 1], G = [0.012, 0.016, 0.02], front = length / 2, rear = tail || -length / 2;
  m.loft(body, P, OF.paint, {power: 5.2, wheels});
  m.loft(cabin, G, OF.glass, {power: 4.6});
  for (const p of pillars) m.loft(p, P, OF.paint, {power: 4.6});
  if (roof) m.loft(roof, P, OF.paint, {power: 5});
  // The rear window: flat panes that lie on the slope of the painted cabin, with a dark seal around them.
  if (window) {
    const line = pillar(window[0], window[1], cabin);
    for (let k = 0; k + 1 < line.length; ++k) {
      const [a, b] = [line[k], line[k + 1]], dx = b[0] - a[0], dz = b[2] - a[2], l = Math.hypot(dx, dz), up = [-dz / l, dx / l], half = Math.min(a[4], b[4]) - 9, turn = [0, Math.atan2(dz, dx) * 180 / Math.PI, 0];
      if (l < 4) continue;
      for (const [w, high, color, of] of [[half + 1.6, 0.5, BLACK, OF.matte], [half, 0.9, G, OF.glass]]) m.box([l + (of === OF.glass ? 0 : 1.5), 2 * w, 1.4], [(a[0] + b[0]) / 2 + up[0] * high, 0, (a[2] + b[2]) / 2 + up[1] * high], color, of, turn);
    }
  }
  m.box([length * 0.84, width * 0.62, 22], [0, 0, 30], BLACK);
  for (const x of wheels) m.box([92, width * 0.66, 44], [x, 0, 50], BLACK);
  for (const s of [-1, 1]) {
    m.box([16, 42, 13], [front - 10.5, s * (width * 0.5 - 30), lamp - 6], BLACK, OF.matte, [0, 0, -s * 16], 3).box([16, 38.5, 10], [front - 9.2, s * (width * 0.5 - 30), lamp - 6], [1, 0.95, 0.86], OF.head, [0, 0, -s * 16], 3);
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
/** A model from the parts that both editions share, see cars.mjs. */
function assemble(parts) {
  const m = new Model(), of = what => what === 'paint' ? OF.coat : OF[what];
  for (const [kind, ...a] of parts) {
    if (kind === 'box') m.box(a[0], a[1], a[2], of(a[3]), a[5] || ZERO, a[4]);
    else if (kind === 'cyl') m.cyl(a[0], a[1], a[2], a[3], of(a[4]), {top: a[5], rot: a[6], steps: a[7]});
    else if (kind === 'ball') m.ball(a[0], a[1], a[2], of(a[3]), {sides: a[4], rings: Math.max(4, Math.round(a[4] * 0.62))});
    else if (kind === 'ring') m.ring(a[0], a[1], a[2], a[3], of(a[4]), {rot: a[5], steps: a[6]});
    else m.loft(a[0], a[1], of(a[2]), {power: a[3], n: a[4], wheels: a[5] || []});
  }
  return m;
}
/** The vehicles after the first five, trailers and wheels. */
const trucks = () => Object.fromEntries(Object.entries(SHAPES).map(([name, parts]) => ['car' + name, assemble(parts)]));
/** What hangs on the fronts in space (DECOS in trims.mjs), where it has another name in base.mjs than on the other maps. */
const FRONTS = {hood: 'hood', flowers: 'flowers', awning: 'awning', blind: 'visor', porch: 'porch', pipe: 'pipe', cooler: 'cooler', walllamp: 'walllamp', escape: 'escape', fin: 'fin', belt: 'belt', pier: 'pier', dish: 'dish', vent: 'grille', spots: 'spots', strut: 'strut'};
/** What stands in the houses, on their roofs and in their doors on the Moon and on Mars: 'base' and the name it has on the other maps. */
const bases = () => Object.fromEntries(Object.keys(BASE).filter(name => !Object.values(FRONTS).includes(name)).map(name => ['base' + name, assemble(BASE[name])]));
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
  all.hydrant = new Model().cyl(15, 6, [0, 0, 0], red).cyl(11, 52, [0, 0, 5], red).cyl(14, 4, [0, 0, 56], red).ball(11, [0, 0, 60], red).cyl(6, 40, [0, 20, 40], red, 0, {rot: [90, 0, 0]}).cyl(7.5, 19, [0, 0, 38], STEEL, M, {rot: EASTWARD}).cyl(4, 6, [0, 0, 70], STEEL, M, {steps: 6});
  // Closes a street that is not for cars.
  // Along a canal: posts with a ball, a handrail and three bars; 4.2 m long, the water is on the side of +y. A lifebuoy hangs at the middle post.
  m = all.quayrail = new Model().cyl(3, 420, [-210, 0, 96], DARK, M, {rot: EASTWARD, steps: 10});
  for (const z of [24, 48, 72]) m.cyl(1.4, 412, [-206, 0, z], DARK, M, {rot: EASTWARD, steps: 6});
  for (const x of [-206, 0, 206]) m.box([8, 8, 98], [x, 0, 49], DARK, M, ZERO, 1).box([15, 15, 4], [x, 0, 2], DARK, M, ZERO, 1).ball(5.5, [x, 0, 103], [0.62, 0.44, 0.16], M, {sides: 10, rings: 7});
  for (let k = 0; k < 14; ++k) { const a = k / 14 * 2 * Math.PI; m.box([15.5, 6, 8], [Math.sin(a) * 27, -8, 56 + Math.cos(a) * 27], k % 7 < 2 ? [0.85, 0.85, 0.82] : [0.72, 0.09, 0.03], 0, [0, -a * 180 / Math.PI, 0], 2); }
  all.bollard = new Model().cyl(11, 92, [0, 0, 0], DARK, M, {steps: 12}).cyl(12, 7, [0, 0, 76], [0.75, 0.56, 0.2], M, {steps: 12}).cyl(11, 5, [0, 0, 92], DARK, M, {top: 6, steps: 12});
  all.planter = new Model().box([150, 150, 46], [0, 0, 23], [0.33, 0.32, 0.3], 0, ZERO, 5).box([128, 128, 4], [0, 0, 45], [0.05, 0.035, 0.025]);
  for (let i = 0; i < 7; ++i) { const a = i * 2.4, r = 14 + i * 6; all.planter.ball(26, [Math.cos(a) * r, Math.sin(a) * r, 58], [0.06, 0.15, 0.035], OF.leaf, {sides: 9, rings: 6, rough: 0.2, seed: i}).ball(7, [Math.cos(a) * r, Math.sin(a) * r, 86], [[0.75, 0.15, 0.1], [0.85, 0.6, 0.1], [0.7, 0.3, 0.55]][i % 3], OF.matte, {sides: 7, rings: 5}); }
  m = all.unit = new Model().box([200, 120, 110], [0, 0, 62], [0.4, 0.41, 0.42], M, ZERO, 3);
  for (const x of [-48, 48]) m.cyl(42, 8, [x, 0, 116], DARK, M).cyl(36, 3, [x, 0, 123], [0.12, 0.12, 0.13], M);
  m = all.tank = new Model().cyl(130, 250, [0, 0, 150], [0.2, 0.115, 0.06], OF.wood, {steps: 20}).cyl(140, 80, [0, 0, 400], [0.1, 0.1, 0.1], M, {top: 8, steps: 20});
  for (const z of [180, 260, 350]) m.cyl(133, 6, [0, 0, z], DARK, M, {steps: 20});
  for (const x of [-80, 80]) for (const y of [-80, 80]) m.box([12, 12, 152], [x, y, 76], DARK, M);
  // On the roofs (SIZES in houses.mjs): the front looks to +x, long along y.
  const TIN = [0.46, 0.47, 0.48], KERB_STONE = [0.36, 0.35, 0.33], CELLS = [0.012, 0.022, 0.06];
  m = all.solar = new Model();
  for (const y of [-52, 52]) {
    m.box([158, 100, 4], [0, y, 56], CELLS, OF.glass, [0, -24, 0]).box([162, 104, 3], [0.8, y, 53.5], TIN, M, [0, -24, 0]);
    for (const k of [-2, -1, 0, 1, 2]) m.box([156, 0.9, 0.8], [-0.9, y + k * 19.6, 58.2], TIN, M, [0, -24, 0]);
    for (const k of [-1, 0, 1]) m.box([0.9, 99, 0.8], [-0.9 + k * 47, y, 58.2 - k * 20.9], TIN, M, [0, -24, 0]);
  }
  for (const y of [-92, 0, 92]) m.box([5, 5, 84], [-58, y, 42], TIN, M).box([5, 5, 34], [58, y, 17], TIN, M).box([136, 6, 5], [0, y, 6], TIN, M).box([26, 22, 11], [-58, y, 5], KERB_STONE).box([26, 22, 11], [58, y, 5], KERB_STONE);
  all.seat = all.bench;
  m = all.garden = new Model().box([90, 210, 42], [0, 0, 25], WOOD, OF.wood, ZERO, 2).box([78, 198, 4], [0, 0, 45], [0.05, 0.035, 0.025]);
  for (const y of [-99, -33, 33, 99]) for (const x of [-44, 44]) m.box([5, 7, 46], [x, y, 24], WOOD.map(v => v * 0.7), OF.wood);
  for (let i = 0; i < 8; ++i) {
    const y = -84 + i * 24, x = i % 2 ? 14 : -14, bloom = [[0.75, 0.1, 0.12], [0.8, 0.55, 0.08], [0.5, 0.2, 0.55], [0.8, 0.75, 0.7]][i % 4];
    m.ball([25, 23, 22 + i * 5 % 9], [x, y, 60], [0.055 + i % 3 * 0.012, 0.15, 0.035], OF.leaf, {sides: 9, rings: 6, rough: 0.22, seed: i * 1.3});
    for (const k of [0, 1, 2]) m.ball(4.5, [x + Math.cos(i + k * 2.1) * 13, y + Math.sin(i + k * 2.1) * 13, 80 + k * 2], bloom, 0, {sides: 6, rings: 4});
  }
  m = all.duct = new Model().box([50, 176, 46], [0, 18, 46], TIN, M, ZERO, 2).box([50, 50, 62], [0, -88, 40], TIN, M, ZERO, 2);
  for (const y of [-58, 0, 58, 104]) m.box([56, 5, 52], [0, y, 46], [0.38, 0.39, 0.4], M);
  for (const y of [-30, 34, 92]) m.box([62, 7, 22], [0, y, 11], DARK, M);
  m.box([3, 40, 36], [26, -88, 46], DARK, M);
  for (let i = 0; i < 6; ++i) m.box([4, 40, 2], [28, -88, 32 + i * 6], TIN, M, [0, -32, 0]);
  m.cyl(17, 16, [0, 66, 68], TIN, M, {steps: 12}).ball([22, 22, 14], [0, 66, 88], [0.55, 0.56, 0.57], M, {sides: 12, rings: 6});
  m = all.skylight = new Model().box([150, 240, 26], [0, 0, 13], KERB_STONE, 0, ZERO, 2).box([80, 226, 2.5], [-34, 0, 42], [0.2, 0.26, 0.28], OF.glass, [0, 24, 0]).box([80, 226, 2.5], [34, 0, 42], [0.2, 0.26, 0.28], OF.glass, [0, -24, 0]).box([7, 232, 5], [0, 0, 59], TIN, M);
  for (const y of [-114, -57, 0, 57, 114]) m.box([80, 4, 5], [-34, y, 43], TIN, M, [0, 24, 0]).box([80, 4, 5], [34, y, 43], TIN, M, [0, -24, 0]);
  for (const y of [-113, 113]) m.box([70, 3, 20], [0, y, 34], TIN, M);
  m = all.mast = new Model().box([96, 96, 14], [0, 0, 7], KERB_STONE, 0, ZERO, 2).cyl(9, 400, [0, 0, 12], TIN, M, {top: 5, steps: 8});
  for (const [z, a] of [[330, 0], [330, 2.1], [330, 4.2]]) m.box([7, 17, 96], [Math.cos(a) * 26, Math.sin(a) * 26, z], [0.72, 0.73, 0.74], 0, [0, 0, a * 180 / Math.PI], 2).box([24, 4, 4], [Math.cos(a) * 13, Math.sin(a) * 13, z], TIN, M, [0, 0, a * 180 / Math.PI]);
  for (const [z, y, s] of [[210, 24, 30], [145, -22, 24]]) m.ball([7, s, s], [18, y, z], [0.7, 0.71, 0.72], 0, {sides: 14, rings: 8}).cyl(1.8, 24, [22, y, z], DARK, M, {rot: [0, -90, 0], steps: 6}).box([20, 5, 5], [6, y / 2, z], TIN, M);
  for (const a of [0.8, 2.9, 5]) m.box([5, 5, 210], [Math.cos(a) * 24, Math.sin(a) * 24, 108], DARK, M, [Math.sin(a) * 11, Math.cos(a) * 11, 0]);
  m.ball(5.5, [0, 0, 417], [1, 0.05, 0.03], OF.lamp, {sides: 10, rings: 6});
  // A place to land, 10 m wide.
  m = all.pad = new Model().cyl(500, 2.2, [0, 0, 0], [0.075, 0.085, 0.085], 0, {steps: 40});
  for (let i = 0; i < 40; ++i) { const a = (i + 0.5) / 40 * 2 * Math.PI; m.box([22, 64, 0.8], [Math.cos(a) * 440, Math.sin(a) * 440, 2.5], [0.72, 0.6, 0.16], 0, [0, 0, a * 180 / Math.PI]); if (i % 5 === 0) m.cyl(9, 9, [Math.cos(a) * 484, Math.sin(a) * 484, 0], DARK, M, {steps: 8}).ball(6, [Math.cos(a) * 484, Math.sin(a) * 484, 10], [1, 0.75, 0.3], OF.lamp, {sides: 8, rings: 5}); }
  for (const y of [-110, 110]) m.box([380, 46, 0.8], [0, y, 2.5], [0.78, 0.78, 0.76]);
  m.box([46, 180, 0.8], [0, 0, 2.5], [0.78, 0.78, 0.76]);
  // The house over the stairs: a frame round the way out, and a lamp above it.
  m = all.hutframe = new Model().box([12, 170, 8], [0, 0, 226], DARK, M).box([10, 60, 6], [10, 0, 221], [1, 0.85, 0.6], OF.lamp);
  for (const s of [-1, 1]) m.box([12, 8, 230], [0, s * 82, 115], DARK, M);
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
  for (const y of [-420, -140, 140, 420]) m.box([12, 12, 400], [-22, y, 200], DARK, M).box([9, 9, 300], [-90, y, 130], DARK, M, [0, -26, 0]);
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
  m = all.island = new Model().box([5, 193, 137], [0, 0, 76], PALE);
  for (const y of [-98, 98]) m.box([90, 4, 140], [0, y, 75], DARK, M);
  m.box([90, 200, 10], [0, 0, 5], DARK, M);
  for (const [k, z] of [10, 56, 102].entries()) for (const s of [-1, 1]) { m.box([40, 192, 3], [s * 23, 0, z], PALE, M); goods(m, s * 25, 190, z + 1.5, 36, 0, k * 17 + (s > 0 ? 5 : 9)); }
  m = all.counter = new Model().box([58, 210, 96], [-3, 0, 48], WOOD, OF.wood, ZERO, 1).box([70, 220, 6], [0, 0, 101], [0.16, 0.15, 0.14], 0, ZERO, 1.5).box([3, 200, 60], [27, 0, 50], [0.45, 0.45, 0.45], OF.tint);
  m.box([34, 30, 5], [-6, -62, 106], DARK, M).box([4, 34, 26], [2, -62, 122], DARK, 0, [0, -14, 0], 1).box([1, 30, 21], [-1, -62, 122], [0.25, 0.5, 0.55], OF.lamp, [0, -14, 0]).cyl(7, 14, [0, 48, 104], [0.6, 0.55, 0.4], 0, {steps: 10}).box([24, 34, 8], [2, 78, 108], GOODS[0]);
  m = all.table = new Model().cyl(4, 70, [0, 0, 2], DARK, M, {steps: 8}).cyl(26, 2, [0, 0, 0], DARK, M).cyl(40, 4, [0, 0, 72], WOOD, OF.wood, {steps: 18}).cyl(4, 9, [12, 10, 76], PALE, 0, {steps: 8}).cyl(4, 9, [-10, -14, 76], GOODS[0], 0, {steps: 8});
  for (const s of [-1, 1]) m.cyl(19, 7, [0, s * 73, 43], [0.4, 0.4, 0.4], OF.tint, {steps: 12}).cyl(3, 43, [0, s * 73, 0], DARK, M, {steps: 6}).cyl(17, 2, [0, s * 73, 0], DARK, M, {steps: 12}).box([4, 34, 30], [-17, s * 73, 66], [0.4, 0.4, 0.4], OF.tint, ZERO, 1);
  m = all.sofa = new Model().box([80, 186, 26], [2, 0, 25], [0.4, 0.4, 0.4], OF.tint, ZERO, 5).box([20, 186, 50], [-31, 0, 53], [0.4, 0.4, 0.4], OF.tint, [0, 8, 0], 6);
  for (const s of [-1, 1]) m.box([78, 20, 34], [2, s * 84, 44], [0.4, 0.4, 0.4], OF.tint, ZERO, 5).box([58, 70, 12], [10, s * 36, 43], [0.46, 0.46, 0.46], OF.tint, ZERO, 4);
  m.box([70, 170, 8], [0, 0, 8], DARK);
  m = all.crates = new Model();
  for (const [x, y, z, s, c] of [[0, -38, 0, 72, 0.9], [2, 39, 0, 70, 1.15], [-4, -30, 72, 66, 1.05], [8, 42, 70, 48, 0.8]]) {
    const t = WOOD.map(v => v * c * 1.25);
    m.box([s, s, s], [x, y, z + s / 2], t, OF.wood);
    for (const q of [-1, 1]) m.box([s + 3, 7, s + 1], [x, y + q * (s / 2 - 3), z + s / 2], WOOD, OF.wood).box([s + 2, s + 2, 7], [x, y, z + s / 2 + q * (s / 2 - 4)], WOOD, OF.wood);
  }
  m = all.plant = new Model().cyl(20, 44, [0, 0, 0], [0.55, 0.52, 0.48], 0, {top: 27}).cyl(26, 2, [0, 0, 42.8], [0.05, 0.035, 0.025]).cyl(2.5, 50, [0, 0, 44], [0.12, 0.08, 0.04], OF.bark, {steps: 6});
  for (let i = 0; i < 6; ++i) m.ball([20, 20, 24], [Math.cos(i * 2.4) * (i ? 12 : 0), Math.sin(i * 2.4) * (i ? 12 : 0), 92 + i * 7], [0.05, 0.15, 0.04], OF.leaf, {sides: 8, rings: 6, rough: 0.2, seed: i});
  m = all.bed = new Model().box([86, 196, 10], [0, 0, 42], [0.5, 0.52, 0.54], M, ZERO, 1).box([82, 190, 16], [0, 0, 55], [0.75, 0.77, 0.78], 0, ZERO, 5).box([84, 120, 5], [0, 34, 64], [0.22, 0.42, 0.45], 0, ZERO, 2).box([60, 36, 10], [0, -74, 67], [0.8, 0.8, 0.8], 0, ZERO, 4).box([88, 4, 42], [0, -99, 57], [0.6, 0.62, 0.64], M, ZERO, 1).box([88, 4, 26], [0, 99, 49], [0.6, 0.62, 0.64], M, ZERO, 1);
  for (const x of [-36, 36]) for (const y of [-84, 84]) m.cyl(3, 38, [x, y, 0], DARK, M, {steps: 6});
  m = all.locker = new Model().box([48, 200, 190], [0, 0, 99], [0.2, 0.26, 0.32], M).box([44, 196, 8], [0, 0, 4], DARK);
  for (let i = 0; i < 5; ++i) { const y = -80 + i * 40; m.box([3, 37, 182], [24, y, 99], [0.26, 0.33, 0.4], M, ZERO, 1).box([4, 3, 14], [26, y + 13, 100], STEEL, M); for (const z of [168, 173, 178]) m.box([1, 20, 2], [26, y, z], DARK); }
  // Stairs: 20 steps up towards -x with an edge of brass, a handrail with two bars on every step, and a railing round the opening in the floor above.
  m = all.stairs = new Model();
  for (let i = 0; i < 20; ++i) m.box([28, 148, 17 * i + 13], [266 - 28 * i, 0, (17 * i + 13) / 2], [0.36, 0.35, 0.33]).box([31, 148, 4], [267 - 28 * i, 0, 17 * i + 15], WOOD, OF.wood).box([3, 146, 1], [280.5 - 28 * i, 0, 17 * i + 17.2], BRASS, M);
  for (const s of [-1, 1]) {
    m.box([655, 5, 30], [0, s * 77, 166], DARK, M, [0, -31.26, 0]).box([642, 7, 6], [0, s * 76, 268], WOOD, OF.wood, [0, -31.26, 0], 2.4).box([640, 2.4, 2.4], [0, s * 76, 192], DARK, M, [0, -31.26, 0]);
    for (let i = 0; i < 20; ++i) for (const [x, h] of [[273, 82], [259, 90]]) m.box([2, 2, h], [x - 28 * i, s * 76, 17 * i + 17 + h / 2], DARK, M);
    // Posts with a ball at the foot, at the head and at the corners of the opening.
    for (const [x, z, h] of [[277, 0, 112], [-277, 322, 118], [277, 340, 100]]) m.box([9, 9, h], [x, s * 76, z + h / 2], WOOD, OF.wood, ZERO, 1).box([11.5, 11.5, 2.5], [x, s * 76, z + h + 1], WOOD, OF.wood, ZERO, 0.8).ball(5, [x, s * 76, z + h + 6], WOOD, OF.wood, {sides: 10, rings: 7});
    m.box([548, 7, 6], [0, s * 76, 434], WOOD, OF.wood, ZERO, 2.4).box([554, 6, 4], [0, s * 76, 342], WOOD, OF.wood).box([550, 2.4, 2.4], [0, s * 76, 420], DARK, M);
    for (let i = 1; i < 39; ++i) m.box([2, 2, 88], [-277 + 14.2 * i, s * 76, 388], DARK, M);
  }
  m.box([7, 146, 6], [277, 0, 434], WOOD, OF.wood, ZERO, 2.4).box([6, 150, 4], [277, 0, 342], WOOD, OF.wood).box([2.4, 148, 2.4], [277, 0, 420], DARK, M);
  for (let i = 1; i < 11; ++i) m.box([2, 2, 88], [277, -76 + i * 13.8, 388], DARK, M);
  // Door: the frame covers the cut in the wall, two leaves of glass slide into the wall. x looks to the street, 0 is the outer face.
  m = all.doorframe = new Model();
  for (const s of [-1, 1]) m.box([42, 9, 251], [-15, s * 87, 125], DARK, M);
  m.box([42, 183, 9], [-15, 0, 249], DARK, M).box([44, 172, 3], [-14, 0, 1], [0.1, 0.1, 0.1], M).box([14, 120, 5], [13, 0, 249], [1, 0.8, 0.5], OF.lamp);
  m = all.doorleaf = new Model().box([3, 78, 226], [0, -40, 120], [0.1, 0.13, 0.14], OF.glass);
  for (const y of [-3, -79]) m.box([5, 7, 238], [0, y, 120], DARK, M);
  for (const z of [6, 235]) m.box([5, 80, 10], [0, -41, z], DARK, M);
  m.box([11, 4, 50], [0, -68, 112], STEEL, M);
  m = all.ceilinglamp = new Model().box([34, 150, 7], [0, 0, -4], [0.6, 0.6, 0.6], M, ZERO, 1).box([27, 144, 2], [0, 0, -8], [1, 0.93, 0.8], OF.lamp);
  // Rugs, pictures and clocks (accentsOf in trims.mjs): a rug lies with its middle at 0, the others hang on a wall at x = 0 with their middle at 0.
  const CREAM = [0.78, 0.74, 0.66], EAST = [0, -90, 0];
  m = all.rug = new Model().box([120, 200, 1], [0, 0, 0.5], [0.42, 0.40, 0.40], OF.tint).box([108, 188, 1], [0, 0, 0.8], CREAM).box([102, 182, 1], [0, 0, 1.1], [0.34, 0.32, 0.32], OF.tint);
  for (const y of [-60, 0, 60]) m.box([44, 44, 1], [0, y, 1.4], CREAM, 0, [0, 0, 45]).box([32, 32, 1], [0, y, 1.7], [0.55, 0.52, 0.52], OF.tint, [0, 0, 45]);
  for (const y of [-103, 103]) for (let k = 0; k < 15; ++k) m.box([2, 7, 0.5], [-56 + k * 8, y, 0.4], CREAM);
  m = all.picture = new Model().box([4, 74, 94], [2, 0, 0], [0.09, 0.05, 0.03], 0, ZERO, 1).box([1, 66, 86], [4, 0, 0], [0.8, 0.78, 0.73]).box([1, 46, 58], [4.4, 0, 4], [0.5, 0.62, 0.68]);
  m.box([1, 46, 20], [4.8, 0, -15], [0.6, 0.6, 0.6], OF.tint).box([1, 26, 26], [4.7, -8, -5], [0.3, 0.3, 0.3], OF.tint, [45, 0, 0]).cyl(7, 1, [4.6, 11, 20], [0.92, 0.62, 0.18], 0, {rot: EAST, steps: 16});
  m = all.print = new Model().box([4, 98, 66], [2, 0, 0], [0.5, 0.42, 0.3], 0, ZERO, 1).box([1, 90, 58], [4, 0, 0], [0.82, 0.8, 0.76]);
  for (const [y, w, h, c, of] of [[-32, 14, 40, [0.1, 0.1, 0.12], 0], [-14, 14, 26, [0.8, 0.8, 0.8], OF.tint], [4, 14, 46, [0.45, 0.45, 0.45], OF.tint], [22, 14, 32, [0.85, 0.55, 0.12], 0], [36, 6, 44, [0.1, 0.1, 0.12], 0]]) m.box([1, w, h], [4.4, y, (h - 48) / 2], c, of);
  m = all.clock = new Model().cyl(23, 5, [0, 0, 0], DARK, M, {rot: EAST, steps: 28}).cyl(20.5, 0.6, [5, 0, 0], [0.86, 0.85, 0.81], 0, {rot: EAST, steps: 28});
  for (let k = 0; k < 12; ++k) { const a = k * Math.PI / 6; m.box([0.6, k % 3 ? 1 : 2, 4], [5.9, Math.sin(a) * 17, Math.cos(a) * 17], DARK, 0, [-k * 30, 0, 0]); }
  m.box([0.6, 1.8, 13], [6.3, -4.4, 4], DARK, 0, [48, 0, 0]).box([0.6, 1.2, 18], [6.6, 4, 7], DARK, 0, [-30, 0, 0]).cyl(1.8, 1.2, [6, 0, 0], [0.75, 0.3, 0.06], 0, {rot: EAST, steps: 10});
  const cross = [0.8, 0.03, 0.03];
  all.cross = new Model().box([10, 300, 100], [4, 0, 0], cross, OF.lamp, ZERO, 2).box([10, 100, 300], [5, 0, 0], cross, OF.lamp, ZERO, 2);
  all.canopy = new Model().box([240, 900, 24], [0, 0, 0], [0.6, 0.6, 0.58], 0, ZERO, 3).box([6, 902, 10], [118, 0, -8], DARK, M);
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
  // What every building has at its walls, windows and ceilings. The way out can be read from inside, so its letters run towards -y.
  const WHITE = [0.8, 0.8, 0.77], RED = [0.62, 0.035, 0.025];
  m = all.radiator = new Model().box([3, 88, 44], [7, 0, 0], WHITE, 0, ZERO, 1).cyl(1.6, 16, [8, -47, -38], WHITE, M, {steps: 8}).cyl(1.6, 16, [8, 47, -38], WHITE, M, {steps: 8}).cyl(2.8, 6, [8, 47, 18], WHITE, 0, {steps: 10});
  for (let i = 0; i < 11; ++i) m.box([6, 5.4, 48], [8, -40 + 8 * i, 0], WHITE, 0, ZERO, 1.6);
  for (const y of [-34, 34]) m.box([6, 3, 5], [3, y, 12], DARK, M);
  m = all.curtain = new Model().cyl(1.7, 250, [10, -125, 108], [0.4, 0.29, 0.13], M, {rot: [-90, 0, 0], steps: 8});
  for (const s of [-1, 1]) {
    m.ball(3.4, [10, s * 126, 108], [0.4, 0.29, 0.13], M, {sides: 8, rings: 6}).box([10, 2, 3], [5, s * 119, 108], [0.4, 0.29, 0.13], M);
    for (let k = 0; k < 6; ++k) m.box([5, 5.2, 210], [9 + (k % 2 ? 2.6 : -1.4), s * (91 + 4.6 * k), 2], [0.44, 0.42, 0.40], OF.tint, ZERO, 1.8);
    m.box([11, 27, 5], [9.6, s * 102.5, -22], [0.7, 0.66, 0.55], OF.tint, ZERO, 1.5);
  }
  m = all.blind = new Model().box([9, 206, 9], [6, 0, -3], WHITE, M, ZERO, 1).box([4, 200, 3], [6, 0, -99], WHITE, M, ZERO, 1).cyl(0.4, 96, [11, 92, -100], WHITE, 0, {steps: 6}).cyl(1.3, 5, [11, 92, -104], WHITE, 0, {steps: 8});
  for (let k = 0; k < 15; ++k) m.box([5, 199, 0.8], [6, 0, -11 - 6 * k], [0.74, 0.72, 0.66], 0, [0, 38, 0]);
  m = all.exit = new Model().box([7, 70, 26], [3.5, 0, 0], [0.12, 0.13, 0.13], M, ZERO, 1).box([1, 65, 21.5], [7.2, 0, 0], [0.02, 0.42, 0.16], OF.lamp);
  const letters = {E: [[2, 13, -4, 0], [8, 2.2, 0, 5.4], [7, 2.2, -0.5, 0], [8, 2.2, 0, -5.4]], X: [[2, 14.6, 0, 0, 33], [2, 14.6, 0, 0, -33]], I: [[2.2, 13, 0, 0]], T: [[2.2, 13, 0, 0], [9.5, 2.2, 0, 5.4]]};
  [...'EXIT'].forEach((c, k) => { for (const [w, h, y, z, turn = 0] of letters[c]) m.box([0.8, w, h], [7.7, [22, 7.5, -5.5, -18][k] - y, z], [0.95, 1, 0.95], OF.lamp, [turn, 0, 0]); });
  m = all.switch = new Model().box([1.6, 9, 13], [0.8, 0, 0], WHITE, 0, ZERO, 0.6).box([1.4, 5.2, 8.4], [1.9, 0, 0], [0.86, 0.86, 0.83], 0, [0, 6, 0], 0.4).box([0.6, 1.2, 1.2], [2.4, 0, -2.6], [1, 0.3, 0.1], OF.lamp);
  m = all.socket = new Model().box([1.6, 17, 9], [0.8, 0, 0], WHITE, 0, ZERO, 0.6);
  for (const y of [-4, 4]) m.cyl(3.1, 0.5, [1.6, y, 0], [0.62, 0.62, 0.6], 0, {rot: EAST, steps: 12}).box([0.4, 0.9, 0.9], [2.1, y - 1.2, 0], BLACK).box([0.4, 0.9, 0.9], [2.1, y + 1.2, 0], BLACK);
  m = all.extinguisher = new Model().cyl(7.5, 40, [11, 0, -30], RED, 0, {steps: 16}).cyl(7.5, 7, [11, 0, 10], RED, 0, {top: 3, steps: 16}).cyl(2.4, 5, [11, 0, 17], DARK, M, {steps: 10}).box([12, 3, 2], [15, 0, 23], DARK, M, [0, 14, 0]).box([11, 3, 2], [15, 0, 19], DARK, M);
  m.cyl(1.1, 34, [14, 7.4, -16], BLACK, 0, {steps: 8}).box([4, 17, 3], [3, 0, 4], DARK, M).box([0.6, 9, 13], [18.4, 0, -10], [0.85, 0.83, 0.75]);
  m.box([1, 19, 19], [0.8, 0, 52], RED).box([0.6, 15.5, 1.4], [1.5, 0, 45.5], WHITE).cyl(3, 9, [1.5, 3, 47.5], WHITE, 0, {top: 2, steps: 8}).box([0.6, 2.4, 9], [1.6, -3.6, 53], WHITE, 0, [24, 0, 0]).box([0.6, 2, 6], [1.6, -5.4, 51], WHITE, 0, [-20, 0, 0]);
  m = all.vent = new Model().box([62, 62, 2], [0, 0, -1], [0.72, 0.72, 0.7], M, ZERO, 0.8).box([52, 52, 1], [0, 0, -2.2], BLACK);
  for (let k = 0; k < 7; ++k) m.box([5.5, 52, 1], [-23 + 7.7 * k, 0, -3.2], [0.72, 0.72, 0.7], M, [0, -26, 0]);
  m = all.detector = new Model().cyl(7, 2, [0, 0, -2], WHITE, 0, {steps: 18}).cyl(4, 3.4, [0, 0, -5.4], WHITE, 0, {top: 6, steps: 18}).ball(0.8, [4.4, 0, -4.6], [1, 0.12, 0.05], OF.lamp, {sides: 6, rings: 4});
  m = all.mat = new Model().box([92, 154, 1.2], [0, 0, 0.6], BLACK, 0, ZERO, 0.5).box([82, 144, 0.8], [0, 0, 1.3], [0.12, 0.1, 0.085]);
  for (let k = 0; k < 9; ++k) m.box([3, 142, 0.6], [-36 + 9 * k, 0, 1.8], [0.2, 0.17, 0.14]);
  m = all.notice = new Model().box([3, 112, 78], [1.5, 0, 0], [0.4, 0.4, 0.42], M, ZERO, 0.8).box([1, 105, 71], [3, 0, 0], [0.42, 0.26, 0.13]);
  for (const [y, z, w, h, turn, c] of [[-38, 14, 21, 29, 2, WHITE], [-36, -20, 24, 17, -3, [0.75, 0.62, 0.15]], [-10, 8, 23, 32, -2, WHITE], [-8, -24, 18, 13, 5, [0.2, 0.45, 0.6]], [16, 18, 21, 15, 3, [0.7, 0.3, 0.2]], [17, -10, 21, 29, -1, WHITE], [40, 6, 20, 28, 2, [0.72, 0.8, 0.7]], [40, -22, 14, 14, -6, [0.8, 0.7, 0.2]]]) {
    m.box([0.4, w, h], [3.8, y, z], c, 0, [turn, 0, 0]).ball(1.1, [4.4, y, z + h * 0.42], RED, 0, {sides: 6, rings: 4});
    if (h > 25) for (let k = 0; k < 5; ++k) m.box([0.2, w * (k ? 0.72 : 0.5), k ? 1 : 2.4], [4.1, y, z + h * 0.26 - k * 4], DARK, 0, [turn, 0, 0]);
  }
  m = all.pendant = new Model().cyl(5, 2.5, [0, 0, -2.5], DARK, M, {steps: 14}).cyl(0.6, 90, [0, 0, -92], BLACK, 0, {steps: 6}).cyl(3, 7, [0, 0, -98], [0.62, 0.44, 0.16], M, {steps: 10}).cyl(21, 19, [0, 0, -116], [0.42, 0.40, 0.40], OF.tint, {top: 4, steps: 20}).cyl(19.5, 0.8, [0, 0, -115.4], [1, 0.82, 0.55], OF.lamp, {steps: 20});
  return all;
}

// ---- the other maps ----------------------------------------------------------------------------

/** Trees 3 and 4 are pines, 5 and 6 palms, 7 and 8 cacti, 9 and 10 bare ones; see TREES in city.mjs. */
function moreTrees() {
  const all = {}, L = OF.leaf, B = OF.bark;
  for (const far of [0, 1]) {
    const t = far ? 'far' : 'tree', steps = far ? 7 : 14;
    [[11, 760, 185, 6], [10, 960, 150, 8]].forEach(([trunk, high, wide, floors], k) => {
      const m = all[t + (3 + k)] = new Model(), n = far ? 3 : floors;
      m.cyl(trunk * 1.3, high * 0.5, [0, 0, -5], [0.13, 0.085, 0.055], B, {top: trunk * 0.7, steps: far ? 5 : 8, caps: false});
      for (let i = 0; i < n; ++i) {
        const q = i / n, r = wide * (1 - q * 0.82), z = 115 + (high - 150) * q, h = (high - z) * (far ? 0.62 : 0.5) + 40, a = i * 1.7;
        m.cyl(r, h, [Math.cos(a) * 5, Math.sin(a) * 5, z], [0.082, 0.135, 0.040].map(v => v * (0.82 + 0.34 * q)), L, {top: i === n - 1 ? 1 : r * 0.24, steps, caps: !far});
        if (!far) for (let b = 0; b < 9; ++b) { const c = b / 9 * 6.283 + i; m.ball([r * 0.27, r * 0.27, 17], [Math.cos(c) * r * 0.82, Math.sin(c) * r * 0.82, z + 6], [0.082, 0.135, 0.040].map(v => v * (0.75 + 0.34 * q)), L, {sides: 6, rings: 4, rough: 0.2, seed: b + i}); }
      }
    });
    [[640, 0.10, 11], [500, -0.17, 9]].forEach(([high, lean, fronds], k) => {
      const m = all[t + (5 + k)] = new Model(), n = far ? 3 : 7, bark = [0.27, 0.20, 0.13], at = q => [lean * high * q * q, 0.04 * high * q * q, high * q];
      for (let i = 0; i < n; ++i) {
        const a = at(i / n), b = at((i + 1) / n), l = Math.hypot(b[0] - a[0], b[1] - a[1], b[2] - a[2]), way = Math.atan2(b[0] - a[0], b[2] - a[2]) * 180 / Math.PI;
        m.cyl(16 - 6 * i / n, l + 4, [a[0], a[1], a[2] - 4], bark, B, {top: 15 - 6 * (i + 1) / n, rot: [0, -way, 0], steps: far ? 5 : 9, caps: false});
      }
      const c = at(1), count = far ? 7 : fronds;
      for (let i = 0; i < count; ++i) {
        const a = i / count * 360 + k * 13, up = 34 - i % 3 * 17;
        let p = [...c], tilt = up;
        for (const [q, [long, wide]] of (far ? [[130, 62], [140, 44]] : [[80, 40], [85, 58], [80, 46], [62, 24]]).entries()) {
          const d = spin([1, 0, 0], [0, tilt, a]), mid = p.map((v, j) => v + d[j] * long / 2);
          for (const s of far ? [0] : [-1, 1]) m.box([long + 7, far ? wide : wide / 2, 2.5], mid.map((v, j) => v + spin([0, s * wide / 4, -Math.abs(s) * wide * 0.09], [0, tilt, a])[j]), [0.09, 0.15, 0.036].map(v => v * (1.12 - q * 0.1)), L, [s * -24, tilt, a]);
          p = p.map((v, j) => v + d[j] * long);
          tilt -= far ? 48 : 27;
        }
      }
      if (!far) for (let i = 0; i < 4; ++i) m.ball(12, [c[0] + Math.cos(i * 1.7) * 17, c[1] + Math.sin(i * 1.7) * 17, c[2] - 12], [0.16, 0.10, 0.045], B, {sides: 8, rings: 6});
    });
    const green = [0.085, 0.135, 0.050], limb = (m, x, y, z, r, h) => m.cyl(r, h, [x, y, z], green, L, {steps: far ? 6 : 12, caps: false}).ball([r, r, r], [x, y, z + h], green, L, {sides: far ? 6 : 12, rings: far ? 4 : 7});
    let m = all[t + 7] = new Model();
    limb(m, 0, 0, -5, 27, 395);
    for (const [s, z, out, up] of [[1, 165, 82, 150], [-1, 220, 74, 108]]) { m.cyl(17, out, [0, 0, z], green, L, {rot: [s * -90, 0, 0], steps: far ? 6 : 10, caps: false}).ball(18, [0, s * out, z], green, L, {sides: far ? 6 : 10, rings: far ? 4 : 6}); limb(m, 0, s * out, z, 17, up); }
    m = all[t + 8] = new Model();
    for (const [x, y, r, h] of [[0, 0, 44, 62], [66, 22, 30, 40], [-30, 62, 26, 34], [-58, -34, 34, 46]]) m.ball([r, r, h], [x, y, h * 0.8], green, L, {sides: far ? 7 : 14, rings: far ? 4 : 8, rough: 0.05, seed: x});
    if (!far) for (let i = 0; i < 5; ++i) m.ball(6, [Math.cos(i * 1.3) * 15, Math.sin(i * 1.3) * 15, 112], [0.75, 0.16, 0.28], 0, {sides: 6, rings: 4});
    [[0.13, 0.115, 0.105, 3], [0.17, 0.15, 0.135, 8]].forEach(([r, g, b, seed], k) => {
      const m = all[t + (9 + k)] = new Model(), rand = (q => () => (q = Math.imul(q ^ q >>> 15, 0x2c1b3c6d) + 0x9e3779b9 >>> 0) / 4294967296)(seed * 977);
      const branch = (p, long, thick, tilt, turn, left) => {
        const d = spin([0, 0, 1], [0, -tilt, turn]);
        m.cyl(thick, long, p, [r, g, b], B, {top: thick * 0.62, rot: [0, -tilt, turn], steps: far || left < 2 ? 4 : 8, caps: false});
        const e = p.map((v, j) => v + d[j] * long * 0.97);
        if (left) for (let i = 0, n = left > 2 ? 4 : 3; i < n; ++i) branch(e, long * (0.60 + 0.16 * rand()), thick * 0.58, Math.min(98, tilt + 16 + 26 * rand()), turn + i / n * 360 + 70 * rand(), left - 1);
      };
      branch([0, 0, -5], 215 + k * 50, 17, 3, 40, far ? 2 : 3);
    });
  }
  return all;
}

/** What stands on the horizon, 1 m high and with a radius of 1 m; the frame makes it big. Rock, snow and fire by the height. */
/** What stands on the Moon and on Mars instead of trees and hedges: plants under glass, boulders, a row of stones, a bed under a low roof of glass. */
function beyond() {
  const all = {}, white = [0.62, 0.63, 0.65], dark = [0.10, 0.10, 0.11], leaf = [0.10, 0.24, 0.06];
  /** A boulder: a ball that has lost pieces along flat cracks, with hard edges between its sides. */
  const stone = (m, r, at, seed, far) => {
    const sides = far ? 7 : 13, rings = far ? 4 : 8, P = [], cuts = Array.from({length: 9}, (_, k) => { const a = seed * 1.9 + k * 2.4, z = Math.sin(seed * 3.1 + k * 1.7) * 0.75 + 0.15, q = Math.sqrt(Math.max(0, 1 - Math.min(1, z * z))); return [Math.cos(a) * q, Math.sin(a) * q, z, 0.70 + 0.16 * Math.abs(Math.sin(seed + k * 5.3))]; });
    for (let i = 0; i <= rings; ++i) for (let k = 0; k <= sides; ++k) {
      const t = i / rings * Math.PI, a = (k % sides + (i % 2) * 0.5) / sides * 2 * Math.PI, u = [Math.sin(t) * Math.cos(a), Math.sin(t) * Math.sin(a), -Math.cos(t)];
      let f = 1;
      for (const [x, y, z, d] of cuts) { const q = u[0] * x + u[1] * y + u[2] * z; if (q > 0) f = Math.min(f, d / q); }
      f *= 1 + 0.05 * Math.sin(u[0] * 9 + seed) * Math.sin(u[1] * 8 - seed * 2 + u[2] * 7);
      P.push(u.map((v, j) => v * r[j] * f * 1.12 + at[j]));
    }
    const w = sides + 1;
    for (let i = 0; i < rings; ++i) for (let k = 0; k < sides; ++k) for (const t of [[i * w + k, i * w + k + 1, (i + 1) * w + k], [i * w + k + 1, (i + 1) * w + k + 1, (i + 1) * w + k]]) {
      const [a, b, c] = t.map(q => P[q]), u = b.map((v, j) => v - a[j]), v = c.map((q, j) => q - a[j]), n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]], l = Math.hypot(...n);
      if (l < 1e-3) continue;
      const out = n[0] * (a[0] - at[0]) + n[1] * (a[1] - at[1]) + n[2] * (a[2] - at[2]) < 0 ? -1 : 1, tone = 0.42 * (0.90 + 0.16 * Math.abs(Math.sin(i * 7.1 + k * 3.3 + seed)));
      m.idx.push(...[a, b, c].map(p => m.add(p, n.map(q => q / l * out), [tone, tone, tone], OF.tint)));
    }
    return m;
  };
  for (const far of [0, 1]) {
    const t = far ? 'far' : 'tree', steps = far ? 8 : 18;
    for (const k of [0, 1]) {
      const m = all[t + (11 + k)] = new Model(), R = 44, foot = 74;
      m.cyl(40, 14, [0, 0, 0], dark, 0, {top: 36, steps}).cyl(22, foot - 26, [0, 0, 14], white, OF.metal, {steps, caps: false}).cyl(24, 20, [0, 0, foot - 20], white, OF.metal, {top: 46, steps, caps: false}).cyl(47, 9, [0, 0, foot], white, OF.metal, {steps});
      m.cyl(40, 5, [0, 0, foot + 7], [0.10, 0.07, 0.05], 0, {steps});
      // The frame of the glass, and a lamp in its top for the plant.
      if (!far) for (let i = 0; i < 6; ++i) {
        const a = i * 60;
        for (let q = 0; q < 5; ++q) { const t0 = q * 18, t1 = t0 + 18, c = Math.PI / 180, p = [Math.cos(t0 * c) * R, Math.sin(t0 * c) * R * 1.55], u = [Math.cos(t1 * c) * R, Math.sin(t1 * c) * R * 1.55], l = Math.hypot(u[0] - p[0], u[1] - p[1]), tilt = Math.atan2(u[1] - p[1], u[0] - p[0]) * 180 / Math.PI, mid = spin([(p[0] + u[0]) / 2, 0, (p[1] + u[1]) / 2 + foot + 9], [0, 0, a]);
          m.box([l + 1, 2.2, 2.2], mid, white, OF.metal, [0, tilt, a]); }
      }
      if (!far) for (let i = 0; i < 12; ++i) { const a = i * 30 + 15; m.box([R * 0.5, 1.8, 1.8], spin([R * 0.80 * 0.966, 0, foot + 9 + R * 1.55 * 0.6], [0, 0, a]), white, OF.metal, [0, 0, a + 90]); }
      m.cyl(9, 7, [0, 0, foot + 9 + R * 1.55 - 4], white, OF.metal, {steps: far ? 5 : 10}).cyl(7, 1.5, [0, 0, foot + 9 + R * 1.55 - 6], [2.2, 1.9, 1.3], OF.lamp, {steps: 8});
      if (k) { // a small tree with fruit
        m.cyl(3.4, 26, [0, 0, foot + 10], [0.16, 0.10, 0.06], OF.bark, {top: 2.4, steps: 6});
        m.ball([24, 24, 19], [0, 0, foot + 44], leaf, OF.leaf, {sides: far ? 6 : 11, rings: far ? 4 : 7, rough: 0.12, seed: 4});
        if (!far) for (let i = 0; i < 7; ++i) m.ball(3.4, [Math.cos(i * 2.4) * 21, Math.sin(i * 2.4) * 21, foot + 36 + i * 3 % 14], [0.72, 0.20, 0.04], 0, {sides: 6, rings: 4});
      } else for (let i = 0; i < (far ? 4 : 13); ++i) { // salad and herbs
        const a = i * 2.4, r = 5 + 23 * Math.sqrt(i / 13);
        m.ball([9, 9, 13 - r * 0.16], [Math.cos(a) * r, Math.sin(a) * r, foot + 18], leaf.map((v, j) => v * (0.8 + i % 4 * 0.16) + (j ? 0 : i % 3 * 0.05)), OF.leaf, {sides: 7, rings: 5, rough: 0.22, seed: i});
      }
    }
    let m = all[t + 13] = new Model();
    stone(m, [82, 68, 62], [0, 0, 34], 2, far); stone(m, [30, 26, 24], [86, 40, 12], 5, far); if (!far) stone(m, [16, 18, 13], [-60, 74, 6], 9, far);
    m = all[t + 14] = new Model();
    stone(m, [62, 74, 78], [6, 0, 42], 7, far); stone(m, [44, 38, 34], [-62, -46, 20], 11, far); if (!far) { stone(m, [20, 17, 15], [58, -66, 8], 3, far); stone(m, [13, 12, 9], [-20, 84, 4], 1, far); }
  }
  let m = all.stones = new Model();
  for (let i = 0; i < 7; ++i) { const x = -84 + i * 28, h = 17 + (i * 7) % 5 * 5; stone(m, [17 + i * 3 % 4 * 2, 15 + i % 3 * 3, h], [x, Math.sin(i * 2.1) * 6, h * 0.55], i * 3 + 1, true); }
  m = all.glassbed = new Model();
  m.box([190, 190, 46], [0, 0, 23], white, OF.metal, ZERO, 6).box([170, 170, 6], [0, 0, 46], [0.10, 0.07, 0.05]);
  for (let i = 0; i < 25; ++i) m.ball([15, 15, 15 + i * 7 % 5 * 4], [(i % 5 - 2) * 32, (Math.floor(i / 5) - 2) * 32, 58], i % 6 === 2 ? [0.55, 0.12, 0.30] : leaf.map(v => v * (0.75 + i * 5 % 7 * 0.09)), OF.leaf, {sides: 7, rings: 5, rough: 0.2, seed: i});
  for (const s of [-1, 1]) for (const q of [-1, 0, 1]) { m.box([3, 116, 3], [q * 92, s * 47, 46 + 36], white, OF.metal, [s * -38, 0, 0]); m.box([188, 3, 3], [0, s * 93, 47], white, OF.metal); }
  m.box([190, 4, 4], [0, 0, 118], white, OF.metal);
  return all;
}
function horizon() {
  const all = {}, wave = (a, z, seed) => Math.sin(a * 3 + seed) * 0.5 + Math.sin(a * 7 + z * 9 + seed * 2.3) * 0.3 + Math.sin(a * 13 - z * 14 + seed * 4.1) * 0.2;
  const make = (sides, rings, shape, paint, smooth = false) => {
    const m = new Model(), P = [], faces = [], sum = new Map(), spot = p => p.map(v => v.toFixed(2)).join(); // smooth: one normal for all corners at one place
    for (let i = 0; i <= rings; ++i) for (let k = 0; k <= sides; ++k) { const a = (k % sides) / sides * 2 * Math.PI, [r, z] = shape(i / rings, a); P.push([Math.cos(a) * r * 100, Math.sin(a) * r * 100, z * 100]); }
    const w = sides + 1;
    for (let i = 0; i < rings; ++i) for (let k = 0; k < sides; ++k) for (const t of [[i * w + k, i * w + k + 1, (i + 1) * w + k], [i * w + k + 1, (i + 1) * w + k + 1, (i + 1) * w + k]]) {
      const [a, b, c] = t.map(q => P[q]), u = b.map((v, j) => v - a[j]), v = c.map((q, j) => q - a[j]);
      let n = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]];
      const l = Math.hypot(...n);
      if (l < 1e-6) continue;
      n = n.map(q => q / l * (n[2] < 0 ? -1 : 1));
      const [color, of] = paint((a[2] + b[2] + c[2]) / 300, n, i * 31 + k);
      faces.push([[a, b, c], n, color, of]);
      if (smooth) for (const p of [a, b, c]) { const s = sum.get(spot(p)) || [0, 0, 0]; sum.set(spot(p), s.map((q, j) => q + n[j])); }
    }
    for (const [corners, n, color, of] of faces) m.idx.push(...corners.map(p => { const s = smooth ? sum.get(spot(p)) : n, l = Math.hypot(...s); return m.add(p, s.map(q => q / l), color, of); }));
    return m;
  };
  const tone = (c, k) => c.map(v => v * (0.88 + (k * 37 % 11) / 45));
  /** Smooth noise from -1 to 1, and sharp crests with valleys between them from 0 to 1 (meshes.py). */
  const value = (x, y, seed) => {
    const i = Math.floor(x), j = Math.floor(y), ease = t => t * t * (3 - 2 * t), u = ease(x - i), v = ease(y - j);
    const at = (p, q) => Math.abs(Math.sin((i + p) * 127.1 + (j + q) * 311.7 + seed * 74.7) * 43758.5453) % 1;
    return 2 * ((at(0, 0) * (1 - u) + at(1, 0) * u) * (1 - v) + (at(0, 1) * (1 - u) + at(1, 1) * u) * v) - 1;
  };
  const ridges = (x, y, seed) => {
    let total = 0, share = 0.5, of = 0;
    for (let k = 0; k < 4; ++k) { total += share * (1 - Math.abs(value(x, y, seed + k))) ** 2; of += share; [x, y, share] = [x * 2.1 + 3.7, y * 2.1 - 1.9, share * 0.5]; }
    return total / of;
  };
  [1, 5].forEach((seed, k) => { all['peak' + k] = make(52, 18, (t, a) => {
    const r = 1 - t, x = Math.cos(a) * r, y = Math.sin(a) * r;
    return [r, Math.max(0, 0.78 * t ** 1.5 + Math.min(1, 3 * r) * 0.42 * t * (ridges(x * 2.2, y * 2.2, seed) - 0.32) + 0.22 * t ** 6)];
  }, (z, n, q) => [z > 0.22 + 0.05 * Math.sin(q) && n[2] > 0.42 - z * 0.25 ? tone([0.82, 0.85, 0.9], q) : tone([0.20, 0.21, 0.24], q), OF.matte]); });
  all.hill = make(40, 11, (t, a) => {
    const r = Math.cos(t * Math.PI / 2) * (1 + 0.07 * Math.sin(a * 3 + 4) + 0.04 * Math.sin(a * 5 + 1)), x = Math.cos(a) * r, y = Math.sin(a) * r;
    return [r, Math.sin(t * Math.PI / 2) ** 1.6 * (0.86 + 0.22 * value(x * 1.7, y * 1.7, 3) + 0.10 * value(x * 4.1, y * 4.1, 8))];
  }, () => [[0.27, 0.27, 0.27], OF.tint], true);
  all.mesa = make(22, 8, (t, a) => t < 0.45 ? [1.25 - t * 0.9 + 0.08 * wave(a, 0, 3), t * 0.8] : t < 0.9 ? [0.80 - t * 0.1 + 0.08 * wave(a, 0, 3), 0.36 + (t - 0.45) * 1.42] : [(1 - t) * 7, 1], (z, n, q) => [tone(Math.floor(z * 9) % 2 ? [0.44, 0.20, 0.10] : [0.52, 0.29, 0.15], q), OF.matte]);
  // A hill on the Moon: old, round, with craters in it. A mountain around a large crater, seen from its inside.
  all.crater = make(44, 14, (t, a) => {
    const r = 1.0 - t, x = Math.cos(a) * r, y = Math.sin(a) * r, bowl = (u, v, w) => { const d = Math.hypot(x - u, y - v) / w; return d > 1.5 ? 0 : d > 1 ? (1.5 - d) * 0.16 : d * d * 0.34 - 0.26; };
    return [r, Math.max(0, Math.sin(t * Math.PI / 2) ** 1.4 * 0.86 + 0.12 * value(x * 2.6, y * 2.6, 5) * Math.min(1, 4 * r + 0.2) + bowl(0.35, 0.2, 0.26) + bowl(-0.3, 0.42, 0.18) + bowl(-0.1, -0.45, 0.30)) * Math.min(1, t * 9)];
  }, () => [[0.27, 0.27, 0.27], OF.tint], true);
  all.volcano = make(34, 12, (t, a) => t > 0.92 ? [0.10 * (1 - t) / 0.08, 0.93] : [0.12 + 0.88 * (1 - t / 0.92) ** 1.7 * (1 + 0.07 * wave(a, t, 6)), t / 0.92 * (1 + 0.03 * wave(a, t, 1))], (z, n, q) => z > 0.9 && n[2] > 0.95 ? [[2.4, 0.55, 0.10], OF.lamp] : (q % 31 === 5 || q % 31 === 17) && z > 0.35 ? [[1.5, 0.30, 0.05], OF.lamp] : [tone([0.085, 0.078, 0.078], q), OF.matte]);
  return all;
}

// ---- weapons: the origin is the grip, the barrel goes along x ----------------------------------

function weapons() {
  const gun = [0.03, 0.031, 0.034], mid = [0.09, 0.09, 0.1], grip = [0.02, 0.019, 0.018], M = OF.metal, all = {}, bar = (l, r, x, z, m, c = gun) => m.cyl(r, l, [x, 0, z], c, M, {rot: [0, -90, 0], steps: 12}), wood = [0.24, 0.11, 0.04];
  let m = all.gun0 = new Model();
  m.box([21, 3, 3.6], [9, 0, 6.2], mid, M, ZERO, 0.7).box([17, 2.7, 2.2], [7.5, 0, 3.4], gun, M, ZERO, 0.5).box([5.2, 2.9, 11.5], [-1.2, 0, -2.6], grip, 0, [0, -12, 0], 0.8).box([5.5, 0.9, 0.7], [4.5, 0, -0.6], gun, M).box([0.8, 0.9, 3], [7, 0, 0.8], gun, M).box([1, 0.8, 1.2], [18.5, 0, 8.4], gun, M).box([1, 2, 1.2], [0, 0, 8.4], gun, M);
  bar(3.5, 0.9, 19, 6.2, m);
  m = all.gun1 = new Model();
  m.box([30, 5, 7.5], [8, 0, 6], gun, M, ZERO, 1).box([12, 4.2, 5], [28, 0, 6], mid, M, ZERO, 1).box([4.8, 3.2, 12], [-1, 0, -3], grip, 0, [0, -10, 0], 0.8).box([4, 2.8, 19], [13, 0, -6.5], mid, M, [0, 6, 0], 0.5).box([19, 1.6, 2], [-16, 0, 8], gun, M).box([2, 3, 12], [-25.5, 0, 4], grip, 0, ZERO, 0.6).box([9, 2, 2.6], [8, 0, 11.4], gun, M, ZERO, 0.5);
  bar(11, 1.7, 34, 6.4, m);
  m = all.gun2 = new Model();
  bar(62, 1.75, 12, 7, m, mid); bar(46, 1.6, 12, 3.4, m); m.box([22, 4.6, 7.4], [4, 0, 5], gun, M, ZERO, 1).box([19, 5.2, 5], [29, 0, 3.2], wood, OF.wood, ZERO, 1.4).box([14, 3.6, 6], [-9, 0, 1.5], wood, OF.wood, [0, 14, 0], 1).box([25, 3.8, 10], [-26, 0, -2.4], wood, OF.wood, [0, 6, 0], 1.2).box([1, 0.8, 1.4], [72, 0, 9.4], STEEL, M);
  m = all.gun3 = new Model();
  const pale = [0.42, 0.43, 0.43];
  m.box([32, 4.6, 8], [4, 0, 5.4], pale, M, ZERO, 1).box([27, 4.4, 5.8], [32, 0, 6], gun, M, ZERO, 1).box([4.6, 3.2, 12], [-2, 0, -3], grip, 0, [0, -12, 0], 0.8).box([6, 2.8, 17], [9, 0, -6], gun, M, [0, 8, 0], 0.6).box([24, 3.8, 5], [-23, 0, 5.6], gun, M, ZERO, 1).box([4, 4.2, 12], [-34.5, 0, 2.8], pale, M, ZERO, 1).box([16, 3, 4], [5, 0, 12.4], gun, M, ZERO, 1).box([3, 2.2, 2.4], [13.6, 0, 12.4], [0.3, 0.02, 0.01], OF.glass);
  bar(24, 1.3, 45, 6.6, m); bar(7, 1.9, 64, 6.6, m);
  const olive = [0.075, 0.095, 0.035], band = [0.62, 0.45, 0.05];
  m = all.gun4 = new Model(); // a grenade in the palm
  m.ball([3.3, 3.3, 4.2], [0, 0, 0], olive, OF.matte, {sides: 16, rings: 10}).cyl(1.5, 2.2, [0, 0, 3.4], mid, M).cyl(1.9, 0.9, [0, 0, 5.2], mid, M).box([1.5, 1.2, 6.4], [2.7, 0, 3.0], mid, M, [0, 24, 0], 0.4).cyl(3.38, 0.7, [0, 0, 0.6], band);
  for (const k of [-1, 0, 1]) m.cyl(3.36 - Math.abs(k) * 0.22, 0.25, [0, 0, k * 1.7 - 0.3], gun, OF.matte);
  m = all.gun5 = new Model(); // a bazooka: its tube lies on the shoulder
  bar(116, 5.4, -62, 11, m, olive); bar(5, 6.3, 50, 11, m); bar(4, 6.1, 14, 11, m); bar(4, 6.1, -30, 11, m);
  m.cyl(8.6, 15, [-77, 0, 11], gun, M, {top: 5.4, rot: [0, -90, 0], steps: 16}).box([4.6, 3.2, 12], [-1, 0, -1], grip, 0, [0, -12, 0], 0.8).box([4.6, 3.2, 11], [23, 0, 0], grip, 0, [0, 8, 0], 0.8).box([10, 2, 1], [5, 0, 1], gun, M).box([14, 4.4, 3.4], [-22, 0, 4.4], grip, 0, ZERO, 1);
  m.box([12, 3, 4.6], [10, -5.4, 18.4], gun, M, ZERO, 0.8).box([2, 2.2, 5], [10, -4.4, 15], gun, M).box([0.6, 2, 3], [16.4, -5.4, 18.4], [0.1, 0.35, 0.5], OF.glass).box([9, 0.4, 2.6], [36, 5.3, 11], band, 0);
  m = all.rocket = new Model(); // flies along x, its warhead looks out of the tube
  bar(44, 3.4, -30, 0, m, olive); bar(12, 5.0, 14, 0, m, olive); bar(1.6, 5.1, 17, 0, m, band); m.cyl(5.0, 15, [26, 0, 0], [0.42, 0.06, 0.035], M, {top: 0.6, rot: [0, -90, 0], steps: 14}); bar(3, 2.4, -33, 0, m);
  for (const a of [0, 90, 180, 270]) m.box([11, 0.5, 4.4], [-24, Math.sin(a * Math.PI / 180) * -4.6, Math.cos(a * Math.PI / 180) * 4.6], gun, M, [0, 0, 0].map((v, k) => k === 2 ? 0 : k === 0 ? a : 0), 0.1);
  // A long rifle with a telescope, a bolt at the side and two legs that are folded up below the barrel.
  m = all.gun6 = new Model();
  const sand = [0.16, 0.13, 0.075];
  bar(62, 1.35, 30, 6.4, m, gun); bar(7, 2.1, 90, 6.4, m, mid); bar(1, 1.0, 96.6, 6.4, m, grip);
  m.box([34, 4.4, 6], [10, 0, 6], mid, M, ZERO, 1.1).box([36, 5, 4.6], [26, 0, 2.9], sand, OF.matte, ZERO, 1.4).box([12, 4.8, 5.4], [-9, 0, 3.6], sand, OF.matte, ZERO, 1.2).box([24, 4.4, 9.4], [-25, 0, 1.6], sand, OF.matte, [0, 5, 0], 1.6)
    .box([1.6, 4.6, 12], [-37.4, 0, 1.0], grip, 0, ZERO, 0.6).box([15, 3.6, 2.4], [-24, 0, 7.6], sand, OF.matte, ZERO, 0.8).box([5, 3.4, 12], [-1.6, 0, -3.4], sand, OF.matte, [0, -14, 0], 1).box([7, 1, 0.8], [5, 0, -1.4], gun, M).box([0.8, 1, 3], [8.4, 0, 0.2], gun, M)
    .box([8, 3, 7], [14, 0, -2.4], gun, M, [0, 4, 0], 0.5).box([1.4, 6, 1.4], [-1, -4.4, 7.4], mid, M).ball([1.3, 1.3, 1.3], [-1, -7.6, 7.0], gun, M, {sides: 10, rings: 6});
  for (const s of [-1, 1]) m.box([24, 1.1, 1.3], [44, s * 2.05, 3.9], gun, M).box([2.2, 1.5, 1.7], [56.5, s * 1.9, 3.9], grip, 0);
  bar(27, 1.75, -4, 13.4, m, gun); m.cyl(2.9, 11, [21, 0, 13.4], gun, M, {top: 3.1, rot: [0, -90, 0], steps: 16}).cyl(2.3, 7, [-11, 0, 13.4], gun, M, {top: 2.0, rot: [0, -90, 0], steps: 16}); bar(0.4, 2.8, 32, 13.4, m, [0.16, 0.30, 0.55]); bar(0.4, 2.0, -11.3, 13.4, m, [0.1, 0.2, 0.32]);
  m.cyl(1.4, 2.4, [6, 0, 14.8], mid, M).box([2, 2.4, 1.4], [6, -2.4, 13.4], mid, M);
  for (const x of [0, 13]) m.box([2.6, 3.4, 4.4], [x, 0, 10.8], mid, M, ZERO, 0.5);
  m = all.gun7 = new Model();
  m.box([13, 3, 3.6], [0, 0, 0], grip, 0, ZERO, 0.9).box([2, 5, 6.4], [7, 0, 0], gun, M, ZERO, 0.5).box([40, 0.8, 4.6], [28, 0, 0.6], [0.75, 0.78, 0.8], OF.blade, ZERO, 0.3).box([7, 0.7, 2.4], [51, 0, 1.4], [0.75, 0.78, 0.8], OF.blade, [0, 14, 0], 0.2);
  return all;
}

/**
 * Broken walls. jag, twig and shard are the edge of a hole: 1 m along y, as thick as the wall along x (1 m, scaled later), and z points into the hole.
 * crack1 and crack2 lie on a wall that looks along x. rubble lies on the ground. The colour comes with the instance.
 */
function ruins() {
  const all = {};
  let seed = 7;
  const any = (a, b) => { seed = (Math.imul(seed, 1103515245) + 12345) >>> 0; return a + (b - a) * (seed >>> 8) / 16777216; }, grey = (a, b) => { const v = any(a, b); return [v, v * any(0.96, 1.02), v * any(0.92, 1)]; };
  let m = all.jag = new Model();
  for (let y = -50; y < 48;) { const w = Math.min(any(9, 19), 52 - y), h = any(3, 17), deep = any(72, 97); m.box([deep, w - 0.8, h + 6], [any(-1, 1) * (97 - deep) / 2, y + w / 2, h / 2 - 3], grey(0.75, 1.1), OF.tint, [any(-7, 7), 0, 0], 1.2); y += w; }
  for (let k = 0; k < 6; ++k) m.box([any(20, 40), any(5, 11), any(4, 9)], [any(-26, 26), any(-46, 46), any(8, 19)], grey(0.7, 1.05), OF.tint, [any(-40, 40), any(-20, 20), any(-20, 20)], 1);
  m = all.shard = new Model();
  for (let y = -49; y < 49;) { const w = any(7, 15), h = any(6, 26); m.cyl(w * 0.62, h + 4, [any(-22, 22), y + w / 2, -4], grey(0.7, 1.15), OF.tint, {top: 0.3, steps: 3, rot: [any(-26, 26), any(-24, 24), any(0, 90)]}); y += w * 0.72; }
  m = all.twig = new Model();
  for (let k = 0; k < 17; ++k) m.cyl(any(0.5, 1.3), any(12, 34), [any(-34, 34), any(-46, 46), -4], [0.17, 0.10, 0.055], OF.bark, {top: 0.25, steps: 5, caps: false, rot: [any(-48, 48), any(-34, 34), 0]});
  for (let k = 0; k < 11; ++k) m.ball([any(14, 26), any(8, 14), any(5, 10)], [any(-26, 26), -48 + k * 9.6, any(-1, 7)], [0.10, 0.17, 0.05], OF.leaf, {sides: 7, rings: 5, rough: 0.3, seed: k * 1.3});
  const black = [0.018, 0.016, 0.015];
  for (const [name, arms, far] of [['crack1', 6, 56], ['crack2', 11, 72]]) {
    m = all[name] = new Model();
    const line = (y0, z0, y1, z1, w) => { const l = Math.hypot(y1 - y0, z1 - z0); m.box([0.5, l + w * 0.6, w], [0, (y0 + y1) / 2, (z0 + z1) / 2], black, OF.matte, [Math.atan2(z1 - z0, y1 - y0) * 180 / Math.PI, 0, 0]); };
    for (let k = 0; k < arms; ++k) {
      let a = (k + any(-0.3, 0.3)) / arms * 2 * Math.PI, y = 0, z = 0;
      const steps = 5, long = far * any(0.65, 1) / steps;
      for (let s = 0; s < steps; ++s) {
        a += any(-0.55, 0.55);
        const y1 = y + Math.cos(a) * long, z1 = z + Math.sin(a) * long, w = (1 - s / steps) * (arms > 6 ? 1.3 : 0.75) + 0.22;
        line(y, z, y1, z1, w);
        if (s === 2 || (arms > 6 && s === 1)) { const b = a + (any(0, 1) < 0.5 ? -1 : 1) * any(0.7, 1.2), l = long * any(0.7, 1.3); line(y1, z1, y1 + Math.cos(b) * l, z1 + Math.sin(b) * l, w * 0.55); }
        y = y1; z = z1;
      }
    }
    if (arms > 6) for (let k = 0; k < 9; ++k) { const y = any(-30, 30), z = any(-30, 30); line(y, z, y + any(-9, 9), z + any(-9, 9), any(0.8, 2.2)); } // small pieces have come off
  }
  m = all.rubble = new Model();
  m.ball([58, 48, 8], [0, 0, -1], grey(0.5, 0.6), OF.tint, {sides: 11, rings: 6, rough: 0.28, seed: 3});
  for (let k = 0; k < 24; ++k) { const a = any(0, 6.283), r = Math.sqrt(any(0, 1)) * 60, s = any(5, 21) * (1.15 - r / 90); m.box([s * any(0.9, 1.7), s, s * any(0.5, 0.9)], [Math.cos(a) * r, Math.sin(a) * r * 0.85, s * 0.25 + (1 - r / 60) * any(0, 13)], grey(0.62, 1.1), OF.tint, [any(-28, 28), any(-28, 28), any(0, 180)], 1); }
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
      else if (kind === 'lathe') m.lathe(a[0], a[1], a[2], a[3] || white, name === 'SpaceVisor' ? OF.visor : a[3] ? OF.matte : OF.tint, {wide: a[4]});
      else m.box(a[0], a[1], a[2] || white, a[2] ? OF.matte : OF.tint, a[4] || ZERO, a[3]);
    }
  }
  return all;
}
/** Middle of an item and how much it is enlarged where it lies: glasses are small. */
export const wearSize = name => {
  const low = [1e9, 1e9, 1e9], high = [-1e9, -1e9, -1e9];
  for (const [kind, ...a] of WEAR[name]) for (let k = 0; k < 3; ++k) {
    if (kind === 'lathe') { // turned around the axis x, y or z; the profile: [radius, along]
      const [axis, way, at, , wide = [1, 1]] = a, along = 'xyz'.indexOf(axis) === k, r = Math.max(...way.map(p => p[0])) * Math.max(...wide);
      low[k] = Math.min(low[k], at[k] + (along ? Math.min(...way.map(p => p[1])) : -r)); high[k] = Math.max(high[k], at[k] + (along ? Math.max(...way.map(p => p[1])) : r));
      continue;
    }
    const at = kind === 'cyl' ? a[2] : a[1], r = kind === 'cyl' ? k < 2 ? Math.max(a[0], a[4]) : 0 : kind === 'ball' ? a[0][k] : a[0][k] / 2;
    low[k] = Math.min(low[k], at[k] - r); high[k] = Math.max(high[k], at[k] + (kind === 'cyl' && k === 2 ? a[1] : r));
  }
  return {middle: low.map((v, k) => (v + high[k]) / 200), size: Math.max(0.8, Math.min(2.2, 26 / Math.max(...low.map((v, k) => (high[k] - v) / 2))))};
};

/** What hangs on the fronts, by the names in trims.mjs. The wall is at x = 0, the front looks to +x, long along y, the foot at z = 0; the measures are SHAPES there. */
const trims = () => {
  const all = {}, own = [1, 1, 1], T = OF.tint, M = OF.metal, WARM = [1, 0.8, 0.52], rail = (m, size, at, rot) => m.box(size, at, own, T, rot);
  all.sill = new Model().box([17, 100, 8], [5.5, 0, 4], own, T);
  all.hood = new Model().box([11, 100, 12], [4, 0, 6], own, T).box([19, 100, 4.5], [7, 0, 13.7], own, T);
  let m = all.flowers = new Model().box([25, 110, 20], [15.5, 0, 10], own, T, ZERO, 2).box([20, 104, 3], [15.5, 0, 19.5], [0.06, 0.04, 0.03]);
  for (let k = 0; k < 7; ++k) m.ball([12, 13, 10], [14 + k * 5 % 7, -46 + k * 15.4, 25 + k * 7 % 5], [0.055, 0.15 + k % 3 * 0.03, 0.035], 0, {sides: 7, rings: 5, rough: 0.2, seed: k * 1.3});
  for (let k = 0; k < 15; ++k) m.ball(3.4, [18 + k * 7 % 10, -50 + k * 7.2, 30 + k * 5 % 7], [[0.85, 0.12, 0.2], [0.92, 0.88, 0.8], [0.95, 0.6, 0.08]][k % 3], 0, {sides: 5, rings: 4});
  // Cloth over a shop: open at the sides, on two thin arms. The wall end is at z 66, the front end 1.12 m out at z -28.
  m = all.awning = new Model();
  for (let k = 0; k < 8; ++k) {
    const at = -43.75 + k * 12.5, c = k % 2 ? [0.82, 0.8, 0.74] : own, of = k % 2 ? 0 : T;
    m.box([146.5, 12.5, 1.6], [56, at, 19], c, of, [0, -40, 0]).box([1.6, 12.5, 15], [112, at, -35], c, of).box([1.6, 6.5, 5], [112, at, -44.5], c, of);
  }
  for (const y of [-49, 49]) m.box([112, 0.8, 2.6], [56, y, -26], DARK, M).box([3, 0.8, 92], [1.5, y, 20], DARK, M);
  m = all.blind = new Model();
  for (let k = 0; k < 6; ++k) { // a quarter of a round
    const a = k * 15 * Math.PI / 180, b = a + 15 * Math.PI / 180, x = [100 * Math.sin(a), 100 * Math.sin(b)], z = [-30 + 96 * Math.cos(a), -30 + 96 * Math.cos(b)];
    m.box([Math.hypot(x[1] - x[0], z[1] - z[0]) + 1.6, 100, 1.6], [(x[0] + x[1]) / 2, 0, (z[0] + z[1]) / 2], own, T, [0, Math.atan2(z[1] - z[0], x[1] - x[0]) * 180 / Math.PI, 0]);
  }
  m.box([1.6, 100, 13], [100, 0, -36.5], own, T).box([2, 100, 2.6], [100.4, 0, -41], [0.82, 0.8, 0.74]).box([98, 0.8, 2.6], [50, -49.5, -30], DARK, M).box([98, 0.8, 2.6], [50, 49.5, -30], DARK, M);
  // A small roof over a door, held by two rods, with a strip of light below.
  m = all.porch = new Model().box([108, 230, 9], [54, 0, 4.5], own, T, ZERO, 1.5).box([3, 234, 15], [109, 0, 4], STEEL, M).box([104, 216, 1.2], [54, 0, 9.6], [0.16, 0.17, 0.17]).box([12, 170, 2], [58, 0, -1], WARM, OF.lamp);
  for (const y of [-96, 96]) m.box([106, 2.4, 2.4], [50, y, 32], STEEL, M, [0, -27, 0]).box([3, 12, 12], [1.5, y, 57], STEEL, M).box([7, 7, 4], [97, y, 10], STEEL, M);
  m = all.pipe = new Model().cyl(5.5, 340, [10, 0, 0], own, T, {steps: 8, caps: false});
  for (const z of [30, 200]) m.cyl(7, 7, [10, 0, z], own, T, {steps: 8}).box([10, 3, 5], [4, 0, z + 3.5], own, T);
  m = all.cooler = new Model().box([33, 80, 54], [20, 0, 31], own, T, ZERO, 2).box([1, 74, 1.4], [37, 0, 12], DARK).cyl(21, 1.6, [36.2, -13, 32], [0.03, 0.03, 0.032], 0, {rot: [0, -90, 0], steps: 16}).cyl(4, 2.4, [36.4, -13, 32], own, T, {rot: [0, -90, 0], steps: 8});
  for (let k = 0; k < 3; ++k) m.box([1.2, 42, 1.2], [38.2, -13, 32], own, T, [k * 60, 0, 0]);
  for (let k = 0; k < 6; ++k) m.box([1.4, 20, 2], [36.6, 24, 17 + k * 6], [0.1, 0.1, 0.1]);
  for (const y of [-28, 28]) m.box([36, 4, 4], [18, y, 2], DARK, M).box([4, 4, 22], [2, y, -9], DARK, M).box([36, 3, 3], [17, y, -9], DARK, M, [0, 32, 0]);
  m = all.walllamp = new Model().box([3, 11, 24], [1.5, 0, 17], own, T, ZERO, 1).box([14, 3, 3], [9, 0, 27], own, T).cyl(6, 15, [17, 0, 8], WARM, OF.lamp, {steps: 8, top: 7}).cyl(9.5, 6, [17, 0, 23], own, T, {steps: 8, top: 2.5}).cyl(6.6, 2, [17, 0, 6], own, T, {steps: 8});
  for (const [x, y] of [[10.5, 0], [23.5, 0], [17, 6.5], [17, -6.5]]) m.box([0.9, 0.9, 16], [x, y, 16], own, T);
  // Iron stairs: a landing of bars on every floor, a rail around it and a ladder up to the next.
  m = all.escape = new Model();
  for (let k = 0; k < 12; ++k) rail(m, [84, 2.4, 2.4], [42, -55 + k * 10, 0]);
  for (const x of [2, 42, 82]) rail(m, [4, 116, 5], [x, 0, -3]);
  for (const z of [50, 98]) { rail(m, [3, 116, 3], [83, 0, z]); for (const y of [-57, 57]) rail(m, [84, 3, 3], [42, y, z]); }
  for (let k = 0; k <= 8; ++k) rail(m, [2, 2, 98], [83, -56 + k * 14, 49]);
  for (const y of [-57, 57]) for (const x of [4, 28, 56]) rail(m, [2, 2, 98], [x, y, 49]);
  for (const y of [-50, 50]) rail(m, [92, 3.4, 3.4], [40, y, -25], [0, 31, 0]);
  for (const y of [8, 46]) rail(m, [4, 2.4, 341], [48, y, 170], [0, 7, 0]);
  for (let k = 0; k < 11; ++k) rail(m, [3, 38, 2.4], [67 - k * 3.75, 27, 18 + k * 30.5]);
  all.fin = new Model().box([14, 6, 100], [6, 0, 50], own, T);
  all.belt = new Model().box([10, 100, 12], [4, 0, 6], own, T).box([17, 100, 6], [6.5, 0, 15], own, T);
  all.pier = new Model().box([9, 34, 100], [3, 0, 50], own, T);
  m = all.dish = new Model().box([26, 4, 4], [13, 0, 18], DARK, M).box([4, 14, 18], [2, 0, 18], DARK, M).ball([7, 30, 30], [27, 0, 33], own, T, {sides: 14, rings: 8}).box([30, 1.6, 1.6], [44, 0, 20], DARK, M, [0, 26, 0]).box([6, 7, 6], [57, 0, 28], [0.3, 0.3, 0.3]);
  m = all.vent = new Model().box([6, 90, 40], [2, 0, 20], own, T).box([1, 82, 32], [5, 0, 20], [0.012, 0.012, 0.012]);
  for (let k = 0; k < 5; ++k) m.box([6, 82, 1.4], [6, 0, 8 + k * 6.2], [0.3, 0.31, 0.32], M, [0, -35, 0]);
  m = all.spots = new Model();
  for (const y of [-130, 0, 130]) m.box([3, 9, 9], [1.5, y, 22], own, T).box([42, 2.6, 2.6], [20, y, 30], own, T, [0, 22, 0]).box([22, 2.6, 2.6], [49, y, 34], own, T, [0, -26, 0]).cyl(12, 13, [60, y, 14], own, T, {steps: 10, top: 3.5}).cyl(9, 1.4, [60, y, 13], WARM, OF.lamp, {steps: 10});
  return all;
};

/** base: those of the houses on the Moon and on Mars. */
export const buildTrims = base => base ? Object.fromEntries(Object.entries(FRONTS).map(([name, shape]) => [name, assemble(BASE[shape])])) : trims();
export const buildProps = () => ({...cars(), ...trucks(), wheel: wheel(), ...street(), ...moreTrees(), ...beyond(), ...horizon(), ...weapons(), ...ruins(), ...wear(), ...bases()});
