// Bodies of people and guard machines. No model file: a body is a formula (distance to its surface), turned into a mesh when
// the page loads and bent by a skeleton. Rest pose: x forward, y to the right, z up, feet on z = 0, arms a little away from the body.
import {BLADE, COVER} from './data.mjs';

const FLAT = COVER.flat;

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const mix = (a, b, t) => a + (b - a) * t;
const smooth = (a, b, v) => { const t = clamp((v - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); };

// ---- formulas ----------------------------------------------------------------------------------

/** A limb from a to b with two radii; flat squeezes it along x. */
const limb = (a, b, r1, r2, flat = 1) => {
  const ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2], l = ux * ux + uy * uy + uz * uz;
  return (x, y, z) => {
    const px = x - a[0], py = y - a[1], pz = z - a[2], t = clamp((px * ux + py * uy + pz * uz) / l, 0, 1);
    const ex = (px - ux * t) / flat, ey = py - uy * t, ez = pz - uz * t;
    return (Math.sqrt(ex * ex + ey * ey + ez * ez) - mix(r1, r2, t)) * Math.min(1, flat);
  };
};
const ball = (c, r) => {
  const m = Math.min(...r);
  return (x, y, z) => { const a = (x - c[0]) / r[0], b = (y - c[1]) / r[1], d = (z - c[2]) / r[2]; return (Math.sqrt(a * a + b * b + d * d) - 1) * m; };
};
/** A box with round edges, turned around y by tilt. */
const box = (c, h, r, tilt = 0) => {
  const co = Math.cos(tilt), si = Math.sin(tilt);
  return (x, y, z) => {
    const dx = x - c[0], dz = z - c[2], a = Math.abs(dx * co + dz * si) - h[0] + r, b = Math.abs(y - c[1]) - h[1] + r, d = Math.abs(dz * co - dx * si) - h[2] + r;
    const ox = Math.max(a, 0), oy = Math.max(b, 0), oz = Math.max(d, 0);
    return Math.sqrt(ox * ox + oy * oy + oz * oz) + Math.min(Math.max(a, b, d), 0) - r;
  };
};
/** A trunk: rows of [height, half width, half depth, middle]. power 2 is an ellipse, more is boxier. */
const trunk = (rows, power = 2.2) => (x, y, z) => {
  const last = rows.length - 1;
  let k = 0;
  while (k < last - 1 && z > rows[k + 1][0]) ++k;
  const A = rows[k], B = rows[k + 1], t = smooth(0, 1, (z - A[0]) / (B[0] - A[0]));
  const w = mix(A[1], B[1], t), d = mix(A[2], B[2], t), c = mix(A[3], B[3], t);
  const side = (Math.pow(Math.pow(Math.abs(y) / w, power) + Math.pow(Math.abs(x - c) / d, power), 1 / power) - 1) * Math.min(w, d);
  return Math.max(side, rows[0][0] - z, z - rows[last][0]);
};
const melt = (a, b, k) => { const h = Math.max(k - Math.abs(a - b), 0) / k; return Math.min(a, b) - h * h * k * 0.25; };
/** Smooth union of parts, k is the width of the seams. */
const union = (k, ...parts) => (x, y, z) => { let d = parts[0](x, y, z); for (let i = 1; i < parts.length; ++i) d = melt(d, parts[i](x, y, z), k); return d; };
const both = make => { const l = make(-1), r = make(1); return (x, y, z) => y < 0 ? l(x, y, z) : r(x, y, z); };

// ---- surface of a formula ----------------------------------------------------------------------

/** Surface nets: one vertex in every cell that the surface crosses. part(x, y, z) is kept for each vertex (what it is made of). */
function surface(field, part, lo, hi, cell) {
  const n = lo.map((v, k) => Math.ceil((hi[k] - v) / cell) + 1), [nx, ny, nz] = n, at = (i, j, k) => (i * ny + j) * nz + k;
  const f = new Float32Array(nx * ny * nz).fill(1), B = 4, far = cell * B * 0.9;
  // Most of the room is empty: look at blocks first.
  for (let i = 0; i < nx; i += B) for (let j = 0; j < ny; j += B) for (let k = 0; k < nz; k += B) {
    const c = field(lo[0] + (i + B / 2) * cell, lo[1] + (j + B / 2) * cell, lo[2] + (k + B / 2) * cell);
    const skip = Math.abs(c) > far * 1.9;
    for (let a = i; a < Math.min(nx, i + B); ++a) for (let b = j; b < Math.min(ny, j + B); ++b) for (let d = k; d < Math.min(nz, k + B); ++d)
      f[at(a, b, d)] = skip ? c : field(lo[0] + a * cell, lo[1] + b * cell, lo[2] + d * cell);
  }
  const index = new Int32Array(nx * ny * nz).fill(-1), pos = [], idx = [];
  const corner = [0, 1, 2, 3, 4, 5, 6, 7].map(c => [c & 1, c >> 1 & 1, c >> 2 & 1]), edges = [], S = [ny * nz, nz, 1], ways = corner.map(c => c[0] * S[0] + c[1] * S[1] + c[2]), v = new Float64Array(8);
  for (let a = 0; a < 8; ++a) for (const b of [1, 2, 4]) if (!(a & b)) edges.push([a, a | b]);
  for (let i = 0; i + 1 < nx; ++i) for (let j = 0; j + 1 < ny; ++j) for (let k = 0; k + 1 < nz; ++k) {
    const o = at(i, j, k), first = f[o] < 0;
    let c = 1;
    while (c < 8 && f[o + ways[c]] < 0 === first) ++c;
    if (c === 8) continue;
    for (c = 0; c < 8; ++c) v[c] = f[o + ways[c]];
    let x = 0, y = 0, z = 0, m = 0;
    for (const [a, b] of edges) if ((v[a] < 0) !== (v[b] < 0)) {
      const t = v[a] / (v[a] - v[b]), A = corner[a], C = corner[b];
      x += A[0] + (C[0] - A[0]) * t; y += A[1] + (C[1] - A[1]) * t; z += A[2] + (C[2] - A[2]) * t; ++m;
    }
    index[at(i, j, k)] = pos.length / 3;
    pos.push(lo[0] + (i + x / m) * cell, lo[1] + (j + y / m) * cell, lo[2] + (k + z / m) * cell);
  }
  for (let i = 1; i + 1 < nx; ++i) for (let j = 1; j + 1 < ny; ++j) for (let k = 1; k + 1 < nz; ++k) {
    const o = at(i, j, k), a = f[o] < 0;
    for (let d = 0; d < 3; ++d) {
      if (a === f[o + S[d]] < 0) continue;
      const u = S[(d + 1) % 3], v = S[(d + 2) % 3], q = [index[o], index[o - u], index[o - u - v], index[o - v]];
      if (q.some(e => e < 0)) continue;
      if (a) idx.push(q[0], q[1], q[2], q[0], q[2], q[3]); else idx.push(q[0], q[2], q[1], q[0], q[3], q[2]);
    }
  }
  const count = pos.length / 3, nrm = new Float32Array(count * 3), more = new Float32Array(count * 2), e = cell * 0.6;
  // The slope from four places around, a quarter less work than from six.
  let a, b, c, l;
  const slope = (x, y, z) => {
    const p = field(x + e, y - e, z - e), q = field(x - e, y - e, z + e), r = field(x - e, y + e, z - e), s = field(x + e, y + e, z + e);
    a = p - q - r + s; b = r + s - p - q; c = q + s - p - r; l = Math.sqrt(a * a + b * b + c * c) || 1; a /= l; b /= l; c /= l; l /= 4 * e;
  };
  for (let v = 0; v < count; ++v) {
    let x = pos[v * 3], y = pos[v * 3 + 1], z = pos[v * 3 + 2];
    slope(x, y, z);
    // One step towards the real surface makes small shapes crisp.
    const d = clamp(field(x, y, z) / Math.max(l, 0.4), -cell * 0.4, cell * 0.4);
    x -= a * d; y -= b * d; z -= c * d;
    pos[v * 3] = x; pos[v * 3 + 1] = y; pos[v * 3 + 2] = z;
    slope(x, y, z);
    nrm[v * 3] = a; nrm[v * 3 + 1] = b; nrm[v * 3 + 2] = c;
    const open = 0.5 * clamp(field(x + a * 0.03, y + b * 0.03, z + c * 0.03) / 0.03, 0, 1) + 0.3 * clamp(field(x + a * 0.07, y + b * 0.07, z + c * 0.07) / 0.07, 0, 1) + 0.2 * clamp(field(x + a * 0.14, y + b * 0.14, z + c * 0.14) / 0.14, 0, 1);
    more[v * 2] = part ? part(x, y, z) : 0;
    more[v * 2 + 1] = 0.35 + 0.65 * open;
  }
  return {pos: Float32Array.from(pos), nrm, more, idx: Uint16Array.from(idx)};
}

// ---- skeleton ----------------------------------------------------------------------------------

const J = {hip: [0, 0, 0.94], chest: [0, 0, 1.12], neck: [0, 0, 1.49], head: [0.01, 0, 1.60]};
const side = s => ({hip: [0, s * 0.095, 0.92], knee: [0.012, s * 0.105, 0.485], ankle: [-0.02, s * 0.112, 0.085], shoulder: [0, s * 0.185, 1.41], elbow: [0, s * 0.365, 1.1955], wrist: [0.022, s * 0.532, 0.997]});
const L = side(-1), R = side(1);
export const BONES = ['pelvis', 'chest', 'head', 'thighL', 'calfL', 'footL', 'thighR', 'calfR', 'footR', 'armL', 'foreL', 'handL', 'armR', 'foreR', 'handR'];
const REST = [J.hip, J.chest, J.head];
const CHAINS = [[L.hip, L.knee, L.ankle, 3], [R.hip, R.knee, R.ankle, 6], [L.shoulder, L.elbow, L.wrist, 9], [R.shoulder, R.elbow, R.wrist, 12]];

const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]], dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const unit = v => { const l = Math.hypot(...v) || 1; return [v[0] / l, v[1] / l, v[2] / l]; };
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
/** Frame of a bone from a to b: z points back to a, y to the right as far as possible. 12 numbers: three axes and the place. */
export function boneFrame(a, b, right = [0, 1, 0]) {
  const z = unit(sub(a, b)), t = dot(right, z), y = unit([right[0] - z[0] * t, right[1] - z[1] * t, right[2] - z[2] * t]), x = cross(y, z);
  return [...x, ...y, ...z, ...a];
}
const straight = p => [1, 0, 0, 0, 1, 0, 0, 0, 1, ...p];
const restFrames = [straight(J.hip), straight(J.chest), straight(J.head)];
for (const [a, b, c] of CHAINS.slice(0, 2)) restFrames.push(boneFrame(a, b), boneFrame(b, c), straight(c));
for (const [a, b, c] of CHAINS.slice(2)) restFrames.push(boneFrame(a, b), boneFrame(b, c), [...boneFrame(b, c).slice(0, 9), ...c]);

/** Which bones move a vertex: the two strongest. */
function weights(m, only) {
  const n = m.pos.length / 3, bones = new Uint8Array(n * 4), w = new Uint8Array(n * 4);
  for (let v = 0; v < n; ++v) {
    const p = [m.pos[v * 3], m.pos[v * 3 + 1], m.pos[v * 3 + 2]];
    let a = only ?? 1, b = a, t = 0;
    if (only === undefined) {
      // The limb that is nearest, or the trunk.
      let best = null, least = 1e9;
      for (const c of CHAINS) {
        if (c[0][1] * p[1] < 0) continue;
        for (const k of [0, 1]) {
          const A = c[k], d = sub(c[k + 1], A), l = Math.hypot(...d), q = sub(p, A), s = dot(q, d) / l;
          const e = Math.hypot(...sub(q, d.map(x => x / l * clamp(s, 0, l))));
          if (e < least) { least = e; best = {c, k, s, l}; }
        }
      }
      const {c, k, s, l} = best, root = c[3], arm = root > 8;
      const onLimb = arm ? Math.abs(p[1]) > 0.175 + Math.max(0, 1.43 - p[2]) * 0.16 && p[2] > 0.8 : p[2] < 0.86 || (p[2] < 0.97 && k === 0 && s > 0.01);
      if (!onLimb) {
        if (p[2] > 1.49) { a = 1; b = 2; t = smooth(1.49, 1.57, p[2]); } else { a = 0; b = 1; t = smooth(0.96, 1.22, p[2]); }
        if (arm && Math.abs(p[1]) > 0.12 && p[2] > 1.28) { a = 1; b = root; t = 0.5 * smooth(0.12, 0.19, Math.abs(p[1])); }
      } else if (k === 0) {
        a = root;
        if (s < (arm ? 0.11 : 0.14)) { b = arm ? 1 : 0; t = 1 - smooth(arm ? -0.03 : -0.06, arm ? 0.10 : 0.13, s); t = arm ? t * 0.9 : t; }
        else { b = root + 1; t = 0.5 * smooth(l - 0.07, l, s); }
      } else {
        a = root + 1;
        if (s < 0.07) { b = root; t = 0.5 * (1 - smooth(0, 0.07, s)); } else { b = root + 2; t = arm ? smooth(l - 0.025, l + 0.02, s) : smooth(l - 0.04, l + 0.005, s); }
      }
    }
    const q = Math.round(clamp(t, 0, 1) * 255);
    bones.set([a, b, 0, 0], v * 4);
    w.set([255 - q, q, 0, 0], v * 4);
  }
  m.bones = bones;
  m.weights = w;
  return m;
}

// ---- people ------------------------------------------------------------------------------------

const hand = s => {
  // A half closed hand: palm, finger block and thumb, hanging on the direction of the lower arm.
  const A = side(s), d = unit(sub(A.wrist, A.elbow)), at = (along, x, y) => [A.wrist[0] + d[0] * along + x, A.wrist[1] + d[1] * along + s * y, A.wrist[2] + d[2] * along];
  return union(0.014, limb(at(0.0, 0, 0), at(0.075, 0.004, 0), 0.026, 0.030), limb(at(0.085, 0.008, -0.004), at(0.135, 0.018, -0.03), 0.021, 0.015), limb(at(0.04, 0.026, -0.006), at(0.095, 0.045, -0.02), 0.013, 0.010));
};
function person(woman) {
  const T = woman
    ? [[0.80, 0.150, 0.105, -0.012], [0.88, 0.172, 0.122, -0.016], [0.96, 0.166, 0.118, -0.012], [1.05, 0.138, 0.102, 0], [1.13, 0.132, 0.099, 0.004], [1.25, 0.150, 0.118, 0.012], [1.33, 0.160, 0.116, 0.008], [1.41, 0.166, 0.092, -0.006], [1.455, 0.120, 0.076, -0.012], [1.49, 0.062, 0.062, -0.012], [1.52, 0.05, 0.052, -0.006]]
    : [[0.80, 0.150, 0.108, -0.006], [0.88, 0.166, 0.122, -0.008], [0.97, 0.160, 0.118, -0.002], [1.08, 0.154, 0.115, 0.004], [1.20, 0.172, 0.124, 0.006], [1.32, 0.188, 0.128, 0.004], [1.41, 0.188, 0.106, -0.006], [1.46, 0.130, 0.084, -0.012], [1.49, 0.076, 0.07, -0.01], [1.52, 0.06, 0.06, -0.004]];
  const k = woman ? 0.92 : 1.06, body = trunk(T, 2.25);
  const limbs = both(s => {
    const p = side(s);
    return union(0.035,
      limb(p.hip, p.knee, 0.092, 0.062 * (woman ? 0.97 : 1.02)), limb([p.knee[0] - 0.012, p.knee[1], p.knee[2] - 0.06], [p.ankle[0], p.ankle[1], 0.13], 0.061, 0.049), limb([p.ankle[0], p.ankle[1], 0.16], [p.ankle[0], p.ankle[1], 0.09], 0.052, 0.054));
  });
  const arms = both(s => {
    const p = side(s);
    return union(0.02, union(0.03, limb([0, s * 0.165, 1.405], p.elbow, 0.062 * k, 0.047 * k), limb(p.elbow, [p.wrist[0], p.wrist[1], p.wrist[2]], 0.047 * k, 0.036 * k)), hand(s));
  });
  const shoes = both(s => {
    const y = s * 0.114;
    return union(0.03, limb([-0.045, y, 0.052], [0.10, y + s * 0.012, 0.042], 0.049, 0.046), ball([0.135, y + s * 0.012, 0.034], [0.07, 0.048, 0.036]), limb([-0.025, y, 0.10], [-0.025, y, 0.06], 0.045, 0.05));
  });
  const ground = (x, y, z) => -z;
  // The hem of the jacket stands away from the trousers.
  const jacket = trunk(T.filter(r => r[0] > 0.9 && r[0] < 1.47).map(r => [r[0] === 0.96 || r[0] === 0.97 ? 0.915 : r[0], r[1] + (r[0] < 1.1 ? 0.016 : 0.009), r[2] + (r[0] < 1.1 ? 0.014 : 0.008), r[3]]), 2.25);
  const field = (x, y, z) => {
    let d = melt(body(x, y, z), jacket(x, y, z), 0.008);
    d = melt(d, limbs(x, y, z), z < 0.99 && z > 0.6 ? 0.05 : 0.02);
    d = melt(d, arms(x, y, z), z > 1.25 ? 0.05 : 0.004);
    d = melt(d, shoes(x, y, z), 0.012);
    return Math.max(d, ground(x, y, z));
  };
  // 0 trunk and legs, 1 arms.
  const part = (x, y, z) => Math.abs(y) > 0.175 + Math.max(0, 1.43 - z) * 0.16 && z > 0.8 ? 1 : 0;
  return {field, part, lo: [-0.2, -0.68, -0.02], hi: [0.26, 0.68, 1.56]};
}

/** Heads stand at their place on the body: the face without hair, or only the hair. cut: bun, bob, long, ponytail, curls, very short for a woman; short, crop, quiff, curls, bald, long for a man. */
function head(woman, cut, onlyHair) {
  const c = [0.012, 0, 1.648];
  const skull = union(0.03, ball([c[0] - 0.012, 0, c[2] + 0.028], [0.094, 0.074, 0.086]), ball([c[0] + 0.028, 0, c[2] - 0.028], [0.063, 0.059, 0.082]), ball([c[0] + 0.040, 0, c[2] - 0.078], [0.036, woman ? 0.032 : 0.04, 0.026]));
  const features = union(0.012,
    limb([c[0] + 0.094, 0, c[2] + 0.016], [c[0] + 0.107, 0, c[2] - 0.019], 0.006, 0.0095), ball([c[0] + 0.097, 0, c[2] - 0.024], [0.011, 0.015, 0.008]),
    ball([c[0] + 0.084, 0, c[2] - 0.051], [0.012, 0.020, 0.0105]), both(s => limb([c[0] + 0.086, s * 0.012, c[2] + 0.030], [c[0] + 0.068, s * 0.047, c[2] + 0.028], 0.0075, 0.007)),
    both(s => ball([c[0] + 0.062, s * 0.034, c[2] - 0.020], [0.022, 0.018, 0.018])));
  const ears = both(s => ball([c[0] - 0.008, s * 0.073, c[2] - 0.004], [0.017, 0.009, 0.028]));
  const neck = limb([c[0] - 0.02, 0, c[2] - 0.15], [c[0] - 0.006, 0, c[2] - 0.05], woman ? 0.047 : 0.056, woman ? 0.045 : 0.055);
  const eyes = both(s => ball([c[0] + 0.094, s * 0.031, c[2] + 0.008], [0.017, 0.019, 0.011]));
  const bare = (x, y, z) => { let d = melt(skull(x, y, z), features(x, y, z), 0.022); d = Math.max(d, -melt(eyes(x, y, z), 1, 0.01) + 0.004); d = melt(d, ears(x, y, z), 0.008); return melt(d, neck(x, y, z), 0.03); };
  const eyeballs = both(s => ball([c[0] + 0.070, s * 0.031, c[2] + 0.008], [0.0155, 0.0155, 0.0135]));
  // Hair: a thick cap that ends at a line above the forehead and behind the ears.
  const at = (x, y, z) => [c[0] + x, y, c[2] + z], curls = cut === (woman ? 4 : 3), thin = cut === (woman ? 5 : 1), grown = curls ? (woman ? 0.021 : 0.010) : thin ? -0.0042 : 0;
  const more = woman ? {
    1: union(0.02, both(s => limb(at(0.020, s * 0.074, 0.045), at(0.014, s * 0.080, -0.068), 0.020, 0.017)), ball(at(-0.046, 0, -0.022), [0.062, 0.080, 0.088]), limb(at(0.080, -0.040, 0.066), at(0.080, 0.040, 0.066), 0.015, 0.015)),
    2: union(0.022, both(s => limb(at(0.024, s * 0.072, 0.050), at(-0.004, s * 0.084, -0.150), 0.019, 0.017)), ball(at(-0.056, 0, -0.070), [0.044, 0.082, 0.128]), limb(at(0.060, -0.030, 0.092), at(0.012, 0.062, 0.070), 0.016, 0.013)),
    3: union(0.012, limb(at(-0.092, 0, 0.066), at(-0.136, 0, 0.010), 0.024, 0.026), limb(at(-0.136, 0, 0.010), at(-0.122, 0, -0.105), 0.026, 0.013), limb(at(0.058, -0.030, 0.090), at(0.010, 0.060, 0.070), 0.015, 0.012)),
    5: union(0.016, limb(at(0.070, -0.050, 0.060), at(0.050, 0.046, 0.092), 0.013, 0.018), both(s => limb(at(0.034, s * 0.068, 0.030), at(0.034, s * 0.066, -0.014), 0.010, 0.006)))
  }[cut] : {
    2: union(0.02, limb(at(0.060, -0.032, 0.100), at(0.066, 0.034, 0.112), 0.022, 0.026), ball(at(0.022, 0, 0.112), [0.058, 0.050, 0.026])),
    5: union(0.02, both(s => limb(at(0.016, s * 0.072, 0.046), at(-0.020, s * 0.078, -0.082), 0.016, 0.014)), ball(at(-0.052, 0, -0.040), [0.050, 0.078, 0.096]))
  }[cut];
  const cap = ball([c[0] - 0.02, 0, c[2] + 0.038], (woman ? [0.103, 0.084, 0.092] : [0.099, 0.081, 0.089]).map(v => v + grown)), back = ball([c[0] - 0.052, 0, c[2] + 0.0], (woman ? [0.062, 0.074, 0.088] : [0.058, 0.072, 0.074]).map(v => v + grown));
  const lock = cut ? more : woman ? union(0.02, limb([c[0] + 0.052, -0.036, c[2] + 0.094], [c[0] + 0.004, 0.066, c[2] + 0.066], 0.017, 0.014), ball([c[0] - 0.086, 0, c[2] + 0.104], [0.047, 0.047, 0.043])) : limb([c[0] + 0.058, -0.04, c[2] + 0.094], [c[0] + 0.062, 0.04, c[2] + 0.1], 0.02, 0.022);
  const hair = (x, y, z) => {
    const strands = curls ? 0.0042 * Math.sin(x * 190 + Math.sin(z * 90) * 2) * Math.sin(y * 200 + Math.sin(x * 80) * 2) * Math.sin(z * 185) : 0.0007 * Math.sin(Math.atan2(y, x - c[0] + 0.02) * 30 + (z - c[2]) * 40 + Math.sin(x * 40) * 1.5);
    const line = (x - c[0]) * 0.95 - 0.056 - (z - c[2]) * 0.22, low = c[2] - 0.004 + (x - c[0]) * 0.75 - z;
    const shell = Math.max(union(0.02, cap, back)(x, y, z), x > c[0] - 0.02 ? Math.max(Math.min(line, c[2] + 0.062 - z), low) : c[2] - 0.072 - z);
    // Nothing grows over the face.
    const free = x > c[0] + 0.02 && z < c[2] + 0.052 ? 0.056 - Math.abs(y) : -1;
    return Math.max(lock ? melt(shell, lock(x, y, z), 0.014) : shell, free) + strands;
  };
  // The hair lies on the skull: what is inside of it is left out.
  const inside = (x, y, z) => -0.006 - skull(x, y, z);
  return {field: onlyHair ? (x, y, z) => Math.max(hair(x, y, z), inside(x, y, z)) : (x, y, z) => Math.min(bare(x, y, z), eyeballs(x, y, z)), part: () => onlyHair ? 1 : -1, lo: [cut === 3 && woman ? -0.18 : -0.145, -0.112, woman && cut === 2 ? 1.44 : 1.5], hi: [0.15, 0.112, 1.83]};
}

// ---- guard machines ----------------------------------------------------------------------------

/** part > 0: armour plate, else the dark frame below it. */
function machine() {
  const bare = trunk([[0.84, 0.105, 0.085, 0], [0.92, 0.122, 0.092, 0], [1.02, 0.100, 0.08, 0], [1.12, 0.104, 0.084, 0.002], [1.28, 0.150, 0.105, 0.004], [1.41, 0.160, 0.09, -0.004], [1.46, 0.075, 0.06, -0.006], [1.56, 0.046, 0.046, 0]], 2.4);
  const ribs = (x, y, z) => bare(x, y, z) + (z > 0.98 && z < 1.16 ? 0.005 * (0.5 + 0.5 * Math.cos(z * 220)) : 0);
  const rods = both(s => {
    const p = side(s);
    return union(0.02, limb(p.hip, p.knee, 0.066, 0.048), limb(p.knee, p.ankle, 0.046, 0.036), ball([p.knee[0] + 0.006, p.knee[1], p.knee[2]], [0.056, 0.058, 0.056]), limb([0, s * 0.16, 1.41], p.elbow, 0.046, 0.036), limb(p.elbow, p.wrist, 0.036, 0.030), ball(p.elbow, [0.044, 0.044, 0.044]), hand(s));
  });
  const chest = trunk([[1.155, 0.108, 0.092, 0.012], [1.18, 0.142, 0.116, 0.012], [1.28, 0.186, 0.142, 0.010], [1.37, 0.190, 0.132, 0.002], [1.435, 0.150, 0.102, -0.006], [1.455, 0.10, 0.08, -0.008]], 2.9);
  // The chest plate has a notch for the light and a seam in the middle of the back.
  const plates = both(s => {
    const p = side(s), d = unit(sub(p.elbow, p.shoulder)), out = [0, s * Math.cos(0.7), Math.sin(0.7)];
    const mid = (a, b, t) => a.map((v, k) => mix(v, b[k], t));
    const shoulder = ball([0.0, s * 0.222, 1.425], [0.092, 0.082, 0.084]);
    const upper = limb(mid(p.shoulder, p.elbow, 0.42).map((v, k) => v + out[k] * 0.008), mid(p.shoulder, p.elbow, 0.80).map((v, k) => v + out[k] * 0.006), 0.050, 0.043);
    const lower = limb(mid(p.elbow, p.wrist, 0.22).map((v, k) => v + out[k] * 0.006), mid(p.elbow, p.wrist, 0.88).map((v, k) => v + out[k] * 0.005), 0.052, 0.040);
    const hip = box([0.0, s * 0.112, 0.925], [0.098, 0.052, 0.062], 0.03), thigh = limb([p.hip[0] + 0.022, p.hip[1] + s * 0.012, 0.80], [p.knee[0] + 0.022, p.knee[1] + s * 0.006, 0.585], 0.078, 0.060);
    const knee = box([p.knee[0] + 0.050, p.knee[1], p.knee[2] + 0.006], [0.024, 0.044, 0.056], 0.018, -0.1), shin = limb([p.knee[0] + 0.012, p.knee[1], 0.395], [p.ankle[0] + 0.012, p.ankle[1], 0.165], 0.064, 0.047);
    const boot = union(0.02, box([0.052, p.ankle[1] + s * 0.004, 0.044], [0.128, 0.052, 0.044], 0.026), limb([-0.03, p.ankle[1], 0.05], [-0.02, p.ankle[1], 0.115], 0.047, 0.046));
    return union(0.004, shoulder, upper, lower, hip, thigh, knee, shin, boot);
  });
  const belt = box([0.012, 0, 0.93], [0.094, 0.05, 0.048], 0.02), gorget = trunk([[1.43, 0.095, 0.078, -0.006], [1.50, 0.066, 0.062, -0.002]], 2.4);
  const armour = (x, y, z) => {
    let d = Math.min(Math.min(chest(x, y, z), plates(x, y, z)), Math.min(belt(x, y, z), gorget(x, y, z)));
    // Seams between the plates.
    if (z > 1.16 && z < 1.46 && Math.abs(y) < 0.19) {
      const a = Math.abs(z - 1.262 - Math.abs(y) * 0.28), b = x < 0 ? Math.abs(Math.abs(y) - 0.05) : Math.abs(Math.abs(y) - 0.012 - Math.max(0, z - 1.262) * 0.0) + (z > 1.262 ? 1 : 0);
      d += 0.011 * (1 - smooth(0.002, 0.008, Math.min(a, b)));
    }
    return d;
  };
  const frame = (x, y, z) => Math.min(ribs(x, y, z), rods(x, y, z));
  return {field: (x, y, z) => Math.max(Math.min(frame(x, y, z), armour(x, y, z)), -z), part: (x, y, z) => clamp((frame(x, y, z) - armour(x, y, z)) * 80, -1, 1), lo: [-0.22, -0.72, -0.02], hi: [0.28, 0.72, 1.6]};
}
/** The helmet of a machine: part > 0 shell. In front, lit by the shader: 0 a slot, 1 two lamps over a grille, 2 one big lens, 3 a bent slot, 4 a screen with a whole face. */
function helmet(kind) {
  const c = [0.008, 0, 1.655];
  const shell = union(0.035, ball([c[0] - 0.012, 0, c[2] + 0.018], [0.112, 0.092, 0.104]), box([c[0] + 0.012, 0, c[2] - 0.045], [0.078, 0.064, 0.060], 0.034));
  const jaw = union(0.012, box([c[0] + 0.046, 0, c[2] - 0.084], [0.056, 0.044, 0.028], 0.018), box([c[0] + 0.05, 0, c[2] - 0.028], [0.054, 0.05, 0.04], 0.02)), neck = limb([0, 0, 1.46], [0, 0, 1.58], 0.046, 0.044);
  const slot = box([c[0] + 0.10, 0, c[2] + 0.006], [0.055, 0.12, 0.0185], 0.008), visor = ball([c[0] - 0.012, 0, c[2] + 0.014], [0.104, 0.084, 0.09]);
  const cups = both(s => ball([c[0] - 0.012, s * 0.09, c[2] - 0.004], [0.036, 0.016, 0.036])), ridge = box([c[0] - 0.012, 0, c[2] + 0.112], [0.07, 0.013, 0.018], 0.008);
  const at = (x, y, z) => [c[0] + x, y, c[2] + z], bent = (x, y, z) => slot(x, y, z - Math.abs(y) * 0.40 + 0.010);
  const holes = [slot, both(s => ball(at(0.095, s * 0.037, 0.012), [0.050, 0.027, 0.027])), ball(at(0.095, 0, 0.010), [0.060, 0.043, 0.043]), bent, box(at(0.110, 0, -0.012), [0.060, 0.066, 0.064], 0.02)][kind];
  const extra = [null,
    union(0.006, both(s => limb(at(-0.030, s * 0.060, 0.085), at(-0.075, s * 0.066, 0.140), 0.010, 0.004)), box(at(0.066, 0, -0.058), [0.040, 0.050, 0.030], 0.014)),
    union(0.006, limb(at(-0.020, 0.098, 0.020), at(-0.036, 0.104, 0.175), 0.0075, 0.0035), ball(at(-0.036, 0.104, 0.178), [0.009, 0.009, 0.009]), box(at(0.020, 0, 0.100), [0.062, 0.022, 0.016], 0.01)),
    union(0.006, both(s => limb(at(0.020, s * 0.070, 0.070), at(-0.105, s * 0.092, 0.135), 0.018, 0.003)), both(s => limb(at(0.075, s * 0.040, -0.030), at(0.066, s * 0.052, -0.095), 0.016, 0.008))),
    union(0.006, both(s => ball(at(-0.012, s * 0.098, 0.004), [0.044, 0.018, 0.044])), limb(at(-0.060, -0.060, 0.090), at(-0.080, -0.066, 0.165), 0.006, 0.003))][kind];
  // What is lit lies behind the hole.
  const inner = [null, both(s => ball(at(0.070, s * 0.037, 0.012), [0.024, 0.025, 0.025])), ball(at(0.066, 0, 0.010), [0.034, 0.040, 0.040]), null, box(at(0.052, 0, -0.012), [0.030, 0.064, 0.062], 0.018)][kind];
  const armour = (x, y, z) => Math.min(Math.max(extra ? melt(shell(x, y, z), extra(x, y, z), 0.008) : shell(x, y, z), -holes(x, y, z)), Math.min(cups(x, y, z), kind === 4 ? 1 : ridge(x, y, z)));
  const frame = (x, y, z) => Math.min(Math.min(visor(x, y, z), kind === 4 ? 1 : jaw(x, y, z)), Math.min(neck(x, y, z), inner ? inner(x, y, z) : 1));
  return {field: (x, y, z) => Math.min(armour(x, y, z), frame(x, y, z)), part: (x, y, z) => clamp((frame(x, y, z) - armour(x, y, z)) * 80, -1, 1), lo: [-0.15, -0.13, 1.45], hi: [0.15, 0.13, kind ? 1.85 : 1.81]};
}

/** All meshes: near ones and simple ones for the distance. */
export function buildBodies() {
  const make = (s, cell, only) => weights(surface(s.field, s.part, s.lo, s.hi, cell), only);
  const W = person(true), M = person(false), K = machine(), heads = {};
  for (const who of ['woman', 'man']) {
    const f = head(who === 'woman', 0, false);
    heads[who + 'Face'] = [make(f, 0.0062, 2), make(f, 0.016, 2)];
    for (let k = 0; k < 6; ++k) if (who === 'woman' || k !== 4) { const h = head(who === 'woman', k, true); heads[who + 'Hair' + k] = [make(h, 0.0070, 2), make(h, 0.017, 2)]; }
  }
  for (let k = 0; k < 5; ++k) { const h = helmet(k); heads['machineHead' + k] = [make(h, 0.0075, 2), make(h, 0.017, 2)]; }
  return {
    woman: [make(W, 0.0155), make(W, 0.032)], man: [make(M, 0.0155), make(M, 0.032)], machine: [make(K, 0.0125), make(K, 0.026)], ...heads
  };
}

// ---- moving ------------------------------------------------------------------------------------

/** Elbow or knee between two points: upper and lower length, and the side it bends to. b comes closer when it is out of reach. */
function joint(a, b, upper, lower, way) {
  const d = sub(b, a), most = (upper + lower) * 0.999;
  let l = Math.hypot(...d);
  if (l > most) { for (let k = 0; k < 3; ++k) b[k] = a[k] + d[k] * most / l; l = most; }
  const n = unit(d), t = (upper * upper - lower * lower + l * l) / (2 * l || 1), h = Math.sqrt(Math.max(0, upper * upper - t * t)), s = dot(way, n), q = unit(way.map((v, k) => v - n[k] * s));
  return a.map((v, k) => v + n[k] * t + q[k] * h);
}
const FRONT_HAND = [[0.0, -0.02], [0.17, 0.0], [0.27, 0.0], [0.3, 0.02], null, [0.24, -0.03], [0.3, 0.01]]; // where the left hand holds each weapon
const turned = (yaw, pitch, p) => { // pitch leans the nose of x down, yaw turns to the right
  const c = Math.cos(yaw), s = Math.sin(yaw), a = Math.cos(pitch), b = Math.sin(pitch), x = [c * a, s * a, -b], y = [-s, c, 0], z = [c * b, s * b, a];
  return [...x, ...y, ...z, ...p];
};
const inFrame = (f, x, y, z) => [f[0] * x + f[3] * y + f[6] * z + f[9], f[1] * x + f[4] * y + f[7] * z + f[10], f[2] * x + f[5] * y + f[8] * z + f[11]];

/**
 * The frames of all bones in the frame of the figure, and where the weapon is.
 * o: speed, walked (metres), aim, out (how far the weapon is held to the right), pitch, gun (-1 none), kick (1 to 0 after a shot), torch, time, still (seconds of standing), panic,
 * low (0 to 1: crouches), flat (0 to 1: from there to lying face down, crawling by speed and walked), load (0 to 1 while reloading), flinch (1 to 0 after a hit), arms (for a photo: left and right as in PHOTO, or null), tilt (the head leans to its right side)
 */
export function pose(o) {
  if (o.ride) return sits(o);
  const run = smooth(2.6, 6.2, o.speed), go = smooth(0.05, 1.5, o.speed), phase = o.walked * 2 * Math.PI / (1.5 + run * 1.15), breath = Math.sin((o.time || 0) * 1.7) * (1 - go), aim = o.aim ? 1 : 0;
  const flinch = o.flinch || 0, load = o.load || 0, busy = smooth(0, 0.12, load) * (1 - smooth(0.85, 1, load));
  const low = o.low || 0, k = smooth(0, 1, o.flat || 0), pull = k > 0 ? o.walked * Math.PI / FLAT.pull : 0, crawl = k * smooth(0.03, 0.4, o.speed), beat = Math.sin(pull) * crawl;
  const lie = (v, w) => k > 0 ? v.map((x, n) => mix(x, w[n], k)) : v, lean = aim * 0.06 + 0.05 * go * (1 - aim) + 0.24 * run - 0.2 * flinch + low * (0.42 - 0.3 * aim), bob = Math.abs(Math.sin(phase)) * (0.03 + 0.03 * run) * go - 0.018 - 0.028 * run - aim * 0.035 - 0.44 * low;
  const twist = Math.sin(phase) * (0.10 + 0.16 * run) * go * (1 - aim) + 0.16 * flinch, hipY = Math.cos(phase) * 0.018 * go;
  const hip = lie([0, hipY, J.hip[2] + bob], [0.10, -beat * 0.03, 0.165]), pelvis = turned(mix(-twist * 0.5, beat * 0.12, k), mix(lean * 0.45, 1.5, k), hip), chest = turned(mix(twist + (aim && o.gun > 0 ? -0.42 : aim * -0.1), -beat * 0.12 - 0.06, k), mix(lean, 1.1, k), inFrame(pelvis, 0, 0, J.chest[2] - J.hip[2]));
  chest[11] += breath * 0.003;
  const neck = inFrame(chest, 0, 0, J.neck[2] - J.chest[2]), look = mix(o.aim ? clamp(-(o.pitch || 0), -0.6, 0.6) : lean * (0.25 - 0.75 * low) + (o.nod || 0), clamp(-(o.pitch || 0), -0.35, 0.4), k);
  const head = turned((aim ? 0.04 : twist * 0.2) + (o.turn || 0), look, inFrame(chest, 0.01, 0, J.head[2] - J.chest[2]));
  if (o.tilt) for (let k = 0, c = Math.cos(o.tilt), s = Math.sin(o.tilt); k < 3; ++k) { const y = head[3 + k], z = head[6 + k]; head[3 + k] = y * c - z * s; head[6 + k] = z * c + y * s; }
  const out = [pelvis, chest, head], tips = {};
  for (const s of [-1, 1]) {
    const leg = phase + (s > 0 ? 0 : Math.PI), reach = (0.29 + 0.24 * run) * go, lift = Math.max(0, Math.cos(leg)) * (0.09 + 0.30 * run) * go, stand = aim && go < 0.3 ? -s * 0.15 : low * (1 - go) * -s * 0.17;
    const a = inFrame(pelvis, 0, s * 0.095, -0.02), draw = Math.max(0, s * Math.sin(pull)) * crawl; // lying: the leg is pulled up beside the body while the other arm reaches out
    const foot = lie([Math.sin(leg) * reach - 0.02 - lean * 0.12 + stand, s * (0.102 + 0.045 * aim * (1 - go) - 0.03 * run), 0.085 + lift], [hip[0] - 0.80 + 0.36 * draw, s * (0.15 + 0.12 * draw), 0.07]);
    const knee = joint(a, foot, 0.436, 0.40, lie([1, s * 0.14, 0], [0.12, s, -0.02])), toe = Math.max(0, -Math.sin(leg)) * (0.45 + 0.5 * run) * go - Math.max(0, Math.sin(leg)) * 0.25 * go * (lift > 0.01 ? 1 : 0.2);
    out.push(boneFrame(a, knee), boneFrame(knee, foot), turned(mix(s * 0.12 * (1 - run), s * 0.3, k), mix(Math.max(0, toe), 2.25, k), foot));
  }
  for (const s of [-1, 1]) {
    const leg = phase + (s > 0 ? 0 : Math.PI), swing = -Math.sin(leg) * (0.36 + 0.62 * run) * go + 0.03, bend = 0.20 + 0.26 * go + 1.15 * run, spread = 0.10 + 0.05 * run;
    const a = inFrame(chest, 0, s * 0.185, 1.41 - J.chest[2]), elbow = [a[0] + Math.sin(swing) * 0.28, a[1] + s * 0.28 * spread, a[2] - Math.cos(swing) * 0.275];
    const wrist = [elbow[0] + Math.sin(swing + bend) * 0.258, elbow[1] - s * 0.02 * (1 + 3 * run), elbow[2] - Math.cos(swing + bend) * 0.258];
    tips[s] = [a, elbow, wrist];
    if (k > 0) { const w = lie(wrist, [a[0] + 0.19 - s * beat * 0.13, s * 0.15, 0.05 + 0.05 * Math.max(0, -s * Math.cos(pull)) * crawl]); tips[s] = [a, joint(a, w, 0.28, 0.258, [-0.2, s, -0.25]), w]; }
  }
  // Where a hand that stands at (x, y, z) goes when the body is lower.
  const hand = ([x, y, z]) => lie([x, y, z + bob], [chest[9] + 0.2 + x * 0.8, y, Math.max(0.07, z - 1.02)]);
  let gun = null;
  const kick = o.kick || 0;
  if (o.gun >= 0 && o.gun !== 4 && o.gun !== BLADE) {
    const p = aim ? (o.pitch || 0) + kick * 0.05 + 0.3 * busy : -0.62 - 0.1 * run, c = Math.cos(p), q = Math.sin(p), long = o.gun > 0, yaw = aim ? beat * 0.05 : long ? -0.5 : 0;
    const ahead = (o.gun === 5 ? 0.20 : aim ? (long ? 0.27 : 0.46) : long ? 0.17 : 0) - kick * 0.05;
    if (aim || long) {
      const grip = lie([c * ahead + neck[0] * 0.5, aim ? (long ? 0.10 : 0.07) + (o.out || 0) : 0.17, (aim ? 1.405 : 1.04) + bob + q * ahead], [chest[9] + 0.25 + c * ahead * 0.85 + beat * 0.05, 0.09 + beat * 0.015, Math.max(0.12, 0.26 + q * ahead)]), along = [c * Math.cos(yaw), c * Math.sin(yaw), q], fore = FRONT_HAND[o.gun];
      const left = [grip[0] + along[0] * fore[0] - q * fore[1], grip[1] + along[1] * fore[0] - 0.02, grip[2] + along[2] * fore[0] + c * fore[1]];
      const reach = v => [v[0] - along[0] * 0.07, v[1] - along[1] * 0.07, v[2] - along[2] * 0.07 - 0.01], r = reach(grip), l = reach(left), down = lie([-0.25, 0.55, -0.9], [-0.1, 0.8, -0.8]), down2 = lie([0.1, -0.6, -0.9], [-0.1, -0.8, -0.8]);
      const away = smooth(0.05, 0.28, load) * (1 - smooth(0.42, 0.66, load)); // to the belt for a magazine and back
      if (away > 0) { const belt = hand([0.02, -0.25, 0.98]); for (let k = 0; k < 3; ++k) l[k] = mix(l[k], belt[k], away); }
      tips[1] = [tips[1][0], joint(tips[1][0], r, 0.28, 0.258, down), r];
      if (o.torch < 0.5 || !o.torch) tips[-1] = [tips[-1][0], joint(tips[-1][0], l, 0.28, 0.258, down2), l];
      gun = {at: grip, pitch: p, yaw};
    } else {
      const w = tips[1][2], d = unit(sub(w, tips[1][1]));
      gun = {at: [w[0] + d[0] * 0.07, w[1], w[2] + d[2] * 0.07], pitch: Math.atan2(d[2], d[0]) + 0.35, yaw: 0};
    }
  } else if (o.gun === 4) { // a grenade: beside the head, then the arm swings forward and down
    const t = kick > 0 ? 1 - kick : 1, up = hand([-0.06, 0.34, 1.60]), out = hand([0.52, 0.12, 1.62]), low = hand([0.40, -0.02, 1.16]), w = aim ? t < 0.4 ? low.map((v, k) => mix(out[k], v, t / 0.4)) : up.map((v, k) => mix(low[k], v, (t - 0.4) / 0.6)) : tips[1][2].slice();
    if (aim) tips[1] = [tips[1][0], joint(tips[1][0], w, 0.28, 0.258, [-0.2, 0.9, -0.3]), w];
    if (!(kick > 0 || o.empty || (load > 0 && load < 0.45))) gun = {at: [w[0] + 0.04, w[1], w[2] + (aim ? 0.05 : -0.05)], pitch: aim ? 0.2 : -1.2, yaw: 0};
  } else if (o.gun === BLADE) {
    const s = kick, w = aim ? hand([0.32 + 0.36 * s, 0.24 - 0.34 * s, 1.28 - 0.18 * s]) : tips[1][2].slice();
    if (aim) tips[1] = [tips[1][0], joint(tips[1][0], w, 0.28, 0.258, [-0.2, 0.7, -0.8]), w];
    gun = {at: [w[0] + 0.05, w[1], w[2] - 0.02], pitch: aim ? 0.6 - 1.0 * s : -0.3, yaw: -0.5 * s};
  }
  if (o.torch > 0.02) { // the hour glass is held up in the left hand
    const t = o.torch, held = hand([0.36, -0.26, 1.42]), w = tips[-1][2].map((v, k) => mix(v, held[k], t));
    tips[-1] = [tips[-1][0], joint(tips[-1][0], w, 0.28, 0.258, [0.1, -0.7, -0.8]), w];
  }
  if (o.reach > 0) for (const s of [-1, 1]) { // a zombie stretches out its arms and strikes with them
    const sway = Math.sin((o.time || 0) * 2.3 + s) * 0.03, w = tips[s][2].map((v, k) => mix(v, [0.50 + 0.06 * kick, s * (0.13 - 0.05 * kick), 1.36 + bob + sway + s * 0.03 - 0.22 * kick][k], o.reach));
    tips[s] = [tips[s][0], joint(tips[s][0], w, 0.28, 0.258, [0, s * 0.4, -1]), w];
  }
  if (o.phone) { const w = [0.10, 0.15, 1.56 + bob]; tips[1] = [tips[1][0], joint(tips[1][0], w, 0.28, 0.258, [0.5, 0.25, -1]), w]; }
  const twists = {};
  if (o.arms) for (const s of [-1, 1]) {
    const m = o.arms[s < 0 ? 0 : 1];
    if (!m) continue;
    const a = tips[s][0], w = [a[0] + m[0], a[1] + s * m[1], a[2] + m[2]];
    tips[s] = [a, joint(a, w, 0.28, 0.258, [m[3], s * m[4], m[5]]), w];
    twists[s] = s * m[6] * Math.PI / 180;
  }
  for (const s of [-1, 1]) { const [a, b, c] = tips[s], f = boneFrame(b, c); if (twists[s]) for (let k = 0, p = Math.cos(twists[s]), q = Math.sin(twists[s]); k < 3; ++k) { const x = f[k], y = f[3 + k]; f[k] = x * p + y * q; f[3 + k] = y * p - x * q; } out.push(boneFrame(a, b), f, [...f.slice(0, 9), ...c]); }
  return {bones: out, gun, left: tips[-1][2], right: tips[1][2], head, chest};
}

/** Somebody on the saddle or the open seat of a vehicle, in the frame of the vehicle. o.ride: hip, back, hand and foot of its kind (TTCarLogic.h); o.steer: how far the front wheel is turned. */
function sits(o) {
  const R = o.ride, hip = R.hip, turnBars = (o.steer || 0) * 0.5, flinch = o.flinch || 0;
  const pelvis = turned(0, R.back * 0.35 - 0.1, hip), chest = turned(turnBars * 0.12, R.back - 0.15 * flinch, inFrame(pelvis, 0, 0, J.chest[2] - J.hip[2]));
  chest[11] += Math.sin((o.time || 0) * 1.7) * 0.003;
  const head = turned(o.turn || 0, (o.nod || 0) + clamp(-(o.pitch || 0), -0.3, 0.3) * 0.4, inFrame(chest, 0.01 + R.back * 0.03, 0, J.head[2] - J.chest[2])), out = [pelvis, chest, head], tips = {};
  for (const s of [-1, 1]) {
    const a = inFrame(pelvis, 0, s * 0.095, -0.02), foot = [R.foot[0], hip[1] + s * R.foot[1], R.foot[2] + 0.085], knee = joint(a, foot, 0.436, 0.40, [1, s * 0.3, 0.7]);
    out.push(boneFrame(a, knee), boneFrame(knee, foot), turned(s * 0.1, 0.12, foot));
  }
  for (const s of [-1, 1]) {
    const a = inFrame(chest, 0, s * 0.185, 1.41 - J.chest[2]), w = [R.hand[0] - 0.07 - s * R.hand[1] * Math.sin(turnBars), hip[1] + s * R.hand[1], R.hand[2] + 0.035], b = joint(a, w, 0.28, 0.258, [-0.1, s * 0.75, -0.45]), f = boneFrame(b, w);
    tips[s] = [a, b, w];
    out.push(boneFrame(a, b), f, [...f.slice(0, 9), ...w]);
  }
  return {bones: out, gun: null, left: tips[-1][2], right: tips[1][2], head, chest};
}

const inverse = restFrames.map(f => { const t = [f[9], f[10], f[11]]; return {r: f, t: [-dot(f.slice(0, 3), t), -dot(f.slice(3, 6), t), -dot(f.slice(6, 9), t)]}; });
/** Writes three rows of four numbers for each bone: from the rest pose to the world. place is the frame of the figure (12 numbers). */
export function skin(out, at, place, bones) {
  for (let b = 0; b < bones.length; ++b) {
    const P = bones[b], {r, t} = inverse[b];
    // A = P * transpose(rest axes), then place * A.
    const m = [];
    for (let row = 0; row < 3; ++row) {
      const p0 = P[row], p1 = P[3 + row], p2 = P[6 + row];
      m.push(p0 * r[0] + p1 * r[3] + p2 * r[6], p0 * r[1] + p1 * r[4] + p2 * r[7], p0 * r[2] + p1 * r[5] + p2 * r[8], p0 * t[0] + p1 * t[1] + p2 * t[2] + P[9 + row]);
    }
    for (let row = 0; row < 3; ++row) for (let c = 0; c < 4; ++c) {
      out[at++] = place[row] * m[c] + place[3 + row] * m[4 + c] + place[6 + row] * m[8 + c] + (c === 3 ? place[9 + row] : 0);
    }
  }
  return at;
}
