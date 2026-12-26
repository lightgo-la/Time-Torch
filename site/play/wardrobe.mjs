// What the player wears and what has to be earned first: the rules of TTWardrobeLogic.h for the browser.
import {CUTS, ITEMS, LEVELS, WARDROBE} from './data.mjs';

export const FACE = 0, HAIR = 1, SKIN = 2, OUTFIT = 3, TOP = 4, TROUSERS = 5, CAP = 6, GUNS = 7, GLASSES = 8, NECK = 9, BACK = 10, VEST = 11, GLOVES = 12, SHOES = 13;
const NOTHING = 0, VAULTS = 1, RANK = 2, PLACE = 3, FOUND = 4;
/** The wardrobe has two pages: the body and its clothes, and things to put on. */
export const isThing = s => s === CAP || s > GUNS;
/** The rows of the character window, from head to foot. */
export const THINGS = [CAP, GLASSES, NECK, BACK, VEST, GLOVES, SHOES];
/** Its tiles: everything that lies around, sorted by the place on the body. */
export const tiles = () => THINGS.flatMap(slot => WARDROBE[slot].choices.flatMap((c, choice) => c.need[0] === FOUND ? [{slot, choice, id: c.need[1]}] : []));
/** Choosing a thing puts it on, choosing it again takes it off. */
export const toggled = (at, choice) => at === choice ? 0 : choice;
/** This edition has one face for each body. Without weapons there is nothing to paint. */
export const slots = explorer => WARDROBE.map((_, s) => s).filter(s => s !== FACE && !(explorer && s === GUNS));

/** progress: {vaults, ranks: {level: best rank}, place: best place in a battle royale, 0 = none yet, found: numbers of the items the player owns} */
export function isOpen(choice, progress) {
  const [what, a, least] = choice.need;
  if (what === VAULTS) return progress.vaults >= a;
  if (what === FOUND) return (progress.found || []).includes(a);
  if (what === PLACE) return progress.place > 0 && progress.place <= a;
  if (what === RANK) return LEVELS.some((_, k) => k >= a && progress.ranks[k] >= least);
  return what === NOTHING;
}
export function nextChoice(slot, at, by, explorer) {
  const all = WARDROBE[slot].choices, n = all.length, step = by < 0 ? n - 1 : 1;
  for (let k = (at + step) % n; k !== at; k = (k + step) % n) if (!explorer || all[k].need[0] !== PLACE) return k;
  return at;
}
/** Names of what became open between two moments. */
/** What a result opens. progress() tells what the player has reached, change() notes the result. */
export const opened = (progress, change) => { const before = progress(); change(); return earned(before, progress()); };
export const earned = (before, after) => WARDROBE.flatMap((w, s) => w.choices.filter(c => !isOpen(c, before) && isOpen(c, after)).map(c => c.name + (s === GUNS ? ' WEAPONS' : '')));
/** A choice for each slot; what is unknown or not earned becomes the first one. */
export const checkLook = (look, progress) => WARDROBE.map((w, s) => { const c = Array.isArray(look) && Number.isInteger(look[s]) ? w.choices[look[s]] : null; return c && isOpen(c, progress) ? look[s] : 0; });

/** Which slot the key for taking off empties: what was put on last, else from the outside to the inside. -1 = nothing to take off. */
export const slotToEmpty = (look, last) => [last, BACK, VEST, NECK, GLASSES, CAP, GLOVES, SHOES].find(s => s >= 0 && WARDROBE[s].choices[look[s]].need[0] === FOUND) ?? -1;
export const checkFound = found => Array.isArray(found) ? [...new Set(found)].filter(k => Number.isInteger(k) && k >= 0 && k < ITEMS.count) : [];

// The first choice of a colour is Ember as this edition always showed her.
const EMBER = {[HAIR]: [0.21, 0.045, 0.018], [SKIN]: [0.55, 0.31, 0.21], [TOP]: [0.60, 0.145, 0.022], [TROUSERS]: [0.065, 0.12, 0.29]};
/** A colour in one number for BODY_FS, 0 = none. */
const packed = c => c ? 1 + c.reduce((n, v) => n * 256 + Math.round(Math.sqrt(v) * 255), 0) : 0;
/** The colours and cuts for figures.mjs. */
export function dress(look) {
  const of = s => WARDROBE[s].choices[look[s]], color = s => look[s] === 0 && EMBER[s] || of(s).color, [suit, open, short, piping] = CUTS[look[OUTFIT]];
  return {hair: color(HAIR), skin: color(SKIN), shirt: color(TOP), pants: color(TROUSERS), wears: 4 + (open ? 1 : 0) + (short ? 8 : 0) + (suit ? 16 : 0), piping, trim: of(OUTFIT).color, glow: of(OUTFIT).glow,
    cap: look[CAP] && !of(CAP).shape ? of(CAP).color : null,
    worn: [CAP, GLASSES, NECK, BACK, VEST].filter(s => of(s).shape).map(s => ({mesh: 'wear' + of(s).shape, color: of(s).color, head: s === CAP || s === GLASSES})), gloves: packed(look[GLOVES] && of(GLOVES).color), shoes: packed(look[SHOES] && of(SHOES).color), gun: look[GUNS] ? of(GUNS).color : null, gunGlow: of(GUNS).glow > 0};
}
