// The mode ZOMBIES in the city: nobody else is left there, and they come up around the player (TTZombie.cpp and TTTrafficManager.cpp).
// Those in the maze move like the machines and are in game.mjs.
import * as C from './city.mjs';
import {zombieKind, zombieSkill, ZOMBIES} from './rules.mjs';
import {MIND} from './mind.mjs';

const rand = (a, b) => a + Math.random() * (b - a);

export class Streets {
  constructor(game, makeZombie) { Object.assign(this, {game, makeZombie, walkers: [], keep: 0, count: 0}); }
  update(dt) {
    const g = this.game, p = g.player;
    if (!g.zombies || p.x > -8 || g.respawn > 0) { this.walkers = []; return; }
    this.walkers = this.walkers.filter(m => {
      if (m.dead) { if (g.time - m.deadAt < 1.6) return true; g.tell('sentHome', {x: m.x, y: m.y, size: m.size}); return false; }
      return Math.hypot(m.x - p.x, m.y - p.y) < ZOMBIES.leaves;
    });
    if ((this.keep -= dt) <= 0) { this.keep = 1; this.fill(); }
    g.prowl.update(dt, this.walkers);
    for (const m of this.walkers) if (!m.dead) this.think(m, dt);
  }
  fill() {
    const g = this.game, p = g.player, skill = zombieSkill(g.vault, g.level), any = Math.floor(Math.random() * 4);
    for (let k = 0, fresh = 0; k < 60 && fresh < 3 && this.walkers.length < ZOMBIES.street; ++k) {
      // Every third one comes up inside a house.
      if (this.count % MIND.insideEvery === 1 && k < 6) {
        const at = g.prowl.hideout();
        if (at) {
          const m = this.makeZombie(at.x, at.y, this.count, zombieKind(this.count, g.vault, g.level), skill), out = g.indoors.door(at.h, at.x, at.y);
          Object.assign(m, {street: true, wild: true, z: at.z, base: out, goal: out});
          g.prowl.start(m, at.h);
          this.walkers.push(m);
          ++this.count;
          ++fresh;
          continue;
        }
      }
      const loop = C.blockLoop(Math.floor(Math.random() * C.BLOCKS), Math.floor(Math.random() * C.BLOCKS)), c = (any + k) % 4, t = rand(0.1, 0.9), A = loop[c], B = loop[(c + 1) % 4];
      const x = A[0] + (B[0] - A[0]) * t, y = A[1] + (B[1] - A[1]) * t, far = Math.hypot(x - p.x, y - p.y);
      if (far < ZOMBIES.near || far > ZOMBIES.far || (far < 45 && this.game.walls.sees(p.x, p.y, 1.6, x, y, 1.2)) || !g.traffic.free(x, y, 1)) continue;
      const m = this.makeZombie(x, y, this.count, zombieKind(this.count, g.vault, g.level), skill);
      Object.assign(m, {street: true, wild: true, z: C.groundAt(x, y), base: [x, y], goal: [x, y]});
      this.walkers.push(m);
      ++this.count;
      ++fresh;
    }
  }
  /** Noise: whoever hears it comes. */
  call(x, y, radius) { for (const m of this.walkers) if (!m.dead && Math.hypot(m.x - x, m.y - y) < radius) this.hear(m, x, y); }
  /** Out of a house it comes from more or less there, until it has found out more (prowl.mjs). */
  hear(m, x, y) { const g = this.game; if (m.visible || !g.prowl.hear(m, x, y, g.player.z)) this.notice(m, x, y); else this.notice(m, ...g.about(m, x, y)); }
  notice(m, x, y) {
    const g = this.game;
    if (!m.hunting) { m.hunting = true; m.nextShot = Math.max(m.nextShot, g.time + m.spec.reaction * m.skill.reaction); g.tell('alert', {x: m.x, y: m.y, zombie: true}); }
    m.known = {x, y, z: g.player.z}; // always where the player is or was
    m.lastSeen = g.time;
  }
  think(m, dt) {
    const g = this.game, p = g.player, dx = p.x - m.x, dy = p.y - m.y, d = Math.hypot(dx, dy);
    m.speed = 0;
    if (g.prowl.fly(m, dt)) return;
    g.indoors.stand(m, dt);
    if ((m.sightIn -= dt) <= 0) {
      m.sightIn = 0.2;
      const near = d <= m.spec.sight * m.skill.sight && (m.hunting || d <= 4 || (dx * Math.cos(m.yaw) + dy * Math.sin(m.yaw)) / d >= Math.cos(75 * Math.PI / 180));
      m.visible = !p.dead && near && g.sighted(m.x, m.y, 1.5 * m.size + m.z);
      if (m.visible || (!p.dead && g.glow > 0.5 && d < ZOMBIES.light)) this.notice(m, p.x, p.y);
    }
    if (m.visible) g.prowl.sees(m, p);
    // Shots out of a house: first more or less there, and when it knows from where, up the stairs.
    if (!m.visible && g.prowl.busy(m)) {
      if (g.prowl.chase(m, dt)) { m.reach = m.hunting && d < 10; m.walked += m.speed * dt; return; }
      if (!g.prowl.busy(m)) { m.hunting = false; m.window = null; m.base = m.goal = [m.x, m.y]; }
    }
    if (!m.visit) m.reach = m.hunting && d < 10;
    if (m.hunting && g.kinds.act(m, dt)) { m.visit = null; m.walked += m.speed * dt; return; }
    if (m.hunting) {
      m.visit = null;
      if (m.visible) {
        const faces = g.face(m, p.x, p.y, dt);
        // The player inside a car cannot be reached.
        if (faces && d <= m.gun.range && g.time >= m.nextShot && !p.car) g.attack(m, d);
      }
      if (d > 1 || !m.visible) g.prowl.go(m, ...(m.visible && Math.abs(p.z - m.z) < 1 ? g.swerve(m, p, d) : [m.known.x, m.known.y]), m.known.z, dt, Math.min(7.6, m.spec.speed * m.skill.speed), true);
      // Where they were nobody is any more: it looks around in the house, or gives up.
      const lost = g.time - m.lastSeen, there = Math.hypot(m.known.x - m.x, m.known.y - m.y) < 1.2 && Math.abs(m.known.z - m.z) < 1.7;
      if (lost > g.prowl.mind(m).memory || (there && lost > 1.5)) {
        m.hunting = false;
        m.window = null;
        if (!g.prowl.seek(m, m.known.x, m.known.y, m.known.z)) m.base = m.goal = [m.x, m.y];
      }
    } else if (m.visit) { if (!g.prowl.step(m, dt)) m.base = m.goal = [m.x, m.y]; }
    else if (m.wait > 0) m.wait -= dt;
    else {
      g.walk(m, ...m.goal, dt, 0.95, true);
      m.held = m.speed < 0.3 ? (m.held || 0) + dt : 0;
      if (Math.hypot(m.goal[0] - m.x, m.goal[1] - m.y) < 0.9 || m.held > 1) {
        const a = rand(0, 2 * Math.PI), r = rand(1.5, 7);
        m.held = 0;
        m.wait = rand(0.5, 5);
        m.goal = [m.base[0] + Math.cos(a) * r, m.base[1] + Math.sin(a) * r];
      }
    }
    m.walked += m.speed * dt;
  }
}
