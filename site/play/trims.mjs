// What hangs on the fronts of the houses: sills, awnings, canopies, drain pipes, fire escapes, lamps and so on.
// A port of Source/TimeTorch/TTTrimLogic.h, in cm like there.
import {BED, PLANT, SIZES, SOFA, STOREY, TABLE, WALL as THICK, doorBay, doors, glassOf, lookOf, lowFloors, partOf, shopWindows, space, toStreet} from './houses.mjs';
import {shopAt} from './street.mjs';

/** The meshes in shapes.mjs, by number. */
export const DECOS = ['sill', 'hood', 'flowers', 'awning', 'blind', 'porch', 'pipe', 'cooler', 'walllamp', 'escape', 'fin', 'belt', 'pier', 'dish', 'vent', 'spots'];
export const [SILL, HOOD, FLOWERS, AWNING, BLIND, CANOPY, PIPE, COOLER, LAMP, ESCAPE, FIN, BELT, PIER, DISH, VENT, SPOTS] = DECOS.keys();
/** Width and height of each mesh; those with a 1 are stretched to the size they need. */
export const SHAPES = [[100, 8, 1, 1], [100, 16, 1, 0], [110, 34, 0, 0], [100, 86, 1, 0], [100, 86, 1, 0], [230, 60, 0, 0], [14, 340, 0, 0], [80, 56, 0, 0], [20, 34, 0, 0], [116, 340, 0, 0], [6, 100, 0, 1], [100, 18, 1, 0], [34, 100, 1, 1], [62, 62, 0, 0], [90, 40, 0, 0], [360, 40, 0, 0]];
/** Small ones are drawn only close by. */
export const isSmall = what => [SILL, HOOD, FLOWERS, COOLER, LAMP, DISH, VENT, SPOTS].includes(what);

const WALL = 0, SHOPFRONT = 1, STONE = 2, IRON = 3, WHITE = 4, CLOTH = 5, CLOTHS = 8;
const PAINTS = [null, null, [0.60, 0.58, 0.53], [0.05, 0.055, 0.06], [0.70, 0.71, 0.70], [0.42, 0.05, 0.04], [0.04, 0.20, 0.10], [0.04, 0.08, 0.26], [0.55, 0.33, 0.05], [0.25, 0.03, 0.07], [0.03, 0.22, 0.25], [0.60, 0.20, 0.03], [0.44, 0.40, 0.33]];
/** The colour of a piece on a house whose walls have the colour of. */
export const paintOf = (k, of) => k === WALL ? of.map(v => v * 1.12 + 0.02) : k === SHOPFRONT ? of.map((v, i) => v * 0.30 + (i === 2 ? 0.075 : 0.07)) : PAINTS[k];

/** A number for a place of a house: the same in both editions. */
export function dice(pick, level, front, bay) {
  let x = Math.imul(pick, 2654435761) ^ Math.imul(level + 1, 73856093) ^ Math.imul(front + 1, 19349663) ^ Math.imul(bay + 1, 83492791);
  x = Math.imul(x ^ x >>> 15, 2246822519);
  return (x ^ x >>> 13) >>> 0;
}
const part = (n, by) => Math.floor(n / by);

/** Everything on the four fronts of a house: {what, side, sign, level, along, up, wide, high, paint}. */
export function trimsOf(h) {
  const all = [], s = Math.max(0, Math.min(3, h.style || 0)), low = lowFloors(h.floors), open = h.hospital || h.station, ways = doors(h);
  for (const side of [0, 1]) for (const sign of [-1, 1]) {
    const front = side * 2 + (sign > 0 ? 1 : 0), street = toStreet(h, side, sign), own = dice(h.pick, 40, front, 0);
    const add = (what, level, along, up, paint, wide = 0, high = 0) => { const [w, t, a, b] = SHAPES[what]; all.push({what, side, sign, level, along, up, wide: a ? wide : w, high: b ? high : t, paint}); };
    const names = !open && sign === (side ? h.signY : h.signX); // where city.mjs hangs names of shops
    const door = ways.some(d => d.side === side && (side ? d.oy : d.ox) * sign > 0) ? doorBay(h, side) : -1;
    // Iron stairs between two windows of old houses.
    const first = glassOf(h, Math.min(1, h.floors - 1), side), stairs = (s === 2 || s === 0) && h.floors >= 3 && h.floors <= 12 && !open && first.bays > 2 && own % (s === 2 ? 2 : 4) === 0 ? 1 + part(own, 8) % (first.bays - 1) : 0;
    for (let level = 0; level < h.floors; ++level) {
      const g = glassOf(h, level, side), edge = g.wide * 0.5, middle = k => (k + 0.5) * g.bay - edge;
      if (level === 0) {
        add(BELT, 0, 0, 328, WALL, g.wide + 24);
        for (let k = 0; k <= g.bays; ++k) {
          const at = Math.max(17 - edge, Math.min(edge - 17, k * g.bay - edge));
          add(PIER, 0, at, 0, SHOPFRONT, 34, 268);
          if (street && k > 0 && k < g.bays) add(LAMP, 0, at, 196, IRON);
        }
      }
      if (shopWindows(h, level)) {
        for (let k = 0; k < g.bays && !level; ++k) {
          const d = dice(h.pick, 0, front, k);
          if (k === door) { if (!h.hospital) add(CANOPY, 0, middle(k), 264, IRON); continue; }
          add(PIER, 0, middle(k), 0, SHOPFRONT, 2 * g.half, 22); // the foot of the shop window
          if (names && shopAt(h.pick, side, k) >= 0) { if (d % 2 === 0) add(SPOTS, 0, middle(k), 334, IRON); } else if (open) continue;
          else if (street || d % 4 === 0) add(part(d, 8) % 2 ? AWNING : BLIND, 0, middle(k), 262, CLOTH + part(own, 64) % CLOTHS, 2 * g.half + 12); // no bare board where a name could be
          else add(VENT, 0, middle(k), 280, IRON);
        }
      } else if (s !== 1) for (let k = 0; k < g.bays; ++k) {
        const d = dice(h.pick, level, front, k);
        add(SILL, level, middle(k), g.z0 - 8, s === 3 ? WALL : STONE, s === 3 ? g.bay : 2 * g.half + 20, s === 3 ? 12 : 8);
        if (s === 3) continue;
        if (s === 2 || h.pick % 2 === 0) add(HOOD, level, middle(k), g.z1 + 2, STONE, 2 * g.half + 24);
        if (open) continue;
        if (street && level < 8 && d % 6 === 0) add(FLOWERS, level, middle(k), g.z0, CLOTH + part(d, 16) % 5);
        else if (d % (street ? 11 : 4) === 1) add(COOLER, level, middle(k), g.z0 - 70, WHITE);
        if (level > 1 && part(d, 32) % 19 === 2 && k + 1 !== stairs) add(DISH, level, middle(k) + g.half + 38, 150, WHITE);
      }
      if (stairs && level > 0) add(ESCAPE, level, stairs * g.bay - edge, 0, IRON);
      if (s !== 1 && h.floors <= 18 && (!street || part(own, 512) % 2)) add(PIPE, level, (part(own, 1024) % 2 ? 1 : -1) * (edge - 20), 0, s === 3 ? WHITE : IRON);
      // Long bars of steel between the windows of glass houses, in one piece as far as the front goes.
      if (s === 1 && (level === 1 || (level === low && low < h.floors))) {
        const end = level < low ? low : h.floors, from = shopWindows(h, level) ? level + 1 : level, upper = glassOf(h, from, side);
        for (let k = 0; k <= upper.bays && from < end; ++k) add(FIN, from, Math.max(3 - edge, Math.min(edge - 3, k * upper.bay - edge)), 0, IRON, 0, (end - from) * STOREY);
      }
    }
  }
  return all;
}

/** Does it fall when a piece of the wall is gone? a0 to a1 along, z0 to z1 up from the floor. Steel that goes past stays. */
export function falls(o, level, a0, a1, z0, z1) {
  if (o.level !== level || o.what === FIN || o.what === BELT || o.what === PIPE || o.what === ESCAPE) return false;
  const up = o.up + o.high * 0.5;
  return o.along > a0 - 12 && o.along < a1 + 12 && up > z0 - 6 && up < z1 + 6;
}

// ---- in the rooms -------------------------------------------------------------------------------

/** What makes a room look lived in: rugs below what stands in the middle, pictures and clocks between the windows. */
export const DECORS = ['rug', 'picture', 'print', 'clock'];
const RUG = 0, PICTURE = 1, PRINT = 2, CLOCK = 3, RUG_WIDE = 100, RUG_DEEP = 60;
/** On a floor with this furniture: {what, x, y, turn, up, wide, deep, side, sign, along}. */
export function accentsOf(whole, level, inside) {
  const all = [], h = partOf(whole, level), look = lookOf(whole, level), s = Math.max(0, Math.min(3, whole.style || 0));
  inside.forEach((p, k) => {
    if (look > 2 || (p.what !== SOFA && p.what !== TABLE) || dice(whole.pick, 60 + level, 0, k) % 5 > 2) return;
    if (Math.min(h.sx * 0.5 - Math.abs(p.x - h.x), h.sy * 0.5 - Math.abs(p.y - h.y)) < 260) return; // at a wall
    all.push({what: RUG, x: p.x, y: p.y, turn: p.turn, up: 0, wide: (SIZES[p.what][0] * 0.5 + 50) / RUG_WIDE, deep: (SIZES[p.what][1] * 0.5 + 50) / RUG_DEEP, side: -1, sign: 0, along: 0});
  });
  if (s % 2 || shopWindows(whole, level)) return all; // no wall between the windows
  let clock = false;
  for (const side of [0, 1]) for (const sign of [-1, 1]) {
    const g = glassOf(whole, level, side);
    for (let k = 1; k < g.bays; ++k) {
      const d = dice(whole.pick, 60 + level, 1 + side * 2 + (sign > 0 ? 1 : 0), k);
      if (d % 5 > 2) continue;
      const what = d % 5 === 0 && !clock ? CLOCK : part(d, 8) % 2 ? PICTURE : PRINT, along = k * g.bay - g.wide * 0.5, inner = sign * ((side ? h.sy : h.sx) * 0.5 - THICK);
      const x = h.x + (side ? along : inner), y = h.y + (side ? inner : along), fx = side ? x : x - sign * 30, fy = side ? y - sign * 30 : y;
      if (inside.some(p => { const b = space(p); return b.z1 >= 120 && fx >= b.x0 - 45 && fx <= b.x1 + 45 && fy >= b.y0 - 45 && fy <= b.y1 + 45; })) continue; // something high stands before it
      clock ||= what === CLOCK;
      all.push({what, x, y, turn: side ? (sign > 0 ? 3 : 1) : sign > 0 ? 2 : 0, up: 168, wide: 1, deep: 1, side, sign, along});
    }
  }
  return all;
}

/** The soft shadow below a piece of furniture: how dark, and how round its corners are (cm). */
export const shadeOf = what => what === TABLE || what === BED ? 0.6 : 0.85;
export const roundOf = what => what === TABLE ? 38 : what === PLANT ? 24 : 4;
