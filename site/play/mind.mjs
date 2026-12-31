// How clever the others are on every level, how they see, aim and strike (like people), and what they do in the houses. A port of Source/TimeTorch/TTMindLogic.h; the table is in data.mjs.
import {HAND, HANDS, MINDS, MIND} from './data.mjs';
import {Rng} from './rules.mjs';
import {fallShare} from './houses.mjs';

export {HAND, MIND};
/** {memory, search, foresee, cover, weave, flank, homes, floors, rage, windows, trace, astray, reach, storm, many, pin}: seconds, shares and m/s. */
export const mindFor = (level, zombie) => MINDS[zombie ? 1 : 0][Math.max(0, Math.min(MINDS[0].length - 1, level))];
/** What somebody can do with eyes and hands on a level: {again, turn, first, settle, delay, lead, read, kick, burst, guess, raise, early, swerve}; seconds, degrees, metres and shares (TTMindLogic.h). */
export const handFor = (level, zombie) => HANDS[zombie ? 1 : 0][Math.max(0, Math.min(HANDS[0].length - 1, level))];
/** How far off a shot is, in degrees to the side. seen: seconds since they have had somebody in sight; shot: which one of the burst; speed: their own. */
export const wanderFor = (h, accuracy, seen, shot, speed) => HAND.calm / Math.max(0.1, accuracy) * (1 + h.first * Math.exp(-Math.max(0, seen) / h.settle) + h.kick * shot + speed / HAND.runs);
/** What they make of a movement after some more seconds. */
export function readOn(h, [x, y], [vx, vy], seconds) { const k = 1 - Math.exp(-seconds / h.read); return [x + (vx * h.lead - x) * k, y + (vy * h.lead - y) * k]; }
/** So far beside somebody they aim. */
export const beside = (h, [x, y], [vx, vy]) => [(x - vx) * h.delay, (y - vy) * h.delay];
/** Rounds in one go; at somebody far away single ones. */
export const burstFor = (h, w, share) => !w.automatic ? 1 : share > 0.6 ? Math.max(1, Math.trunc(h.burst / 2)) : h.burst;
/** Seconds until the next round. The pause makes up for the quick rounds: as many in a minute as single shots. */
export function nextRound(w, cadence, burst, left, dice) { const quick = 1.15 * w.interval; return left > 0 ? quick : Math.max(quick, burst * w.interval * cadence * HAND.pace * dice - (burst - 1) * quick); }
/** A normally distributed number. */
export const normal = () => Math.sqrt(-2 * Math.log(1 - Math.random())) * Math.cos(2 * Math.PI * Math.random());
/** Is this one of the share? Always the same ones, spread over the crew. */
export const isOneOf = (number, share) => (number * 7 + 3) % 20 < share * 20 - 1e-9;
/** Who goes into a house after somebody who shoots out of it. */
export const goesIn = (mind, number, blade) => blade || isOneOf(number + 11, mind.storm);
/** On which floor they look for them: on the right one, or on the one next to it. highest: the roof counts. dice, way: 0 to 1. */
/** Nobody on the floor where they thought somebody was: the next one beside it, the one above first. done: how many they have seen already. -1 = no more. */
export function nextFloor(mind, guess, highest, done) {
  const beside = [guess < highest ? guess + 1 : -1, guess > 0 ? guess - 1 : -1].filter(k => k >= 0);
  return done >= (mind.search >= 3 ? 2 : 1) ? -1 : beside[done] ?? -1;
}
export const floorFor = (mind, level, highest, dice, way) => dice >= mind.astray || highest < 1 ? level : level <= 0 ? 1 : level >= highest ? highest - 1 : level + (way < 0.5 ? -1 : 1);
export const afterFall = (health, most, drop) => Math.max(Math.min(health, 0.08 * most), health - MIND.fall * fallShare(drop) * most);
/** What one of them does in a house: from floor to floor, three places on each: [{level, at, window}]. from: the floor where it begins; highest: the last one that is there (the roof counts). */
export function roundsIn(home, seed, from, floors, highest) {
  const r = new Rng((Math.imul(seed, 2654435761) + 11) >>> 0), top = Math.max(0, Math.min(home.floors, highest)), all = [];
  let level = Math.max(0, Math.min(top, from));
  const way = level === 0 ? 1 : level === top ? -1 : r.range(2) ? 1 : -1;
  for (let k = 0; k < floors && level >= 0 && level <= top; ++k, level += way) {
    const here = home.on(level).lie.map(at => ({level, at, window: null}));
    if (level < home.floors) {
      const windows = home.windowsOn(level);
      for (let n = 0; n < 2 && windows.length; ++n) {
        const w = windows[r.range(windows.length)];
        if (w.goes && !here.some(s => s.window === w)) here.push({level, at: w.in, window: w});
      }
    }
    for (let n = here.length - 1; n > 0; --n) { const q = r.range(n + 1); [here[n], here[q]] = [here[q], here[n]]; }
    all.push(...here.slice(0, 3));
  }
  return all;
}
