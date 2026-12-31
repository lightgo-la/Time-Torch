// Which key of the keyboard does what, and how the player changes it. A port of TTKeyLogic.h; the names are in data.mjs.
// A list has the name of a key for every action. A pressed key is translated once, where it comes in: into the key that belongs to
// the same action from the start.
import {KEYS} from './data.mjs';

export const ACTIONS = KEYS.actions;
const FIRST = ACTIONS.map(a => a.key), CODES = new Map(KEYS.keys), NAMES = new Map(KEYS.keys.map(([name, code]) => [code, name]));

export const first = () => [...FIRST];
/** Unknown names get their first key; when two actions share one, everything is as in the beginning. */
export function checked(list) {
  const out = FIRST.map((key, k) => Array.isArray(list) && CODES.has(list[k]) ? list[k] : key);
  return new Set(out).size === out.length ? out : first();
}
/** The action gets the key. Whoever had it takes the old one, so that everything can still be reached. */
export const assign = (list, action, name) => CODES.has(name) ? list.map((key, k) => k === action ? name : key === name ? list[action] : key) : list;
/** The name of a pressed key, or undefined when it cannot be chosen. */
export const nameOf = code => NAMES.get(code);
/** What a pressed key means: the code of the first key of its action, '' = nothing any more, itself when no action has to do with it. */
export function means(list, code) {
  const name = NAMES.get(code), k = list.indexOf(name);
  return name === undefined ? code : k >= 0 ? CODES.get(FIRST[k]) : FIRST.includes(name) ? '' : code;
}
/** The key of an action, by its name in data.mjs. */
export const keyOf = (list, id) => list[ACTIONS.findIndex(a => a.id === id)];
/** The [keys] in a text as they are now. */
export const written = (text, list) => text.replace(/\[([^\]]*)\]/g, (all, name) => { const k = FIRST.indexOf(name); return k < 0 ? all : `[${list[k]}]`; });
