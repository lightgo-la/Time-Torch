// Monsters in the houses: they go in, rage from floor to floor, look for the player there and leave again, also through the windows.
// The rules are in mind.mjs (TTMindLogic.h); this is what TTProwl.cpp does in the Windows edition. Metres.
import {KERB, groundAt} from './city.mjs';
import {ALWAYS, floorAt, homeOf} from './indoors.mjs';
import {MIND, afterFall, handFor, mindFor, roundsIn} from './mind.mjs';

const turn = (from, to, share) => from + Math.atan2(Math.sin(to - from), Math.cos(to - from)) * Math.min(1, share);
const cm = v => v / 100;
const PACE = 2.1; // through the rooms, m/s: faster than a stroll, so that something happens

export class Prowl {
  constructor(game) { Object.assign(this, {game, wait: 2}); }
  mind(m) { return m.mind || (m.mind = mindFor(this.game.level, m.zombie)); }
  hand(m) { return m.hand || (m.hand = handFor(this.game.level, m.zombie)); }
  /** The last floor of a house that is there, from the ground up; those far below the player are missing. */
  highest(h) { let k = Math.min(ALWAYS, h.plan.floors) - 1; while (k < h.plan.floors && this.game.indoors.shown(h.n, k + 1)) ++k; return k; }

  // ---- on the way ------------------------------------------------------------------------------

  /** In the air. True while it is. */
  fly(m, dt) {
    const g = this.game;
    if (m.leap) {
      const l = m.leap, way = l.out ? l.sign : -l.sign;
      m.yaw = turn(m.yaw, l.side ? way * Math.PI / 2 : way > 0 ? 0 : Math.PI, 14 * dt);
      g.leap(m, dt);
      m.walked += (m.speed || 0) * dt;
      return true;
    }
    if (!m.falls) return false;
    g.walls.move(m, m.vx * dt, m.vy * dt, Math.min(m.radius, 0.5));
    const deep = g.fall(m, dt, Math.min(m.radius, 0.5));
    if (!deep) return true;
    m.vx = m.vy = 0;
    g.tell('thud', {x: m.x, y: m.y, z: m.z, hard: Math.min(1, deep / 700)});
    const r = m.rival === undefined ? null : g.royale.match.rivals[m.rival];
    if (r) m.health = r.health = afterFall(r.health, r.maxHealth, deep); else m.health = afterFall(m.health, m.maxHealth, deep);
    if (deep > 300) m.hitAt = g.time;
    return false;
  }
  /** Walks to a place, through a window if that is much shorter. */
  go(m, x, y, z, dt, speed, face) {
    const g = this.game, home = g.indoors;
    if (this.mind(m).windows && (m.lookIn = (m.lookIn || 0) - dt) <= 0) { m.lookIn = 0.7; m.window = this.window(m, x, y, z); }
    const w = m.window;
    if (w) {
      const inside = home.at(m.x, m.y) === w.house, [px, py] = (inside ? w.in : w.out).map(cm);
      if (Math.hypot(px - m.x, py - m.y) > 0.3) { g.walk(m, px, py, dt, speed, face, inside ? m.z : KERB); return; }
      const way = inside ? w.sign : -w.sign, leap = home.leapAt(m.x, m.y, m.z, w.side ? 0 : way, w.side ? way : 0);
      m.window = null;
      if (leap && leap.pane === w.pane) { this.jump(m, leap); return; }
      m.lookIn = 4; // something stands there
    }
    g.walk(m, x, y, dt, speed, face, z);
  }
  jump(m, leap) { Object.assign(m, {leap, top: m.z, vx: 0, vy: 0, window: null}); }
  window(m, x, y, z) {
    const g = this.game, here = g.indoors.at(m.x, m.y), there = g.indoors.at(x, y);
    if (here === there || (here && there)) return null; // out of one house first, the other one comes later
    const h = here || there, w = homeOf(h).shortcut([m.x * 100, m.y * 100], (m.z - KERB) * 100, [x * 100, y * 100], (z - KERB) * 100, m.zombie ? MIND.zombieJumps : MIND.jumps);
    return w && g.indoors.shown(h.n, w.level) ? Object.assign(Object.create(w), {house: h}) : null;
  }

  // ---- in a house ------------------------------------------------------------------------------

  /** Into a house, or on through the one where it is. seeks: looks for the player there, on the floor where they were. */
  start(m, h, seeks = null) {
    const g = this.game, mind = this.mind(m), inside = g.indoors.at(m.x, m.y) === h, top = this.highest(h);
    const from = seeks ? Math.min(top, g.indoors.level(h, seeks.z)) : inside ? Math.min(top, g.indoors.level(h, m.z)) : 0;
    const stops = roundsIn(homeOf(h), Math.floor(Math.random() * 2 ** 31), from, seeks ? 1 + Math.floor(mind.search / 3) : mind.floors, top);
    if (!stops.length) return false;
    m.visit = {h, stops: seeks ? stops.slice(0, mind.search + 1) : stops, seeks: !!seeks, k: 0, blows: 0, next: 0, stuck: 0, near: Infinity, back: inside ? g.indoors.door(h, m.x, m.y) : [m.x, m.y], until: g.time + (seeks ? mind.memory + 12 : 90)};
    return true;
  }
  end(m) { m.visit = m.window = null; }
  /** One step of a visit. False when it is over. */
  step(m, dt) {
    const g = this.game, v = m.visit, mind = this.mind(m), s = v.stops[v.k], run = Math.min(m.zombie ? 3.2 : 4.5, m.spec.speed * m.skill.speed), pace = v.seeks ? run : Math.min(PACE, run);
    if (g.time > v.until) { this.end(m); return false; }
    if (!s) {
      // Enough: out again, and on in the street.
      if (g.indoors.at(m.x, m.y) !== v.h) { this.end(m); return false; }
      this.go(m, ...v.back, KERB, dt, pace, true);
      if (this.held(m, v, dt)) v.back = g.indoors.door(v.h, m.x, m.y);
      return true;
    }
    const [x, y] = s.at.map(cm), z = floorAt(s.level);
    if (Math.hypot(x - m.x, y - m.y) > 0.45 || Math.abs(m.z - z) > 0.7) {
      this.go(m, x, y, z, dt, pace, true);
      if (this.held(m, v, dt)) this.next(v); // others are in the way, or something has fallen there
      return true;
    }
    if (v.facing === undefined) { v.facing = s.window ? s.window.side ? s.window.sign * Math.PI / 2 : s.window.sign > 0 ? 0 : Math.PI : this.thing(v.h, s, m); v.next = g.time + 0.35; v.most = v.seeks ? 0 : s.window ? 1 : 2 + Math.floor(Math.random() * 2); }
    m.yaw = turn(m.yaw, v.facing, 9 * dt);
    m.reach = m.zombie;
    if (g.time < v.next) return true;
    if (v.blows >= v.most) { m.reach = false; this.next(v); return true; }
    ++v.blows;
    v.next = g.time + mind.rage * (0.4 + 0.3 * Math.random());
    m.shotAt = g.time;
    if (s.window) {
      const w = s.window, out = w.side ? [0, w.sign] : [w.sign, 0];
      g.shatter([{n: v.h.n, side: w.side, sign: w.sign, level: w.level, pane: w.pane, x: x + out[0] * 0.8, y: y + out[1] * 0.8, z: z + 1.3}]);
      // The last one may be the way out.
      if (mind.windows && v.k === v.stops.length - 1 && w.goes && s.level <= (m.zombie ? MIND.zombieJumps : MIND.jumps)) {
        const leap = g.indoors.leapAt(m.x, m.y, m.z, ...out);
        if (leap) { this.jump(m, leap); this.next(v); return true; }
      }
    }
    const a = v.facing;
    g.tell('rage', {x: m.x + Math.cos(a) * 0.7, y: m.y + Math.sin(a) * 0.7, z: m.z + 0.9, n: [-Math.cos(a), -Math.sin(a), 0.4], zombie: m.zombie, glass: !!s.window});
    if (m.zombie && Math.random() < 0.35) g.cry(m, 'Moan');
    return true;
  }
  next(v) { ++v.k; v.blows = 0; v.stuck = 0; v.near = Infinity; v.facing = undefined; }
  /** Does it get no further? */
  held(m, v, dt) {
    v.stuck = m.leap || m.falls || m.speed > 0.35 ? Math.max(0, v.stuck - dt) : v.stuck + dt;
    if (v.stuck < 1.6) return false;
    v.stuck = 0;
    return true;
  }
  /** The direction of what stands next to a place. */
  thing(h, s, m) {
    let best = Infinity, a = m.yaw;
    for (const p of homeOf(h).on(s.level).inside) { const dx = p.x - s.at[0], dy = p.y - s.at[1], d = Math.hypot(dx, dy); if (d < best) { best = d; a = Math.atan2(dy, dx); } }
    return a;
  }

  // ---- who goes in -----------------------------------------------------------------------------

  /** Somebody who saw the player and does not any more: into the house where the player must be. Returns false when that is no house. */
  seek(m, x, y, z) { const h = this.game.indoors.at(x, y); return !!h && this.start(m, h, {z}); }
  /** Now and then one of those around goes into a house; first of all into the one where the player is. */
  update(dt, all, may = m => !m.hunting, pause = 1) {
    const g = this.game, p = g.player;
    if ((this.wait -= dt) > 0) return;
    this.wait = pause * MIND.visitEvery * (0.6 + 0.8 * Math.random());
    if (p.dead || all.filter(m => m.visit && !m.dead).length >= MIND.visits) return;
    const free = all.filter(m => !m.dead && !m.visit && !m.leap && !m.falls && may(m) && Math.hypot(m.x - p.x, m.y - p.y) < 70);
    if (!free.length || Math.random() > 2 * mindFor(g.level, false).homes) return;
    const m = free[Math.floor(Math.random() * free.length)], far = h => Math.hypot(h.x - m.x, h.y - m.y), home = g.indoors.home;
    if (home && far(home) < MIND.houseNear && Math.random() < 0.5) { this.start(m, home); return; }
    const near = g.indoors.houses.filter(h => far(h) < MIND.houseNear);
    // Rather one that the player can see.
    near.sort((a, b) => far(a) + 0.5 * Math.hypot(a.x - p.x, a.y - p.y) - far(b) - 0.5 * Math.hypot(b.x - p.x, b.y - p.y));
    if (near.length) this.start(m, near[Math.floor(Math.random() ** 2 * Math.min(4, near.length))]);
  }
  /** Badly hurt, and running: into the nearest house, where nobody sees it. */
  shelter(m) {
    const far = h => Math.hypot(h.x - m.x, h.y - m.y), h = this.game.indoors.houses.reduce((a, b) => far(b) < far(a) ? b : a);
    return far(h) < 0.6 * MIND.houseNear && this.start(m, h);
  }
  /** A place in a house around the player where one of them can come up unseen: {x, y, z, h}, or null. */
  hideout() {
    const g = this.game, p = g.player, home = g.indoors.home;
    for (let k = 0; k < 12; ++k) {
      const near = g.indoors.houses.filter(h => Math.hypot(h.x - p.x, h.y - p.y) < 60), h = home && Math.random() < 0.5 ? home : near[Math.floor(Math.random() * near.length)];
      if (!h) return null;
      const mine = h === home ? g.indoors.level(h, p.z) : 0, level = h === home ? mine + (Math.random() < 0.5 ? 1 : -1) : Math.random() < 0.6 ? 0 : 1;
      if (level < 0 || level >= h.plan.floors || !g.indoors.shown(h.n, level)) continue;
      const lie = homeOf(h).on(level).lie, [x, y] = lie[Math.floor(Math.random() * lie.length)].map(cm), z = floorAt(level), far = Math.hypot(x - p.x, y - p.y);
      if ((far < 7 && Math.abs(z - p.z) < 1.7) || g.sighted(x, y, z + 1.4) || g.walls.sees(p.x, p.y, (p.z || 0) + 1.6, x, y, z + 0.8)) continue;
      return {x, y, z, h};
    }
    return null;
  }
}
