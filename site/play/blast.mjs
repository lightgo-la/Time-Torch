// Grenades and rockets: how they fly, when they burst and whom that hurts. A port of TTBlastLogic.h (first part) and of TTBlast.cpp. Metres.
import {BLAST, BREACH, COVER, KIND, WEAPONS} from './data.mjs';
import {rule} from './laws.mjs';

export const GRENADE = 4, BAZOOKA = 5;
const {kinds: KINDS, own: OWN, noise: NOISE} = BLAST, LONGEST = 1 / 60;
export const isBlast = weapon => weapon in KINDS;

/** Damage at a distance from the middle; walls are up to the game. */
export function damageAt(weapon, distance) {
  const k = KINDS[weapon], full = WEAPONS[weapon].damage;
  if (distance >= k.radius) return 0;
  return distance <= k.core ? full : full * (1 - (1 - k.edge) * (distance - k.core) / (k.radius - k.core));
}
/** aim: a unit vector. */
export function launch(weapon, [x, y, z], [ax, ay, az]) {
  const k = KINDS[weapon], flat = Math.hypot(ax, ay), up = Math.min(1.45, Math.atan2(az, flat) + k.lift * Math.PI / 180), l = Math.max(flat, 1e-6), c = Math.cos(up) * k.speed;
  return {weapon, x, y, z, vx: ax / l * c, vy: ay / l * c, vz: Math.sin(up) * k.speed, age: 0};
}
/** Where it would be after a step if nothing is in the way. */
export function step(f, dt) {
  const g = KINDS[f.weapon].gravity * rule().gravity, to = [f.x + f.vx * dt, f.y + f.vy * dt, f.z + f.vz * dt - 0.5 * g * dt * dt];
  f.age += dt;
  f.vz -= g * dt;
  return to;
}
/** n: the direction in which the wall or floor looks. */
export function bounce(f, [nx, ny, nz]) {
  const k = KINDS[f.weapon], into = f.vx * nx + f.vy * ny + f.vz * nz, back = -into > 0.6 ? -into * k.bounce : 0; // it comes to rest
  f.vx = (f.vx - nx * into) * k.slide + nx * back;
  f.vy = (f.vy - ny * into) * k.slide + ny * back;
  f.vz = (f.vz - nz * into) * k.slide + nz * back;
}

/** Everything that is in the air, and what happens where it bursts. */
export class Blasts {
  constructor(game) { Object.assign(this, {game, flying: []}); }
  /** The player throws or fires; by: or a machine. */
  fire(weapon, from, aim, by = null, share = 1) { const f = launch(weapon, from, aim); f.vx *= share; f.vy *= share; f.vz *= share; this.flying.push(Object.assign(f, {by})); }
  clear() { this.flying = []; }
  /** Points on the way of a grenade that is thrown now, for the picture. */
  way(weapon, from, aim, most = 1.5) {
    const f = launch(weapon, from, aim), out = [];
    while (f.age < most && out.length < 60) { this.move(f, 1 / 30, true); out.push([f.x, f.y, f.z]); if (Math.hypot(f.vx, f.vy, f.vz) < 1) break; }
    return out;
  }
  update(dt) {
    for (const f of this.flying) {
      const parts = Math.max(1, Math.ceil(dt / LONGEST));
      for (let k = 0; k < parts && !f.gone; ++k) {
        this.move(f, dt / parts);
        if (f.touched || f.age >= KINDS[f.weapon].fuse) { f.gone = true; this.burst(f.weapon, f.x, f.y, f.z, f.by); }
      }
    }
    if (this.flying.some(f => f.gone)) this.flying = this.flying.filter(f => !f.gone);
  }
  /** One step; quiet: nobody hears it, and only walls are in the way. */
  move(f, dt, quiet = false) {
    const g = this.game, k = KINDS[f.weapon], to = step(f, dt), dx = to[0] - f.x, dy = to[1] - f.y, dz = to[2] - f.z, l = Math.hypot(dx, dy, dz);
    if (l > 1e-6) {
      const d = [dx / l, dy / l, dz / l], panes = quiet ? null : [], hit = quiet ? g.walls.ray(f.x, f.y, f.z, ...d, l + k.body) : g.trace(f.x, f.y, f.z, ...d, l + k.body, !!f.by, f.by, panes), met = hit.n || hit.machine || hit.person || hit.car || hit.player;
      const way = met ? Math.max(0, hit.t - k.body) : l;
      f.x += d[0] * way; f.y += d[1] * way; f.z += d[2] * way;
      if (panes && panes.length) { g.shatter(panes); if (k.onTouch) for (const q of panes) g.breaches.blast(f.weapon, q.x, q.y, q.z, BREACH.pane); } // a rocket takes the wall around the window with it
      if (met) {
        if (k.onTouch) { f.touched = true; return; }
        this.knock(f, hit.n || d.map(v => -v), quiet);
      }
    }
    const floor = g.indoors.floor(f.x, f.y, f.z) + k.body; // kerbs, floors and stairs
    if (f.z < floor) { f.z = floor; if (k.onTouch) f.touched = true; else if (f.vz < 0) this.knock(f, [0, 0, 1], quiet); }
  }
  knock(f, n, quiet) {
    const hard = -(f.vx * n[0] + f.vy * n[1] + f.vz * n[2]);
    bounce(f, n);
    if (!quiet && hard > 1.4) this.game.tell('knock', {x: f.x, y: f.y, z: f.z, loud: Math.min(1, hard / 9)});
  }
  /** Everybody around is hurt, unless a wall is between. Through windows it reaches as well. */
  burst(weapon, x, y, z, by = null) {
    const g = this.game, k = KINDS[weapon], p = g.player, up = z + 0.25; // a little above the floor it lies on
    g.boom = {x, y, at: g.real};
    g.tell('blast', {x, y, z, weapon, r: k.radius});
    const reach = (o, high) => {
      const low = o.z || 0, d = Math.max(0, Math.hypot(o.x - x, o.y - y, Math.max(0, low - z, z - low - high)) - (o.radius || 0.34)), damage = damageAt(weapon, d);
      return damage && [0.6, 0.25, 0.92].some(s => g.walls.sees(x, y, up, o.x, o.y, low + high * s)) ? damage : 0;
    };
    for (const m of g.everyMachine) if (!m.dead) { const damage = reach(m, m.height); if (damage && !by) g.hurtMachine(m, damage, true, {x, y}); }
    for (const o of [...g.traffic.people]) if (!o.down) { const damage = reach(o, o.height); if (damage) g.traffic.hurt(o, damage, ...(by ? [x, y, false] : [p.x, p.y, true]), false); }
    for (const c of [...g.traffic.cars]) {
      const d = Math.max(0, Math.min(...c.rounds().map(b => Math.hypot(b[0] - x, b[1] - y, (c.z || 0) - z) - b[2])) - 0.35), damage = damageAt(weapon, d);
      if (damage && g.walls.sees(x, y, up, c.x, c.y, (c.z || 0) + 0.8)) g.traffic.shotAtCar(c, damage * 1.6);
    }
    if (!p.dead) { const damage = reach(p, p.flat > 0.5 ? COVER.flat.body : p.low > 0.5 ? COVER.lowBody : COVER.body); if (damage) g.hurtPlayer(damage * (by ? KIND.foe * by.skill.damage : OWN) * (p.car ? p.car.kind.cover : 1), {x, y}); }
    const fell = g.breaches.blast(weapon, x, y, z); // last, so that walls have protected those behind them
    if (!by) g.count('walls', fell);
    g.loud(x, y, NOISE);
  }
}
