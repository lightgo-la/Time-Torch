// The rules of Time Torch in JavaScript: a port of Source/TimeTorch/TTMazeLogic.h and TTStoryLogic.h.
// Tests/Web/rules.test.mjs compares it with the C++ version. Tables and texts come from data.mjs.
// Lengths are metres; x points north, y points east, the gate is at (0, 0).
import {LEVELS, JOBS, WEAPONS, ROBBERS, LINES, MORE_LINES, CROWD, HEIST, HERO, ZOMBIES, ZOMBIE_LINES, REGIONS, COUNTRIES, VOICES, COVER, KIND} from './data.mjs';
import {rule} from './laws.mjs';

export const CELL = 4.2, WALL = 0.4, WALL_HEIGHT = 4.2;
export const CHAPTERS = JOBS.length, NORMAL = 5;
export const DX = [1, 0, -1, 0], DY = [0, 1, 0, -1];

/** The same random numbers as TTMaze::Rng. */
export class Rng {
  constructor(seed) { this.s = (seed >>> 0) || 0x9E3779B9; }
  next() {
    let s = this.s;
    s ^= s << 13; s ^= s >>> 17; s ^= s << 5;
    return this.s = s >>> 0;
  }
  range(n) { return n <= 0 ? 0 : this.next() % n; }
  unit() { return (this.next() & 0xFFFFFF) / 0x1000000; }
}

// ---- the maze ----------------------------------------------------------------------------------
// A cell is a number: i * size + j, i counts north from the gate, j east.

/** Low walls on one side of straight corridors (TTCoverLogic.h): {c, x, y, alongX}, metres. The same for the same maze. */
export function barriers(maze) {
  let seed = 2166136261;
  for (const o of maze.open) seed = Math.imul(seed ^ o, 16777619) >>> 0;
  const r = new Rng(seed), out = [], beside = (CELL - WALL - COVER.barrier[0]) / 2;
  for (let c = 0; c < maze.open.length; ++c) {
    const open = maze.open[c] & 15;
    if ((open !== 5 && open !== 10) || c === maze.box || maze.manhattan(c, maze.entrance) < 3 || r.range(COVER.every)) continue;
    const side = r.range(2) ? beside : -beside, alongX = open === 10;
    out.push({c, x: maze.x(c) + (alongX ? side : 0), y: maze.y(c) + (alongX ? 0 : side), alongX});
  }
  return out;
}
/** Where one hides behind a barrier from somebody at x, y. */
/** The way there for somebody at mx, my: along the middle of the corridor, past the barrier when they stand on its other side. */
export function wayBehind(maze, b, mx, my, x, y) {
  const to = behind(b, x, y), cx = maze.x(b.c), cy = maze.y(b.c);
  return (b.alongX ? my > b.y !== to[1] > b.y : mx > b.x !== to[0] > b.x) ? [[cx, cy], b.alongX ? [cx, to[1]] : [to[0], cy], to] : [to];
}
export const behind = (b, x, y) => { const out = COVER.barrier[1] / 2 + 0.42; return b.alongX ? [b.x, b.y + (y > b.y ? -out : out)] : [b.x + (x > b.x ? -out : out), b.y]; };

export class Maze {
  constructor(size) {
    this.size = size;
    this.open = new Uint8Array(size * size); // bit d: passage in direction d
    this.entrance = size >> 1;
    this.box = 0;
    this.minY = -size * CELL / 2;
  }
  cell(i, j) { return i * this.size + j; }
  i(c) { return Math.floor(c / this.size); }
  j(c) { return c % this.size; }
  step(c, d) {
    const i = this.i(c) + DX[d], j = this.j(c) + DY[d];
    return i >= 0 && j >= 0 && i < this.size && j < this.size ? this.cell(i, j) : -1;
  }
  isOpen(c, d) { return (this.open[c] >> d & 1) === 1; }
  openCount(c) { let n = 0; for (let d = 0; d < 4; ++d) n += this.open[c] >> d & 1; return n; }
  carve(c, d) {
    this.open[c] |= 1 << d;
    const n = this.step(c, d);
    if (n >= 0) this.open[n] |= 1 << ((d + 2) & 3);
  }
  x(c) { return (this.i(c) + 0.5) * CELL; }
  y(c) { return this.minY + (this.j(c) + 0.5) * CELL; }
  at(x, y) {
    const i = Math.floor(x / CELL), j = Math.floor((y - this.minY) / CELL);
    return i >= 0 && j >= 0 && i < this.size && j < this.size ? this.cell(i, j) : -1;
  }
  inside(x, y, margin = 0) { const s = this.size * CELL; return x >= -margin && x <= s + margin && Math.abs(y) <= s / 2 + margin; }
  manhattan(a, b) { return Math.abs(this.i(a) - this.i(b)) + Math.abs(this.j(a) - this.j(b)); }

  distances(from) {
    const dist = new Int32Array(this.open.length).fill(-1), queue = new Int32Array(this.open.length);
    if (from < 0) return dist;
    let head = 0, tail = 0;
    queue[tail++] = from; dist[from] = 0;
    while (head < tail) {
      const c = queue[head++];
      for (let d = 0; d < 4; ++d) {
        if (!(this.open[c] >> d & 1)) continue;
        const n = this.step(c, d);
        if (n < 0 || dist[n] >= 0) continue;
        dist[n] = dist[c] + 1;
        queue[tail++] = n;
      }
    }
    return dist;
  }
  /** Shortest way from a to b, both included; empty if there is none. toB may hold distances(b). */
  path(a, b, toB) {
    if (a < 0 || b < 0) return [];
    const dist = toB || this.distances(b);
    if (dist[a] < 0) return [];
    const out = [a];
    let c = a;
    while (c !== b) {
      let next = -1;
      for (let d = 0; d < 4 && next < 0; ++d) {
        const n = this.isOpen(c, d) ? this.step(c, d) : -1;
        if (n >= 0 && dist[n] === dist[c] - 1) next = n;
      }
      if (next < 0) return [];
      out.push(c = next);
    }
    return out;
  }
  deadEnds() {
    const dist = this.distances(this.entrance), out = [];
    for (let c = 0; c < this.open.length; ++c) if (c !== this.entrance && c !== this.box && this.openCount(c) === 1) out.push(c);
    return out.sort((a, b) => dist[b] - dist[a]);
  }
  within(from, steps) {
    const out = [];
    this.distances(from).forEach((d, c) => { if (d >= 0 && d <= steps) out.push(c); });
    return out;
  }
}

export function mazeFor(seed, level) {
  const L = LEVELS[level], m = new Maze(L.cells), r = new Rng(seed);
  const visited = new Uint8Array(m.open.length), stack = [m.entrance];
  visited[m.entrance] = 1;
  while (stack.length) {
    let at = stack.length - 1;
    if (L.branch > 0 && r.unit() < L.branch) at = r.range(stack.length);
    const c = stack[at], options = [];
    for (let d = 0; d < 4; ++d) {
      const n = m.step(c, d);
      if (n >= 0 && !visited[n]) options.push(d);
    }
    if (!options.length) { stack.splice(at, 1); continue; }
    const d = options[r.range(options.length)];
    m.carve(c, d);
    const n = m.step(c, d);
    visited[n] = 1;
    stack.push(n);
  }
  for (let c = 0; c < m.open.length; ++c)
    for (let d = 0; d < 2; ++d) if (m.step(c, d) >= 0 && !m.isOpen(c, d) && r.unit() < L.braid) m.carve(c, d);
  m.carve(m.entrance, 2);
  let best = -1;
  m.distances(m.entrance).forEach((d, c) => { if (d > best) { best = d; m.box = c; } });
  return m;
}

export function placeRobbers(m, count, seed, minFromEntrance = 5, minSpacing = 3) {
  const out = [];
  if (count <= 0) return out;
  const toExit = m.path(m.box, m.entrance);
  out.push(toExit.length > 1 ? toExit[1] : m.box);
  const dist = m.distances(m.entrance), candidates = [];
  for (let c = 0; c < m.open.length; ++c) if (c !== m.box && dist[c] >= minFromEntrance) candidates.push(c);
  const r = new Rng(seed ^ 0xA5A5A5A5);
  for (let k = candidates.length - 1; k > 0; --k) {
    const o = r.range(k + 1), t = candidates[k];
    candidates[k] = candidates[o]; candidates[o] = t;
  }
  const add = c => {
    const far = out.length < count && dist[c] >= minFromEntrance && out.every(o => m.manhattan(c, o) >= minSpacing);
    if (far) out.push(c);
    return far;
  };
  const way = toExit.length - 1;
  for (const wanted of [minFromEntrance + 2, Math.trunc(way / 2)]) {
    let placed = false;
    for (let s = wanted; s < way && !placed; ++s) placed = add(toExit[way - s]);
    for (let s = wanted - 1; s > 0 && !placed; --s) placed = add(toExit[way - s]);
  }
  for (const c of candidates) add(c);
  return out;
}

export function placeSupplies(m, count, minSpacing = 4) {
  const out = [];
  for (const c of m.deadEnds()) {
    if (out.length >= count) break;
    if (out.every(o => m.manhattan(c, o) >= minSpacing)) out.push(c);
  }
  return out;
}

export function placeTokens(m, count) {
  const out = [];
  let spots = m.deadEnds();
  if (spots.length < count) spots = [...m.open.keys()].filter(c => c !== m.entrance && c !== m.box);
  const fromGate = m.distances(m.entrance), most = fromGate[m.box], known = [fromGate, m.distances(m.box)];
  while (out.length < count && spots.length) {
    let best = 0, bestNear = -1;
    spots.forEach((s, k) => {
      let near = Math.min(...known.map(d => d[s]));
      if (fromGate[s] > Math.trunc(most * 3 / 4)) near = 0;
      if (near > bestNear) { bestNear = near; best = k; }
    });
    out.push(spots[best]);
    known.push(m.distances(spots[best]));
    spots.splice(best, 1);
  }
  return out;
}

/** Shortest round trip: gate, all stops in the best order, the last one, gate. */
export function tourSteps(m, stops, last) {
  const far = new Map(), from = c => far.get(c) || far.set(c, m.distances(c)).get(c);
  let best = 1 << 20;
  const go = (at, left, sum) => {
    if (!left.length) best = Math.min(best, sum + from(at)[last] + from(last)[m.entrance]);
    left.forEach((c, k) => go(c, left.filter((_, n) => n !== k), sum + from(at)[c]));
  };
  go(m.entrance, stops, 0);
  return best;
}

// ---- levels, vaults, results -------------------------------------------------------------------

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));

export function forVault(vault, level) {
  const n = Math.max(1, vault) - 1, L = LEVELS[level], grown = Math.min(n, 8), here = rule(); // what the map makes of it
  return {
    robbers: Math.trunc((L.robbers * (8 - grown) + L.maxRobbers * grown + 7) / 8),
    accuracy: Math.min(1.2, 0.70 + 0.08 * n) * L.accuracy * here.accuracy,
    reaction: Math.max(0.6, 1.5 - 0.13 * n) * L.reaction * here.reaction,
    damage: Math.min(1.15, 0.70 + 0.07 * n) * L.damage * here.damage,
    size: L.size, health: L.health * here.health, speed: L.speed * here.speed, cadence: L.cadence, sight: L.sight * here.sight, radio: L.radio / 100, shooters: L.shooters, tactics: L.tactics
  };
}

const ROSTER = [4, 2, 2, 1, 1, 0, 0, 0, 3, 3], ORDER = [0, 5, 3, 6, 1, 8, 4, 7, 2, 9];
const SPECIAL = [7, 8, 6, 5], DEAD_KINDS = [KIND.bloater, KIND.screamer, KIND.spitter];
export function crewFor(vault, level) {
  const count = forVault(vault, level).robbers, out = [];
  for (let k = 0; k < count; ++k) out.push(ROSTER[ORDER[k === 0 ? 0 : 1 + (k - 1) % 9]]);
  for (let e = 1; e < LEVELS[level].elites && e * 6 < count; ++e) out[e * 6] = 4;
  // Every fifth one is of a special kind.
  const known = Math.max(0, Math.min(4, Math.trunc((level + 2 * (Math.max(1, vault) - 1)) / 2)));
  for (let k = 3; k < count && known > 0; k += 5) if (out[k] !== 4) out[k] = SPECIAL[(Math.trunc(k / 5) + Math.max(1, vault) - 1) % known];
  return out;
}

/** TTZombie::SkillFor and Horde: more of them, without a plan. */
export function zombieSkill(vault, level) {
  const d = forVault(vault, level);
  return {...d, tactics: 0, radio: d.radio * 0.5, robbers: Math.max(d.robbers, Math.min(ZOMBIES.most, Math.trunc(d.robbers * 8 / 5) + 2))};
}
/** Every sixth one is of a special kind; they come one after the other, on the harder levels at once. */
export function zombieKind(number, vault, level) {
  const known = Math.max(0, Math.min(3, Math.trunc((level + 2 * (Math.max(1, vault) - 1) + 1) / 2)));
  return known > 0 && number % 6 === 4 ? DEAD_KINDS[(Math.trunc(number / 6) + Math.max(1, vault) - 1) % known] : number % 4 === 3 ? 3 : 0;
}
export const hordeFor = (vault, level) => Array.from({length: zombieSkill(vault, level).robbers}, (_, k) => k % 8 === 0 && k / 8 < LEVELS[level].elites ? 4 : zombieKind(k, vault, level));
export const zombieLoot = (number, type) => ZOMBIES.loot[type === 4 ? 8 : number % 8];

export const jobFor = vault => JOBS[vault <= CHAPTERS ? Math.max(1, vault) - 1 : 1 + (vault - CHAPTERS - 1) % 4];
export const suppliesFor = level => Math.max(4, Math.trunc((LEVELS[level].cells - 9) / 2));
export const gateSeconds = (steps, level) => 10 + steps * CELL / 4 * 1.2 * clamp(LEVELS[level].par, 0.85, 1.5);
/** How far the alarm of the taken coin reaches: with a closing gate only the machines around hear it, from HARD on. */
export const coinAlarm = (vault, level) => jobFor(vault).gateCloses && level >= 10 ? 0.75 * Math.trunc(level / 5) * LEVELS[level].radio / 100 : 1e5;
export const parSeconds = (steps, robbers, level, tokens) => LEVELS[level].par * (12 + steps * CELL / 4 * 1.35 + 3.5 * robbers + 8 * tokens);
export function hitChance(type, distance) {
  const s = ROBBERS[type];
  return distance > s.range ? 0 : s.accuracy * clamp(1.2 - distance / s.range, 0.3, 1);
}

export const clock = s => `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, '0')}`;
export const RANKS = ['-', 'C', 'B', 'A', 'S'];
/** Does a machine that goes down now stay away after the next rewind, and keep its damage if it does not? On the upper levels always, below them from the third try on. */
export const REWINDS_UNTIL_HELP = 2;
export const staysHome = (level, rewinds) => LEVELS[level].staysHome || rewinds >= REWINDS_UNTIL_HELP;
export function rankFor(seconds, par, rewinds) {
  if (seconds <= 0 || par <= 0) return 0;
  const r = seconds / par + 0.35 * Math.max(0, rewinds);
  return r <= 1 && rewinds <= 0 ? 4 : r <= 1.6 ? 3 : r <= 2.6 ? 2 : 1;
}
export function scoreFor(vault, seconds, par, sent, rewinds, level) {
  const base = 1000 + 250 * (Math.max(1, vault) - 1), time = Math.trunc(Math.max(0, (2 * par - seconds) * 12));
  return Math.trunc(LEVELS[level].score * Math.max(Math.trunc(base / 2), base + time + 60 * sent - 300 * Math.max(0, rewinds)));
}

/** turn: how often it happened before. What happens often has other words the next time. */
export const linesFor = (moment, vault, explorer, turn = 0, zombies = false) => {
  if (zombies && ZOMBIE_LINES[moment]) return ZOMBIE_LINES[moment][(vault <= 17 ? vault : 6 + (vault - 6) % 12) - 1];
  const more = MORE_LINES[moment], k = more ? turn % (more.length + 1) : 0;
  return k ? more[k - 1] : LINES[moment][explorer ? 1 : 0][clamp(vault, 1, CHAPTERS + 1) - 1];
};
/** TTHero::Say: which recording is played and what the subtitle says. line: [speaker, text, recording] */
export const personal = ([speaker, text, id], name, man) => {
  const own = speaker === 'EMBER' || speaker === 'ELDER', out = name !== HERO.names[0] && text.includes(HERO.names[0]), tail = (man && own ? 'M' : '') + (out ? 'N' : '');
  return [speaker === 'EMBER' ? 'HERO' : speaker, out ? text.replace(HERO.names[0], () => name) : text, id + (tail && '_' + tail)];
};
/** TTHero::Clean: single spaces, no hidden signs, not too long; nothing left: the default name. */
export const cleanName = raw => {
  const seen = [...String(raw ?? '').normalize('NFC')].filter(c => { const u = c.codePointAt(0); return u >= 0x20 && !(u >= 0x7f && u <= 0x9f) && !(u >= 0x200b && u <= 0x200f) && !(u >= 0x2028 && u <= 0x202e) && !(u >= 0x2060 && u <= 0x206f) && !(u >= 0xd800 && u <= 0xf8ff) && u !== 0xad && u !== 0xfeff && u < 0xfff0; });
  return [...seen.join('').replace(/^ +/, '').replace(/ {2,}/g, ' ')].slice(0, HERO.longest).join('').trimEnd() || HERO.names[0];
};
/** The voice of a machine, a zombie or one of the people of a battle royale: the beginning of the names of the recordings. */
export const voiceOf = m => m.zombie ? (m.woman ? 'ZW_' : 'Z_') : m.who >= 0 ? `R${m.who}_` : VOICES.bots[m.type];
/** Two with the same voice do not sound the same. */
export const pitchOf = m => 0.93 + (m.number * 7 % 15) / 100;
/** TTStory::Music: which piece plays. The chase goes on for some seconds after the last machine gave up. */
export const CALM = 5;
export class Music {
  quiet = CALM; now = 'city';
  update(seconds, inVault, hunted, hasCoin) {
    this.quiet = hunted ? 0 : Math.min(CALM, this.quiet + seconds);
    return this.now = inVault && hasCoin ? 'escape' : this.quiet < CALM ? 'chase' : inVault ? 'vault' : 'city';
  }
}
export const nextSeed = seed => (Math.imul(seed, 747796405) + 2891336453) >>> 0;

// ---- the Time Torch ----------------------------------------------------------------------------

export const WORLD_LIT = 0.32, PLAYER_LIT = 0.80, MIN_FUEL = 0.12, LOW_FUEL = 0.22;
export class Torch {
  fuel = 1; lit = false; spent = false; refillScale = 1; burnScale = 1;
  /** Returns true when it was lit or went out. */
  update(seconds, wanted) {
    const was = this.lit;
    if (!wanted) this.spent = false;
    this.lit = wanted && !this.spent && (this.lit ? this.fuel > 0 : this.fuel >= MIN_FUEL);
    this.fuel += this.lit ? -seconds * this.burnScale / 5 : seconds / (14 * this.refillScale);
    if (this.fuel <= 0 && this.lit) { this.lit = false; this.spent = true; }
    this.fuel = clamp(this.fuel, 0, 1);
    return this.lit !== was;
  }
  refill(share) { this.fuel = clamp(this.fuel + share, 0, 1); }
}

// ---- age ---------------------------------------------------------------------------------------

/** Only the year is asked: count the younger possible age. Returns 'unknown', 'younger' or 'oldEnough'. */
export function audienceFor(birthYear, year, region) {
  if (!(birthYear >= year - 120 && birthYear <= year - 3)) return 'unknown';
  return Math.max(0, year - birthYear - 1) >= region.age ? 'oldEnough' : 'younger';
}

/** The region that is suggested for a language such as 'en-CA' or 'ja'. */
export function regionFor(language) {
  let country = '';
  try { country = new Intl.Locale(language).maximize().region || ''; } catch { /* no language or an unknown one */ }
  return REGIONS.find(r => r.code === (COUNTRIES[country] || country)) || REGIONS[REGIONS.length - 1];
}

export {LEVELS, JOBS, WEAPONS, ROBBERS, CROWD, HEIST, ZOMBIES};
