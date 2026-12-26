// Photos: the same words, dates and poses as TTPhotoLogic.h, arms that reach, and no name on the picture.
import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {PHOTO} from '../../site/play/data.mjs';
import {SELFIE, armFor, isAllowed, nextPose, photoDate, photoTitle, photoUnder, photoWords, stance} from '../../site/play/photo.mjs';
import {pose} from '../../site/play/bodies.mjs';

const golden = JSON.parse(readFileSync(new URL('city.json', import.meta.url)));
const poses = PHOTO.poses.map((_, k) => k), views = PHOTO.views.map((_, k) => k);

test('words, dates and the order of the poses are those of the Windows game', () => {
  let h = 2166136261;
  const add = v => { for (let i = 0; i < 4; ++i) h = Math.imul(h ^ (v >>> (8 * i) & 255), 16777619) >>> 0; };
  for (let k = 0; k < 128; ++k) for (let level = 0; level < 25; level += 6) {
    const m = {vault: k + 1, level, rank: k % 5, points: k * 777, alive: k, crowd: 500, maze: k & 1, coin: k & 2, zombies: k & 4, explorer: k & 8, secured: k & 16, royale: k & 32, won: k & 64};
    for (const c of Buffer.from(`${photoTitle(m)}|${photoUnder(m)}|${photoWords(m)}|${photoDate(2026, k % 12 + 1, k % 28 + 1, k % 24, k % 60)}`)) add(c);
  }
  for (const p of poses) for (const v of views) for (let k = 0; k < 4; ++k) for (const step of [-1, 0, 1]) add(nextPose(p, step, v, !!(k & 1), !!(k & 2)));
  assert.equal(h, golden.photos);
});

test('every pose that is offered puts the hands where it says', () => {
  for (const v of views) for (const p of poses) {
    if (!isAllowed(p, v, false, false)) continue;
    const s = stance(p, v), plain = pose({speed: 0, walked: 0, aim: !!s.weapon, gun: s.weapon ? 0 : -1, torch: s.torch, time: 0}), held = pose({speed: 0, walked: 0, aim: !!s.weapon, gun: s.weapon ? 0 : -1, torch: s.torch, time: 0, arms: s.arms, tilt: s.tilt});
    assert.ok(held.bones.flat().every(Number.isFinite));
    for (const [side, hand] of [[0, 'left'], [1, 'right']]) {
      const arm = armFor(p, v, !side);
      if (!arm) { assert.deepEqual(held[hand], plain[hand]); continue; }
      assert.ok(Math.hypot(arm[0], arm[1], arm[2]) < 0.538, 'within reach');
      const other = pose({speed: 0, walked: 0, gun: -1, time: 0, arms: side ? [null, [arm[0], arm[1], arm[2] - 0.05, ...arm.slice(3)]] : [[arm[0], arm[1], arm[2] - 0.05, ...arm.slice(3)], null]});
      assert.ok(Math.abs(held[hand][2] - other[hand][2] - 0.05) < 1e-6, 'the hand is where the pose wants it');
    }
  }
});

test('one hand holds the camera of a selfie', () => {
  for (const p of poses) assert.equal([true, false].filter(left => armFor(p, SELFIE, left) === PHOTO.camera).length, 1);
});
