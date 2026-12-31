// Draws a Game with WebGL 2. No library; every surface is calculated except the walls of the maze (wall/, made by Scripts/walls.py).
import {CELL, WALL_HEIGHT, Rng} from './rules.mjs';
import {BLAST, LEVELS, WALLS, WEAPONS} from './data.mjs';
import {BAZOOKA, GRENADE} from './blast.mjs';
import {APRON} from './walls.mjs';
import {ROWS as PANEL_ROWS, rest} from './breach.mjs';
import {ALWAYS, floorAt, homeOf} from './indoors.mjs';
import * as C from './city.mjs';
import * as House from './houses.mjs';
import * as S from './shaders.mjs';
import {boardCell, posterCell, shopCell} from './street.mjs';
import {buildBodies} from './bodies.mjs';
import {buildProps, buildTrims} from './shapes.mjs';
import {BASE} from './base.mjs';
import {rule} from './laws.mjs';
import {DECORS, DECOS, SHAPES, accentsOf, falls, isSmall, paintOf, roundOf, shadeOf, trimsOf} from './trims.mjs';
import {checkLook, dress} from './wardrobe.mjs';
import {MOOD, faceOf, headOf, machineHead, moodOfMachine, moodOfPerson, moodOfPlayer, moodOfSleeper, ownFace, since, sleeperHead} from './faces.mjs';
import {MESHES, Scene, Props, Crowd, ROW, ROWS, GLOWS, made, frame, put, drawPlayer, drawPerson, drawZombie, drawMachine, drawClothes, drawCoin, drawCase, drawThing} from './figures.mjs';

const unit = v => { const l = Math.hypot(...v); return v.map(x => x / l); };
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const SUN = unit([-0.42, -0.5, 0.76]);
const SEA = 1, PEAKS = 2, DESERT = 3, TOWERS = 4, HILLS = 5, VOLCANO = 6, FOREST = 7, BAY = 8, MOON = 9, MARS = 10; // what lies around a map, see Outside in TTMapLogic.h
/** The shore of every map, and a second colour for the leaves of some. */
const SANDS = [[0.46, 0.37, 0.25], [0.70, 0.73, 0.78], [0.10, 0.095, 0.10], [0.60, 0.50, 0.34], [0.42, 0.29, 0.16], [0.42, 0.35, 0.25], [0.46, 0.38, 0.28], [0.40, 0.32, 0.20], [0.20, 0.185, 0.16], [0.12, 0.085, 0.045], [0.05, 0.046, 0.045], [0.185, 0.185, 0.19], [0.36, 0.165, 0.085]];
/** What the boulders of the Moon and of Mars are made of. */
const TYRES = [['wheel', 0.35], ['carWheelTruck', 0.5], ['carWheelBike', 0.31], ['carWheelScooter', 0.23], ['carWheelRover', 0.42]]; // by CARS[].tyre, with the size they are made in
const STONES = {[MOON]: [0.50, 0.50, 0.515], [MARS]: [0.86, 0.41, 0.23]};
const LEAVES = {6: [0.74, 0.47, 0.54], 7: [0.50, 0.30, 0.035]};
const COAST = 46; // so wide is the beach where the sea is on all sides
/** The light of a map as the shaders take it. The first map has the numbers of the browser edition from before there were others; they are a little brighter than those in TTMapLogic.h. */
function lightOf(map, k) {
  const by = (a, b) => a.map((v, i) => v * b[i]), all = (a, f) => a.map(v => v * f), lum = map.ground[0].reduce((a, b) => a + b) / 3, soft = Math.min(1, lum * 2.2), bare = map.beyond >= MOON, more = f => f.map(v => bare ? 1 : v + (1.12 - v) * (k ? soft : 0)); // nothing green in the ground there
  const high = k ? Math.min(62, Math.max(20, map.height * 1.35)) : 49.3, turn = -130.03 + map.turn - 38, a = Math.PI / 180, sun = all(map.sun, map.power);
  return {
    sun: k ? [Math.cos(turn * a) * Math.cos(high * a), Math.sin(turn * a) * Math.cos(high * a), Math.sin(high * a)] : SUN,
    uSunLight: all(sun, 2.3), uSkyLight: by(all(map.horizon.map((v, i) => v + map.zenith[i]), 0.29 * map.sky), [1.0101, 1.0427, 1.0811]),
    uBounce: by(all(sun, 0.5), [0.6, 0.561, 0.5614]).map((v, i) => v + map.snow * 0.16 * map.horizon[i]), uHorizon: map.horizon, uZenith: map.zenith, uHalo: all(by(sun, map.beyond === MARS ? [0.42, 0.80, 1.35] : [1, 0.878, 0.7368]), 0.45), // on Mars the dust makes the light around the sun blue
    uClouds: by(map.horizon, [1 / 0.86, 1 / 0.87, 1 / 0.86]), uWeather: [k ? 1 + (map.haze - 1) * 0.6 : 1, map.snow, map.beyond === DESERT || map.beyond >= MOON ? -0.25 : map.wet, map.night ? 1 : 0], uSpace: map.beyond === MOON ? 1 : map.beyond === MARS ? 2 : 0,
    uGrassA: k ? by(map.ground[0], more([1.5, 1.7, 1.07])) : [0.075, 0.150, 0.030], uGrassB: k ? by(map.ground[1], more([1.43, 1.63, 1.15])) : [0.160, 0.225, 0.055], uGrassC: k ? all(map.ground[2], 1.15) : [0.24, 0.215, 0.10],
    uPavement: map.pavement, uPath: map.path, uSand: SANDS[k]
  };
}
/** A frame that is wide times as wide and high times as high: mountains. */
const vast = (x, y, z, yaw, wide, high) => frame(x, y, z, yaw).map((v, k) => k < 6 ? v * wide : k === 8 ? high : v);
const VISOR = 'wearSpaceVisor';
const SHADOW = 2048, SHADOW_HALF = 36, SHADOW_DEEP = 400, FAR_HALF = 210, FAR_STEP = 14, NEAR = 0.1, FAR = 1700;
const KIND = {wall: 0, paving: 1, apron: 2, grass: 3, dark: 4, trim: 5, land: 6, plain: 7, street: 8, block: 9, sand: 10, sea: 11, top: 12, room: 13, floor: 14, ceiling: 15, way: 16, lawn: 17, water: 18, lava: 19, cut: 20};
const CHUNK = CELL * 8;
/** The light in the houses, by their kind. */
const ROOM_LIGHT = [[1.0, 0.88, 0.70], [1.0, 0.74, 0.48], [0.95, 0.93, 0.88], [0.92, 0.84, 0.68], [0.90, 1.0, 0.98], [0.86, 0.94, 1.05]];
/** How far the things of the street are drawn, and their radius. */
const REACH = {doorframe: [130, 2], shelf: [38, 1.6], island: [38, 1.6], counter: [38, 1.6], table: [38, 1.4], sofa: [38, 1.4], crates: [38, 1.4], plant: [38, 1.2], bed: [38, 1.4], locker: [38, 1.6], ceilinglamp: [46, 1], lamp: [190, 8], bin: [55, 1], hydrant: [70, 1], bollard: [90, 1], busstop: [130, 3], bench: [70, 1.5], quayrail: [110, 2.3], cross: [400, 2], canopy: [300, 6], band: [400, 8], hedge: [110, 1.8], stones: [110, 1.8], planter: [120, 1.5], glassbed: [130, 1.7], signal: [200, 7], billboard: [420, 8], unit: [200, 2], tank: [420, 5], solar: [240, 1.8], seat: [90, 1.4], garden: [170, 1.6], duct: [170, 1.6], skylight: [170, 1.7], mast: [420, 3], pad: [420, 6], hutframe: [150, 2]};

for (const name of Object.keys(BASE)) REACH['base' + name] = REACH[name] || [38, 1.8];

/** How the walls look where they break: the mesh along the edge of a hole, its colour, that of the pieces that fly, and how light the dust is. */
const RUINS = {
  hedge: ['twig', [1, 1, 1], [0.07, 0.13, 0.03], 0], brick: ['jag', [0.44, 0.20, 0.13], [0.40, 0.18, 0.12], 0.42], stone: ['jag', [0.42, 0.40, 0.36], [0.38, 0.36, 0.33], 0.48], steel: ['shard', [0.30, 0.32, 0.34], [0.24, 0.26, 0.28], 0.25],
  obsidian: ['shard', [0.055, 0.045, 0.065], [0.05, 0.04, 0.06], 0.14], plaster: ['jag', [0.60, 0.42, 0.33], [0.62, 0.56, 0.49], 0.62], glass: ['jag', [0.40, 0.41, 0.42], [0.42, 0.44, 0.46], 0.5], concrete: ['jag', [0.44, 0.43, 0.41], [0.42, 0.41, 0.39], 0.55]
};

/** Quads of the maze and the ground, sorted into chunks. */
class Builder {
  constructor() { this.chunks = new Map(); this.parts = new Map(); }
  /** Remembers under a name which quads add() puts into a chunk, so that they can be taken out of the picture later. */
  part(name, place, add) {
    const from = (this.chunks.get(place)?.pos.length || 0) / 12;
    add();
    const chunk = this.chunks.get(place), n = chunk ? chunk.pos.length / 12 - from : 0;
    if (!n) return;
    if (!this.parts.has(name)) this.parts.set(name, []);
    this.parts.get(name).push({chunk, from, n});
  }
  quad(points, n, kind, color, place) {
    const key = place || `${Math.floor(points[0][0] / CHUNK)},${Math.floor(points[0][1] / CHUNK)}`;
    let c = this.chunks.get(key);
    if (!c) this.chunks.set(key, c = {pos: [], more: [], lo: [1e9, 1e9, 1e9], hi: [-1e9, -1e9, -1e9]});
    for (const p of points) {
      c.pos.push(...p);
      c.more.push(n[0], n[1], n[2], kind, ...color);
      for (let k = 0; k < 3; ++k) { c.lo[k] = Math.min(c.lo[k], p[k]); c.hi[k] = Math.max(c.hi[k], p[k]); }
    }
  }
  box(x0, y0, z0, x1, y1, z1, kind, color = [0, 0, 0, 0], place) {
    this.quad([[x0, y0, z1], [x1, y0, z1], [x1, y1, z1], [x0, y1, z1]], [0, 0, 1], kind, color, place);
    if (z0 > 0.5) this.quad([[x0, y0, z0], [x1, y0, z0], [x1, y1, z0], [x0, y1, z0]], [0, 0, -1], kind, color, place);
    for (const [x, s] of [[x0, -1], [x1, 1]]) this.quad([[x, y0, z0], [x, y1, z0], [x, y1, z1], [x, y0, z1]], [s, 0, 0], kind, color, place);
    for (const [y, s] of [[y0, -1], [y1, 1]]) this.quad([[x0, y, z0], [x1, y, z0], [x1, y, z1], [x0, y, z1]], [0, s, 0], kind, color, place);
  }
  /** A piece of a wall that looks along x (side 0) or y (1); its narrow faces are broken. style: what they are made of. */
  piece(x0, y0, z0, x1, y1, z1, side, kind, color, style, place) {
    const torn = [style, 0, 0, 0];
    this.quad([[x0, y0, z1], [x1, y0, z1], [x1, y1, z1], [x0, y1, z1]], [0, 0, 1], KIND.cut, torn, place);
    this.quad([[x0, y0, z0], [x1, y0, z0], [x1, y1, z0], [x0, y1, z0]], [0, 0, -1], KIND.cut, torn, place);
    for (const [x, s] of [[x0, -1], [x1, 1]]) this.quad([[x, y0, z0], [x, y1, z0], [x, y1, z1], [x, y0, z1]], [s, 0, 0], side ? KIND.cut : kind, side ? torn : color, place);
    for (const [y, s] of [[y0, -1], [y1, 1]]) this.quad([[x0, y, z0], [x1, y, z0], [x1, y, z1], [x0, y, z1]], [0, s, 0], side ? kind : KIND.cut, side ? color : torn, place);
  }
}
/** The inner side of a wall of a house, w from House.walls(), around its holes; z: the height of the floor. */
function lining(b, q, w, holes, z, color, place) {
  const s = w.side, mid = s ? q.x : q.y, at = v => (mid + v) / 100;
  for (const r of rest({a0: (s ? w.x0 : w.y0) - mid, a1: (s ? w.x1 : w.y1) - mid, z0: w.z0, z1: w.z1}, holes))
    b.piece(s ? at(r.a0) : w.x0 / 100, s ? w.y0 / 100 : at(r.a0), z + r.z0 / 100, s ? at(r.a1) : w.x1 / 100, s ? w.y1 / 100 : at(r.a1), z + r.z1 / 100, s, KIND.room, color, q.style || 0, place);
}
/** The holes of a front on one floor, heights from that floor. */
const holesOn = (f, level) => f.holes.filter(h => h.level === level).map(h => ({...h, z0: h.z0 - level * House.STOREY, z1: h.z1 - level * House.STOREY}));

const PLAIN = dress(checkLook([], {ranks: {}}));
/** The hands of a street musician at the guitar, as poses in PHOTO: ahead, outwards, up from the shoulder, the same for the elbow, the turn of the hand. */
const strum = time => [[0.24, 0.24 + 0.03 * Math.sin(Math.floor(time / 1.8) * 2.1), -0.29, -0.25, 1, -0.75, -60], [0.25, -0.14, -0.33 + 0.045 * Math.sin(time * 9.5), -0.3, 1, -0.35, 30]];

/** The mesh that stands for one of the other maps in a house on the Moon or on Mars. */
const inBase = (h, name) => h.plan.base && REACH['base' + name] ? 'base' + name : name;

/** One floor of a house: walls, floor and ceiling, and the edge of the opening for the stairs that lead on. broken: its fronts with holes. */
function storey(b, h, level, place, broken = []) {
  const q = h.plan, part = House.partOf(q, level), color = [House.lookOf(q, level), 0, 0, 0], z = floorAt(level), up = z + House.CEILING / 100, next = floorAt(level + 1) + 0.02;
  const flat = (s, z, way, kind) => b.quad([[s.x0 / 100, s.y0 / 100, z], [s.x1 / 100, s.y0 / 100, z], [s.x1 / 100, s.y1 / 100, z], [s.x0 / 100, s.y1 / 100, z]], [0, 0, way], kind, color, place);
  for (const w of House.walls(part, 18, House.WALL, House.CEILING, level ? [] : undefined)) b.part(`l${h.n}:${w.side}:${w.sign}:${level}`, place, () => {
    const holes = broken.filter(f => f.side === w.side && f.sign === w.sign).flatMap(f => holesOn(f, level));
    if (holes.length) lining(b, q, w, holes, z, color, place); else b.box(w.x0 / 100, w.y0 / 100, z + w.z0 / 100, w.x1 / 100, w.y1 / 100, z + w.z1 / 100, KIND.room, color, place);
  });
  for (const s of level ? House.slabs(q, level, 18) : [{x0: q.x - q.sx / 2 + House.WALL, x1: q.x + q.sx / 2 - House.WALL, y0: q.y - q.sy / 2 + House.WALL, y1: q.y + q.sy / 2 - House.WALL}]) flat(s, z + 0.02, 1, KIND.floor);
  for (const s of House.slabs(q, level + 1, 18, true)) flat(s, up, -1, KIND.ceiling);
  const s = House.space(House.stairs(q, level)), [x0, x1, y0, y1] = [s.x0 / 100, s.x1 / 100, s.y0 / 100, s.y1 / 100];
  b.quad([[x0, y0, up], [x1, y0, up], [x1, y0, next], [x0, y0, next]], [0, 1, 0], KIND.ceiling, color, place);
  b.quad([[x0, y1, up], [x1, y1, up], [x1, y1, next], [x0, y1, next]], [0, -1, 0], KIND.ceiling, color, place);
  b.quad([[x0, y0, up], [x0, y1, up], [x0, y1, next], [x0, y0, next]], [1, 0, 0], KIND.ceiling, color, place);
  b.quad([[x1, y0, up], [x1, y1, up], [x1, y1, next], [x1, y0, next]], [-1, 0, 0], KIND.ceiling, color, place);
}
/** What stands on it, and its lamps. The colour of cloth and labels is another in every house. */
function furnish(h, level, inside) {
  const out = [], part = House.partOf(h.plan, level), z = floorAt(level), lamp = z + House.CEILING / 100, tone = [[0.9, 0.35, 0.25], [0.35, 0.6, 0.75], [0.85, 0.65, 0.3], [0.45, 0.6, 0.4], [0.75, 0.72, 0.66], [0.5, 0.4, 0.6]][(h.n + (level < ALWAYS ? 0 : level)) % 6];
  for (const p of inside) if (p.what !== House.STAIRS || p.from === level) out.push({name: inBase(h, House.THINGS[p.what]), row: made(frame(p.x / 100, p.y / 100, z + 0.02, p.turn * Math.PI / 2, 1), tone), x: p.x / 100, y: p.y / 100, z: z + 1, reach: 38, r: p.what === House.STAIRS ? 4.5 : 1.6, room: h, floor: level,
    shade: p.what === House.STAIRS ? null : [p.x / 100, p.y / 100, z + 0.045, p.turn * Math.PI / 2, House.SIZES[p.what][1] / 200, House.SIZES[p.what][0] / 200, roundOf(p.what) / 100, shadeOf(p.what)]});
  for (const a of accentsOf(h.plan, level, inside)) {
    const f = frame(a.x / 100, a.y / 100, z + 0.02 + a.up / 100, a.turn * Math.PI / 2, 1);
    for (let k = 0; k < 3; ++k) { f[k] *= a.deep; f[3 + k] *= a.wide; f[6 + k] *= a.high; }
    out.push({name: inBase(h, DECORS[a.what]), row: made(f, tone), x: a.x / 100, y: a.y / 100, z: z + 1, reach: 38, r: 1.8, room: h, floor: level, hangs: a.side < 0 ? null : {side: a.side, sign: a.sign, a: a.along, up: level * House.STOREY + a.up}});
  }
  for (const a of [-1, 1]) for (const b of [-1, 1]) {
    const x = h.x + a * (part.sx / 200 - 0.3) / 2, y = h.y + b * (part.sy / 200 - 0.3) / 2;
    out.push({name: inBase(h, 'ceilinglamp'), row: made(frame(x, y, lamp, 0, 1)), x, y, z: lamp, reach: REACH.ceilinglamp[0], r: REACH.ceilinglamp[1], room: h, floor: level});
  }
  return out;
}

export class Renderer {
  constructor(canvas) {
    this.canvas = canvas;
    const gl = this.gl = canvas.getContext('webgl2', {antialias: false, alpha: false, depth: false, powerPreference: 'high-performance'});
    if (!gl) throw new Error('This browser or graphics card has no WebGL 2.');
    this.hdr = !!gl.getExtension('EXT_color_buffer_float') || !!gl.getExtension('EXT_color_buffer_half_float');
    this.scale = 1;
    this.fine = this.hdr; // soft shadows, rays of light, reflections; the first thing to go on a slow card
    this.jolt = {at: -9, roll: 0};
    this.slow = 0;
    this.frames = 0;
    this.calm = false;
    this.setup();
  }
  setup() {
    const gl = this.gl;
    this.programs = {
      world: this.program(S.WORLD_VS, S.WORLD_FS), room: this.program(S.WORLD_VS, S.ROOM_FS), thing: this.program(S.THING_VS, S.THING_FS), sky: this.program(S.FULL_VS, S.SKY_FS),
      house: this.program(S.HOUSE_VS, S.HOUSE_FS), glass: this.program(S.HOUSE_VS, S.GLASS_FS), prop: this.program(S.PROP_VS, S.PROP_FS), body: this.program(S.BODY_VS, S.BODY_FS),
      shadowWorld: this.program(S.SHADOW_WORLD_VS, S.SHADOW_FS), shadowThing: this.program(S.SHADOW_THING_VS, S.SHADOW_FS), shadowHouse: this.program(S.SHADOW_HOUSE_VS, S.SHADOW_FS), shadowBody: this.program(S.SHADOW_BODY_VS, S.SHADOW_FS),
      beam: this.program(S.SPRITE_VS, S.BEAM_FS), puff: this.program(S.SPRITE_VS, S.PUFF_FS), shade: this.program(S.SHADE_VS, S.SHADE_FS), name: this.program(S.NAME_VS, S.NAME_FS), panel: this.program(S.PANEL_VS, S.PANEL_FS), weather: this.program(S.WEATHER_VS, S.WEATHER_FS),
      meter: this.program(S.FULL_VS, S.METER_FS), grass: this.program(S.GRASS_VS, S.GRASS_FS), down: this.program(S.FULL_VS, S.DOWN_FS), up: this.program(S.FULL_VS, S.UP_FS), final: this.program(S.FULL_VS, S.FINAL_FS), corners: this.program(S.FULL_VS, S.AO_FS)
    };
    this.lit = ['world', 'room', 'thing', 'house', 'glass', 'prop', 'body', 'sky', 'panel', 'corners', 'grass'].map(k => this.programs[k]);
    this.empty = gl.createVertexArray();
    this.noise = this.makeNoise();
    this.mazeTexture = gl.createTexture();
    this.near = this.shadowTarget();
    this.plain = gl.createSampler(); // reads the depths of the sharp map themselves
    for (const [name, value] of [[gl.TEXTURE_COMPARE_MODE, gl.NONE], [gl.TEXTURE_MIN_FILTER, gl.NEAREST], [gl.TEXTURE_MAG_FILTER, gl.NEAREST], [gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE], [gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE]]) gl.samplerParameteri(this.plain, name, value);
    gl.bindSampler(13, this.plain);
    this.turf = null;
    this.used = null; // how bright the pictures were lately
    this.far = this.shadowTarget();

    this.scene = new Scene();
    this.things = this.batches(Object.entries(MESHES).map(([name, m]) => [name, m, null]), 5);
    const props = buildProps();
    this.props = new Props(Object.keys(props).filter(name => name !== VISOR));
    this.props.clear_ = new Props([VISOR]);
    this.visors = this.batches([[VISOR, props[VISOR], props[VISOR].col]], 4);
    this.propBatches = this.batches(Object.entries(props).filter(([name]) => name !== VISOR).map(([name, m]) => [name, m, m.col]), 4);
    this.frontBatches = [false, true].map(base => this.batches(Object.entries(buildTrims(base)).map(([name, m]) => [name, m, m.col]), 4));
    this.crowd = new Crowd();
    this.bodies = this.makeBodies(buildBodies());
    this.shades = this.makeShades();
    this.houses = this.makeHouses();
    this.holed = this.makeHouses(); // what is left of fronts with holes
    this.names = this.panels = null;
    this.city = null;

    this.sparks = [];
    this.tracers = [];
    this.flashes = [];
    this.marks = []; // of bullets on the walls
    this.blazes = []; // light of explosions
    this.burns = []; // what they leave on the ground
    this.puffs = [];
    this.debris = []; // pieces of walls that fly and lie
    this.ruins = []; // cracks, edges of holes and rubble
    this.world = this.rest = null;
    this.maze = null;
    this.size = '';
  }
  program(vs, fs) {
    const gl = this.gl, p = gl.createProgram();
    for (const [type, text] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) {
      const s = gl.createShader(type);
      gl.shaderSource(s, text);
      gl.compileShader(s);
      gl.attachShader(p, s);
      p.parts = [...(p.parts || []), s];
    }
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS) && !gl.isContextLost()) throw new Error('Shader: ' + p.parts.map(s => gl.getShaderInfoLog(s)).join('\n') + gl.getProgramInfoLog(p));
    const u = {}, units = {uShadowMap: 0, uNoise: 1, uMaze: 2, uImage: 3, uBloom: 4, uShadowFarMap: 5, uBones: 6, uWall: 7, uRelief: 8, uDepth: 9, uShade: 10, uSigns: 11, uPosters: 12, uShadowDeep: 13, uMirror: 14, uUsed: 15, uTurf: 16};
    gl.useProgram(p);
    for (let k = 0, n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS) || 0; k < n; ++k) {
      const name = gl.getActiveUniform(p, k).name.replace('[0]', '');
      u[name] = gl.getUniformLocation(p, name);
      if (name in units) gl.uniform1i(u[name], units[name]);
    }
    return {p, u};
  }
  sampling(filter, wrap, min = filter) {
    const gl = this.gl;
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, min);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, filter);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, wrap);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, wrap);
  }
  bind(slot, texture) { const gl = this.gl; gl.activeTexture(gl.TEXTURE0 + slot); gl.bindTexture(gl.TEXTURE_2D, texture); }
  shadowTarget() {
    const gl = this.gl, map = gl.createTexture(), target = gl.createFramebuffer();
    gl.bindTexture(gl.TEXTURE_2D, map);
    gl.texStorage2D(gl.TEXTURE_2D, 1, gl.DEPTH_COMPONENT24, SHADOW, SHADOW);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_COMPARE_MODE, gl.COMPARE_REF_TO_TEXTURE);
    this.sampling(gl.LINEAR, gl.CLAMP_TO_EDGE);
    gl.bindFramebuffer(gl.FRAMEBUFFER, target);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, map, 0);
    gl.drawBuffers([gl.NONE]);
    gl.readBuffer(gl.NONE);
    return {map, target};
  }

  /** Seamless noise: clouds in red, grain in green, patches in blue. */
  makeNoise() {
    const gl = this.gl, n = 256, rng = new Rng(20261217), out = new Uint8Array(n * n * 4);
    const layer = (cells, octaves) => {
      const sum = new Float32Array(n * n);
      for (let o = 0, c = cells, a = 1; o < octaves && c <= n; ++o, c *= 2, a *= 0.5) {
        const grid = Float32Array.from({length: c * c}, () => rng.unit()), s = c / n;
        for (let y = 0; y < n; ++y) for (let x = 0; x < n; ++x) {
          const i = Math.floor(x * s), j = Math.floor(y * s), u = x * s - i, v = y * s - j, p = u * u * (3 - 2 * u), q = v * v * (3 - 2 * v), i1 = (i + 1) % c, j1 = (j + 1) % c;
          sum[y * n + x] += a * ((grid[j * c + i] * (1 - p) + grid[j * c + i1] * p) * (1 - q) + (grid[j1 * c + i] * (1 - p) + grid[j1 * c + i1] * p) * q);
        }
      }
      let lo = 1e9, hi = -1e9;
      for (const v of sum) { lo = Math.min(lo, v); hi = Math.max(hi, v); }
      return sum.map(v => (v - lo) / (hi - lo) * 255);
    };
    [layer(4, 6), layer(64, 2), layer(12, 4)].forEach((l, k) => l.forEach((v, i) => { out[i * 4 + k] = v; }));
    const t = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, n, n, 0, gl.RGBA, gl.UNSIGNED_BYTE, out);
    gl.generateMipmap(gl.TEXTURE_2D);
    this.sampling(gl.LINEAR, gl.REPEAT, gl.LINEAR_MIPMAP_LINEAR);
    const more = gl.getExtension('EXT_texture_filter_anisotropic');
    if (more) gl.texParameterf(gl.TEXTURE_2D, more.TEXTURE_MAX_ANISOTROPY_EXT, 8);
    return t;
  }

  /** The walls of a tier. Until its picture is there they are concrete. */
  dress(tier) {
    if (this.tier === tier) return;
    this.tier = tier;
    this.dressed = 0;
    const image = new Image();
    image.onload = () => {
      if (this.tier !== tier) return;
      const gl = this.gl, n = image.width, more = gl.getExtension('EXT_texture_filter_anisotropic'), part = document.createElement('canvas');
      part.width = part.height = n;
      // Colour above, relief below.
      this.pictures = [0, 1].map(k => {
        part.getContext('2d').drawImage(image, 0, -k * n);
        const t = this.pictures?.[k] || gl.createTexture();
        gl.activeTexture(gl.TEXTURE0);
        gl.bindTexture(gl.TEXTURE_2D, t);
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, part);
        gl.generateMipmap(gl.TEXTURE_2D);
        this.sampling(gl.LINEAR, gl.REPEAT, gl.LINEAR_MIPMAP_LINEAR);
        if (more) gl.texParameterf(gl.TEXTURE_2D, more.TEXTURE_MAX_ANISOTROPY_EXT, 8);
        return t;
      });
      this.dressed = tier + 1;
    };
    image.src = new URL(`wall/${tier}.jpg`, import.meta.url).href;
  }

  // ---- meshes ----------------------------------------------------------------------------------

  /** A vertex attribute from its own buffer. whole: numbers that stay integers. */
  attribute(place, size, data, {type = this.gl.FLOAT, normal = false, whole = false} = {}) {
    const gl = this.gl;
    gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
    gl.bufferData(gl.ARRAY_BUFFER, data, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(place);
    if (whole) gl.vertexAttribIPointer(place, size, type, 0, 0); else gl.vertexAttribPointer(place, size, type, normal, 0, 0);
  }
  elements(data) { const gl = this.gl; gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, gl.createBuffer()); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, data, gl.STATIC_DRAW); }
  instances(slots) {
    const gl = this.gl, buffer = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
    for (let a = 0; a < slots; ++a) { gl.enableVertexAttribArray(2 + a); gl.vertexAttribPointer(2 + a, 4, gl.FLOAT, false, slots * 16, a * 16); gl.vertexAttribDivisor(2 + a, 1); }
    return buffer;
  }
  /** One buffer of instances for each mesh: list of [name, mesh, colours]. slots: groups of four numbers for an instance. */
  batches(list, slots) {
    const gl = this.gl;
    return Object.fromEntries(list.map(([name, m, colors]) => {
      const vao = gl.createVertexArray();
      gl.bindVertexArray(vao);
      this.attribute(0, 3, new Float32Array(m.pos));
      this.attribute(1, 3, new Float32Array(m.nrm));
      if (colors) this.attribute(6, 4, new Float32Array(colors));
      this.elements(new Uint16Array(m.idx));
      const buffer = this.instances(slots);
      gl.bindVertexArray(null);
      return [name, {vao, buffer, count: m.idx.length, room: 0, n: 0, slots}];
    }));
  }
  upload(lists, batches) {
    const gl = this.gl;
    for (const name in batches) {
      const l = lists[name], b = batches[name];
      b.n = l.n;
      if (!l.n) continue;
      gl.bindBuffer(gl.ARRAY_BUFFER, b.buffer);
      if (b.room < l.data.length) { b.room = l.data.length; gl.bufferData(gl.ARRAY_BUFFER, l.data.byteLength, gl.DYNAMIC_DRAW); }
      gl.bufferSubData(gl.ARRAY_BUFFER, 0, l.data, 0, l.n * b.slots * 4);
    }
  }
  drawBatches(batches) {
    const gl = this.gl;
    for (const name in batches) {
      const b = batches[name];
      if (!b.n) continue;
      gl.bindVertexArray(b.vao);
      gl.drawElementsInstanced(gl.TRIANGLES, b.count, gl.UNSIGNED_SHORT, 0, b.n);
    }
  }
  makeBodies(all) {
    const gl = this.gl, out = {};
    for (const name in all) out[name] = all[name].map(m => {
      const vao = gl.createVertexArray();
      gl.bindVertexArray(vao);
      this.attribute(0, 3, m.pos);
      this.attribute(1, 3, m.nrm);
      this.attribute(2, 2, m.more);
      this.attribute(3, 4, m.bones, {type: gl.UNSIGNED_BYTE, whole: true});
      this.attribute(4, 4, m.weights, {type: gl.UNSIGNED_BYTE, normal: true});
      this.elements(m.idx);
      gl.bindVertexArray(null);
      return {vao, count: m.idx.length};
    });
    this.bones = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, this.bones);
    gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA32F, ROW, ROWS);
    this.sampling(gl.NEAREST, gl.CLAMP_TO_EDGE);
    return out;
  }
  drawBodies(program, shadow) {
    const gl = this.gl, {u} = program;
    for (const g of this.crowd.groups) {
      const metal = g.kind === 'machine';
      gl.uniform1i(u.uFirst, g.first);
      // Bodies and faces in one go; hair and helmets by their cut.
      for (const [mesh, kind] of g.cut === undefined ? metal ? [[g.kind, 1]] : [[g.kind, 0], [g.kind + 'Face', 2]] : [[g.kind + (metal ? 'Head' : 'Hair') + g.cut, metal ? 3 : 2]]) {
        if (!this.bodies[mesh]) continue; // no hair
        const m = this.bodies[mesh][shadow ? 1 : g.far];
        if (!shadow) gl.uniform1i(u.uKind, kind);
        gl.bindVertexArray(m.vao);
        gl.drawElementsInstanced(gl.TRIANGLES, m.count, gl.UNSIGNED_SHORT, 0, g.n);
      }
    }
  }
  makeShades() {
    const gl = this.gl, vao = gl.createVertexArray();
    gl.bindVertexArray(vao);
    const buffer = this.instances(2);
    gl.bindVertexArray(null);
    return {vao, buffer, rows: []};
  }
  /** Soft shadows below what stands in rooms and below people and cars; they multiply what is there already. */
  drawShades(view) {
    const gl = this.gl, {vao, buffer, rows} = this.shades;
    if (!rows.length) return;
    gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(rows.flat()), gl.DYNAMIC_DRAW);
    gl.useProgram(this.programs.shade.p);
    gl.uniformMatrix4fv(this.programs.shade.u.uView, false, view);
    gl.enable(gl.BLEND);
    gl.blendFuncSeparate(gl.ZERO, gl.ONE_MINUS_SRC_ALPHA, gl.ZERO, gl.ONE);
    gl.depthMask(false);
    gl.enable(gl.POLYGON_OFFSET_FILL);
    gl.polygonOffset(-1, -2);
    gl.bindVertexArray(vao);
    gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, rows.length);
    gl.bindVertexArray(this.empty);
    gl.disable(gl.POLYGON_OFFSET_FILL);
    gl.depthMask(true);
    gl.disable(gl.BLEND);
  }
  makeHouses() {
    const gl = this.gl, vao = gl.createVertexArray(), pos = [], nrm = [], idx = [];
    const face = (points, n) => { const at = pos.length / 3; for (const p of points) { pos.push(...p); nrm.push(...n); } idx.push(at, at + 1, at + 2, at, at + 2, at + 3); };
    for (const s of [-1, 1]) { face([[s, -1, 0], [s, 1, 0], [s, 1, 1], [s, -1, 1]], [s, 0, 0]); face([[-1, s, 0], [1, s, 0], [1, s, 1], [-1, s, 1]], [0, s, 0]); }
    face([[-1, -1, 1], [1, -1, 1], [1, 1, 1], [-1, 1, 1]], [0, 0, 1]);
    face([[-1, -1, 0], [1, -1, 0], [1, 1, 0], [-1, 1, 0]], [0, 0, -1]);
    gl.bindVertexArray(vao);
    this.attribute(0, 3, new Float32Array(pos));
    this.attribute(1, 3, new Float32Array(nrm));
    this.elements(new Uint16Array(idx));
    const buffer = this.instances(5);
    gl.bindVertexArray(null);
    return {vao, buffer, count: idx.length, n: 0};
  }
  drawHouses(n = this.houses.n) {
    const gl = this.gl;
    for (const [h, many] of [[this.houses, n], [this.holed, this.holed.n]]) if (many) { gl.bindVertexArray(h.vao); gl.drawElementsInstanced(gl.TRIANGLES, h.count, gl.UNSIGNED_SHORT, 0, many); }
  }
  /** Signs, posters and billboards with their two pictures. They hang there as soon as both have arrived. */
  makePanels(old) {
    const gl = this.gl, vao = gl.createVertexArray(), list = C.cityPlan().panels, out = {vao, n: list.length, slots: 12, pictures: old ? old.pictures : []};
    if (old) { gl.deleteVertexArray(old.vao); gl.deleteBuffer(old.buffer); }
    // How much of its own light: only the boxes at the bus stops are lit from inside.
    const KINDS = {shop: [shopCell, 0, 0.22], board: [boardCell, 0, 0.18], window: [posterCell, 1, 0.10], lit: [posterCell, 1, 0.75]};
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, out.buffer = this.instances(3));
    gl.bufferData(gl.ARRAY_BUFFER, out.data = new Float32Array(list.flatMap(p => { const [cell, picture, light] = KINDS[p.kind]; return [p.x, p.y, p.z, p.yaw, p.w / 2, p.h / 2, picture, light, ...cell(p.k)]; })), gl.STATIC_DRAW);
    gl.bindVertexArray(null);
    if (old) return out;
    ['signs', 'posters'].forEach((name, k) => {
      const image = new Image();
      image.onload = () => {
        const more = gl.getExtension('EXT_texture_filter_anisotropic'), t = gl.createTexture();
        gl.activeTexture(gl.TEXTURE0);
        gl.bindTexture(gl.TEXTURE_2D, t);
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, image);
        gl.generateMipmap(gl.TEXTURE_2D);
        this.sampling(gl.LINEAR, gl.CLAMP_TO_EDGE, gl.LINEAR_MIPMAP_LINEAR);
        if (more) gl.texParameterf(gl.TEXTURE_2D, more.TEXTURE_MAX_ANISOTROPY_EXT, 8);
        out.pictures[k] = t;
      };
      image.src = new URL(`pic/${name}.jpg`, import.meta.url).href;
    });
    return out;
  }
  drawPanels() {
    const gl = this.gl, {vao, n, pictures} = this.panels;
    if (!pictures[0] || !pictures[1]) return;
    gl.useProgram(this.programs.panel.p);
    this.bind(11, pictures[0]);
    this.bind(12, pictures[1]);
    gl.bindVertexArray(vao);
    gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, n);
  }
  /** The names of the public buildings on one picture, and where they hang. */
  makeNames(old) {
    if (old) { this.gl.deleteVertexArray(old.vao); this.gl.deleteBuffer(old.buffer); this.gl.deleteTexture(old.texture); }
    const gl = this.gl, c = document.createElement('canvas'), rows = C.SIGNS.length, high = 48;
    c.width = 1024; c.height = rows * high;
    const g = c.getContext('2d');
    g.font = '700 38px Roboto, Arial, sans-serif';
    g.textAlign = 'center';
    g.textBaseline = 'middle';
    const wide = C.SIGNS.map((text, k) => { g.fillStyle = text === 'VAULT MAZE' ? '#ffb347' : '#f4f0e4'; g.fillText(text, 512, (k + 0.54) * high); return Math.min(1, (g.measureText(text).width + 8) / 1024); });
    const t = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, c);
    gl.generateMipmap(gl.TEXTURE_2D);
    this.sampling(gl.LINEAR, gl.CLAMP_TO_EDGE, gl.LINEAR_MIPMAP_LINEAR);
    const list = [...C.cityPlan().signs, {x: -0.46, y: 0, z: 4.32, yaw: Math.PI, text: rows - 1, size: 0.6}], data = new Float32Array(list.flatMap(s => {
      const half = s.size * high / 38 * 0.62;
      return [s.x, s.y, s.z, s.yaw, half * 1024 / high * wide[s.text], half, s.text, wide[s.text]];
    }));
    const vao = gl.createVertexArray();
    gl.bindVertexArray(vao);
    const buffer = this.instances(2);
    gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
    gl.bufferData(gl.ARRAY_BUFFER, data, gl.STATIC_DRAW);
    gl.bindVertexArray(null);
    return {texture: t, vao, buffer, data, slots: 8, n: list.length, rows};
  }

  // ---- the place -------------------------------------------------------------------------------

  /** Another map was chosen: other signs, trees and lamps, other light. */
  setCity() {
    this.city = C.cityPlan();
    const k = C.mapNumber(), map = C.mapNow(), base = [0.085, 0.135, 0.042];
    this.light = lightOf(map, k);
    this.leaves = [map.leaf, LEAVES[k] || map.leaf].map(l => l.map((v, i) => k ? v / base[i] : 1));
    this.names = this.makeNames(this.names);
    this.panels = this.makePanels(this.panels);
    this.fixed = this.cityItems();
    this.trimBatches = this.frontBatches[map.beyond >= MOON ? 1 : 0];
  }

  /** Everything that stands still in the city: {name, row, x, y, z, reach, r}. */
  cityItems() {
    const out = [], plan = C.cityPlan();
    const item = (name, x, y, z, yaw, size = 1) => out.push({name, row: made(frame(x, y, z, yaw, size)), x, y, z, reach: REACH[name][0], r: REACH[name][1] * size});
    const under = C.mapNow().beyond >= MOON ? {hedge: 'stones', planter: 'glassbed', doorframe: 'basedoorframe'} : {}; // nothing grows in the open there
    for (const i of plan.items) {
      item(under[i.kind] || i.kind, i.x, i.y, i.z, i.yaw, i.size);
      if (i.kind === 'signal') out[out.length - 1].light = i;
    }
    for (const h of plan.houses) {
      for (const [level, inside] of [h.inside, h.above].entries()) out.push(...furnish(h, level, inside));
      // The roof: seen from the street, from other roofs and by whoever has climbed up there.
      const q = h.plan, z = floorAt(q.floors), part = House.partOf(q, q.floors), way = House.stairs(q, q.floors - 1), top = House.top(way), foot = House.foot(way), tone = [[0.9, 0.35, 0.25], [0.35, 0.6, 0.75], [0.85, 0.65, 0.3], [0.45, 0.6, 0.4]][h.n % 4];
      for (const p of House.furniture(q, q.floors)) if (p.what !== House.STAIRS) { const name = House.THINGS[p.what], [reach, r] = REACH[name][0] > 60 ? REACH[name] : [90, 1.5]; out.push({name: inBase(h, name === 'table' && q.base ? 'rooftable' : name), row: made(frame(p.x / 100, p.y / 100, z, p.turn * Math.PI / 2, 1), tone), x: p.x / 100, y: p.y / 100, z: z + (name === 'mast' || name === 'tank' ? 2 : 0.6), reach, r}); }
      const yaw = Math.atan2(top[1] - foot[1], top[0] - foot[0]), l = Math.hypot(top[0] - foot[0], top[1] - foot[1]), out1 = House.HALF_LONG / 100 + 0.06;
      item(inBase(h, 'hutframe'), way.x / 100 + (top[0] - foot[0]) / l * out1, way.y / 100 + (top[1] - foot[1]) / l * out1, z, yaw);
      if (House.roofOf(q) === House.LANDING) item('pad', h.x, h.y, z + 0.004, h.n % 2 * Math.PI / 2, Math.min(1, part.sx / 1700, part.sy / 1700));
    }
    for (const t of plan.trees) out.push(this.tree(t));
    return out;
  }
  tree(t) {
    const q = (t.turn * 7.3) % 1, leaf = t.kind > 12 ? STONES[C.mapNow().beyond] || [0.6, 0.58, 0.55] : t.kind > 10 ? [1, 1, 1] : this.leaves[0].map((v, k) => v + (this.leaves[1][k] - v) * q);
    return {name: 'tree' + t.kind, simple: 'far' + t.kind, row: made(frame(t.x, t.y, t.z, t.turn, t.size), [t.tone * leaf[0], (0.92 + 0.1 * t.tone) * leaf[1], 0.95 * leaf[2]]), x: t.x, y: t.y, z: t.z + 3.4 * t.size, reach: 520, r: 4 * t.size, tree: true};
  }

  /** Where the ground is a lawn, in squares of half a metre: the same as grass and paths in WORLD_FS. */
  sow([x0, y0, x1, y1]) {
    const gl = this.gl, w = Math.ceil((x1 - x0) * 2), h = Math.ceil((y1 - y0) * 2), turf = new Uint8Array(w * h);
    const lay = (a0, b0, a1, b1, high, grows) => {
      const i0 = Math.max(0, Math.ceil((a0 - x0) * 2)), i1 = Math.min(w, Math.floor((a1 - x0) * 2)), j0 = Math.max(0, Math.ceil((b0 - y0) * 2)), j1 = Math.min(h, Math.floor((b1 - y0) * 2));
      for (let j = j0; j < j1; ++j) {
        if (!grows) { if (i1 > i0) turf.fill(high, j * w + i0, j * w + i1); continue; }
        for (let i = i0; i < i1; ++i) if (grows(Math.abs(x0 + (i + 0.5) / 2 - (a0 + a1) / 2), Math.abs(y0 + (j + 0.5) / 2 - (b0 + b1) / 2))) turf[j * w + i] = high;
      }
    };
    for (const l of this.lawns) lay(...l, 1);
    for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) {
      const what = '.PLW'.indexOf(C.blockAt(i, j)), x = C.nodeX(C.node(i, j)) + C.PITCH / 2, y = C.nodeY(C.node(i, j)) + C.PITCH / 2;
      if (what < 1) continue;
      lay(x - 19, y - 19, x + 19, y + 19, 2, (a, b) => {
        const r = Math.hypot(a, b);
        return what === 1 ? Math.min(a, b) > 1.6 && a + b > 5.7 : what === 2 ? r > 14.5 && Math.min(a, b) > 1.6 : Math.abs(a - b) > 1.6;
      });
    }
    for (const q of C.cityPlan().ways) if (q.kind === C.LAWN) {
      const dx = q.x1 - q.x0, dy = q.y1 - q.y0, run = dx > dy + 1 ? 0 : dy > dx + 1 ? 1 : dx < 13 ? 0 : dy < 13 ? 1 : 2;
      if (run < 2) lay(q.x0, q.y0, q.x1, q.y1, 2, (a, b) => (run ? a : b) > 1.45);
    }
    this.turf ||= {texture: gl.createTexture()};
    Object.assign(this.turf, {at: [x0, y0], w, h, map: turf});
    gl.bindTexture(gl.TEXTURE_2D, this.turf.texture);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.R8UI, w, h, 0, gl.RED_INTEGER, gl.UNSIGNED_BYTE, turf);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
    this.sampling(gl.NEAREST, gl.CLAMP_TO_EDGE);
  }
  /** Is there a lawn within reach? One look every two metres is enough. */
  green(eye, reach) {
    const {at, w, h, map} = this.turf;
    for (let y = -reach; y <= reach; y += 2) for (let x = -reach; x <= reach; x += 2) {
      const i = Math.floor((eye[0] + x - at[0]) * 2), j = Math.floor((eye[1] + y - at[1]) * 2);
      if (i >= 0 && j >= 0 && i < w && j < h && map[j * w + i]) return true;
    }
    return false;
  }

  setMaze(game) {
    const gl = this.gl, maze = game.maze, b = new Builder(), half = maze.size * CELL / 2, far = maze.size * CELL, north = game.walls.north, side = C.SIDE;
    this.maze = maze;
    this.dress(Math.floor(game.level * WALLS.length / LEVELS.length));
    gl.bindTexture(gl.TEXTURE_2D, this.mazeTexture);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.R8UI, maze.size, maze.size, 0, gl.RED_INTEGER, gl.UNSIGNED_BYTE, maze.open);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
    this.sampling(gl.NEAREST, gl.CLAMP_TO_EDGE);

    for (const w of game.walls.list) {
      if (w.maze) { const place = `${Math.floor(w.maze.x / CHUNK)},${Math.floor(w.maze.y / CHUNK)}`; b.part(`m${w.maze.c}:${w.maze.d}`, place, () => this.mazeWall(b, w, place, false)); continue; }
      if (w.kind === 'barrier') { // of concrete, wider at its foot, with a line of light
        const x = w.x1 - w.x0 < w.y1 - w.y0 ? 0.1 : 0, y = 0.1 - x;
        b.box(w.x0, w.y0, 0, w.x1, w.y1, 0.34, KIND.plain);
        b.box(w.x0 + x, w.y0 + y, 0.34, w.x1 - x, w.y1 - y, w.h, KIND.plain);
        b.box(w.x0 + x - 0.012, w.y0 + y - 0.012, w.h - 0.2, w.x1 - x + 0.012, w.y1 - y + 0.012, w.h - 0.14, KIND.trim);
        continue;
      }
      if (w.kind === 'bollard') { b.box(w.x0, w.y0, 0, w.x1, w.y1, w.h, KIND.dark); b.box(w.x0 - 0.01, w.y0 - 0.01, w.h - 0.16, w.x1 + 0.01, w.y1 + 0.01, w.h - 0.1, KIND.trim); continue; }
      b.box(w.x0, w.y0, 0, w.x1, w.y1, w.h, w.kind === 'kerb' ? KIND.plain : KIND.wall);
      if (w.kind === 'kerb') { b.box(w.x0 - 0.04, w.y0 - 0.04, w.h, w.x1 + 0.04, w.y1 + 0.04, w.h + 0.07, KIND.plain); continue; }
      b.box(w.x0 - 0.03, w.y0 - 0.03, w.h, w.x1 + 0.03, w.y1 + 0.03, w.h + 0.09, KIND.top);
      const z = w.kind === 'pillar' ? WALL_HEIGHT + 0.9 : 3.83;
      b.box(w.x0 - 0.014, w.y0 - 0.014, z, w.x1 + 0.014, w.y1 + 0.014, z + 0.055, KIND.trim);
    }
    // The beam over the gate.
    b.box(-0.42, -2.1, 3.55, 0.42, 2.1, 5.0, KIND.plain);
    b.box(-0.45, -2.1, 5.0, 0.45, 2.1, 5.09, KIND.dark);
    b.box(-0.44, -2.1, 3.55, 0.44, 2.1, 3.6, KIND.trim);
    const lawns = [], A = APRON, flat = (x0, y0, x1, y1, z, kind, place = 'ground') => { if (kind === KIND.grass) lawns.push([x0, y0, x1, y1]); if (x1 > x0 && y1 > y0) b.quad([[x0, y0, z], [x1, y0, z], [x1, y1, z], [x0, y1, z]], [0, 0, 1], kind, [0, 0, 0, 0], place); };
    flat(0, -half, far, half, 0, KIND.paving);
    flat(A.x0, -A.y, 0, A.y, 0, KIND.apron);
    flat(A.x0, A.y, 0, side, 0, KIND.grass); flat(A.x0, -side, 0, -A.y, 0, KIND.grass);
    flat(0, half, north, side, 0, KIND.grass); flat(0, -side, north, -half, 0, KIND.grass); flat(far, -half, north, half, 0, KIND.grass);
    // The city: streets, and the blocks a kerb higher.
    const south = C.CX - C.EDGE, top = C.CX + C.EDGE;
    flat(south, -C.EDGE, top, C.EDGE, 0, KIND.street, 'streets');
    for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) {
      const x = C.nodeX(C.node(i, j)) + C.ROAD / 2, y = C.nodeY(C.node(i, j)) + C.ROAD / 2, w = C.PITCH - C.ROAD;
      b.box(x, y, 0, x + w, y + w, C.KERB, KIND.block, [Math.max(0, '.PLWSY'.indexOf(C.blockAt(i, j))), 0, 0, 0], `b${i >> 1},${j >> 1}`);
    }
    // Streets without cars.
    for (const w of C.cityPlan().ways) {
      const place = 'way' + Math.floor(w.x0 / 120) + ',' + Math.floor(w.y0 / 120), run = w.x1 - w.x0 > w.y1 - w.y0 + 1 ? 0 : w.y1 - w.y0 > w.x1 - w.x0 + 1 ? 1 : w.x1 - w.x0 < 13 ? 0 : w.y1 - w.y0 < 13 ? 1 : 2;
      if (w.kind === C.CANAL) flat(w.x0, w.y0, w.x1, w.y1, 0.045, KIND.water, place);
      else b.box(w.x0, w.y0, 0, w.x1, w.y1, C.KERB, w.kind === C.LAWN ? KIND.lawn : KIND.way, [run, 0, 0, 0], place);
    }
    // The first two floors of all houses. Those above are made around the player.
    this.lawns = lawns; // see sow()
    for (const h of C.cityPlan().houses) {
      const name = 'house' + h.n;
      for (let level = 0; level < ALWAYS; ++level) storey(b, h, level, name);
      Object.assign(b.chunks.get(name), {house: h, level: 0});
    }
    flat(south, C.EDGE, top, side, 0, KIND.grass); flat(south, -side, top, -C.EDGE, 0, KIND.grass);
    const number = C.mapNumber(), around = C.mapNow().beyond, ocean = around === SEA || around === BAY, space = around >= MOON, dry = space || around === DESERT || around === FOREST || around === VOLCANO || around === PEAKS;
    const reach = ocean ? COAST : 400;
    if (ocean) flat(south - 11, -side, south, side, -0.005, KIND.grass); else flat(south - 11, -side - 400, south, side + 400, -0.005, KIND.grass);
    // Beach and sea in the south, land in the other directions.
    const shore = C.SOUTH + 1;
    const down = [0, 0, 0, 0], bank = points => b.quad(points, [0, 0, 1], KIND.sand, down, 'beach');
    this.light.uCoast = ocean ? [shore, north + COAST, -side - COAST, side + COAST] : [0, 0, 0, 0];
    if (ocean) { // an island
      const e = side + COAST, n = north + COAST;
      flat(shore, -e, south - 11, e, -0.01, KIND.sand, 'beach'); flat(north, -e, n, e, -0.01, KIND.sand, 'beach');
      for (const s of [-1, 1]) {
        flat(south - 11, Math.min(s * side, s * e), north, Math.max(s * side, s * e), -0.01, KIND.sand, 'beach');
        bank([[shore, s * e, -0.01], [n, s * e, -0.01], [n + 34, s * (e + 34), -3], [shore - 34, s * (e + 34), -3]]);
      }
      bank([[n, -e, -0.01], [n, e, -0.01], [n + 34, e + 34, -3], [n + 34, -e - 34, -3]]);
      bank([[shore - 34, -e - 34, -3], [shore, -e, -0.01], [shore, e, -0.01], [shore - 34, e + 34, -3]]);
      flat(-2600, -2200, north + 2200, 2200, -0.45, KIND.sea, 'sea');
    } else if (dry) { // no sea at all: a frozen lake, stones with fire in them, or more of the same land
      flat(shore, -1700, south - 11, 1700, -0.01, KIND.sand, 'beach');
      flat(shore - 1500, -1700, shore, 1700, -0.02, around === PEAKS ? KIND.water : around === VOLCANO ? KIND.lava : KIND.land, 'sea');
    } else {
    flat(shore, -1500, south - 11, 1500, -0.01, KIND.sand, 'beach');
    b.quad([[shore - 34, -1500, -3], [shore, -1500, -0.01], [shore, 1500, -0.01], [shore - 34, 1500, -3]], [0, 0, 1], KIND.sand, [0, 0, 0, 0], 'beach');
    flat(-2600, -2200, shore + 2, 2200, -0.45, KIND.sea, 'sea');
    }
    if (!ocean) flat(north, -1700, north + 1500, 1700, -0.08, KIND.land, 'land');
    if (!ocean) { flat(south - 11, side, north, 1700, -0.08, KIND.land, 'land'); flat(south - 11, -1700, north, -side, -0.08, KIND.land, 'land'); }

    this.world = this.solid(b, this.world);
    this.sow([south - 11, -side, Math.max(north, far), side]);

    // Houses of the city, then a ring of villages and towers in the haze.
    this.fronts = new Map(); // the rows of the walls of every front, and the walls in cm
    const houses = [], r = new Rng(77), rand = (a, z) => a + (z - a) * r.unit(), put1 = (x, y, z, h, sx, sy, style, seed, color, share, low = [-1, -1, 0], high = [1, 1, 1]) => houses.push(x, y, z, h, sx, sy, style, seed, ...color, share, ...low, 0, ...high, 0);
    for (const h of C.cityPlan().buildings) {
      const part = (low, high) => put1(h.x, h.y, h.z, h.h, h.sx, h.sy, h.style, h.seed, h.color, h.lit, low, high);
      // They are hollow, only walls with holes for the doors, but look as if they were whole.
      const q = h.house.plan, lift = h.z - C.KERB;
      for (const b of [...(h.top ? [] : House.walls(q, 0, 18, House.STOREY)), ...House.shell(q, 18, h.top)]) {
        if (b.side >= 0) { const name = `f${h.house.n}:${b.side}:${b.sign}:${h.top ? 1 : 0}`; if (!this.fronts.has(name)) this.fronts.set(name, []); this.fronts.get(name).push({row: houses.length / 20, b, h, q, lift}); }
        part([(b.x0 - q.x) / h.sx / 50, (b.y0 - q.y) / h.sy / 50, (b.z0 / 100 - lift) / h.h], [(b.x1 - q.x) / h.sx / 50, (b.y1 - q.y) / h.sy / 50, (b.z1 / 100 - lift) / h.h]);
      }
    }
    this.makeTrims();
    // Round every roof runs a low wall with a coping of stone; a cornice below it closes the front. The house over the stairs has the colour of the building.
    for (const h of C.cityPlan().houses) {
      const q = h.plan, low = House.lowFloors(q.floors), {color, style} = C.cityPlan().buildings.find(b => b.house === h) || {color: [0.3, 0.29, 0.27], style: 0}, stone = q.base ? [0.33, 0.34, 0.36] : style === 1 || style === 3 ? color.map(v => v * 0.55 + 0.06) : [0.50, 0.48, 0.44];
      const block = (b, z, tone, grow = 0) => put1((b.x0 + b.x1) / 200, (b.y0 + b.y1) / 200, z + b.z0 / 100, (b.z1 - b.z0) / 100, (b.x1 - b.x0) / 100 + 2 * grow, (b.y1 - b.y0) / 100 + 2 * grow, 4, 0, tone, 0);
      for (const level of low < q.floors ? [low, q.floors] : [low]) for (const b of House.rim(level < q.floors ? q : House.partOf(q, level))) {
        const z = floorAt(level);
        block(b, z, color.map(v => v * 0.92));
        block({...b, z0: b.z1 - 7, z1: b.z1 + 1}, z, stone, 0.05);
        block({...b, z0: -26, z1: -10}, z, stone, 0.09);
      }
      for (const [k, b] of House.hut(q).entries()) block(b, floorAt(q.floors), k < 3 ? color.map(v => v * 0.85 + 0.02) : stone);
    }
    const close = houses.length / 20, woods = [];
    const free = (x, y, m) => x > north + m || Math.abs(y) > side + m;
    const vista = []; // mountains and hills
    if (number) this.outside(around, {rand, r, north, side, south, shore, free, put1, woods, vista});
    else for (let k = 0; k < 260; ++k) {
      const a = rand(-1.955, 1.955), d = rand(520, 940), x0 = Math.cos(a) * d, y = Math.sin(a) * d, x = x0 + C.CX + (x0 + C.CX < north + 60 && Math.abs(y) < side + 60 ? north + 60 - C.CX : Math.max(0, x0) * (north - C.CX - C.EDGE) / d * 0.6), shade = rand(0.28, 0.52);
      if (free(x, y, 40)) put1(x, y, -0.1, Math.round(rand(1, 2.6) ** 2 * 26 / C.FLOOR) * C.FLOOR, rand(18, 42), rand(18, 42), r.range(4), k % 97, [shade, shade * 0.97, shade * 0.93], 0.25);
    }
    if (!number) for (let k = 0; k < 420; ++k) {
      const x = rand(south, north + 300), y = rand(-side - 320, side + 320);
      if (!free(x, y, 14)) continue;
      if (k % 3) { woods.push({x, y, z: -0.1, size: rand(1.1, 1.9), turn: rand(0, 6), tone: rand(0.75, 1.15), kind: r.range(3)}); continue; }
      const tone = [[0.60, 0.56, 0.50], [0.42, 0.22, 0.15], [0.66, 0.64, 0.60]][r.range(3)], sx = rand(8, 13), sy = rand(8, 13), h = C.FLOOR * (1 + r.range(2)) + 2.6;
      put1(x, y, -0.2, h, sx, sy, r.range(2) * 2, k % 97, tone, 0.2);
      put1(x, y, h - 0.2, 0.9, sx + 0.9, sy + 0.9, 4, 0, [0.26, 0.11, 0.08], 0);
    }
    gl.bindBuffer(gl.ARRAY_BUFFER, this.houses.buffer);
    gl.bufferData(gl.ARRAY_BUFFER, this.houseRows = new Float32Array(houses), gl.STATIC_DRAW);
    this.gone = new Set();
    this.cut = null; // everything is whole in these meshes
    this.houses.n = houses.length / 20;
    this.houses.close = close;

    const shrub = space ? STONES[around] : around === DESERT ? [3.4, 1.5, 2.2] : around === VOLCANO ? [1.1, 0.42, 1.2] : [1, 1, 1];
    const hedge = (x, y, yaw) => ({name: space ? 'stones' : 'hedge', row: made(frame(x, y, 0, yaw, 1.5), shrub), x, y, z: 0, reach: REACH.hedge[0], r: 2.7}), hedges = [];
    for (const s of [-1, 1]) for (let x = south - 9; x < north; x += 2.9) hedges.push(hedge(x, s * (side - 0.6), Math.PI / 2));
    for (let y = -side + 1; y < side; y += 2.9) hedges.push(hedge(north - 0.6, y, 0));
    this.items = [...this.fixed, ...hedges, ...game.walls.trees.map(t => this.tree(space ? {...t, kind: 13 + t.kind % 2, size: t.size * 0.45} : t)), ...woods.map(t => this.tree(t)), ...vista];
    this.farPlace = null;
  }

  /** A wall of the maze, or a piece of one: with the cover on its top and the line of light where it reaches that high. */
  mazeWall(b, w, place, torn) {
    const none = [0, 0, 0, 0], low = w.low || 0, x = w.maze.side ? 0 : 0.03, y = w.maze.side ? 0.03 : 0;
    b.box(w.x0, w.y0, low, w.x1, w.y1, w.h, KIND.wall, none, place);
    if (w.h > WALL_HEIGHT - 0.01) b.box(w.x0 - (torn ? x : 0.03), w.y0 - (torn ? y : 0.03), w.h, w.x1 + (torn ? x : 0.03), w.y1 + (torn ? y : 0.03), w.h + 0.09, KIND.top, none, place);
    if (low < 3.83 && w.h > 3.885) b.box(w.x0 - (torn ? x / 2 : 0.014), w.y0 - (torn ? y / 2 : 0.014), 3.83, w.x1 + (torn ? x / 2 : 0.014), w.y1 + (torn ? y / 2 : 0.014), 3.885, KIND.trim, none, place);
  }

  /** What one sees beyond the edge of another map. */
  outside(kind, {rand, r, north, side, south, shore, free, put1, woods, vista}) {
    const midX = (north + shore) / 2, X = (north - shore) / 2;
    /** A place outside: a from 0 to 1 once around the city, out metres away from its edge. */
    const around = (a, out) => { const t = a * 2 * Math.PI, c = Math.cos(t), s = Math.sin(t), q = 1 / Math.max(Math.abs(c) / X, Math.abs(s) / side); return [midX + c * (q + out), s * (q + out)]; };
    const big = (name, x, y, wide, high, tint, sink = 0.06) => vista.push({name, row: made(vast(x, y, -high * sink, rand(0, 6.28), wide, high), tint), x, y, z: high * 0.4, reach: 1700, r: Math.max(wide, high)});
    const wood = (n, from, to, small, large) => { for (let k = 0; k < n; ++k) { const [x, y] = around(rand(0, 1), from + (to - from) * r.unit() ** 1.4); if (x > shore + 2.5 || kind === DESERT || kind === FOREST || kind >= MOON) woods.push({x, y, z: -0.1, size: rand(small, large), turn: rand(0, 6), tone: rand(0.7, 1.15), kind: [[0, 1, 2], [3, 4, 3], [5, 6, 5], [7, 8, 7], [9, 10, 9], [13, 14, 13]][C.mapNow().trees][r.range(3)]}); } };
    const lit = C.mapNow().night ? 0.6 : 0.25, walls = C.mapNow().walls;
    const towers = (n, from, to, least, most, seaside) => { for (let k = 0; k < n; ++k) { const [x, y] = around(seaside ? rand(-0.36, 0.36) : rand(0, 1), rand(from, to)), w = walls[r.range(5)], f = rand(0.7, 1.05); put1(x, y, -0.1, Math.round(rand(least, most) / C.FLOOR) * C.FLOOR, rand(18, 40), rand(18, 40), r.range(4), k % 97, w.map(v => v * f), lit); } };
    const huts = n => { for (let k = 0; k < n; ++k) {
      const [x, y] = around(rand(-0.35, 0.35), rand(20, 300)), sx = rand(8, 13), sy = rand(8, 13), h = C.FLOOR * (1 + r.range(2)) + 2.6;
      if (!free(x, y, 14)) continue;
      put1(x, y, -0.2, h, sx, sy, r.range(2) * 2, k % 97, walls[r.range(5)], lit); put1(x, y, h - 0.2, 0.9, sx + 0.9, sy + 0.9, 4, 0, [0.26, 0.11, 0.08], 0);
    } };
    const green = C.mapNow().ground[1].map(v => v / 0.3);
    if (kind === SEA) { // small islands, and palms on the beach
      wood(150, 3, 34, 0.9, 1.4);
      for (let k = 0; k < 9; ++k) { const [x, y] = around(k / 9 + rand(-0.03, 0.03), rand(330, 640)); big('hill', x, y, rand(50, 120), rand(16, 48), green, 0.2); }
    } else if (kind === BAY) { // the other shore
      wood(60, 4, 34, 0.8, 1.2);
      towers(150, 430, 640, 30, 190, false);
    } else if (kind === PEAKS) {
      for (let k = 0; k < 34; ++k) { const [x, y] = around(k / 34 + rand(-0.01, 0.01), k % 2 ? rand(260, 330) : rand(430, 600)); big('peak' + k % 2, x, y, k % 2 ? rand(120, 170) : rand(200, 300), k % 2 ? rand(70, 130) : rand(170, 330), [1, 1, 1]); }
      wood(520, 14, 210, 1, 1.8); huts(36);
    } else if (kind === DESERT) {
      for (let k = 0; k < 17; ++k) { const [x, y] = around(k / 17 + rand(-0.02, 0.02), rand(260, 620)); big('mesa', x, y, rand(50, 130), rand(45, 130), [1, 1, 1], 0.02); }
      for (let k = 0; k < 26; ++k) { const [x, y] = around(rand(0, 1), rand(130, 420)); big('hill', x, y, rand(60, 130), rand(5, 16), C.mapNow().ground[1].map(v => v / 0.3), 0.2); }
      wood(120, 14, 260, 0.9, 1.7);
    } else if (kind === TOWERS) { wood(260, 14, 90, 0.9, 1.5); towers(210, 90, 520, 26, 230, true); }
    else if (kind === HILLS) {
      for (let k = 0; k < 30; ++k) { const [x, y] = around(rand(-0.34, 0.34), k % 2 ? rand(240, 330) : rand(420, 640)); big('hill', x, y, rand(140, 260), k % 2 ? rand(24, 50) : rand(50, 105), green, 0.12); }
      wood(330, 14, 220, 1, 1.8); huts(80);
    } else if (kind === VOLCANO) {
      const [x, y] = around(0.06, 520);
      big('volcano', x, y, 470, 330, [1, 1, 1], 0.01);
      for (let k = 0; k < 16; ++k) { const [a, b] = around(k / 16 + 0.1, rand(280, 560)); big('mesa', a, b, rand(50, 110), rand(20, 70), [0.17, 0.24, 0.42], 0.05); }
      wood(150, 14, 220, 1, 1.7);
    } else if (kind === FOREST) {
      wood(1500, 7, 190, 1.1, 2.2);
      for (let k = 0; k < 30; ++k) { const [x, y] = around(k / 30, rand(270, 480)); big('hill', x, y, rand(140, 230), rand(34, 90), [0.10, 0.23, 0.10], 0.1); }
    } else if (kind === MOON) { // old round hills with craters, near and far
      for (let k = 0; k < 44; ++k) { const [x, y] = around(k / 44 + rand(-0.01, 0.01), k % 2 ? rand(230, 330) : rand(470, 700)), f = rand(0.62, 0.86); big('crater', x, y, k % 2 ? rand(90, 150) : rand(180, 300), k % 2 ? rand(16, 38) : rand(60, 135), [f, f, f * 1.02], 0.08); }
      wood(420, 10, 240, 0.7, 2.6);
    } else if (kind === MARS) { // the walls of a wide valley, dunes and stones
      for (let k = 0; k < 22; ++k) { const [x, y] = around(k / 22 + rand(-0.015, 0.015), k % 2 ? rand(300, 400) : rand(480, 680)); big('mesa', x, y, k % 2 ? rand(50, 100) : rand(130, 230), k % 2 ? rand(30, 70) : rand(90, 170), [0.84, 0.70, 0.60], 0.02); }
      for (let k = 0; k < 34; ++k) { const [x, y] = around(rand(0, 1), rand(120, 420)); big('hill', x, y, rand(50, 120), rand(4, 14), [1.30, 0.60, 0.31], 0.2); }
      const [x, y] = around(0.93, 640); big('volcano', x, y, 430, 210, [0.62, 0.42, 0.34], 0.01); // it has been cold for a long time
      wood(460, 10, 260, 0.6, 2.3);
    }
  }

  /** Puts what a builder has made on the graphics card, in place of what was there before. */
  solid(b, old) {
    const gl = this.gl;
    if (old) { gl.deleteVertexArray(old.vao); old.buffers.forEach(x => gl.deleteBuffer(x)); }
    const vao = gl.createVertexArray(), buffers = [0, 1, 2].map(() => gl.createBuffer()), chunks = [...b.chunks.values()];
    let quads = 0;
    for (const c of chunks) { c.first = quads * 6; c.count = c.pos.length / 2; quads += c.pos.length / 12; }
    const pos = new Float32Array(quads * 12), more = new Uint8Array(quads * 32), idx = new Uint32Array(quads * 6);
    let at = 0;
    for (const c of chunks) { pos.set(c.pos, at * 12); more.set(c.more.map(v => v & 255), at * 32); at += c.pos.length / 12; c.pos = c.more = null; }
    for (let q = 0; q < quads; ++q) idx.set([q * 4, q * 4 + 1, q * 4 + 2, q * 4, q * 4 + 2, q * 4 + 3], q * 6);
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, buffers[0]); gl.bufferData(gl.ARRAY_BUFFER, pos, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 0, 0);
    gl.bindBuffer(gl.ARRAY_BUFFER, buffers[1]); gl.bufferData(gl.ARRAY_BUFFER, more, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 4, gl.BYTE, false, 8, 0);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 8, 4);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, buffers[2]); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, idx, gl.STATIC_DRAW);
    gl.bindVertexArray(null);
    return {vao, buffers, chunks, pos, parts: b.parts};
  }
  /** What hangs on the fronts (trims.mjs): ready rows, by front, by eight floors, and the small things apart from the large ones. */
  makeTrims() {
    this.trims = [];
    this.trimKey = '';
    this.trimRows = Object.fromEntries(DECOS.map(name => [name, {data: new Float32Array(1024), n: 0}]));
    const {houses, buildings} = C.cityPlan();
    for (const h of houses) {
      const q = h.plan, color = (buildings.find(b => b.house === h) || {color: [0.3, 0.29, 0.27]}).color, groups = new Map();
      for (const o of trimsOf(q)) {
        const small = isSmall(o.what), band = small ? Math.floor(o.level / 8) : 0, key = `${o.side},${o.sign},${small},${band}`, part = House.partOf(q, o.level), out = o.sign * (o.side ? part.sy : part.sx) / 2;
        if (!groups.has(key)) groups.set(key, {house: h, side: o.side, sign: o.sign, small, at: (o.side ? q.y : q.x) / 100 + o.sign * (o.side ? q.sy : q.sx) / 200, mid: (o.side ? q.x : q.y) / 100, half: (o.side ? q.sx : q.sy) / 200, low: small ? floorAt(band * 8) : 0, high: small ? floorAt(band * 8 + 8) : 40, all: [], byName: null});
        const f = frame((q.x + (o.side ? o.along : out)) / 100, (q.y + (o.side ? out : o.along)) / 100, floorAt(o.level) + o.up / 100, o.side ? o.sign * Math.PI / 2 : o.sign > 0 ? 0 : Math.PI), [w, t] = SHAPES[o.what];
        for (let k = 0; k < 3; ++k) { f[3 + k] *= o.wide / w; f[6 + k] *= o.high / t; }
        groups.get(key).all.push({o, row: made(f, paintOf(o.paint, color))});
      }
      for (const g of groups.values()) {
        g.byName = DECOS.map((name, k) => [name, g.all.filter(p => p.o.what === k)]).filter(([, l]) => l.length).map(([name, l]) => [name, Float32Array.from(l.flatMap(p => p.row))]);
        this.trims.push(g);
      }
    }
  }
  /** Those around the eye; put together again only when it has moved on or a wall has changed. */
  trim(game, eye) {
    const B = game.breaches, key = [...eye.map(v => Math.round(v / 6)), B.version, this.low].join();
    if (this.trimKey === key && this.trimOf === B) return;
    this.trimKey = key; this.trimOf = B;
    const lists = this.trimRows, k = this.low ? 0.6 : 1, home = game.indoors.at(eye[0], eye[1]);
    for (const name of DECOS) lists[name].n = 0;
    const add = (name, rows) => {
      const l = lists[name], from = l.n * 16;
      if (l.data.length < from + rows.length) { const more = new Float32Array((from + rows.length) * 2); more.set(l.data.subarray(0, from)); l.data = more; }
      l.data.set(rows, from);
      l.n += rows.length / 16;
    };
    for (const g of this.trims) {
      const deep = (eye[g.side ? 1 : 0] - g.at) * g.sign, aside = Math.max(0, Math.abs(eye[g.side ? 0 : 1] - g.mid) - g.half), over = Math.max(0, eye[2] - g.high, g.low - eye[2]);
      if ((deep < -8 && g.house !== home) || Math.hypot(deep, aside, over) > (g.small ? 80 : 190) * k) continue;
      const holes = [0, 1].flatMap(top => (B.faces.get(`h${g.house.n}:${g.side}:${g.sign}:${top}`) || {holes: []}).holes);
      if (!holes.length) for (const [name, rows] of g.byName) add(name, rows);
      else for (const {o, row} of g.all) if (!holes.some(h => falls(o, h.level, h.a0, h.a1, h.z0 - h.level * House.STOREY, h.z1 - h.level * House.STOREY))) add(DECOS[o.what], row);
    }
    this.upload(lists, this.trimBatches);
  }
  /** Has the wall broken on which a picture hangs? */
  fallen(faces, {room, floor, hangs}) {
    return [0, 1].some(top => (faces.get(`h${room.n}:${hangs.side}:${hangs.sign}:${top}`) || {holes: []}).holes.some(h => h.level === floor && hangs.a > h.a0 - 12 && hangs.a < h.a1 + 12 && hangs.up > h.z0 - 6 && hangs.up < h.z1 + 6));
  }
  /** The upper floors around the player, as indoors.mjs has built them. */
  climb(game) {
    const built = game.indoors.built, broken = built ? [...game.breaches.faces.values()].filter(f => f.house === built.house && f.holes.some(h => h.level >= ALWAYS)) : [], holes = broken.length ? game.breaches.version : 0;
    if (this.upper && this.upper.built === built && this.upper.holes === holes) return;
    if (this.upper && this.upper.world && !built) { this.gl.deleteVertexArray(this.upper.world.vao); this.upper.world.buffers.forEach(x => this.gl.deleteBuffer(x)); }
    if (!built) { this.upper = {built, holes, world: null, items: []}; return; }
    const b = new Builder(), items = [];
    for (let k = built.from; k <= Math.min(built.to, built.house.plan.floors - 1); ++k) { storey(b, built.house, k, 'floor' + k, broken.filter(f => f.top === k >= House.lowFloors(built.house.plan.floors))); Object.assign(b.chunks.get('floor' + k), {house: built.house, level: k}); items.push(...furnish(built.house, k, homeOf(built.house).on(k).inside)); }
    this.upper = {built, holes, world: this.solid(b, this.upper && this.upper.world), items};
  }
  /** Walls with holes are taken out of the meshes of the city; what is left of them is drawn from others, which are made again whenever a piece falls. */
  breach(game) {
    const B = game.breaches, gl = this.gl;
    if (this.cut === B && this.cutVersion === B.version) return;
    this.cut = B; this.cutVersion = B.version;
    const b = new Builder(), gone = new Set(), rows = [], hidden = new Set();
    this.ruins = [];
    for (const f of B.faces.values()) {
      this.ruin(f, B);
      if (!f.holes.length) continue;
      if (f.maze) {
        gone.add(f.key);
        for (const w of f.solids) if (w.kind !== 'bar') this.mazeWall(b, w, `${Math.floor(f.x / CHUNK)},${Math.floor(f.y / CHUNK)}`, true);
        continue;
      }
      const name = `f${f.house.n}:${f.side}:${f.sign}:${f.top ? 1 : 0}`;
      gone.add(name);
      for (const {b: w, h, q, lift} of this.fronts.get(name)) {
        const s = w.side, mid = s ? q.x : q.y, wide = (s ? h.sx : h.sy) * 50, x = [(w.x0 - q.x) / h.sx / 50, (w.x1 - q.x) / h.sx / 50], y = [(w.y0 - q.y) / h.sy / 50, (w.y1 - q.y) / h.sy / 50];
        for (const r of rest({a0: (s ? w.x0 : w.y0) - mid, a1: (s ? w.x1 : w.y1) - mid, z0: w.z0, z1: w.z1}, f.holes)) {
          const a = [r.a0 / wide, r.a1 / wide], z = [(r.z0 / 100 - lift) / h.h, (r.z1 / 100 - lift) / h.h], [X, Y] = s ? [a, y] : [x, a];
          rows.push(h.x, h.y, h.z, h.h, h.sx, h.sy, h.style, h.seed, ...h.color, h.lit, X[0], Y[0], z[0], 1, X[1], Y[1], z[1], 0);
        }
      }
      for (const level of new Set(f.holes.map(h => h.level))) {
        if (level >= ALWAYS) continue; // climb() draws those
        const q = f.plan, place = `l${f.house.n}:${f.side}:${f.sign}:${level}`;
        gone.add(place);
        for (const w of House.walls(q, 18, House.WALL, House.CEILING, level ? [] : undefined)) if (w.side === f.side && w.sign === f.sign) lining(b, q, w, holesOn(f, level), floorAt(level), [House.lookOf(q, level), 0, 0, 0], place);
        if (b.chunks.has(place)) Object.assign(b.chunks.get(place), {house: f.house, level});
      }
      // Signs and posters fall with the wall they hang on.
      for (const [k, g] of [this.panels, this.names].entries()) for (let n = 0; n < g.n; ++n) {
        const [x, y, z, , w, h] = g.data.subarray(n * g.slots, n * g.slots + 6), out = f.side ? y - f.y : x - f.x, a = (f.side ? x - f.x : y - f.y) * 100, up = (z - C.KERB) * 100;
        if (out * f.sign > f.out - 0.1 && out * f.sign < f.out + 0.6 && f.holes.some(q => a + w * 100 > q.a0 && a - w * 100 < q.a1 && up + h * 100 > q.z0 && up - h * 100 < q.z1)) hidden.add(k + ':' + n);
      }
    }
    const change = (name, away) => {
      const [kind, n] = name.split(':');
      if (kind === '0' || kind === '1') { const g = kind === '0' ? this.panels : this.names, at = n * g.slots + 4; gl.bindBuffer(gl.ARRAY_BUFFER, g.buffer); gl.bufferSubData(gl.ARRAY_BUFFER, at * 4, away ? new Float32Array(2) : g.data.slice(at, at + 2)); return; }
      if (name[0] === 'f') { gl.bindBuffer(gl.ARRAY_BUFFER, this.houses.buffer); for (const {row} of this.fronts.get(name) || []) gl.bufferSubData(gl.ARRAY_BUFFER, row * 80, away ? new Float32Array(20) : this.houseRows.slice(row * 20, row * 20 + 20)); return; }
      gl.bindBuffer(gl.ARRAY_BUFFER, this.world.buffers[0]);
      for (const {chunk, from, n: many} of this.world.parts.get(name) || []) { const at = (chunk.first / 6 + from) * 12; gl.bufferSubData(gl.ARRAY_BUFFER, at * 4, away ? new Float32Array(many * 12) : this.world.pos.slice(at, at + many * 12)); }
    };
    for (const name of hidden) gone.add(name);
    for (const name of this.gone) if (!gone.has(name)) change(name, false);
    for (const name of gone) if (!this.gone.has(name)) change(name, true);
    this.gone = gone;
    gl.bindBuffer(gl.ARRAY_BUFFER, this.holed.buffer);
    this.holed.n = rows.length / 20;
    if (rows.length) gl.bufferData(gl.ARRAY_BUFFER, new Float32Array(rows), gl.DYNAMIC_DRAW);
    if (b.chunks.size) this.rest = this.solid(b, this.rest);
    else if (this.rest) { gl.deleteVertexArray(this.rest.vao); this.rest.buffers.forEach(x => gl.deleteBuffer(x)); this.rest = null; }
    // The maze has other ways now: the light in its corners, and the shadows of the district.
    const m = this.maze;
    this.bind(2, this.mazeTexture);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
    gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, m.size, m.size, gl.RED_INTEGER, gl.UNSIGNED_BYTE, m.open);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
    this.farPlace = null;
  }
  /** Cracks in the panels of a wall, broken edges around its holes, and rubble below them. */
  ruin(f, B) {
    const [edge, tint] = RUINS[f.material], put = (name, m, tone) => this.ruins.push({name, row: made(m, tone), x: m[9], y: m[10], z: m[11]}), thick = f.thick;
    const n = f.side ? [0, 1, 0] : [1, 0, 0], along = f.side ? [1, 0, 0] : [0, 1, 0], mid = f.maze ? 0 : f.sign * (f.out - thick / 2);
    /** A place on the wall: along it and up in cm, out in metres from its middle. */
    const at = (a, z, out = 0) => [f.x + (f.side ? a / 100 : mid + out), f.y + (f.side ? mid + out : a / 100), f.foot + z / 100];
    const has = (level, column, row) => f.holes.some(h => h.level === level && h.column === column && h.row === row), whole = f.whole.map(b => B.rectIn(f, b)), solid = (a, z) => whole.some(r => a > r.a0 && a < r.a1 && z > r.z0 && z < r.z1);
    for (const [id, left] of f.hurt) {
      const [level, column, row] = id.split(':').map(Number), r = B.rectOf(f, {level, column, row}), a = (r.a0 + r.a1) / 2, z = (r.z0 + r.z1) / 2;
      if (left <= 0 || left >= 0.67) continue;
      const turn = (column * 2.4 + row * 1.7 + level) % 6.283, c = Math.cos(turn), s = Math.sin(turn), size = Math.min(1.12, (r.a1 - r.a0) / 124);
      for (const face of [-1, 1]) {
        const y = along.map(v => v * face), u = y.map((v, k) => (v * c + (k === 2 ? s : 0)) * size), w = y.map((v, k) => (-v * s + (k === 2 ? c : 0)) * size);
        put(left < 0.34 ? 'crack2' : 'crack1', [...n.map(v => v * face), ...u, ...w, ...at(a, z, face * (thick / 2 + 0.004))]);
      }
    }
    const piles = new Map();
    for (const h of f.holes) {
      const wide = (h.a1 - h.a0) / 100, high = (h.z1 - h.z0) / 100, up = [0, 0, 1], X = n.map(v => v * thick * 1.04), flip = v => v.map(k => -k);
      const strip = (a, z, y, into, long) => put(edge, [...X, ...y.map(v => v * long), ...into, ...at(a, z)], tint);
      const mid0 = (h.a0 + h.a1) / 2, mid1 = (h.z0 + h.z1) / 2;
      if (!has(h.level, h.column - 1, h.row) && solid(h.a0 - 3, mid1)) strip(h.a0, mid1, up, along, high);
      if (!has(h.level, h.column + 1, h.row) && solid(h.a1 + 3, mid1)) strip(h.a1, mid1, up, flip(along), high);
      if (h.row ? !has(h.level, h.column, h.row - 1) && solid(mid0, h.z0 - 3) : false) strip(mid0, h.z0, along, up, wide);
      if (h.row + 1 < PANEL_ROWS ? !has(h.level, h.column, h.row + 1) && solid(mid0, h.z1 + 3) : !f.maze) strip(mid0, h.z1, along, flip(up), wide);
      const key = `${h.level}:${h.column}`, pile = piles.get(key) || {level: h.level, a: mid0, n: 0, k: h.column};
      ++pile.n;
      piles.set(key, pile);
    }
    for (const {level, a, n: many, k} of piles.values()) for (const side of [-1, 1]) {
      const turn = k * 2.1 + side, size = 0.42 + 0.17 * many, inside = f.maze || side !== f.sign, p = at(a, level * House.STOREY + (f.maze ? 0.5 : 2.5), side * (thick / 2 + 0.28 + 0.1 * (k % 3)));
      if (!inside && level) continue; // it fell to the street
      if (!inside) p[2] = C.KERB + 0.005;
      put('rubble', [...frame(0, 0, 0, turn, size * (inside === f.sign > 0 ? 0.85 : 1)).slice(0, 9), ...p], tint[0] === 1 ? [0.11, 0.17, 0.06] : tint);
    }
  }

  // ---- effects ---------------------------------------------------------------------------------

  event(e, game) {
    if (e.type === 'impact') {
      const soft = e.material === 'hedge', stuff = RUINS[e.material];
      this.spray(e, e.machine ? 14 : 9, e.n, e.machine ? [8, 4.5, 1.4] : soft ? [0.05, 0.12, 0.02] : [5, 3.2, 1.4]);
      if (stuff && stuff[3] && this.puffs.length < 90) this.puffs.push({x: e.x + e.n[0] * 0.1, y: e.y + e.n[1] * 0.1, z: e.z, vx: e.n[0] * 0.9, vy: e.n[1] * 0.9, rise: 0.15, size: 0.16, grow: 0.9, life: 0.55, full: 0.55, tone: stuff[3], thick: 0.4});
      if (!e.machine && !soft) { this.marks.push({x: e.x, y: e.y, z: e.z, n: e.n, hot: 0.7, turn: Math.random()}); if (this.marks.length > 70) this.marks.shift(); }
    } else if (e.type === 'rage' || e.type === 'thud') {
      // Splinters of what stands in a room, and dust under somebody who has jumped.
      const falls = e.type === 'thud';
      if (!falls) this.spray(e, e.glass ? 5 : 12, e.n, [0.34, 0.2, 0.09]);
      if (this.puffs.length < 90) this.puffs.push({x: e.x, y: e.y, z: (e.z || 0) + (falls ? 0.1 : 0), vx: falls ? 0 : e.n[0] * 0.6, vy: falls ? 0 : e.n[1] * 0.6, rise: 0.2, size: 0.2, grow: 1.1, life: 0.7, full: 0.7, tone: [0.4, 0.36, 0.3], thick: 0.32});
    } else if (e.type === 'tracer') this.tracers.push({...e, life: 0.11});
    else if (e.type === 'shot' && !this.calm) this.flashes.push({x: e.x, y: e.y, z: e.z, life: 0.085, size: (e.weapon === 2 ? 1.6 : 1.15) * (0.85 + 0.3 * Math.random()), rays: Array.from({length: 7}, () => { const a = Math.random() * 6.283, h = Math.random() * 2 - 1, r = 0.10 + 0.13 * Math.random(), w = Math.sqrt(1 - h * h); return [Math.cos(a) * w * r, Math.sin(a) * w * r, h * r]; })});
    else if (e.type === 'blast') this.explode(e, game);
    else if (e.type === 'shield') this.spray(e, e.broken ? 40 : 10, [0, 0, 0.6], e.broken ? [1, 7, 6] : [6, 6, 3]);
    else if (e.type === 'splash') this.spray(e, 14, [0, 0, 0.8], [0.5, 2.4, 0.3]);
    else if (e.type === 'burst') for (let k = 0; k < 6; ++k) this.spray({x: e.x, y: e.y, z: e.z - 0.6 + 0.25 * k}, 16, [0, 0, 0.5], [0.7, 2.4, 0.3]);
    else if (e.type === 'crack') this.spray(e, 8, e.n, RUINS[e.material][2].map(v => v * 1.6));
    else if (e.type === 'crumble') this.crumble(e);
    else if (e.type === 'glass') this.spray(e, 24, e.n.map(v => v * 0.5), [0.75, 0.9, 1], 0.8);
    else if (e.type === 'down') this.spray({x: e.x, y: e.y, z: 1.1 * e.size}, 26, [0, 0, 1], [8, 4, 1]);
    else if (e.type === 'crash') { this.spray(e, Math.round(16 * e.hard), [0, 0, 1], [6, 3, 1]); if (game && game.player.car && Math.hypot(e.x - game.player.car.x, e.y - game.player.car.y) < 5) this.jolt = {at: game.real, roll: (Math.random() < 0.5 ? -1 : 1) * Math.min(0.05, 0.05 * e.hard)}; }
    else if (e.type === 'sentHome') for (let k = 0; k < 30; ++k) this.spray({x: e.x + (Math.random() - 0.5) * 1.5, y: e.y + (Math.random() - 0.5) * 1.2, z: 0.2}, 1, [0, 0, 1.6], [5, 2.8, 0.7], 1.1);
    else if (e.type === 'maze' || e.type === 'rewind') for (const list of [this.sparks, this.tracers, this.marks, this.blazes, this.burns, this.debris]) list.length = 0;
    if (this.tracers.length > 80) this.tracers.splice(0, this.tracers.length - 80);
  }
  /** Fire, smoke, sparks and light where a grenade or a rocket bursts. */
  explode(e, game) {
    const any = (a, b) => a + (b - a) * Math.random(), floor = game ? game.indoors.floor(e.x, e.y, e.z) : 0, low = e.z - floor < 1, soft = this.calm ? 0.35 : 1;
    const cloud = (n, near, more) => { for (let k = 0; k < n; ++k) { const a = any(0, 6.283), r = near * Math.sqrt(Math.random()), way = any(0.3, 1.6); this.puffs.push({x: e.x + Math.cos(a) * r, y: e.y + Math.sin(a) * r, z: e.z + any(0, near), vx: Math.cos(a) * way, vy: Math.sin(a) * way, ...more()}); } };
    cloud(16, 1.7, () => { const life = any(1.4, 3); return {rise: any(0.5, 1.6), size: any(1.6, 2.8), grow: 1.5, life, full: life, tone: any(0.05, 0.16), thick: 0.62}; });
    cloud(22, 1.3, () => { const life = any(0.25, 0.7); return {rise: any(0.8, 3.2), size: any(1.3, 3), grow: 3.5, life, full: life, tone: 0.04, hot: soft * any(0.6, 1), thick: 0.9}; });
    if (low) { // dust runs along the ground
      for (let k = 0; k < 12; ++k) { const a = k * 0.5236 + any(0, 0.4), life = any(0.6, 1.1); this.puffs.push({x: e.x + Math.cos(a), y: e.y + Math.sin(a), z: floor + 0.3, vx: Math.cos(a) * 5, vy: Math.sin(a) * 5, rise: 0.2, size: 0.8, grow: 2.2, life, full: life, tone: 0.42, thick: 0.28}); }
      this.burns.push({x: e.x, y: e.y, z: floor, size: any(1.5, 1.9), turn: any(0, 6)});
      if (this.burns.length > 12) this.burns.shift();
    }
    this.spray(e, 46, [0, 0, 1.6], [9, 4.4, 1.1], 0.9);
    if (!this.calm) this.blazes.push({x: e.x, y: e.y, z: e.z + 0.7, life: 0.45});
    const p = game && game.player, d = p ? Math.hypot(e.x - p.x, e.y - p.y, e.z - p.z) : 1e3;
    if (d < BLAST.shake) this.jolt = {at: game.real, roll: (Math.random() < 0.5 ? -1 : 1) * 0.045 * (1 - d / BLAST.shake)};
  }
  /** A piece of a wall falls: stones and dust. */
  crumble(e) {
    const any = (a, b) => a + (b - a) * Math.random(), [, , color, dust] = RUINS[e.material], b = e.box, leaves = e.material === 'hedge';
    for (let k = 0; k < 13; ++k) {
      const s = any(0.05, 0.2) * (leaves ? 0.8 : 1), out = any(-0.6, 2.6);
      this.debris.push({x: any(b.x0, b.x1), y: any(b.y0, b.y1), z: any(b.z0, b.z1), v: [0, 1, 2].map(i => -e.n[i] * out + any(-0.9, 0.9) + (i === 2 ? any(0, 1.6) : 0)), size: [s * any(0.8, 1.6), s, s * any(0.5, 1)], a: any(0, 6), spin: any(-7, 7), color: color.map(v => v * any(0.75, 1.2)), leaves, floor: e.floor, life: any(5, 9)});
    }
    if (this.debris.length > 170) this.debris.splice(0, this.debris.length - 170);
    if (dust) for (let k = 0; k < 5 && this.puffs.length < 130; ++k) { const life = any(0.9, 2); this.puffs.push({x: any(b.x0, b.x1), y: any(b.y0, b.y1), z: any(b.z0, b.z1), vx: e.n[0] * any(-0.8, 1.2) + any(-0.4, 0.4), vy: e.n[1] * any(-0.8, 1.2) + any(-0.4, 0.4), rise: any(-0.1, 0.35), size: any(0.7, 1.3), grow: 1.1, life, full: life, tone: dust, thick: 0.42}); }
    // The holes of bullets in it are gone as well.
    this.marks = this.marks.filter(m => m.x < b.x0 - 0.05 || m.x > b.x1 + 0.05 || m.y < b.y0 - 0.05 || m.y > b.y1 + 0.05 || m.z < b.z0 || m.z > b.z1);
  }
  spray(at, n, way, color, life = 0.5) {
    for (let k = 0; k < n && this.sparks.length < 400; ++k) {
      const v = [0, 1, 2].map(i => way[i] * (1 + Math.random() * 3) + (Math.random() - 0.5) * 5);
      this.sparks.push({x: at.x, y: at.y, z: at.z, v, life: life * (0.4 + Math.random()), color});
    }
  }
  moveEffects(dt, game) {
    for (const s of this.sparks) {
      s.life -= dt;
      s.v[2] -= 9 * dt;
      s.x += s.v[0] * dt; s.y += s.v[1] * dt; s.z += s.v[2] * dt;
      if (s.z < 0.02) { s.z = 0.02; s.v[2] *= -0.4; s.v[0] *= 0.6; s.v[1] *= 0.6; }
    }
    for (const d of this.debris) {
      d.life -= dt;
      const low = d.floor + d.size[2] / 2;
      if (d.still) continue;
      d.v[2] -= (d.leaves ? 4 : 9.8) * rule().gravity * dt;
      d.x += d.v[0] * dt; d.y += d.v[1] * dt; d.z += d.v[2] * dt; d.a += d.spin * dt;
      if (d.z < low) { d.z = low; d.still = Math.abs(d.v[2]) < 1.2; d.v = [d.v[0] * 0.45, d.v[1] * 0.45, d.v[2] * -0.28]; d.spin *= 0.4; if (d.still) d.a = Math.round(d.a / Math.PI) * Math.PI; }
    }
    for (const list of [this.tracers, this.flashes, this.blazes]) for (const t of list) t.life -= dt;
    for (const m of this.marks) m.hot -= dt;
    for (const p of this.puffs) { const slow = Math.exp(-2.5 * dt); p.life -= dt; p.x += (p.vx || 0) * dt; p.y += (p.vy || 0) * dt; p.z += p.rise * dt; p.size += (p.grow || 1.5) * dt; if (p.vx) { p.vx *= slow; p.vy *= slow; } }
    for (const f of game.blasts.flying) if (f.weapon === BAZOOKA) for (let k = 0; k < 2; ++k) this.puffs.push({x: f.x - f.vx * dt * k / 2, y: f.y - f.vy * dt * k / 2, z: f.z - f.vz * dt * k / 2, rise: 0.25, size: 0.3, grow: 0.9, life: 0.8, full: 0.8, tone: 0.5, thick: 0.3});
    for (const k of ['sparks', 'tracers', 'flashes', 'blazes', 'puffs', 'debris']) this[k] = this[k].filter(t => t.life > 0);
    // Tyres that slide and broken engines smoke.
    for (const c of game.traffic.cars) {
      const fx = Math.cos(c.yaw), fy = Math.sin(c.yaw);
      if (c.slip > 4.2 && this.puffs.length < 70 && Math.random() < dt * 40) for (const s of c.kind.track ? [-c.kind.track, c.kind.track] : [0]) this.puffs.push({x: c.x + fx * c.kind.rear - fy * s, y: c.y + fy * c.kind.rear + fx * s, z: 0.25, rise: 0.5, size: 0.5, life: 0.9, full: 0.9, tone: 0.72});
      if (c.damage > 0.55 && this.puffs.length < 70 && Math.random() < dt * 9 * c.damage) this.puffs.push({x: c.x + fx * (c.kind.long - 0.5), y: c.y + fy * (c.kind.long - 0.5), z: 1, rise: 1.3, size: 0.4, life: 1.6, full: 1.6, tone: 0.12});
    }
  }

  // ---- the picture -----------------------------------------------------------------------------

  resize() {
    const gl = this.gl, c = this.canvas, ratio = Math.min(window.devicePixelRatio || 1, 2);
    // At most 1440 lines, then as many as the graphics card manages.
    const full = Math.min(1, 1440 / Math.max(1, c.clientHeight * ratio)), k = ratio * full * this.scale;
    const w = Math.max(16, Math.round(c.clientWidth * k)), h = Math.max(16, Math.round(c.clientHeight * k)), key = w + 'x' + h;
    if (key === this.size) return;
    this.size = key;
    c.width = w; c.height = h;
    const format = this.hdr ? gl.RGBA16F : gl.RGBA8;
    for (const t of this.targets || []) { gl.deleteFramebuffer(t.frame); if (t.texture) gl.deleteTexture(t.texture); if (t.depth) gl.deleteTexture(t.depth); (t.buffers || []).forEach(b => gl.deleteRenderbuffer(b)); }
    const target = (tw, th) => {
      const texture = gl.createTexture(), f = gl.createFramebuffer();
      gl.bindTexture(gl.TEXTURE_2D, texture);
      gl.texStorage2D(gl.TEXTURE_2D, 1, format, tw, th);
      this.sampling(gl.LINEAR, gl.CLAMP_TO_EDGE);
      gl.bindFramebuffer(gl.FRAMEBUFFER, f);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, texture, 0);
      return {texture, frame: f, w: tw, h: th};
    };
    this.picture = target(w, h);
    this.corners = null;
    if (!this.low) {
      const d = this.picture.depth = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, d);
      gl.texStorage2D(gl.TEXTURE_2D, 1, gl.DEPTH_COMPONENT24, w, h);
      this.sampling(gl.NEAREST, gl.CLAMP_TO_EDGE);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, d, 0);
      const half = this.corners = target(Math.max(1, w >> 1), Math.max(1, h >> 1)), more = this.mirror = target(half.w, half.h);
      gl.bindFramebuffer(gl.FRAMEBUFFER, half.frame);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT1, gl.TEXTURE_2D, more.texture, 0);
      gl.drawBuffers([gl.COLOR_ATTACHMENT0, gl.COLOR_ATTACHMENT1]);
      if (this.hdr && !this.used) { this.used = target(1, 1); this.used.fresh = true; }
    }
    const samples = this.low ? 0 : Math.min(4, (gl.getInternalformatParameter(gl.RENDERBUFFER, format, gl.SAMPLES) || [0])[0] || 0);
    const f = gl.createFramebuffer(), color = gl.createRenderbuffer(), depth = gl.createRenderbuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, f);
    for (const [b, type, place] of [[color, format, gl.COLOR_ATTACHMENT0], [depth, gl.DEPTH_COMPONENT24, gl.DEPTH_ATTACHMENT]]) {
      gl.bindRenderbuffer(gl.RENDERBUFFER, b);
      gl.renderbufferStorageMultisample(gl.RENDERBUFFER, samples, type, w, h);
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER, place, gl.RENDERBUFFER, b);
    }
    this.main = {frame: f, buffers: [color, depth], w, h};
    this.bloom = [];
    for (let k2 = 1; k2 <= 5 && (k2 === 1 || (h >> k2) > 8); ++k2) this.bloom.push(target(Math.max(1, w >> k2), Math.max(1, h >> k2)));
    this.targets = [this.main, this.picture, ...(this.corners ? [this.corners, this.mirror] : []), ...this.bloom];
  }
  /** Fewer dots while the pictures come too slowly. seconds: time since the last picture. */
  adapt(seconds) {
    if (seconds > 0.2) return;
    this.slow += seconds;
    if (++this.frames < 45) return;
    const mean = this.slow / this.frames;
    this.slow = this.frames = 0;
    if (mean < 0.0206) this.limit = 0;
    // Half the dots and not faster: the browser limits the pictures (power saving) or the processor is slow. Then the sharp picture is better.
    if (this.first && this.scale <= 0.5) {
      const {mean: before, scale} = this.first;
      this.first = null;
      if (mean > before * 0.93) { this.scale = scale; this.limit = mean * 1.15; return; }
    }
    if (this.limit && mean < this.limit) return;
    if (mean > 0.024 && this.scale > 0.5) this.first ||= {mean, scale: this.scale};
    if (mean > 0.028 && this.scale <= 0.5 && !this.low) { this.low = true; this.size = ''; } // no smooth edges and a shorter view of small things
    else if (mean > 0.024 && this.fine && this.scale < 0.9) { this.fine = false; this.good = 0; this.first = null; }
    else if (mean > 0.024 && this.scale > 0.5) { this.scale = Math.max(0.5, this.scale * 0.85); this.good = 0; }
    else if (mean < 0.0206 && this.scale < 1 && ++this.good > 8) { this.first = null; this.scale = Math.min(1, this.scale * 1.1); this.good = 0; }
  }
  full(program, target) {
    const gl = this.gl;
    gl.bindFramebuffer(gl.FRAMEBUFFER, target ? target.frame : null);
    gl.viewport(0, 0, target ? target.w : this.canvas.width, target ? target.h : this.canvas.height);
    gl.useProgram(program.p);
    gl.bindVertexArray(this.empty);
    gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
  }

  /** The camera rolls a little after a shot, a blow or a crash; the point in the middle stays where it is. */
  answer(cam, game) {
    const p = game.player, now = game.real;
    let roll = 0;
    if (!p.car) {
      const shot = now - p.shotAt, blow = now - p.hurtAt;
      if (shot >= 0 && shot < 0.6) roll += (Math.floor(p.shotAt * 1000) % 2 ? 1 : -1) * [0.006, 0.004, 0.017, 0.007, 0.003, 0.024, 0.02][p.weapon] * Math.exp(-shot * 9) * Math.cos(shot * 34);
      if (blow >= 0 && blow < 0.7) roll += 0.022 * Math.exp(-blow * 8) * Math.cos(blow * 30);
    }
    const crash = now - this.jolt.at;
    if (crash >= 0 && crash < 0.9) roll += this.jolt.roll * Math.exp(-crash * 6) * Math.cos(crash * 28);
    if (!roll) return;
    const c = Math.cos(roll), s = Math.sin(roll), r = cam.right, u = cam.up;
    cam.right = r.map((v, k) => v * c + u[k] * s);
    cam.up = u.map((v, k) => v * c - r[k] * s);
  }
  /** look: {eye, forward, right, up, fov} replaces the camera of the player (title screen). */
  draw(game, dt, look) {
    const gl = this.gl;
    if (gl.isContextLost()) return;
    const moved = this.city !== C.cityPlan();
    if (moved) this.setCity();
    if (moved || this.maze !== game.maze) this.setMaze(game);
    const sun = this.light.sun;
    this.passed = dt;
    this.resize();
    this.moveEffects(dt * (1 - 0.68 * game.glow), game);
    const p = game.player, cam = look || {eye: [game.cam.x, game.cam.y, game.cam.z], forward: game.cam.forward, right: game.cam.right, up: game.cam.up, fov: p.car ? 66 + Math.min(12, p.car.fast * 0.35) : 68 - 14 * (3.8 - p.arm) / 1.9 + (p.sprinting ? this.calm ? 3 : 6 : 0)};
    if (!look && !this.calm) this.answer(cam, game);
    this.fov = this.fov && !look ? this.fov + (Math.min(80, cam.fov) - this.fov) * Math.min(1, dt * 8) : cam.fov;
    const aspect = this.canvas.width / this.canvas.height, ly = Math.tan(this.fov * Math.PI / 360) * (aspect < 1 ? 1.25 : 1) / (look ? 1 : game.cam.zoom), lx = ly * aspect, eye = cam.eye;
    const rows = (r, u, f, e, sx, sy, zs, zo, w) => new Float32Array([
      r[0] / sx, u[0] / sy, f[0] * zs, f[0] * w, r[1] / sx, u[1] / sy, f[1] * zs, f[1] * w, r[2] / sx, u[2] / sy, f[2] * zs, f[2] * w,
      -dot(r, e) / sx, -dot(u, e) / sy, -dot(f, e) * zs + zo, w ? -dot(f, e) : 1]);
    const view = rows(cam.right, cam.up, cam.forward, eye, lx, ly, (FAR + NEAR) / (FAR - NEAR), -2 * FAR * NEAR / (FAR - NEAR), 1);
    this.view = {cam, lx, ly};
    const visible = (c, e, f, r, u, sx, sy, ortho) => {
      for (const [a, k] of [[r, sx], [u, sy]]) for (const s of [-1, 1]) {
        // The corner that reaches furthest to the inside of this plane.
        const n = [0, 1, 2].map(i => ortho ? -s * a[i] : f[i] * k - s * a[i]);
        let d = ortho ? k : 0;
        for (let i = 0; i < 3; ++i) d += n[i] * ((n[i] > 0 ? c.hi[i] : c.lo[i]) - e[i]);
        if (d < 0) return false;
      }
      return true;
    };
    const inReach = c => !c.house || (Math.abs(c.house.x - eye[0]) < 70 && Math.abs(c.house.y - eye[1]) < 70);
    const drawWorld = test => {
      for (const world of [this.world, this.rest]) {
        if (!world) continue;
        gl.bindVertexArray(world.vao);
        for (const c of world.chunks) if (inReach(c) && test(c)) gl.drawElements(gl.TRIANGLES, c.count, gl.UNSIGNED_INT, c.first * 4);
      }
    };
    this.climb(game);
    this.breach(game);
    gl.disable(gl.BLEND);
    gl.enable(gl.DEPTH_TEST);
    gl.depthMask(true);
    gl.depthFunc(gl.LEQUAL);

    // Two maps of shadows: a sharp one in front of the camera, and one of the district for everything that stands still.
    const sf = sun.map(v => -v), sr = unit(cross(sf, [0, 0, 1])), su = cross(sr, sf), flat = unit([cam.forward[0], cam.forward[1], 1e-4]);
    const cast = (target, mid, size, bodies) => {
      const m = rows(sr, su, sf, mid, size, size, 1 / SHADOW_DEEP, 0, 0), {shadowWorld, shadowHouse, shadowThing, shadowBody} = this.programs;
      gl.bindFramebuffer(gl.FRAMEBUFFER, target.target);
      gl.viewport(0, 0, SHADOW, SHADOW);
      gl.clear(gl.DEPTH_BUFFER_BIT);
      gl.enable(gl.POLYGON_OFFSET_FILL);
      gl.polygonOffset(1.5, 3);
      for (const q of [shadowWorld, shadowHouse, shadowThing, shadowBody]) { gl.useProgram(q.p); gl.uniformMatrix4fv(q.u.uView, false, m); }
      gl.useProgram(shadowWorld.p);
      drawWorld(c => c.hi[2] > 0.3 && visible(c, mid, sf, sr, su, size, size, true));
      gl.useProgram(shadowHouse.p);
      this.drawHouses(this.houses.close);
      gl.useProgram(shadowThing.p);
      this.drawBatches(this.propBatches);
      if (bodies) this.drawBatches(this.trimBatches);
      if (bodies) { this.drawBatches(this.things); gl.useProgram(shadowBody.p); this.bind(6, this.bones); this.drawBodies(shadowBody, true); }
      gl.disable(gl.POLYGON_OFFSET_FILL);
      return m;
    };
    const place = [0, 1].map(k => Math.round((eye[k] + flat[k] * FAR_HALF * 0.55) / FAR_STEP) * FAR_STEP);
    if (!this.farPlace || this.farPlace[0] !== place[0] || this.farPlace[1] !== place[1]) {
      this.farPlace = place;
      this.props.clear();
      for (const i of this.items) if ((i.tree || i.name === 'tank') && Math.hypot(i.x - place[0], i.y - place[1]) < FAR_HALF * 1.5) this.props.add(i.simple || i.name, i.row);
      this.upload(this.props.lists, this.propBatches);
      this.farView = cast(this.far, [...place, 1], FAR_HALF, false);
    }
    const lamps = this.fill(game, cam, look);
    this.trim(game, eye);
    this.upload(this.scene.lists, this.things);
    this.upload(this.props.lists, this.propBatches);
    this.upload(this.props.clear_.lists, this.visors);
    this.crowd.finish();
    this.bind(6, this.bones);
    if (this.crowd.n) gl.texSubImage2D(gl.TEXTURE_2D, 0, 0, 0, ROW, this.crowd.n, gl.RGBA, gl.FLOAT, this.crowd.data);
    // The middle of the sharp map moves in whole dots.
    let mid = [eye[0] + flat[0] * SHADOW_HALF * 0.62, eye[1] + flat[1] * SHADOW_HALF * 0.62, 1];
    const dotSize = 2 * SHADOW_HALF / SHADOW, snap = [sr, su].map(a => { const d = dot(a, mid); return Math.round(d / dotSize) * dotSize - d; });
    mid = mid.map((v, k) => v + sr[k] * snap[0] + su[k] * snap[1]);
    const shadow = cast(this.near, mid, SHADOW_HALF, true);

    this.bind(0, this.near.map);
    this.bind(5, this.far.map);
    this.bind(13, this.near.map);
    this.bind(1, this.noise);
    this.bind(2, this.mazeTexture);
    if (this.dressed) { this.bind(7, this.pictures[0]); this.bind(8, this.pictures[1]); }
    const lit = this.low ? 5 : 7, nearest = (game.indoors.close || []).map(h => [Math.hypot(Math.max(0, Math.abs(h.x - eye[0]) - h.sx / 2), Math.max(0, Math.abs(h.y - eye[1]) - h.sy / 2)), h]).sort((a, b) => a[0] - b[0]);
    // Windows are open as far as the rooms behind them have light.
    const glass = nearest.length ? Math.min(this.low ? 28 : 40, nearest.length > lit ? nearest[lit][0] : 1e3) : 0;
    const rooms = nearest.slice(0, lit).flatMap(([, h]) => {
      // {middle, half size, the heights it reaches from and to, light}; a tower is narrower from the step on, that part counts for who is up there.
      const all = [], low = House.lowFloors(h.plan.floors), tall = low < h.plan.floors, light = ROOM_LIGHT[h.kind].map(v => v * (game.zombies ? 0.62 : 1));
      for (const top of tall && Math.abs(h.x - eye[0]) < h.sx / 2 && Math.abs(h.y - eye[1]) < h.sy / 2 && eye[2] > floorAt(low - 2) ? [true, false] : [false]) {
        const part = House.partOf(h.plan, top ? low : 0);
        all.push({place: [h.x, h.y, part.sx / 200 - 0.3, part.sy / 200 - 0.3], span: [top ? floorAt(low) - 0.1 : -1, floorAt(top ? h.plan.floors : low) - (tall && !top ? 0.1 : 0.2)], light});
      }
      return all;
    });
    const time = game.real, places = new Float32Array(24), colors = new Float32Array(18);
    lamps.slice(0, 6).forEach((l, k) => { places.set([l.x, l.y, l.z, l.reach], k * 4); colors.set(l.color, k * 3); });
    for (const {p: program, u} of this.lit) {
      gl.useProgram(program);
      gl.uniform3fv(u.uSun, sun);
      for (const name in this.light) if (u[name] && !this.light[name].length) gl.uniform1f(u[name], this.light[name]); else if (u[name]) this.light[name].length === 4 ? gl.uniform4fv(u[name], this.light[name]) : gl.uniform3fv(u[name], this.light[name]);
      if (u.uFine) gl.uniform1f(u.uFine, this.fine ? 1 : 0);
      if (u.uEye) gl.uniform3fv(u.uEye, eye);
      if (u.uView) gl.uniformMatrix4fv(u.uView, false, view);
      if (u.uShadow) gl.uniformMatrix4fv(u.uShadow, false, shadow);
      if (u.uShadowFar) gl.uniformMatrix4fv(u.uShadowFar, false, this.farView);
      if (u.uMazeInfo) gl.uniform3f(u.uMazeInfo, this.maze.size, this.maze.minY, 1);
      if (u.uLampCount) gl.uniform1i(u.uLampCount, Math.min(6, lamps.length));
      if (u.uLamps) gl.uniform4fv(u.uLamps, places);
      if (u.uLampColors) gl.uniform3fv(u.uLampColors, colors);
      if (u.uRoomCount) { gl.uniform1i(u.uRoomCount, rooms.length); if (rooms.length) { gl.uniform4fv(u.uRooms, rooms.flatMap(q => q.place)); gl.uniform2fv(u.uRoomSpans, rooms.flatMap(q => q.span)); gl.uniform3fv(u.uRoomLights, rooms.flatMap(q => q.light)); } }
      if (u.uGlass) gl.uniform1f(u.uGlass, glass);
      if (u.uNight) gl.uniform1f(u.uNight, game.zombies ? 1 : 0);
      if (u.uTrim) gl.uniform1f(u.uTrim, 1);
      if (u.uPicture) gl.uniform1f(u.uPicture, this.dressed);
      if (u.uTrimColor) gl.uniform3fv(u.uTrimColor, WALLS[this.tier].light);
      if (u.uTop) gl.uniform3fv(u.uTop, WALLS[this.tier].top);
      if (u.uTime) gl.uniform1f(u.uTime, time);
    }
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.main.frame);
    gl.viewport(0, 0, this.main.w, this.main.h);
    gl.clear(gl.DEPTH_BUFFER_BIT | gl.COLOR_BUFFER_BIT);
    gl.useProgram(this.programs.body.p);
    this.drawBodies(this.programs.body, false);
    gl.useProgram(this.programs.thing.p);
    this.drawBatches(this.things);
    gl.useProgram(this.programs.prop.p);
    this.drawBatches(this.propBatches);
    gl.uniform1f(this.programs.prop.u.uClear, 0.95);
    this.drawBatches(this.trimBatches);
    gl.uniform1f(this.programs.prop.u.uClear, 0);
    gl.useProgram(this.programs.house.p);
    this.drawHouses();
    gl.useProgram(this.programs.world.p);
    const seen = c => visible(c, eye, cam.forward, cam.right, cam.up, lx, ly, false);
    drawWorld(c => !c.house && seen(c));
    const {p: room, u: at} = this.programs.room;
    gl.useProgram(room);
    for (const world of [this.world, this.rest, this.upper.world]) {
      if (!world) continue;
      gl.bindVertexArray(world.vao);
      for (const c of world.chunks) {
        if (!c.house || !inReach(c) || !seen(c)) continue;
        const h = c.house, part = House.partOf(h.plan, c.level), low = House.lowFloors(h.plan.floors);
        gl.uniform4f(at.uHouse, h.x, h.y, part.sx / 100, part.sy / 100);
        gl.uniform2f(at.uFront, h.plan.style, low < h.plan.floors ? low : -1);
        gl.drawElements(gl.TRIANGLES, c.count, gl.UNSIGNED_INT, c.first * 4);
      }
    }
    // Blades of grass, where no snow lies on them.
    const blades = this.fine && this.turf && eye[2] < 14 && C.mapNow().snow < 0.3 && C.mapNow().beyond !== VOLCANO && C.mapNow().beyond < MOON;
    if (blades && this.green(eye, 16)) {
      const {p: grass, u} = this.programs.grass, side = 150;
      gl.useProgram(grass);
      gl.uniform3fv(u.uForward, cam.forward);
      gl.uniform4f(u.uTurfAt, ...this.turf.at, 2, C.KERB);
      gl.uniform2f(u.uGrid, side, 0.21);
      this.bind(16, this.turf.texture);
      gl.bindVertexArray(this.empty);
      gl.drawArraysInstanced(gl.TRIANGLES, 0, 36, side * side);
    }
    this.drawPanels();
    this.drawShades(view);

    // The sky only where nothing else is.
    const sky = this.programs.sky;
    gl.useProgram(sky.p);
    gl.uniform3fv(sky.u.uForward, cam.forward);
    gl.uniform3fv(sky.u.uRight, cam.right);
    gl.uniform3fv(sky.u.uUp, cam.up);
    gl.uniform2f(sky.u.uLens, lx, ly);
    gl.depthMask(false);
    gl.bindVertexArray(this.empty);
    gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);

    const name = this.programs.name;
    gl.useProgram(name.p);
    gl.uniformMatrix4fv(name.u.uView, false, view);
    gl.uniform1f(name.u.uRows, this.names.rows);
    this.bind(3, this.names.texture);
    gl.bindVertexArray(this.names.vao);
    gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, this.names.n);

    gl.bindVertexArray(this.empty);
    gl.enable(gl.BLEND);
    if (glass) {
      const {p: pane, u} = this.programs.glass, broken = [...game.broken.values()].map(q => [Math.hypot(q.x - eye[0], q.y - eye[1]), q]).filter(q => q[0] < glass).sort((a, b) => a[0] - b[0]).slice(0, 16);
      gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ZERO, gl.ONE);
      gl.useProgram(pane);
      gl.uniform1i(u.uBrokenCount, broken.length);
      if (broken.length) gl.uniform4fv(u.uBroken, broken.flatMap(([, q]) => [q.x, q.y, q.z, 1]));
      this.drawHouses(this.houses.close);
      gl.bindVertexArray(this.empty);
    }
    if (this.props.clear_.lists[VISOR].n) { // the glass of the helmets
      gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ZERO, gl.ONE);
      gl.useProgram(this.programs.prop.p);
      this.drawBatches(this.visors);
      gl.bindVertexArray(this.empty);
    }
    const puff = this.programs.puff;
    if (this.puffs.length) {
      gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ZERO, gl.ONE);
      gl.useProgram(puff.p);
      gl.uniformMatrix4fv(puff.u.uView, false, view);
      for (const q of this.puffs) {
        gl.uniform3f(puff.u.uAt, q.x - cam.up[0] * q.size / 2, q.y - cam.up[1] * q.size / 2, q.z - cam.up[2] * q.size / 2);
        gl.uniform3f(puff.u.uAcross, ...cam.right.map(v => v * q.size));
        gl.uniform3f(puff.u.uAlong, ...cam.up.map(v => v * q.size));
        const share = q.life / q.full, hot = (q.hot || 0) * share ** 1.5;
        gl.uniform4f(puff.u.uColor, q.tone + hot * 7, q.tone + hot * 3.4 * (0.25 + 0.75 * share), q.tone + hot * 0.9 * share * share, (q.thick || 0.4) * Math.min(1, share * 1.5));
        gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
      }
    }
    // The weather of the map.
    const map = C.mapNow(), fall = !game.zombies && map.air ? Math.round([0, 2600, 3200, 420, 300, 46, 1500][map.air] * map.thick * (this.low ? 0.4 : 1)) : 0;
    if (fall) {
      const {p: program, u} = this.programs.weather, k = 0.30 + 0.55 * map.power;
      gl.blendFuncSeparate(gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA, gl.ZERO, gl.ONE);
      gl.useProgram(program);
      gl.uniformMatrix4fv(u.uView, false, view);
      gl.uniform3fv(u.uEye, eye); gl.uniform3fv(u.uAcross, cam.right); gl.uniform3fv(u.uUpward, cam.up);
      gl.uniform1f(u.uTime, time % 3600); gl.uniform1i(u.uKind, map.air); gl.uniform3f(u.uLight, k, k, k);
      gl.uniform1i(u.uRoomCount, rooms.length);
      if (rooms.length) { gl.uniform4fv(u.uRooms, rooms.flatMap(q => q.place)); gl.uniform2fv(u.uRoomSpans, rooms.flatMap(q => q.span)); }
      gl.drawArraysInstanced(gl.TRIANGLE_STRIP, 0, 4, fall);
    }
    // Beams of light stand over what has to be found.
    const beam = this.programs.beam;
    gl.blendFunc(gl.ONE, gl.ONE);
    gl.useProgram(beam.p);
    gl.uniformMatrix4fv(beam.u.uView, false, view);
    for (const b of this.beams) {
      const d = Math.hypot(b.x - eye[0], b.y - eye[1]), wide = b.wide * (1 + d * 0.012), fade = Math.min(1, d / 4) * b.strength;
      gl.uniform3f(beam.u.uAt, b.x, b.y, 0.5 + (b.z || 0));
      gl.uniform3f(beam.u.uAcross, cam.right[0] * wide, cam.right[1] * wide, 0);
      gl.uniform3f(beam.u.uAlong, 0, 0, b.tall);
      gl.uniform3f(beam.u.uColor, b.color[0] * fade, b.color[1] * fade, b.color[2] * fade);
      gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
    }
    gl.disable(gl.BLEND);
    gl.disable(gl.DEPTH_TEST);

    gl.bindFramebuffer(gl.READ_FRAMEBUFFER, this.main.frame);
    gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, this.picture.frame);
    gl.blitFramebuffer(0, 0, this.main.w, this.main.h, 0, 0, this.main.w, this.main.h, gl.COLOR_BUFFER_BIT | (this.corners ? gl.DEPTH_BUFFER_BIT : 0), gl.NEAREST);
    gl.invalidateFramebuffer(gl.READ_FRAMEBUFFER, [gl.COLOR_ATTACHMENT0, gl.DEPTH_ATTACHMENT]);
    const {down, up, final, meter} = this.programs;
    if (this.corners) {
      const {corners} = this.programs;
      gl.useProgram(corners.p);
      gl.uniform3f(corners.u.uLens, lx, ly, 0);
      gl.uniform3fv(corners.u.uForward, cam.forward);
      gl.uniform3fv(corners.u.uRight, cam.right);
      gl.uniform3fv(corners.u.uUp, cam.up);
      this.bind(3, this.picture.texture);
      this.bind(9, this.picture.depth);
      this.full(corners, this.corners);
      this.bind(10, this.corners.texture);
      this.bind(14, this.mirror.texture);
    }
    if (this.fine && this.used) { // the eye needs about a second to get used to another light
      this.bind(3, this.picture.texture);
      gl.useProgram(meter.p);
      gl.uniform1f(meter.u.uTime, time % 10);
      gl.enable(gl.BLEND);
      gl.blendFunc(gl.CONSTANT_ALPHA, gl.ONE_MINUS_CONSTANT_ALPHA);
      gl.blendColor(0, 0, 0, this.used.fresh ? 1 : Math.min(1, dt * 2.2));
      this.used.fresh = false;
      this.full(meter, this.used);
      gl.disable(gl.BLEND);
      gl.blendFunc(gl.ONE, gl.ONE);
      this.bind(15, this.used.texture);
    }
    let from = this.picture;
    this.bloom.forEach((t, k) => {
      gl.useProgram(down.p);
      gl.uniform1f(down.u.uFirst, k ? 0 : 1);
      this.bind(3, from.texture);
      this.full(down, t);
      from = t;
    });
    gl.enable(gl.BLEND);
    for (let k = this.bloom.length - 1; k > 0; --k) { this.bind(3, this.bloom[k].texture); this.full(up, this.bloom[k - 1]); }
    gl.disable(gl.BLEND);
    gl.useProgram(final.p);
    const hurt = Math.max(0, 1 - (game.real - p.hurtAt) * 2) * (this.calm ? 0.35 : 0.8) + (p.health < 45 && !look ? 0.3 : 0);
    gl.uniform1f(final.u.uGlow, game.glow);
    gl.uniform1f(final.u.uCorners, this.corners ? 1 : 0);
    gl.uniform1f(final.u.uFine, this.fine && this.corners ? 1 : 0);
    const tint = (color, k) => { const mean = (color[0] + color[1] + color[2]) / 3 || 1; return color.map(v => 1 + (Math.min(1.6, Math.max(0.5, v / mean)) - 1) * k); };
    gl.uniform3fv(final.u.uCool, tint(this.light.uSkyLight, game.zombies ? 0 : 0.22));
    gl.uniform3fv(final.u.uWarm, tint(this.light.uSunLight, game.zombies ? 0 : 0.14));
    gl.uniform1f(final.u.uHurt, look ? 0 : Math.min(1, hurt));
    gl.uniform1f(final.u.uCalm, this.calm ? 1 : 0);
    gl.uniform1f(final.u.uFade, game.respawn > 0 ? Math.max(0, 1 - game.respawn / 0.7) * (this.calm ? 0.4 : 0.9) : 0);
    gl.uniform1f(final.u.uTime, time % 10);
    this.bind(3, this.picture.texture);
    this.bind(4, this.bloom[0].texture);
    this.full(final, null);
  }

  /** Puts the figures and things into the scene; returns the lamps, the most important first. */
  fill(game, cam, look) {
    const s = this.scene, props = this.props, crowd = this.crowd, p = game.player, eye = cam.eye, lamps = [], time = game.time, {lx, ly} = this.view;
    // The face of the player: what happens to him or her is seen in it.
    const mine = (hat, mood) => {
      const c = game.outfit || PLAIN, hats = hat || (c.cap || c.worn.some(w => w.head && w.mesh !== 'wearShades' && w.mesh !== 'wearRoundGlasses' && w.mesh !== 'wearGoggles') ? 1 : 0), won = game.state === 'complete' && (!game.royale || game.royale.match.place === 1);
      return headOf(p, !game.man, mood || moodOfPlayer({down: p.dead, hurt: game.real - p.hurtAt, health: p.health / p.maxHealth, falls: p.z - (p.foot ?? p.z) > 0.9, aims: p.aiming || p.combat, sprints: p.sprinting, talks: !!game.talks.chat, won}), game.real, {talks: !!game.talks.chat, hat: hats, face: ownFace(c.face || 0, !game.man)});
    };
    s.clear(); props.clear(); props.clear_.clear(); crowd.clear();
    const space = C.mapNow().beyond >= MOON; // people wear suits
    this.beams = [];
    const shades = this.shades.rows = [], broken = game.breaches.faces;
    const seen = (x, y, z, up = home) => game.walls.sees(eye[0], eye[1], eye[2] < 4.1 || up ? eye[2] : 4.1, x, y, up ? z : Math.min(z, 4.1));
    const gold = [1, 0.55, 0.14], wideX = Math.hypot(1, lx), wideY = Math.hypot(1, ly), f = cam.forward, rt = cam.right, up = cam.up;
    /** Distance if a ball is in the picture or so near that its shadow may be, else 0. */
    const shown = (x, y, z, r, reach, near = 34) => {
      const a = x - eye[0], b = y - eye[1], c = z - eye[2], d = Math.hypot(a, b);
      if (d > reach) return 0;
      if (d < near) return d || 0.01;
      const w = a * f[0] + b * f[1] + c * f[2];
      return w > -r && Math.abs(a * rt[0] + b * rt[1]) < w * lx + r * wideX && Math.abs(a * up[0] + b * up[1] + c * up[2]) < w * ly + r * wideY ? d : 0;
    };

    // What stands in the city.
    const near2 = look ? 1 : game.cam.zoom, k = (this.low ? 0.6 : 1) * Math.min(near2, 3), deep = eye[0] > 40 && eye[2] < 5, home = game.indoors.at(eye[0], eye[1]), level = home ? Math.max(0, Math.floor((eye[2] - C.KERB) / C.FLOOR)) : 0;
    for (const list of [this.items, this.upper.items]) for (const i of list) {
      if (deep && i.x < -20 && !i.tree) continue;
      if (i.room && (i.room === home ? Math.abs(i.floor - level) > 2 : (i.floor >= ALWAYS ? list === this.items : level > 3) || (i.floor && Math.hypot(i.x - eye[0], i.y - eye[1]) > 30))) continue; // the other floors of other houses are only painted
      const d = shown(i.x, i.y, i.z, i.r, i.reach * k);
      if (!d || (i.tree && d < i.r * 0.75 && eye[2] > i.r * 0.35)) continue; // not from inside the leaves
      if (i.light) i.row[15] = C.signal(i.light.node, i.light.dir, time);
      if (i.hangs && broken.size && this.fallen(broken, i)) continue;
      if (i.shade) shades.push(i.shade);
      props.add(i.simple && d > 46 * k ? i.simple : i.name, i.row);
    }
    for (const i of this.ruins) if (shown(i.x, i.y, i.z, 1.3, 70 * k)) props.add(i.name, i.row);
    // Landmarks, containers, bridges: [shape, x, y, z, size x, y, z, turn, colour, light, solid], see TTMap::Parts.
    if (!deep) for (const [shape, x, y, z, sx, sy, sz, turn, color, glow] of this.city.parts) {
      if (!shown(x, y, z + sz / 2, Math.hypot(sx, sy, sz) / 2, Math.min(1200, (60 + 60 * Math.max(sx, sy, sz)) * k))) continue;
      const g = frame(x, y, z, turn * Math.PI / 180), shine = glow ? color.map(v => v * glow) : undefined;
      if (shape === 2 || shape === 3) { const l = shape === 2 ? 'cone' : 'pyramid'; s.put(l, g, 0, 0, 0, sx, sy, sz, color, 0.8, shine); }
      else if (shape === 5) s.put('ball', g, 0, 0, 0, sx, sy, 2 * sz, color, 0.35, shine); // a dome: the upper half of a ball
      else s.put(shape === 1 ? 'rod' : shape === 4 ? 'container' : 'box', g, 0, 0, sz / 2, sx, sy, sz, color, shape === 4 ? 0.55 : 0.75, shine);
    }
    // The leaves of the doors slide into the walls.
    for (const h of game.indoors.close || []) h.doors.forEach((d, n) => {
      const x = d.x / 100 - d.ox * 0.12, y = d.y / 100 - d.oy * 0.12;
      if (!shown(x, y, 1.3, 1.6, 60)) return;
      const yaw = Math.atan2(d.oy, d.ox), open = game.indoors.state[h.n].doors[n], side = 0.82 + open * open * (3 - 2 * open) * 0.77, cs = Math.cos(yaw), sn = Math.sin(yaw);
      props.put(inBase(h, 'doorleaf'), frame(x - sn * side, y + cs * side, C.KERB, yaw));
      props.put(inBase(h, 'doorleaf'), put.twist(frame(x + sn * side, y - cs * side, C.KERB, yaw), Math.PI));
    });
    // Cars.
    const blink = Math.floor(game.real * 4) % 2, near = [];
    for (const c of game.traffic.cars) {
      const K = c.kind, L = K.load, d = shown(c.x, c.y, 0.8, K.long + 0.6, 260) || (L && shown(c.x - Math.cos(c.turned) * 5, c.y - Math.sin(c.turned) * 5, 1.8, 5.2, 260));
      if (!d) continue;
      const flat = frame(c.x, c.y, c.z, c.yaw), body = put.roll(put.tilt(frame(c.x, c.y, c.z, c.yaw), c.pitch), c.lean), siren = c.siren ? (this.calm ? 6 : blink ? 2 : 4) : 0;
      if (d < 80) shades.push([c.x, c.y, c.z + 0.05, c.yaw, K.long - 0.05, K.wide - 0.09, 0.35, 0.6]);
      props.put('car' + (c.model < 5 ? c.model : K.shape), body, c.paint, (c.braking ? 1 : 0) + siren + (c.police ? 8 : 0));
      if (c.police) props.put('skid', c.model ? put.move(body, -0.92, 0, 2.36) : put.move(body, -0.12, 0, 1.43), undefined, siren);
      const [tyre, size] = TYRES[K.tyre], turned = (hub, side) => put.grow(put.tilt(side > 0 ? hub : put.twist(hub, Math.PI), side > 0 ? -c.rolled : c.rolled), K.radius / size);
      if (d < 140) K.axles.forEach((x, k) => {
        if (!K.track) { props.put(tyre, turned(put.twist(put.move(body, x, 0, K.radius), k ? 0 : c.steer), 1)); return; }
        for (const side of [-1, 1]) {
          props.put(tyre, turned(put.twist(put.move(flat, x, side * K.track, K.radius), k ? 0 : c.steer), side));
          if (k && K.tyre === 1 && d < 45) props.put(tyre, turned(put.move(flat, x, side * (K.track - 0.3), K.radius), side)); // two next to each other
        }
      });
      if (L) {
        const [hx, hy] = c.hitch, t = frame(hx, hy, c.z, c.turned);
        if (d < 90) shades.push([hx - Math.cos(c.turned) * 3.6, hy - Math.sin(c.turned) * 3.6, c.z + 0.05, c.turned, 4.3, 1.08, 0.4, 0.55]);
        props.put('car' + L.shape, t, c.load, c.braking ? 1 : 0);
        if (d < 140) for (const x of L.axles) for (const side of [-1, 1]) { props.put(tyre, turned(put.move(t, -x, side * K.track, K.radius), side)); if (d < 45) props.put(tyre, turned(put.move(t, -x, side * (K.track - 0.3), K.radius), side)); }
      }
      // Who sits in the open. The helmet has the colour of the machine.
      const sits = K.seat && d < 130 && !crowd.full ? {ride: K.ride, steer: c.steer, time, far: d > 16, far2: d > 70, space, speed: 0, walked: 0, gun: -1, helmet: K.seat === 1 ? c.paint : null} : null;
      if (sits && c.player && !p.dead) drawPlayer(s, crowd, props, body, {...sits, far: false, far2: false, man: game.man, look: game.outfit || PLAIN, head: mine(K.seat === 1 ? 2 : 0), torch: 0, flinch: Math.max(0, 1 - (game.real - p.hurtAt) * 4)});
      else if (sits && c.driver && c.rider) drawPerson(s, crowd, props, body, {...sits, head: headOf(c.rider, c.rider.woman, K.seat === 1 ? MOOD.focus : MOOD.calm, time, {hat: K.seat === 1 ? 2 : 0})}, c.rider);
      if (siren && d < 60) near.push({d: d * 0.5, x: c.x, y: c.y, z: 2.2, reach: 13, color: siren === 2 ? [5, 0.3, 0.2] : [0.3, 0.8, 6]});
    }
    // People.
    const bodies = [];
    for (const o of game.traffic.people) { const d = shown(o.x, o.y, 1, 1.2, 130 * k, 25); if (d) bodies.push({d, o}); }
    bodies.sort((a, b) => a.d - b.d);
    for (const {d, o} of bodies.slice(0, 48)) {
      const talks = o.talk > 0 && time % 7 < 4.6 || game.real - (o.spokeAt ?? -9) < 2.2, mood = moodOfPerson({down: o.down > 0, hurt: time - (o.hitAt ?? -99), flees: o.state === 'flee', fright: time - (o.scaredAt ?? -99), hunts: !!(o.engaged && o.cop) || !!o.aiming, shoots: time - o.shotAt < 0.25, talks: talks || o.phone, rests: faceOf(o, o.woman).rests});
      const head = headOf(o, o.woman, mood, time, {talks, hat: o.cop || o.cap || o.worn?.some(w => w.head) ? 1 : 0});
      const down = o.down ? Math.min(1, (time - o.downAt) * 2.6, o.down * 1.6) : 0;
      if (d < 40 && !down) shades.push([o.x, o.y, o.z + 0.03, 0, 0.22, 0.22, 0.22, 0.5]);
      drawPerson(s, crowd, props, frame(o.x, o.y, o.z, o.yaw, o.tall), {space, speed: down ? 0 : o.speed, walked: o.walked, aim: o.aiming, pitch: o.pitch, gun: o.cop && o.engaged && game.traffic.level > 1 ? 0 : -1, kick: Math.max(0, 1 - (time - o.shotAt) * 8), time: time + o.walked, phone: o.phone && !down && o.state !== 'flee', head, down, far: d > 16, far2: d > 70, ...(o.busker && !down && o.state !== 'flee' ? {arms: strum(time)} : {})}, o);
    }

    if (!p.car && (look ? !look.empty : game.cam.distance > 0.75)) {
      const down = p.dead ? Math.min(1, (game.real - p.deadAt) * 2.2) : 0;
      const shows = p.shows; // the pose for a photo
      shades.push([p.x, p.y, (p.foot ?? p.z) + 0.03, p.face, 0.22 + 0.55 * p.flat, 0.22 + 0.04 * p.flat, 0.22, 0.5 * Math.max(0, 1 - (p.z - (p.foot ?? p.z)))]);
      drawPlayer(s, crowd, props, frame(p.x, p.y, p.z, p.face), {...(shows ? {arms: shows.arms, tilt: shows.tilt, turn: -shows.turn} : {}), space: space && (!look || !!shows), speed: p.speed, walked: p.walked, low: shows ? 0 : p.low, flat: shows ? 0 : p.flat, slope: p.slope, slide: p.slide, aim: p.combat || p.ready || p.reloadEnd > 0 || (p.flat > 0 && p.weapon !== GRENADE), out: look ? 0 : 0.15, pitch: p.pitch, gun: game.explorer || (shows && !shows.weapon) ? -1 : p.weapon, kick: Math.max(0, 1 - (game.real - p.shotAt) * (p.weapon === GRENADE ? 2.4 : 8)), empty: !p.ammo[p.weapon].mag, torch: shows ? shows.torch : game.glow, time: game.real, calm: this.calm, down, man: game.man, look: game.outfit || PLAIN, head: mine(0, shows && (shows.mood ?? MOOD.smile)),
        load: p.reloadEnd ? Math.min(1, Math.max(0.001, 1 - (p.reloadEnd - p.own) / WEAPONS[p.weapon].reload)) : 0, flinch: Math.max(0, 1 - (game.real - p.hurtAt) * 4)});
    }
    const torch = p.shows ? p.shows.torch * 0.8 : game.glow;
    // The camera of a photo gives a little light, for the shadows below the eyes.
    if (p.shows) lamps.push({x: p.x + Math.cos(p.face - p.shows.turn) * 0.9, y: p.y + Math.sin(p.face - p.shows.turn) * 0.9, z: 1.62 + p.z, reach: 2.6, color: [0.3, 0.29, 0.27]});
    if (torch > 0.01) lamps.push({x: p.x + Math.cos(p.face) * 0.9, y: p.y + Math.sin(p.face) * 0.9, z: 1.9 + p.z, reach: 10, color: [1.1 * torch, 0.55 * torch, 0.14 * torch]});
    for (const q of this.flashes) {
      // A small hot core and tongues of fire, another star for every shot.
      const big = q.size * Math.min(1, Math.hypot(q.x - game.cam.x, q.y - game.cam.y, q.z - game.cam.z) / 2); // small when it is right before the camera
      s.put('ball', frame(q.x, q.y, q.z), 0, 0, 0, 0.06 * big, 0.06 * big, 0.06 * big, gold, 0.5, [22, 15, 7]);
      for (const [a, b, c] of q.rays) s.line([q.x, q.y, q.z], [q.x + a * big, q.y + b * big, q.z + c * big], 0.013 * big, gold, [16, 7, 1.8]);
      lamps.push({x: q.x, y: q.y, z: q.z, reach: 6, color: [1.7, 1, 0.38]});
    }
    for (const q of this.blazes) { const k = (q.life / 0.45) ** 2; lamps.push({x: q.x, y: q.y, z: q.z, reach: 17, color: [30 * k, 15 * k, 5 * k]}); }
    for (const q of this.burns) if (shown(q.x, q.y, q.z, 2, 60)) { const g = frame(q.x, q.y, q.z + 0.012, q.turn); s.put('rod', g, 0, 0, 0, q.size, q.size, 0.01, [0.035, 0.032, 0.03], 0.95); s.put('rod', g, 0, 0, 0.006, q.size * 0.55, q.size * 0.62, 0.01, [0.012, 0.011, 0.01], 0.95); }
    for (const q of game.blasts.flying) {
      const g = frame(q.x, q.y, q.z, Math.atan2(q.vy, q.vx));
      if (q.weapon === GRENADE) { props.put('gun4', put.tilt(g, q.age * -9 * Math.min(1, Math.hypot(q.vx, q.vy) / 6))); if (q.age % 0.3 < 0.12) s.put('ball', g, 0, 0, 0.05, 0.016, 0.016, 0.016, gold, 0.5, [9, 1.2, 0.4]); continue; }
      const h = put.tilt(g, Math.atan2(q.vz, Math.hypot(q.vx, q.vy)));
      props.put('rocket', h);
      s.put('ball', h, -0.5, 0, 0, 0.24, 0.055, 0.055, gold, 0.5, [16, 8, 2.4]);
      lamps.push({x: q.x, y: q.y, z: q.z, reach: 8, color: [3, 1.6, 0.6]});
    }
    const way = look ? null : game.throwWay();
    if (way) way.forEach(([x, y, z], k) => { const last = k === way.length - 1, r = (last ? 0.012 : 0.0036) * (2 + Math.hypot(x - eye[0], y - eye[1], z - eye[2])); if (k > 1 && (k % 2 || last)) s.put('ball', frame(x, y, z), 0, 0, 0, r, r, r, gold, 0.5, last ? [5, 2, 0.4] : [4, 2.3, 0.7]); });
    // A picture has room for a limited number of bodies: the nearest first.
    const machines = game.everyMachine.map(m => ({m, d: Math.hypot(m.x - eye[0], m.y - eye[1])})).filter(o => o.d <= 110 * Math.min(near2, 2));
    if (machines.length > 60) machines.sort((a, b) => a.d - b.d);
    for (const {m, d} of machines) {
      if (crowd.full) break;
      if (d > 11 && !seen(m.x, m.y, 1.4 + (m.z || 0), home || m.z > 1) && !seen(m.x, m.y, m.height + (m.z || 0), home || m.z > 1)) continue;
      if (d > 11 && (m.x - eye[0]) * f[0] + (m.y - eye[1]) * f[1] < 0) continue;
      if (d < 40 && !m.dead && !m.leap) shades.push([m.x, m.y, (m.z || 0) + 0.03, 0, 0.24 * m.size, 0.24 * m.size, 0.24 * m.size, 0.5]);
      if (m.person) {
        const down = m.dead ? Math.max(0.001, Math.min(1, (time - m.deadAt) * 1.6)) : 0;
        drawPerson(s, crowd, props, frame(m.x, m.y, m.z || 0, m.yaw, m.size), {space, speed: down ? 0 : m.speed / m.size, walked: m.walked / m.size, aim: !down && (m.aiming || (m.blade && m.hunting)), pitch: m.pitch, gun: down ? -1 : m.spec.gun, kick: Math.max(0, 1 - (time - m.shotAt) * (m.blade ? 3 : 8)),
          flinch: Math.max(0, 1 - (time - m.hitAt) * 4), load: 0, time: time + m.number, down, far: d > 18 * near2, far2: d > 70 * near2,
          head: headOf(m, m.person.woman, moodOfPerson({down: m.dead, hurt: time - m.hitAt, hunts: m.hunting, shoots: time - m.shotAt < 0.3, rests: MOOD.focus}), time, {hat: m.person.cap || m.person.worn?.some(w => w.head) ? 1 : 0})}, m.person);
        continue;
      }
      if (m.zombie) {
        m.arms = (m.arms || 0) + ((m.reach ? 1 : 0) - (m.arms || 0)) * (1 - Math.exp(-7.7 * this.passed));
        drawZombie(s, crowd, props, frame(m.x, m.y, m.z || 0, m.yaw, m.size), {type: m.type, scream: m.screams > 0, look: m.look, head: sleeperHead(m, Math.floor(m.look * 997) % 2 === 1, m.type, moodOfSleeper({off: m.dead, hurt: time - m.hitAt, hunts: m.hunting, strikes: m.screams > 0 || m.arms > 0.6 || time - m.shotAt < 0.5}), time), speed: m.speed / m.size, walked: m.walked / m.size, hunting: m.hunting, reach: m.arms, time, far: d > 18, kick: Math.max(0, 1 - (time - m.shotAt) * 3), flinch: Math.max(0, 1 - (time - m.hitAt) * 4), off: m.dead ? Math.max(0.001, (time - m.deadAt) / 1.6) : 0});
        continue;
      }
      drawMachine(s, crowd, props, frame(m.x, m.y, m.z || 0, m.yaw, m.size), {type: m.type, head: machineHead(m, m.type, moodOfMachine({off: m.dead, hurt: time - m.hitAt, hunts: m.hunting, seen: since(m, m.hunting, time), won: p.dead && d < 30}), time), shield: m.shield / m.shieldFull, struck: Math.max(0, 1 - (time - (m.shieldAt ?? -9)) * 6), gun: m.spec.gun, low: m.low, speed: m.speed / m.size, walked: m.walked / m.size, aim: m.aiming || (m.type === 3 && m.hunting), pitch: m.pitch, hunting: m.hunting, time, far: d > 18,
        kick: Math.max(0, 1 - (time - m.shotAt) * (m.type === 3 ? 3 : 8)), flinch: Math.max(0, 1 - (time - m.hitAt) * 4),
        load: m.loadEnd > time && !m.dead ? Math.max(0.001, (time - m.loadAt) / (m.loadEnd - m.loadAt)) : 0, off: m.dead ? Math.max(0.001, (time - m.deadAt) / 1.6) : 0, flash: !this.calm && time - m.hitAt < 0.07});
      if (!m.dead && d < 22) near.push({d, x: m.x + Math.cos(m.yaw) * 0.4, y: m.y + Math.sin(m.yaw) * 0.4, z: 1.2 * m.size + (m.z || 0), reach: 4.5, color: (m.hunting ? [1, 0.12, 0.06] : GLOWS[m.type]).map(v => v * 0.6)});
    }
    for (const c of game.clothes.list) {
      const d = Math.hypot(c.x - eye[0], c.y - eye[1]);
      if (d < 60) { drawClothes(props, c, game.real); this.beams.push({x: c.x, y: c.y, z: c.z, wide: 0.7, tall: c.indoors ? 2.4 : 3, color: [0.75, 0.3, 1.1], strength: 0.8}); }
    }
    for (const t of game.things) {
      const d = Math.hypot(t.x - eye[0], t.y - eye[1]), goal = t.kind === 'key' || t.kind === 'piece';
      if (goal) this.beams.push({x: t.x, y: t.y, wide: 1.1, tall: 26, color: [2.6, 1.35, 0.3], strength: 1});
      else if (d < 40) this.beams.push({x: t.x, y: t.y, z: t.z, wide: 0.6, tall: t.indoors ? 2.4 : 2.6, color: t.kind === 'health' ? [0.9, 0.14, 0.1] : t.kind === 'cash' ? [0.25, 0.85, 0.3] : t.kind === 'good' ? [0.95, 0.62, 0.2] : [0.25, 0.5, 0.95], strength: 0.8});
      if (d < 60) drawThing(s, props, t, game.real);
      if (goal && d < 25) near.push({d, x: t.x, y: t.y, z: 1.2, reach: 7, color: gold.map(v => v * 4)});
    }
    if (!look) {
      const job = game.errands, green = [0.3, 1.25, 0.45];
      for (const t of game.tale ? game.tale.shown : job.things) {
        const d = Math.hypot(t.x - eye[0], t.y - eye[1]);
        if (t.kind === 'tape') { if (d < 9) this.beams.push({x: t.x, y: t.y, z: t.z, wide: 0.5, tall: 1.6, color: [1.1, 0.45, 0.7], strength: 0.5 * (1 - d / 9)}); } // has to be found
        else if (t.kind !== 'beacon' || game.tale) this.beams.push({x: t.x, y: t.y, z: t.z, wide: 0.8, tall: 3 - 0.3 * !!t.level, color: green, strength: 0.8}); // that one has to be heard
        if (d < 60) drawThing(s, props, t, game.real);
      }
      if (job.posted) this.beams.push({x: job.post.at[0] / 100, y: job.post.at[1] / 100, wide: 1, tall: 16, color: green, strength: 0.8});
    }
    const maze = game.maze, bx = maze.x(maze.box), by = maze.y(maze.box), d = Math.hypot(bx - eye[0], by - eye[1]);
    if (!game.boxTaken) {
      const locked = game.job.keys > 0 && game.tokensLeft > 0, piece = game.job.pieces > 0;
      if (d < 70) {
        drawCase(s, frame(bx, by, 0, Math.PI), locked);
        drawCoin(s, frame(bx, by, 1.15 + Math.sin(game.real * 1.8) * 0.06, game.real * 1.1), piece ? 0.7 : 0.78, piece ? 3 : 0);
      }
      const color = locked ? [1.6, 0.2, 0.1] : [2.8, 1.5, 0.35];
      this.beams.push({x: bx, y: by, wide: 1.5, tall: 34, color, strength: 1});
      if (d < 30) near.push({d: d - 4, x: bx, y: by, z: 1.5, reach: 8.5, color: locked ? [4, 0.5, 0.2] : gold.map(v => v * 5.5)});
    } else if (game.state === 'escaping' && !p.car) drawCoin(s, frame(p.x - Math.cos(p.face) * 0.3, p.y - Math.sin(p.face) * 0.3, 1.3, p.face), 0.34);
    if (game.royale && !look) {
      // The ring: a fence of light, drawn where it is near.
      const r = game.royale.ring, gap = 5 / r.radius, off = Math.atan2(eye[1] - r.y, eye[0] - r.x), count = Math.min(Math.PI / gap, 30);
      if (Math.abs(Math.hypot(eye[0] - r.x, eye[1] - r.y) - r.radius) < 130) for (let q = -Math.floor(count); q < count; ++q) {
        const a = (Math.round(off / gap) + q) * gap;
        this.beams.push({x: r.x + Math.cos(a) * r.radius, y: r.y + Math.sin(a) * r.radius, wide: 1.6, tall: 17, color: r.closes ? [2.2, 0.62, 0.2] : [0.35, 1.1, 2], strength: 0.75});
      }
    }
    near.sort((a, b) => a.d - b.d);
    lamps.push(...near);

    // The gate comes down while it closes.
    const share = game.gateEnd > 0 ? 1 - game.gateLeft / game.gateTotal : 0;
    if (Math.abs(eye[0]) < 120 && share > 0) {
      const g = frame(0, 0, 0), z = 3.6 * (1 - share), tall = 3.6 - z;
      for (let i = -4; i <= 4; ++i) s.put('rod', g, 0, i * 0.46, z + tall / 2, 0.07, 0.07, tall, [0.1, 0.1, 0.1], 0.4, [0, 0, 0], 0.8);
      s.put('box', g, 0, 0, z + 0.06, 0.16, 4.1, 0.12, [0.5, 0.1, 0.05], 0.4, [5, 0.5, 0.15]);
    }
    if (!look && (game.state === 'goToMaze' || game.state === 'escaping')) this.beams.push({x: 0, y: 0, wide: 2.6, tall: eye[0] < -30 ? 90 : 22, color: game.state === 'escaping' ? [0.3, 1.7, 0.6] : [1.2, 0.66, 0.16], strength: 0.55});

    for (const b of game.kinds.beams) s.line(b.from, b.to, b.wide, gold, b.color);
    for (const q of game.kinds.spits) {
      s.line(q.was, [q.x, q.y, q.z], 0.06, [0.2, 0.4, 0.05], [0.5, 2.6, 0.3]);
      s.put('ball', frame(q.x, q.y, q.z), 0, 0, 0, 0.09, 0.09, 0.09, [0.2, 0.45, 0.06], 0.2, [0.4, 2, 0.25]);
      lamps.push({x: q.x, y: q.y, z: q.z, reach: 4, color: [0.25, 1.1, 0.15]});
    }
    for (const t of this.tracers) s.line(t.from, t.to, t.own ? 0.02 : 0.017, gold, t.own ? [11, 6.5, 2.2] : [11, 2.2, 0.8]);
    for (const m of this.marks) {
      if (Math.abs(m.x - eye[0]) + Math.abs(m.y - eye[1]) > 45) continue;
      const wide = 0.075 + 0.03 * m.turn, h = Math.max(0, m.hot) * 5, [a, b, c] = m.n.map(v => Math.abs(v) > 0.5 ? 0.012 : wide);
      s.put('ball', frame(m.x, m.y, m.z), 0, 0, 0, a, b, c, [0.05, 0.045, 0.04], 0.9, [h, h * 0.45, h * 0.1]);
    }
    for (const q of this.debris) if (shown(q.x, q.y, q.z, 0.3, 45)) s.put('box', put.tilt(frame(q.x, q.y, q.z, q.a), q.still ? 0 : q.a * 1.3), 0, 0, 0, ...q.size.map(v => v * Math.min(1, q.life * 1.5)), q.color, 0.95);
    for (const q of this.sparks) {
      if (Math.abs(q.x - eye[0]) + Math.abs(q.y - eye[1]) + Math.abs(q.z - eye[2]) < 1.3) continue; // too near
      const l = Math.hypot(...q.v) || 1, long = Math.min(0.16, 0.03 + l * 0.016) / l, k = Math.min(1, q.life * 4);
      s.line([q.x, q.y, q.z], [q.x - q.v[0] * long, q.y - q.v[1] * long, q.z - q.v[2] * long], 0.011 * k + 0.003, gold, q.color);
    }
    return lamps;
  }
  /** Place on the screen (0 to 1, y down), or behind: true. */
  project(x, y, z) {
    const {cam, lx, ly} = this.view, d = [x - cam.eye[0], y - cam.eye[1], z - cam.eye[2]], w = dot(cam.forward, d), sx = dot(cam.right, d) / lx, sy = dot(cam.up, d) / ly;
    return {x: 0.5 + sx / Math.max(Math.abs(w), 0.01) / 2, y: 0.5 - sy / Math.max(Math.abs(w), 0.01) / 2, behind: w < 0.1, side: sx};
  }
}
