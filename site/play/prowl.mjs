// Monsters in the houses: they go in, rage from floor to floor, look for the player there and leave again, also through the windows.
// The rules are in mind.mjs (TTMindLogic.h); this is what TTProwl.cpp does in the Windows edition. Metres.
import {KERB, groundAt} from './city.mjs';
import {ALWAYS, floorAt, homeOf} from './indoors.mjs';
import {foot, top} from './houses.mjs';
import {COVER} from './data.mjs';
import {MIND, afterFall, floorFor, goesIn, handFor, mindFor, nextFloor, roundsIn} from './mind.mjs';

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
    const g = this.game, mind = this.mind(m), inside = g.indoors.at(m.x, m.y) === h, top = seeks ? h.plan.floors : this.highest(h); // where the player is all floors around them are there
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

  // ---- somebody up there shoots at it ----------------------------------------------------------
  // m.mark: where the shots come from, as far as it knows: {h, level, at: [x, y, z], knows, until, pin, waited, decided, sure, storms}

  /** Hit out of a house or from its roof. After a moment it knows from where. False when that place is no house. */
  struck(m, x, y, z) {
    const g = this.game, h = g.indoors.at(x, y), mind = this.mind(m);
    if (!h) return false;
    if (!m.mark || m.mark.h !== h) m.mark = {h, knows: g.time + mind.trace * (0.7 + 0.6 * Math.random()), waited: 0, stuck: 0};
    const k = m.mark;
    // The flash at the window: every other shot shows the place again.
    k.at = [x, y, z];
    k.level = g.indoors.level(h, z);
    k.more = 0;
    k.until = Math.max(g.time, k.knows) + mind.memory + (k.storms ? 12 + 6 * k.level : 0);
    k.pin = mind.pin;
    return true;
  }
  /** It hears a shot there, or the others tell it: that takes longer. */
  hear(m, x, y, z) {
    const news = !m.mark;
    if (!this.struck(m, x, y, z)) return false;
    if (news) m.mark.knows = this.game.time + this.mind(m).trace * (1 + Math.random());
    return true;
  }
  /** It sees them now: no question any more. */
  sees(m, p) {
    if (m.mark) { if (this.struck(m, p.x, p.y, p.z || 0)) { m.mark.sure = true; m.mark.knows = Math.min(m.mark.knows, this.game.time); } else m.mark = null; }
    if (m.visit && m.visit.seeks) this.end(m);
  }
  forget(m) { m.mark = m.ducks = null; m.crouch = false; if (m.visit && m.visit.seeks) this.end(m); }
  /** Something to do about them, or on the way through their house. */
  busy(m) { return !!m.mark || !!(m.visit && m.visit.seeks); }
  storming(m, h = null) { const its = m.visit && m.visit.seeks ? m.visit.h : m.mark && m.mark.storms ? m.mark.h : null; return !!its && (!h || its === h); }
  /** So much further than usual it sees and shoots: it knows where to look. */
  reach(m) { return m.mark && this.game.time >= m.mark.knows ? this.mind(m).reach : 1; }
  range(m) { return m.spec.range * (m.blade ? 1 : this.reach(m)); }
  /** May it go into a house after somebody? The guard of the vault and the two on the way to it stay. */
  mayLeave(m) { return m.street || (m.type !== 4 && m.number !== 1 && m.number !== 2); }
  /** The place on another floor that is nearest to where it looks now. */
  lookOn(k, level) {
    const [x, y] = homeOf(k.h).on(level).lie.map(q => q.map(cm)).reduce((a, b) => Math.hypot(b[0] - k.at[0], b[1] - k.at[1]) < Math.hypot(a[0] - k.at[0], a[1] - k.at[1]) ? b : a);
    k.level = level;
    k.at = [x, y, floorAt(level)];
  }
  decide(m) {
    const g = this.game, k = m.mark, mind = this.mind(m), level = k.sure ? k.level : floorFor(mind, k.level, k.h.plan.floors, Math.random(), Math.random());
    k.decided = true;
    if (level !== k.level) this.lookOn(k, level);
    const many = g.closeMachines.filter(o => o !== m && !o.dead && this.storming(o, k.h)).length;
    k.storms = many < mind.many && this.mayLeave(m) && Math.hypot(k.at[0] - m.x, k.at[1] - m.y) < MIND.stormFar && goesIn(mind, m.number, m.blade);
    if (k.storms) k.until += 12 + 6 * level; // the stairs take their time
    // The others of its crew hear it.
    if (m.rival !== undefined || m.wild) return;
    for (const o of m.street ? g.heist.crew : g.machines) if (o !== m && !o.dead && !this.busy(o) && Math.hypot(o.x - m.x, o.y - m.y) < m.skill.radio && this.hear(o, ...k.at) && !o.hunting && !o.street) g.alert(o, ...g.about(o, k.at[0], k.at[1]), false);
  }
  /** It looks around, shoots at the window, takes cover from it, or goes in and up the stairs. False when it has nothing to do (any more). */
  chase(m, dt) {
    const g = this.game, k = m.mark, run = Math.min(7.6, m.spec.speed * m.skill.speed);
    if (m.visit && !m.visit.seeks) this.end(m);
    if (m.visit) {
      m.aiming = !m.blade; // round every corner with the weapon up
      if (this.step(m, dt)) return true;
      this.forget(m);
      return false;
    }
    if (!k || g.time > k.until) { this.forget(m); return false; }
    if (g.time < k.knows) {
      if (m.zombie) return false; // more or less there
      // The better ones get out of the line of fire at once. All look around.
      if (this.cover(m, dt, run, k.at, MIND.duckAgain)) return true;
      const a = Math.atan2(k.at[1] - m.y, k.at[0] - m.x) + 0.7 * Math.sin(2.2 * g.time + m.number);
      m.aiming = !m.blade;
      g.face(m, m.x + Math.cos(a) * 3, m.y + Math.sin(a) * 3, dt);
      return true;
    }
    if (!k.decided) this.decide(m);
    return k.storms ? this.storm(m, dt, run) : this.answer(m, dt, run);
  }
  storm(m, dt, run) {
    const g = this.game, k = m.mark, inside = g.indoors.at(m.x, m.y) === k.h, [x, y, z] = k.at;
    m.aiming = inside && !m.blade;
    m.pitch = 0;
    if (!inside && this.waits(m, dt)) return true;
    if (g.time < (k.aside || 0)) { // around what is in the way, now left, now right
      const a = Math.atan2(y - m.y, x - m.x) + (k.tries % 2 ? 1.92 : -1.92);
      g.walk(m, m.x + Math.cos(a) * 2, m.y + Math.sin(a) * 2, dt, Math.min(2.6, run), true);
      return true;
    }
    const there = inside && Math.hypot(x - m.x, y - m.y) < 1.3 && Math.abs((m.z || 0) - z) < 1.7;
    if (!there) this.go(m, x, y, z, dt, run, true);
    let held = !there && this.held(m, k, dt); // after the step: it says how far that went
    if (held && (k.tries = (k.tries || 0) + 1) < 4) { held = false; k.aside = g.time + 0.7; }
    if (there || (inside && held)) {
      // Nobody there. Perhaps it was the floor above, or the one below?
      if (!k.more) k.guess = k.level;
      const other = held || k.sure ? -1 : nextFloor(this.mind(m), k.guess, k.h.plan.floors, k.more);
      if (other >= 0) { ++k.more; this.lookOn(k, other); k.until = Math.max(k.until, g.time + 12); return true; }
      // Then through the rooms around it.
      m.mark = null;
      return this.start(m, k.h, {z});
    }
    if (held) k.storms = false; // no way through
    return true;
  }
  /** Not one after the other through the door. */
  waits(m, dt) {
    const g = this.game, k = m.mark, team = this.mind(m).team, [x, y] = g.indoors.door(k.h, m.x, m.y), d = Math.hypot(x - m.x, y - m.y);
    if (team < 2 || k.waited > MIND.gather || d > MIND.doorNear || d < MIND.doorHere) return false;
    let near = 1, coming = 0;
    for (const o of g.closeMachines) if (o !== m && !o.dead && this.storming(o, k.h) && Math.abs((o.z || 0) - (m.z || 0)) < 1.7) { const way = Math.hypot(o.x - x, o.y - y); if (way < MIND.doorNear + 1) ++near; else if (way < MIND.gatherComing) ++coming; }
    if (near >= team || !coming) return false;
    k.waited += dt;
    k.stuck = 0;
    m.aiming = !m.blade;
    g.face(m, x, y, dt);
    return true;
  }
  answer(m, dt, run) {
    const g = this.game, k = m.mark, [x, y, z] = k.at, d = Math.hypot(x - m.x, y - m.y), low = 1.4 * (m.size || 1) + (m.z || 0);
    if (m.ducks) { if (this.cover(m, dt, run, k.at, 0)) return true; k.pin = this.mind(m).pin; } // and once more
    if ((k.lineIn = (k.lineIn || 0) - dt) <= 0) { k.lineIn = 0.3; k.line = !m.blade && d <= this.range(m) && g.walls.sees(m.x, m.y, low, x, y, z + 1.35); }
    m.aiming = !m.blade;
    m.pitch = Math.atan2(z + 1.35 - low, Math.max(1, d));
    const faces = g.face(m, x, y, dt);
    if (k.line && k.pin > 0) {
      // Nobody to be seen, but whoever looks out of there now will be sorry.
      k.pin -= dt;
      if (faces && g.time >= m.nextShot && g.mayShoot(m)) g.attack(m, d, g.player, [x, y, z + 1.35]);
      return true;
    }
    this.cover(m, dt, run, k.at, MIND.duckAgain); // or it keeps an eye on the window
    return true;
  }
  /** Badly hurt or with an empty weapon, in front of somebody in a room or in the street: out of sight for a moment. True while it does that. */
  withdraw(m, p, dt, run) {
    if (m.ducks && Math.hypot(m.ducks.x - m.x, m.ducks.y - m.y) < 0.7) { m.ducks = null; m.crouch = false; } // found: it fights
    return (!!m.ducks || (!m.blade && (m.health < this.mind(m).cover * m.maxHealth || m.mag <= 0))) && this.cover(m, dt, run, [p.x, p.y, p.z || 0], MIND.coverAgain);
  }
  cover(m, dt, run, eye, again) {
    const g = this.game;
    if (!m.ducks) {
      if (!this.mind(m).cover || m.zombie || m.type === 4 || g.time < (m.duckIn || 0)) return false;
      m.duckIn = g.time + again;
      const at = this.hidden(m, eye);
      if (!at) return false;
      m.ducks = {x: at[0], y: at[1], low: at.low, until: g.time + MIND.coverSeconds + Math.hypot(at[0] - m.x, at[1] - m.y) / 3};
    }
    const c = m.ducks;
    if (g.time > c.until) { m.ducks = null; m.crouch = false; m.mag = Math.max(m.mag, m.gun.mag); return false; }
    if (Math.hypot(c.x - m.x, c.y - m.y) > (c.low ? 0.25 : 0.6)) { m.aiming = m.crouch = false; g.walk(m, c.x, c.y, dt, run, true, m.z || 0); return true; }
    m.aiming = !m.blade;
    m.crouch = !!c.low;
    g.face(m, eye[0], eye[1], dt);
    c.until = Math.min(c.until, g.time + MIND.coverSeconds);
    return true;
  }
  /** The nearest place that somebody does not see from there, or null. */
  hidden(m, [ex, ey, ez]) {
    const g = this.game, z = m.z || 0, cell = g.maze.at(m.x, m.y), h = cell < 0 ? g.indoors.at(m.x, m.y) : null, all = [];
    if (cell >= 0) for (const c of g.maze.within(cell, 2)) all.push([g.maze.x(c), g.maze.y(c)]);
    else if (h) {
      const home = homeOf(h), level = g.indoors.level(h, z);
      all.push(...home.on(level).lie.map(q => q.map(cm)));
      // Or a few steps to the stairs.
      if (level < home.floors) all.push(foot(home.flights[level]).map(cm));
      if (level > 0) all.push(top(home.flights[level - 1]).map(cm));
    } else for (const far of [3.5, 7, 12]) for (let k = 0; k < 8; ++k) { const a = Math.PI / 4 * k + 0.35, q = [m.x + Math.cos(a) * far, m.y + Math.sin(a) * far]; if (!g.indoors.at(...q, 0.6)) all.push(q); }
    const d = q => Math.hypot(q[0] - m.x, q[1] - m.y);
    all.sort((a, b) => d(a) - d(b));
    // On their feet where they are out of sight altogether, crouched behind something low.
    for (const q of all) {
      const up = g.walls.sees(ex, ey, ez + 1.55, q[0], q[1], z + 1.3);
      if (up && g.walls.sees(ex, ey, ez + 1.55, q[0], q[1], z + COVER.lowMarks[0] * m.size)) continue;
      if (cell < 0 && !h && !g.walls.sees(m.x, m.y, z + 0.9, q[0], q[1], z + 0.9)) continue;
      if (cell >= 0 && up && !g.walls.sees(m.x, m.y, z + 1.3, q[0], q[1], z + 1.3)) continue; // straight there, not round corners
      q.low = up;
      return q;
    }
    return null;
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
