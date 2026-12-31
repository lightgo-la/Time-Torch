// The special kinds: sniper, grenadier, shield bearer and medic among the machines, screamer, spitter and bloater among the zombies.
// The rules are those of TTKindLogic.h; the Windows edition does the same in TTRobber.cpp and TTZombie.cpp. Metres and seconds.
import {BLAST, KIND} from './data.mjs';
import {GRENADE} from './blast.mjs';
import {rule} from './laws.mjs';

export const SNIPER = 5, GRENADIER = 6, SHIELD = 7, MEDIC = 8;
const DEG = Math.PI / 180, clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const wrap = a => Math.atan2(Math.sin(a), Math.cos(a));

/** In a high bow, so that a grenade stays where it comes down: the aim upwards (radians), */
export const throwPitch = () => KIND.throwBow - BLAST.kinds[GRENADE].lift * DEG;
/** and the share of the full strength that brings it over far and up (metres). */
export function throwShare(far, up) {
  const k = BLAST.kinds[GRENADE], c = Math.cos(KIND.throwBow), rise = Math.max(0.01, far * Math.tan(KIND.throwBow) - up);
  return Math.min(1, Math.sqrt(k.gravity * rule().gravity * far * far / (2 * c * c * rise)) / k.speed);
}
/** Does the shield of somebody who looks to yaw stop what comes from the direction from (radians)? */
export const stops = (yaw, from) => Math.abs(wrap(from - yaw)) <= KIND.shieldHalf * DEG;
export const burstAt = (most, d) => d >= KIND.burst ? 0 : most * (1 - 0.7 * d / KIND.burst);

export class Kinds {
  constructor(game) { Object.assign(this, {game, spits: [], beams: []}); }
  /** Everything a new one needs. */
  static equip(m) { if (!m.zombie && m.type === SHIELD) m.shield = m.shieldFull = KIND.shieldHealth * m.skill.health; }
  clear() { this.spits = []; this.beams = []; }
  /** So much of a hit from x, y goes through the shield. */
  through(m, damage, x, y) {
    if (!(m.shield > 0) || !stops(m.yaw, Math.atan2(y - m.y, x - m.x))) return damage;
    const g = this.game, left = Math.max(0, damage - m.shield);
    m.shield = Math.max(0, m.shield - damage);
    m.shieldAt = g.time;
    g.tell('shield', {x: m.x + Math.cos(m.yaw) * 0.6, y: m.y + Math.sin(m.yaw) * 0.6, z: (m.z || 0) + 1.1 * m.size, broken: !m.shield});
    if (!m.shield) g.cry(m, 'Hurt');
    return left;
  }
  /** What a kind does instead of the usual hunt. True while it is busy with that. */
  act(m, dt) {
    if (m.zombie) return m.type === KIND.screamer ? this.scream(m, dt) : m.type === KIND.spitter ? this.spit(m, dt) : false;
    return m.type === SNIPER ? this.beam(m, dt) : m.type === GRENADIER ? this.lob(m, dt) : m.type === MEDIC ? this.heal(m, dt) : false;
  }
  eye(m) { return [m.x + Math.cos(m.yaw) * 0.6 * m.size, m.y + Math.sin(m.yaw) * 0.6 * m.size, (m.z || 0) + (m.crouch ? 0.85 : 1.38) * m.size]; }

  // ---- machines --------------------------------------------------------------------------------

  /** Instead of a shot the sniper begins to aim. */
  aims(m, at) { m.beam = {until: this.game.time + KIND.beam[this.game.level], at: [...at]}; m.aiming = true; this.game.tell('beam', {x: m.x, y: m.y}); }
  beam(m, dt) {
    const g = this.game, b = m.beam, p = g.player;
    if (!b) return false;
    m.aiming = true;
    // It follows the target, and stands still for the last moment.
    if (m.visible && b.until - g.time > KIND.still) { const to = g.aimed(m, p).to, k = 1 - Math.exp(-7 * dt); b.at = b.at.map((v, i) => v + (to[i] - v) * k); }
    g.face(m, b.at[0], b.at[1], dt);
    m.pitch = Math.atan2(b.at[2] - 1.4 * m.size - (m.z || 0), Math.hypot(b.at[0] - m.x, b.at[1] - m.y));
    if (g.time < b.until) return true;
    m.beam = null;
    g.attack(m, m.distance || 20, p, b.at, true);
    return true;
  }
  /** Whoever hides behind something or stands still gets a grenade. */
  lob(m, dt) {
    const g = this.game, p = g.player;
    if (m.lob) {
      m.aiming = false;
      g.face(m, m.lob.x, m.lob.y, dt);
      if (g.time < m.lob.at) return true;
      const {x, y, z} = m.lob, from = [m.x + Math.cos(m.yaw) * 0.4, m.y + Math.sin(m.yaw) * 0.4, (m.z || 0) + 1.75 * m.size], far = Math.hypot(x - from[0], y - from[1]), a = Math.atan2(y - from[1], x - from[0]), up = throwPitch();
      m.lob = null;
      m.shotAt = g.time;
      g.blasts.fire(GRENADE, from, [Math.cos(a) * Math.cos(up), Math.sin(a) * Math.cos(up), Math.sin(up)], m, throwShare(far, z - from[2]));
      g.tell('throw', {x: m.x, y: m.y, far: true});
      return true;
    }
    if (m.lobIn === undefined) m.lobIn = 1.5 + 3 * Math.random();
    if ((m.lobIn -= dt) > 0 || p.dead || p.car || !m.known) return false;
    const seen = m.visible, x = seen ? p.x : m.known.x, y = seen ? p.y : m.known.y, d = Math.hypot(x - m.x, y - m.y), up = Math.abs((p.z || 0) - (m.z || 0)) < 1.7;
    // Out of sight only where nothing high is in between: over a low wall, not over a hedge.
    if (d < KIND.throwNear || d > KIND.throwFar || !up || (!seen && g.time - m.lastSeen > KIND.remembers) || !g.walls.sees(m.x, m.y, (m.z || 0) + 1.8, x, y, (m.z || 0) + 1.8)) { m.lobIn = 0.5; return false; }
    if (seen && !p.low && Math.hypot(p.vx, p.vy) > 3) { m.lobIn = 0.6; return false; } // whoever runs is not hit
    m.lobIn = KIND.throwEvery[g.level] * (0.8 + 0.5 * Math.random());
    m.lob = {x, y, z: (p.z || 0) + (p.low > 0.5 ? 1 : 0.4), at: g.time + KIND.raise};
    g.cry(m, 'Fire');
    if (d < 25) g.say('GRENADE - GET AWAY', 1.6, 'bad');
    return true;
  }
  /** The worst one that it can see; it goes there and repairs. */
  heal(m, dt) {
    const g = this.game;
    if ((m.seekIn = (m.seekIn || 0) - dt) <= 0) {
      m.seekIn = 0.35;
      let least = KIND.healBelow, best = null;
      for (const o of g.machines) {
        if (o === m || o.dead || Math.hypot(o.x - m.x, o.y - m.y) > KIND.healNear || Math.abs((o.z || 0) - (m.z || 0)) > 1.7) continue;
        const share = o.health / o.maxHealth - (o === m.patient ? 0.3 : 0);
        if (share < (o === m.patient ? 0.7 : least) && g.walls.sees(m.x, m.y, 1.2 + (m.z || 0), o.x, o.y, 1.2 + (o.z || 0))) { least = share; best = o; }
      }
      m.patient = best;
    }
    const o = m.patient;
    if (!o || o.dead) { m.patient = null; return false; }
    if (o.health >= o.maxHealth) { m.patient = null; return false; }
    m.aiming = false;
    if (Math.hypot(o.x - m.x, o.y - m.y) > KIND.healStands) { g.walk(m, o.x, o.y, dt, Math.min(7.6, m.spec.speed * m.skill.speed), true); m.heals = false; return true; }
    g.face(m, o.x, o.y, dt);
    m.heals = true;
    o.health = Math.min(o.maxHealth, o.health + KIND.healRate * o.skill.health * dt);
    if (g.worn.has(o.number)) g.worn.set(o.number, o.health / o.maxHealth);
    if ((m.hum = (m.hum || 0) - dt) <= 0) { m.hum = 1.4; g.tell('heal', {x: m.x, y: m.y}); }
    return true;
  }

  // ---- zombies ---------------------------------------------------------------------------------

  scream(m, dt) {
    const g = this.game, p = g.player;
    if (m.screams > 0) {
      m.screams -= dt;
      m.reach = true;
      g.face(m, p.x, p.y, dt);
      return true;
    }
    if (!m.visible || p.dead || g.time < (m.screamAt || 0)) return false;
    m.screamAt = g.time + KIND.screamEvery * (0.8 + 0.4 * Math.random());
    m.screams = KIND.screamSeconds;
    g.tell('scream', g.voiced(m));
    if (m.street) g.streets.call(p.x, p.y, KIND.screamHeard); else g.alertNear(p.x, p.y, KIND.screamHeard, m, true);
    return true;
  }
  spit(m, dt) {
    const g = this.game, p = g.player, d = Math.hypot(p.x - m.x, p.y - m.y);
    if (!m.visible || p.dead || p.car || d < KIND.spitNear || d > KIND.spitFar) return false;
    const faces = g.face(m, p.x, p.y, dt);
    m.reach = false;
    if (faces && g.time >= Math.max(m.nextShot, m.spitAt || 0)) {
      m.spitAt = g.time + KIND.spitEvery * m.skill.cadence * (0.85 + 0.3 * Math.random());
      m.shotAt = g.time;
      const from = [m.x + Math.cos(m.yaw) * 0.35, m.y + Math.sin(m.yaw) * 0.35, (m.z || 0) + 1.5 * m.size], to = [p.x, p.y, (p.z || 0) + (p.flat > 0.5 ? 0.25 : p.low > 0.5 ? 0.6 : 1.1)], far = Math.max(0.5, Math.hypot(to[0] - from[0], to[1] - from[1])), t = far / KIND.spitSpeed;
      this.spits.push({x: from[0], y: from[1], z: from[2], vx: (to[0] - from[0]) / t, vy: (to[1] - from[1]) / t, vz: (to[2] - from[2]) / t + 0.5 * KIND.spitGravity * t, damage: KIND.spitDamage * m.skill.damage, m, age: 0, was: from});
      g.tell('spit', {x: m.x, y: m.y});
    }
    return true;
  }
  /** It went down: everybody around is hurt. */
  burst(m) {
    const g = this.game, p = g.player, z = (m.z || 0) + 0.9;
    g.tell('burst', {x: m.x, y: m.y, z, r: KIND.burst});
    const reach = (o, most) => { const d = Math.hypot(o.x - m.x, o.y - m.y, (o.z || 0) - (m.z || 0)), damage = burstAt(most, d); return damage && g.walls.sees(m.x, m.y, z, o.x, o.y, (o.z || 0) + 0.9) ? damage : 0; };
    for (const o of g.everyMachine) if (o !== m && !o.dead) { const damage = reach(o, KIND.burstOthers); if (damage) g.hurtMachine(o, damage, true, m); }
    if (!p.dead && !p.car) { const damage = reach(p, KIND.burstPlayer * m.skill.damage); if (damage) g.hurtPlayer(damage, m); }
  }

  // ---- what is in the air, and the lines of light -----------------------------------------------

  update(dt) {
    const g = this.game, p = g.player;
    for (const s of this.spits) {
      s.was = [s.x, s.y, s.z];
      s.age += dt;
      const dx = s.vx * dt, dy = s.vy * dt, dz = s.vz * dt - 0.5 * KIND.spitGravity * dt * dt, l = Math.hypot(dx, dy, dz) || 1e-6, hit = g.walls.ray(s.x, s.y, s.z, dx / l, dy / l, dz / l, l);
      s.vz -= KIND.spitGravity * dt;
      s.x += dx; s.y += dy; s.z += dz;
      const body = [p.x, p.y, clamp(s.z, (p.z || 0) + 0.1, (p.z || 0) + (p.flat > 0.5 ? 0.6 : p.low > 0.5 ? 1.1 : 1.75))], met = !p.dead && !p.car && Math.hypot(body[0] - s.x, body[1] - s.y, body[2] - s.z) < 0.45;
      if (!met && !hit.n && s.z > g.indoors.floor(s.x, s.y, s.z + 0.3) && s.age < 4) continue;
      s.gone = true;
      g.tell('splash', {x: s.x, y: s.y, z: s.z});
      if (!p.dead && !p.car && (met || Math.hypot(p.x - s.x, p.y - s.y, (p.z || 0) + 0.5 - s.z) < KIND.spitWide)) g.hurtPlayer(s.damage, s.m);
    }
    if (this.spits.some(s => s.gone)) this.spits = this.spits.filter(s => !s.gone);
    this.beams = [];
    for (const m of g.machines) {
      if (m.dead) continue;
      if (m.beam) {
        const from = this.eye(m), d = m.beam.at.map((v, i) => v - from[i]), l = Math.hypot(...d) || 1, hit = g.walls.ray(...from, ...d.map(v => v / l), 60), t = Math.min(hit.n ? hit.t : 60, l + 12), still = m.beam.until - g.time <= KIND.still;
        this.beams.push({from, to: from.map((v, i) => v + d[i] / l * t), wide: still ? 0.022 : 0.011, color: still ? [16, 1.4, 0.7] : [5, 0.4, 0.2]});
      }
      if (m.heals && m.patient && !m.patient.dead) this.beams.push({from: this.eye(m), to: [m.patient.x, m.patient.y, (m.patient.z || 0) + 1.2 * m.patient.size], wide: 0.03, color: [0.5, 5, 1.6]});
      m.heals = false;
    }
  }
}
