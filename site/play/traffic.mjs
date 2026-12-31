// Life in the city: cars, passers-by and the police. A port of TTVehicle, TTTrafficManager, TTPedestrian, TTPoliceOfficer and
// TTWantedSystem (Source/TimeTorch) without a physics engine: a car is four tyres and a box on flat ground.
// Nobody dies here: who is hit too hard lies down for some seconds and gets up again.
import * as C from './city.mjs';
import {CALLS, CARS, CROWD, FOLK, KERB, LONG, SHOUTS, TRAILERS} from './data.mjs';
import {clothe, roleOf} from './folk.mjs';
import {rayBody, cone} from './walls.mjs';

const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const rand = (a, b) => a + Math.random() * (b - a);
const pick = list => list[Math.floor(Math.random() * list.length)];
const angle = a => Math.atan2(Math.sin(a), Math.cos(a));
const turn = (from, to, share) => from + angle(to - from) * Math.min(1, share);

export const LIMITS = {cars: 22, people: CROWD.people, parked: 10, patrol: CROWD.patrol};
const round = (from, to, r) => { const n = Math.max(3, Math.ceil((from - to) / (r * 1.75)) + 1); return Array.from({length: n}, (_, k) => from - (from - to) * k / (n - 1)); };
/**
 * The kinds of TTCarLogic.h and what follows from their measures: base and mid are half of the way between the axles and the place in its middle (the first five share those of the specification),
 * balls the places of the round bodies that stand for the box, tail those of the trailer behind its hitch, ends how far the whole thing reaches ahead and back.
 */
export const MODELS = CARS.map((k, n) => {
  const rear = k.rear2 ? (k.rear + k.rear2) / 2 : k.rear, load = TRAILERS[k.trailer], axles = [k.front, k.rear, ...(k.rear2 ? [k.rear2] : [])];
  return {...k, axles, base: n < 5 ? 1.4 : (k.front - rear) / 2, mid: n < 5 ? 0 : (k.front + rear) / 2, balls: round(k.long - k.wide, k.wide - k.long, k.wide), load, back: load ? load.tail - load.hitch : k.long, isLong: k.long > 3 || !!load, lane: k.wide > 1 ? 3.2 : C.LANE,
    tail: load ? round(-load.skirt, load.wide - load.tail, load.wide) : [], axle: load ? (load.axles[0] + load.axles[1]) / 2 : 1};
});
const POLICE = 0, POLICE_ROVER = CARS.findIndex(k => k.shape === 'Rover'), TAXI = CARS.findIndex(k => k.name === 'TAXI');
/** A kind for a random number, as often as it is common there; isLong: whether one with a trailer may come. */
export function pickKind(space, random, isLong) {
  const share = k => k.trailer >= 0 && !isLong ? 0 : space ? k.space : k.earth;
  let left = random % CARS.reduce((sum, k) => sum + share(k), 0);
  return CARS.findIndex(k => share(k) > 0 && (left -= share(k)) < 0);
}
/** What stands at the kerb near the start: a car, something on two wheels, a truck and more. */
export const parkedKind = (space, place, random) => place < 4 ? KERB[space ? 1 : 0][random % 2][place] : pickKind(space, random, false);
const dice = () => Math.floor(Math.random() * 2 ** 31);
const PAINTS = [[0.55, 0.04, 0.04], [0.05, 0.12, 0.45], [0.02, 0.02, 0.02], [0.75, 0.75, 0.75], [0.85, 0.55, 0.05], [0.07, 0.30, 0.12], [0.35, 0.35, 0.37], [0.90, 0.90, 0.88], [0.30, 0.05, 0.35]];

export const maxSteer = speed => (35 - 23 * Math.min(1, speed / 30)) * Math.PI / 180;
/** Steering (-1 to 1, + is right) that turns a car towards a point. */
export const steerTowards = (car, x, y) => clamp(angle(Math.atan2(y - car.y, x - car.x) - car.yaw) / (Math.PI / 6), -1, 1);
export const throttleFor = (target, speed) => { const t = clamp((target - speed) / 4, -1, 1); return t < 0 && speed < 0.8 ? 0 : t; };

export class Car {
  constructor(x, y, yaw, police, model = pickKind(C.inSpace(), dice(), false)) {
    this.model = police ? C.inSpace() ? POLICE_ROVER : POLICE : model;
    const K = this.kind = MODELS[this.model];
    this.paint = police ? [0.82, 0.83, 0.85] : this.model === TAXI ? [0.95, 0.55, 0.02] : pick(PAINTS);
    this.load = pick(PAINTS); // of the trailer
    this.turned = yaw;        // the trailer
    Object.assign(this, {x, y, yaw, police, vx: 0, vy: 0, spin: 0, steer: 0, throttle: 0, wheel: 0, brake: true, braking: false, slip: 0, rolled: 0, damage: 0, z: C.groundAt(x, y),
      mode: 'parked', driver: false, player: false, cruise: police ? 10 : rand(9.5, 12.5) * K.cruise, route: [], at: 0, from: 0, to: 0, next: 0, pass: null, passTime: 0, back: 0, stuck: 0, jam: 0, jamX: x, jamY: y, waits: false, repath: 0, lean: 0, pitch: 0, hitAt: -9, sent: false, siren: false, phase: Math.random()});
  }
  get speed() { return this.vx * Math.cos(this.yaw) + this.vy * Math.sin(this.yaw); }
  get fast() { return Math.hypot(this.vx, this.vy); }

  /** Where the trailer hangs. */
  get hitch() { return [this.x + Math.cos(this.yaw) * this.kind.load.hitch, this.y + Math.sin(this.yaw) * this.kind.load.hitch]; }

  /** Forces of the four tyres, as TTVehicle::UpdatePhysics does with equal load on each. */
  drive(dt) {
    const K = this.kind, c = Math.cos(this.yaw), s = Math.sin(this.yaw), speed = this.speed, v = this.fast;
    this.steer += (this.wheel * maxSteer(Math.abs(speed)) * K.steer / 35 - this.steer) * Math.min(1, 8 * dt);
    const t = this.throttle;
    let push = 0, brake = 0;
    if (t > 0.05) { if (speed > -0.8) push = t * K.push; else brake = t * K.brake; }
    else if (t < -0.05) { if (speed > 0.8) brake = -t * K.brake; else push = t * Math.min(3.5, K.push * 0.6); }
    else brake = 1.2;
    if (this.brake && Math.abs(t) < 0.05) brake = Math.max(brake, K.brake / 2);
    this.braking = brake > 2;
    let ax = 0, ay = 0, torque = 0;
    this.slip = 0;
    for (const front of [1, 0]) {
      const lx = K.mid + (front ? K.base : -K.base), a = this.yaw + (front ? this.steer : 0), wc = Math.cos(a), ws = Math.sin(a), locked = this.brake && !front && Math.abs(speed) > 1;
      const px = this.vx - this.spin * s * lx, py = this.vy + this.spin * c * lx, along = px * wc + py * ws, across = -px * ws + py * wc; // left and right wheel together
      let f = push / 2 - (along >= 0 ? 1 : -1) * (brake / 2 + (locked ? 9 : 0)) * Math.min(1, Math.abs(along) / 0.5), g = -across * 5 * (locked ? 0.25 : 1);
      const most = 1.3 * 9.8 / 2, m = Math.hypot(f, g);
      if (m > most) { f *= most / m; g *= most / m; }
      if (!front) this.slip = Math.abs(across);
      const fx = f * wc - g * ws, fy = f * ws + g * wc;
      ax += fx; ay += fy;
      torque += (c * lx) * fy - (s * lx) * fx;
    }
    ax -= this.vx * v * K.drag; ay -= this.vy * v * K.drag;
    this.vx += ax * dt; this.vy += ay * dt;
    this.spin = (this.spin + torque / K.inertia * dt) * Math.max(0, 1 - 0.6 * dt);
    if (this.brake && Math.abs(t) < 0.05 && this.fast < 0.25) { this.vx = this.vy = 0; this.spin *= 0.5; }
    if (K.load) { // the axles of the trailer roll, they do not slide
      const hx = this.vx - this.spin * s * K.load.hitch, hy = this.vy + this.spin * c * K.load.hitch;
      this.turned = angle(this.turned + (-hx * Math.sin(this.turned) + hy * Math.cos(this.turned)) / K.axle * dt);
    }
    this.x += this.vx * dt; this.y += this.vy * dt;
    this.yaw = angle(this.yaw + this.spin * dt);
    if (K.load) this.turned = angle(this.yaw + clamp(angle(this.turned - this.yaw), -LONG.fold, LONG.fold));
    if (!(this.brake && Math.abs(t) < 0.05)) this.rolled += speed * dt / K.radius;
    const k = Math.min(1, 7 * dt), side = -ax * s + ay * c, ahead = ax * c + ay * s;
    // Something on two wheels leans into the curve, everything else out of it.
    this.lean += ((K.track ? clamp(side * 0.006 * Math.min(1.6, K.high / 1.6), -0.07, 0.07) : clamp(-this.spin * speed / 9.8, -0.75, 0.75)) - this.lean) * k;
    this.pitch += (clamp(ahead * 0.005, -0.05, 0.05) - this.pitch) * k;
    this.z += (C.groundAt(this.x, this.y) - this.z) * Math.min(1, 12 * dt);
  }
  ball(k) { const at = this.kind.balls[k]; return [this.x + Math.cos(this.yaw) * at, this.y + Math.sin(this.yaw) * at]; }
  /** The round bodies of the whole thing: [x, y, radius, how far behind the hitch, 0 for the car itself]. */
  rounds() {
    const K = this.kind, all = K.balls.map((_, k) => [...this.ball(k), K.wide, 0]);
    if (K.load) { const [hx, hy] = this.hitch, c = Math.cos(this.turned), s = Math.sin(this.turned); for (const at of K.tail) all.push([hx + c * at, hy + s * at, K.load.wide, -at]); }
    return all;
  }
  /** A push at a place: changes the speed and the spin. Returns how hard it was. */
  bump(px, py, nx, ny, share = 1) {
    const rx = px - this.x, ry = py - this.y, vn = (this.vx - this.spin * ry) * nx + (this.vy + this.spin * rx) * ny;
    if (vn >= 0) return 0;
    const rn = rx * ny - ry * nx, I = this.kind.inertia, j = -vn * 1.15 * share / (1 + rn * rn / I);
    this.vx += nx * j; this.vy += ny * j;
    this.spin = clamp(this.spin + rn * j / I, -4, 4);
    return -vn;
  }
  /** In the frame of the car: [ahead, right]. */
  local(x, y) { const c = Math.cos(this.yaw), s = Math.sin(this.yaw), dx = x - this.x, dy = y - this.y; return [dx * c + dy * s, -dx * s + dy * c]; }
  /** The same in the frame of the trailer, from the hitch. */
  behind(x, y) { const [hx, hy] = this.hitch, c = Math.cos(this.turned), s = Math.sin(this.turned), dx = x - hx, dy = y - hy; return [dx * c + dy * s, -dx * s + dy * c]; }
  /** Whether a place on the ground, or somebody of the radius r there, is in the way of the body. */
  covers(x, y, r) {
    const K = this.kind, [a, b] = this.local(x, y);
    if (Math.abs(a) < K.long + r && Math.abs(b) < K.wide + r) return true;
    if (!K.load) return false;
    const [u, v] = this.behind(x, y);
    return u < r - K.load.skirt && u > -K.load.tail - r && Math.abs(v) < K.load.wide + r;
  }
  /** Whether somebody at a place can be met at all. */
  near(x, y, more) { const far = this.kind.back + more; return Math.abs(x - this.x) < far && Math.abs(y - this.y) < far; }
  /** Where a ray enters the body, or Infinity. */
  ray(x, y, z, dx, dy, dz) {
    const K = this.kind, L = K.load, enter = (yaw, [a, b], x0, x1, wide, low, high) => {
      const c = Math.cos(yaw), s = Math.sin(yaw), da = dx * c + dy * s, db = -dx * s + dy * c;
      let near = 0, far = Infinity;
      for (const [p, d, lo, hi] of [[a, da, x0, x1], [b, db, -wide, wide], [z - (this.z || 0), dz, low, high]]) {
        if (Math.abs(d) < 1e-9) { if (p < lo || p > hi) return Infinity; continue; }
        const t0 = ((d > 0 ? lo : hi) - p) / d, t1 = ((d > 0 ? hi : lo) - p) / d;
        near = Math.max(near, t0); far = Math.min(far, t1);
      }
      return near <= far && near > 0 ? near : Infinity;
    };
    const own = enter(this.yaw, this.local(x, y), -K.long, K.long, K.wide, 0.2, K.high);
    if (!L) return own;
    const at = this.behind(x, y);
    return Math.min(own, enter(this.turned, at, -L.tail, L.nose, L.wide, L.low, L.roof), enter(this.turned, at, -L.tail, -L.skirt, L.wide, 0.3, L.low));
  }
  side(left) { const s = (left ? -1 : 1) * (this.kind.wide + 1.05); return [this.x - Math.sin(this.yaw) * s, this.y + Math.cos(this.yaw) * s]; }
}

/** A passer-by, or a police officer (cop). */
export class Person {
  constructor(x, y, cop = false) {
    const skin = Math.random(), tone = (h, s, v) => { const f = n => { const k = (n + h * 6) % 6; return v - v * s * Math.max(0, Math.min(k, 4 - k, 1)); }; return [f(5), f(3), f(1)].map(c => c * c); };
    Object.assign(this, {x, y, cop, yaw: rand(-3, 3), radius: 0.3, height: 1.8, health: cop ? 120 : 100, down: 0, downAt: -9, state: 'walk', clock: 0, block: [0, 0], corner: 0, way: 1, pace: 1.6 * rand(0.85, 1.15), speed: 0, walked: rand(0, 2), fromX: 0, fromY: 0,
      woman: Math.random() < (cop ? 0.4 : 0.5), phone: !cop && Math.random() < 0.2, engaged: false, aiming: false, pitch: 0, nextShot: 0, shotAt: -9, via: null, viaAt: 0, z: C.groundAt(x, y), tall: rand(0.94, 1.06),
      shirt: cop ? [0.018, 0.035, 0.105] : tone(Math.random(), rand(0.08, 0.5), rand(0.3, 0.8)), pants: cop ? [0.012, 0.016, 0.034] : tone(Math.random(), rand(0.05, 0.3), rand(0.12, 0.42)),
      hair: pick([[0.03, 0.02, 0.015], [0.09, 0.045, 0.02], [0.2, 0.11, 0.04], [0.28, 0.2, 0.12], [0.25, 0.25, 0.25]]), skin: [0.68, 0.46, 0.34].map((v, k) => v + ([0.17, 0.09, 0.05][k] - v) * skin), open: !cop && Math.random() < 0.3});
  }
}

export class Traffic {
  constructor(game) {
    this.game = game;
    this.cars = [];
    this.people = [];
    this.level = 0;        // wanted
    this.seenAt = -99;
    this.arrest = 0;
    this.keep = 1;
    this.force = 0;
    this.quietUntil = 0;   // for the radio line
    this.count = 0;        // passers-by so far
    this.spawnParked();
    if (game.empty) { this.spawnLeft(); return; }
    for (let k = 0; k < LIMITS.cars; ++k) this.spawnCar(false, 'traffic', 30, 1e9);
    for (let k = 0; k < LIMITS.people; ++k) this.spawnPerson(false, 4, 1e9);
    for (let k = 0; k < LIMITS.patrol; ++k) this.spawnPerson(true, 20, 1e9);
  }
  /** Those who help at a robbery do not count for the patrol. */
  get officers() { return this.people.filter(p => p.cop && !p.heist); }
  blockCounts() {
    const n = Array(C.BLOCKS * C.BLOCKS).fill(0);
    for (const o of this.people) if (!o.cop && !o.folk) { const [i, j] = C.blockOf(o.x, o.y); ++n[i * C.BLOCKS + j]; }
    return n;
  }
  quarterCounts(list) {
    const n = Array(C.QUARTERS).fill(0);
    for (const o of list) ++n[C.quarterOf(...C.blockOf(o.x, o.y))];
    return n;
  }
  get time() { return this.game.time; }
  get evading() { return this.level > 0 && this.time - this.seenAt > 1.5; }
  get evadeShare() { return this.level ? clamp((this.time - this.seenAt) / C.evadeSeconds(this.level), 0, 1) : 0; }

  // ---- filling the streets ---------------------------------------------------------------------

  free(x, y, r) { return this.cars.every(c => c.rounds().every(b => Math.hypot(b[0] - x, b[1] - y) > r + b[2] - 0.4)) && Math.hypot(this.game.player.x - x, this.game.player.y - y) > r; }
  spawnParked() {
    const west = C.node(3, 4), mid = C.node(4, 4), south = C.node(4, 3);
    [[west, 0.3, 2], [west, 0.52, 2], [west, 0.74, 2], [south, 0.4, 3]].forEach(([to, t, d], k) => this.cars.push(new Car(...C.lanePoint(mid, to, t, C.PARK), Math.atan2(C.DIR[d][1], C.DIR[d][0]), false, parkedKind(C.inSpace(), k, dice()))));
    // One stands ready on the ground in front of the gate, for the way back.
    this.cars.push(new Car(-12.5, 9, Math.PI / 2, false, parkedKind(C.inSpace(), 0, dice())));
  }
  /** The modes ZOMBIES and BATTLE ROYALE: cars stand where they stopped, nobody else is there. */
  spawnLeft() {
    for (let k = 0, left = 0; k < 80 && left < LIMITS.parked; ++k) {
      const a = Math.floor(Math.random() * C.LINES * C.LINES), d = Math.floor(Math.random() * 4), b = C.step(a, d);
      if (!C.hasStreet(a, d)) continue;
      const [x, y] = C.lanePoint(a, b, rand(0.25, 0.75), C.PARK);
      if (!this.free(x, y, 6)) continue;
      this.cars.push(new Car(x, y, Math.atan2(C.DIR[d][1], C.DIR[d][0]), false));
      ++left;
    }
  }
  spawnCar(police, mode, least, most, quarter = -1) {
    const p = this.game.player, model = pickKind(C.inSpace(), dice(), this.cars.filter(c => c.kind.load).length < LONG.most), K = MODELS[police ? C.inSpace() ? POLICE_ROVER : POLICE : model];
    for (let k = 0; k < 40; ++k) {
      const a = Math.floor(Math.random() * C.LINES * C.LINES), d = Math.floor(Math.random() * 4), b = C.step(a, d);
      if (!C.hasStreet(a, d)) continue;
      const [x, y] = C.lanePoint(a, b, K.load ? rand(0.45, 0.72) : rand(0.25, 0.75), K.lane), far = Math.hypot(x - p.x, y - p.y);
      if (far < least + K.back - 2 || far > most || !this.free(x, y, K.back + 0.8) || (quarter >= 0 && k < 30 && C.quarterOf(...C.blockOf(x, y)) !== quarter)) continue;
      const car = new Car(x, y, Math.atan2(C.DIR[d][1], C.DIR[d][0]), police, model);
      Object.assign(car, {driver: true, mode, brake: false, from: a, to: b});
      if (K.seat) car.rider = new Person(x, y);
      car.vx = Math.cos(car.yaw) * 6; car.vy = Math.sin(car.yaw) * 6;
      this.lane(car);
      this.cars.push(car);
      return car;
    }
    return null;
  }
  /** Passers-by go to the emptiest block, officers on patrol to the emptiest quarter. During a chase officers come from anywhere near. */
  spawnPerson(cop, least, most) {
    const p = this.game.player, any = n => Math.floor(Math.random() * n), counts = cop ? this.quarterCounts(this.officers) : this.blockCounts();
    for (let k = 0; k < 40; ++k) {
      let i = any(C.BLOCKS), j = any(C.BLOCKS);
      if (!cop || !this.level) {
        // Too near to the player: the next try goes somewhere else.
        const area = C.emptiest(counts, any(1e6));
        ++counts[area];
        if (cop) { const half = C.BLOCKS / 2; i = i % half + (area >> 1) * half; j = j % half + (area & 1) * half; } else { i = Math.floor(area / C.BLOCKS); j = area % C.BLOCKS; }
      }
      const c = Math.floor(Math.random() * 4), loop = C.blockLoop(i, j), t = rand(0.1, 0.9), A = loop[c], B = loop[(c + 1) % 4];
      const x = A[0] + (B[0] - A[0]) * t, y = A[1] + (B[1] - A[1]) * t, far = Math.hypot(x - p.x, y - p.y);
      if (far < least || far > most) continue;
      const one = new Person(x, y, cop), on = Math.random() < 0.5;
      Object.assign(one, {block: [i, j], way: on ? 1 : 3, corner: on ? (c + 1) % 4 : c, engaged: cop && this.level > 0});
      if (!cop) { // joggers, tourists, couriers and others
        one.role = roleOf(this.count++);
        const role = FOLK.roles[one.role];
        clothe(one, role.look).pace = role.pace * rand(0.85, 1.15);
        if (role.look.top) one.phone = one.role === 6 && Math.random() < 0.5;
      }
      this.people.push(one);
      return one;
    }
    return null;
  }
  maintain() {
    const p = this.game.player, far = o => Math.hypot(o.x - p.x, o.y - p.y), hidden = c => far(c) > 12 && !this.game.walls.sees(p.x, p.y, 1.6, c.x, c.y, 1.2);
    let parked = 0, driving = 0;
    this.cars = this.cars.filter(c => {
      if (c.player) return true;
      if (!c.police && far(c) > 60 && (c.stuck > 25 || (!c.driver && parked >= LIMITS.parked))) return false;
      if (c.driver && c.jam > 30 && c.mode !== 'pursuit' && hidden(c)) return false;
      if (!c.driver) ++parked; else if (!c.police) ++driving;
      return true;
    });
    for (let k = 0; k < 2 && driving < LIMITS.cars; ++k) driving += this.spawnCar(false, 'traffic', 50, 1e9) ? 1 : 0;
    // Who ran away stays there: one at a time leaves a crowded block when nobody looks, and the next one comes to an empty block.
    const full = C.crowded(this.blockCounts(), 3), one = full < 0 ? null : this.people.find(o => { const [i, j] = C.blockOf(o.x, o.y); return !o.cop && !o.folk && !o.down && i * C.BLOCKS + j === full && far(o) > 35 && hidden(o); });
    if (one) this.people.splice(this.people.indexOf(one), 1);
    for (let k = 0, n = this.people.filter(o => !o.cop && !o.folk).length; k < 3 && n + k < LIMITS.people; ++k) this.spawnPerson(false, 35, 1e9);
  }

  // ---- one step --------------------------------------------------------------------------------

  /** Returns at once while the player is deep in the maze: nobody can see the city from there. */
  update(dt) {
    const g = this.game, p = g.player;
    if (p.x > 30 && !this.level) return;
    if (!g.empty && (this.keep -= dt) <= 0) { this.keep = 1; this.maintain(); }
    for (const c of this.cars) if (!c.player) this.think(c, dt);
    for (const c of this.cars) if (c.fast > 0.01 || c.throttle || Math.abs(c.spin) > 0.01 || c.player) c.drive(dt);
    for (const c of this.cars) if (c.kind.motor === 2) { // the brakes of a truck let off their air when it has come to a stop
      if (c.rolls && c.fast < 0.5) this.game.tell('air', {x: c.x, y: c.y});
      c.rolls = c.fast > 5 || (c.rolls && c.fast >= 0.5);
    }
    this.collide();
    for (const o of this.people) this.walk(o, dt);
    if (!g.empty) this.police(dt);
  }

  // ---- drivers ---------------------------------------------------------------------------------

  lane(c) {
    const d = C.dirBetween(c.from, c.to), K = c.kind, all = C.exits(c.to, d < 0 ? 0 : d), wide = K.isLong ? all.filter(k => k !== (d + 1) % 4) : all, list = wide.length ? wide : all; // to the right it is too narrow for a long one
    c.next = list.includes(d) && Math.random() < 0.5 ? d : pick(list);
    const keep = ([x, y], k) => { const [a, b] = C.DIR[Math.max(0, k)], by = K.lane - C.LANE; return [x - b * by, y + a * by]; };
    c.route = [keep(C.entryPoint(c.from, c.to), d), keep(C.exitPoint(c.to, c.next), c.next)];
    c.at = 0;
  }
  advance(c) {
    const n = C.step(c.to, c.next);
    if (C.hasStreet(c.to, c.next)) { c.from = c.to; c.to = n; } else [c.from, c.to] = [c.to, c.from];
    this.lane(c);
  }
  resume(c) {
    const fx = Math.cos(c.yaw), fy = Math.sin(c.yaw), d = [0, 1, 2, 3].reduce((a, b) => C.DIR[b][0] * fx + C.DIR[b][1] * fy > C.DIR[a][0] * fx + C.DIR[a][1] * fy ? b : a);
    c.to = C.nearestNode(c.x + fx * C.PITCH / 2, c.y + fy * C.PITCH / 2);
    c.from = C.step(c.to, C.hasStreet(c.to, C.opposite(d)) ? C.opposite(d) : [0, 1, 2, 3].find(k => C.hasStreet(c.to, k)));
    this.lane(c);
  }
  setMode(c, mode) {
    if (c.mode === mode) return;
    const was = c.mode;
    c.mode = mode;
    c.repath = 0;
    if (mode === 'pursuit') { c.route = []; c.at = 0; } else if (was === 'pursuit') { c.sent = false; this.resume(c); }
  }
  line(c) {
    const b = c.route[c.at], a = c.at > 0 ? c.route[c.at - 1] : C.exitPoint(c.from, Math.max(0, C.dirBetween(c.from, c.to))), l = Math.hypot(b[0] - a[0], b[1] - a[1]) || 1, d = [(b[0] - a[0]) / l, (b[1] - a[1]) / l];
    return {a, d, along: (c.x - a[0]) * d[0] + (c.y - a[1]) * d[1], l};
  }
  /** The nearest thing in front: {d, who}. */
  probe(c, range, skipPlayer) {
    let best = null;
    const front = c.kind.long + 0.2, half = c.kind.wide + 0.05, see = (who, x, y, r) => {
      const [a, b] = c.local(x, y);
      if (a < c.kind.long || Math.abs(b) > half + r || a - r - front > range) return;
      const d = Math.max(0, a - r - front);
      if (!best || d < best.d) best = {d, who};
    };
    for (const o of this.cars) {
      if (o === c || o === c.pass || Math.hypot(o.x - c.x, o.y - c.y) > range + 5.8 + o.kind.back + front - 2.4 || (skipPlayer && o.player)) continue;
      const v = o.fast, [a] = c.local(o.x, o.y);
      if (v > 1.5 && (o.vx * Math.cos(c.yaw) + o.vy * Math.sin(c.yaw)) / v < 0.5 && a > 4.5 + front + o.kind.wide) continue; // crossing or oncoming
      for (const [x, y, r] of o.rounds()) see(o, x, y, r);
    }
    for (const o of this.people) if (!o.down && Math.abs(o.x - c.x) < range + 4 && Math.abs(o.y - c.y) < range + 4) see(o, o.x, o.y, 0.35);
    const p = this.game.player;
    if (!skipPlayer && !p.car && !p.dead) see(p, p.x, p.y, 0.35);
    return best;
  }
  /** Whether nothing stands where a long one goes behind the crossing. */
  room(c) {
    const [ex, ey] = c.route[1], [dx, dy] = C.DIR[c.next];
    return !this.cars.some(o => o !== c && o.fast < 3 && o.rounds().some(([x, y]) => { const u = (x - ex) * dx + (y - ey) * dy, v = -(x - ex) * dy + (y - ey) * dx; return u > -2 && u < c.kind.back + c.kind.long + 1 && Math.abs(v) < 2; }));
  }
  think(c, dt) {
    c.siren = c.police && c.driver && c.mode === 'pursuit';
    if (!c.driver) { c.throttle = c.wheel = 0; c.brake = true; return; }
    c.brake = false;
    const g = this.game, p = g.player, fx = Math.cos(c.yaw), fy = Math.sin(c.yaw), speed = c.speed;
    let want = c.cruise, tx = c.x + fx * 10, ty = c.y + fy * 10;
    if (c.mode === 'pursuit') {
      const gx = Math.min(p.x, -3), d = Math.hypot(gx - c.x, p.y - c.y);
      c.repath -= dt;
      if (d < 32 && g.walls.sees(c.x, c.y, 1.5, gx, p.y, 1.1)) {
        tx = gx; ty = p.y;
        want = clamp((d - (p.car ? 3 : 7)) * 1.2, 0, 26);
        c.repath = 0;
      } else {
        if (c.repath <= 0 || c.at >= c.route.length) {
          c.route = C.waypoints(C.nearestNode(c.x + fx * 24, c.y + fy * 24), C.nearestNode(gx, p.y));
          c.route.push([gx, p.y]);
          c.at = 0;
          c.repath = 1.5;
        }
        while (c.at < c.route.length && Math.hypot(c.route[c.at][0] - c.x, c.route[c.at][1] - c.y) < 4.5) ++c.at;
        [tx, ty] = c.route[c.at] || [gx, p.y];
        want = 22;
        const n = c.route[c.at + 1], a = Math.hypot(tx - c.x, ty - c.y);
        if (n && a < 22 && ((tx - c.x) * (n[0] - tx) + (ty - c.y) * (n[1] - ty)) / (a * Math.hypot(n[0] - tx, n[1] - ty) || 1) < 0.7) want = 8.5;
      }
    } else {
      if (c.at >= c.route.length) this.advance(c);
      let L = this.line(c);
      if (Math.hypot(c.route[c.at][0] - c.x, c.route[c.at][1] - c.y) < 4.2 || (c.pass && L.l - L.along < 2.5)) { if (++c.at >= c.route.length) this.advance(c); L = this.line(c); }
      [tx, ty] = c.route[c.at];
      if (c.next !== C.dirBetween(c.from, c.to) && (c.at === 1 || Math.hypot(tx - c.x, ty - c.y) < 18)) want = 5.2;
      c.waits = false;
      if (c.at === 0) {
        const left = L.l - L.along, light = C.signal(c.to, C.dirBetween(c.from, c.to), this.time);
        const more = Math.max(0, c.kind.long - 2.2); // the front bumper stops before the line
        if (light !== 2 && left > (light === 1 ? 13 : 4.3) + more) { want = Math.min(want, Math.max(0, (left - 5.6 - more) * 0.9)); c.waits = left < 42; }
        else if (c.kind.isLong && left > 3.4 + more && left < 16 + more && !this.room(c)) { want = Math.min(want, Math.max(0, (left - 5.6 - more) * 0.9)); c.waits = true; } // a long one waits until there is room for all of it behind the crossing
      }
      if (c.pass) {
        const o = c.pass, dx = o.x - c.x, dy = o.y - c.y;
        c.passTime -= dt;
        if (c.passTime <= 0 || dx * fx + dy * fy < -0.1 - c.kind.back - (o instanceof Car ? o.kind.long : 2.2) || Math.hypot(dx, dy) > 30 || (o.fast ?? o.speed) > 3) c.pass = null;
        else {
          const along = Math.max(0, L.along) + 6.5;
          tx = L.a[0] + L.d[0] * along + L.d[1] * 4; ty = L.a[1] + L.d[1] * along - L.d[0] * 4;
          want = Math.min(want, o instanceof Car ? 5.5 : 2.8);
        }
      }
    }
    const steer = steerTowards(c, tx, ty);
    if (Math.hypot(c.jamX - c.x, c.jamY - c.y) > 5 || (c.waits && c.mode !== 'pursuit')) { c.jamX = c.x; c.jamY = c.y; c.jam = 0; } else c.jam += dt;
    const hit = this.probe(c, clamp(Math.abs(speed) * 1.2, 4.5, 26), c.mode === 'pursuit');
    if (hit && c.mode !== 'pursuit' && c.back <= 0 && hit.who !== c.pass) {
      const o = hit.who, stands = o instanceof Car ? o.fast < 0.6 && (!o.driver || o.jam > 15) : o === p && p.speed < 0.6 && c.jam > 6;
      if (stands) { c.pass = o; c.passTime = 14; if (hit.d < 7) c.back = 1.4; }
    }
    if (hit) want = Math.min(want, Math.max(0, hit.d - 3));
    if (c.back > 0) { c.back -= dt; c.throttle = -0.8; c.wheel = -steer; return; }
    if (!c.waits && (want > 3 || hit) && Math.abs(speed) < 0.6) {
      const p = this.game.player, before = c.stuck;
      c.stuck += dt;
      if (before < 2 && c.stuck >= 2 && hit && !c.police && hit.who === (p.car || p) && this.time >= (this.nextHorn || 0)) { this.nextHorn = this.time + 5; this.game.tell('horn', {x: c.x, y: c.y, truck: c.kind.motor === 2, bike: c.kind.motor === 1}); }
      if ((!hit && c.stuck > 2.5) || c.stuck > 9) { c.back = 1.6; if (!hit) c.stuck = 0; }
    } else if (Math.abs(speed) > 2) c.stuck = 0;
    c.throttle = throttleFor(want, speed);
    c.wheel = steer;
  }

  // ---- crashes ---------------------------------------------------------------------------------

  crash(c, hard, x, y) {
    if (hard < 2.5) return;
    c.damage = Math.min(1, c.damage + clamp(hard / 50, 0.03, 0.3) / c.kind.tough);
    if (this.time - c.hitAt < 0.25) return;
    c.hitAt = this.time;
    if (c.player && c.kind.seat && hard > 8 && !this.game.explorer) this.game.hurtPlayer(Math.min(40, (hard - 8) * 4), {x, y}); // nothing around who sits there
    this.game.tell('crash', {x, y, z: 0.7, hard: clamp(hard / 12, 0.3, 1), own: c.player});
  }
  collide() {
    const g = this.game, cars = this.cars;
    for (const c of cars) {
      if (c.fast < 0.02 && !c.player) continue;
      for (const [x0, y0, wide, behind] of c.rounds()) {
        let x = x0, y = y0;
        const done = new Set(), step = wide > 0.6 ? [-0.5, 0.5] : [0];
        for (const ox of step) for (const oy of step) for (const b of g.walls.near(x + ox, y + oy)) {
          if (done.has(b) || b.kind === 'inner' || b.kind === 'rail' || b.kind === 'steps') continue; // the whole house stops a car
          done.add(b);
          const px = clamp(x, b.x0, b.x1), py = clamp(y, b.y0, b.y1);
          let nx = x - px, ny = y - py, d = Math.hypot(nx, ny), deep;
          if (d >= wide) continue;
          if (d > 1e-5) { nx /= d; ny /= d; deep = wide - d; }
          else { const out = [x - b.x0, b.x1 - x, y - b.y0, b.y1 - y], m = out.indexOf(Math.min(...out)); nx = [-1, 1, 0, 0][m]; ny = [0, 0, -1, 1][m]; deep = out[m] + wide; }
          if (behind) { this.swing(c, behind, nx, ny, deep, px, py); x += nx * deep; y += ny * deep; continue; }
          c.x += nx * deep; c.y += ny * deep; x += nx * deep; y += ny * deep;
          this.crash(c, c.bump(x - nx * wide, y - ny * wide, nx, ny), px, py);
        }
      }
      c.x = clamp(c.x, C.SOUTH + 3, g.walls.north - 3); c.y = clamp(c.y, -C.SIDE + 3, C.SIDE - 3);
    }
    for (let i = 0; i < cars.length; ++i) for (let j = i + 1; j < cars.length; ++j) {
      const a = cars[i], b = cars[j], far = a.kind.back + b.kind.back + 0.1;
      if (Math.abs(a.x - b.x) > far || Math.abs(a.y - b.y) > far) continue;
      let best = null;
      for (const [ax, ay, ra, ta] of a.rounds()) for (const [bx, by, rb, tb] of b.rounds()) {
        const d = Math.hypot(ax - bx, ay - by), gap = d - ra - rb;
        if (gap < 0 && (!best || gap < best.gap)) best = {gap, ta, tb, nx: (ax - bx) / (d || 1), ny: (ay - by) / (d || 1), x: (ax * rb + bx * ra) / (ra + rb), y: (ay * rb + by * ra) / (ra + rb)};
      }
      if (!best) continue;
      // The heavier one gives way less; a trailer not at all.
      const {nx, ny, x, y, ta, tb} = best, light = ta && tb ? 0.5 : ta ? 0 : tb ? 1 : b.kind.weight / (a.kind.weight + b.kind.weight), rel = (a.vx - b.vx) * nx + (a.vy - b.vy) * ny;
      a.x -= nx * best.gap * light; a.y -= ny * best.gap * light; b.x += nx * best.gap * (1 - light); b.y += ny * best.gap * (1 - light);
      if (rel >= 0) continue;
      const vx = a.vx * (1 - light) + b.vx * light, vy = a.vy * (1 - light) + b.vy * light;
      for (const [c, s, tail] of [[a, 1, ta], [b, -1, tb]]) {
        if (tail) { this.crash(c, -rel * 0.3, x, y); continue; }
        c.vx -= vx; c.vy -= vy; const hard = c.bump(x, y, nx * s, ny * s); c.vx += vx; c.vy += vy; this.crash(c, hard * 2, x, y);
      }
    }
    // People in front of a car.
    const p = g.player, machines = g.closeMachines;
    for (const c of cars) {
      const v = c.fast;
      for (const o of this.people) {
        if (o.down || !c.near(o.x, o.y, 0.8) || !c.covers(o.x, o.y, 0.3)) continue;
        if (v > 2.5 && !g.explorer) { this.hurt(o, v > 9 ? 999 : v * 8, c.x, c.y, c.player, true); if (!o.down) g.walls.move(o, c.vx * 0.12, c.vy * 0.12, 0.3); } else this.shove(c, o, 0.3);
      }
      for (const m of machines) { // the guards in front of the gate, robbers in the city
        if (m.dead || !c.near(m.x, m.y, 1.3) || !c.covers(m.x, m.y, m.radius)) continue;
        if (v > 4 && c.player && !(this.time - m.hitAt < 0.4)) { g.hurtMachine(m, v * 14 * clamp(Math.sqrt(c.kind.weight), 0.5, 1.8)); this.crash(c, v * 0.5, m.x, m.y); }
        if (!m.dead) this.shove(c, m, m.radius);
      }
      if (p.car || p.dead || g.respawn > 0 || !c.near(p.x, p.y, 0.8) || !c.covers(p.x, p.y, 0.34)) continue;
      this.shove(c, p, 0.34);
      if (v > 4 && !g.explorer && this.time - (p.bumpAt ?? -9) > 0.6) { p.bumpAt = this.time; p.vx += c.vx * 0.8; p.vy += c.vy * 0.8; g.hurtPlayer(v * 4, c); }
    }
  }
  /** Moves somebody out of the body of a car. */
  shove(c, o, r) {
    const K = c.kind, L = K.load, out = (yaw, [a, b], long, wide) => {
      const da = long + r - Math.abs(a), db = wide + r - Math.abs(b), cs = Math.cos(yaw), sn = Math.sin(yaw);
      if (da <= 0 || db <= 0) return;
      const [x, y] = da < db ? [Math.sign(a) * da, 0] : [0, (Math.sign(b) || 1) * db];
      this.game.walls.move(o, x * cs - y * sn, x * sn + y * cs, r);
    };
    out(c.yaw, c.local(o.x, o.y), K.long, K.wide);
    if (L) { const [a, b] = c.behind(o.x, o.y), half = (L.tail - L.skirt) / 2; out(c.turned, [a + L.skirt + half, b], half, L.wide); }
  }
  /** Something pushes the trailer so far behind the hitch: it turns, and what is left of the push holds up the tractor. */
  swing(c, behind, nx, ny, deep, px, py) {
    const tx = Math.cos(c.turned), ty = Math.sin(c.turned), along = nx * tx + ny * ty, across = -nx * ty + ny * tx;
    c.turned = angle(c.turned - across * deep / behind);
    c.x += tx * along * deep; c.y += ty * along * deep;
    const v = c.vx * tx + c.vy * ty;
    if (v * along < 0) { const hard = Math.abs(v * along); c.vx -= tx * v * Math.abs(along); c.vy -= ty * v * Math.abs(along); this.crash(c, hard, px, py); }
  }

  // ---- people ----------------------------------------------------------------------------------

  /** z: the height of the floor of the place. */
  step(o, x, y, dt, speed, z = 0) {
    const left = Math.hypot(x - o.x, y - o.y);
    if (left < 0.05 && Math.abs(z - o.z) < 1.7) return left; // right below somebody is not there yet
    [x, y] = this.game.indoors.way(o.x, o.y, x, y, o.z, z);
    const dx = x - o.x, dy = y - o.y, d = Math.hypot(dx, dy) || 1;
    o.yaw = turn(o.yaw, Math.atan2(dy, dx), 7 * dt);
    let sx = 0, sy = 0;
    const away = (ox, oy, need) => { const ex = o.x - ox, ey = o.y - oy, e = Math.hypot(ex, ey); if (e < need && e > 1e-4) { sx += (ex / e - ey / e * 0.4) * (need - e); sy += (ey / e + ex / e * 0.4) * (need - e); } };
    for (const q of this.people) if (q !== o && !q.down && Math.abs(q.z - o.z) < 1.7 && Math.abs(q.x - o.x) < 1.2 && Math.abs(q.y - o.y) < 1.2) away(q.x, q.y, 1.0);
    const p = this.game.player;
    if (!p.car && Math.abs(p.z - o.z) < 1.7) away(p.x, p.y, 0.95);
    const px = o.x, py = o.y;
    this.game.walls.move(o, dx / d * speed * dt + sx * 2 * dt, dy / d * speed * dt + sy * 2 * dt, 0.3);
    if (o.x > -0.6 && px <= -0.6) o.x = -0.6; // the maze belongs to the machines
    for (const c of this.cars) if (c.fast < 2.5 && c.near(o.x, o.y, 0.8)) this.shove(c, o, 0.35);
    o.speed = Math.hypot(o.x - px, o.y - py) / dt;
    o.walked += o.speed * dt;
    return left;
  }
  walk(o, dt) {
    o.speed = 0;
    this.game.indoors.stand(o, dt);
    if (o.down > 0) {
      if ((o.down -= dt) > 0) return;
      o.down = 0;
      o.health = o.cop ? 120 : 100;
      if (!o.cop) this.panic(o, o.fromX, o.fromY, 10);
    }
    if (o.folk) { this.game.folk.live(o, dt); return; }
    if (o.cop && o.heist && !o.engaged) { o.heist.guard(o, dt); return; }
    if (o.cop && o.engaged) { this.chase(o, dt); return; }
    o.aiming = false;
    o.clock += dt;
    if (o.state === 'flee') {
      if (o.clock > 8) { this.settle(o); return; }
      const dx = o.x - o.fromX, dy = o.y - o.fromY, l = Math.hypot(dx, dy) || 1;
      this.step(o, o.x + dx / l * 5, o.y + dy / l * 5, dt, o.run);
    } else if (o.talk > 0) { // with the player
      const p = this.game.player;
      o.talk -= dt;
      o.yaw = turn(o.yaw, Math.atan2(p.y - o.y, p.x - o.x), 7 * dt);
    } else if (o.state === 'idle') { if (o.clock > 3) { o.state = 'walk'; o.clock = 0; } }
    else if (this.step(o, ...C.blockLoop(...o.block)[o.corner], dt, o.pace) < 0.9) {
      o.corner = (o.corner + o.way) % 4;
      if (Math.random() < 0.15) { o.state = 'idle'; o.clock = 0; }
    }
  }
  /** An officer who does not belong to the patrol (yet). */
  addOfficer(x, y) {
    const o = new Person(x, y, true);
    o.block = C.blockOf(x, y);
    this.people.push(o);
    return o;
  }
  settle(o) {
    o.block = C.blockOf(o.x, o.y);
    const loop = C.blockLoop(...o.block), far = k => Math.hypot(loop[k][0] - o.x, loop[k][1] - o.y);
    o.corner = [0, 1, 2, 3].reduce((a, b) => far(b) < far(a) ? b : a);
    o.way = Math.random() < 0.5 ? 1 : 3;
    o.state = 'walk';
    o.clock = 0;
  }
  panic(o, x, y, seconds) {
    if (o.cop) { if (this.level) o.engaged = true; return; }
    if (o.state !== 'flee') o.scaredAt = this.time;
    if (o.state !== 'flee') this.shout(o, this.boomed(o) && !o.keeper ? 'Boom' : 'Fear');
    Object.assign(o, {fromX: x, fromY: y, state: 'flee', clock: Math.max(0, 8 - seconds), phone: false, talk: 0, goal: null, run: 4.8 * rand(0.85, 1.1)});
  }
  /** Something burst close by, or a wall fell, a moment ago. */
  boomed(o) { const b = this.game.boom; return !!b && this.game.real - b.at < SHOUTS.boomFor && Math.hypot(o.x - b.x, o.y - b.y) < SHOUTS.boomReach; }
  /** Somebody in the streets, a keeper or an officer calls out, with the voice of the role (TTCallLogic.h). */
  shout(o, what) {
    const sex = o.woman ? 'W' : 'M', own = o.keeper ? FOLK.keepers[o.house.kind].voice : FOLK.roles[o.role ?? 0].voice + sex;
    const group = o.cop ? `P_${what}${sex}` : what === 'Fear' && !o.keeper && Math.random() > SHOUTS.own ? 'C_Fear' + sex : own + what;
    if (CALLS[group]) this.game.tell('call', {group, x: o.x, y: o.y});
  }
  panicAround(x, y, radius) {
    const cop = Math.random() < 0.5 && this.people.find(o => o.cop && !o.down && this.boomed(o));
    if (cop) this.shout(cop, 'Boom');
    for (const o of this.people) if (!o.down && !o.cop && Math.hypot(o.x - x, o.y - y) < radius) this.panic(o, x, y, 8);
  }
  hurt(o, damage, x, y, byPlayer, byCar) {
    if (o.down || (byPlayer && !byCar && o.cop && !o.engaged && (o.heist || this.game.heist.excuses('copAssault', o.x, o.y)))) return; // a stray bullet at a robbery does not hit the officers
    if (this.game.explorer) { this.panic(o, x, y, 6); return; }
    o.health -= damage;
    const out = o.health <= 0;
    this.shout(o, out ? 'Down' : 'Hurt');
    if (byPlayer) {
      this.game.tell('hit', {killed: out});
      this.report(o.cop ? out ? 'copKilled' : 'copAssault' : out ? byCar ? 'hitPerson' : 'murder' : 'assault', o.x, o.y);
    }
    Object.assign(o, {fromX: x, fromY: y});
    if (out) { o.down = rand(3.5, 5); o.downAt = this.time; o.aiming = false; } else this.panic(o, x, y, 10);
  }

  // ---- police ----------------------------------------------------------------------------------

  report(crime, x, y) {
    const g = this.game;
    if (g.explorer || g.empty || g.respawn > 0 || g.maze.inside(x, y, 3) || g.heist.excuses(crime, x, y)) return;
    const near = (o, r) => Math.hypot(o.x - x, o.y - y) < r;
    const seen = this.people.some(o => !o.down && near(o, o.cop ? 50 : 40)) || this.cars.some(c => c.police && c.driver && near(c, 50)), level = C.applyCrime(this.level, crime, seen);
    if (level > this.level) {
      this.level = level;
      this.seenAt = this.time;
      this.force = 0;
      for (const o of this.people) if (o.cop) o.engaged = true;
      for (const c of this.cars) if (c.police && c.driver) this.setMode(c, 'pursuit');
      g.say(`WANTED LEVEL ${level}`, 2.5, 'bad');
      g.tell('wanted', {level});
      if (g.real >= this.quietUntil) { this.quietUntil = g.real + 90; g.radio('wanted'); }
    } else if (this.level && seen) this.seenAt = this.time;
  }
  clear(announce) {
    const had = this.level > 0;
    this.level = 0;
    this.arrest = 0;
    for (const o of this.people) if (o.cop && o.engaged) { o.engaged = o.aiming = false; this.settle(o); }
    for (const c of this.cars) if (c.police && c.driver) this.setMode(c, 'patrol');
    if (!announce || !had) return;
    this.game.say('YOU LOST THE POLICE', 2.5, 'good');
    this.officer('Lost');
  }
  /** The nearest officer says something. */
  officer(what) {
    const p = this.game.player, far = o => Math.hypot(o.x - p.x, o.y - p.y), one = this.people.filter(o => o.cop && !o.down).sort((a, b) => far(a) - far(b))[0];
    if (one) this.shout(one, what);
  }
  police(dt) {
    const g = this.game, p = g.player;
    if (g.respawn > 0) { this.arrest = 0; return; }
    if (this.level) {
      const sees = (o, z) => Math.hypot(o.x - p.x, o.y - p.y) < 50 && g.walls.sees(o.x, o.y, z + o.z, p.x, p.y, 1.2 + p.z);
      if (this.people.some(o => o.cop && !o.down && sees(o, 1.6)) || this.cars.some(c => c.police && c.driver && sees(c, 1.6))) this.seenAt = this.time;
      if (this.time - this.seenAt > C.evadeSeconds(this.level)) this.clear(true); else { this.hold(dt); if (this.level) this.deploy(); }
    }
    if ((this.force -= dt) > 0) return;
    this.force = this.level ? 1.5 : 1;
    const q = C.quota(this.level), far = o => Math.hypot(o.x - p.x, o.y - p.y), cops = this.officers, most = Math.max(LIMITS.patrol, q.officers);
    if (!this.level) {
      const full = C.crowded(this.quarterCounts(cops), cops.length > most ? 1 : 2), one = full < 0 && cops.length <= most ? null : cops.find(o => (full < 0 || C.quarterOf(...C.blockOf(o.x, o.y)) === full) && far(o) > 60 && !g.walls.sees(p.x, p.y, 1.6, o.x, o.y, 1.2));
      if (one) { this.people.splice(this.people.indexOf(one), 1); this.force = 0.5; return; }
      let cars = this.cars.filter(c => c.police && !c.player).length - q.cars;
      this.cars = this.cars.filter(c => !(c.police && !c.player && cars > 0 && far(c) > 60 && cars--));
    }
    if (this.cars.filter(c => c.police && c.driver).length < q.cars) { this.spawnCar(true, this.level ? 'pursuit' : 'patrol', this.level ? 50 : 30, this.level ? 110 : 1e9, this.level ? -1 : C.emptiest(this.quarterCounts(this.cars.filter(c => c.police && !c.player)), Math.floor(Math.random() * 1e6))); return; }
    if (cops.length < most) this.spawnPerson(true, this.level ? 25 : 20, this.level ? 60 : 1e9);
  }
  hold(dt) {
    const g = this.game, p = g.player, slow = p.car ? p.car.fast < 1.2 : p.speed < 2, reach = C.ARREST_RADIUS + (p.car ? 1.7 : 0);
    if (slow && this.people.some(o => o.cop && o.engaged && !o.down && Math.abs(o.z - p.z) < 1.7 && Math.hypot(o.x - p.x, o.y - p.y) < reach)) {
      if ((this.arrest += dt) < C.ARREST_SECONDS) return;
      this.arrest = 0;
      this.officer('Got');
      g.arrested();
    } else this.arrest = Math.max(0, this.arrest - 2 * dt);
  }
  /** An officer jumps out of a car that has stopped near the player. */
  deploy() {
    const p = this.game.player;
    if (p.car || this.officers.length >= Math.max(LIMITS.patrol, C.quota(this.level).officers) + 4) return;
    for (const c of this.cars) {
      if (!c.police || !c.driver || c.sent || Math.hypot(c.x - p.x, c.y - p.y) > 16 || Math.abs(c.speed) > 2.5) continue;
      c.sent = true;
      const o = new Person(...c.side(false), true);
      Object.assign(o, {yaw: c.yaw, engaged: true, block: C.blockOf(c.x, c.y)});
      this.game.walls.move(o, 0, 0, 0.3);
      this.people.push(o);
    }
  }
  chase(o, dt) {
    const g = this.game, p = g.player;
    if (!this.level || g.respawn > 0) { o.engaged = o.aiming = false; this.settle(o); return; }
    const d = Math.hypot(p.x - o.x, p.y - o.y), free = g.sighted(o.x, o.y, 1.55 + o.z), armed = this.level >= 2, sees = free && d < 22;
    o.aiming = armed && sees;
    if (sees && this.time >= (o.callAt || 0)) { o.callAt = this.time + 3; this.shout(o, 'Halt'); }
    o.pitch = Math.atan2(-0.25, d);
    if (o.aiming) {
      if (d > 9) this.step(o, p.x, p.y, dt, 5.4, p.z);
      o.yaw = turn(o.yaw, Math.atan2(p.y - o.y, p.x - o.x), 10 * dt);
      if (this.time >= o.nextShot) { o.nextShot = this.time + rand(0.7, 1.2); this.shoot(o); }
      return;
    }
    if (d <= (armed ? 6 : 1.1) && free) { o.yaw = turn(o.yaw, Math.atan2(p.y - o.y, p.x - o.x), 10 * dt); return; }
    let x = Math.min(p.x, -2), y = p.y, z = p.z;
    // Into a house, or out of it, through the door.
    const house = g.indoors.at(p.x, p.y), here = g.indoors.at(o.x, o.y);
    if (house && !here) { [x, y] = g.indoors.door(house, o.x, o.y); z = 0; }
    if (!free && !here && !(house && Math.hypot(x - o.x, y - o.y) < 34)) {
      // Around the houses: the corner that is seen from here and brings them closer.
      if (!o.via || this.time > o.viaAt || Math.hypot(o.via[0] - o.x, o.via[1] - o.y) < 1.2) {
        const [i, j] = C.blockOf(o.x, o.y);
        let least = Infinity;
        o.viaAt = this.time + 2.5;
        for (let a = i - 1; a <= i + 1; ++a) for (let b = j - 1; b <= j + 1; ++b) if (a >= 0 && b >= 0 && a < C.BLOCKS && b < C.BLOCKS) for (const q of C.blockLoop(a, b)) {
          const e = Math.hypot(q[0] - o.x, q[1] - o.y), way = e + 1.3 * Math.hypot(q[0] - x, q[1] - y);
          if (e > 2 && way < least && g.walls.sees(o.x, o.y, 0.5, q[0], q[1], 0.5)) { least = way; o.via = q; }
        }
      }
      if (o.via) [x, y] = o.via;
    } else { o.via = null; if (house) [x, y, z] = [p.x, p.y, p.z]; }
    this.step(o, x, y, dt, 5.4, z);
  }
  shoot(o) {
    const g = this.game, p = g.player, {from: [x, y, z], to: at} = g.aimed(o, p, 1.05);
    o.shotAt = this.time;
    g.tell('shot', {weapon: 0, x, y, z});
    if (Math.random() < 0.25) this.shout(o, 'Fire');
    const ex = at[0] - x, ey = at[1] - y, ez = at[2] - z, l = Math.hypot(ex, ey, ez) || 1, aim = [ex / l, ey / l, ez / l], d = Math.random() < 0.45 ? aim : cone(...aim, 6), glass = [], hit = g.trace(x, y, z, ...d, 25, true, o, glass), to = [x + d[0] * hit.t, y + d[1] * hit.t, z + d[2] * hit.t];
    g.streak([x, y, z], to, {police: true});
    if (glass.length) g.shatter(glass);
    if (hit.player) g.hurtPlayer(7, o);
    else if (hit.car) { g.tell('impact', {x: to[0], y: to[1], z: to[2], n: [-d[0], -d[1], 0.3], machine: true}); hit.car.damage = Math.min(1, hit.car.damage + 0.014); if (hit.car.player) g.hurtPlayer(7 * 0.6, o); }
    else if (hit.n) g.wallHit(hit, to, 0, 7);
  }

  // ---- the player and the cars -----------------------------------------------------------------

  /** The car the player can take: within 4.2 m of its middle, or of the cab of a longer one. In explorer mode only one without a driver that is not of the police. */
  nearest() {
    const p = this.game.player;
    let best = null, least = 4.2;
    if (p.car || p.dead) return null;
    for (const c of this.cars) {
      if (this.game.explorer && (c.driver || c.police)) continue;
      const [a, b] = c.local(p.x, p.y), d = Math.hypot(Math.max(0, Math.abs(a) - Math.max(0, c.kind.long - 2.2)), b);
      if (d < least) { least = d; best = c; }
    }
    return best;
  }
  take(c) {
    const g = this.game, p = g.player, had = c.driver;
    Object.assign(c, {driver: false, player: true, mode: 'parked', brake: false, pass: null, back: 0, throttle: 0, wheel: 0, siren: false});
    Object.assign(p, {car: c, vx: 0, vy: 0, aiming: false, sprinting: false, combat: false, reloadEnd: 0, arm: c.kind.camera, zoom: 0.6});
    if (had) {
      const o = this.stepOff(c, c.police);
      this.people.push(o);
      g.walls.move(o, 0, 0, 0.3);
      o.block = C.blockOf(o.x, o.y);
      if (o.cop) o.engaged = this.level > 0; else this.panic(o, p.x, p.y, 10);
    }
    g.tell('drive', {x: c.x, y: c.y, motor: c.kind.motor, open: !!c.kind.seat});
    g.tell('turn', {yaw: c.yaw, pitch: -0.21});
    if (c.police) this.report('copAssault', p.x, p.y); else if (had) this.report('carjack', p.x, p.y);
  }
  /** Who was at the wheel, on the feet beside the car: the same person that was seen on a saddle. */
  stepOff(c, police = false) {
    const [x, y] = c.side(false), o = c.rider || new Person(x, y, police);
    c.rider = null;
    return Object.assign(o, {x, y, z: C.groundAt(x, y)});
  }
  leave() {
    const g = this.game, p = g.player, c = p.car;
    if (!c) return;
    Object.assign(c, {player: false, throttle: 0, wheel: 0, brake: true});
    p.car = null;
    const blocked = ([x, y]) => g.walls.near(x, y).some(b => x > b.x0 - 0.3 && x < b.x1 + 0.3 && y > b.y0 - 0.3 && y < b.y1 + 0.3) || this.cars.some(o => o !== c && o.covers(x, y, 0.3)), left = c.side(true), right = c.side(false), at = blocked(left) && !blocked(right) ? right : left;
    Object.assign(p, {x: at[0], y: at[1], vx: 0, vy: 0, yaw: c.yaw, face: c.yaw, arm: 3.8, zoom: 1, speed: 0});
    g.walls.move(p, 0, 0, 0.34);
    if (!c.kind.seat) g.tell('door', {x: c.x, y: c.y});
    g.tell('turn', {yaw: c.yaw, pitch: -0.17});
  }
  /** Bullets: the nearest car or person on a ray. */
  trace(x, y, z, dx, dy, dz, best, except) {
    const own = this.game.player.car;
    for (const c of this.cars) {
      if (!c.near(x, y, best.t + 1.8) || (c === own && except === null)) continue;
      const t = c.ray(x, y, z, dx, dy, dz);
      if (t < best.t) best = {t, car: c};
    }
    for (const o of this.people) {
      if (o.down || o === except) continue;
      const t = rayBody(x, y, z, dx, dy, dz, o, o.radius + 0.04, o.height);
      if (t < best.t) best = {t, person: o};
    }
    return best;
  }
  shotAtCar(c, damage) {
    const p = this.game.player;
    c.damage = Math.min(1, c.damage + damage * 0.002 / c.kind.tough);
    if (!c.driver || c.police || this.game.explorer) return;
    // The driver bails out.
    c.driver = false; c.mode = 'parked';
    const o = this.stepOff(c);
    this.game.walls.move(o, 0, 0, 0.3);
    this.people.push(o);
    this.panic(o, p.x, p.y, 10);
  }
}
