// What the game counts and the achievements that follow from it. A port of TTFeatLogic.h; the words and numbers are in data.mjs.
import {FEATS} from './data.mjs';

/** Some counts are bits: each thing counts once. */
const isBits = what => FEATS.bits.includes(what);
const HITS = FEATS.counts.indexOf('hits'), SHOTS = FEATS.counts.indexOf('shots'), SECONDS = FEATS.counts.indexOf('seconds');
const MOST = 1e9;

/** What a count is worth. */
export const worth = (what, saved) => {
  if (!isBits(what)) return Math.max(0, saved);
  let n = 0;
  for (let bits = saved; bits; bits &= bits - 1) ++n;
  return n;
};
export const has = (feat, tally) => worth(feat.what, tally[feat.what]) >= feat.need;
export const accuracy = (shots, hits) => shots <= 0 ? 0 : Math.min(100, Math.floor((100 * Math.max(0, hits) + Math.floor(shots / 2)) / shots));
export const timeText = seconds => { const m = Math.floor(Math.max(0, seconds) / 60); return m < 60 ? `${m} min` : `${Math.floor(m / 60)} h ${m % 60} min`; };
/** What stands at the right of a line of the records. */
export const value = (what, tally) => what === HITS ? (tally[SHOTS] <= 0 ? '-' : `${accuracy(tally[SHOTS], tally[HITS])} %`) : what === SECONDS ? timeText(tally[what]) : String(worth(what, tally[what]));
/** How far an achievement is. */
export const progress = (feat, tally) => has(feat, tally) ? 'DONE' : feat.what === SECONDS ? `${Math.floor(Math.max(0, tally[feat.what]) / 3600)} / ${feat.need / 3600} h` : `${worth(feat.what, tally[feat.what])} / ${feat.need}`;
/** Without weapons only some of them can be reached. */
export const offered = explorer => FEATS.feats.filter(f => !explorer || !f.weapons);
export const lines = explorer => FEATS.lines.filter(l => !explorer || !l.weapons);

/** A damaged entry counts as nothing. */
export const checked = list => FEATS.counts.map((name, k) => Math.min(MOST, Math.max(0, Math.trunc(Number(Array.isArray(list) ? list[k] : 0) || 0))));
/** Results from before anything was counted. ranks: the best on each level, place: the best in a battle royale. */
export function before({cleared = 0, ranks = {}, place = 0}, masters = 20) {
  const list = checked([]), put = (name, n) => { list[FEATS.counts.indexOf(name)] = n; };
  put('vaults', cleared);
  put('masters', Object.entries(ranks).filter(([level, rank]) => Number(level) >= masters && rank > 0).length);
  put('crowns', place === 1 ? 1 : 0);
  return checked(list);
}

export class Records {
  /** The list is changed in place: whoever keeps it can save it at any time. */
  constructor(tally = checked([])) { this.tally = tally; }
  of(name) { return this.tally[FEATS.counts.indexOf(name)]; }
  /** Returns the achievements that are complete with it, as places in FEATS.feats. */
  add(name, by = 1) {
    const what = FEATS.counts.indexOf(name), was = [...this.tally];
    if (what < 0) throw new Error(`Nobody counts ${name}`);
    if (!(by > 0)) return [];
    this.tally[what] = isBits(what) ? was[what] | by : Math.min(MOST, was[what] + by);
    return FEATS.feats.flatMap((f, k) => f.what === what && !has(f, was) && has(f, this.tally) ? [k] : []);
  }
}
