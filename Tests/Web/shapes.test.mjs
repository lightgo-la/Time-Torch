// The meshes of the browser edition: no holes in a box with broken edges, and nothing broken in any of them.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as Shapes from '../../site/play/shapes.mjs';

const {Model} = Shapes;

test('a box with broken edges is closed, whatever its size and direction', () => {
  for (const [size, edge, turn] of [[[20, 40, 12], 3, [0, 0, 0]], [[16, 43, 14], 3, [0, 0, -16]], [[5, 5, 200], 1, [20, 35, 50]], [[8, 8, 8], 0, [0, 0, 0]]]) {
    const m = new Model().box(size, [3, -7, 11], [1, 1, 1], 0, turn, edge), at = k => m.pos.slice(k * 3, k * 3 + 3).map(v => Math.round(v * 1e5)).join(), edges = new Map();
    for (let i = 0; i < m.idx.length; i += 3) for (let k = 0; k < 3; ++k) { const e = [at(m.idx[i + k]), at(m.idx[i + (k + 1) % 3])].sort().join(' '); edges.set(e, (edges.get(e) || 0) + 1); }
    assert.ok([...edges.values()].every(n => n === 2), `a box of ${size} has a hole`);
  }
});

test('all meshes have finite places, normals of length one and only triangles that exist', () => {
  let meshes = 0;
  for (const [name, build] of Object.entries(Shapes)) {
    if (!/^build/.test(name)) continue;
    for (const [part, m] of Object.entries(build())) {
      if (!m || !m.pos) continue;
      ++meshes;
      const n = m.pos.length / 3;
      assert.ok(n > 0 && m.nrm.length === n * 3 && m.pos.every(Number.isFinite), `${name}: ${part}`);
      assert.ok(m.idx.length % 3 === 0 && m.idx.every(k => k >= 0 && k < n), `${name}: triangles of ${part}`);
      for (let k = 0; k < n; ++k) assert.ok(Math.abs(Math.hypot(m.nrm[k * 3], m.nrm[k * 3 + 1], m.nrm[k * 3 + 2]) - 1) < 0.01, `${name}: normal ${k} of ${part}`);
    }
  }
  assert.ok(meshes > 40, `${meshes} meshes`);
});
