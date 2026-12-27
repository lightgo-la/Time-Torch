// The mode ZOMBIES in the city: nobody else is left there, and they come up around the player (TTZombie.cpp and TTTrafficManager.cpp).
// Those in the maze move like the machines and are in game.mjs.
import * as C from './city.mjs';
import {zombieSkill, ZOMBIES} from './rules.mjs';

const rand = (a, b) => a + Math.random() * (b - a);
const turn = (from, to, share) => from + Math.atan2(Math.sin(to - from), Math.cos(to - from)) * Math.min(1, share);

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
    for (const m of this.walkers) if (!m.dead) this.think(m, dt);
  }
  fill() {
    const g = this.game, p = g.player, skill = zombieSkill(g.vault, g.level), any = Math.floor(Math.random() * 4);
    for (let k = 0, fresh = 0; k < 60 && fresh < 3 && this.walkers.length < ZOMBIES.street; ++k) {
      const loop = C.blockLoop(Math.floor(Math.random() * C.BLOCKS), Math.floor(Math.random() * C.BLOCKS)), c = (any + k) % 4, t = rand(0.1, 0.9), A = loop[c], B = loop[(c + 1) % 4];
      const x = A[0] + (B[0] - A[0]) * t, y = A[1] + (B[1] - A[1]) * t, far = Math.hypot(x - p.x, y - p.y);
      if (far < ZOMBIES.near || far > ZOMBIES.far || (far < 45 && this.game.walls.sees(p.x, p.y, 1.6, x, y, 1.2)) || !g.traffic.free(x, y, 1)) continue;
      const m = this.makeZombie(x, y, this.count, this.count % 4 === 3 ? 3 : 0, skill);
      Object.assign(m, {street: true, wild: true, z: C.groundAt(x, y), base: [x, y], goal: [x, y]});
      this.walkers.push(m);
      ++this.count;
      ++fresh;
    }
  }
  /** Noise: whoever hears it comes. */
  call(x, y, radius) { for (const m of this.walkers) if (!m.dead && Math.hypot(m.x - x, m.y - y) < radius) this.notice(m, x, y); }
  notice(m, x, y) {
    const g = this.game;
    if (!m.hunting) { m.hunting = true; m.nextShot = Math.max(m.nextShot, g.time + m.spec.reaction * m.skill.reaction); g.tell('alert', {x: m.x, y: m.y, zombie: true}); }
    m.known = {x, y, z: g.player.z}; // always where the player is or was
    m.lastSeen = g.time;
  }
  think(m, dt) {
    const g = this.game, p = g.player, dx = p.x - m.x, dy = p.y - m.y, d = Math.hypot(dx, dy);
    m.speed = 0;
    g.indoors.stand(m, dt);
    if ((m.sightIn -= dt) <= 0) {
      m.sightIn = 0.2;
      const near = d <= m.spec.sight * m.skill.sight && (m.hunting || d <= 4 || (dx * Math.cos(m.yaw) + dy * Math.sin(m.yaw)) / d >= Math.cos(75 * Math.PI / 180));
      m.visible = !p.dead && near && g.walls.sees(m.x, m.y, 1.5 * m.size + m.z, p.x, p.y, 1.2 + p.z);
      if (m.visible || (!p.dead && g.glow > 0.5 && d < ZOMBIES.light)) this.notice(m, p.x, p.y);
    }
    m.reach = m.hunting && d < 10;
    if (m.hunting) {
      if (m.visible) {
        m.yaw = turn(m.yaw, Math.atan2(dy, dx), 12 * dt);
        // The player inside a car cannot be reached.
        if (d <= m.gun.range && g.time >= m.nextShot && !p.car) g.attack(m, d);
      }
      if (d > 1 || !m.visible) g.walk(m, m.known.x, m.known.y, dt, Math.min(7.6, m.spec.speed * m.skill.speed), true, m.known.z);
      if (g.time - m.lastSeen > ZOMBIES.giveUp) { m.hunting = false; m.base = m.goal = [m.x, m.y]; }
    } else if (m.wait > 0) m.wait -= dt;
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
