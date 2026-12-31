// Faces: how one is built and what it shows (TTFaceLogic.h). The shaders of the heads read what row() returns.
import {FACES} from './data.mjs';

export const MOOD = {calm: 0, smile: 1, laugh: 2, surprise: 3, anger: 4, shout: 5, fear: 6, pain: 7, sad: 8, tired: 9, focus: 10, asleep: 11};
const EYE_SIZE = 0, BROWS = 3, LIPS = 7, JAW = 8, PARTS = 12, CUTS = 6, BALD = 4;

/** A well mixed number from 0 to 1 for a seed and a place in the row. */
export function dice(seed, n) {
  let x = (Math.imul(seed + 1, 0x9E3779B1) ^ Math.imul(n + 1, 0x85EBCA77)) >>> 0;
  x ^= x >>> 15; x = Math.imul(x, 0x2C1B3C6D) >>> 0; x ^= x >>> 12; x = Math.imul(x >>> 0, 0x297A2D39) >>> 0; x ^= x >>> 15;
  return (x >>> 0) / 4294967296;
}
/** TTFace::Make. age below 0: any. */
export function makeFace(seed, woman, age = -1) {
  const shape = Array.from({length: PARTS}, (_, k) => dice(seed, k * 2) + dice(seed, k * 2 + 1) - 1), years = dice(seed, 30);
  const f = {seed, woman, shape, age: age < 0 ? years * years : age};
  shape[JAW] += woman ? -0.2 : 0.15; shape[BROWS] += woman ? -0.45 : 0.2; shape[LIPS] += woman ? 0.25 : -0.1;
  for (let k = 0; k < PARTS; ++k) shape[k] = Math.max(-1, Math.min(1, shape[k]));
  f.cut = Math.floor(dice(seed, 31) * CUTS);
  if (!woman && f.cut === BALD && f.age < 0.25) f.cut = 1;
  const b = dice(seed, 32), m = dice(seed, 33), t = dice(seed, 35);
  f.beard = woman ? 0 : b < 0.38 ? 0 : b < 0.62 ? 1 : b < 0.72 ? 2 : b < 0.84 ? 3 : 4;
  f.mark = m < 0.62 ? 0 : m < 0.76 ? 1 : m < 0.86 ? 2 : m < 0.92 ? 3 : 4;
  f.iris = Math.floor(dice(seed, 34) * 6);
  f.rests = t < 0.42 ? MOOD.calm : t < 0.70 ? MOOD.smile : t < 0.82 ? MOOD.tired : t < 0.90 ? MOOD.sad : MOOD.focus;
  return f;
}
export const screenOf = (type, seed) => FACES.screens[type < 0 || type > 8 ? 0 : type][dice(seed, 40) < 0.5 ? 0 : 1];
export const sleeperOf = (type, seed) => type >= 3 && type < 8 ? type : Math.floor(dice(seed, 41) * 3);

/** What somebody shows (TTFace::OfPerson and the others). hurt, fright, seen: seconds since then. */
export function moodOfPerson({down = false, hurt = 99, flees = false, fright = 99, hunts = false, shoots = false, talks = false, rests = 0}) {
  if (down) return MOOD.asleep;
  if (hurt < 0.7) return MOOD.pain;
  if (flees) return fright < 0.6 ? MOOD.surprise : MOOD.fear;
  if (shoots) return MOOD.shout;
  if (hunts) return MOOD.anger;
  return talks && rests !== MOOD.sad && rests !== MOOD.tired ? MOOD.smile : rests;
}
export function moodOfPlayer({down = false, hurt = 99, health = 1, falls = false, aims = false, sprints = false, talks = false, won = false}) {
  if (down) return MOOD.asleep;
  if (hurt < 0.6) return MOOD.pain;
  if (won) return MOOD.laugh;
  if (falls) return MOOD.surprise;
  if (aims) return MOOD.focus;
  if (health < 0.35) return MOOD.tired;
  return talks ? MOOD.smile : sprints ? MOOD.focus : MOOD.calm;
}
export const moodOfMachine = ({off = false, hurt = 99, hunts = false, seen = 99, won = false}) => off ? MOOD.asleep : hurt < 0.45 ? MOOD.pain : won ? MOOD.laugh : hunts ? (seen < 0.7 ? MOOD.surprise : MOOD.anger) : MOOD.calm;
export const moodOfSleeper = ({off = false, hurt = 99, hunts = false, strikes = false}) => off ? MOOD.asleep : hurt < 0.35 ? MOOD.pain : strikes ? MOOD.shout : hunts ? MOOD.anger : MOOD.tired;

// Everybody keeps the look of the last picture, so that it can change softly.
const kept = new WeakMap();
let count = 0;
/** The look of somebody now: eight numbers as in FACES.looks. who: any object that stays the same from picture to picture. */
export function feel(who, mood, time) {
  let k = kept.get(who);
  const to = FACES.looks[mood];
  if (!k || time < k.time || time > k.time + 2) kept.set(who, k = {time, now: [...to], hunts: false, seenAt: -99});
  const t = 1 - Math.exp(-(FACES.hasty[mood] ? FACES.quick : FACES.turn) * (time - k.time));
  for (let n = 0; n < 8; ++n) k.now[n] += (to[n] - k.now[n]) * t;
  k.time = time;
  return k.now;
}
/** Seconds since somebody began to hunt. */
export function since(who, hunts, time) {
  const k = kept.get(who);
  if (!k) return 99;
  if (hunts && !k.hunts) k.seenAt = time;
  k.hunts = hunts;
  return time - k.seenAt;
}
/** Everybody has a face of their own as long as they live. */
const seeds = new WeakMap();
export function seedOf(who) { if (!seeds.has(who)) seeds.set(who, who.faceSeed ?? (++count * 7919 + 13)); return seeds.get(who); }
const faces = new WeakMap();
export function faceOf(who, woman, age = -1) { let f = faces.get(who); if (!f || f.woman !== woman) faces.set(who, f = makeFace(seedOf(who), woman, age)); return f; }

/** A blink takes a fifth of a second, everybody at a time of their own. */
export function lid(seed, time) {
  const p = dice(seed, 50), every = 2.6 + 2.2 * p, at = (time / every + p * 7.3) % 1 * every;
  return 1 - Math.max(0, Math.min(1, 1 - Math.abs(at - 0.1) / 0.09));
}
const PLAIN = Array(12).fill(0), RESTS = FACES.looks[0];
const isGrey = o => !!o.hair && Math.min(...o.hair) > 0.14 && Math.max(...o.hair) - Math.min(...o.hair) < 0.08;
/** The faces the player can choose from in the wardrobe. The first is the one of the pictures: Ember without anything special. */
const owns = [new Map(), new Map()];
export function ownFace(choice, woman) {
  const kept_ = owns[woman ? 1 : 0];
  if (!kept_.has(choice)) {
    const [seed, cut, beard, mark, iris] = FACES.owns[choice in FACES.owns ? choice : 0][woman ? 1 : 0], f = makeFace(seed, woman, 0.12);
    kept_.set(choice, {...f, shape: choice ? f.shape : [...PLAIN], cut, beard, mark, iris, rests: MOOD.calm});
  }
  return kept_.get(choice);
}
/** Where hair has to be short to fit below a hat (1) or a closed helmet (2). */
export const cutBelow = (cut, woman, hat) => hat === 2 ? (woman ? 5 : 1) : hat ? (woman ? cut === 4 ? 0 : cut : cut === 0 || cut === 2 || cut === 3 ? 1 : cut) : cut;
/** What the renderer needs for the head of somebody: the row and the cut. who: the one it belongs to, mood: what is shown now. */
export function headOf(who, woman, mood, time, {talks = false, hat = 0, face = null} = {}) {
  const f = face || who.face || faceOf(who, woman, who.age ?? (isGrey(who) ? 0.8 : -1));
  return {face: f, cut: cutBelow(f.cut, woman, hat), row: row(f, feel(who, who.mood ?? mood, time), time, talks)};
}
/** One of those who sleep. type: as in ROBBERS. */
export function sleeperHead(who, woman, type, mood, time) {
  const f = faceOf(who, woman), kind = FACES.sleepers[sleeperOf(type, f.seed)], [hollow, cracks, hangs, oneEye, veins, seam] = kind, look = [...feel(who, who.mood ?? mood, time)];
  look[5] = Math.max(look[5], hangs * (0.8 + 0.2 * Math.sin(time * 1.3 + f.seed))); look[7] = Math.max(look[7], 0.8 * hangs);
  const r = row(f, look, time, false, [hollow, cracks, oneEye * (dice(f.seed, 42) < 0.5 ? -1 : 1), seam]);
  r[20] = veins; r[21] = 64 * (woman ? 1 : 0) + (f.beard === 1 ? 1 : 0);
  return {face: f, cut: dice(f.seed, 43) < 0.4 ? (woman ? 5 : 4) : f.cut, row: r};
}
export function machineHead(who, type, mood, time) {
  const seed = seedOf(who), screen = screenOf(type, seed);
  return {cut: screen, row: row({seed, shape: PLAIN, age: 0, beard: 0, mark: 0, iris: 0, woman: false}, feel(who, who.mood ?? mood, time), time, who.mood === undefined && mood === MOOD.anger && Math.sin(time * 0.9 + seed) > 0.3, [screen, 0, 0, 0])};
}
/** Seven times four numbers behind the colours of a body: the shape (3), the look (2), age and marks, and what machines and sleepers have. */
export function row(f, look = RESTS, time = 0, talks = false, more = [0, 0, 0, 0]) {
  const s = f ? f.shape : PLAIN, seed = f ? f.seed : 0, p = dice(seed, 51) * 40;
  const chat = talks ? Math.max(0, 0.10 + 0.42 * Math.sin(time * 13 + p) * Math.sin(time * 5.3 + p * 2)) : 0;
  return [...s, look[0], look[1], look[2] * lid(seed, time), look[3], look[4], Math.max(look[5], chat), look[6], Math.max(look[7], talks ? 0.5 : 0),
    f ? f.age : 0, f ? f.beard + 8 * f.mark + (f.woman ? 64 : f.cut === BALD ? 128 : 0) : 0, f ? f.iris : 3, dice(seed, 52), ...more];
}
/** Grey hair with the years. */
export const greyed = (hair, f) => { const t = Math.max(0, Math.min(1, (f.age - FACES.greys) / (1 - FACES.greys))); return hair.map((v, k) => v + ([0.42, 0.42, 0.43][k] - v) * t); };
