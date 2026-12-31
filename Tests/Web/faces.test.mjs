// Faces: the browser builds the same ones as TTFaceLogic.h, everybody shows what happens, and all heads have their meshes.
import test from 'node:test';
import assert from 'node:assert/strict';
import {FACES, WARDROBE} from '../../site/play/data.mjs';
import {MOOD, cutBelow, faceOf, feel, headOf, lid, machineHead, makeFace, moodOfMachine, moodOfPerson, moodOfPlayer, moodOfSleeper, ownFace, row, screenOf, since, sleeperHead, sleeperOf} from '../../site/play/faces.mjs';
import {buildBodies} from '../../site/play/bodies.mjs';
import {Crowd, ROW, drawPerson, drawPlayer, drawZombie, drawMachine, frame} from '../../site/play/figures.mjs';
import {Person} from '../../site/play/traffic.mjs';
import {checkLook, dress} from '../../site/play/wardrobe.mjs';

const near = (a, b) => Math.abs(a - b) < 1e-7;

test('the faces are those of the Windows edition', () => {
  assert.ok(FACES.proof.length >= 20);
  for (const [seed, woman, age, shape, cut, beard, mark, iris, years, rests, screen, sleeper] of FACES.proof) {
    const f = makeFace(seed, !!woman, age);
    assert.ok(f.shape.every((v, k) => near(v, shape[k])) && near(f.age, years), `the shape of ${seed}`);
    assert.deepEqual([f.cut, f.beard, f.mark, f.iris, f.rests, screenOf(seed % 9, seed), sleeperOf(seed % 8, seed)], [cut, beard, mark, iris, rests, screen, sleeper], `what face ${seed} has`);
  }
});

test('a crowd has many faces: every cut, beard, mark and eye colour, and no two alike', () => {
  const seen = {cut: [new Set(), new Set()], beard: new Set(), mark: new Set(), iris: new Set(), rests: new Set()}, keys = new Set();
  for (let k = 0; k < 600; ++k) {
    const f = faceOf({}, k % 2 === 1);
    seen.cut[k % 2].add(f.cut); for (const n of ['beard', 'mark', 'iris', 'rests']) seen[n].add(f[n]);
    assert.ok(f.shape.every(v => v >= -1 && v <= 1) && f.age >= 0 && f.age <= 1);
    if (f.woman) assert.equal(f.beard, 0);
    keys.add(f.shape.map(v => v.toFixed(2)).join());
  }
  assert.equal(keys.size, 600);
  assert.deepEqual([seen.cut[0].size, seen.cut[1].size, seen.beard.size, seen.mark.size, seen.iris.size], [6, 6, 5, 5, 6]);
  assert.ok(seen.rests.size >= 5);
});

test('everybody shows what happens to them', () => {
  assert.equal(moodOfPerson({hurt: 0.2, flees: true}), MOOD.pain);
  assert.equal(moodOfPerson({flees: true, fright: 0.1}), MOOD.surprise);
  assert.equal(moodOfPerson({flees: true, fright: 3}), MOOD.fear);
  assert.equal(moodOfPerson({hunts: true, shoots: true}), MOOD.shout);
  assert.equal(moodOfPerson({hunts: true}), MOOD.anger);
  assert.equal(moodOfPerson({talks: true}), MOOD.smile);
  assert.equal(moodOfPerson({talks: true, rests: MOOD.sad}), MOOD.sad);
  assert.equal(moodOfPlayer({down: true, hurt: 0}), MOOD.asleep);
  assert.equal(moodOfPlayer({won: true}), MOOD.laugh);
  assert.equal(moodOfPlayer({health: 0.2}), MOOD.tired);
  assert.equal(moodOfMachine({hunts: true, seen: 0.2}), MOOD.surprise);
  assert.equal(moodOfMachine({hunts: true, seen: 2}), MOOD.anger);
  assert.equal(moodOfMachine({won: true}), MOOD.laugh);
  assert.equal(moodOfSleeper({hunts: true, strikes: true}), MOOD.shout);
  assert.equal(FACES.looks.length, 12);
  // No two moods look the same.
  for (let a = 0; a < 12; ++a) for (let b = 0; b < a; ++b) assert.ok(Math.hypot(...FACES.looks[a].map((v, k) => v - FACES.looks[b][k])) > 0.2, `moods ${a} and ${b}`);
});

test('a look changes softly, pain at once, and eyes blink', () => {
  const who = {};
  feel(who, MOOD.calm, 10);
  const some = [...feel(who, MOOD.smile, 10.05)], more = [...feel(who, MOOD.smile, 10.8)], to = FACES.looks[MOOD.smile];
  const off = l => Math.hypot(...l.map((v, k) => v - to[k]));
  assert.ok(off(some) > off(more) && off(more) < 0.05, 'the smile comes');
  const other = {}; feel(other, MOOD.calm, 10); const pain = [...feel(other, MOOD.pain, 10.1)];
  assert.ok(Math.abs(pain[2] - FACES.looks[MOOD.pain][2]) < 0.35 * Math.abs(FACES.looks[MOOD.calm][2] - FACES.looks[MOOD.pain][2]), 'pain is quick');
  assert.equal(since(who, false, 20), 20 + 99); since(who, true, 21); assert.equal(since(who, true, 23), 2);
  for (const seed of [1, 7, 1000]) {
    let shut = 0, open = 0;
    for (let t = 0; t < 60; t += 0.02) { const v = lid(seed, t); assert.ok(v >= 0 && v <= 1); if (v < 0.3) ++shut; if (v > 0.99) ++open; }
    assert.ok(shut > 30 && open > 2000, `${shut} shut, ${open} open`);
  }
});

test('the player can choose between eight faces, and hats fit on every head', () => {
  assert.equal(WARDROBE[0].choices.length, FACES.owns.length);
  for (const woman of [false, true]) {
    const all = new Set();
    for (let k = 0; k < FACES.owns.length; ++k) { const f = ownFace(k, woman); all.add(JSON.stringify([f.shape, f.cut, f.beard, f.mark])); assert.ok(f.cut < 6 && (!woman || !f.beard)); }
    assert.equal(all.size, FACES.owns.length);
    assert.ok(ownFace(0, woman).shape.every(v => v === 0) && ownFace(99, woman) !== undefined);
    for (let cut = 0; cut < 6; ++cut) { assert.equal(cutBelow(cut, woman, 2), woman ? 5 : 1); assert.ok(!(woman ? [4] : [0, 2, 3]).includes(cutBelow(cut, woman, 1))); assert.equal(cutBelow(cut, woman, 0), cut); }
  }
  assert.equal(dress(checkLook([5], {ranks: {}, vaults: 0, found: []})).face, 5);
});

test('all heads have their meshes, near and far', () => {
  const all = buildBodies(), sizes = new Set();
  const names = ['womanFace', 'manFace', ...[0, 1, 2, 3, 4, 5].map(k => `womanHair${k}`), ...[0, 1, 2, 3, 5].map(k => `manHair${k}`), ...[0, 1, 2, 3, 4].map(k => `machineHead${k}`)];
  for (const n of names) {
    assert.ok(all[n]?.length === 2, n);
    for (const m of all[n]) {
      assert.ok(m.pos.length / 3 < 65536 && m.pos.every(Number.isFinite) && m.nrm.every(Number.isFinite), n);
      assert.ok(m.idx.length > 1000 && m.idx.every(k => k < m.pos.length / 3), n);
    }
    assert.ok(all[n][1].idx.length < all[n][0].idx.length / 3, `${n} is simpler far away`);
    sizes.add(all[n][0].idx.length);
  }
  assert.equal(sizes.size, names.length, 'they are all different');
});

test('every figure hands its face to the shader', () => {
  const crowd = new Crowd(), props = {put() {}, clear_: {put() {}}}, s = {put() {}, line() {}}, at = frame(0, 0, 0, 0), base = {time: 3, speed: 0, walked: 0, gun: -1};
  const cop = Object.assign(new Person(0, 0), {woman: true}), rider = Object.assign(new Person(0, 0), {woman: false});
  drawPerson(s, crowd, props, at, {...base, head: headOf(cop, true, MOOD.fear, 3)}, cop);
  drawPerson(s, crowd, props, at, {...base, space: true, head: headOf(rider, false, MOOD.anger, 3)}, rider);
  drawPlayer(s, crowd, props, at, {...base, man: false, look: dress(checkLook([], {ranks: {}})), head: headOf({}, true, MOOD.calm, 3, {face: ownFace(2, true)})});
  for (let k = 0; k < 8; ++k) drawZombie(s, crowd, props, at, {...base, type: k, look: k / 9, head: sleeperHead({}, k % 2 === 1, k, MOOD.anger, 3)});
  for (let k = 0; k < 9; ++k) drawMachine(s, crowd, props, at, {...base, type: k, head: machineHead({}, k, MOOD.anger, 3)});
  crowd.finish();
  assert.equal(crowd.n, 20);
  const bodies = crowd.groups.filter(g => g.cut === undefined), heads = crowd.groups.filter(g => g.cut !== undefined);
  for (const list of [bodies, heads]) { assert.equal(list.reduce((n, g) => n + g.n, 0), 20); let next = 0; for (const g of list) { assert.equal(g.first, next); next += g.n; } }
  const built = buildBodies();
  for (const g of heads) assert.ok(built[g.kind + (g.kind === 'machine' ? 'Head' : 'Hair') + g.cut] || (g.kind === 'man' && g.cut === 4), `${g.kind} ${g.cut}`);
  for (let k = 0; k < 20; ++k) { const face = crowd.data.slice((k * ROW + 51) * 4, (k + 1) * ROW * 4); assert.equal(face.length, 28); assert.ok(face.every(Number.isFinite) && face.some(v => v !== 0)); }
  assert.equal(row(null).length, 28);
});
