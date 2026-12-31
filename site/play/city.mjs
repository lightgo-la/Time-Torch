// The city south of the vault: streets, blocks, houses, trees and the rules of traffic and police.
// A port of Source/TimeTorch/TTCoreLogic.h, TTMapLogic.h and TTCityGenerator.cpp in metres; the gate of the maze is at (0, 0).
import {Rng} from './rules.mjs';
import {MAPS} from './maps.mjs';
import {useRule} from './laws.mjs';
import {boardAt, boardSide, posterAt, shopAt, stopPoster} from './street.mjs';
import * as House from './houses.mjs';
import {hullOf} from './trims.mjs';

export const LINES = 9, BLOCKS = 8, PITCH = 60, ROAD = 14, LANE = 3.5, PARK = 5.6, WALK = 4, KERB = 0.15;
export const HALF = 240, EDGE = HALF + ROAD / 2, CLEAR = ROAD / 2 + 1.5;
export const CX = -(EDGE + 16); // middle of the city: its north edge is 16 m south of the gate
export const BELT = 40;         // green around the city
export const SOUTH = CX - EDGE - BELT, SIDE = EDGE + BELT;

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
export const DIR = [[1, 0], [0, 1], [-1, 0], [0, -1]];
export const opposite = d => (d + 2) & 3;

// ---- the map in use ----------------------------------------------------------------------------

let chosen = 0, map = MAPS[0], made = null;
export const mapNow = () => map, mapNumber = () => chosen, inSpace = () => map.beyond >= 9; // the Moon and Mars, see Outside in TTMapLogic.h
/** Another map: the next cityPlan() is that of the other city. True if it was not in use before. */
export function useMap(k) {
  const next = Number.isInteger(k) && k >= 0 && k < MAPS.length ? k : 0;
  if (next === chosen) return false;
  chosen = next; map = MAPS[next]; made = null;
  useRule(next);
  places();
  return true;
}
/** What lies between two crossings. Only a street is for cars; paving and lawn are as high as the pavement, a canal has a small bridge at both ends. */
export const STREET = 0, PAVED = 1, LAWN = 2, CANAL = 3;
const wayOf = c => c === '=' ? PAVED : c === '.' ? LAWN : c === '~' ? CANAL : STREET;
/** Letter of a block, see TTMapLogic.h; i from south to north, j from west to east. */
export const blockAt = (i, j, m = map) => i < 0 || j < 0 || i >= BLOCKS || j >= BLOCKS ? '#' : m.plan[15 - 2 * i][2 * j + 1];
export const wayAt = (i, j, north, m = map) => i < 0 || j < 0 || i > BLOCKS || j > BLOCKS || (north ? i : j) >= BLOCKS ? LAWN : wayOf(north ? m.plan[15 - 2 * i][2 * j] : m.plan[16 - 2 * i][2 * j + 1]);
export const wayFrom = (i, j, d, m = map) => d === 0 ? wayAt(i, j, true, m) : d === 1 ? wayAt(i, j, false, m) : d === 2 ? wayAt(i - 1, j, true, m) : wayAt(i, j - 1, false, m);
const leads = (i, j, d) => { const a = i + DIR[d][0], b = j + DIR[d][1]; return i >= 0 && j >= 0 && i < LINES && j < LINES && a >= 0 && b >= 0 && a < LINES && b < LINES; };
/** Streets that meet at a crossing. */
export const arms = (i, j, m = map) => [0, 1, 2, 3].filter(d => leads(i, j, d) && wayFrom(i, j, d, m) === STREET).length;
/** What covers a crossing without streets: the same as beside it. */
export const fillOf = (i, j, m = map) => arms(i, j, m) ? STREET : wayFrom(i, j, 0, m);
export const BRIDGE = 11; // a canal ends so far from the middle of the crossing
/** Closed for cars and as high as the pavement. Only for places between the blocks. */
function raised(x, y) {
  if (!chosen) return false;
  const u = x - CX + HALF, v = y + HALF, i = Math.round(u / PITCH), j = Math.round(v / PITCH), dx = u - i * PITCH, dy = v - j * PITCH, onX = Math.abs(dx) <= ROAD / 2, onY = Math.abs(dy) <= ROAD / 2;
  if (i < 0 || j < 0 || i >= LINES || j >= LINES || !onX && !onY) return false;
  if (onX && onY) { const w = fillOf(i, j); return w === PAVED || w === LAWN; }
  const d = onY ? dx > 0 ? 0 : 2 : dy > 0 ? 1 : 3;
  if (!leads(i, j, d)) return false;
  const w = wayFrom(i, j, d);
  return w === PAVED || w === LAWN || w === CANAL && Math.abs(onY ? dx : dy) < BRIDGE && arms(i, j) > 0;
}

// ---- the grid of streets: a crossing is a number i * LINES + j ---------------------------------

export const node = (i, j) => i * LINES + j;
export const nodeI = n => Math.floor(n / LINES), nodeJ = n => n % LINES;
export const nodeX = n => CX - HALF + nodeI(n) * PITCH, nodeY = n => -HALF + nodeJ(n) * PITCH;
export function step(n, d) {
  const i = nodeI(n) + DIR[d][0], j = nodeJ(n) + DIR[d][1];
  return i >= 0 && j >= 0 && i < LINES && j < LINES ? node(i, j) : -1;
}
/** Cars can drive from n in direction d. */
export const hasStreet = (n, d) => step(n, d) >= 0 && wayFrom(nodeI(n), nodeJ(n), d) === STREET;
export const dirBetween = (a, b) => [0, 1, 2, 3].find(d => step(a, d) === b) ?? -1;
/** The nearest crossing with streets. */
export function nearestNode(x, y) {
  const best = node(clamp(Math.round((x - CX + HALF) / PITCH), 0, LINES - 1), clamp(Math.round((y + HALF) / PITCH), 0, LINES - 1));
  if (!chosen || arms(nodeI(best), nodeJ(best))) return best;
  let open = best, least = Infinity;
  for (let n = 0; n < LINES * LINES; ++n) { const far = (nodeX(n) - x) ** 2 + (nodeY(n) - y) ** 2; if (far < least && arms(nodeI(n), nodeJ(n))) { least = far; open = n; } }
  return open;
}
/** On the right-hand lane of the street from a to b (t = 0 at a). */
export function lanePoint(a, b, t, offset = LANE) {
  const d = DIR[Math.max(0, dirBetween(a, b))], ax = nodeX(a), ay = nodeY(a);
  return [ax + (nodeX(b) - ax) * t - d[1] * offset, ay + (nodeY(b) - ay) * t + d[0] * offset];
}
export const entryPoint = (a, b) => { const d = DIR[Math.max(0, dirBetween(a, b))]; return [nodeX(b) - d[0] * CLEAR - d[1] * LANE, nodeY(b) - d[1] * CLEAR + d[0] * LANE]; };
export const exitPoint = (n, k) => { const d = DIR[k]; return [nodeX(n) + d[0] * CLEAR - d[1] * LANE, nodeY(n) + d[1] * CLEAR + d[0] * LANE]; };
/** Where a car may go at a crossing; back only if there is no other way. */
export function exits(n, incoming) {
  const out = [0, 1, 2, 3].filter(d => d !== opposite(incoming) && hasStreet(n, d));
  return out.length ? out : [opposite(incoming)];
}
export function route(from, to) {
  const before = new Map([[from, -1]]), queue = [from];
  while (queue.length) {
    const c = queue.shift();
    if (c === to) break;
    for (let d = 0; d < 4; ++d) { const n = step(c, d); if (hasStreet(c, d) && !before.has(n)) { before.set(n, c); queue.push(n); } }
  }
  const out = [];
  for (let c = to; c >= 0; c = before.get(c)) out.push(c);
  return out.reverse();
}
export function waypoints(from, to) {
  const way = route(from, to), out = [];
  if (way.length === 1) return [[nodeX(way[0]), nodeY(way[0])]];
  for (let k = 0; k + 1 < way.length; ++k) out.push(exitPoint(way[k], dirBetween(way[k], way[k + 1])), entryPoint(way[k], way[k + 1]));
  return out;
}

export const CYCLE = 20;
export const hasSignal = n => [0, 1, 2, 3].filter(d => hasStreet(n, d)).length >= 3;
/** 0 red, 1 yellow, 2 green for somebody who drives towards n in direction d. */
export function signal(n, d, time) {
  if (!hasSignal(n)) return 2;
  const t = (((time + (nodeI(n) + nodeJ(n)) % 2 * 5 + (d & 1) * CYCLE / 2) % CYCLE) + CYCLE) % CYCLE;
  return t < 7.5 ? 2 : t < 9.5 ? 1 : 0;
}
/** The four corners of the pavement around a block. */
export function blockLoop(i, j) {
  const x0 = nodeX(node(i, j)), y0 = nodeY(node(i, j)), q = ROAD / 2 + WALK / 2, p = PITCH - q;
  return [[x0 + q, y0 + q], [x0 + p, y0 + q], [x0 + p, y0 + p], [x0 + q, y0 + p]];
}
export const blockOf = (x, y) => [clamp(Math.floor((x - CX + HALF) / PITCH), 0, BLOCKS - 1), clamp(Math.floor((y + HALF) / PITCH), 0, BLOCKS - 1)];
export const inCity = (x, y, margin = 0) => Math.abs(x - CX) <= EDGE + margin && Math.abs(y) <= EDGE + margin;
export function onRoad(x, y) {
  if (!inCity(x, y)) return false;
  const near = v => { const r = ((v + HALF) % PITCH + PITCH) % PITCH; return r <= ROAD / 2 || r >= PITCH - ROAD / 2; };
  return (near(x - CX) || near(y)) && !raised(x, y);
}
/** Height of the ground: the blocks are a kerb higher than the street. */
export const groundAt = (x, y) => inCity(x, y) && !onRoad(x, y) && !(ponds && inPond(x, y)) ? KERB : 0;
/** The pond in a park 'L'. Its ground is as low as the street, so one wades through it; frozen it carries. */
export const POND = 10.6;
let ponds = false;
function inPond(x, y) {
  const [i, j] = blockOf(x, y);
  return blockAt(i, j) === 'L' && Math.hypot(x - nodeX(node(i, j)) - PITCH / 2, y - nodeY(node(i, j)) - PITCH / 2) < POND;
}

export function hash(a, b, c) {
  let h = 2166136261;
  for (const v of [a, b, c]) { h = Math.imul(h ^ v, 16777619) >>> 0; h ^= h >>> 13; }
  return h >>> 0;
}
/** The block with this letter. */
function find(letter) { for (let i = 0; i < BLOCKS; ++i) for (let j = 0; j < BLOCKS; ++j) if (blockAt(i, j) === letter) return [i, j]; return [0, 0]; }
/** In the grass of a park, not on the pavement around it. */
export const onGrass = (x, y) => {
  const [i, j] = blockOf(x, y), edge = ROAD / 2 + WALK, dx = x - nodeX(node(i, j)), dy = y - nodeY(node(i, j));
  return isPark(i, j) && dx > edge && dx < PITCH - edge && dy > edge && dy < PITCH - edge;
};
export const isPark = (i, j) => 'PLW'.includes(blockAt(i, j));
/** Where a musician finds listeners. */
export const isOpenGround = (i, j) => isPark(i, j) || blockAt(i, j) === 'S';
export const hasHouses = (i, j) => '#123456'.includes(blockAt(i, j));
export const START = blockLoop(3, 3)[2];
export let HOSPITAL = null, STATION = null, HOSPITAL_DOOR = null, STATION_DOOR = null;
function places() { HOSPITAL = find('H'); STATION = find('C'); HOSPITAL_DOOR = blockLoop(...HOSPITAL)[2]; STATION_DOOR = blockLoop(...STATION)[0]; ponds = chosen > 0 && map.snow < 0.5 && map.plan.some(l => l.includes('L')); }
places();

// ---- police ------------------------------------------------------------------------------------

export const MAX_WANTED = 3;
/** crime: shots, assault, murder, carjack, hitPerson, copAssault, copKilled. */
export function applyCrime(level, crime, witnessed) {
  let l = clamp(level, 0, MAX_WANTED);
  if (crime === 'shots' || crime === 'assault' || crime === 'carjack') { if (witnessed) l = Math.max(l, 1); }
  else if (crime === 'murder' || crime === 'hitPerson') { if (witnessed) l = Math.max(l + 1, 1); }
  else if (crime === 'copAssault') l = Math.max(l, 2);
  else if (crime === 'copKilled') l = Math.max(l + 1, 2);
  return Math.min(MAX_WANTED, l);
}
export const evadeSeconds = level => [0, 12, 20, 30][clamp(level, 0, MAX_WANTED)];
export const quota = level => [{officers: 0, cars: 2}, {officers: 2, cars: 2}, {officers: 3, cars: 3}, {officers: 5, cars: 5}][clamp(level, 0, MAX_WANTED)];
// People are spread evenly over the map: passers-by over the blocks, the patrol over the quarters of the city.
export const QUARTERS = 4;
export const quarterOf = (i, j) => (i >= BLOCKS / 2 ? 2 : 0) + (j >= BLOCKS / 2 ? 1 : 0);
/** An area with the fewest people; pick is any whole number and chooses among equal ones. */
export function emptiest(counts, pick) {
  const least = Math.min(...counts), all = counts.flatMap((n, k) => n === least ? [k] : []);
  return all.length ? all[pick % all.length] : -1;
}
/** An area with at least gap people more than the emptiest one, or -1. */
export function crowded(counts, gap) {
  const most = Math.max(...counts);
  return counts.length && most - Math.min(...counts) >= gap ? counts.indexOf(most) : -1;
}
export const ARREST_SECONDS = 2.5, ARREST_RADIUS = 2.3;

// ---- what stands in the city -------------------------------------------------------------------

export const SIGNS = ['CITY HOSPITAL', 'POLICE', 'VAULT MAZE']; // the shops have drawn signs, see street.mjs
const TINTS = [[[0.56, 0.48, 0.37], [0.62, 0.57, 0.50], [0.50, 0.36, 0.27]], [[0.16, 0.18, 0.21], [0.10, 0.12, 0.14], [0.23, 0.22, 0.21]], [[0.34, 0.13, 0.08], [0.42, 0.20, 0.12], [0.27, 0.15, 0.11]], [[0.52, 0.51, 0.48], [0.42, 0.43, 0.43], [0.60, 0.56, 0.49]]];
export const FLOOR = 3.4;
const SAND = 0, SLATE = 1, BRICK = 2, CONCRETE = 3;

/** Floors of a house in a block with a letter; share is a random number from 0 to 1. In the quarters of towers every fourth house is a low one with a shop. */
export function floorsFor(block, pick, share) {
  let k = Math.max(0, '#123456'.indexOf(block));
  if (k >= 5 && (pick >>> 8) % 4 === 0) k = 3;
  const from = [3, 2, 3, 5, 9, 17, 26][k], to = [14, 3, 5, 9, 16, 28, 42][k];
  return Math.round(from + (to - from) * share);
}
/** 0 plaster, 1 glass, 2 brick, 3 concrete. */
export function styleFor(floors, pick) { const all = floors > 12 ? map.high : map.low; return 'SGBC'.indexOf(all[(pick >>> 3) % all.length]); }
/** The big hall that fills a block 'B'. */
export function hallOf(i, j) {
  const pick = hash(i * 2, j * 2, 1337);
  return {x: nodeX(node(i, j)) + PITCH / 2, y: nodeY(node(i, j)) + PITCH / 2, sx: 33, sy: 31, signX: i < BLOCKS / 2 ? 1 : -1, signY: j < BLOCKS / 2 ? 1 : -1, pick, floors: 2 + (pick >>> 5) % 2};
}
/** The trees of a map: models of render.mjs. The first list stands in the streets, the second in parks and woods. */
const TREES = [[[0, 1, 2], [0, 1, 2]], [[3, 4, 3], [3, 4, 3]], [[5, 6, 5], [5, 6, 5]], [[5, 6, 5], [7, 8, 7]], [[9, 10, 9], [9, 10, 9]], [[11, 12, 11], [13, 14, 13]]];
/** Where nothing grows: boulders lie where trees would be, and the plants of the streets stand under glass. */
const ROCK = 5;

/** What is solid on a floor of a house: the floor itself, furniture, the stairs that lead on, or the last ceiling. The walls belong to the whole house. */
export function storey(plan, level, inside = House.furniture(plan, level)) {
  const all = [], lift = level * House.STOREY, roof = level >= plan.floors;
  const put = (b, kind, up = lift) => all.push({x0: b.x0 / 100, x1: b.x1 / 100, y0: b.y0 / 100, y1: b.y1 / 100, low: b.z0 + up ? KERB + (b.z0 + up) / 100 : 0, h: KERB + (b.z1 + up) / 100, kind});
  if (level) for (const b of House.slabs(plan, level)) put(b, 'inner', lift - House.STOREY);
  if (roof) for (const b of House.hut(plan)) put(b, 'inner'); else {
    const s = House.stairs(plan, level);
    for (const b of House.rails(s)) put(b, b.z1 === 260 ? 'inner' : 'rail');
    for (const b of House.steps(s, 10)) put(b, 'steps');
    if (level + 1 === House.lowFloors(plan.floors)) for (const b of House.slabs(plan, level + 1, House.WALL, true)) put(b, 'inner'); // where a tower steps back, the ceiling is wider than the floor above it
  }
  for (const p of inside) if (p.what !== House.STAIRS) put(House.space(p), 'inner');
  return all;
}

/** The same city every time. Lists for the picture and solids for walls.mjs. panels: what is drawn on a picture, {kind, k, x, y, z, yaw, w, h}. */
function build() {
  const r = new Rng(1337), rand = (a, b) => a + (b - a) * r.unit();
  // Streets that are closed on this map are ways: {x0, x1, y0, y1, kind}, higher than the street but for the canals. parts: landmarks and containers, see maps.mjs.
  const city = {buildings: [], parks: [], trees: [], items: [], signs: [], panels: [], solids: [], roofs: [], houses: [], ways: [], parts: []};
  const [along, green] = TREES[map.trees];
  const solid = (x, y, sx, sy, h, kind) => city.solids.push({x0: x - sx, x1: x + sx, y0: y - sy, y1: y + sy, h, kind});
  const tree = (x, y, z, size, list = z ? along : green) => {
    city.trees.push({x, y, z, size, turn: r.unit() * 6.28, tone: 0.8 + 0.5 * r.unit(), kind: list[r.range(3)]});
    const wide = map.trees !== ROCK ? 0.18 : list === green ? 0.55 : 0.42;
    solid(x, y, wide * size, wide * size, wide < 0.2 ? 3 : (list === green ? 1.05 : 1.9) * size, 'post');
  };
  /** A tree in a park, a wood or on closed ground. */
  const plant = (x, y, z, size) => { tree(x, y, z, size, green); city.trees[city.trees.length - 1].kind = green[r.range(3)]; };
  const item = (kind, x, y, yaw, z = KERB, size = 1) => city.items.push({kind, x, y, z, yaw, size});
  const panel = (kind, k, x, y, z, yaw, w, h) => { if (k >= 0) city.panels.push({kind, k, x, y, z, yaw, w, h}); };
  const building = (x, y, z, sx, sy, h, style, color, lit, seed, house = null, top = false) => { const base = house?.plan.base; city.buildings.push({x, y, z, sx, sy, h, style, color: base ? hullOf(house.plan, map.beyond === 10) : color, lit, seed: base ? house.plan.pick % 97 + 1 : seed, house, top}); };
  /** A house that can be entered. Its first two floors are always solid, those above only around the player (indoors.mjs). h: its height. */
  const enter = (x, y, sx, sy, h, more) => {
    const plan = {x: x * 100, y: y * 100, sx: sx * 100, sy: sy * 100, signX: 1, signY: 1, pick: 0, floors: 1, hospital: false, station: false, base: map.beyond >= 9, ...more}, house = {plan, x, y, sx, sy, n: city.houses.length, kind: House.kindOf(plan), doors: House.doors(plan), inside: House.furniture(plan), above: House.furniture(plan, 1), stairs: House.stairs(plan), home: null, fronts: []};
    // glass: a front with windows, for bullets and looks (walls.mjs), and one that breaks (breach.mjs). top: the narrow part of a tower.
    const wall = (b, top) => { const s = {x0: b.x0 / 100, x1: b.x1 / 100, y0: b.y0 / 100, y1: b.y1 / 100, low: b.z0 ? KERB + b.z0 / 100 : 0, h: KERB + b.z1 / 100, kind: 'inner', ...(b.side >= 0 ? {glass: {plan, n: house.n, side: b.side, sign: b.sign, top}} : {})}; city.solids.push(s); if (s.glass) house.fronts.push(s); };
    for (const b of [...House.walls(plan, 0, House.WALL, House.STOREY), ...House.shell(plan, House.WALL)]) wall(b, false);
    if (House.lowFloors(plan.floors) < plan.floors) for (const b of House.shell(plan, House.WALL, true)) wall(b, true);
    city.solids.push(...storey(plan, 0, house.inside), ...storey(plan, 1, house.above));
    // The low walls round the roofs. Who jumps gets over them.
    const low = House.lowFloors(plan.floors);
    for (const level of low < plan.floors ? [low, plan.floors] : [low]) for (const b of House.rim(level < plan.floors ? plan : House.partOf(plan, level))) { const z = KERB + level * FLOOR; city.solids.push({x0: b.x0 / 100, x1: b.x1 / 100, y0: b.y0 / 100, y1: b.y1 / 100, low: z + b.z0 / 100, h: z + b.z1 / 100, kind: 'rim'}); }
    // For cars, which ask nobody about heights, the house is one box.
    city.solids.push({x0: x - sx / 2, x1: x + sx / 2, y0: y - sy / 2, y1: y + sy / 2, low: KERB + h - 0.1, h: KERB + h, kind: 'house'});
    for (const d of house.doors) item('doorframe', d.x / 100, d.y / 100, Math.atan2(d.oy, d.ox));
    city.houses.push(house);
    return house;
  };
  /** ring: the size of the part of a tower that goes on above it. There is no machinery then. */
  const roof = (x, y, z, sx, sy, style, ring = null) => {
    for (let k = 0; k < 3; ++k) { rand(-0.28, 0.28); rand(0.8, 1.25); r.range(2); } // what stands there comes from houses.mjs now; the rest of the city stays as it was
    if (style === BRICK) r.unit();
    city.roofs.push({x, y, z, sx, sy, ring});
  };

  /** Shops, posters and billboards of a house. */
  const shops = (x, y, sx, sy, h, ox, oy, pick, floors, house) => {
    // Shop signs over every other window on the two sides to the street, posters in some of the others.
    const hang = (kind, k, side, along, out, z, w, h) => side ? panel(kind, k, x + along, y + oy * (sy / 2 + out), z, oy * Math.PI / 2, w, h) : panel(kind, k, x + ox * (sx / 2 + out), y + along, z, ox > 0 ? 0 : Math.PI, w, h);
    for (const side of [0, 1]) {
      const wide = side ? sx : sy, bays = Math.max(1, Math.round(wide / 4.8)), bay = wide / bays, sign = Math.min(4.4, bay - 0.48);
      for (let q = 0; q < bays; ++q) {
        const along = (q + 0.5) * bay - wide / 2;
        const door = q === House.doorBay(house.plan, side);
        hang('shop', door ? House.doorShop(house.plan, side) : shopAt(pick, side, q), side, along, 0.05, KERB + 3, sign, sign / 8);
        hang('window', door ? -1 : posterAt(pick, side, q), side, along + (q + side & 1 ? 1 : -1) * bay * 0.25, 0.03, KERB + 1.44, 0.99, 1.32);
      }
    }
    // A billboard on the roof of a low house.
    const board = boardAt(pick, floors);
    if (board >= 0) {
      const side = boardSide(pick), w = Math.min(10, (side ? sx : sy) * 0.62), out = -0.9;
      hang('board', board, side, 0, out, KERB + h + 1.4 * w / 10 + w / 4, w, w / 2);
      const p = city.panels[city.panels.length - 1];
      item('billboard', p.x, p.y, p.yaw, KERB + h, w / 10);
      const bottom = KERB + h + 1.28 * w / 10, [a, b] = side ? [w / 2, 0.12] : [0.12, w / 2];
      city.solids.push({x0: p.x - a, x1: p.x + a, y0: p.y - b, y1: p.y + b, low: bottom, h: bottom + w / 2, kind: 'post'}); // nobody on the roof walks through it
    }
  };
  /** A park with a pond, a wood, a square or a yard. */
  const ground = (letter, mx, my, inner) => {
    const half = inner / 2 - 0.45;
    if (letter === 'L') {
      for (let k = 0; k < 26; ++k) {
        const a = k * 2.4 + rand(-0.3, 0.3), d = rand(13.6, 23), x = Math.cos(a) * d, y = Math.sin(a) * d;
        if (Math.abs(x) < half - 1.4 && Math.abs(y) < half - 1.4 && Math.min(Math.abs(x), Math.abs(y)) > 1.9) plant(mx + x, my + y, KERB, rand(0.8, 1.3));
      }
      for (let k = 0; k < 4; ++k) { const a = k * Math.PI / 2, c = Math.cos(a), s = Math.sin(a); item('bench', mx + c * 13.4 - s * 3.2, my + s * 13.4 + c * 3.2, a + Math.PI); }
    } else if (letter === 'W') {
      for (let k = 0; k < 44; ++k) {
        const x = rand(-half + 1, half - 1), y = rand(-half + 1, half - 1);
        if (Math.abs(Math.abs(x) - Math.abs(y)) > 1.6) plant(mx + x, my + y, KERB, rand(0.85, 1.65)); // two ways lead through it from corner to corner
      }
    } else if (letter === 'S') {
      for (const a of [-1, 1]) for (const b of [-1, 1]) {
        item('planter', mx + a * 12.5, my + b * 12.5, 0); solid(mx + a * 12.5, my + b * 12.5, 1.1, 1.1, 0.8, 'kerb');
        plant(mx + a * 12.5, my + b * 5.2, KERB, rand(0.7, 0.9)); plant(mx + a * 5.2, my + b * 12.5, KERB, rand(0.7, 0.9));
        item('lamp', mx + a * 16.5, my + b * 8.8, a > 0 ? Math.PI : 0); solid(mx + a * 16.5, my + b * 8.8, 0.12, 0.12, 3, 'post');
        item('bench', mx + a * 10.2, my + b * 8.6, a > 0 ? Math.PI : 0); item('bench', mx + a * 8.6, my + b * 10.2, b > 0 ? -Math.PI / 2 : Math.PI / 2);
      }
    }
  };

  for (let i = 0; i < BLOCKS; ++i) for (let j = 0; j < BLOCKS; ++j) {
    const x0 = nodeX(node(i, j)) + ROAD / 2, y0 = nodeY(node(i, j)) + ROAD / 2, size = PITCH - ROAD, x1 = x0 + size, y1 = y0 + size, mx = (x0 + x1) / 2, my = (y0 + y1) / 2, inner = size - 2 * WALK, letter = blockAt(i, j), park = isPark(i, j) || letter === 'S';
    const beside = [wayAt(i + 1, j, false), wayAt(i, j + 1, true), wayAt(i, j, false), wayAt(i, j, true)]; // north, east, south, west
    // Lamps, trees and furniture along the four kerbs.
    for (const [q, [cx, cy, ax, ay, ox, oy]] of [[x1, y0, 0, 1, 1, 0], [x1, y1, -1, 0, 0, 1], [x0, y1, 0, -1, -1, 0], [x0, y0, 1, 0, 0, -1]].entries()) {
      const at = (t, d = 0.55) => [cx - ox * d + ax * size * t, cy - oy * d + ay * size * t], yaw = Math.atan2(oy, ox);
      for (const t of [0.22, 0.78]) { const p = at(t); item('lamp', ...p, yaw); solid(...p, 0.12, 0.12, 3, 'post'); }
      for (const t of [0.36, 0.5, 0.64]) if (r.unit() < 0.8 && (beside[q] === STREET || beside[q] === CANAL)) tree(...at(t), KERB, rand(0.62, 0.8)); // paved ways have trees of their own
      item('bin', ...at(0.22 + 1.3 / size), 0);
      if (r.unit() < 0.45) item('hydrant', ...at(0.86), yaw);
      if (r.unit() < 0.2 && beside[q] === STREET) {
        const [x, y] = at(0.71, 0.8);
        item('busstop', x, y, yaw);
        // The light box at its end: a poster on both faces.
        for (const face of [0, 1]) { const out = 1.94 + (face ? 0.092 : -0.092); panel('lit', stopPoster(hash(i * 8 + j, q, 5), face), x + ax * out, y + ay * out, KERB + 1.28, Math.atan2(ay, ax) + (face ? 0 : Math.PI), 1.08, 1.44); }
      }
      if (!park) for (const t of [0.3, 0.7]) if (r.unit() < 0.5) item('bench', ...at(t, WALK + 0.05), yaw);
    }
    if (i === HOSPITAL[0] && j === HOSPITAL[1]) {
      building(mx, my, KERB, 30, 26, 7 * FLOOR, CONCRETE, [0.78, 0.79, 0.78], 0.7, 11, enter(mx, my, 30, 26, 7 * FLOOR, {signY: 0, pick: 11, floors: 7, hospital: true, style: CONCRETE})); roof(mx, my, KERB + 7 * FLOOR, 30, 26, CONCRETE);
      city.signs.push({x: mx + 17.6, y: my, z: KERB + 3.55, yaw: 0, text: 0, size: 0.95});
      item('cross', mx + 15.06, my, 0, KERB + 19.8); item('canopy', mx + 16.2, my, 0, KERB + 3.05);
      continue;
    }
    if (i === STATION[0] && j === STATION[1]) {
      building(mx, my, KERB, 32, 30, 4 * FLOOR, CONCRETE, [0.35, 0.41, 0.5], 0.7, 12, enter(mx, my, 32, 30, 4 * FLOOR, {signX: -1, signY: 0, pick: 12, floors: 4, station: true, style: CONCRETE})); roof(mx, my, KERB + 4 * FLOOR, 32, 30, CONCRETE);
      city.signs.push({x: mx - 16.2, y: my, z: KERB + 4 * FLOOR - 1.2, yaw: Math.PI, text: 1, size: 1.5});
      item('band', mx - 16.06, my, Math.PI, KERB + 4 * FLOOR - 1.2); item('canopy', mx - 17, my, Math.PI, KERB + 3.05);
      continue;
    }
    if (letter === 'L' || letter === 'W' || letter === 'S' || letter === 'Y') { ground(letter, mx, my, inner); continue; }
    if (letter === 'B') {
      const hall = hallOf(i, j), style = styleFor(hall.floors, hall.pick), h = hall.floors * FLOOR, k = rand(0.88, 1.1);
      const house = enter(hall.x, hall.y, hall.sx, hall.sy, h, {signX: hall.signX, signY: hall.signY, pick: hall.pick, floors: hall.floors, style});
      building(hall.x, hall.y, KERB, hall.sx, hall.sy, h, style, map.walls[Math.floor(hall.pick / 7) % 5].map(v => v * k), rand(...map.lit), hall.pick % 97 + 1, house); roof(hall.x, hall.y, KERB + h, hall.sx, hall.sy, style);
      shops(hall.x, hall.y, hall.sx, hall.sy, h, hall.signX, hall.signY, hall.pick, hall.floors, house);
      continue;
    }
    if (park) {
      city.parks.push({x: mx, y: my, size: inner});
      const half = inner / 2 - 0.45;
      for (let t = 2.3; t < half; t += 1.9) for (const s of [-1, 1]) for (const e of [-1, 1]) { item('hedge', mx + s * t, my + e * half, 0); item('hedge', mx + e * half, my + s * t, Math.PI / 2); }
      for (const s of [-1, 1]) for (const e of [-1, 1]) { const mid = (2.0 + half) / 2, l = (half - 1.35) / 2; solid(mx + s * mid, my + e * half, l, 0.3, 0.9, 'kerb'); solid(mx + e * half, my + s * mid, 0.3, l, 0.9, 'kerb'); }
      item('planter', mx, my, Math.PI / 4); solid(mx, my, 1.1, 1.1, 0.8, 'kerb');
      for (let k = 0; k < 4; ++k) { const a = k * Math.PI / 2, c = Math.cos(a), s = Math.sin(a); item('bench', mx + c * 9 - s * 1.85, my + s * 9 + c * 1.85, a - Math.PI / 2); item('bench', mx + c * 13 + s * 1.85, my + s * 13 - c * 1.85, a + Math.PI / 2); }
      for (let k = 0; k < 22; ++k) { const x = rand(2.9, half - 1.6) * (k & 1 ? 1 : -1), y = rand(2.9, half - 1.6) * (k & 2 ? 1 : -1); if (Math.abs(x) + Math.abs(y) > 9) (chosen ? plant : tree)(mx + x, my + y, KERB, rand(0.85, 1.3)); }
      continue;
    }
    // Two by two houses; they are taller in the middle of the city.
    const downtown = Math.max(0, 1 - Math.hypot(mx - CX, my) / 130), lot = inner / 2;
    for (const a of [0, 1]) for (const b of [0, 1]) {
      const sx = lot - 2 * rand(0.5, 1.7), sy = lot - 2 * rand(0.5, 1.7), x = x0 + WALK + lot * (a + 0.5), y = y0 + WALK + lot * (b + 0.5);
      const pick = hash(i * 2 + a, j * 2 + b, 1337), floors = letter === '#' ? clamp(Math.round(rand(3, 14) * (1 + 2.2 * downtown)), 2, 42) : floorsFor(letter, pick, r.unit());
      const style = chosen ? styleFor(floors, pick) : floors > 16 ? (pick % 3 === 0 ? CONCRETE : SLATE) : floors > 9 ? pick % 4 : [SAND, BRICK, CONCRETE][pick % 3], k = rand(0.88, 1.1), color = (chosen ? map.walls[Math.floor(pick / 7) % 5] : TINTS[style][Math.floor(pick / 7) % 3]).map(v => v * k), h = floors * FLOOR, seed = pick % 97 + 1;
      const house = enter(x, y, sx, sy, h, {signX: a ? 1 : -1, signY: b ? 1 : -1, pick, floors, style});
      if (floors > 18) {
        const low = House.lowFloors(floors) * FLOOR, tip = [sx * House.NARROW, sy * House.NARROW];
        building(x, y, KERB, sx, sy, low, style, color, rand(...map.lit), seed, house); roof(x, y, KERB + low, sx, sy, SLATE, tip);
        building(x, y, KERB + low, ...tip, h - low, style, color, rand(...map.lit), seed + 1, house, true); roof(x, y, KERB + h, ...tip, style);
      } else { building(x, y, KERB, sx, sy, h, style, color, rand(...map.lit), seed, house); roof(x, y, KERB + h, sx, sy, style); }
      shops(x, y, sx, sy, h, a ? 1 : -1, b ? 1 : -1, pick, floors, house);
    }
  }
  // Traffic lights stand on the corner to the right of the drivers; the arm reaches over their lane.
  for (let n = 0; n < LINES * LINES; ++n) if (hasSignal(n)) for (let d = 0; d < 4; ++d) if (hasStreet(n, d)) {
    const [dx, dy] = DIR[d], q = ROAD / 2 + 0.7, x = nodeX(n) + dx * q + dy * q, y = nodeY(n) + dy * q - dx * q;
    city.items.push({kind: 'signal', x, y, z: KERB, yaw: Math.atan2(dy, dx), size: 1, node: n, dir: opposite(d)});
    solid(x, y, 0.11, 0.11, 3, 'post');
  }
  // What closed streets are now.
  if (chosen) for (let i = 0; i < LINES; ++i) for (let j = 0; j < LINES; ++j) {
    const x = nodeX(node(i, j)), y = nodeY(node(i, j)), w = ROAD / 2, fill = fillOf(i, j);
    if (fill !== STREET) city.ways.push({x0: x - w, x1: x + w, y0: y - w, y1: y + w, kind: fill});
    for (const north of [true, false]) {
      if ((north ? i : j) >= BLOCKS) continue;
      const kind = wayAt(i, j, north);
      if (kind === STREET) continue;
      // u along the way from this crossing to the next, v across.
      const at = (u, v) => north ? [x + u, y + v] : [x + v, y + u], turn = north ? 0 : Math.PI / 2;
      const put = (u0, u1, v0, v1, k) => { const [a, b] = at(u0, v0), [c, d] = at(u1, v1); city.ways.push({x0: Math.min(a, c), x1: Math.max(a, c), y0: Math.min(b, d), y1: Math.max(b, d), kind: k}); };
      const low = (u, v, su, sv, h, k) => { const [a, b] = at(u, v); solid(a, b, north ? su : sv, north ? sv : su, h, k); };
      const ends = [arms(i, j) > 0, arms(i + (north ? 1 : 0), j + (north ? 0 : 1)) > 0];
      if (kind === CANAL) {
        put(ends[0] ? BRIDGE : w, PITCH - (ends[1] ? BRIDGE : w), -w, w, CANAL);
        // Railings on both banks, with openings between them.
        for (const v of [-w - 0.25, w + 0.25]) for (let u = BRIDGE + 3.1; u < PITCH - BRIDGE - 2; u += 5.3) { item('quayrail', ...at(u, v), turn + (v > 0 ? Math.PI : 0)); low(u, v, 2.1, 0.06, 1, 'rail'); }
        for (const e of [0, 1]) if (ends[e]) { // the bridge, and its wall over the water
          const u = v => e ? PITCH - v : v;
          put(Math.min(u(w), u(BRIDGE)), Math.max(u(w), u(BRIDGE)), -w, w, PAVED);
          const [a, b] = at(u(BRIDGE - 0.2), 0);
          city.parts.push([0, a, b, KERB, north ? 0.4 : 2 * w, north ? 2 * w : 0.4, 0.75, 0, [0.46, 0.42, 0.37], 0, 0], [0, a, b, KERB + 0.75, north ? 0.52 : 2 * w, north ? 2 * w : 0.52, 0.1, 0, [0.56, 0.53, 0.48], 0, 0]);
          low(u(BRIDGE - 0.2), 0, 0.2, w, 0.95, 'kerb');
          for (const v of [-6.4, 6.4]) { item('lamp', ...at(u(BRIDGE - 1.1), v), turn + (v > 0 ? -Math.PI / 2 : Math.PI / 2)); low(u(BRIDGE - 1.1), v, 0.12, 0.12, 3, 'post'); }
        }
        continue;
      }
      put(w, PITCH - w, -w, w, kind);
      for (const e of [0, 1]) if (ends[e]) for (const v of [-4.6, -2.3, 0, 2.3, 4.6]) { const u = e ? PITCH - 7.6 : 7.6; item('bollard', ...at(u, v), 0); low(u, v, 0.11, 0.11, 0.95, 'bollard'); }
      if (kind === LAWN) { for (let k = 0; k < 7; ++k) plant(...at(rand(13, 47), rand(1.4, 5.6) * (k & 1 ? 1 : -1)), KERB, rand(0.85, 1.35)); continue; }
      for (const u of [14, 22, 38, 46]) for (const v of [-3.6, 3.6]) plant(...at(u, v), KERB, rand(0.68, 0.86));
      for (const u of [18, 42]) for (const v of [-3.6, 3.6]) item('bench', ...at(u, v), turn + (v > 0 ? -Math.PI / 2 : Math.PI / 2));
      for (const [u, v] of [[26, -3.6], [34, 3.6]]) { item('lamp', ...at(u, v), turn + (v > 0 ? -Math.PI / 2 : Math.PI / 2)); low(u, v, 0.12, 0.12, 3, 'post'); }
    }
  }
  for (const [shape, x, y, z, sx, sy, sz, turn, color, glow, hard] of map.parts) {
    city.parts.push([shape, x + CX, y, z + KERB, sx, sy, sz, turn, color, glow, hard]);
    if (!hard) continue;
    // Solids do not turn: what does is taken as the square around it.
    const a = turn * Math.PI / 180, c = Math.abs(Math.cos(a)), q = Math.abs(Math.sin(a)), round = shape === 1 ? 0.92 : 1;
    city.solids.push({x0: x + CX - (sx * c + sy * q) / 2 * round, x1: x + CX + (sx * c + sy * q) / 2 * round, y0: y - (sy * c + sx * q) / 2 * round, y1: y + (sy * c + sx * q) / 2 * round, low: z > 0.3 ? KERB + z : 0, h: KERB + z + sz, kind: 'kerb'});
  }
  // Trees in the green belt; the way to the gate stays free.
  for (let k = 0; k < 190; ++k) {
    const out = rand(EDGE + 5, SIDE - 5), along = rand(-EDGE, EDGE);
    if (chosen && map.beyond === 3 && k % 3) continue; // hardly anything grows in the desert
    if (chosen) { if (k % 4 === 3) plant(CX - EDGE - rand(4, 10), along, 0, rand(0.9, 1.3)); else plant(CX + along, k % 2 ? out : -out, 0, rand(0.9, 1.45)); continue; }
    if (k % 4 === 3) tree(CX - EDGE - rand(4, 10), along, 0, rand(0.9, 1.3)); else tree(CX + along, k % 2 ? out : -out, 0, rand(0.9, 1.45));
  }
  return city;
}
export const cityPlan = () => made || (made = build());
