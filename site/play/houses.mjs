// The houses from the ground floor to the top: doors, stairs, furniture, things to find and the way in, up, down and out.
// A port of Source/TimeTorch/TTHouseLogic.h, in cm like there; city.mjs and game.mjs turn the numbers into metres.
import {COFFEE, MEAL, OIL, PILLS, VITAMINS} from './bag.mjs';
import {rule} from './laws.mjs';
import {Rng} from './rules.mjs';
import {boardAt, boardSide, shopIndex} from './street.mjs';

export const WALL = 30, DOOR = 170, DOOR_HIGH = 245, STOREY = 340, CEILING = 316, BODY = 42;
export const KINDS = ['shop', 'cafe', 'lobby', 'store', 'hospital', 'station'];
/** Those from unit on stand on the roofs. */
export const THINGS = ['shelf', 'island', 'counter', 'table', 'sofa', 'crates', 'plant', 'bed', 'locker', 'stairs', 'unit', 'tank', 'solar', 'seat', 'garden', 'duct', 'skylight', 'mast'];
/** Along the wall, deep, high. */
export const SIZES = [[200, 45, 205], [200, 90, 145], [220, 70, 106], [190, 80, 76], [190, 85, 80], [150, 95, 150], [60, 60, 150], [205, 95, 78], [200, 50, 195], [160, 560, 340],
  [120, 200, 128], [260, 260, 470], [210, 150, 96], [180, 62, 88], [210, 90, 96], [230, 70, 74], [240, 150, 62], [110, 110, 420]];
export const SHOP = 0, CAFE = 1, LOBBY = 2, STORE = 3, HOSPITAL = 4, STATION = 5;
const BY_SHOP = [SHOP, CAFE, SHOP, CAFE, SHOP, STORE, CAFE, SHOP, CAFE, SHOP, CAFE, SHOP, CAFE, LOBBY, LOBBY, SHOP, STORE, SHOP];

/** Towers step back once: so many of their floors have the full size. An even number, so that the last flight below the step is one of the inner lane. */
export const NARROW = 0.72;
export const lowFloors = floors => floors > 18 ? 2 * Math.floor(floors * 0.31 + 0.5) : floors;
/** The house with the size it has on a floor. */
export const partOf = (h, level) => lowFloors(h.floors) < h.floors && level >= lowFloors(h.floors) ? {...h, sx: h.sx * NARROW, sy: h.sy * NARROW} : h;

export const baysOf = wide => Math.max(1, Math.floor(wide / 480 + 0.5));
/** A house: {x, y, sx, sy, signX, signY, pick, floors, hospital, station, style, base}; style: the front, 0 plaster, 1 glass, 2 brick, 3 concrete; base: a module on the Moon or on Mars, with round corners at the windows. */
export function doorBay(h, side) {
  const bays = baysOf(side ? h.sx : h.sy);
  if (h.hospital || h.station) return Math.floor(bays / 2);
  return Math.floor(h.pick / (side ? 41 : 37)) % 2 ? bays - 1 : 0;
}
export const doorShop = (h, side) => shopIndex(h.pick, side, doorBay(h, side));

/** The openings to the street: {side, along, x, y, ox, oy, outside, inside}. */
export function doors(h) {
  const all = [];
  for (const side of [0, 1]) {
    const sign = side ? h.signY : h.signX;
    if (!sign) continue;
    const wide = side ? h.sx : h.sy, bay = wide / baysOf(wide), along = (doorBay(h, side) + 0.5) * bay - wide * 0.5;
    const ox = side ? 0 : sign, oy = side ? sign : 0, x = h.x + (side ? along : sign * h.sx * 0.5), y = h.y + (side ? sign * h.sy * 0.5 : along);
    all.push({side, along, x, y, ox, oy, outside: [x + ox * 110, y + oy * 110], inside: [x - ox * (WALL + 80), y - oy * (WALL + 80)]});
  }
  return all;
}
export const kindOf = h => h.hospital ? HOSPITAL : h.station ? STATION : h.floors > 16 ? LOBBY : BY_SHOP[doorShop(h, 0)];

/** The four walls between two depths below the outer face, with holes for the doors: {x0, x1, y0, y1, z0, z1, side, sign}. Upstairs there are none. */
export function walls(h, from, to, high, open = doors(h)) {
  const all = [], hx = h.sx * 0.5, hy = h.sy * 0.5;
  for (const side of [0, 1]) for (const sign of [-1, 1]) {
    const half = side ? hx - to : hy - from, near = (side ? hy : hx) - from, far = (side ? hy : hx) - to;
    const add = (a0, a1, z0, z1) => {
      if (a1 - a0 < 1e-6 || z1 - z0 < 1e-6) return;
      const n0 = Math.min(sign * near, sign * far), n1 = Math.max(sign * near, sign * far);
      all.push(side ? {x0: h.x + a0, x1: h.x + a1, y0: h.y + n0, y1: h.y + n1, z0, z1, side, sign} : {x0: h.x + n0, x1: h.x + n1, y0: h.y + a0, y1: h.y + a1, z0, z1, side, sign});
    };
    const hole = open.find(d => d.side === side && (side ? d.oy : d.ox) === sign);
    if (!hole) { add(-half, half, 0, high); continue; }
    add(-half, hole.along - DOOR * 0.5, 0, high);
    add(hole.along + DOOR * 0.5, half, 0, high);
    add(hole.along - DOOR * 0.5, hole.along + DOOR * 0.5, DOOR_HIGH, high);
  }
  return all;
}

export const SHELF = 0, ISLAND = 1, COUNTER = 2, TABLE = 3, SOFA = 4, CRATES = 5, PLANT = 6, BED = 7, LOCKER = 8;
export const STAIRS = 9;
const UNIT = 10, TANK = 11, SOLAR = 12, SEAT = 13, GARDEN = 14, DUCT = 15, SKYLIGHT = 16, MAST = 17;
/** What stands on the roofs: machinery, solar cells, gardens, terraces with seats, water, and a place to land. By the front and the kind of the house. */
export const LANDING = 5;
export function roofOf(h) {
  if (h.hospital || (h.floors > 24 && h.pick % 3)) return LANDING;
  const dice = Math.floor(h.pick / 97) % 10;
  return h.style === 2 ? (dice < 4 ? 4 : dice < 7 ? 2 : 3) : h.style === 1 ? (dice < 5 ? 1 : dice < 8 ? 0 : 3) : dice < 3 ? 0 : dice < 5 ? 1 : dice < 8 ? 2 : 3;
}
const ON_ROOF = [[[UNIT, DUCT, MAST], UNIT, 2], [[UNIT, DUCT, DUCT], SOLAR, 3], [[GARDEN, SEAT, GARDEN], GARDEN, 2], [[GARDEN, SOFA, PLANT], TABLE, 2], [[TANK, UNIT, DUCT], SKYLIGHT, 1], [[DUCT, MAST, UNIT], UNIT, 0]];
const STYLES = [[[SHELF, SHELF, SHELF], ISLAND, 2], [[SOFA, SHELF, PLANT], TABLE, 3], [[SOFA, PLANT, SOFA], SOFA, 1], [[CRATES, SHELF, CRATES], CRATES, 2], [[BED, LOCKER, BED], SOFA, 2], [[LOCKER, LOCKER, SOFA], TABLE, 2]];
/** Upstairs: a stock room, more seats, offices, a larger stock room, the ward, the offices of the police. */
const STYLES_UP = [[[SHELF, CRATES, SHELF], CRATES, 2], [[SOFA, PLANT, SOFA], TABLE, 3], [[LOCKER, SHELF, PLANT], TABLE, 3], [[CRATES, CRATES, SHELF], ISLAND, 2], [[BED, LOCKER, BED], BED, 2], [[LOCKER, SHELF, SOFA], TABLE, 2]];
/** The floors above those two: offices, homes and store rooms in turns, whatever is sold below. */
export const UPPER_FLOORS = 8;
export const upperFloor = (h, level) => (Math.floor((h.pick >>> 0) / 13) % 64 + level * 5) % UPPER_FLOORS;
const LOOKS = [LOBBY, SHOP, STATION, CAFE, LOBBY, SHOP, STATION, STORE];
/** How walls and floors look there: as in a house of this kind. */
export function lookOf(h, level) { const k = kindOf(h); return level < 2 || k === HOSPITAL || k === STATION ? k : LOOKS[upperFloor(h, level)]; }
const UPPER = [[[LOCKER, SHELF, PLANT], TABLE, 3], [[SOFA, SHELF, PLANT], TABLE, 2], [[LOCKER, PLANT, SOFA], TABLE, 3], [[BED, SHELF, SOFA], SOFA, 1],
  [[PLANT, SOFA, LOCKER], TABLE, 2], [[BED, LOCKER, PLANT], BED, 2], [[SHELF, LOCKER, SHELF], ISLAND, 2], [[CRATES, SHELF, CRATES], CRATES, 2]];
function styleAt(h, level) {
  if (level >= h.floors) return ON_ROOF[roofOf(h)];
  const k = kindOf(h);
  return !level ? STYLES[k] : level === 1 ? STYLES_UP[k] : k === HOSPITAL || k === STATION ? STYLES_UP[level % 2 ? k : LOBBY] : UPPER[upperFloor(h, level)];
}
/** The place a piece takes. */
export function space(p) {
  const [along, deep, high] = SIZES[p.what], x = (p.turn % 2 ? along : deep) * 0.5, y = (p.turn % 2 ? deep : along) * 0.5;
  return {x0: p.x - x, x1: p.x + x, y0: p.y - y, y1: p.y + y, z0: 0, z1: high};
}
export const HALF_LONG = SIZES[STAIRS][1] * 0.5, HALF_WIDE = SIZES[STAIRS][0] * 0.5;
const cross = (a, b) => a.x0 < b.x1 && a.x1 > b.x0 && a.y0 < b.y1 && a.y1 > b.y0;

/**
 * The straight flight from a floor to the next one, or from the last floor to the roof. Its front is the lower end; its heights are those above the floor it starts on. The flights
 * lie in two lanes side by side, along a wall without a door, and go up in turns to one end and to the other: who comes up one stands beside
 * the foot of the next.
 */
export function stairs(whole, from = 0) {
  const h = partOf(whole, from + 1), lane = from % 2;
  const back = h.signY ? 1 : 0, up = back ? -h.signY : h.signX ? -h.signX : 1, wall = back ? (h.signX ? -h.signX : 1) : 1, n = wall * ((back ? h.sx : h.sy) * 0.5 - WALL - HALF_WIDE * (1 + 2 * lane));
  return {what: STAIRS, from, turn: ((back ? (up > 0 ? 3 : 1) : up > 0 ? 2 : 0) + 2 * lane) % 4, x: h.x + (back ? n : 0), y: h.y + (back ? 0 : n)};
}
const FRONT = [[1, 0], [0, 1], [-1, 0], [0, -1]];
/** From the middle of the flight towards its lower end. */
const down = (s, p) => (p[0] - s.x) * FRONT[s.turn][0] + (p[1] - s.y) * FRONT[s.turn][1];
const aside = (s, p) => Math.abs((p[1] - s.y) * FRONT[s.turn][0] - (p[0] - s.x) * FRONT[s.turn][1]);
const flight = (s, a) => [s.x + FRONT[s.turn][0] * a, s.y + FRONT[s.turn][1] * a];
/** Where one stands before the first step, and after the last one. */
export const foot = s => flight(s, HALF_LONG + 55), top = s => flight(s, -HALF_LONG - 55);
export const onStairs = (s, p) => Math.abs(down(s, p)) < HALF_LONG && aside(s, p) < HALF_WIDE;
/** How high the flight is there, above the floor it starts on. */
export const rise = (s, p) => STOREY * Math.max(0, Math.min(1, (HALF_LONG - down(s, p)) / (2 * HALF_LONG)));
const across = (s, a0, a1, w0, w1, z0, z1) => {
  const [fx, fy] = FRONT[s.turn], x = [s.x + fx * a0 - fy * w0, s.x + fx * a1 - fy * w1], y = [s.y + fy * a0 + fx * w0, s.y + fy * a1 + fx * w1];
  return {x0: Math.min(...x), x1: Math.max(...x), y0: Math.min(...y), y1: Math.max(...y), z0, z1};
};
/** The steps, as solid blocks from the floor. */
export const steps = (s, n) => Array.from({length: n}, (_, k) => across(s, HALF_LONG - k * 2 * HALF_LONG / n, HALF_LONG - (k + 1) * 2 * HALF_LONG / n, -HALF_WIDE, HALF_WIDE, 0, (k + 1) * STOREY / n));
/**
 * What nobody walks through: the handrails on both sides of the flight, the wall below its upper end, and the railing round the opening upstairs.
 * As high as a hip: one sees and shoots over it, and a jump leads across.
 */
export const RAIL_HIGH = 95;
export function rails(s) {
  const all = [], parts = 10, part = 2 * HALF_LONG / parts;
  for (const side of [-1, 1]) {
    const w0 = side * (HALF_WIDE - 6), w1 = side * HALF_WIDE;
    for (let k = 0; k < parts; ++k) all.push(across(s, HALF_LONG - k * part, HALF_LONG - (k + 1) * part, w0, w1, 0, (k + 0.5) * STOREY / parts + RAIL_HIGH));
    all.push(across(s, -HALF_LONG, HALF_LONG, w0, w1, STOREY, STOREY + RAIL_HIGH));
  }
  all.push(across(s, HALF_LONG - 6, HALF_LONG, -HALF_WIDE, HALF_WIDE, STOREY, STOREY + RAIL_HIGH), across(s, -HALF_LONG, -HALF_LONG + 6, -HALF_WIDE, HALF_WIDE, 0, 260));
  return all;
}
/**
 * What is between a floor (from 1 on) and the one below, with the opening above the flight: boxes inside the walls, heights above the floor below.
 * to: how deep the walls are. below: as large as the floor below, for its ceiling. Above the last floor is the way to the roof.
 */
export function slabs(whole, level = 1, to = WALL, below = false) {
  const h = partOf(whole, below ? level - 1 : level), x0 = h.x - h.sx * 0.5 + to, x1 = h.x + h.sx * 0.5 - to, y0 = h.y - h.sy * 0.5 + to, y1 = h.y + h.sy * 0.5 - to;
  return round({x0, x1, y0, y1}, space(stairs(whole, level - 1))).map(b => ({...b, z0: CEILING, z1: STOREY}));
}
/** What is left of a rectangle around an opening in it. */
const round = ({x0, x1, y0, y1}, s) => [{x0, x1: s.x0, y0, y1}, {x0: s.x1, x1, y0, y1}, {x0: s.x0, x1: s.x1, y0, y1: s.y0}, {x0: s.x0, x1: s.x1, y0: s.y1, y1}].filter(b => b.x1 - b.x0 > 0.5 && b.y1 - b.y0 > 0.5);
/**
 * The front above the ground floor, heights above that floor: the walls up to the roof and the flat roof itself, 10 cm thick.
 * top: the narrower part of a tower. The roof below that part is a ring around it; the one at the top has the opening for the stairs.
 */
export function shell(whole, thick, top = false) {
  const low = lowFloors(whole.floors), h = partOf(whole, top ? low : 0), from = top ? low * STOREY : STOREY, z1 = (top ? whole.floors : low) * STOREY, z0 = z1 - 10;
  const all = walls(h, 0, thick, z1 - from, []).map(b => ({...b, z0: b.z0 + from, z1: b.z1 + from}));
  const x = h.sx * 0.5 - thick, y = h.sy * 0.5 - thick, cx = h.x, cy = h.y, flat = (x0, x1, y0, y1) => all.push({x0, x1, y0, y1, z0, z1, side: -1, sign: 0});
  if (top || low === whole.floors) { for (const b of round({x0: cx - x, x1: cx + x, y0: cy - y, y1: cy + y}, space(stairs(whole, whole.floors - 1)))) flat(b.x0, b.x1, b.y0, b.y1); return all; }
  const u = whole.sx * NARROW * 0.5 - thick, v = whole.sy * NARROW * 0.5 - thick;
  flat(cx - x, cx - u, cy - y, cy + y); flat(cx + u, cx + x, cy - y, cy + y); flat(cx - u, cx + u, cy - y, cy - v); flat(cx - u, cx + u, cy + v, cy + y);
  return all;
}

// ---- the roof ------------------------------------------------------------------------------------

/** The roof is the level above the last floor. A low wall runs round it, and a small house stands over the stairs; it is open where they end. */
export const PARAPET = 78, PARAPET_WIDE = 24, HUT_HIGH = 236, HUT_WALL = 12;
/** The billboard on the roof, where there is one: its box above the roof, or null. */
export function boardOn(h) {
  if (h.hospital || h.station || boardAt(h.pick, h.floors) < 0) return null;
  const side = boardSide(h.pick), wide = Math.min(1000, (side ? h.sx : h.sy) * 0.62), off = (side ? h.sy : h.sx) * 0.5 - 90, x = h.x + (side ? 0 : h.signX * off), y = h.y + (side ? h.signY * off : 0), a = side ? wide * 0.5 : 12, b = side ? 12 : wide * 0.5;
  return {x0: x - a, x1: x + a, y0: y - b, y1: y + b, z0: 0.128 * wide, z1: 0.628 * wide};
}
/** The walls and the cover of the house over the stairs, heights above the roof. */
export function hut(whole) {
  const f = stairs(whole, whole.floors - 1), l = HALF_LONG, w = HALF_WIDE, t = HUT_WALL;
  return [across(f, -l, l + t, w, w + t, 0, HUT_HIGH), across(f, -l, l + t, -w - t, -w, 0, HUT_HIGH), across(f, l, l + t, -w, w, 0, HUT_HIGH), across(f, -l - 30, l + t + 8, -w - t - 8, w + t + 8, HUT_HIGH, HUT_HIGH + 14)];
}
/** The low walls round a roof of this size, heights above it. */
export function rim(h) {
  const x = h.sx * 0.5 + 5, y = h.sy * 0.5 + 5, w = PARAPET_WIDE, z = {z0: -12, z1: PARAPET};
  return [{x0: h.x + x - w, x1: h.x + x, y0: h.y - y, y1: h.y + y, ...z}, {x0: h.x - x, x1: h.x - x + w, y0: h.y - y, y1: h.y + y, ...z},
    {x0: h.x - x + w, x1: h.x + x - w, y0: h.y + y - w, y1: h.y + y, ...z}, {x0: h.x - x + w, x1: h.x + x - w, y0: h.y - y, y1: h.y - y + w, ...z}];
}

// ---- windows -------------------------------------------------------------------------------------

/** The first floor of the narrower part of a tower has shop windows as well. shaders.mjs draws the same numbers. */
export const shopWindows = (h, level) => level === 0 || (h.floors > 18 && level === lowFloors(h.floors));
/** The windows of one front on one floor: bays of them side by side, each bay wide with the glass in its middle; half: half the width of the opening. Heights from the floor. */
export function glassOf(h, level, side) {
  const p = partOf(h, level), shop = shopWindows(h, level), s = Math.max(0, Math.min(3, h.style || 0)), wide = side ? p.sx : p.sy;
  const bays = Math.max(1, Math.floor(wide / (shop ? 480 : [340, 190, 290, 420][s]) + 0.5)), bay = wide / bays;
  const half = shop ? bay * 0.5 - 22 : s === 0 ? bay * 0.31 : s === 1 ? bay * 0.5 - 3 : s === 2 ? bay * 0.25 : bay * 0.5 - 4, z0 = shop ? 24 : [90, 16, 78, 118][s], z1 = shop ? 258 : [272, 330, 284, 276][s];
  return {wide, bay, bays, half, z0, z1, frame: shop ? 7 : 5.5, round: h.base ? 0.75 * Math.min(half, (z1 - z0) * 0.5) : 0};
}
/** How far from the end of a front no window is: the walls of the other two sides end there, and in space the round corner of the house. */
export const cornerOf = h => h.base ? 74 : WALL;
/** One window of a front, with its middle from the middle of the front (mid). In space the first and the last one end where the round corner of the house begins, everywhere else the wall hides what is behind it. */
export function paneOf(h, g, k) {
  const mid = (k + 0.5) * g.bay - g.wide * 0.5;
  if (!h.base) return {...g, mid};
  const ends = g.wide * 0.5 - cornerOf(h), from = Math.max(mid - g.half, -ends), to = Math.min(mid + g.half, ends), half = (to - from) * 0.5;
  return {...g, mid: (from + to) * 0.5, half, round: 0.75 * Math.min(half, (g.z1 - g.z0) * 0.5)};
}
/** Half the width that is free between the frames of a window at a height over the lower edge of the opening: at round corners less than in the middle. */
export function halfAt(g, up) {
  const b = g.round - Math.min(up, g.z1 - g.z0 - up), r = g.round - g.frame;
  return b <= 0 ? g.half - g.frame : g.half - g.round + Math.sqrt(Math.max(0, r * r - b * b));
}
/** The window that is at a place of a front, or -1. along: from the middle of the front, up: from the floor. */
export function paneAt(h, level, side, along, up) {
  if (level < 0 || level >= h.floors) return -1;
  const front = glassOf(h, level, side);
  if (Math.abs(along) > front.wide * 0.5 - cornerOf(h)) return -1;
  const k = Math.max(0, Math.min(front.bays - 1, Math.floor((along + front.wide * 0.5) / front.bay)));
  const g = paneOf(h, front, k), off = Math.abs(along - g.mid);
  if (off >= g.half - g.frame || up <= g.z0 + g.frame || up >= Math.min(g.z1 - g.frame, CEILING)) return -1;
  // Near a round corner the frame is where the circle is.
  const a = off - (g.half - g.round), b = Math.abs(up - (g.z0 + g.z1) * 0.5) - ((g.z1 - g.z0) * 0.5 - g.round);
  return g.round > 0 && a > 0 && b > 0 && Math.hypot(a, b) >= g.round - g.frame ? -1 : k;
}

/** Nothing high stands before the windows to the street: who is outside sees and shoots into the house, and out of it. */
const atWindow = what => SIZES[what][2] > 110 && what !== PLANT ? TABLE : what;
/** The halls and the public buildings have streets on all sides. */
export const toStreet = (h, side, sign) => sign === (side ? h.signY : h.signX) || h.sx >= 3000;

/** What stands on a floor, or on the roof (level = floors): {what, x, y, turn}; with turn 0 its front looks to +X. The stairs come first: the flight that comes up from below, then the one that leads on. */
export function furniture(whole, level = 0) {
  const h = partOf(whole, level), roof = level >= whole.floors, all = [], kind = kindOf(whole), [along, middle, rows] = styleAt(whole, level), open = level ? [] : doors(h), rx = h.sx * 0.5 - WALL, ry = h.sy * 0.5 - WALL;
  const r = new Rng((Math.imul(h.pick, 2654435761) + 11 + level * 1000) >>> 0);
  for (let i = 0; i < 3; ++i) r.next();
  const ways = open.map(d => {
    const ex = d.x - d.ox * (WALL + 260), ey = d.y - d.oy * (WALL + 260), w = DOOR * 0.5 + 25;
    return {x0: Math.min(d.x, ex) - (d.side ? w : 0), x1: Math.max(d.x, ex) + (d.side ? w : 0), y0: Math.min(d.y, ey) - (d.side ? 0 : w), y1: Math.max(d.y, ey) + (d.side ? 0 : w)};
  });
  for (let from = Math.max(0, level - 1); from <= Math.min(level, whole.floors - 1); ++from) {
    const f = stairs(whole, from), end = from < level ? -1 : 1;
    all.push(f);
    ways.push(space(f), across(f, end * HALF_LONG, end * (HALF_LONG + 150), -HALF_WIDE - 25, HALF_WIDE + 25, 0, 0));
  }
  if (roof) {
    ways.push(...hut(whole));
    // Between the house over an inner flight and the edge there is a passage, open at both ends.
    if (whole.floors % 2 === 0) ways.push(across(stairs(whole, whole.floors - 1), -HALF_LONG - 150, HALF_LONG + 150, -3 * HALF_WIDE, 3 * HALF_WIDE, 0, 0));
  }
  const free = b => !ways.some(w => cross(b, w));
  const back = h.signY ? 1 : 0, backSign = back ? -h.signY : h.signX ? -h.signX : 1, desk = (back ? ry : rx) - 45 - 85 - 35;
  if (!level) all.push({what: COUNTER, turn: back ? (backSign > 0 ? 3 : 1) : backSign > 0 ? 2 : 0, x: h.x + (back ? 0 : backSign * desk), y: h.y + (back ? backSign * desk : 0)});
  for (const side of [0, 1]) for (const sign of [-1, 1]) {
    // On a roof the edges to the street stay free: for the billboards, and for whoever looks down.
    if (roof && sign === (side ? h.signY : h.signX)) continue;
    const long = (side ? rx : ry) - (side ? roof ? 290 : 100 : 0), deep = side ? ry : rx;
    let a = -long + 8;
    while (a < long) {
      const behind = !level && side === back && sign === backSign && a < 160 && a > -330;
      const any = behind ? (kind === HOSPITAL || kind === STATION ? LOCKER : SHELF) : along[r.range(3)];
      const what = !roof && toStreet(whole, side, sign) && !(side === back && sign === backSign) ? atWindow(any) : any, size = SIZES[what];
      if (a + size[0] > long) break;
      const m = a + size[0] * 0.5, n = sign * (deep - size[1] * 0.5 - 2), p = {what, turn: side ? (sign > 0 ? 3 : 1) : sign > 0 ? 2 : 0, x: h.x + (side ? m : n), y: h.y + (side ? n : m)};
      if (free(space(p))) all.push(p);
      a += size[0] + (what === SHELF || what === LOCKER ? 6 : 40 + 10 * r.range(6)) + (roof ? 160 : 0);
    }
  }
  // No roof stays bare: pipes where there is room, a step away from everything else, and only at the corners of a place to land.
  if (roof) for (let k = 0; k < 25 && all.length < 3; ++k) {
    const p = {what: DUCT, turn: 1, x: h.x + (k % 5 - 2) * 0.5 * (rx - 210), y: h.y + (Math.floor(k / 5) - 2) * 0.5 * (ry - 210)}, b = space(p), wide = {x0: b.x0 - 95, x1: b.x1 + 95, y0: b.y0 - 95, y1: b.y1 + 95};
    if ((rows || k % 20 === 0 || k % 20 === 4) && free(wide) && !all.some(o => cross(wide, space(o)))) all.push(p);
  }
  if (!rows) return all; // a place to land
  const size = SIZES[middle], stepA = size[0] + 150, stepD = size[1] + 190, roomA = rx - 210, roomD = ry - 210;
  const na = Math.max(1, Math.min(4, Math.floor((2 * roomA + 150) / stepA))), nd = Math.max(1, Math.min(rows, Math.floor((2 * roomD + 190) / stepD)));
  for (let i = 0; i < na; ++i) for (let j = 0; j < nd; ++j) {
    const p = {what: middle, turn: 1, x: h.x + (i - (na - 1) * 0.5) * stepA, y: h.y + (j - (nd - 1) * 0.5) * stepD}, b = space(p);
    const wide = {x0: b.x0 - 95, x1: b.x1 + 95, y0: b.y0 - 95, y1: b.y1 + 95};
    if (free(b) && !all.some(o => cross(wide, space(o)))) all.push(p);
  }
  return all;
}

/** Where the person behind the counter stands, and which way they look (in quarter turns). */
export function keeperAt(h) {
  const c = furniture(h).find(p => p.what === COUNTER), [fx, fy] = FRONT[c.turn];
  return {x: c.x - fx * 77, y: c.y - fy * 77, turn: c.turn, front: [c.x + fx * 95, c.y + fy * 95]};
}

export const SPOTS = 3, SPOTS_UP = 2, REFILL = 240;
/** The places are counted from the ground up to the roof. */
export const spotsIn = h => SPOTS + SPOTS_UP * h.floors, levelOfSpot = k => k < SPOTS ? 0 : 1 + Math.floor((k - SPOTS) / SPOTS_UP), firstSpot = level => level ? SPOTS + SPOTS_UP * (level - 1) : 0;
/** Places on a floor where things lie. */
export function spotsOf(whole, inside, level = 0) {
  const h = partOf(whole, level), good = [], out = [], open = level ? [] : doors(h), most = level ? SPOTS_UP : SPOTS, board = level >= whole.floors && boardOn(whole), boxes = [...inside.map(space), ...(board ? [board] : [])], rx = h.sx * 0.5 - WALL - 95, ry = h.sy * 0.5 - WALL - 95;
  for (let x = -rx; x <= rx; x += 75) for (let y = -ry; y <= ry; y += 75) {
    const px = h.x + x, py = h.y + y;
    if (boxes.some(b => px > b.x0 - 60 && px < b.x1 + 60 && py > b.y0 - 60 && py < b.y1 + 60) || open.some(d => Math.hypot(px - d.x, py - d.y) < 380)) continue;
    good.push([px, py]);
  }
  const r = new Rng((Math.imul(h.pick, 2654435761) + 23 + level * 1000) >>> 0);
  for (let i = 0; i < 3; ++i) r.next();
  for (let t = 0; t < 60 && out.length < most && good.length; ++t) {
    const p = good[r.range(good.length)], apart = t < 30 ? 420 : 250;
    if (!out.some(o => Math.hypot(o[0] - p[0], o[1] - p[1]) < apart)) out.push(p);
  }
  return out;
}
/** What lies there: null, {what: 'health' | 'ammo' | 'clothes' | 'cash', gun, amount}. Less of the places upstairs are empty, and none on the roof or on the last floor of a house that has more than two. */
export function lootAt(h, spot, round, armed, royale, level) {
  const r = new Rng((Math.imul(h.pick, 2654435761) + spot * 977 + round * 7919 + 31) >>> 0);
  for (let i = 0; i < 4; ++i) r.next();
  const dice = r.range(100), which = r.range(100), other = r.range(100), kind = kindOf(h), good = k => ({what: 'good', gun: 0, amount: 1, good: k});
  const cash = () => ({what: 'cash', gun: 0, amount: 5 + 5 * (which % 4)});
  const last = levelOfSpot(spot) >= h.floors - (h.floors > 2 ? 1 : 0);
  if (!armed && dice >= 34 && dice < 48) return good(kind === HOSPITAL ? VITAMINS : kind === CAFE || which < 50 ? COFFEE : OIL);
  if (!armed) return dice < 34 ? {what: 'clothes', gun: 0, amount: 1} : dice >= 66 || last ? cash() : null;
  if (!royale && dice >= 78) return cash(); // nobody sells anything in a battle royale
  const full = royale ? 100 : 78, all = Math.max(0, Math.min(70, (royale ? 8 : 30) + level)), empty = last ? 0 : spot >= SPOTS ? all >> 1 : all;
  if (dice < empty) return null;
  const share = Math.floor((dice - empty) * 100 / (full - empty)), med = kind === HOSPITAL ? 80 : kind === CAFE ? 45 : kind === STATION ? 15 : 28, wear = kind === SHOP ? 14 : kind === LOBBY ? 12 : 5;
  // Some of the kits are something else: food in a cafe, medicine in a hospital, oil among the tools of a store.
  if (share < med && !royale && other < (kind === CAFE ? 65 : 35)) return good(kind === HOSPITAL ? which < 60 ? PILLS : VITAMINS : kind === STORE ? OIL : which < 55 ? MEAL : COFFEE);
  if (share < med) return {what: 'health', gun: 0, amount: kind === HOSPITAL ? 60 : 40};
  if (share < med + wear) return {what: 'clothes', gun: 0, amount: 1};
  if (which < 37) return {what: 'ammo', gun: 1, amount: 30};
  if (which < 59) return {what: 'ammo', gun: 2, amount: 8};
  if (which < 75) return {what: 'ammo', gun: 3, amount: kind === STATION ? 30 : 20};
  if (which < 83) return {what: 'ammo', gun: 6, amount: kind === STATION ? 10 : 5};
  if (which < 93) return {what: 'ammo', gun: 4, amount: kind === STATION ? 2 : 1};
  return {what: 'ammo', gun: 5, amount: 1};
}

// ---- the way in and out --------------------------------------------------------------------------

export const contains = (h, p) => Math.abs(p[0] - h.x) < h.sx * 0.5 && Math.abs(p[1] - h.y) < h.sy * 0.5;
const dist = (p, q) => Math.hypot(p[0] - q[0], p[1] - q[1]);
/** A door between somebody and the eye that looks after them: it stays open, its dark glass would hide everything. */
export function between(d, p, eye) {
  const outwards = v => (v[0] - d.x) * d.ox + (v[1] - d.y) * d.oy, sideways = v => (v[1] - d.y) * d.ox - (v[0] - d.x) * d.oy, a = outwards(p), b = outwards(eye);
  if (Math.abs(a) > 700 || Math.abs(b) > 700 || (a * b > 0 && Math.abs(b) > 50)) return false;
  const share = a * b > 0 ? 1 : a / (a - b);
  return Math.abs(sideways(p) + (sideways(eye) - sideways(p)) * share) < 110;
}
/**
 * How much of the way from somebody to the eye behind them is on their side of the walls, 0 to 1. Without it the eye would still stand
 * in the street when they have just come in, and the frame of the door would hide half of the picture. It stays at least 110 cm away.
 */
export function eyeShare(h, p, eye) {
  const far = dist(p, eye);
  if (far < 110) return 1;
  let share = 1;
  if (contains(h, p)) {
    for (const [s, d, l] of [[p[0] - h.x, eye[0] - p[0], h.sx * 0.5 - WALL - 20], [p[1] - h.y, eye[1] - p[1], h.sy * 0.5 - WALL - 20]])
      if (Math.abs(s + d) > l && Math.abs(d) > 1e-9) share = Math.min(share, ((d > 0 ? l : -l) - s) / d);
  } else share = Math.min(1, enters({x0: h.x - h.sx * 0.5, x1: h.x + h.sx * 0.5, y0: h.y - h.sy * 0.5, y1: h.y + h.sy * 0.5}, 20, p, eye));
  return Math.max(share, 110 / far);
}
/** Where a line enters a box, 0 to 1; 2 = not at all. */
function enters(b, more, p, q) {
  let a = 0, e = 1;
  for (const [s, d, l, u] of [[p[0], q[0] - p[0], b.x0 - more, b.x1 + more], [p[1], q[1] - p[1], b.y0 - more, b.y1 + more]]) {
    if (Math.abs(d) < 1e-9) { if (s <= l || s >= u) return 2; continue; }
    const t0 = (l - s) / d, t1 = (u - s) / d;
    a = Math.max(a, Math.min(t0, t1)); e = Math.min(e, Math.max(t0, t1));
  }
  return a < e ? a : 2;
}
function around(b, from, to) {
  if (enters(b, BODY - 6, from, to) > 1.5) return to;
  const m = BODY + 10, side = [from[0] - b.x0, b.x1 - from[0], from[1] - b.y0, b.y1 - from[1]], least = side.indexOf(Math.min(...side));
  if (side[least] > 6 - BODY) return [[b.x0 - m, from[1]], [b.x1 + m, from[1]], [from[0], b.y0 - m], [from[0], b.y1 + m]][least];
  let best = to, short = Infinity;
  for (const c of [[b.x0 - m, b.y0 - m], [b.x1 + m, b.y0 - m], [b.x1 + m, b.y1 + m], [b.x0 - m, b.y1 + m]]) {
    if (dist(c, from) < 12 || enters(b, BODY - 6, from, c) < 1.5) continue;
    const way = dist(c, from) + dist(to, c);
    if (way < short) { short = way; best = c; }
  }
  return best;
}
/** Away from a box that somebody stands right at, or null. */
function off(b, p, more = BODY - 6) {
  const m = BODY + 10, side = [p[0] - b.x0, b.x1 - p[0], p[1] - b.y0, b.y1 - p[1]], least = side.indexOf(Math.min(...side));
  return side[least] > -more ? [[b.x0 - m, p[1]], [b.x1 + m, p[1]], [p[0], b.y0 - m], [p[0], b.y1 + m]][least] : null;
}

/**
 * The ways between the houses of a block, from corner to corner. All houses together: whoever went round them one at a time walked to
 * and fro for ever where two stand close to each other.
 */
const AT_CORNER = 12, WIDE = BODY - 6 + AT_CORNER; // who is this close to a corner goes on to the next one; the ways between corners are wider by that
export class Yard {
  constructor(houses) {
    const m = BODY + 10;
    this.boxes = houses.map(h => ({x0: h.x - h.sx * 0.5, x1: h.x + h.sx * 0.5, y0: h.y - h.sy * 0.5, y1: h.y + h.sy * 0.5}));
    this.corners = this.boxes.flatMap(b => [[b.x0 - m, b.y0 - m], [b.x1 + m, b.y0 - m], [b.x1 + m, b.y1 + m], [b.x0 - m, b.y1 + m]]).filter(c => !this.boxes.some(b => off(b, c, WIDE)));
    const n = this.corners.length;
    this.far = this.corners.map(a => this.corners.map(b => this.clear(a, b, WIDE) ? dist(a, b) : 1e12));
    this.via = this.corners.map(() => this.corners.map((_, b) => b));
    for (let k = 0; k < n; ++k) for (let a = 0; a < n; ++a) for (let b = 0; b < n; ++b)
      if (this.far[a][k] + this.far[k][b] < this.far[a][b] - 0.001) { this.far[a][b] = this.far[a][k] + this.far[k][b]; this.via[a][b] = this.via[a][k]; }
  }
  clear(p, q, more = BODY - 6) { return this.boxes.every(b => enters(b, more, p, q) > 1.5); }
  /** Where to walk next, and how far it is altogether. */
  way(from, to) {
    let start = from, goal = to;
    for (const b of this.boxes) { start = off(b, start) || start; goal = off(b, goal, WIDE) || goal; }
    const direct = this.clear(start, goal);
    // Right at a wall: first away from it, but not in front of somebody who leans on it.
    if (start !== from && (goal === to || !direct)) return {next: start, far: dist(from, start) + dist(start, to)};
    if (direct) return {next: start === from && goal !== to && dist(from, goal) >= AT_CORNER ? goal : to, far: dist(from, to)};
    const last = this.corners.map(c => this.clear(c, goal, WIDE) ? dist(c, goal) : 1e12);
    let next = to, short = 1e11;
    this.corners.forEach((c, a) => {
      if (!this.clear(from, c)) return;
      const first = dist(from, c);
      last.forEach((l, b) => {
        const far = first + this.far[a][b] + l;
        if (far < short) { short = far; next = first >= AT_CORNER ? c : a === b ? goal : this.corners[this.via[a][b]]; }
      });
    });
    return {next, far: short};
  }
}

const CELL = 25;
export class Room {
  constructor(whole, level = 0) {
    const h = this.h = partOf(whole, level);
    this.inside = furniture(whole, level);
    this.blocks = this.inside.map(space);
    if (level >= whole.floors) { const board = boardOn(whole); this.blocks.push(...hut(whole).filter(b => b.z0 < 1), ...(board ? [board] : [])); } // the house over the stairs
    this.open = level ? [] : doors(whole);
    this.lie = spotsOf(whole, this.inside, level);
    this.whole = {x0: h.x - h.sx * 0.5, x1: h.x + h.sx * 0.5, y0: h.y - h.sy * 0.5, y1: h.y + h.sy * 0.5};
    this.nx = Math.ceil(h.sx / CELL);
    this.ny = Math.ceil(h.sy / CELL);
    this.full = new Uint8Array(this.nx * this.ny);
    for (const b of [...this.blocks, ...walls(h, 0, WALL, STOREY, this.open).filter(w => w.z0 < 180)])
      for (let i = Math.max(0, this.ci(b.x0 - BODY)); i <= Math.min(this.nx - 1, this.ci(b.x1 + BODY)); ++i)
        for (let j = Math.max(0, this.cj(b.y0 - BODY)); j <= Math.min(this.ny - 1, this.cj(b.y1 + BODY)); ++j) {
          const [x, y] = this.middle(i * this.ny + j);
          if (x > b.x0 - BODY && x < b.x1 + BODY && y > b.y0 - BODY && y < b.y1 + BODY) this.full[i * this.ny + j] = 1;
        }
    this.toDoor = this.open.map(d => this.field(d.inside));
    this.goals = new Map(); // the steps to the last places somebody went to: several people walk through the same room
  }
  /** Can somebody stand there: not in the furniture, over the stairs, in a wall or beyond the edge of a roof? */
  free([x, y]) { const h = this.h; return Math.abs(x - h.x) < h.sx * 0.5 && Math.abs(y - h.y) < h.sy * 0.5 && !this.full[Math.min(this.nx - 1, this.ci(x)) * this.ny + Math.min(this.ny - 1, this.cj(y))]; }
  /** Has a shot met what stands here? up: cm above the floor. */
  onWood(x, y, up) {
    return up > 3 && this.inside.some((p, k) => { const b = this.blocks[k]; return p.what !== STAIRS && p.what !== PLANT && x > b.x0 - 4 && x < b.x1 + 4 && y > b.y0 - 4 && y < b.y1 + 4 && up < b.z1 + 4; });
  }
  ci(x) { return Math.floor((x - this.h.x + this.h.sx * 0.5) / CELL); }
  cj(y) { return Math.floor((y - this.h.y + this.h.sy * 0.5) / CELL); }
  middle(c) { return [this.h.x + (Math.floor(c / this.ny) + 0.5) * CELL - this.h.sx * 0.5, this.h.y + (c % this.ny + 0.5) * CELL - this.h.sy * 0.5]; }
  near(p) {
    const {nx, ny} = this, i = Math.max(0, Math.min(nx - 1, this.ci(p[0]))), j = Math.max(0, Math.min(ny - 1, this.cj(p[1])));
    let best = i * ny + j, short = Infinity;
    for (let r = 0; r < 8 && short === Infinity; ++r)
      for (let a = Math.max(0, i - r); a <= Math.min(nx - 1, i + r); ++a) for (let b = Math.max(0, j - r); b <= Math.min(ny - 1, j + r); ++b) {
        const c = a * ny + b, way = dist(this.middle(c), p);
        if (!this.full[c] && way < short) { short = way; best = c; }
      }
    return best;
  }
  beside(c) { const {nx, ny} = this, i = Math.floor(c / ny), j = c % ny; return [i + 1 < nx ? c + ny : -1, j + 1 < ny ? c + 1 : -1, i > 0 ? c - ny : -1, j > 0 ? c - 1 : -1]; }
  /** Steps to a place from every cell, -1 = no way. */
  field(to) {
    const far = new Int32Array(this.nx * this.ny).fill(-1), queue = [this.near(to)];
    far[queue[0]] = 0;
    for (let k = 0; k < queue.length; ++k) for (const n of this.beside(queue[k])) if (n >= 0 && !this.full[n] && far[n] < 0) { far[n] = far[queue[k]] + 1; queue.push(n); }
    return far;
  }
  clear(p, q) { return this.blocks.every(b => enters(b, BODY - 6, p, q) > 1.5); }
  follow(far, from, to) {
    if (this.clear(from, to)) return to;
    let c = this.near(from), best = this.middle(c);
    for (let k = 0; k < 60 && far[c] > 0; ++k) {
      const next = this.beside(c), n = [0, 1, 2, 3].map(q => next[(q + k) % 4]).find(q => q >= 0 && far[q] >= 0 && far[q] < far[c]);
      if (n === undefined) break;
      c = n;
      const m = this.middle(c);
      if (!this.clear(from, m)) break;
      best = m;
    }
    return best;
  }
  /** To a place on the same floor. */
  across(from, to) {
    const aim = this.near(to);
    let far = this.goals.get(aim);
    if (!far) {
      if (this.goals.size > 7) this.goals.delete(this.goals.keys().next().value);
      this.goals.set(aim, far = this.field(to));
    }
    return this.follow(far, from, to);
  }
  outdoors(p, q, yard) {
    if (yard) return yard.way(p, q).far;
    let way = 0;
    for (let k = 0; k < 4; ++k) { const n = around(this.whole, p, q); way += dist(n, p); p = n; if (dist(p, q) < 1) break; }
    return way;
  }
  /** Where somebody walks next who is at from and wants to go to to: through the doors, round the furniture and round the houses. */
  next(from, to, yard = null) {
    const {h, open} = this, here = contains(h, from), there = contains(h, to);
    if (!open.length) return this.across(from, to);
    const round = q => yard ? yard.way(from, q).next : around(this.whole, from, q);
    if (!here && !there) return round(to);
    const depth = d => (d.x - from[0]) * d.ox + (d.y - from[1]) * d.oy, beside = d => Math.abs(d.side ? from[0] - d.x : from[1] - d.y);
    if (here && there) {
      for (const d of open) if (depth(d) < WALL + 45 && beside(d) < DOOR * 0.5) return d.inside;
      return this.across(from, to);
    }
    let best = 0, short = Infinity;
    open.forEach((d, k) => {
      const steps = this.toDoor[k][this.near(here ? from : to)], way = (steps < 0 ? 1e9 : steps * CELL * 0.85) + this.outdoors(here ? to : from, d.outside, yard);
      if (way < short) { short = way; best = k; }
    });
    const d = open[best], front = beside(d) < DOOR * 0.5 - 30;
    if (here) return front && depth(d) < WALL + 170 ? d.outside : this.follow(this.toDoor[best], from, d.inside);
    if (front && depth(d) > -190) return d.inside;
    return round(d.outside);
  }
}

// ---- out of the windows, and down ----------------------------------------------------------------

/**
 * What a fall costs, as a share of the whole health: nothing from a window of the ground floor, some from the floor above it, more from every
 * other one; nobody survives six floors. drop: from the highest point to the ground, in cm.
 */
export const SAFE_FALL = 300, FALL_LEAVES = 0.1; // who only explores does not die of it: so much is always left
export const fallShare = drop => { const d = drop * rule().gravity; return d <= SAFE_FALL ? 0 : Math.min(1, 0.1 + (d - SAFE_FALL) / 1500); };
/** A jump through a window: out of a floor, or in from the ground or from the step of a tower. See leapAt. */
export const LEAP = {seconds: 0.5, break: 0.4, reach: 135, speed: 280, lean: 155}; // the glass breaks after this share of the time; reach: from the wall; speed: how fast one leaves it
const soft = t => { const q = Math.max(0, Math.min(1, t)); return q * q * (3 - 2 * q); };
/** Where the feet are after a share of the time: up first, then across. */
export const leapWay = (l, t) => { const q = soft((t - 0.1) / 0.9); return [l.from[0] + (l.to[0] - l.from[0]) * q, l.from[1] + (l.to[1] - l.from[1]) * q, l.z0 + (l.sill - l.z0) * soft(t / 0.45)]; };

/** All floors of a house and its roof, and the way between them. Heights are those above the ground floor. */
export class Home {
  constructor(h) {
    this.h = h;
    this.floors = Math.max(1, h.floors);
    this.rooms = new Array(this.floors + 1).fill(null);
    this.flights = Array.from({length: this.floors}, (_, k) => stairs(h, k)); // from every floor to the next one, the last one to the roof
  }
  /** A floor, or the roof above the last one; it is furnished when somebody asks for it. */
  on(level) { const k = Math.max(0, Math.min(this.floors, level)); return this.rooms[k] || (this.rooms[k] = new Room(this.h, k)); }
  levelAt(z) { return Math.max(0, Math.min(this.floors, Math.floor(z / STOREY + 0.5))); }
  /** Somebody is within the walls of a tower but beside its upper part, on or above the roof of the lower one. */
  onStep(p, z) { return contains(this.h, p) && !contains(partOf(this.h, this.levelAt(z)), p); }
  /** The flight that somebody is on, -1 = none. */
  flightAt(p, z) {
    const l = this.levelAt(z);
    for (let k = Math.max(0, l - 1); k <= l && k < this.flights.length; ++k) if (onStairs(this.flights[k], p)) return k;
    return -1;
  }
  next(from, fromZ, to, toZ, yard = null) {
    const {h, flights} = this, here = contains(h, from), there = contains(h, to), on = here ? this.flightAt(from, fromZ) : -1, aim = there ? this.flightAt(to, toZ) : -1, goal = there ? this.levelAt(toZ) : 0;
    if (on >= 0) return aim === on ? to : (aim >= 0 ? aim : goal - 1) >= on ? top(flights[on]) : foot(flights[on]);
    const level = here ? this.levelAt(fromZ) : 0, walk = p => level ? this.on(level).across(from, p) : this.on(0).next(from, p, yard);
    // A flight between two floors is as good as the nearer one of them.
    const floor = aim < 0 ? goal : level <= aim ? aim : aim + 1;
    if (level === floor && aim < 0) return walk(to);
    const up = level < floor || level === aim, f = flights[up ? level : level - 1], ahead = (up ? 1 : -1) * down(f, from);
    // Right before the first step, or after the last one: straight on.
    if (here && aside(f, from) < 32 && ahead < HALF_LONG + 90 && ahead > HALF_LONG - 1) return aim === f.from ? to : up ? top(f) : foot(f);
    return walk(up ? foot(f) : top(f));
  }
  /** Height of the floor below somebody who is at z in the house. */
  floor(p, z) {
    if (this.onStep(p, z)) return lowFloors(this.h.floors) * STOREY;
    const k = this.flightAt(p, z);
    return k < 0 ? this.levelAt(z) * STOREY : k * STOREY + rise(this.flights[k], p);
  }
  /** The window that somebody jumps through who moves in this direction, a unit vector: {out, level, side, sign, pane, from, to, z0, sill}, or null. */
  leapAt(p, z, dir) {
    const {h} = this, level = this.levelAt(z);
    if (level >= this.floors) return null;
    const part = partOf(h, level), here = contains(part, p);
    // From outside only where one can stand: on the ground, and on the step of a tower.
    if (here ? this.flightAt(p, z) >= 0 : level && !(this.onStep(p, z) && level === lowFloors(h.floors))) return null;
    let best = null, short = LEAP.reach;
    for (const side of [0, 1]) for (const sign of [-1, 1]) {
      const [ox, oy] = side ? [0, sign] : [sign, 0];
      if ((dir[0] * ox + dir[1] * oy) * (here ? 1 : -1) < 0.5) continue;
      const face = (side ? part.sy : part.sx) * 0.5, far = (p[0] - h.x) * ox + (p[1] - h.y) * oy, gap = here ? face - WALL - far : far - face;
      if (gap < 0 || gap > short) continue;
      const along = side ? p[0] - h.x : p[1] - h.y, front = glassOf(h, level, side), k = Math.max(0, Math.min(front.bays - 1, Math.floor((along + front.wide * 0.5) / front.bay)));
      const g = paneOf(h, front, k), free = Math.max(0, halfAt(g, 40) - 40), put = Math.max(g.mid - free, Math.min(g.mid + free, along));
      if (Math.abs(put - along) > 75 || Math.abs(put) > g.wide * 0.5 - cornerOf(h) - 40) continue;
      if (!level && doors(h).some(d => d.side === side && (side ? d.oy : d.ox) === sign && Math.abs(put - d.along) < DOOR * 0.5 + 45)) continue;
      const point = n => [h.x + ox * n + (side ? put : 0), h.y + oy * n + (side ? 0 : put)], {blocks} = this.on(level);
      let to = point(face + 56), open = here;
      // Inside there may be a table or a sofa below the window: then behind it.
      for (let n = 56; !here && !open && n < 230; n += 34) { to = point(face - WALL - n); open = !blocks.some(b => to[0] > b.x0 - 36 && to[0] < b.x1 + 36 && to[1] > b.y0 - 36 && to[1] < b.y1 + 36); }
      if (!open || blocks.some(b => b.z1 > 120 && enters(b, 10, p, to) < 1.5)) continue;
      short = gap;
      best = {out: here, level, side, sign, pane: k, from: p, to, z0: z, sill: Math.max(z, level * STOREY + g.z0 + 6)};
    }
    return best;
  }
  /** The windows of a floor to jump through: {side, sign, pane, in, out, goes, comes}, where one stands inside and outside, and in which directions it can be done. */
  windowsOn(level) {
    const {h} = this, l = Math.max(0, Math.min(this.floors - 1, level)), all = this.panes || (this.panes = []);
    if (all[l]) return all[l];
    all[l] = [];
    const part = partOf(h, l), room = this.on(l), walks = room.field(l ? top(this.flights[l - 1]) : foot(this.flights[0])), z = l * STOREY;
    for (const side of [0, 1]) for (const sign of [-1, 1]) {
      const [ox, oy] = side ? [0, sign] : [sign, 0], face = (side ? part.sy : part.sx) * 0.5, front = glassOf(h, l, side);
      for (let k = 0; k < front.bays; ++k) {
        const g = paneOf(h, front, k), middle = g.mid;
        if (paneAt(h, l, side, middle + g.half * 0.5, (g.z0 + g.z1) * 0.5) !== k) continue;
        // Right in front of it, or beside what stands there.
        let best = {goes: false, comes: false};
        for (const off of [0, 50, -50, 100, -100, 150, -150]) {
          if (Math.abs(off) > halfAt(g, 40) - 40) continue;
          const along = middle + off, point = n => [h.x + ox * n + (side ? along : 0), h.y + oy * n + (side ? 0 : along)], w = {level: l, side, sign, pane: k, in: point(face - WALL - 62), out: point(face + 80)};
          const c = room.ci(w.in[0]) * room.ny + room.cj(w.in[1]), go = this.leapAt(w.in, z, [ox, oy]), come = l ? null : this.leapAt(w.out, 0, [-ox, -oy]);
          w.goes = !room.full[c] && walks[c] >= 0 && !!go && go.pane === k;
          w.comes = !!come && come.pane === k && walks[room.near(come.to)] >= 0;
          if (w.comes && !w.goes) w.in = come.to;
          if (w.goes + w.comes > best.goes + best.comes) best = w;
          if (best.goes && (best.comes || l)) break;
        }
        if (best.goes || best.comes) all[l].push(best);
      }
    }
    return all[l];
  }
  /** The window that is a much shorter way between the street and a place in the house than the doors and the stairs, or null. highest: the last floor they jump from. */
  shortcut(from, fromZ, to, toZ, highest) {
    const {h, flights} = this, here = contains(h, from), there = contains(h, to), level = this.levelAt(here ? fromZ : toZ);
    if (here === there || (here && (level > Math.min(highest, this.floors - 1) || this.flightAt(from, fromZ) >= 0 || this.onStep(from, fromZ)))) return null;
    // Who wants to go on upstairs has to go to the stairs first, also through a window.
    const inner = level ? foot(flights[0]) : here ? from : to, outer = here ? to : from, room = this.on(0);
    let way = Infinity, best = null;
    for (const d of doors(h)) way = Math.min(way, dist(inner, d.inside) + 220 + room.outdoors(d.outside, outer));
    if (here && level) way += dist(from, top(flights[level - 1])) + level * 900;
    way -= 400;
    for (const w of this.windowsOn(here ? level : 0)) {
      if (!(here ? w.goes : w.comes)) continue;
      const short = dist(here ? from : inner, w.in) + 220 + (here ? level * 200 : 0) + room.outdoors(w.out, outer);
      if (short < way) { way = short; best = w; }
    }
    return best;
  }
  /**
   * Who takes aim right at a window upstairs or at the edge of a roof leans out: the eye is there, so that they see and hit what is below them.
   * The sill hides that from everybody who stands back. Null: they do not; else [x, y, height above the ground floor].
   */
  leanAt(p, z, dir) {
    const {h} = this, level = this.levelAt(z), part = partOf(h, level);
    if (!level || !contains(part, p) || this.flightAt(p, z) >= 0) return null;
    const roof = level >= this.floors;
    let eye = null, short = LEAP.lean;
    for (const side of [0, 1]) for (const sign of [-1, 1]) {
      const [ox, oy] = side ? [0, sign] : [sign, 0], face = (side ? part.sy : part.sx) * 0.5, gap = face - (p[0] - h.x) * ox - (p[1] - h.y) * oy - (roof ? PARAPET_WIDE : WALL);
      if (dir[0] * ox + dir[1] * oy < 0.5 || gap > short) continue;
      let put = side ? p[0] - h.x : p[1] - h.y, high = 150;
      if (!roof) {
        const front = glassOf(h, level, side), g = paneOf(h, front, Math.max(0, Math.min(front.bays - 1, Math.floor((put + front.wide * 0.5) / front.bay)))), lean = Math.max(g.z0 + 34, Math.min(g.z1 - 26, high)), free = halfAt(g, lean - g.z0) - 18, at = Math.max(g.mid - free, Math.min(g.mid + free, put));
        if (Math.abs(at - put) > 60 || Math.abs(at) > g.wide * 0.5 - cornerOf(h) - 18) continue;
        put = at;
        high = lean;
      }
      short = gap;
      eye = [h.x + ox * (face + (roof ? 24 : 16)) + (side ? put : 0), h.y + oy * (face + (roof ? 24 : 16)) + (side ? 0 : put), level * STOREY + high];
    }
    return eye;
  }
}
