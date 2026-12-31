// The rule of the map that is in use: something that helps and what it costs. A port of TTRuleLogic.h; the table is in data.mjs.
import {MAP_RULES} from './data.mjs';

let now = MAP_RULES[0];
export const useRule = k => { now = MAP_RULES[k] || MAP_RULES[0]; };
export const rule = () => now;
/** A price in the shops of this map, in steps of five. */
export const cost = price => now.price === 1 ? price : Math.max(5, Math.trunc(price * now.price / 5 + 0.5) * 5);
