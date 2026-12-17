// Shapes and figures: a few round meshes, and people, machines, weapons and things put together from them.
// A frame is 12 numbers: the three axes and the place. Figures look along x, their right hand is at +y, z is up.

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
function ball(sides, rings, rough = 0) {
  const list = [];
  for (let k = 0; k <= rings; ++k) { const a = k / rings * Math.PI; list.push([-Math.cos(a) / 2, Math.sin(a) / 2]); }
  const m = lathe(list, sides);
  for (let k = 0; k < m.pos.length; k += 3) {
    const [x, y, z] = m.pos.slice(k, k + 3), l = Math.hypot(x, y, z) || 1;
    for (let i = 0; i < 3; ++i) m.nrm[k + i] = m.pos[k + i] / l;
    if (rough) { const f = 1 + rough * (Math.sin(x * 13 + z * 9) * Math.cos(y * 12 - z * 5) + 0.5 * Math.sin(x * 29) * Math.sin(y * 27 + z * 23)); for (let i = 0; i < 3; ++i) m.pos[k + i] *= f; }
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

export const MESHES = {
  box: block(),
  ball: ball(20, 14),
  rod: lathe([[-0.5, 0], [-0.5, 0.46], [-0.47, 0.5], [0.47, 0.5], [0.5, 0.46], [0.5, 0]], 20),
  // From z = 0 down to -1, thinner at the end.
  limb: lathe([[0.07, 0], [0.055, 0.24], [0.02, 0.4], [-0.06, 0.5], [-0.28, 0.5], [-0.6, 0.43], [-0.9, 0.36], [-1, 0.32], [-1.04, 0.2], [-1.05, 0]], 14),
  // From the hips (0) to the shoulders (1).
  trunk: lathe([[-0.10, 0], [-0.09, 0.30, 0.36], [0, 0.42, 0.46], [0.14, 0.42, 0.44], [0.32, 0.385, 0.385], [0.55, 0.44, 0.45], [0.75, 0.48, 0.5], [0.88, 0.42, 0.49], [0.97, 0.28, 0.36], [1.02, 0.16, 0.17], [1.05, 0]], 22),
  skull: lathe([[-0.56, 0], [-0.54, 0.15, 0.13], [-0.45, 0.27, 0.22], [-0.28, 0.38, 0.31], [-0.02, 0.45, 0.38], [0.22, 0.46, 0.39], [0.4, 0.35, 0.31], [0.49, 0.19, 0.17], [0.52, 0]], 20),
  crown: ball(14, 10, 0.1)
};

// ---- frames ------------------------------------------------------------------------------------

export const frame = (x, y, z, yaw = 0, size = 1) => { const c = Math.cos(yaw) * size, s = Math.sin(yaw) * size; return [c, s, 0, -s, c, 0, 0, 0, size, x, y, z]; };
const at = (f, x, y, z) => [f[0] * x + f[3] * y + f[6] * z + f[9], f[1] * x + f[4] * y + f[7] * z + f[10], f[2] * x + f[5] * y + f[8] * z + f[11]];
const move = (f, x, y, z) => [...f.slice(0, 9), ...at(f, x, y, z)];
/** Tilts up (the nose of x towards z). */
const tilt = (f, a) => { const c = Math.cos(a), s = Math.sin(a), o = f.slice(); for (let k = 0; k < 3; ++k) { o[k] = f[k] * c + f[6 + k] * s; o[6 + k] = f[6 + k] * c - f[k] * s; } return o; };
const twist = (f, a) => { const c = Math.cos(a), s = Math.sin(a), o = f.slice(); for (let k = 0; k < 3; ++k) { o[k] = f[k] * c + f[3 + k] * s; o[3 + k] = f[3 + k] * c - f[k] * s; } return o; };
const roll = (f, a) => { const c = Math.cos(a), s = Math.sin(a), o = f.slice(); for (let k = 0; k < 3; ++k) { o[3 + k] = f[3 + k] * c + f[6 + k] * s; o[6 + k] = f[6 + k] * c - f[3 + k] * s; } return o; };

const frameScale = (f, k) => f.map((v, i) => i < 9 ? v * k : v);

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
  /** A limb from a to b (both in the frame). Returns its own frame: x forward, z towards a. */
  limb(f, a, b, thick, color, rough, glow, metal, mesh = 'limb') {
    const z = [a[0] - b[0], a[1] - b[1], a[2] - b[2]], l = Math.hypot(...z) || 1e-3;
    for (let k = 0; k < 3; ++k) z[k] /= l;
    let y = [-z[1] * z[0], 1 - z[1] * z[1], -z[1] * z[2]];
    const m = Math.hypot(...y) || 1;
    y = y.map(v => v / m);
    const x = [y[1] * z[2] - y[2] * z[1], y[2] * z[0] - y[0] * z[2], y[0] * z[1] - y[1] * z[0]], g = [];
    for (const v of [x, y, z]) for (let k = 0; k < 3; ++k) g.push(f[k] * v[0] + f[3 + k] * v[1] + f[6 + k] * v[2]);
    g.push(...at(f, ...a));
    if (mesh) this.put(mesh, g, 0, 0, 0, thick, thick, l, color, rough, glow, metal);
    return g;
  }
}
const NONE = [0, 0, 0];

/** Elbow or knee between two points: upper and lower length, and the side it bends to. */
function joint(a, b, upper, lower, side) {
  const d = b.map((v, k) => v - a[k]);
  let l = Math.hypot(...d);
  const most = (upper + lower) * 0.999;
  if (l > most) { for (let k = 0; k < 3; ++k) b[k] = a[k] + d[k] * most / l; l = most; }
  const n = d.map(v => v / (Math.hypot(...d) || 1)), t = (upper * upper - lower * lower + l * l) / (2 * l || 1), h = Math.sqrt(Math.max(0, upper * upper - t * t));
  const s = side[0] * n[0] + side[1] * n[1] + side[2] * n[2], q = side.map((v, k) => v - n[k] * s), m = Math.hypot(...q) || 1;
  return a.map((v, k) => v + n[k] * t + q[k] / m * h);
}

// ---- weapons -----------------------------------------------------------------------------------

const STEEL = [0.10, 0.10, 0.11], GREY = [0.22, 0.22, 0.24], WOOD = [0.26, 0.13, 0.05], PALE = [0.62, 0.63, 0.64];
/** kind as in WEAPONS. The frame is at the grip, x along the barrel. */
export function drawGun(s, f, kind) {
  const bar = (x, y, z, sx, sy, sz, c = STEEL, metal = 0.6, rough = 0.45) => s.put('box', f, x, y, z, sx, sy, sz, c, rough, NONE, metal);
  const tube = (x, z, l, r, c = STEEL) => s.put('rod', tilt(move(f, x, 0, z), Math.PI / 2), 0, 0, 0, r, r, l, c, 0.35, NONE, 0.8);
  if (kind === 0) {
    bar(0.09, 0, 0.055, 0.22, 0.032, 0.045, GREY); bar(0.07, 0, 0.022, 0.16, 0.028, 0.03); bar(-0.005, 0, -0.04, 0.05, 0.03, 0.11, [0.07, 0.06, 0.05], 0, 0.8);
  } else if (kind === 1) {
    bar(0.07, 0, 0.05, 0.36, 0.05, 0.075); tube(0.3, 0.055, 0.16, 0.025); bar(0, 0, -0.04, 0.045, 0.034, 0.12, [0.07, 0.07, 0.07], 0, 0.8); bar(0.14, 0, -0.07, 0.042, 0.03, 0.2, GREY); bar(-0.2, 0, 0.02, 0.2, 0.03, 0.05);
  } else if (kind === 2) {
    tube(0.34, 0.065, 0.62, 0.034); tube(0.28, 0.03, 0.46, 0.03); bar(0.26, 0, 0.028, 0.2, 0.052, 0.05, WOOD, 0, 0.6); bar(0.02, 0, 0.045, 0.24, 0.045, 0.07, GREY); bar(-0.24, 0, -0.005, 0.32, 0.04, 0.09, WOOD, 0, 0.6);
  } else if (kind === 3) {
    bar(0.04, 0, 0.05, 0.34, 0.05, 0.08, PALE, 0.2); bar(0.3, 0, 0.055, 0.28, 0.045, 0.055, GREY); tube(0.52, 0.06, 0.26, 0.022); bar(0.08, 0, -0.06, 0.06, 0.03, 0.18); bar(-0.02, 0, -0.04, 0.045, 0.034, 0.11, [0.07, 0.07, 0.07], 0, 0.8);
    bar(-0.24, 0, 0.03, 0.26, 0.04, 0.1, PALE, 0.2); bar(0.06, 0, 0.115, 0.15, 0.028, 0.03);
  } else {
    bar(0.22, 0, 0.02, 0.36, 0.008, 0.05, [0.7, 0.72, 0.75], 0.9, 0.2); bar(0, 0, 0, 0.12, 0.03, 0.035, STEEL);
  }
}
const FRONT_HAND = [[0.0, -0.02], [0.17, 0.0], [0.27, 0.0], [0.3, 0.02]]; // where the left hand holds each weapon

// ---- people and machines -----------------------------------------------------------------------

/** Joints of a walking, running or aiming body, 1.8 m tall. */
function pose(o) {
  const run = Math.min(1, Math.max(0, (o.speed - 3) / 3.5)), go = Math.min(1, o.speed / 1.6), phase = o.walked * 2 * Math.PI / (1.5 + run * 1.1), j = {};
  const lean = o.aim ? 0.05 : 0.04 * go + 0.2 * run, bob = Math.abs(Math.sin(phase)) * 0.035 * go - (o.aim ? 0.05 : 0.02) - 0.03 * run;
  j.hip = [0, 0, 0.94 + bob];
  j.lean = lean;
  const spine = z => [Math.sin(lean) * z, 0, j.hip[2] + Math.cos(lean) * z];
  j.neck = spine(0.55);
  j.head = spine(0.72);
  for (const side of [-1, 1]) {
    const leg = phase + (side > 0 ? 0 : Math.PI), reach = (0.28 + 0.2 * run) * go, lift = Math.max(0, Math.cos(leg)) * (0.1 + 0.26 * run) * go;
    const hip = [0, side * 0.095, j.hip[2] - 0.02];
    const ankle = [Math.sin(leg) * reach - 0.02 - lean * 0.15 + (o.aim && go < 0.1 ? side * -0.16 : 0), side * (0.1 + (o.aim ? 0.05 : 0)), 0.085 + lift];
    const knee = joint(hip, ankle, 0.45, 0.44, [1, side * 0.12, 0]);
    j[side > 0 ? 'legR' : 'legL'] = [hip, knee, ankle, Math.max(0, -Math.sin(leg)) * 0.5 * go * (lift > 0 ? 1 : 0.3)];
    const shoulder = spine(0.47);
    shoulder[1] = side * 0.2;
    const swing = -Math.sin(leg) * (0.32 + 0.55 * run) * go, bend = 0.22 + 0.3 * go + 1.0 * run;
    const elbow = [shoulder[0] + Math.sin(swing) * 0.28, shoulder[1] + side * 0.05, shoulder[2] - Math.cos(swing) * 0.28];
    const hand = [elbow[0] + Math.sin(swing + bend) * 0.26, elbow[1] - side * 0.02 * (1 + run), elbow[2] - Math.cos(swing + bend) * 0.26];
    j[side > 0 ? 'armR' : 'armL'] = [shoulder, elbow, hand];
  }
  if (o.gun >= 0) {
    const kick = o.kick || 0;
    if (o.aim || o.gun !== 4) {
      const p = o.aim ? o.pitch || 0 : -0.55, c = Math.cos(p), s = Math.sin(p), y = o.aim ? 0.13 : 0.16, r = (o.aim ? (o.gun ? 0.3 : 0.48) : 0.2) - kick * 0.06, up = o.aim ? 1.38 : 1.06;
      const right = [c * r + j.neck[0] * 0.5, y, up + bob + s * r], fore = FRONT_HAND[o.gun] || FRONT_HAND[0], left = [right[0] + c * fore[0] - s * fore[1], right[1] - 0.02 - (o.aim ? 0 : fore[0] * 0.35), right[2] + s * fore[0] + c * fore[1]];
      j.armR = [j.armR[0], joint(j.armR[0], right, 0.28, 0.27, [-0.2, 0.7, -0.8]), right];
      if (o.aim || o.gun) j.armL = [j.armL[0], joint(j.armL[0], left, 0.28, 0.27, [0.1, -0.6, -0.8]), left];
      j.gun = [right, p + kick * 0.06, o.aim ? 0 : -0.35];
    } else {
      const s = kick, hand = [0.3 + 0.35 * s, 0.22 - 0.3 * s, 1.25 - 0.15 * s];
      j.armR = [j.armR[0], joint(j.armR[0], hand, 0.28, 0.27, [-0.2, 0.7, -0.8]), hand];
      j.gun = [hand, 0.5 - 0.9 * s, -0.5 * s];
    }
  }
  return j;
}

const SKIN = [0.60, 0.33, 0.21], SHIRT = [0.66, 0.15, 0.035], JEANS = [0.07, 0.12, 0.25], HAIR = [0.20, 0.055, 0.025], SHOE = [0.07, 0.06, 0.06];

/** Ember, the player. Falls back when down (0 to 1). */
export function drawPlayer(s, f, o) {
  if (o.down) f = move(tilt(f, o.down * 1.45), 0, 0, 0.12 * o.down);
  const j = pose(o), body = tilt(move(f, ...j.hip), -j.lean), cloth = -1;
  s.put('trunk', body, 0, 0, 0.02, 0.27, 0.40, 0.53, SHIRT, 0.85, NONE, cloth);
  s.put('ball', body, -0.01, 0, -0.01, 0.275, 0.37, 0.24, JEANS, 0.85, NONE, cloth);
  s.put('rod', body, 0, 0, 0.075, 0.245, 0.35, 0.035, [0.05, 0.03, 0.02], 0.6);
  const head = frameScale(move(body, 0.02, 0, 0.69), 0.92);
  s.put('rod', body, 0, 0, 0.57, 0.1, 0.1, 0.14, SKIN, 0.6);
  s.put('skull', head, 0, 0, 0, 0.235, 0.235, 0.245, SKIN, 0.55);
  // Short hair: the top, the back and the sides of the head, and a parting.
  s.put('crown', head, -0.018, 0, 0.052, 0.225, 0.2, 0.178, HAIR, 0.7, NONE, cloth);
  s.put('crown', head, -0.052, 0, -0.005, 0.155, 0.19, 0.2, HAIR, 0.7, NONE, cloth);
  for (const [x, y, z, a] of [[0.062, -0.045, 0.1, 0.5], [0.066, 0.0, 0.106, 0.15], [0.056, 0.048, 0.1, -0.35]]) s.put('crown', roll(move(head, x, y, z), a), 0, 0, 0, 0.1, 0.085, 0.052, HAIR, 0.7, NONE, cloth);
  for (const y of [-1, 1]) {
    s.put('ball', head, 0.0, y * 0.092, -0.02, 0.045, 0.02, 0.06, SKIN, 0.6);
    s.put('ball', head, 0.098, y * 0.036, 0.008, 0.018, 0.03, 0.016, [0.75, 0.72, 0.68], 0.3);
    s.put('ball', head, 0.106, y * 0.036, 0.008, 0.008, 0.013, 0.013, [0.05, 0.04, 0.03], 0.2);
    s.put('box', head, 0.104, y * 0.037, 0.032, 0.012, 0.042, 0.008, HAIR, 0.8);
  }
  s.put('ball', head, 0.115, 0, -0.02, 0.035, 0.026, 0.05, SKIN, 0.5);
  s.put('ball', head, 0.1, 0, -0.065, 0.02, 0.052, 0.014, [0.5, 0.17, 0.14], 0.5);
  for (const k of ['legR', 'legL']) {
    const [hip, knee, ankle, toe] = j[k];
    s.limb(f, hip, knee, 0.19, JEANS, 0.85, NONE, cloth);
    s.limb(f, knee, ankle, 0.135, JEANS, 0.85, NONE, cloth);
    const foot = tilt(move(f, ...ankle), -toe);
    s.put('ball', foot, 0.05, 0, -0.035, 0.27, 0.105, 0.11, SHOE, 0.6);
    s.put('box', foot, 0.05, 0, -0.072, 0.26, 0.095, 0.025, [0.5, 0.48, 0.45], 0.8);
  }
  for (const k of ['armR', 'armL']) {
    const [shoulder, elbow, hand] = j[k];
    s.put('ball', f, shoulder[0], shoulder[1] * 0.93, shoulder[2] - 0.012, 0.135, 0.13, 0.135, SHIRT, 0.85, NONE, cloth);
    s.limb(f, shoulder, elbow, 0.118, SHIRT, 0.85, NONE, cloth);
    const lower = s.limb(f, elbow, hand, 0.096, SHIRT, 0.85, NONE, cloth);
    s.put('ball', lower, 0, 0, -0.29, 0.085, 0.06, 0.11, SKIN, 0.6);
  }
  if (j.gun && !o.down) drawGun(s, twist(tilt(move(f, ...j.gun[0]), j.gun[1]), j.gun[2]), o.gun);
  if (o.torch > 0.01) { // the burning hour glass in the left hand
    const h = move(f, ...j.armL[2]), g = o.torch * (o.calm ? 2 : 3);
    s.put('ball', h, 0.03, -0.02, 0.04, 0.12, 0.12, 0.15, [1, 0.6, 0.2], 0.5, [1.0 * g, 0.55 * g, 0.16 * g]);
  }
}

export const GLOWS = [[0.06, 0.62, 1], [1, 0.36, 0.02], [0.1, 1, 0.28], [0.62, 0.1, 1], [1, 0.68, 0.14]]; // the light tells the weapon

/** A guard machine. o.type as in ROBBERS; off is 0 to 1 after it went down. */
export function drawMachine(s, f, o) {
  const boss = o.type === 4, off = o.off || 0;
  if (off) f = move(tilt(f, Math.min(1, off * 2.4) * 1.5), 0, 0, 0.16 * Math.min(1, off * 2.4));
  const j = pose(o), body = tilt(move(f, ...j.hip), -j.lean), P = o.plate, D = [0.035, 0.036, 0.04], gold = [0.62, 0.40, 0.10], trim = boss ? gold : P.map(v => v * 0.55);
  const power = off ? Math.max(0, 0.5 - off * 2) : 1, g = GLOWS[o.type].map(v => v * 3.2 * power), eye = off ? [0.02, 0.02, 0.02] : o.hunting ? [7, 0.25, 0.1] : GLOWS[o.type].map(v => v * 4);
  const plate = (fr, x, y, z, sx, sy, sz, c = P) => s.put('box', fr, x, y, z, sx, sy, sz, c, 0.38, o.flash ? [0.9, 0.7, 0.4] : NONE, 0.75);
  s.put('trunk', body, 0, 0, 0.03, 0.22, 0.31, 0.5, D, 0.5, NONE, 0.5);
  plate(body, 0.035, 0, 0.37, 0.23, 0.37, 0.25);
  plate(body, 0.06, 0, 0.2, 0.17, 0.25, 0.11, trim);
  plate(body, -0.09, 0, 0.36, 0.12, 0.28, 0.27, trim);
  plate(body, 0.0, 0, 0.0, 0.2, 0.28, 0.13);
  s.put('rod', tilt(move(body, 0.152, 0, 0.375), Math.PI / 2), 0, 0, 0, 0.085, 0.085, 0.02, D, 0.3, g);
  for (const y of [-1, 1]) {
    s.put('box', body, 0.152, y * 0.11, 0.36, 0.012, 0.012, 0.2, D, 0.4, g);
    s.put('box', body, -0.153, y * 0.07, 0.36, 0.012, 0.014, 0.22, D, 0.4, g);
  }
  const head = move(body, 0.015, 0, 0.71);
  s.put('rod', body, 0, 0, 0.55, 0.09, 0.09, 0.14, D, 0.4, NONE, 0.8);
  s.put('skull', head, 0, 0, 0, 0.25, 0.25, 0.27, boss ? D : P, 0.3, NONE, 0.8);
  s.put('box', head, 0.055, 0, 0.012, 0.135, 0.185, 0.036, D, 0.2, eye);
  s.put('box', head, 0.075, 0, -0.07, 0.09, 0.11, 0.07, D, 0.5, NONE, 0.6);
  for (const y of [-1, 1]) s.put('rod', roll(move(head, -0.01, y * 0.105, 0.005), Math.PI / 2), 0, 0, 0, 0.075, 0.075, 0.03, trim, 0.35, NONE, 0.8);
  if (boss) for (const y of [-1, 0, 1]) plate(head, -0.01, y * 0.055, 0.15 - Math.abs(y) * 0.012, 0.09, 0.032, 0.075, gold);
  else plate(head, -0.01, 0, 0.13, 0.16, 0.03, 0.035, trim);
  for (const k of ['legR', 'legL']) {
    const [hip, knee, ankle, toe] = j[k], side = k === 'legR' ? 1 : -1;
    const up = s.limb(f, hip, knee, 0.15, D, 0.5, NONE, 0.5), low = s.limb(f, knee, ankle, 0.12, D, 0.5, NONE, 0.5);
    plate(up, 0.035, side * 0.015, -0.2, 0.12, 0.15, 0.26);
    s.put('box', up, 0.02, side * 0.095, -0.2, 0.014, 0.012, 0.2, D, 0.4, g);
    s.put('ball', f, knee[0] + 0.03, knee[1], knee[2], 0.12, 0.12, 0.13, trim, 0.35, NONE, 0.8);
    plate(low, 0.03, 0, -0.2, 0.12, 0.12, 0.28);
    const foot = tilt(move(f, ...ankle), -toe);
    plate(foot, 0.05, 0, -0.03, 0.27, 0.12, 0.095, trim);
  }
  for (const k of ['armR', 'armL']) {
    const [shoulder, elbow, hand] = j[k], side = k === 'armR' ? 1 : -1;
    s.put('ball', f, shoulder[0], shoulder[1] + side * 0.025, shoulder[2] + 0.015, 0.21, 0.19, 0.2, P, 0.35, NONE, 0.8);
    s.limb(f, shoulder, elbow, 0.1, D, 0.5, NONE, 0.5);
    const low = s.limb(f, elbow, hand, 0.09, D, 0.5, NONE, 0.5);
    plate(low, 0, side * 0.012, -0.13, 0.1, 0.1, 0.2);
    s.put('box', low, 0, side * 0.066, -0.13, 0.012, 0.012, 0.16, D, 0.4, g);
    s.put('ball', low, 0, 0, -0.29, 0.08, 0.065, 0.1, D, 0.4, NONE, 0.6);
  }
  if (j.gun && !off) drawGun(s, twist(tilt(move(f, ...j.gun[0]), j.gun[1]), j.gun[2]), o.gun);
}

// ---- things ------------------------------------------------------------------------------------

const COIN = ['.#.#..', '####..', '.#..#.', '.#..#.', '.###..', '.#..#.', '.#..#.', '####..', '.#.#..'];
const GOLD = [0.95, 0.60, 0.14];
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
export function drawThing(s, t, time) {
  const f = frame(t.x, t.y, 0.62 + Math.sin(time * 2.2 + t.x) * 0.06, time * 1.4 + t.y);
  if (t.kind === 'key') {
    s.put('box', f, 0, 0, 0.35, 0.03, 0.46, 0.3, GOLD, 0.25, [1.1, 0.62, 0.1], 0.8);
    for (const side of [-1, 1]) { s.put('box', f, side * 0.018, 0, 0.42, 0.01, 0.4, 0.05, [0.05, 0.04, 0.03], 0.5); s.put('box', f, side * 0.018, -0.12, 0.3, 0.01, 0.09, 0.07, [0.2, 0.2, 0.2], 0.3, [0.3, 1.6, 2.6]); }
  } else if (t.kind === 'piece') drawCoin(s, move(f, 0, 0, 0.35), 0.62, 1 + (Math.abs(Math.round(t.x + t.y)) % 3));
  else if (t.kind === 'health') {
    s.put('box', f, 0, 0, 0, 0.2, 0.38, 0.28, [0.85, 0.85, 0.82], 0.5, [0.1, 0.1, 0.1]);
    for (const side of [-1, 1]) { s.put('box', f, side * 0.1, 0, 0, 0.012, 0.2, 0.06, [0.7, 0.04, 0.03], 0.5, [1.4, 0.08, 0.05]); s.put('box', f, side * 0.1, 0, 0, 0.012, 0.06, 0.2, [0.7, 0.04, 0.03], 0.5, [1.4, 0.08, 0.05]); }
  } else {
    const c = [[0.4, 0.4, 0.42], [0.1, 0.32, 0.85], [0.85, 0.4, 0.05], [0.18, 0.55, 0.14]][t.weapon];
    s.put('box', f, 0, 0, -0.08, 0.22, 0.34, 0.18, c, 0.5, c.map(v => v * 0.5), 0.2);
    s.put('box', f, 0, 0, 0.02, 0.24, 0.36, 0.035, [0.06, 0.06, 0.06], 0.5);
    drawGun(s, move(twist(f, Math.PI / 2), -0.08, 0, 0.16), t.weapon);
  }
}
export function drawTree(s, t) {
  const f = frame(t.x, t.y, 0, t.turn, t.size);
  s.put('limb', roll(f, Math.PI), 0, 0, 0, 0.34, 0.34, 2.6, [0.16, 0.10, 0.06], 0.95, NONE, -1);
  for (const [x, y, z, d, c] of [[0, 0, 3.6, 2.9, 1], [0.8, 0.4, 3.1, 2.0, 0.85], [-0.7, 0.6, 3.2, 2.1, 0.92], [0.1, -0.9, 3.2, 2.0, 0.8], [0.1, 0.1, 4.6, 2.0, 1.12]])
    s.put('crown', f, x, y, z, d, d, d * 0.86, [0.13 * c * t.tone, 0.25 * c, 0.055 * c], 0.95, NONE, -1);
}
export const put = {move, tilt, twist, roll};
