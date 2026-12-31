// Side quest of the city: machines rob a shop, the player is asked whether to help the police. The rules are those of
// TTQuestLogic.h; Tests/Web compares them. Below: the machines and the two officers at the shop.
import * as C from './city.mjs';
import {FOLK, HEIST, WEAPONS} from './data.mjs';
import {cone} from './walls.mjs';
import {nextSeed} from './rules.mjs';
import {floorAt} from './indoors.mjs';

const roll = (dice, sides) => (dice >>> 12) % sides;
export const waitFor = (least, more, dice) => least + more * roll(dice, 1001) / 1000;

/** Machines of a robbery, different every time: indexes of ROBBERS. */
export function crewFor(vault, dice) {
  dice = nextSeed(dice);
  const usual = Math.min(5, 3 + Math.floor((Math.max(1, vault) - 1) / 2)), count = Math.max(3, Math.min(5, usual - 1 + roll(dice, 3))), crew = [0];
  let rifle = vault < 3;
  while (crew.length < count) {
    dice = nextSeed(dice);
    crew.push([0, 0, 1, 3, 2][roll(dice, rifle ? 4 : 5)]);
    rifle ||= crew.at(-1) === 2;
  }
  return crew;
}

/** The middle of the sidewalk on one side of a block, not too near and not too far; pick is any whole number. */
export function findSpot(x, y, pick) {
  const all = [];
  for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) {
    const loop = C.blockLoop(i, j);
    for (let s = 0; s < 4; ++s) {
      const A = loop[s], B = loop[(s + 1) % 4], wx = B[0] - A[0], wy = B[1] - A[1], l = Math.hypot(wx, wy), at = [A[0] + wx / 2, A[1] + wy / 2], away = Math.hypot(at[0] - x, at[1] - y);
      if (away >= HEIST.near && away <= HEIST.far) all.push({x: at[0], y: at[1], ax: wx / l, ay: wy / l});
    }
  }
  return all.length ? all[pick % all.length] : null;
}

/** TTQuest::Heist: quiet, then a question (offered), then the fight (active). */
export class Quest {
  now = 'quiet'; left = HEIST.first; stopped = 0; dice = 1;
  /** On the way from one vault to the next: also right in front of the gate. */
  between = false;
  shuffle(seed) { this.dice = nextSeed(seed); if (this.now === 'quiet') this.left = waitFor(HEIST.first, HEIST.firstMore, this.dice); return this; }
  /** The player leaves the vault with the coin: most times there is an alarm soon after. */
  vaultSecured() {
    if (this.now !== 'quiet') return;
    this.dice = nextSeed(this.dice);
    this.between = roll(this.dice, HEIST.chance) !== 0;
    if (!this.between) return;
    this.dice = nextSeed(this.dice);
    this.left = Math.min(this.left, waitFor(HEIST.soon, HEIST.soonMore, this.dice));
  }
  end(event) { this.now = 'quiet'; this.between = false; this.dice = nextSeed(this.dice); this.left = waitFor(HEIST.gap, HEIST.gapMore, this.dice); return event; }
  update(seconds, free, machines) {
    if (this.now === 'quiet') {
      if (free) this.left -= seconds;
      if (this.left > 0) return '';
      this.now = 'offered';
      this.left = HEIST.offer;
      return 'offered';
    }
    this.left -= seconds;
    if (this.now === 'offered') return this.left <= 0 || !free ? this.end('refused') : '';
    if (machines <= 0) { ++this.stopped; return this.end('won'); }
    return this.left <= 0 ? this.end('lost') : '';
  }
  answer(yes) {
    if (this.now !== 'offered') return '';
    if (!yes) return this.end('refused');
    this.now = 'active';
    this.left = HEIST.limit;
    return '';
  }
  leave() { return this.now === 'quiet' ? '' : this.end(this.now === 'active' ? 'lost' : 'refused'); }
}

const turn = (from, to, share) => from + Math.atan2(Math.sin(to - from), Math.cos(to - from)) * Math.min(1, share);
const rand = (a, b) => a + Math.random() * (b - a);

export class Heist {
  constructor(game, makeMachine) {
    Object.assign(this, {game, makeMachine, quest: new Quest().shuffle(Math.floor(Math.random() * 2 ** 32)), crew: [], cops: [], spot: null, fire: false, excusedUntil: 0});
  }
  get standing() { return this.crew.reduce((n, m) => n + !m.dead, 0); }
  get offered() { return this.quest.now === 'offered'; }
  /** Not the single machine of a side job. */
  get active() { return this.quest.now === 'active' && !this.solo; }
  /** Who helps may shoot around the shop, and a moment longer: nobody stops firing at once. */
  excuses(crime, x, y) { return this.game.tale ? ['shots', 'assault', 'copAssault'].includes(crime) && this.game.tale.excuses(x, y) : (this.quest.now !== 'quiet' || this.game.time < this.excusedUntil) && ['shots', 'assault', 'copAssault'].includes(crime) && Math.hypot(x - this.spot.x, y - this.spot.y) < HEIST.excuse; }

  /** In the city; between two vaults also right in front of the gate, where the player comes out. */
  get near() { return this.quest.between ? !this.game.inMaze() : this.game.player.x < -40; }
  /** Not hunted, no result on the screen, and the way of driving is known. */
  free() {
    const g = this.game, p = g.player;
    return !g.explorer && !g.empty && !p.dead && g.respawn <= 0 && this.near && !(g.time - g.doneAt < 10) && !g.traffic.level && g.lesson >= 6 && !g.learn.practice && !g.talking && !g.errands.busy && ['goToMaze', 'complete'].includes(g.state);
  }
  answer(yes) {
    if (!this.offered) return;
    this.finish(this.quest.answer(yes));
    if (this.active) this.game.say('HELP THE POLICE - STOP THE MACHINES', 3, 'police');
  }
  update(dt) {
    const g = this.game, p = g.player;
    if (g.tale) { this.host(dt); return; }
    if (this.solo) { this.duel(dt); return; }
    if (g.explorer || g.empty || p.dead || g.respawn > 0 || (this.quest.between ? g.inMaze() : p.x > -14)) this.finish(this.quest.leave());
    if (!['goToMaze', 'complete'].includes(g.state)) this.quest.between = false; // the next vault has begun
    // While the question is on the screen Wick talks about it.
    const event = this.quest.update(dt, this.free() || (this.offered && !g.explorer && !g.traffic.level && this.near), this.standing);
    if (event === 'offered') this.begin(); else this.finish(event);
    this.crew = this.crew.filter(m => { if (!m.dead || g.time - m.deadAt < 1.6) return true; g.tell('sentHome', {x: m.x, y: m.y, size: m.size}); return false; });
    if (this.quest.now === 'quiet') return;
    if (this.offered && this.crew.some(m => m.health < m.maxHealth)) this.answer(true); // who shoots at them has answered
    if (this.active && !this.fire && (Math.hypot(p.x - this.spot.x, p.y - this.spot.y) < HEIST.fight || this.crew.some(m => m.health < m.maxHealth))) {
      this.fire = true;
      g.traffic.panicAround(this.spot.x, this.spot.y, 30);
      for (const m of this.crew) { m.hunting = true; m.nextShot = g.time + m.spec.reaction * m.skill.reaction * rand(0.8, 1.6); }
      g.tell('alert', {x: this.spot.x, y: this.spot.y});
    }
    for (const m of this.crew) if (!m.dead) this.think(m, dt);
  }

  /** One machine alone in the street, for a side job; done gets 'won' or 'lost'. */
  single(x, y, done) {
    const g = this.game, type = crewFor(g.vault, Math.floor(Math.random() * 2 ** 32))[1], m = this.makeMachine(x, y, 0, type);
    this.stop();
    Object.assign(m, {street: true, stand: [x, y], z: C.groundAt(x, y), hunting: true, nextShot: g.time + 1.2, yaw: Math.atan2(g.player.y - y, g.player.x - x)});
    this.quest.now = 'active';
    this.quest.left = 1e9; // the job has a clock of its own
    this.spot = {x, y, ax: 1, ay: 0};
    this.solo = done;
    this.fire = true;
    this.crew = [m];
    g.tell('sentHome', {x, y, size: 1});
    g.tell('alert', {x, y});
  }
  duel(dt) {
    const g = this.game, p = g.player;
    this.crew = this.crew.filter(m => { if (!m.dead || g.time - m.deadAt < 1.6) return true; g.tell('sentHome', {x: m.x, y: m.y, size: m.size}); return false; });
    if (!this.standing) { this.finish('won'); return; }
    if (p.dead || g.respawn > 0) return; // the job ends, and with it the fight
    for (const m of this.crew) if (!m.dead) this.think(m, dt);
  }
  /** The machines of a scene of the campaign (tale.mjs). */
  host(dt) {
    const g = this.game;
    this.crew = this.crew.filter(m => { if (!m.dead || g.time - m.deadAt < 1.6) return true; g.tell('sentHome', {x: m.x, y: m.y, size: m.size}); return false; });
    for (const m of this.crew) if (!m.dead) this.think(m, dt);
  }
  begin() {
    const g = this.game, s = this.spot = findSpot(g.player.x, g.player.y, Math.floor(Math.random() * 1e6));
    if (!s) { this.quest.leave(); return; }
    const kinds = crewFor(g.vault, Math.floor(Math.random() * 2 ** 32)), at = d => [s.x + s.ax * d, s.y + s.ay * d];
    this.fire = false;
    this.crew = kinds.map((type, k) => {
      const [x, y] = at((k - (kinds.length - 1) / 2) * 2.2), m = this.makeMachine(x, y, k, type);
      Object.assign(m, {street: true, stand: [x, y], z: C.groundAt(x, y), yaw: Math.atan2(s.ay, s.ax) + (k % 2 ? Math.PI : 0)});
      g.tell('sentHome', {x, y, size: 1}); // they come as they go: through time
      return m;
    });
    this.cops = Array.from({length: HEIST.officers}, (_, k) => {
      const [x, y] = at(k ? -14 : 14), o = g.traffic.addOfficer(x, y);
      o.heist = this;
      o.yaw = Math.atan2(-s.ay, -s.ax) + (k ? Math.PI : 0);
      return o;
    });
    g.radio('heist');
    g.tell('heist', {x: s.x, y: s.y});
  }
  /** Another mode: the robbery is over without a word. */
  stop() { if (this.quest.leave()) this.finish('stopped'); }
  finish(event) {
    if (!event) return;
    const g = this.game, p = g.player;
    this.excusedUntil = g.time + 5;
    for (const m of this.crew) if (!m.dead) g.tell('sentHome', {x: m.x, y: m.y, size: m.size});
    this.crew = this.crew.filter(m => m.dead);
    for (const o of this.cops) { o.heist = null; o.aiming = false; if (!o.down) g.traffic.settle(o); }
    this.cops = [];
    if (this.solo) { const done = this.solo; this.solo = null; this.quest.now = 'active'; this.quest.end(event); done(event); return; }
    if (event === 'won') {
      p.health = p.maxHealth;
      g.torch.refill(1);
      p.owned.forEach((has, k) => { if (has && p.ammo[k].reserve >= 0) p.ammo[k].reserve += WEAPONS[k].mag; });
      g.clothes.put(this.spot.x + this.spot.ax * 0.55, this.spot.y + this.spot.ay * 0.55, undefined, {until: g.time + 120}); // the loot: something to put on
      g.folk.earn(FOLK.robbery, true);
      g.say(`ROBBERY STOPPED: +$${FOLK.robbery}, HEALTH, TORCH AND AMMO`, 3.5, 'good');
      g.radio('heistWon');
      g.count('robberies');
      g.tell('heistWon', {stopped: this.quest.stopped});
    } else if (event === 'lost') {
      if (!p.dead && g.respawn <= 0) g.say('THE ROBBERS ESCAPED', 3, 'bad');
      g.radio('heistLost');
    }
  }

  /** A machine at the shop: stays near its place and shoots at who is nearest, the player or an officer. */
  think(m, dt) {
    const g = this.game, p = g.player;
    m.speed = 0;
    if (g.prowl.fly(m, dt)) return;
    g.indoors.stand(m, dt);
    if ((m.sightIn -= dt) <= 0) {
      m.sightIn = 0.2;
      m.prey = null;
      let least = Infinity;
      for (const o of [p, ...this.cops]) {
        const away = Math.hypot(o.x - m.x, o.y - m.y), d = away * (o === p ? HEIST.weight : 1);
        const known = o === p && this.fire && g.time < (m.provoked || 0);
        if (known) { m.prey = p; break; }
        if (o.dead || o.down > 0 || d >= least || away > m.spec.sight * m.skill.sight * g.prowl.reach(m) || (o === p && !this.fire) || !g.sighted(m.x, m.y, 1.5 * m.size + m.z, o)) continue;
        least = d;
        m.prey = o;
      }
    }
    const o = m.prey;
    g.watch(m, o, !!o, dt);
    m.aiming = !!o && m.type !== 3;
    if (!o) {
      // Shots from a roof or out of a window: it finds out from where, and answers them.
      if (this.fire && g.prowl.busy(m) && g.prowl.chase(m, dt)) { m.lost = null; return; }
      // Whoever has run into a house is looked for there. Later it goes back to the others.
      if (m.lost && !m.visit) g.prowl.seek(m, ...m.lost);
      m.lost = null;
      if (m.visit) { g.prowl.step(m, dt); return; }
      if (m.tale) { g.tale.hunt(m, dt); return; }
      if (Math.hypot(m.stand[0] - m.x, m.stand[1] - m.y) > 0.8) g.prowl.go(m, ...m.stand, C.groundAt(...m.stand), dt, 2.5, true);
      return;
    }
    m.visit = null;
    if (o === p) g.prowl.sees(m, p);
    m.lost = this.fire ? [o.x, o.y, o.z] : null;
    const d = Math.hypot(o.x - m.x, o.y - m.y), run = Math.min(7.6, m.spec.speed * m.skill.speed), home = Math.hypot(o.x - m.stand[0], o.y - m.stand[1]);
    m.pitch = Math.atan2(1.2 + o.z - 1.4 * m.size - m.z, d);
    const faces = g.face(m, o.x, o.y, dt);
    if (!this.fire) return;
    const range = Math.max(g.prowl.range(m), 2), mind = g.prowl.mind(m);
    if (g.prowl.withdraw(m, o, dt, run)) return;
    // Nobody of the campaign stops on the stairs, because the others want to come up, too, nor on the floor below, where one can shoot up the stairwell.
    const inside = m.tale && g.indoors.at(m.x, m.y), level = inside ? g.indoors.level(inside, m.z) : 0;
    const stairs = !!inside && Math.hypot(d, o.z - m.z) > 1.2 && (Math.abs(m.z - floorAt(level)) > 0.25 || (g.indoors.at(o.x, o.y) === inside && g.indoors.level(inside, o.z) !== level));
    if ((m.type === 3 && d > 1) || (m.type === 1 && d > 6) || d > range || stairs) { if (m.tale || g.prowl.storming(m) || home < 26 + 4 * mind.search) g.prowl.go(m, ...(m.type === 3 && Math.abs(o.z - m.z) < 1 ? g.swerve(m, o, d) : [o.x, o.y]), o.z, dt, run, false); }
    if (faces && g.time >= m.nextShot && g.respawn <= 0 && d <= range && (m.type === 3 || g.mayShoot(m))) g.attack(m, d, o); // as in the maze, only some shoot at a time
  }
  /** An officer at the shop. */
  guard(o, dt) {
    const g = this.game;
    let best = null, least = Infinity;
    for (const m of this.crew) { const d = Math.hypot(m.x - o.x, m.y - o.y); if (!m.dead && d < least) { least = d; best = m; } }
    o.speed = 0;
    o.aiming = !!best;
    if (!best) return;
    o.yaw = turn(o.yaw, Math.atan2(best.y - o.y, best.x - o.x), 10 * dt);
    o.pitch = Math.atan2(-0.25, least);
    if (!this.fire || g.time < o.nextShot) return;
    o.nextShot = g.time + rand(0.8, 1.4);
    const c = Math.cos(o.yaw), s = Math.sin(o.yaw), x = o.x + c * 0.6 - s * 0.12, y = o.y + s * 0.6 + c * 0.12, z = 1.42 + o.z, ex = best.x - x, ey = best.y - y, ez = 1.2 * best.size + best.z - z, l = Math.hypot(ex, ey, ez) || 1, aim = [ex / l, ey / l, ez / l];
    const d = Math.random() < HEIST.accuracy ? aim : cone(...aim, 6), glass = [], hit = g.trace(x, y, z, ...d, 25, false, o, glass), to = [x + d[0] * hit.t, y + d[1] * hit.t, z + d[2] * hit.t];
    o.shotAt = g.time;
    g.tell('shot', {weapon: 0, x, y, z});
    g.streak([x, y, z], to, {police: true});
    if (glass.length) g.shatter(glass);
    if (hit.machine) { g.tell('impact', {x: to[0], y: to[1], z: to[2], n: d.map(v => -v), machine: true}); g.hurtMachine(hit.machine, 7, false); }
    else if (hit.n) g.wallHit(hit, to, 0, 7);
  }
}
