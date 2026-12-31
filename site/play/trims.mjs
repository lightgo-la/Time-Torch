// What hangs on the fronts of the houses: sills, awnings, canopies, drain pipes, fire escapes, lamps and so on.
// A port of Source/TimeTorch/TTTrimLogic.h, in cm like there.
import {BED, CAFE, CEILING, LOBBY, PLANT, SIZES, SOFA, STAIRS, STATION, STORE, STOREY, TABLE, WALL as THICK, doorBay, doors, glassOf, paneOf, lookOf, lowFloors, paneAt, partOf, shopWindows, space, toStreet} from './houses.mjs';
import {shopAt} from './street.mjs';

/** The meshes in shapes.mjs, by number. */
export const DECOS = ['sill', 'hood', 'flowers', 'awning', 'blind', 'porch', 'pipe', 'cooler', 'walllamp', 'escape', 'fin', 'belt', 'pier', 'dish', 'vent', 'spots', 'strut'];
export const [SILL, HOOD, FLOWERS, AWNING, BLIND, CANOPY, PIPE, COOLER, LAMP, ESCAPE, FIN, BELT, PIER, DISH, VENT, SPOTS, STRUT] = DECOS.keys();
/** Width and height of each mesh; those with a 1 are stretched to the size they need. */
export const SHAPES = [[100, 8, 1, 1], [100, 16, 1, 0], [110, 34, 0, 0], [100, 86, 1, 0], [100, 86, 1, 0], [230, 60, 0, 0], [14, 340, 0, 0], [80, 56, 0, 0], [20, 34, 0, 0], [116, 340, 0, 0], [6, 100, 0, 1], [100, 18, 1, 0], [34, 100, 1, 1], [62, 62, 0, 0], [90, 40, 0, 0], [360, 40, 0, 0], [84, 100, 0, 1]];
/** Small ones are drawn only close by. */
export const isSmall = what => [SILL, HOOD, FLOWERS, COOLER, LAMP, DISH, VENT, SPOTS].includes(what);

const WALL = 0, SHOPFRONT = 1, STONE = 2, IRON = 3, WHITE = 4, CLOTH = 5, CLOTHS = 8;
const PAINTS = [null, null, [0.60, 0.58, 0.53], [0.05, 0.055, 0.06], [0.70, 0.71, 0.70], [0.42, 0.05, 0.04], [0.04, 0.20, 0.10], [0.04, 0.08, 0.26], [0.55, 0.33, 0.05], [0.25, 0.03, 0.07], [0.03, 0.22, 0.25], [0.60, 0.20, 0.03], [0.44, 0.40, 0.33]];
/** The colour of a piece on a house whose walls have the colour of. */
export const paintOf = (k, of) => k === WALL ? of.map(v => v * 1.12 + 0.02) : k === SHOPFRONT ? of.map((v, i) => v * 0.30 + (i === 2 ? 0.075 : 0.07)) : PAINTS[k];

/** The metal a house in space is made of: plates of white, a frame for much glass, white with foil, or what was printed from the dust of the place. */
export const hullOf = (h, mars) => [[0.66, 0.67, 0.68], [0.34, 0.36, 0.39], [0.58, 0.59, 0.60], mars ? [0.50, 0.27, 0.165] : [0.38, 0.38, 0.39]][Math.max(0, Math.min(3, h.style || 0))].map(v => v * (mars ? 1 : 0.76) * (0.92 + 0.04 * (h.pick % 5)));

/** A number for a place of a house: the same in both editions. */
export function dice(pick, level, front, bay) {
  let x = Math.imul(pick, 2654435761) ^ Math.imul(level + 1, 73856093) ^ Math.imul(front + 1, 19349663) ^ Math.imul(bay + 1, 83492791);
  x = Math.imul(x ^ x >>> 15, 2246822519);
  return (x ^ x >>> 13) >>> 0;
}
const part = (n, by) => Math.floor(n / by);

/** Long steel that goes past a hole stays when the wall behind it is gone. */
const stays = what => [FIN, BELT, PIPE, ESCAPE, STRUT].includes(what);
/** The colour of the lamps and gates of a house in space, one of the paints above; HOUSE_FS counts in the same way. */
export const accentOf = h => [11, 7, 8, 10, 5][(h.pick % 97 + 1) % 5];

/**
 * A house on the Moon or on Mars: modules one on the other, with round corners, rings of steel and ribs between the windows. A gate instead of a canopy, shields against the sun
 * instead of awnings, and at the walls what makes the air.
 */
function baseTrimsOf(h) {
  const all = [], s = Math.max(0, Math.min(3, h.style || 0)), low = lowFloors(h.floors), accent = accentOf(h), open = h.hospital || h.station, ways = doors(h);
  for (const side of [0, 1]) for (const sign of [-1, 1]) {
    const front = side * 2 + (sign > 0 ? 1 : 0), street = toStreet(h, side, sign), names = !open && sign === (side ? h.signY : h.signX), own = dice(h.pick, 40, front, 0);
    const add = (what, level, along, up, paint, wide = 0, high = 0) => { const [w, t, a, b] = SHAPES[what]; all.push({what, side, sign, level, along, up, wide: a ? wide : w, high: b ? high : t, paint}); };
    const door = ways.some(d => d.side === side && (side ? d.oy : d.ox) * sign > 0) ? doorBay(h, side) : -1, first = glassOf(h, Math.min(1, h.floors - 1), side);
    const ladder = s % 2 === 0 && h.floors >= 3 && h.floors <= 12 && !open && first.bays > 2 && own % 3 === 0 ? 1 + part(own, 8) % (first.bays - 1) : 0;
    for (let level = 0; level < h.floors; ++level) {
      const g = glassOf(h, level, side), edge = g.wide * 0.5, middle = k => (k + 0.5) * g.bay - edge, pane = k => paneOf(h, g, k), end = level < low ? low : h.floors;
      // Every front has the corner on the side of +y of its meshes.
      if (level === 0 || level === low) add(STRUT, level, (side ? -sign : sign) * (edge - 30), 0, WHITE, 0, (end - level) * STOREY);
      if (level + 1 < end && level % 3 === 0) add(BELT, level, 0, 328, level ? WALL : accent, g.wide + 24);
      if (level === 0) for (let k = 0; k <= g.bays; ++k) {
        const at = Math.max(17 - edge, Math.min(edge - 17, k * g.bay - edge));
        add(PIER, 0, at, 0, WALL, 34, 268);
        if (street && k > 0 && k < g.bays) add(LAMP, 0, at, 196, accent);
      }
      if (shopWindows(h, level)) {
        for (let k = 0; k < g.bays && !level; ++k) {
          const d = dice(h.pick, 0, front, k);
          if (k === door) { if (!h.hospital) add(CANOPY, 0, middle(k), 264, accent); }
          else if (names && shopAt(h.pick, side, k) >= 0) { if (d % 2 === 0) add(SPOTS, 0, middle(k), 334, WHITE); } else if (open) continue;
          else if (street || d % 4 === 0) add(part(d, 8) % 2 ? AWNING : BLIND, 0, pane(k).mid, 262, accent, 2 * pane(k).half + 12); // no bare board where a name could be
          else add(VENT, 0, middle(k), 280, IRON);
        }
      } else if (s !== 1) for (let k = 0; k < g.bays; ++k) {
        const d = dice(h.pick, level, front, k);
        const p = pane(k);
        if (street || d % 3 === 0) add(HOOD, level, p.mid, g.z1 + 2, WALL, 2 * p.half + 24);
        if (open) continue;
        if (d % 6 === 0) add(FLOWERS, level, p.mid, g.z0 - 46, part(d, 16) % 2 ? WHITE : accent); // bottles with air
        else if (d % (street ? 9 : 4) === 1) add(COOLER, level, p.mid, g.z0 - 70, WHITE);
        if (s !== 3 && level > 1 && k + 1 < g.bays && part(d, 32) % 13 === 2 && k + 1 !== ladder) add(DISH, level, p.mid + p.half + 38, 150, WHITE);
      }
      if (ladder && level > 0) add(ESCAPE, level, ladder * g.bay - edge, 0, IRON);
      if (s % 2 === 0 && h.floors <= 18 && (!street || part(own, 512) % 2)) add(PIPE, level, (part(own, 1024) % 2 ? 1 : -1) * (edge - 52), 0, WHITE);
      // Ribs in one piece as far as the front goes.
      if (level === 1 || (level === low && low < h.floors)) {
        const from = shopWindows(h, level) ? level + 1 : level, upper = glassOf(h, from, side);
        for (let k = 1; k < upper.bays && from < end; ++k) if (k !== ladder) add(FIN, from, k * upper.bay - edge, 0, s === 1 ? WHITE : WALL, 0, (end - from) * STOREY);
      }
    }
  }
  return all;
}

/** Everything on the four fronts of a house: {what, side, sign, level, along, up, wide, high, paint}. */
export function trimsOf(h) {
  if (h.base) return baseTrimsOf(h);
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
  if (o.level !== level || stays(o.what)) return false;
  const up = o.up + o.high * 0.5;
  return o.along > a0 - 12 && o.along < a1 + 12 && up > z0 - 6 && up < z1 + 6;
}

// ---- in the rooms -------------------------------------------------------------------------------

/** What makes a room look lived in: rugs below what stands in the middle, pictures and clocks between the windows. */
export const DECORS = ['rug', 'picture', 'print', 'clock', 'radiator', 'curtain', 'blind', 'exit', 'switch', 'socket', 'extinguisher', 'vent', 'detector', 'mat', 'notice', 'pendant'];
const [RUG, PICTURE, PRINT, CLOCK, RADIATOR, CURTAIN, SHADE, EXIT, SWITCH, SOCKET, EXTINGUISHER, GRILLE, DETECTOR, MAT, NOTICE, PENDANT] = DECORS.keys(), RUG_WIDE = 100, RUG_DEEP = 60;
/** On a floor with this furniture: {what, x, y, turn, up, wide, deep, high, side, sign, along}. */
export function accentsOf(whole, level, inside) {
  const all = [], h = partOf(whole, level), look = lookOf(whole, level), s = Math.max(0, Math.min(3, whole.style || 0));
  inside.forEach((p, k) => {
    if (look > 2 || (p.what !== SOFA && p.what !== TABLE) || dice(whole.pick, 60 + level, 0, k) % 5 > 2) return;
    if (Math.min(h.sx * 0.5 - Math.abs(p.x - h.x), h.sy * 0.5 - Math.abs(p.y - h.y)) < 260) return; // at a wall
    all.push({what: RUG, x: p.x, y: p.y, turn: p.turn, up: 0, wide: (SIZES[p.what][0] * 0.5 + 50) / RUG_WIDE, deep: (SIZES[p.what][1] * 0.5 + 50) / RUG_DEEP, high: 1, side: -1, sign: 0, along: 0});
  });
  const boxes = inside.map(space);
  /** A part of a wall, as wide as half to both sides and out deep, without furniture that is higher than low. */
  const free = (side, sign, along, half, low, out) => {
    const inner = sign * ((side ? h.sy : h.sx) * 0.5 - THICK - out * 0.5), x = h.x + (side ? along : inner), y = h.y + (side ? inner : along), hx = side ? half : out * 0.5, hy = side ? out * 0.5 : half;
    return !boxes.some(b => b.z1 > low && x + hx > b.x0 && x - hx < b.x1 && y + hy > b.y0 && y - hy < b.y1);
  };
  const hang = (what, side, sign, along, up, wide = 1, high = 1) => {
    const inner = sign * ((side ? h.sy : h.sx) * 0.5 - THICK);
    all.push({what, x: h.x + (side ? along : inner), y: h.y + (side ? inner : along), turn: side ? (sign > 0 ? 3 : 1) : sign > 0 ? 2 : 0, up, wide, deep: 1, high, side, sign, along});
  };
  /** At the ceiling, but not in the opening of the stairs. */
  const above = (what, x, y, room) => {
    if (inside.some((p, k) => p.what === STAIRS && x > boxes[k].x0 - room && x < boxes[k].x1 + room && y > boxes[k].y0 - room && y < boxes[k].y1 + room)) return;
    all.push({what, x, y, turn: 0, up: CEILING, wide: 1, deep: 1, high: 1, side: -1, sign: 0, along: 0});
  };
  for (const q of [-0.25, 0.25]) { above(GRILLE, h.x, h.y + q * h.sy, 45); above(DETECTOR, h.x + q * h.sx, h.y, 25); }
  // A lamp over every table where people sit together, but not where the light of the room hangs.
  if (look === CAFE || look === LOBBY) for (const p of inside) if (p.what === TABLE && Math.max(Math.abs(Math.abs(p.x - h.x) - h.sx * 0.25), Math.abs(Math.abs(p.y - h.y) - h.sy * 0.25)) > 120) above(PENDANT, p.x, p.y, 40);
  // At the doors to the street: the way out, a switch for the light, something against fire, and a mat.
  if (!level) for (const d of doors(whole)) {
    const sign = (d.side ? d.oy : d.ox) > 0 ? 1 : -1;
    hang(EXIT, d.side, sign, d.along, 278);
    const g = glassOf(whole, 0, d.side), most = g.wide * 0.5 - THICK - 14; // on the piers next to it
    for (const q of [-1, 1]) {
      const along = d.along + q * g.bay * 0.5;
      if (Math.abs(along) < most && free(d.side, sign, along, 12, 60, 30)) hang(q > 0 ? SWITCH : EXTINGUISHER, d.side, sign, along, q > 0 ? 115 : 104);
    }
    all.push({what: MAT, x: d.x - d.ox * (THICK + 62), y: d.y - d.oy * (THICK + 62), turn: d.side, up: 0, wide: 1, deep: 1, high: 1, side: -1, sign: 0, along: 0});
  }
  if (shopWindows(whole, level)) return all;
  // At the windows: curtains, or blinds that are not let down further than over the head, and a heater below them.
  const cloth = s % 2 === 0 && look !== STORE && look !== STATION && dice(whole.pick, 90 + level, 0, 0) % 4 !== 0;
  for (const side of [0, 1]) for (const sign of [-1, 1]) {
    const front = glassOf(whole, level, side);
    for (let k = 0; k < front.bays; ++k) {
      const d = dice(whole.pick, 90 + level, 1 + side * 2 + (sign > 0 ? 1 : 0), k), g = paneOf(whole, front, k), along = g.mid;
      if (Math.abs(along) + g.half > g.wide * 0.5 - THICK + 8) continue; // behind the next wall
      if (cloth) hang(CURTAIN, side, sign, along, g.z1 - 96, g.half / 100);
      else if (d % 4) hang(SHADE, side, sign, along, Math.min(g.z1, CEILING) - 1, g.half / 100, (g.z1 - g.z0) * (0.12 + 0.06 * (part(d, 4) % 4)) / 100);
      if (g.z0 > 70 && part(d, 16) % 3 && free(side, sign, along, 50, 0, 18)) hang(RADIATOR, side, sign, along, 40);
    }
  }
  if (s === 1) return all; // no wall between the windows
  let clock = false, red = 0;
  for (const side of [0, 1]) for (const sign of [-1, 1]) {
    const g = glassOf(whole, level, side);
    for (let k = 1; k < g.bays; ++k) {
      const d = dice(whole.pick, 60 + level, 1 + side * 2 + (sign > 0 ? 1 : 0), k), along = k * g.bay - g.wide * 0.5;
      if (d % 5 === 4 || s === 3) { if (d % 5 > 2 && free(side, sign, along, 12, 10, 20)) hang(SOCKET, side, sign, along, 32); continue; }
      if (d % 5 === 3) { if (red < 2 && free(side, sign, along, 16, 40, 30)) { ++red; hang(EXTINGUISHER, side, sign, along, 104); } continue; }
      if (!free(side, sign, along, 45, 119, 75)) continue; // something high stands before it
      const what = d % 5 === 0 && !clock ? CLOCK : look > 2 && part(d, 16) % 3 ? NOTICE : part(d, 8) % 2 ? PICTURE : PRINT;
      clock ||= what === CLOCK;
      hang(what, side, sign, along, 168);
    }
  }
  return all;
}

/** The soft shadow below a piece of furniture: how dark, and how round its corners are (cm). */
export const shadeOf = what => what === TABLE || what === BED ? 0.6 : 0.85;
export const roundOf = what => what === TABLE ? 38 : what === PLANT ? 24 : 4;
