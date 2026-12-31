// One run through the vaults without any graphics: movement, shots, machines, jobs and the torch.
// Draws nothing and knows no browser, so Tests/Web can play it. What happens is told in this.events.
// Times are seconds, lengths metres; yaw 0 looks north (+x), a quarter turn right looks east (+y).
import * as R from './rules.mjs';
import {Walls, rayBody, cone} from './walls.mjs';
import {Traffic} from './traffic.mjs';
import {Heist} from './heist.mjs';
import {Talks} from './talk.mjs';
import {Tale, levelOfAct, vaultCrewOf} from './tale.mjs';
import {Streets} from './zombies.mjs';
import {Royale} from './royale.mjs';
import {Bag, KIT} from './bag.mjs';
import {BAZOOKA, Blasts, GRENADE, isBlast} from './blast.mjs';
import {Breaches} from './breach.mjs';
import {Clothes} from './clothes.mjs';
import {rule} from './laws.mjs';
import {Folk, VEST, VEST_HEALTH, burnScale, checkedUpgrades, forVault, stepOf, upgraded} from './folk.mjs';
import {Errands} from './errands.mjs';
import {Indoors, homeOf} from './indoors.mjs';
import {FALL_LEAVES, LEAP, fallShare, leapWay} from './houses.mjs';
import {Learning, HEIST, finish, fits, modeOf} from './lessons.mjs';
import {BAG, BLADE, BREACH, COVER, FEATS, FOLK, GUNS, HEARD, KIND, MAZE_SUPPLIES, ROYALE, SCRIPTS, SHOUTS, STEPS, TALE, VOICES, WARDROBE, ZOOM} from './data.mjs';
import {weaponIcon} from './street.mjs';
import {Prowl} from './prowl.mjs';
import {Kinds, SHIELD, SNIPER} from './kinds.mjs';
import {Records} from './feats.mjs';
import {HAND, MIND, beside, burstFor, isOneOf, nextRound, normal, readOn, wanderFor} from './mind.mjs';
import {KERB, START, HOSPITAL_DOOR, STATION_DOOR, groundAt, mapNumber, onGrass} from './city.mjs';

const {WEAPONS, ROBBERS, ZOMBIES} = R;
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const rand = (a, b) => a + Math.random() * (b - a);
const turn = (from, to, share) => from + Math.atan2(Math.sin(to - from), Math.cos(to - from)) * Math.min(1, share);
const PLAYER_RADIUS = 0.34;
/** How far down the player can look: from upstairs nearly to the foot of the house. */
export const lowest = p => p.z > 1.7 && !p.car ? -1.5 : -1.2;
const PULL = 9.8; // the gravity of the Earth; the rule of a map says how much of it there is
const PIVOT = 1.55; // height of the point the camera turns around
const FLAT = COVER.flat;
const eyeUp = p => PIVOT - COVER.sinks * (p.low || 0) - (FLAT.sinks - COVER.sinks) * (p.flat || 0) + p.z; // lower when somebody crouches, and lower still when they lie down
const GUARD_SEES = 8.5; // the machines in front of the gate notice the player late, so that there is time to look and to aim
const DOORSTEP = [-1.6, 0];
const pick = list => list[Math.floor(Math.random() * list.length)];

class Machine {
  constructor(maze, number, type, cell, skill, zombie = false) {
    const spec = (zombie ? ZOMBIES.kinds : ROBBERS)[type];
    Object.assign(this, {zombie, blade: spec.gun === BLADE, reach: false, look: Math.random(), who: -1, number, type, home: cell, skill, spec, gun: WEAPONS[spec.gun]});
    this.woman = zombie && Math.floor(this.look * 997) % 2 === 1; // as drawn by figures.mjs
    this.x = maze.x(cell); this.y = maze.y(cell);
    this.yaw = rand(-Math.PI, Math.PI);
    this.size = skill.size * (type === 4 || (zombie && type === KIND.bloater) ? 1.12 : 1);
    this.radius = 0.36 * this.size; this.height = 1.85 * this.size;
    this.health = this.maxHealth = spec.health * skill.health;
    this.mag = this.gun.mag;
    this.hunting = false; this.visible = false; this.dead = false; this.aiming = false; this.crouch = false; this.low = 0;
    this.wait = rand(0.5, 3); this.sightIn = rand(0, 0.2); this.repath = 0;
    this.path = []; this.known = null; this.z = 0;
    this.nextShot = 0; this.lastSeen = -99; this.lastReport = -99;
    this.since = -1; this.sawAt = -99; this.reads = [0, 0]; this.burst = 0; this.side = 1; this.sideUntil = 0; // see watch() and attack()
    this.walked = rand(0, 2); this.speed = 0; this.pitch = 0; this.shotAt = -9; this.hitAt = -9; this.deadAt = 0;
    Kinds.equip(this);
  }
}

const BACKPACK = 'wear' + WARDROBE.flatMap(s => s.choices).find(c => c.need[0] === 4 && c.need[1] === BAG.backpack).shape;

/** So high is what a bullet hits of the player. */
const bodyOf = p => COVER.body - (COVER.body - COVER.lowBody) * (p.low || 0) - (COVER.lowBody - FLAT.body) * (p.flat || 0);

export class Game {
  constructor({level = R.NORMAL, vault = 1, seed = 1, explorer = false, zombies = false, lesson = 0, place = 'gate', rivals = 0, found = [], money = FOLK.start, lessons, upgrades = 0, bag = 0, tale = null, man = false, tally} = {}) {
    // A scene of the campaign: the level and the vault of its act, and none of the other game modes.
    if (tale) { level = levelOfAct(tale.act); vault = tale.act + 1; zombies = false; rivals = 0; lesson = 99; place = 'city'; }
    const [x, y] = place === 'city' ? START : [-14, 0];
    this.act = tale ? tale.act : -1; // of the campaign
    Object.assign(this, {level, vault, explorer, zombies: zombies && !explorer && !rivals, rivals: explorer ? 0 : rivals, royale: null, lesson, seed: seed >>> 0 || 1});
    this.time = 0;      // of the world: slow in torch light
    this.real = 0;
    this.events = [];
    this.records = new Records(tally); // the list of the caller: it is saved with everything else
    this.torch = new R.Torch();
    this.glow = 0;
    this.deeds = {};
    this.said = {};
    this.total = 0;
    this.player = {
      x, y, z: groundAt(x, y), car: null, yaw: 0, pitch: -0.08, face: 0, vx: 0, vy: 0, speed: 0, walked: 0, turned: 0, steps: 0, own: 0,
      health: R.LEVELS[level].own, maxHealth: R.LEVELS[level].own, quiet: 0, dead: false, deadAt: -9, hurtAt: -9, aiming: false, sprinting: false, combat: false, ready: false, held: false,
      weapon: 0, owned: WEAPONS.slice(0, GUNS).map((_, k) => k < 2), ammo: WEAPONS.slice(0, GUNS).map(w => ({mag: w.mag, reserve: w.reserve})), nextShot: 0, lastShot: -9, shotAt: -9, reloadEnd: 0,
      arm: 3.8, side: 0.55, zoom: 1, room: 1, crouch: false, covers: false, low: 0, lies: false, flat: 0, slide: 0, slope: 0};
    this.clothes = new Clothes(this, found);
    this.bag = new Bag(this, bag);
    this.indoors = new Indoors(this);
    this.blasts = new Blasts(this);
    this.kinds = new Kinds(this);
    this.blows = []; // arms that have gone up: {m, p, damage, at}
    this.breaches = new Breaches(this);
    this.prowl = new Prowl(this);
    this.broken = new Map(); // windows without glass
    this.open();
    // The machines of a robbery in the city stand outside the maze and have no cell.
    this.heist = new Heist(this, (px, py, k, type, skill = R.forVault(this.vault, this.level)) => new Machine({x: () => px, y: () => py}, k, type, 0, skill));
    this.streets = new Streets(this, (px, py, k, type, skill) => new Machine({x: () => px, y: () => py}, k, type, 0, skill, true));
    if (this.rivals) {
      const p = this.player;
      this.royale = new Royale(this, this.rivals, (px, py, k, type, zombie) => new Machine({x: () => px, y: () => py}, k, type, 0, R.forVault(1, this.level), zombie));
      [p.x, p.y] = this.royale.start;
      p.z = groundAt(p.x, p.y);
      p.owned[1] = false; // the better weapons have to be found
    }
    this.folk = new Folk(this);
    this.folk.money = money;
    this.traffic = new Traffic(this);
    this.learn = new Learning(this, lessons);
    if (lesson >= LESSONS.length) this.taught();
    this.errands = new Errands(this);
    this.talks = new Talks(this);
    this.man = man;
    this.tale = tale ? new Tale(this, tale) : null;
    this.upgrades = checkedUpgrades(upgrades);
    this.equip();
    if (this.tale) this.tale.start();
    this.camera(1);
  }
  /** The health of the level, and what was bought for good; in a battle royale nobody has bought anything. The same share is left as before. */
  equip() {
    const p = this.player, left = p.health / p.maxHealth;
    this.torch.burnScale = burnScale(this.upgrades) / rule().burn;
    p.maxHealth = R.LEVELS[this.level].own + (this.rivals ? 0 : VEST_HEALTH * stepOf(this.upgrades, VEST));
    p.health = left * p.maxHealth;
  }
  upgrade(which) { this.upgrades = upgraded(this.upgrades, which); this.equip(); this.tell('upgrades', {upgrades: this.upgrades}); }
  /** Yes or no to the question on the screen. */
  answer(yes) { if (this.heist.offered) this.heist.answer(yes); else this.errands.answer(yes); }
  /** The backpack is worn: there is more room in the bag. */
  get backpack() { return !!this.outfit && this.outfit.worn.some(w => w.mesh === BACKPACK); }
  /** Nobody else is in the city: no traffic, no people, no police. */
  get empty() { return this.zombies || this.rivals > 0; }
  tell(type, more) { this.events.push({type, ...more}); }
  say(text, seconds = 2.5, tone = 'gold', more = {}) { this.tell('message', {text, seconds, tone, ...more}); }
  radio(moment, interrupt, wait = 0) {
    if (this.tale && this.tale.unsaid(moment)) return;
    const turn = this.said[moment] = (this.said[moment] ?? -1) + 1;
    this.tell('radio', {lines: R.linesFor(moment, this.vault, this.explorer, turn, this.zombies), interrupt, wait});
  }
  /** Who it is, for an event with a voice. */
  voiced(m) { return {x: m.x, y: m.y, zombie: m.zombie, person: m.who >= 0, voice: R.voiceOf(m), pitch: R.pitchOf(m)}; }
  /** A machine, a zombie or one of the people of a match says something; share: how often it does. */
  cry(m, what, share = 1) { if (Math.random() < share) this.tell('call', {group: R.voiceOf(m) + what, x: m.x, y: m.y, pitch: R.pitchOf(m)}); }
  /** The nearest zombie moans or talks in its sleep before it is seen, a machine on patrol talks to itself. */
  murmur(world) {
    const p = this.player, near = fits => { let best = null, least = 24; for (const m of this.closeMachines) if (!m.dead && fits(m)) { const d = Math.hypot(m.x - p.x, m.y - p.y); if (d < least) { least = d; best = m; } } return best; };
    if ((this.moan = (this.moan ?? 3) - world) <= 0) {
      this.moan = rand(...VOICES.moan);
      const one = near(m => m.zombie);
      if (one) this.cry(one, !one.hunting && Math.random() < VOICES.say ? 'Say' : 'Moan');
    }
    if ((this.idle = (this.idle ?? 6) - world) <= 0) {
      this.idle = rand(...VOICES.idle);
      const one = near(m => !m.zombie && m.who < 0 && !m.hunting && !m.aiming);
      if (one) this.cry(one, 'Idle');
    }
    this.banter(world);
  }
  /** Two machines with nobody to fight talk to each other while the player is near enough to hear it. */
  banter(world) {
    const B = SCRIPTS.banter, p = this.player, calm = m => !m.dead && !m.zombie && !(m.who >= 0) && !m.hunting && !m.aiming, far = (a, b) => Math.hypot(a.x - b.x, a.y - b.y, (a.z || 0) - (b.z || 0)), say = (m, name, text) => this.tell('voice', {name, who: 'MACHINE', text, x: m.x, y: m.y, z: m.z || 0});
    if (this.reply) {
      const {m, k, at} = this.reply;
      if (this.real < at) return;
      this.reply = null;
      if (calm(m)) say(m, `${B.all[k][1]}TalkB${k + 1}`, B.all[k][3]);
      return;
    }
    if ((this.chatIn = (this.chatIn ?? rand(...B.wait) / 2) - world) > 0) return;
    this.chatIn = 1.5;
    if (this.royale || p.car || p.dead || this.real - (this.folk.heard ?? -9) < 6) return;
    const near = this.closeMachines.filter(m => calm(m) && far(m, p) < B.ears);
    for (const one of near) for (const other of near) if (one !== other && far(one, other) < B.reach) {
      const fits = B.all.map((b, k) => k).filter(k => k !== this.lastChat && B.all[k][0] === R.voiceOf(one) && B.all[k][1] === R.voiceOf(other));
      if (!fits.length) continue;
      const k = this.lastChat = pick(fits);
      say(one, `${B.all[k][0]}TalkA${k + 1}`, B.all[k][2]);
      this.reply = {m: other, k, at: this.real + 1.2 + B.all[k][2].length * 0.055 + B.answer};
      this.chatIn = rand(...B.wait);
      return;
    }
  }
  /** What the player walks on, by the name of its step (TTStepLogic.h). */
  get ground() { return this.under(this.player); }
  under(o) {
    const home = this.indoors.at(o.x, o.y), z = o.z || 0;
    if (this.breaches.rubble(o.x, o.y, z)) return 'S_Rubble';
    if (this.inMaze(o)) return STEPS.maze[this.breaches.tier];
    return home && this.indoors.level(home, z) < home.plan.floors ? STEPS.house[home.kind] : (!home && onGrass(o.x, o.y) ? STEPS.lawn : STEPS.street)[mapNumber()];
  }
  /** Others near the player are heard walking: machines on feet of metal, zombies drag theirs, people sound like the ground. */
  treads(dt) {
    const p = this.player;
    this.treadIn = (this.treadIn || 0) - dt;
    if (p.car || p.dead) return;
    const hear = (o, kind) => {
      const up = Math.abs((o.z || 0) - (p.z || 0)), t = STEPS.tread[kind], moved = Math.hypot(o.x - (o.stepX ?? o.x), o.y - (o.stepY ?? o.y));
      o.stepX = o.x; o.stepY = o.y;
      if (o.dead || o.down > 0 || o.leap || o.falls || moved > 1 || up > STEPS.earsUp || Math.hypot(o.x - p.x, o.y - p.y) > STEPS.ears) { o.trod = 0; return; }
      if ((o.trod = (o.trod || 0) + moved) <= t.stride) return;
      o.trod = 0;
      if (this.treadIn > 0) return;
      this.treadIn = STEPS.gap;
      this.tell('tread', {x: o.x, y: o.y, step: t.step || this.under(o), loud: t.loud * (up > 1.7 ? STEPS.throughFloor : 1)});
    };
    for (const m of this.closeMachines) hear(m, m.zombie ? 'zombie' : m.who >= 0 ? 'person' : 'machine');
    for (const o of this.traffic.people) hear(o, 'person');
  }
  /** The vault guard sees the player, or is switched off: speaks once per vault. */
  guard(down) {
    if (down ? this.guardFell : this.guardSpoke) return;
    this.guardSpoke = true;
    if (down) this.guardFell = true;
    this.radio(down ? 'guardDown' : 'guard');
  }

  // ---- vaults ----------------------------------------------------------------------------------

  /** Builds the maze of this vault. */
  open() {
    this.wasHurt = false;
    this.maze = R.mazeFor(this.seed, this.level);
    this.walls = new Walls(this.maze);
    this.walls.shown = (n, level) => this.indoors.shown(n, level);
    this.breaches.open();
    this.blasts.clear();
    this.kinds.clear();
    this.seen = new Uint8Array(this.maze.open.length);
    this.sentHome = new Set();
    this.worn = new Map(); // what the others have left of their health, 0 to 1
    this.rewinds = 0;
    const p = this.player;
    if (p && !p.dead && this.respawn <= 0 && this.maze.inside(p.x, p.y, 1.5)) { // a larger maze may reach to where the player stands
      if (p.car) this.traffic.leave();
      Object.assign(p, {x: -2.5, y: 0, z: groundAt(-2.5, 0), vx: 0, vy: 0});
    }
    this.guardSpoke = this.guardFell = false;
    this.populate();
    if (this.upgrades !== undefined) this.equip(); // perhaps another level
    this.tell('maze');
  }
  /** Puts everything to its place, also after a rewind. */
  populate() {
    const m = this.maze, job = this.job = R.jobFor(this.vault), skill = this.zombies ? R.zombieSkill(this.vault, this.level) : R.forVault(this.vault, this.level);
    this.tokensTotal = job.keys + job.pieces;
    this.tokensTaken = 0;
    this.boxTaken = false;
    this.gateEnd = 0;
    this.gateTotal = 1;
    const tokens = R.placeTokens(m, this.tokensTotal);
    this.indoors.refresh();
    this.things = tokens.map(c => ({kind: job.keys ? 'key' : 'piece', x: m.x(c), y: m.y(c)}));
    const crew = this.explorer || this.rivals ? [] : this.zombies ? R.hordeFor(this.vault, this.level) : this.act < 0 ? R.crewFor(this.vault, this.level) : vaultCrewOf(this.act, R.crewFor(this.vault, this.level)), spots = R.placeRobbers(m, crew.length, this.seed);
    this.crewSize = spots.length;
    this.machines = [];
    spots.forEach((c, k) => {
      if (this.sentHome.has(k)) return;
      const one = new Machine(m, k, crew[k], c, skill, this.zombies);
      one.health *= this.worn.get(k) ?? 1; // a vault guard must not be whole again after every try
      this.machines.push(one);
    });
    this.alive = this.machines.length;
    this.postGuards();
    this.par = R.parSeconds(R.tourSteps(m, job.pieces ? [...tokens, m.box] : tokens, m.box), this.zombies ? R.forVault(this.vault, this.level).robbers : this.crewSize, this.level, this.tokensTotal);
    if (!this.explorer) R.placeSupplies(m, R.suppliesFor(this.level)).forEach((c, k) => {
      if (tokens.includes(c)) return;
      this.things.push({...MAZE_SUPPLIES[k % MAZE_SUPPLIES.length], x: m.x(c), y: m.y(c)});
    });
    this.state = 'goToMaze';
    if (this.rivals) { // the vault stays shut
      this.state = 'royale';
      this.boxTaken = true;
      this.things = [];
    }
    if (!this.rivals) this.clothes.inMaze();
    this.runStart = 0;
    this.shooters = new Map();
    this.respawn = 0;
  }
  /** Who comes from far sees the first machines in front of the gate. Not after a rewind: there the player stands at the gate. */
  postGuards() {
    if (this.rewinds || this.player.x > DOORSTEP[0] - GUARD_SEES - 1) return;
    const way = this.maze.distances(this.maze.entrance), spare = m => m.number > 2 ? 0 : 1e6; // 1 and 2 keep to the way to the box
    const line = this.machines.filter(m => m.type !== 4).sort((a, b) => spare(a) + way[a.home] - spare(b) - way[b.home]).slice(0, this.machines.length > 4 ? 2 : 1);
    line.forEach((m, k) => { m.post = [DOORSTEP[0], k ? 2.7 : -2.7]; [m.x, m.y] = m.post; m.yaw = Math.PI; });
  }
  /** Those of the maze and those of a robbery in the city. */
  /** Those that can touch the player. In a battle royale the rest is moved by the rules only. */
  get closeMachines() { return this.royale ? this.royale.near : this.everyMachine; }
  get everyMachine() { const more = this.royale ? this.royale.bodies : this.zombies ? this.streets.walkers : this.heist.crew; return more.length ? [...this.machines, ...more] : this.machines; }
  /** From the menu: the other game mode, or explorer mode. The vault starts again. */
  setMode(explorer, zombies) {
    if (this.player.car) this.traffic.leave();
    this.errands.stop();
    this.heist.stop();
    this.explorer = explorer;
    this.zombies = zombies && !explorer;
    this.streets.walkers = [];
    this.traffic = new Traffic(this);
    if (this.learn.on && !fits(this.learn.part, modeOf(this))) this.learn.begin(-1);
    if (this.lesson >= LESSONS.length && !this.learn.on) this.taught();
    // Between two vaults there is nothing to start again: the old crew goes home.
    if (this.state === 'complete') { this.machines = []; this.alive = this.crewSize = 0; }
    this.restart();
  }
  get sent() { return this.crewSize - this.alive; }
  get runSeconds() {
    if (this.state === 'complete') return this.doneAt - this.runStart;
    return this.state === 'goToMaze' ? 0 : this.time - this.runStart;
  }
  get gateLeft() { return this.gateEnd > 0 ? Math.max(0, this.gateEnd - this.time) : -1; }
  get tokensLeft() { return this.tokensTotal - this.tokensTaken; }
  nearMaze() { return this.player.x > -32 && Math.abs(this.player.y) < 60; }
  inMaze(o = this.player, margin = 0) { return this.maze.inside(o.x, o.y, margin); }

  /** What has to be found, nearest first. */
  goals(from = this.player) {
    const out = this.things.filter(t => t.kind === 'key' || t.kind === 'piece').map(t => ({x: t.x, y: t.y, kind: t.kind}));
    if (!this.boxTaken && (!out.length || this.job.pieces)) out.push({x: this.maze.x(this.maze.box), y: this.maze.y(this.maze.box), kind: this.job.pieces ? 'piece' : 'box'});
    const far = g => (g.x - from.x) ** 2 + (g.y - from.y) ** 2;
    return out.sort((a, b) => far(a) - far(b));
  }
  objective() {
    const told = this.tale ? this.tale.objective() : '';
    if (told) return told;
    if (this.royale) {
      const r = this.royale.ring, far = Math.round(this.royale.way().far), left = Math.ceil(r.left);
      if (this.state === 'complete') return this.royale.match.place === 1 ? 'The last one standing' : 'The match goes on without you';
      if (this.royale.outside()) return `GET INTO THE RING - ${far} m`;
      return r.stage > 4 ? 'The ring stands still - finish it' : r.closes ? far ? `The ring is closing - run ${far} m` : `The ring is closing - you are safe (${left} s)` : `The ring closes in ${left} s${far ? ` - ${far} m to go` : ''}`;
    }
    switch (this.state) {
      case 'goToMaze': return this.player.x < -40 ? 'Go to the VAULT MAZE north of the city' : 'Walk through the gate into the VAULT MAZE';
      case 'searching':
        if (this.job.keys) return this.tokensLeft ? `Find the key cards (${this.tokensTaken} of ${this.tokensTotal})` : 'The case is open - find the Bitcoin box';
        if (this.job.pieces) return `Find the pieces of the coin (${this.tokensTaken + this.boxTaken} of ${this.tokensTotal + 1})`;
        return 'Find the Bitcoin box';
      case 'escaping': return this.gateLeft >= 0 ? `The gate closes in ${Math.ceil(this.gateLeft)} s - get out!` : 'Carry the coin out through the gate';
      default: return 'Coin secured - the next vault is about to open';
    }
  }

  // ---- one step --------------------------------------------------------------------------------

  /**
   * input: forward, right (-1 to 1), yaw, pitch, weapon (0 to 5 or -1) and the switches sprint, torch, aim, fire, reload, assist, brake, use.
   * In a car forward is the gas, right the wheel and brake the handbrake; on foot brake jumps. use gets in and out.
   * fire is true while held; the caller keeps a press that was shorter than a frame for one step.
   */
  update(seconds, input) {
    while (seconds > 1e-6) {
      const dt = Math.min(seconds, 1 / 30);
      this.step(dt, input);
      seconds -= dt;
    }
  }
  step(dt, input) {
    const p = this.player, playing = !p.dead && this.respawn <= 0 && !(this.tale && this.tale.ending);
    this.real += dt;
    this.torch.refillScale = R.LEVELS[this.level].refill * rule().refill;
    const dark = !!this.tale && this.tale.dark, burns = (!this.royale || ROYALE.torch) && !dark;
    if (!burns && input.torch && !this.asked && playing) this.say(dark ? 'YOU DO NOT HAVE YOUR TORCH YET' : 'NO TIME TORCH IN BATTLE ROYALE', 1.5);
    this.asked = !!input.torch;
    if (this.torch.update(dt, !!input.torch && playing && burns)) this.tell(this.torch.lit ? 'torchOn' : 'torchOff');
    const low = this.torch.lit && this.torch.fuel < R.LOW_FUEL;
    if (low && !this.torchLow) this.tell('torchLow');
    this.torchLow = low;
    this.treads(dt);
    this.glow = this.torch.lit ? Math.min(1, this.glow + 5 * dt) : Math.max(0, this.glow - 5 * dt);
    const world = dt * (1 + (R.WORLD_LIT - 1) * this.glow), own = dt * (1 + (R.PLAYER_LIT - 1) * this.glow);
    this.time += world;
    const x = p.x, y = p.y;
    if (playing && input.use && !p.using) { if (p.car) this.traffic.leave(); else { const c = this.traffic.nearest(); if (!this.folk.use(c) && c) this.traffic.take(c); } }
    p.using = !!input.use;
    if (playing && p.car) { p.crouch = p.lies = false; p.low = p.flat = 0; this.drive(own, input); } else if (playing) this.movePlayer(own, input); else p.speed = 0;
    this.traffic.update(world);
    this.heist.update(world);
    for (const m of this.closeMachines) if (m.crouch || m.low) { m.low = clamp(m.low + (m.crouch && !m.dead ? world : -world) / COVER.seconds, 0, 1); m.height = (1.85 - (COVER.body - COVER.lowBody) * m.low) * m.size; }
    this.errands.update(world, own);
    this.talks.update();
    if (this.tale) this.tale.update(world, own);
    this.streets.update(world);
    if (this.royale) this.royale.update(world);
    if (playing) this.murmur(world);
    if (p.car) Object.assign(p, {x: p.car.x, y: p.car.y, z: p.car.z, face: p.car.yaw, speed: p.car.fast});
    this.camera(own);
    if (playing && !p.car) this.weapons(input);
    this.blasts.update(world);
    for (const m of this.machines) if (!m.dead) this.think(m, world);
    this.kinds.update(world);
    if (this.blows.length) this.land();
    if (this.machines.length > this.alive) this.machines = this.machines.filter(m => {
      if (!m.dead || this.time - m.deadAt < 1.6) return true;
      this.tell('sentHome', {x: m.x, y: m.y, size: m.size});
      return false;
    });
    for (const t of this.things) if (t.until && this.time > t.until) t.gone = true;
    if (playing && !p.car) this.collect();
    this.indoors.update(dt);
    this.breaches.update(dt);
    this.folk.update(dt);
    this.clothes.step(dt, playing && !p.car);
    if (this.things.some(t => t.gone)) this.things = this.things.filter(t => !t.gone);
    if (playing) this.mission();
    this.teach(dt, Math.hypot(p.x - x, p.y - y));
    if (this.respawn > 0 && (this.respawn -= dt) <= 0) this.comeBack();
  }

  look(dt, input) {
    const p = this.player, most = p.maxHealth * R.LEVELS[this.level].regen;
    p.own += p.ownStep = dt;
    p.turned += Math.abs(Math.atan2(Math.sin(input.yaw - p.yaw), Math.cos(input.yaw - p.yaw))) + Math.abs(input.pitch - p.pitch);
    p.yaw = input.yaw;
    p.pitch = clamp(input.pitch, lowest(p), 1.1);
    p.quiet -= dt;
    if (p.quiet <= 0 && p.health < most) p.health = Math.min(most, p.health + 5 * dt);
  }
  drive(dt, input) {
    const p = this.player, c = p.car;
    this.look(dt, input);
    p.held = !!input.fire;
    c.throttle = clamp(input.forward || 0, -1, 1);
    c.wheel = clamp(input.right || 0, -1, 1);
    c.brake = !!input.brake;
    c.siren = c.police && this.traffic.level > 0;
    if (this.real - (p.skidAt ?? -9) > 0.5 && c.slip > 4.2) { p.skidAt = this.real; this.tell('skid'); }
  }
  /** What a jump through the window ahead would do: '' without one, 'in', 'free', 'hurts' or 'deadly'. */
  leapAhead(yaw) {
    const p = this.player, leap = p.dead || p.car || p.leap || p.falls || p.rise ? null : this.indoors.leapAt(p.x, p.y, p.z, Math.cos(yaw), Math.sin(yaw));
    if (!leap || !leap.out) return leap ? 'in' : '';
    const share = fallShare(leap.sill + KERB * 100); // over the sill, and down to the street
    return share * p.maxHealth >= p.health && !this.explorer ? 'deadly' : share > 0 ? 'hurts' : 'free';
  }
  /** What the screen says to somebody who stands at a window and looks out: the first times that one can jump, and always when the fall would be too much. */
  leapHint(yaw) {
    const what = this.leapAhead(yaw);
    return what === 'deadly' ? 'Too high to jump out' : (this.leaps || 0) >= 3 ? '' : {hurts: 'Jump out: the fall will hurt', free: 'Jump out of the window'}[what] || '';
  }
  /** The next part of a jump through a window, for the player and for everybody else. True when it is over: then they fall. */
  leap(o, dt) {
    const l = o.leap, x = o.x, y = o.y;
    l.t = Math.min(1, l.t + dt / LEAP.seconds);
    const [a, b, up] = leapWay(l, l.t);
    o.x = a / 100; o.y = b / 100; o.z = KERB + up / 100;
    o.speed = Math.hypot(o.x - x, o.y - y) / dt;
    o.top = Math.max(o.top ?? o.z, o.z);
    if (!l.broke && l.t >= LEAP.break) { l.broke = true; this.shatter([{n: l.n, side: l.side, sign: l.sign, level: l.level, pane: l.pane, x: o.x, y: o.y, z: o.z + 1}]); }
    if (l.t < 1) return false;
    o.leap = null;
    const way = l.out ? l.sign : -l.sign, v = LEAP.speed / 100;
    o.vx = l.side ? 0 : way * v; o.vy = l.side ? way * v : 0;
    o.falls = true;
    o.rise = -0.01;
    return true;
  }
  /** Somebody in the air without a floor below them: down, along the walls. Returns how deep the fall was in cm when they land, else 0. */
  fall(o, dt, radius) {
    o.z += o.rise * dt;
    o.rise -= PULL * rule().gravity * dt;
    o.top = Math.max(o.top ?? o.z, o.z);
    const floor = this.indoors.floor(o.x, o.y, o.z);
    if (o.z > floor || o.rise > 0) return 0;
    o.z = floor;
    o.rise = 0;
    o.falls = false;
    this.walls.move(o, 0, 0, radius); // not into something that stands there
    const deep = (o.top - floor) * 100;
    o.top = undefined;
    return Math.max(1, deep);
  }
  movePlayer(dt, input) {
    const p = this.player;
    this.look(dt, input);
    if (p.leap) {
      p.aiming = p.sprinting = false;
      p.combat = p.ready = !this.explorer && !p.sprinting;
      p.face = turn(p.face, p.leap.side ? (p.leap.out ? p.leap.sign : -p.leap.sign) * Math.PI / 2 : p.leap.sign > 0 === p.leap.out ? 0 : Math.PI, 14 * dt);
      this.leap(p, dt);
      p.foot = p.z;
      p.jumped = !!input.brake;
      return;
    }
    p.aiming = !!input.aim && !this.explorer;
    this.crouches(dt, input);
    p.combat = !this.explorer && (p.aiming || !!input.fire || p.own - p.lastShot < 0.8);
    let f = input.forward || 0, r = input.right || 0;
    const l = Math.hypot(f, r);
    if (l > 1) { f /= l; r /= l; }
    p.sprinting = !!input.sprint && l > 0.3 && !p.combat;
    if (p.sprinting) p.crouch = p.lies = false;
    // After a long run: out of breath.
    if (p.sprinting) p.ranFor = (p.ranFor || 0) + dt; else { if (p.ranFor > 7) this.tell('call', {group: 'Breath', own: true}); p.ranFor = 0; }
    // Where machines are, the weapon is up and can be seen; it costs no speed.
    p.ready = !this.explorer && !p.sprinting && (p.combat || this.inMaze() || this.closeMachines.some(m => !m.dead && (m.hunting || m.post || m.street) && Math.hypot(m.x - p.x, m.y - p.y) < 26));
    const speed = rule().pace * (p.combat ? 2.34 : (p.sprinting ? 6.8 : 3.6) * (this.real < p.quickUntil ? FOLK.quick : 1)) * (1 - (1 - COVER.speed) * p.low - (COVER.speed - FLAT.speed) * p.flat), c = Math.cos(p.yaw), s = Math.sin(p.yaw), k = Math.min(1, 12 * dt);
    p.vx += ((f * c - r * s) * speed - p.vx) * k;
    p.vy += ((f * s + r * c) * speed - p.vy) * k;
    const x = p.x, y = p.y;
    if (p.falls || !(Math.abs(p.foot - p.z) < 1.5)) p.foot = p.z; // in the air, or somewhere else at once
    this.walls.move(p, p.vx * dt, p.vy * dt, PLAYER_RADIUS);
    for (const m of this.closeMachines) {
      if (m.dead || Math.abs((m.z || 0) - p.z) > 1.7) continue;
      const dx = p.x - m.x, dy = p.y - m.y, d = Math.hypot(dx, dy), need = PLAYER_RADIUS + m.radius;
      if (d < need && d > 1e-4) this.walls.move(p, dx / d * (need - d), dy / d * (need - d), PLAYER_RADIUS);
    }
    const moved = Math.hypot(p.x - x, p.y - y);
    p.speed = moved / dt;
    p.walked += moved;
    const flat = p.flat > 0.5, steps = Math.floor(p.walked / (flat ? FLAT.pull : p.sprinting ? 1.25 : 0.8));
    if (steps !== p.steps && l > 0.1) this.tell(flat ? 'crawl' : 'step', {loud: flat ? 0.16 : p.sprinting ? 1 : 0.55, ground: this.ground});
    p.steps = steps;
    // Who lies always looks where the head looks, and turns slowly.
    if (flat) p.face = turn(p.face, p.yaw, 5 * dt); else if (p.ready) p.face = turn(p.face, p.yaw, 18 * dt); else if (moved > 0.2 * dt) p.face = turn(p.face, Math.atan2(p.vy, p.vx), 11 * dt);
    const floor = p.foot = this.indoors.floor(p.x, p.y, p.foot);
    if (flat) this.settles(dt);
    if (input.brake && !p.jumped && (p.crouch || p.low > 0.5)) p.crouch = p.lies = false; // up first
    else if (input.brake && !p.jumped && !p.rise) {
      // Right at a window the jump leads through it: where they are going, or where they look.
      const way = l > 0.1 ? [f * c - r * s, f * s + r * c] : [c, s], leap = this.indoors.leapAt(p.x, p.y, p.z, ...way);
      this.tell('jump');
      if (leap) { p.leap = leap; p.top = p.z; p.jumped = true; this.leaps = (this.leaps || 0) + 1; this.learn.note('leaps'); this.count('leaps'); return; }
      p.rise = 4.8; // 1.2 m: over the railing of the stairs
    }
    p.jumped = !!input.brake;
    if (!p.falls && p.z - floor > 0.6 && (!p.rise || p.z - floor > 1.3 / rule().gravity)) { p.falls = true; p.rise = p.rise || -0.01; } // over an edge
    if (p.rise > 0 && p.z - floor > 1.25) { const h = this.indoors.at(p.x, p.y); if (h && this.indoors.level(h, floor + 0.1) < h.plan.floors) p.rise = -0.01; } // who weighs little jumps up to the ceiling
    if (p.falls) {
      const deep = this.fall(p, dt, PLAYER_RADIUS);
      if (!deep && !p.rushes && p.rise < -STEPS.rush) { p.rushes = true; this.tell('rush'); }
      p.foot = p.z;
      if (deep) this.landed(deep);
    } else if (p.rise) {
      p.z += p.rise * dt;
      p.rise = (p.rise - PULL * rule().gravity * dt) || -0.01;
      const most = this.walls.room(p.x, p.y, p.foot, PLAYER_RADIUS); // the head does not go into the wood over a door
      if (p.z > most) { p.z = most; p.rise = Math.min(p.rise, -0.01); }
      if (p.z <= floor && p.rise < 0) { p.z = floor; p.rise = 0; this.tell('land'); this.tell('step', {loud: 0.8, ground: this.ground}); }
    } else this.indoors.stand(p, dt, 14);
    const here = this.maze.at(p.x, p.y);
    if (here >= 0) this.seen[here] = 1;
  }

  /** The player comes down from somewhere: a fall from the first floor above the ground costs health, one from six floors costs all of it. */
  landed(deep) {
    const p = this.player, share = fallShare(deep);
    p.rushes = false;
    this.tell('land', {hard: Math.min(1, deep / 700), hurts: share > 0});
    this.tell('step', {loud: 1, ground: this.ground});
    if (!share) return;
    const most = this.explorer ? Math.max(0, p.health - FALL_LEAVES * p.maxHealth) : Infinity, damage = Math.min(most, share * p.maxHealth);
    this.fell = {at: this.real, deep, share};
    if (!(damage > 0)) return;
    const tough = p.toughUntil;
    p.toughUntil = -9; // a vest does not help against the ground
    this.hurtPlayer(damage, {x: p.x + Math.cos(p.yaw), y: p.y + Math.sin(p.yaw), fall: true});
    p.toughUntil = tough;
    this.loud(p.x, p.y, 8);
  }
  camera(dt) {
    const p = this.player, k = Math.min(1, 10 * dt), pivot = p.car ? p.car.kind.eye + p.z : eyeUp(p);
    p.arm += ((p.car ? p.car.kind.camera : p.aiming ? 1.9 : 3.8) - p.arm) * k;
    p.side += ((p.car ? 0 : p.aiming ? 0.65 : 0.55) - p.side) * k;
    const c = Math.cos(p.yaw), s = Math.sin(p.yaw), cp = Math.cos(p.pitch), sp = Math.sin(p.pitch);
    const forward = [c * cp, s * cp, sp], right = [-s, c, 0], up = [-c * sp, -s * sp, cp];
    const off = [0, 1, 2].map(i => -forward[i] * p.arm + right[i] * p.side + up[i] * 0.2), l = Math.hypot(...off);
    const free = this.walls.ray(p.x, p.y, pivot, off[0] / l, off[1] / l, off[2] / l, l + 0.3, false).t, want = Math.min(clamp((free - 0.3) / l, 0.1, 1), p.room);
    // In a doorway it comes to the side of the wall where the player is. Otherwise it comes closer at once and goes away slowly.
    p.room += ((p.car ? 1 : this.indoors.eyeShare(p.x, p.y, p.x + off[0], p.y + off[1], p.z)) - p.room) * k;
    p.zoom = want < p.zoom ? want : Math.min(want, p.zoom + 2.5 * dt);
    this.cam = {x: p.x + off[0] * p.zoom, y: p.y + off[1] * p.zoom, z: Math.max(0.25 + p.z, pivot + off[2] * p.zoom), forward, right, up, distance: l * p.zoom};
    // Who takes aim right at a window upstairs or at the edge of a roof leans out and sees what is below.
    const eye = p.aiming && !p.falls && !p.flat && p.z > 1.7 ? this.indoors.leanAt(p.x, p.y, p.z, c, s) : null;
    if (eye) p.leansTo = eye;
    p.lean = clamp((p.lean || 0) + (eye ? 6 : -6) * dt, 0, 1);
    if (p.lean > 0 && p.leansTo) {
      const q = p.lean * p.lean * (3 - 2 * p.lean), to = p.leansTo;
      this.cam.x += (to[0] - this.cam.x) * q; this.cam.y += (to[1] - this.cam.y) * q; this.cam.z += (to[2] - this.cam.z) * q;
      this.cam.distance *= 1 - q;
    }
    // Through the telescope: from the eye, and everything is so much closer.
    const looks = p.aiming && ZOOM[p.weapon] > 1 && !p.reloadEnd && !p.falls && !p.car && !p.dead, was = this.scoped;
    p.scope = clamp((p.scope || 0) + (looks ? 7 : -7) * dt, 0, 1);
    this.cam.zoom = 1;
    if (p.scope > 0) {
      const q = p.scope * p.scope * (3 - 2 * p.scope), to = p.lean > 0.6 && p.leansTo ? p.leansTo : [p.x, p.y, eyeUp(p)];
      this.cam.x += (to[0] - this.cam.x) * q; this.cam.y += (to[1] - this.cam.y) * q; this.cam.z += (to[2] - this.cam.z) * q;
      this.cam.distance *= 1 - q;
      this.cam.zoom = 1 + (ZOOM[p.weapon] - 1) * q;
    }
    if (this.scoped && !was) this.tell('scope');
  }
  get scoped() { return this.player.scope > 0.6; }
  /** Metres to what the telescope looks at, 0 = the sky. */
  scopeFar() {
    const c = this.cam, w = WEAPONS[this.player.weapon], t = this.trace(c.x, c.y, c.z, ...c.forward, w.range).t;
    return t < w.range - 1 ? Math.round(t) : 0;
  }

  // ---- the player's weapons --------------------------------------------------------------------

  weapons(input) {
    const p = this.player;
    if (this.explorer) return;
    if (input.weapon >= 0 && input.weapon < GUNS && input.weapon !== p.weapon) {
      if (p.owned[input.weapon]) this.select(input.weapon);
      else if (this.real - (p.warned ?? -9) > 2) { p.warned = this.real; this.say('NOT FOUND YET', 1, 'pale'); }
    }
    const w = WEAPONS[p.weapon], a = p.ammo[p.weapon], pressed = input.fire && !p.held;
    p.held = !!input.fire;
    if (p.reloadEnd && p.own >= p.reloadEnd) {
      const take = a.reserve < 0 ? w.mag - a.mag : Math.min(w.mag - a.mag, a.reserve);
      a.mag += take;
      if (a.reserve > 0) a.reserve -= take;
      p.reloadEnd = 0;
    }
    if (p.reloadEnd) return;
    if (input.reload) { this.reload(); return; }
    // With assist (touch screens) a held button also fires weapons that need one press per shot.
    if (!input.fire || p.own < p.nextShot || !(w.automatic || pressed || (input.assist && p.own > p.nextShot + 0.1))) return;
    if (a.mag > 0) {
      --a.mag;
      this.fire(w);
      if (!a.mag) this.reload();
    } else if (!this.reload() && pressed) {
      this.tell('empty');
      const other = [3, 1, 2, 5, 6, 4, 0].find(k => p.owned[k] && (p.ammo[k].mag > 0 || p.ammo[k].reserve !== 0));
      if (other !== undefined) this.select(other);
    }
  }
  reload() {
    const p = this.player, w = WEAPONS[p.weapon], a = p.ammo[p.weapon];
    if (a.mag >= w.mag || a.reserve === 0) return false;
    p.reloadEnd = p.own + w.reload;
    this.learn.note('reloads');
    this.tell('reload', {weapon: p.weapon});
    if (!isBlast(p.weapon) && Math.random() < SHOUTS.reload) this.tell('call', {group: 'Reload', own: true});
    return true;
  }
  select(k) {
    const p = this.player;
    if (p.weapon !== k) this.learn.note('changes');
    p.weapon = k;
    p.reloadEnd = 0;
    p.nextShot = Math.max(p.nextShot, p.own + 0.25); // a change does not shorten the pause after a shot
    if (!p.ammo[k].mag) this.reload();
    this.tell('select');
  }
  fire(w) {
    const p = this.player, cam = this.cam, f = cam.forward;
    // The rest of the frame counts, so that a slow device does not fire more slowly.
    p.nextShot = Math.max(p.nextShot, p.own - (p.ownStep || 0)) + w.interval;
    p.lastShot = p.own;
    this.learn.note('fired');
    p.shotAt = this.real;
    p.face = p.yaw;
    const [mx, my, mz] = this.muzzle();
    this.tell('shot', {weapon: p.weapon, x: mx, y: my, z: mz, own: true, left: p.ammo[p.weapon].mag, hard: !STEPS.soft.includes(this.ground)});
    if (p.weapon === GRENADE && Math.random() < SHOUTS.thrown) this.tell('call', {group: 'Throw', own: true});
    // The ray starts beside the player, so that nothing behind is hit.
    const skip = Math.max(0, (p.x - cam.x) * f[0] + (p.y - cam.y) * f[1] + (eyeUp(p) - cam.z) * f[2]);
    const sx = cam.x + f[0] * skip, sy = cam.y + f[1] * skip, sz = cam.z + f[2] * skip;
    const spread = this.scoped ? 0 : w.spread * (p.aiming ? 0.5 : 1) * (p.flat > 0.5 ? FLAT.steady : p.crouch ? COVER.steady : 1), hurt = new Map(), panes = [];
    if (isBlast(p.weapon)) { // it flies on its own (blast.mjs)
      const d = cone(...f, spread), hit = this.trace(sx, sy, sz, ...d, w.range), to = [sx + d[0] * hit.t - mx, sy + d[1] * hit.t - my, sz + d[2] * hit.t - mz], l = Math.hypot(...to);
      // From the shoulder when a wall is closer than the hand.
      const close = !this.walls.sees(sx, sy, sz, mx, my, mz), from = close ? [p.x, p.y, eyeUp(p) - 0.1] : [mx, my, mz];
      if (this.tale) ++this.tale.run.shots;
      this.blasts.fire(p.weapon, from, p.weapon === BAZOOKA && !close && l > 1.5 ? to.map(v => v / l) : f);
      this.loud(p.x, p.y, HEARD[p.weapon]);
      return;
    }
    for (let k = 0; k < w.pellets; ++k) {
      const seen = [];
      let d = cone(...f, spread), hit = this.trace(sx, sy, sz, ...d, w.range, false, null, seen);
      const free = {d, hit};
      // The bullet leaves the gun: what stands between the gun and the aim is hit first.
      const ex = sx + d[0] * hit.t - mx, ey = sy + d[1] * hit.t - my, ez = sz + d[2] * hit.t - mz, l = Math.hypot(ex, ey, ez);
      let ox = mx, oy = my, oz = mz;
      const glass = [];
      if (l > 0.1) { d = [ex / l, ey / l, ez / l]; hit = this.trace(mx, my, mz, ...d, l + 0.1, false, null, glass); } else { ox = sx; oy = sy; oz = sz; }
      // Out of a window it goes where the eye looks: the sill below hides much from the lower weapon.
      if (seen.length && !glass.length && hit.n && hit.t < l - 0.3) {
        const q = seen[0].t;
        ({d, hit} = free);
        hit = {...hit, t: hit.t - q};
        ox = sx + d[0] * q; oy = sy + d[1] * q; oz = sz + d[2] * q;
        glass.push(...seen);
      }
      panes.push(...glass);
      let from = [mx, my, mz], start = [ox, oy, oz], damage = w.damage;
      for (let walls = 0; walls < 2; ++walls) {
        const to = start.map((v, i) => v + d[i] * hit.t), at = {x: to[0], y: to[1], z: to[2]};
        this.tell('tracer', {from, to, own: true});
        if (hit.machine) {
          hurt.set(hit.machine, (hurt.get(hit.machine) || 0) + damage);
          this.tell('impact', {...at, n: [-d[0], -d[1], -d[2]], machine: true, coat: hit.machine.zombie || hit.machine.who >= 0});
        } else if (hit.person) hurt.set(hit.person, (hurt.get(hit.person) || 0) + damage);
        else if (hit.car) { this.traffic.shotAtCar(hit.car, damage); this.tell('impact', {...at, n: [-d[0], -d[1], 0.3], machine: true}); }
        else if (hit.n) {
          this.tell('impact', {...at, n: hit.n, material: this.breaches.material(hit.b), wood: this.indoors.wood(...to)});
          const wall = this.breaches.shot(hit.b, to, hit.n, p.weapon, damage), out = wall && !walls && BREACH.pierce[p.weapon] ? this.breaches.behind(hit.b, to, d) : null;
          if (wall && wall.fell) this.count('walls');
          if (wall && wall.hurt.size && !this.breaches.said && [...wall.hurt.values()].some(v => v < 0.67)) { this.breaches.said = true; this.say('WALLS BREAK - GO ON AND MAKE A WAY', 2.5, 'pale'); }
          if (out) { // the bullet goes on behind one wall, weaker
            if (!wall.fell) this.tell('impact', {x: out[0], y: out[1], z: out[2], n: d, material: wall.material});
            const more = [];
            damage *= BREACH.pierce[p.weapon] * wall.soft;
            hit = this.trace(...out, ...d, w.range, false, null, more);
            panes.push(...more);
            from = start = out;
            continue;
          }
        }
        break;
      }
    }
    this.count('shots');
    if (this.tale) ++this.tale.run.shots;
    if ([...hurt.keys()].some(m => m instanceof Machine)) this.count('hits');
    for (const [m, damage] of hurt) if (m instanceof Machine) this.hurtMachine(m, damage); else this.traffic.hurt(m, damage, p.x, p.y, true, false);
    if (panes.length) this.shatter(panes);
    for (const q of panes) this.breaches.through(q, p.weapon, w.damage);
    this.loud(p.x, p.y, HEARD[p.weapon]);
  }
  /** Where a shot leaves the weapon. */
  muzzle() {
    const p = this.player, {x, y, z, forward: f, right: r} = this.cam || {};
    if (p.lean > 0.6 && p.leansTo) return [x + f[0] * 0.5 + r[0] * 0.16, y + f[1] * 0.5 + r[1] * 0.16, z + f[2] * 0.5 - 0.14]; // the weapon is outside as well
    if (this.scoped) return [p.x + f[0] * 0.2, p.y + f[1] * 0.2, eyeUp(p) + f[2] * 0.2 - 0.04]; // a rim that the eye looks over does not stop the bullet
    const c = Math.cos(p.yaw), s = Math.sin(p.yaw), out = p.weapon ? 0.25 : 0.22;
    const far = 0.78 + 0.25 * p.flat + p.slide;
    return [p.x + c * far - s * out * (1 - 0.4 * p.flat), p.y + s * far + c * out * (1 - 0.4 * p.flat), 1.36 - COVER.sinks * p.low - 0.5 * p.flat + p.z + Math.sin(p.pitch) * 0.5];
  }
  /** The way of somebody else's bullet. Close to the head of the player it is heard. */
  streak(from, to, more) {
    this.tell('tracer', {from, to, ...more});
    const p = this.player, d = to.map((v, i) => v - from[i]), l = Math.hypot(...d);
    if (p.car || p.dead || l < 4.7) return;
    const head = [p.x, p.y, 1.6 + (p.z || 0)], t = head.reduce((sum, v, i) => sum + (v - from[i]) * d[i] / l, 0), at = from.map((v, i) => v + d[i] / l * t);
    if (t > 3.5 && t < l - 1.2 && Math.hypot(...at.map((v, i) => v - head[i])) < 1.7) this.tell('whizz', {x: at[0], y: at[1]});
  }
  /** Up and down, and whether something low stands in front that hides who crouches: then taking aim is enough to stand up. */
  crouches(dt, input) {
    const p = this.player;
    if (input.lie) { p.lies = !p.lies; p.crouch = p.lies; if (p.lies) { this.learn.note('crouched'); this.hasLain = true; } } // from the ground at once to the feet
    if (input.crouch) { if (p.lies) p.lies = false; else p.crouch = !p.crouch; this.learn.note('crouched'); }
    if (p.rise || p.falls || p.leap || p.car || p.dead || this.talks.on) p.crouch = p.lies = false;
    p.covers = p.crouch && this.covered();
    // Down on the knees first, then on the ground; and up in the same way.
    const was = p.flat, down = p.crouch && (p.lies || !(p.covers && p.aiming));
    p.flat = clamp(was + (p.lies && p.low === 1 ? dt : -dt) / FLAT.seconds, 0, 1);
    if (p.flat > 0 && !was) this.tell('crawl', {loud: 0.5, ground: this.ground, down: true});
    p.low = p.flat > 0 ? 1 : clamp((p.low || 0) + (down ? dt : -dt) / COVER.seconds, 0, 1);
    if (!p.flat) p.slide = p.slope = 0;
  }
  /** How the body lies: along the ground, also on stairs, and away from a wall in front of the head or behind the feet. */
  settles(dt) {
    const p = this.player, c = Math.cos(p.face), s = Math.sin(p.face), k = Math.min(1, 8 * dt), long = FLAT.long;
    const free = side => Math.min(long, this.walls.ray(p.x, p.y, p.z + 0.32, c * side, s * side, 0, long).t), ahead = free(1), behind = free(-1);
    p.slide += (clamp((long - behind) - (long - ahead), -0.6, 0.6) - p.slide) * k;
    const up = side => this.indoors.floor(p.x + c * side * Math.min(0.6, side > 0 ? ahead : behind), p.y + s * side * Math.min(0.6, side > 0 ? ahead : behind), p.foot);
    p.slope += (clamp(Math.atan2(up(1) - up(-1), 1.2), -0.6, 0.6) - p.slope) * k;
  }
  /** Is there something right in front that is higher than a crouched body and lower than the eyes? */
  covered() {
    const p = this.player, c = Math.cos(p.yaw), s = Math.sin(p.yaw), t = this.walls.ray(p.x, p.y, p.z + (p.lies ? FLAT.low : COVER.low), c, s, 0, COVER.near).t;
    return t < COVER.near && this.walls.ray(p.x, p.y, p.z + COVER.high, c, s, 0, t + 0.6).t > t + 0.55;
  }
  /** Points on the way a grenade would take if it was thrown now, or null. */
  throwWay() {
    const p = this.player, cam = this.cam, f = cam.forward;
    if (p.weapon !== GRENADE || !p.aiming || p.dead || p.car || !p.ammo[GRENADE].mag || p.own < p.nextShot) return null;
    const skip = Math.max(0, (p.x - cam.x) * f[0] + (p.y - cam.y) * f[1] + (eyeUp(p) - cam.z) * f[2]), m = this.muzzle();
    return this.blasts.way(GRENADE, this.walls.sees(cam.x + f[0] * skip, cam.y + f[1] * skip, cam.z + f[2] * skip, ...m) ? m : [p.x, p.y, eyeUp(p) - 0.1], f);
  }
  /** Everybody hears a shot or a blast at a place; far: how far it is heard in the streets. */
  loud(x, y, far) {
    const at = {x, y};
    const shot = far > 10, noise = rule().noise;
    if (this.inMaze(at, 15)) this.alertNear(x, y, Math.min(far, 45) * 0.75 * noise, null, true);
    far *= noise;
    if (!this.inMaze(at, 17)) { if (shot) this.traffic.report('shots', x, y); // the ground in front of the gate belongs to the maze
      this.traffic.panicAround(x, y, far);
      this.streets.call(x, y, far); }
    if (this.royale && shot) this.royale.noise(x, y);
  }
  /** Windows break when the first shot goes through; they are whole again when the player has been away. */
  shatter(panes) {
    for (const {n, side, sign, level, pane, x, y, z} of panes) {
      const key = `${n}:${side}:${sign}:${level}:${pane}`;
      if (this.broken.has(key)) continue;
      this.broken.set(key, {n, side, sign, level, pane, x, y, z});
      this.tell('glass', {x, y, z, n: side ? [0, sign, 0] : [sign, 0, 0]});
    }
  }
  /** The shot of somebody else ends at a wall. That leaves traces, but it takes long to break it. */
  wallHit(hit, to, weapon, damage) {
    this.tell('impact', {x: to[0], y: to[1], z: to[2], n: hit.n, material: this.breaches.material(hit.b), wood: this.indoors.wood(...to)});
    this.breaches.shot(hit.b, to, hit.n, weapon, damage * BREACH.others);
  }
  /** The same for a shot that is known only by its two ends. */
  glassOn([x, y, z], to) {
    const d = [to[0] - x, to[1] - y, to[2] - z], l = Math.hypot(...d) || 1, panes = [];
    this.walls.ray(x, y, z, ...d.map(v => v / l), l, true, panes);
    if (panes.length) this.shatter(panes);
  }
  /** What others see of somebody and aim at: the chest, the head over the sill of a window, and the head of a player who leans out. */
  marks(p) { const z = p.z || 0, all = COVER.marks.map((v, k) => [p.x, p.y, z + v + (COVER.lowMarks[k] - v) * (p.low || 0) + (FLAT.marks[k] - COVER.lowMarks[k]) * (p.flat || 0)]); if (p.lean > 0.6 && p.leansTo) all.push(p.leansTo); return all; }
  sighted(x, y, z, p = this.player) { return this.marks(p).some(q => this.walls.sees(x, y, z, ...q)); }
  /** Where a shot at somebody starts and where it goes: from the weapon, or from the eye when a sill is in the way of the weapon. */
  aimed(m, p, size = m.size || 1) {
    const c = Math.cos(m.yaw), s = Math.sin(m.yaw), z = m.z || 0, marks = this.marks(p);
    for (const from of [[m.x + c * 0.6 * size, m.y + s * 0.6 * size, z + 1.35 * size], [m.x + c * 0.35 * size, m.y + s * 0.35 * size, z + 1.62 * size]]) for (const to of marks) if (this.walls.sees(...from, ...to)) return {from, to};
    return {from: [m.x + c * 0.6 * size, m.y + s * 0.6 * size, z + 1.35 * size], to: marks[0]};
  }
  /** First thing on the way of a bullet: {t, n} for a wall, or {t} with machine, car, person or player. */
  trace(x, y, z, dx, dy, dz, range, atPlayer = false, except = null, panes = null) {
    let best = this.walls.ray(x, y, z, dx, dy, dz, range, true, panes);
    for (const m of this.everyMachine) {
      if (m.dead || m === except) continue;
      const t = rayBody(x, y, z, dx, dy, dz, m, m.radius + 0.04, m.height);
      if (t < best.t) best = {t, machine: m};
    }
    if (Math.min(x, x + dx * best.t) < 12) best = this.traffic.trace(x, y, z, dx, dy, dz, best, except);
    if (atPlayer && !this.player.car) {
      const p = this.player, out = p.lean > 0.6 && p.leansTo, t = Math.min(rayBody(x, y, z, dx, dy, dz, p, PLAYER_RADIUS, bodyOf(p)), out ? rayBody(x, y, z, dx, dy, dz, {x: out[0], y: out[1], z: out[2] - 0.45}, 0.26, 0.65) : Infinity);
      if (t < best.t) best = {t, player: true};
    }
    if (panes) for (let k = panes.length - 1; k >= 0; --k) if (panes[k].t > best.t) panes.splice(k, 1);
    return best;
  }
  /** Something for the records. An achievement that is complete with it is told. */
  count(what, by = 1) { for (const k of this.records.add(what, by)) this.tell('feat', {k}); }
  /** The player has beaten somebody. */
  fallen(m) {
    const p = this.player, rival = m.rival !== undefined;
    this.count(rival ? 'rivals' : m.zombie ? 'zombies' : 'machines');
    if (!rival && !m.zombie && m.type === 4) this.count('guards');
    if (!rival && m.type >= SNIPER) this.count('specials');
    if (Math.hypot(m.x - p.x, m.y - p.y, (m.z || 0) - p.z) >= FEATS.far) this.count('far');
  }
  /** from: where it comes from, for a shield. */
  hurtMachine(m, damage, byPlayer = true, from = this.player) {
    const p = this.player, hard = damage;
    damage = this.kinds.through(m, damage, from.x, from.y);
    if (m.past) damage = this.tale.bears(m, damage);
    const up = byPlayer && !p.car && this.prowl.struck(m, p.x, p.y, p.z); // out of a house or from its roof
    if (m.rival !== undefined) { m.hitAt = this.time; const killed = this.royale.hurt(m, damage); if (killed) { this.learn.note('beaten'); this.fallen(m); } else this.cry(m, 'Hurt', VOICES.hurt); this.tell('hit', {killed}); return; }
    m.health -= damage;
    if (damage > 0) m.hitAt = this.time;
    if (byPlayer && (damage > 0 || !hard)) this.tell('hit', {killed: m.health <= 0});
    if (m.health > 0 && damage > 0) this.cry(m, 'Hurt', VOICES.hurt);
    if (byPlayer && m.street && !up) m.provoked = this.time + 6; // knows where the shots come from, also from far away
    if (m.health > 0 && m.street) { if (m.wild) this.streets.hear(m, p.x, p.y); return; }
    if (m.health > 0) {
      if (R.staysHome(this.level, this.rewinds)) this.worn.set(m.number, Math.max(0.05, m.health / m.maxHealth));
      this.alert(m, ...(m.visible ? [this.player.x, this.player.y] : this.about(m, this.player.x, this.player.y)), true);
      return;
    }
    m.dead = true;
    m.deadAt = this.time;
    m.aiming = false;
    if (!m.street) --this.alive;
    if (byPlayer) { this.folk.earn(FOLK.machine, true); this.learn.note('beaten'); this.fallen(m); }
    if (R.staysHome(this.level, this.rewinds) && !m.street) this.sentHome.add(m.number);
    // Its own last words, or those of another machine that saw it.
    const kin = !m.zombie && Math.random() < VOICES.kin && this.everyMachine.find(o => !o.dead && !o.zombie && Math.hypot(o.x - m.x, o.y - m.y) < VOICES.kinRange);
    if (kin) this.cry(kin, 'Kin');
    this.tell('down', {...this.voiced(m), size: m.size});
    const g = m.spec.gun, boss = m.type === 4, until = this.time + 120;
    if (m.zombie) { const l = R.zombieLoot(m.number, m.type); if (l.amount) this.things.push({...l, x: m.x, y: m.y, z: m.z, until}); }
    else if (g === BLADE) this.things.push({kind: 'health', weapon: 0, amount: 40, x: m.x, y: m.y, z: m.z, until});
    else if (g === 0) { // rounds for the pistol are of no use: it never runs out
      if (this.player.owned[1]) this.things.push({kind: 'ammo', weapon: 1, amount: 15, x: m.x, y: m.y, z: m.z, until});
    } else this.things.push({kind: 'ammo', weapon: g, amount: WEAPONS[g].mag * (boss ? 3 : 1), x: m.x, y: m.y, z: m.z, until});
    if (boss) this.things.push({kind: 'health', weapon: 0, amount: 60, x: m.x + 0.5, y: m.y, z: m.z, until});
    if (boss && !m.zombie) this.things.push({kind: 'ammo', weapon: 5, amount: 1, x: m.x - 0.5, y: m.y, z: m.z, until});
    this.clothes.maybe(m.x, m.y, m.z);
    if (boss && !m.zombie) this.guard(true);
    if (m.zombie && m.type === KIND.bloater) this.kinds.burst(m);
    if (!this.alive && !m.street) this.say(this.zombies ? 'THE MAZE IS QUIET' : 'ALL GUARD MACHINES ARE DOWN', 2.5, 'good');
  }

  // ---- machines --------------------------------------------------------------------------------

  think(m, dt) {
    m.speed = 0;
    if (m.x < -1) { if (this.prowl.fly(m, dt)) return; this.indoors.stand(m, dt); } // out in the city after somebody
    if ((m.sightIn -= dt) <= 0) { m.sightIn = 0.2; this.perceive(m); }
    if (m.hunting) this.hunt(m, dt); else this.patrol(m, dt);
    m.walked += m.speed * dt;
  }
  perceive(m) {
    const p = this.player;
    if (p.dead || this.respawn > 0) {
      m.visible = false;
      if (p.dead && m.hunting) this.calm(m);
      return;
    }
    const dx = p.x - m.x, dy = p.y - m.y, d = m.distance = Math.hypot(dx, dy);
    // The light of the torch calls them, also around a corner.
    if (m.zombie && !m.hunting && this.glow > 0.5 && d < ZOMBIES.light) this.alert(m, p.x, p.y, true);
    m.visible = d <= m.spec.sight * m.skill.sight * this.prowl.reach(m) * (m.hunting || p.low < 0.5 ? 1 : p.flat > 0.5 ? FLAT.seen : COVER.seen)
      && (m.hunting || !m.post || d <= GUARD_SEES) && (m.hunting || d <= 4 || (dx * Math.cos(m.yaw) + dy * Math.sin(m.yaw)) / d >= Math.cos(75 * Math.PI / 180))
      && this.sighted(m.x, m.y, (m.crouch ? 1 : 1.5) * m.size + (m.z || 0));
    if (this.learn.practice && !m.street) m.visible = false;
    if (!m.visible) return;
    if (m.type === 4 && !m.zombie) this.guard(false);
    const first = !m.hunting;
    m.known = {x: p.x, y: p.y};
    this.prowl.sees(m, p);
    m.goes = [p.vx, p.vy];
    m.looked = null;
    m.lastSeen = this.time;
    if (first) {
      m.nextShot = Math.max(m.nextShot, this.time + m.spec.reaction * m.skill.reaction * rand(0.85, 1.3));
      this.alert(m, p.x, p.y, true);
    } else if (m.skill.tactics > 0 && this.time - m.lastReport > 1) {
      m.lastReport = this.time;
      for (const o of this.machines) if (o !== m && !o.dead && Math.hypot(o.x - p.x, o.y - p.y) <= m.skill.radio) {
        const [x, y] = this.about(o, p.x, p.y);
        if (o.hunting) { if (!o.visible) o.known = {x, y}; o.goes = null; o.looked = null; o.lastSeen = this.time; } else this.alert(o, x, y, false);
      }
    }
  }
  /** Where they believe that somebody is of whom they have only heard: more or less there. */
  about(m, x, y) {
    const a = Math.random() * 2 * Math.PI, r = this.prowl.hand(m).guess * Math.sqrt(Math.random()), at = [x + Math.cos(a) * r, y + Math.sin(a) * r];
    return this.maze.at(...at) >= 0 === this.maze.at(x, y) >= 0 ? at : [x, y];
  }
  /** Eyes like those of a person: whoever comes back into view has to be found first, and a movement has to be read before a shot can lead it. */
  watch(m, o, sees, dt) {
    if (!sees) { if (m.since >= 0 && this.time - m.sawAt > HAND.blink) { m.since = -1; m.burst = 0; } return; }
    const h = this.prowl.hand(m);
    if (m.since < 0 || m.on !== o) {
      m.since = this.time;
      m.on = o;
      m.reads = [0, 0];
      m.burst = 0;
      m.nextShot = Math.max(m.nextShot, this.time + h.again * rand(0.8, 1.4));
    }
    m.sawAt = this.time;
    m.waited = 0;
    m.reads = readOn(h, m.reads, this.moves(o), dt);
  }
  /** m/s, also in a car. */
  moves(o) { const c = o.car; return c ? [Math.cos(c.yaw) * (c.fast || 0), Math.sin(c.yaw) * (c.fast || 0)] : o.vx === undefined ? [Math.cos(o.yaw) * (o.speed || 0), Math.sin(o.yaw) * (o.speed || 0)] : [o.vx, o.vy]; }
  /** Turns as fast as a person can. True when it looks there well enough to shoot or to strike. */
  face(m, x, y, dt) {
    const off = Math.atan2(Math.sin(Math.atan2(y - m.y, x - m.x) - m.yaw), Math.cos(Math.atan2(y - m.y, x - m.x) - m.yaw)), most = this.prowl.hand(m).turn * (m.shield > 0 ? KIND.shieldTurn : 1) * Math.PI / 180 * dt, by = clamp(off * Math.min(1, 12 * dt), -most, most);
    m.yaw += by;
    return Math.abs(off - by) < (m.blade ? HAND.blade : HAND.facing) * Math.PI / 180;
  }
  /** To one side for a while, then perhaps to the other: never in time with anything. */
  sidestep(m) { if (this.time > m.sideUntil) { m.side = Math.random() < 0.5 ? -1 : 1; m.sideUntil = this.time + rand(...HAND.step); } return m.side; }
  /** From side to side while it shoots, but not into the furniture, down the stairs or over the edge of a roof. */
  weaves(m, dt, speed) {
    const side = this.sidestep(m), x = -Math.sin(m.yaw) * side, y = Math.cos(m.yaw) * side, h = this.indoors.at(m.x, m.y);
    if (h && !homeOf(h).on(this.indoors.level(h, m.z)).free([(m.x + 0.6 * x) * 100, (m.y + 0.6 * y) * 100])) { m.sideUntil = 0; return; }
    this.walk(m, m.x + x, m.y + y, dt, speed, false, m.z);
  }
  /** The way to somebody; the better ones without a gun do not run straight into an aim. */
  swerve(m, p, d) {
    const from = Math.atan2(m.y - p.y, m.x - p.x);
    if (d < 3.5 || !p.aiming || Math.cos(from - p.yaw) < 0.985 || !isOneOf(m.number + 3, this.prowl.hand(m).swerve)) return [p.x, p.y];
    const a = from + Math.PI + 0.75 * this.sidestep(m);
    return [m.x + Math.cos(a) * 3, m.y + Math.sin(a) * 3];
  }
  calm(m) { m.hunting = false; m.path = []; m.aiming = m.crouch = false; m.looked = m.hide = m.goes = null; }
  alert(m, x, y, tellOthers) {
    if (m.dead || (this.learn.practice && !m.street)) return;
    const was = m.hunting;
    m.hunting = true;
    if (!was && tellOthers) this.tell('alert', this.voiced(m));
    m.known = {x, y};
    m.goes = m.looked = null;
    m.lastSeen = Math.max(m.lastSeen, this.time);
    m.repath = 0;
    if (tellOthers) this.alertNear(x, y, m.skill.radio, m, !was);
  }
  alertNear(x, y, radius, except, announce) {
    let n = 0;
    for (const o of this.machines) if (o !== except && !o.dead && !o.hunting && Math.hypot(o.x - x, o.y - y) <= radius) { this.alert(o, ...this.about(o, x, y), false); ++n; }
    if (announce && n) this.tell('called', {n});
  }
  pathTo(m, x, y) {
    const maze = this.maze, from = maze.at(m.x, m.y);
    let to = maze.at(x, y);
    const inside = to >= 0;
    if (from < 0 && !inside) { m.path = [[Math.max(x, -15), y]]; return; } // the guards stay on the ground in front of the gate
    if (!inside) to = maze.entrance; // the others hold the gate and do not follow outside
    // Many machines want to go to the same cell.
    if (this.flowTo !== to || this.flowMaze !== maze) { this.flowTo = to; this.flowMaze = maze; this.flow = maze.distances(to); }
    m.path = from < 0 ? [DOORSTEP, ...this.breaches.points(maze.path(maze.entrance, to, this.flow))] : this.breaches.points(maze.path(from, to, this.flow)).slice(1);
    if (inside) m.path.push([x, y]);
  }
  /** True on arrival. */
  follow(m, dt, speed) {
    while (m.path.length && Math.hypot(m.path[0][0] - m.x, m.path[0][1] - m.y) < 0.7) m.path.shift();
    if (!m.path.length) return true;
    this.walk(m, m.path[0][0], m.path[0][1], dt, speed, true);
    return false;
  }
  /** z: the height of the floor of the place. */
  walk(m, x, y, dt, speed, face, z = 0) {
    if (Math.hypot(x - m.x, y - m.y) < 0.05 && Math.abs(z - (m.z || 0)) < 1.7) return;
    [x, y] = this.indoors.way(m.x, m.y, x, y, m.z || 0, z);
    let dx = x - m.x, dy = y - m.y;
    const d = Math.hypot(dx, dy) || 1;
    dx /= d; dy /= d;
    if (face) m.yaw = turn(m.yaw, Math.atan2(dy, dx), 10 * (m.shield > 0 ? KIND.shieldTurn : 1) * dt);
    // Keeps a little distance to the others.
    let sx = 0, sy = 0;
    for (const o of m.rival !== undefined ? this.royale.near : m.wild ? this.streets.walkers : m.street ? this.heist.crew : this.machines) {
      if (o === m || o.dead || Math.abs((o.z || 0) - (m.z || 0)) > 1.7) continue;
      const ex = m.x - o.x, ey = m.y - o.y, e = Math.hypot(ex, ey), need = m.radius + o.radius + 0.1;
      if (e < need && e > 1e-4) { sx += ex / e * (need - e); sy += ey / e * (need - e); }
    }
    const p = this.player, wasX = m.x, wasY = m.y, px = p.x - m.x, py = p.y - m.y;
    const go = Math.abs(p.z - (m.z || 0)) < 1.7 && Math.hypot(px, py) < m.radius + PLAYER_RADIUS + 0.05 && dx * px + dy * py > 0 ? 0 : speed * dt;
    this.walls.move(m, dx * go + sx * 0.3, dy * go + sy * 0.3, Math.min(m.radius, 0.55));
    m.speed = Math.hypot(m.x - wasX, m.y - wasY) / dt;
  }
  patrol(m, dt) {
    if (this.learn.practice && !m.street) return; // they sleep
    m.aiming = m.reach = false;
    if (m.post && Math.hypot(m.post[0] - m.x, m.post[1] - m.y) < 0.8) { m.yaw = turn(m.yaw, Math.PI, 5 * dt); m.path = []; return; }
    if (m.wait > 0) { m.wait -= dt; return; }
    if (m.path.length) { if (this.follow(m, dt, m.zombie ? m.hurry ? 1.6 : 0.95 : m.hurry ? 3.6 : 1.7)) { m.wait = rand(1, 3.5); m.hurry = false; } return; }
    const maze = this.maze;
    if (m.post) { // back to the gate
      const at = maze.at(m.x, m.y);
      m.hurry = Math.hypot(m.post[0] - m.x, m.post[1] - m.y) > 20; // from far away it runs
      if (at < 0) m.path = [m.post]; else if (at === maze.entrance) m.path = [DOORSTEP, m.post]; else this.pathTo(m, ...DOORSTEP);
      return;
    }
    let goal;
    if (m.type === 4 || m.number === 1 || m.number === 2) {
      // The guard stays close to the box and two keep to the way there.
      const near = m.near || (m.near = maze.within(m.home, 2));
      goal = near[Math.floor(Math.random() * near.length)];
    } else goal = maze.cell(clamp(maze.i(m.home) + Math.floor(rand(-5, 6)), 0, maze.size - 1), clamp(maze.j(m.home) + Math.floor(rand(-5, 6)), 0, maze.size - 1));
    this.pathTo(m, maze.x(goal), maze.y(goal));
  }
  hunt(m, dt) {
    const p = this.player, run = Math.min(7.6, m.spec.speed * m.skill.speed), dx = p.x - m.x, dy = p.y - m.y, d = Math.hypot(dx, dy);
    const mind = this.prowl.mind(m);
    m.reach = m.zombie && d < 10;
    this.watch(m, p, m.visible, dt);
    if (this.kinds.act(m, dt)) return;
    if (!(m.shield > 0) && this.hides(m, dt, run, mind)) return;
    const fights = m.visible && d <= Math.max(this.prowl.range(m), m.blade ? 4 : 0);
    // Shots from a roof or out of a window: it finds out from where, and answers them.
    if (!fights && this.prowl.busy(m)) {
      if (this.prowl.chase(m, dt)) { m.lastSeen = Math.max(m.lastSeen, this.time - 1); return; }
      if (!this.prowl.busy(m) && !m.visible) { this.calm(m); m.wait = 0.5; if (!m.zombie) this.cry(m, 'Lost'); return; } // back to the others
    }
    if (fights) {
      let around = false; // they see the player through a hole that is too high to climb through
      m.aiming = !m.blade;
      m.pitch = Math.atan2(1.2 + p.z - 1.4 * m.size - (m.z || 0), d);
      const faces = this.face(m, p.x, p.y, dt);
      // Blades and shotguns keep closing in; the others hold their place, on the hardest levels they come closer as well.
      if ((m.blade && d > 1) || (m.type === 1 && d > 5) || (m.type === SHIELD && d > 3.5) || (m.skill.tactics > 1 && d > 9)) {
        // Guard machines hold the gate: they come as far as the ground in front of it.
        if (m.zombie || m.rival !== undefined || this.maze.at(p.x, p.y) >= 0 || Math.hypot(p.x - DOORSTEP[0], p.y - DOORSTEP[1]) < 12 || this.prowl.storming(m)) {
          if (this.breaches.faces.size && this.maze.inside(m.x, m.y, 1) && !this.walls.sees(m.x, m.y, 0.7, p.x, p.y, 0.7)) around = true; else this.walk(m, ...(m.blade ? this.swerve(m, p, d) : [p.x, p.y]), dt, run, false, p.z);
        }
      } else if (mind.weave && !m.blade && m.type !== 4 && m.type !== SNIPER && !(m.shield > 0)) {
        // From side to side between the shots; the good ones stand still for a burst.
        this.weaves(m, dt, m.burst > 0 && m.skill.tactics > 0 ? 0.25 * mind.weave : mind.weave);
      }
      if (faces && this.time >= m.nextShot && this.respawn <= 0 && (m.blade ? !around : this.mayShoot(m))) this.attack(m, d);
      if (around) {
        if ((m.repath -= dt) <= 0) { m.repath = 0.8; this.pathTo(m, p.x, p.y); }
        this.follow(m, dt, run);
        return;
      }
      m.path = [];
      m.repath = 0;
      return;
    }
    m.aiming = false;
    // Nobody in sight: a moment to load.
    if (!m.blade && m.mag < m.gun.mag * this.prowl.hand(m).early && this.time - m.lastSeen > 1 && this.time >= m.nextShot) this.load(m);
    if (this.gathers(m, dt, mind)) return;
    m.repath -= dt;
    if (m.repath <= 0) {
      m.repath = 0.8;
      let goal = m.known;
      // They think ahead: not to where the player was, but to where the player must be by now.
      if (m.goes && mind.foresee) { const x = m.known.x + m.goes[0] * mind.foresee, y = m.known.y + m.goes[1] * mind.foresee, at = this.maze.at(x, y); if (at >= 0) m.known = goal = {x: this.maze.x(at), y: this.maze.y(at)}; }
      m.goes = null;
      if (!m.looked && isOneOf(m.number, mind.flank) && m.type !== 3) goal = this.ambush(m.known, 4 + m.number % 5) || goal;
      this.pathTo(m, goal.x, goal.y);
    }
    // In a crowd not everybody gets to the place where the player was.
    const lost = this.time - m.lastSeen, there = this.follow(m, dt, run);
    if (there && lost > 1.5 && lost < mind.memory && this.search(m, mind)) return;
    if ((there && lost > Math.min(10, mind.memory)) || lost > mind.memory + 20) { this.calm(m); m.wait = 1; if (!m.zombie) this.cry(m, 'Lost'); }
  }
  /** Not one after the other into somebody's fire: around the last corner they wait for each other, with the weapon up, and then come together. True while it waits. */
  gathers(m, dt, mind) {
    if (mind.team < 2 || m.rival !== undefined || m.looked || (m.waited || 0) > MIND.gather || !m.known) return false;
    const {x, y} = m.known, d = Math.hypot(x - m.x, y - m.y);
    if (d > MIND.gatherFar || d < MIND.gatherNear) return false;
    let here = 1, coming = 0;
    for (const o of this.machines) if (o !== m && !o.dead && o.hunting) { if (Math.hypot(o.x - m.x, o.y - m.y) < MIND.gatherHere) ++here; else if (Math.hypot(o.x - x, o.y - y) < MIND.gatherComing) ++coming; }
    if (here >= mind.team || !coming) return false;
    m.waited = (m.waited || 0) + dt;
    m.aiming = !m.blade;
    this.face(m, x, y, dt);
    return true;
  }
  /** Nobody is where the player was: into the cells around it, one after the other. */
  search(m, mind) {
    const maze = this.maze, at = maze.at(m.known.x, m.known.y);
    if (at < 0) return false;
    m.looked ||= [at];
    if (m.looked.length > mind.search) return false;
    const near = maze.within(at, 3).filter(c => !m.looked.includes(c));
    if (!near.length) return false;
    const c = near[Math.floor(Math.random() * near.length)];
    m.looked.push(c);
    m.known = {x: maze.x(c), y: maze.y(c)};
    m.repath = 0.8;
    this.pathTo(m, m.known.x, m.known.y);
    return true;
  }
  /** Badly hurt, or with an empty weapon: around a corner for a moment, once in a while. True while it does that. */
  hides(m, dt, run, mind) {
    const p = this.player;
    if (!m.hide) {
      if (!mind.cover || m.blade || m.type === 4 || !m.visible || (m.health > mind.cover * m.maxHealth && m.mag > 0) || this.time < (m.brave || 0)) return false;
      m.brave = this.time + MIND.coverAgain;
      const maze = this.maze, at = maze.at(m.x, m.y);
      if (at < 0) return false;
      const way = maze.distances(at), out = maze.within(at, 4).filter(c => c !== at && !this.walls.sees(p.x, p.y, 1.5, maze.x(c), maze.y(c), 1.3) && maze.at(p.x, p.y) !== c).sort((a, b) => way[a] - way[b])[0];
      // Or behind one of the low walls, crouched, when that is nearer and there is a straight way. The head of a giant looks over it.
      let wall = null, near = Math.min(COVER.barrierNear, out === undefined ? 1e9 : way[out] * R.CELL);
      for (const b of this.walls.barriers) {
        const [x, y] = R.behind(b, p.x, p.y), far = Math.hypot(x - m.x, y - m.y);
        if (far < near && Math.hypot(x - p.x, y - p.y) > 2.5 && !this.walls.sees(p.x, p.y, 1.5, x, y, COVER.lowMarks[0] * m.size) && this.walls.sees(m.x, m.y, 1.4, x, y, 1.4)) { near = far; wall = b; }
      }
      if (!wall && out === undefined) return false;
      m.hide = {until: this.time + MIND.coverSeconds + (wall ? near / R.CELL : way[out]) * 1.2, low: wall && R.behind(wall, p.x, p.y)};
      if (wall) m.path = R.wayBehind(maze, wall, m.x, m.y, p.x, p.y); else this.pathTo(m, maze.x(out), maze.y(out));
      m.aiming = false;
      if (m.mag <= 0) this.tell('reload', {weapon: m.spec.gun, x: m.x, y: m.y, far: true});
    }
    if (this.time > m.hide.until) { m.hide = null; m.crouch = false; m.mag = m.gun.mag; m.repath = 0; return false; }
    // The last steps are exact: otherwise the shoulder looks out.
    const there = this.follow(m, dt, run), low = m.hide.low;
    if (there && low && !m.crouch && Math.hypot(low[0] - m.x, low[1] - m.y) > 0.25) this.walk(m, ...low, dt, run, true);
    else if (there) { m.crouch = !!low; m.yaw = turn(m.yaw, Math.atan2(p.y - m.y, p.x - m.x), 6 * dt); m.hide.until = Math.min(m.hide.until, this.time + MIND.coverSeconds); }
    return true;
  }
  /** Only a few shoot at the same time; a turn lasts a moment. */
  mayShoot(m) {
    for (const [o, until] of this.shooters) if (o.dead || until < this.time) this.shooters.delete(o);
    if (this.shooters.has(m)) return true;
    if (this.shooters.size >= m.skill.shooters) return false;
    this.shooters.set(m, this.time + 2.2);
    return true;
  }
  /** A crossing on the player's way, so that they come from a side. */
  ambush(where, steps) {
    const m = this.maze, at = m.at(where.x, where.y);
    if (at < 0) return null;
    let to = m.entrance;
    if (this.state !== 'escaping') { const goal = this.goals(where)[0]; to = goal ? m.at(goal.x, goal.y) : m.box; }
    if (this.wayTo !== to || this.wayMaze !== m) { this.wayTo = to; this.wayMaze = m; this.way = m.distances(to); }
    const way = m.path(at, to, this.way);
    if (way.length < 4) return null;
    let k = Math.min(steps, way.length - 1);
    while (k + 1 < way.length && m.openCount(way[k]) < 3) ++k;
    return {x: m.x(way[k]), y: m.y(way[k])};
  }
  /** At the player, or at an officer (target) in the city. place: where nobody is to be seen. */
  attack(m, distance, target = this.player, place = null, sure = false) {
    const g = m.gun, damage = g.damage * m.spec.damage * m.skill.damage, p = target, h = this.prowl.hand(m);
    if (!g.mag) {
      if (distance > g.range || Math.abs((p.z || 0) - (m.z || 0)) > 1.7) return;
      m.nextShot = this.time + Math.max(h.raise + 0.25, g.interval * m.skill.cadence);
      m.shotAt = this.time;
      this.tell('slash', {x: m.x, y: m.y, zombie: m.zombie});
      if (m.zombie) this.cry(m, 'Grab');
      this.blows.push({m, p, damage: damage * h.blow, at: this.time + h.raise});
      return;
    }
    if (m.mag <= 0) { this.load(m); return; }
    if (m.type === SNIPER && !m.zombie && !sure) { this.kinds.aims(m, place || this.aimed(m, p).to); return; } // first a beam
    --m.mag;
    if (m.burst <= 0) m.burst = m.burstOf = burstFor(h, g, distance / this.prowl.range(m));
    const shot = m.burstOf - m.burst--;
    m.nextShot = this.time + nextRound(g, m.skill.cadence, m.burstOf, m.burst, rand(0.8, 1.3));
    m.shotAt = this.time;
    const {from: [x, y, z], to: at} = place ? {from: [m.x + Math.cos(m.yaw) * 0.6 * m.size, m.y + Math.sin(m.yaw) * 0.6 * m.size, (m.z || 0) + 1.35 * m.size], to: place} : this.aimed(m, p);
    this.tell('shot', {weapon: m.spec.gun, x, y, z});
    this.cry(m, 'Fire', VOICES.fire);
    // Like a hand: behind somebody who changes direction, wide at first, surer after a moment.
    const off = place ? [0, 0] : beside(h, m.reads, this.moves(p)), ex = at[0] + off[0] - x, ey = at[1] + off[1] - y, wander = sure ? 0.004 : wanderFor(h, m.spec.accuracy * m.skill.accuracy, m.since >= 0 ? this.time - m.since : 1, shot, m.speed) * Math.PI / 180;
    const yaw = Math.atan2(ey, ex) + wander * normal(), pitch = Math.atan2(at[2] - z, Math.hypot(ex, ey)) + HAND.upright * wander * normal(), wide = g.pellets > 1 ? g.spread * Math.PI / 360 : 0;
    let hurt = 0;
    for (let k = 0; k < g.pellets; ++k) {
      const a = yaw + wide * normal(), b = pitch + wide * normal(), d = [Math.cos(a) * Math.cos(b), Math.sin(a) * Math.cos(b), Math.sin(b)], glass = [], hit = this.trace(x, y, z, ...d, g.range, true, m, glass);
      const to = [x + d[0] * hit.t, y + d[1] * hit.t, z + d[2] * hit.t];
      this.streak([x, y, z], to);
      if (glass.length) this.shatter(glass);
      if (hit.n) this.wallHit(hit, to, m.spec.gun, g.damage);
      else if (hit.player) hurt += damage; else if (hit.person && m.street) this.traffic.hurt(hit.person, damage, m.x, m.y, false, false); else if (hit.car) { if (hit.car.player) hurt += damage * hit.car.kind.cover; this.tell('impact', {x: to[0], y: to[1], z: to[2], n: [-d[0], -d[1], 0.3], machine: true}); }
    }
    if (hurt) this.hurtPlayer(hurt, m);
  }
  load(m) { this.tell('reload', {weapon: m.spec.gun, x: m.x, y: m.y, far: true}); m.mag = m.gun.mag; m.burst = 0; m.nextShot = m.loadEnd = this.time + m.gun.reload * Math.max(0.6, m.skill.cadence); m.loadAt = this.time; }
  /** A blow lands a moment after the arm went up: whoever has stepped back by then is not hit. */
  land() {
    for (const b of this.blows) {
      const {m, p} = b;
      if (this.time < b.at) continue;
      b.done = true;
      if (m.dead || p.dead || (p.car && m.zombie) || Math.hypot(p.x - m.x, p.y - m.y) > m.gun.range + HAND.lunge || Math.abs((p.z || 0) - (m.z || 0)) > 1.7 || !this.walls.sees(m.x, m.y, 1.1 + (m.z || 0), p.x, p.y, 1.1 + (p.z || 0))) continue;
      if (p === this.player) this.hurtPlayer(b.damage, m); else this.traffic.hurt(p, b.damage, m.x, m.y, false, false);
    }
    this.blows = this.blows.filter(b => !b.done);
  }
  hurtPlayer(damage, from) {
    const p = this.player;
    if (p.dead || this.respawn > 0) return;
    if (this.real < p.toughUntil) damage *= FOLK.tough;
    p.health -= damage;
    p.quiet = 6;
    p.hurtAt = this.real;
    this.wasHurt = true;
    if (p.health <= 0) this.count('downs');
    this.tell('hurt', {damage, from: Math.atan2(from.y - p.y, from.x - p.x), burns: from.burns && p.health > 0, dead: p.health <= 0});
    if (p.health > 0) return;
    if (p.car) this.traffic.leave();
    p.health = 0;
    p.dead = true;
    p.deadAt = this.real;
    if (this.royale) return; // no second try
    if (this.state !== 'complete' && this.inMaze(p, 4)) this.rewind(false); else if (!this.tale || !this.tale.again()) this.leaveTo(HOSPITAL_DOOR, 'YOU WENT DOWN', 'bad');
  }
  /** Out of the city for a moment: wakes up at the hospital or the police station. */
  leaveTo(place, text, tone) {
    if (this.respawn > 0) return;
    if (this.player.car) this.traffic.leave();
    this.respawn = 3;
    this.wake = place;
    this.say(text, 3, tone);
  }
  arrested() { this.leaveTo(STATION_DOOR, 'ARRESTED', 'police'); this.tell('arrested'); this.radio('arrested', true, 1.8); }

  // ---- the job ---------------------------------------------------------------------------------

  rewind(gateShut) {
    if (this.respawn > 0) return;
    ++this.rewinds;
    this.torch.refill(1);
    this.respawn = 2.2;
    const help = this.rewinds === R.REWINDS_UNTIL_HELP && !R.staysHome(this.level, 0) && this.crewSize > 0; // the third try says that things get easier now
    this.say((gateShut ? 'THE GATE IS SHUT - TIME REWINDS' : 'TIME REWINDS') + (help ? ' - WHAT GOES DOWN NOW STAYS DOWN' : ''), help ? 3.4 : 2.2);
    this.radio(gateShut ? 'gateShut' : 'rewind', true);
    this.tell('rewind');
  }
  comeBack() {
    const p = this.player, [x, y] = this.wake || [-2.5, 0];
    if (p.car) this.traffic.leave();
    this.wake = null;
    this.blasts.clear();
    this.kinds.clear();
    this.blows = [];
    this.traffic.clear(false);
    Object.assign(p, {x, y, z: groundAt(x, y), leap: null, falls: false, lean: 0, crouch: false, lies: false, low: 0, flat: 0, slide: 0, slope: 0, top: undefined, yaw: 0, pitch: -0.08, face: 0, vx: 0, vy: 0, rise: 0, health: p.maxHealth, dead: false, quiet: 0, reloadEnd: 0, aiming: false, combat: false, zoom: 1});
    p.ammo[0] = {mag: WEAPONS[0].mag, reserve: -1};
    if (this.state !== 'complete') { this.breaches.mendMaze(); this.populate(); }
    if (this.tale) this.tale.returned();
    this.tell('turn', {yaw: 0, pitch: -0.08});
  }
  /** From the menu: the same maze from the start, or another one for a new level; the rewinds are forgotten. */
  restart(level = this.level) {
    if (this.state === 'complete') return;
    this.respawn = 0; // also while time rewinds, or on the way out of the hospital: then the vault begins again right now
    this.wake = null;
    if (level !== this.level) { this.level = level; this.open(); }
    this.rewinds = 0;
    this.sentHome.clear();
    this.worn.clear();
    this.comeBack();
  }
  begin() {
    if (this.state !== 'goToMaze') return;
    this.state = 'searching';
    this.runStart = this.time;
    // The machine that is nearest to the gate heard it open and comes to look.
    const way = this.maze.distances(this.maze.entrance), far = m => way[this.maze.at(m.x, m.y)], scout = this.machines.filter(m => !m.dead && !m.hunting && !m.post && m.type !== 4).sort((a, b) => far(a) - far(b))[0];
    if (scout) { scout.wait = 0; scout.hurry = true; this.pathTo(scout, this.maze.x(this.maze.entrance), this.maze.y(this.maze.entrance)); }
  }

  collect() {
    const p = this.player, maze = this.maze;
    for (const t of this.things) {
      if (t.held) t.held = Math.hypot(t.x - p.x, t.y - p.y) < 2.2; // the player has just put it there
      if (t.gone || t.held || Math.hypot(t.x - p.x, t.y - p.y) > 1.15 || Math.abs((t.z || 0) - p.z) > 1.7) continue;
      if (t.kind === 'health') {
        this.learn.note('taken'); // walked over it, that is enough to learn it
        if (this.bag.take(KIT, {gives: t.amount}) === 'leave') continue;
        this.tell('pickup');
      } else if (t.kind === 'good') {
        this.learn.note('taken');
        if (this.bag.take(t.good) === 'leave') continue;
        this.tell('pickup');
      } else if (t.kind === 'ammo') {
        this.takeRounds(t.weapon, t.amount);
        this.tell('pickup');
      } else if (t.kind === 'cash') this.folk.earn(t.amount);
      else this.takeToken(t);
      this.learn.note('taken');
      t.gone = true;
    }
    if (this.boxTaken || this.state === 'complete' || Math.hypot(maze.x(maze.box) - p.x, maze.y(maze.box) - p.y) > 1.3) return;
    if (this.job.keys && this.tokensLeft) {
      if (this.real - (this.lockedAt ?? -9) > 2.5) { this.lockedAt = this.real; this.say('LOCKED - A KEY CARD IS MISSING', 2.5, 'bad'); this.tell('empty'); }
      return;
    }
    this.begin();
    this.boxTaken = true;
    if (!this.job.pieces || !this.tokensLeft) { this.takeCoin(); return; }
    this.say(`PIECE ${this.tokensTaken + 1} OF ${this.tokensTotal + 1}`);
    this.found('piece');
    this.alertNear(p.x, p.y, 26, null, false);
  }
  takeRounds(weapon, amount) {
    const p = this.player, isNew = !p.owned[weapon], a = p.ammo[weapon], w = WEAPONS[weapon];
    p.owned[weapon] = true;
    if (a.reserve >= 0) {
      a.reserve += amount;
      if (isNew && isBlast(weapon)) --a.reserve; // the first one is in the hand already
      this.say(isNew ? `NEW WEAPON: ${w.name}  [${weapon + 1}]` : `+${amount} ${amount === 1 && isBlast(weapon) ? w.rounds.slice(0, -1) : w.rounds}`, 1.5, 'pale', {icon: weaponIcon(weapon), wide: true});
    }
    if (isNew) this.select(weapon);
  }
  found(moment) { this.torch.refill(0.5); this.radio(moment, true); this.tell(moment === 'unlocked' ? 'unlocked' : 'token'); }
  takeToken(t) {
    this.begin();
    ++this.tokensTaken;
    const key = this.job.keys > 0;
    if (!key && this.boxTaken && !this.tokensLeft) { this.takeCoin(); return; }
    const opened = key && !this.tokensLeft, n = this.tokensTaken + this.boxTaken;
    this.say(opened ? 'THE CASE IS OPEN' : key ? `KEY CARD ${n} OF ${this.tokensTotal}` : `PIECE ${n} OF ${this.tokensTotal + 1}`);
    this.found(opened ? 'unlocked' : key ? 'key' : 'piece');
    this.alertNear(t.x, t.y, 18, null, false);
  }
  takeCoin() {
    const p = this.player, m = this.maze;
    this.state = 'escaping';
    this.deeds.coin = true;
    if (this.job.gateCloses) {
      const at = m.at(p.x, p.y);
      this.gateTotal = R.gateSeconds(m.path(at >= 0 ? at : m.box, m.entrance).length, this.level) * (TALE.held[this.act] || 1);
      this.gateEnd = this.time + this.gateTotal;
    }
    this.say(TALE.held[this.act] > 1 ? 'THE OLD GUARD HOLDS THE GATE - GET OUT!' : 'YOU HAVE THE COIN - GET OUT!', 3);
    this.torch.refill(1);
    this.radio(this.job.gateCloses ? 'gateCloses' : 'boxTaken', true);
    this.tell('coin');
    this.alertNear(p.x, p.y, R.coinAlarm(this.vault, this.level), null, false);
  }
  mission() {
    if (this.respawn > 0 || this.player.dead || this.royale) return;
    const inside = this.inMaze();
    if (this.state === 'goToMaze' && inside) {
      this.begin();
      this.say(this.job.brief, 3.5);
      if (!this.rewinds) this.radio('enter', true);
    } else if (this.state === 'escaping') {
      if (!inside) this.secure(); else if (this.gateLeft === 0) this.rewind(true);
    } else if (this.state === 'complete' && !inside && !this.tale && this.time - this.doneAt > 7) {
      ++this.vault;
      this.seed = R.nextSeed(this.seed);
      this.open();
      this.say('A NEW VAULT HAS OPENED', 3);
      if (!this.heist.quest.between) this.radio('vaultOpen'); // with a robbery on the way Wick speaks about that one
    }
  }
  secure() {
    this.state = 'complete';
    this.gateEnd = 0;
    this.doneAt = this.time;
    const seconds = this.runSeconds, rank = R.rankFor(seconds, this.par, this.rewinds), score = R.scoreFor(this.vault, seconds, this.par, this.sent, this.rewinds, this.level);
    this.total += score;
    this.deeds.secured = true;
    this.count('vaults');
    this.count('maps', 1 << mapNumber());
    if (!this.explorer) {
      if (!this.wasHurt && !this.rewinds) this.count('unhurt');
      if (this.level >= 20) this.count('masters');
    }
    if (!this.explorer && !this.empty && !this.tale && this.lesson >= 6) this.heist.quest.vaultSecured();
    this.radio('secured', true);
    if (this.vault === R.CHAPTERS && !this.tale) this.radio('ending');
    const money = forVault(this.level, rank);
    this.folk.earn(money, true);
    this.tell('secured', {money, vault: this.vault, level: this.level, seconds, par: this.par, rank, score, sent: this.sent, crew: this.crewSize, rewinds: this.rewinds});
  }

  // ---- tutorial --------------------------------------------------------------------------------

  /** The first vault is behind the player: the next part, if there is one for this mode. */
  taught() { this.learn.memory = finish(this.learn.memory, HEIST); this.learn.follow(); }
  teach(dt, moved) {
    if (this.lesson >= LESSONS.length) { this.learn.update(dt, moved); return; }
    const p = this.player, d = this.deeds;
    d.walked = (d.walked || 0) + moved;
    d.ran = (d.ran || 0) + (p.sprinting ? moved : 0);
    d.torch = (d.torch || 0) + (this.torch.lit ? dt : 0);
    d.aimed = (d.aimed || 0) + (p.aiming ? dt : 0);
    d.driven = (d.driven || 0) + (p.car ? moved : 0);
    if (!LESSONS[this.lesson].done(this, d, p)) return;
    p.turned = 0;
    this.deeds = {coin: d.coin, secured: d.secured};
    this.tell('lesson');
    // Steps that are behind the player already are not shown.
    while (++this.lesson < LESSONS.length && LESSONS[this.lesson].car && this.nearMaze());
    if (this.lesson >= LESSONS.length) { this.tell('taught'); this.taught(); }
  }
}

/** TTStory::Lesson: a step ends when the player has really done it. */
export const LESSONS = [
  {title: 'LOOK AROUND', keys: 'Move the mouse', pad: 'Right stick', touch: 'Drag on the right half of the screen', done: (g, d, p) => p.turned > 0.7},
  {title: 'WALK', keys: '[W] [A] [S] [D]', pad: 'Left stick', touch: 'Drag on the left half of the screen', done: (g, d, p) => d.walked > 2.5 || p.car},
  {title: 'RUN', keys: 'Hold [Shift] and walk', pad: 'Click the left stick and walk', touch: 'Drag further to run', done: (g, d, p) => d.ran > 3.5 || p.car},
  {title: 'BURN TIME', keys: 'Hold [Q] - the Time Torch slows the world', pad: 'Hold [B] - the Time Torch slows the world', touch: 'Hold TORCH - it slows the world', done: (g, d) => d.torch > 0.8},
  {title: 'GET IN A CAR', car: true, keys: 'Go to a parked car and press [F]', pad: 'Go to a parked car and press [Y]', touch: 'Go to a parked car and touch CAR', done: (g, d, p) => p.car || g.nearMaze()},
  {title: 'DRIVE', car: true, keys: '[W] gas  [S] brake  [A] [D] steer  [Space] handbrake', pad: '[RT] gas  [LT] brake  left stick steer  [A] handbrake', touch: 'Left thumb: up is gas, down is brake, sideways steers', done: (g, d) => d.driven > 30 || g.nearMaze()},
  {title: 'REACH THE VAULT MAZE', car: true, keys: 'Follow the gold marker north, then get out with [F]', pad: 'Follow the gold marker north, then get out with [Y]', touch: 'Follow the gold marker north, then touch CAR to get out', done: (g, d, p) => g.nearMaze() && !p.car},
  {title: 'AIM', keys: 'Hold the right mouse button', pad: 'Hold [LT]', touch: 'FIRE aims by itself', done: (g, d, p) => g.explorer || d.aimed > 0.5 || g.inMaze() || p.lastShot > 0},
  {title: 'ENTER THE MAZE', keys: 'Left click fires, [R] reloads, [1]-[7] change weapon', pad: '[RT] fires, [X] reloads, [LB] [RB] change weapon', touch: 'FIRE shoots, tap the weapon to change it', plain: 'Walk in through the gate - the clock starts inside', done: g => g.inMaze()},
  {title: 'FIND THE COIN', keys: 'Follow the beam of light and walk into the glowing case', done: (g, d) => d.coin || d.secured},
  {title: 'BRING IT OUT', keys: 'Leave through the gate - the map shows the way', done: (g, d) => d.secured}
];
