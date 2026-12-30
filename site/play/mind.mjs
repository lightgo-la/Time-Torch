// How clever the others are on every level, and what they do in the houses. A port of Source/TimeTorch/TTMindLogic.h; the table is in data.mjs.
import {MINDS, MIND} from './data.mjs';
import {Rng} from './rules.mjs';
import {fallShare} from './houses.mjs';

export {MIND};
/** {memory, search, foresee, cover, weave, flank, homes, floors, rage, windows}: seconds, shares and m/s. */
export const mindFor = (level, zombie) => MINDS[zombie ? 1 : 0][Math.max(0, Math.min(MINDS[0].length - 1, level))];
/** Is this one of the share? Always the same ones, spread over the crew. */
export const isOneOf = (number, share) => (number * 7 + 3) % 20 < share * 20 - 1e-9;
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
