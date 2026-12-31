// Recordings: the radio voices (voice/*.mp3, Scripts/voices.py), sounds, calls and music (sound/*.mp3, Scripts/sounds.py).
// Until a recording is loaded, and without it, the sound is calculated while the game runs.

import {CALLS, SHOUTS, VOICES} from './data.mjs';

const FILES = ['S_Pistol', 'S_SMG', 'S_Shotgun', 'S_Rifle', 'S_Throw', 'S_Launch', 'S_Blast', 'S_Knock', 'S_Glass', 'S_Reload', 'S_Pickup', 'S_SendHome', 'S_Skid', 'S_Crash', 'S_Step', 'S_Lesson', 'S_Win', 'S_TorchOn', 'S_TorchOff',
  'S_Rewind', 'S_Token', 'S_Unlock', 'S_BotAlert', 'S_BotDown', 'S_Engine', 'S_Siren', 'A_City', 'M_City', 'M_Vault', 'M_Chase', 'M_Escape',
  'S_UIPick', 'S_Door', 'S_Horn', 'A_Vault', 'S_Claw', 'S_Cash', 'S_Coins', 'S_Bell', 'S_Drink', 'S_Bag', 'S_Eat', 'S_Bandage', 'S_Pills', 'S_Pour', 'S_Beep', 'S_Paper', 'S_HitBot', 'S_HitWall', 'S_HitCoat', 'S_Thud', 'S_Empty', 'S_Select', 'S_Alarm', 'S_Cuffs', 'S_Slide', 'S_Cloth',
  'S_RingWarn', 'S_Lose', 'S_Champion', 'S_Freeze', 'S_Grass', 'S_Wood', 'M_Still',
  'S_HitBrick', 'S_HitHedge', 'S_HitMetal', 'S_HitGlass', 'S_Crack', 'S_CrackBrick', 'S_CrackMetal', 'S_CrackGlass', 'S_CrackHedge', 'S_Crumble', 'S_CrumbleBrick', 'S_CrumbleMetal', 'S_CrumbleGlass', 'S_CrumbleHedge',
  'S_ReloadSMG', 'S_ReloadShotgun', 'S_ReloadRifle', 'S_ReloadGrenade', 'S_ReloadBazooka', 'S_Sniper', 'S_Bolt', 'S_ReloadSniper', 'S_Scope', 'S_Shell', 'S_ShellShot', 'S_Ricochet', 'S_Whizz', 'S_Slash', 'S_Jump', 'S_Land', 'S_Tile', 'S_Steel', 'S_Snow', 'S_Sand', 'S_Rubble', 'S_CarDoor', 'S_CarStart', 'S_EngineBike', 'S_EngineTruck', 'S_EngineRover', 'S_BikeStart', 'S_TruckStart', 'S_RoverStart', 'S_HornTruck', 'S_HornBike', 'S_AirBrake',
  'S_BotStep', 'S_Drag', 'S_Smash', 'S_HitWood', 'S_Fall', 'S_LandHard', 'S_Wet', 'S_Shutter', 'S_TorchLow', 'S_Drop', 'S_No'];
/** More takes of what is heard most often. */
const TAKES = {S_Blast: 2, S_Glass: 3, S_Knock: 2, S_Step: 4, S_Pistol: 3, S_SMG: 3, S_Shotgun: 3, S_Rifle: 3, S_Horn: 2, S_HitBot: 3, S_HitWall: 3, S_HitCoat: 2, S_Thud: 2, S_Grass: 3, S_Wood: 3,
  S_HitBrick: 3, S_HitHedge: 3, S_HitMetal: 3, S_HitGlass: 2, S_Crack: 2, S_CrackBrick: 2, S_CrackMetal: 2, S_CrackGlass: 2, S_CrackHedge: 2, S_Crumble: 2, S_CrumbleBrick: 3, S_CrumbleMetal: 2, S_CrumbleGlass: 2, S_CrumbleHedge: 2,
  S_Shell: 3, S_Ricochet: 3, S_Whizz: 3, S_Slash: 2, S_Jump: 2, S_Land: 2, S_Tile: 3, S_Steel: 3, S_Snow: 3, S_Sand: 3, S_Rubble: 3, S_BotStep: 3, S_Drag: 3, S_Smash: 3, S_HitWood: 3, S_LandHard: 2, S_Wet: 3};
for (const [name, count] of Object.entries(TAKES)) for (let k = 2; k <= count; ++k) FILES.push(name + k);
/** The three pieces of the vault have one tempo and one length and play together: a change is only a change of volume. Name: loudness. */
const TOGETHER = {vault: ['M_Vault', 0.34], chase: ['M_Chase', 0.52], escape: ['M_Escape', 0.52]};
/** What drives the kinds of vehicles (motor in data.mjs), and how it starts. */
const MOTORS = ['S_Engine', 'S_EngineBike', 'S_EngineTruck', 'S_EngineRover'], STARTS = ['S_CarStart', 'S_BikeStart', 'S_TruckStart', 'S_RoverStart'];
/** The lost song: with every page one more instrument. The four recordings play together, and one of them is heard. */
const SONG = ['M_Song1', 'M_Song2', 'M_Song3', 'M_Song4'];
/** Pieces for one place or one moment: loudness. Each is loaded when it is needed for the first time. */
const PLACES = {M_Shop: 0.36, M_Cafe: 0.36, M_Store: 0.36, M_Lobby: 0.36, M_Hospital: 0.36, M_Station: 0.36, M_Royale: 0.36, M_Final: 0.5, M_Wanted: 0.44, M_Horde: 0.46};
for (const name of SONG) PLACES[name] = 0.5;
/** The ten other maps: the music of their streets, and their air. */
const LANDS = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10];
for (const k of LANDS) PLACES['M_Map' + k] = 0.36;
/** What goes on beside the music: the air of a place, the edge of the ring, the own heart. */
const AIRS = ['A_City', 'A_Vault', 'A_Hedge', 'A_Steel', 'A_Deep', 'A_Still', 'A_Cafe', 'A_Office', 'A_Hospital', 'A_Station', 'A_Roof', ...LANDS.map(k => 'A_Map' + k), 'S_RingBurn', 'S_Heart'];
const SHOTS = ['S_Pistol', 'S_SMG', 'S_Shotgun', 'S_Rifle', 'S_Throw', 'S_Launch', 'S_Sniper'], RELOADS = ['S_Reload', 'S_ReloadSMG', 'S_ReloadShotgun', 'S_ReloadRifle', 'S_ReloadGrenade', 'S_ReloadBazooka', 'S_ReloadSniper'];
/** What a wall is made of, and how its recordings end: S_Hit, S_Crack and S_Crumble. */
const MATTER = {hedge: 'Hedge', steel: 'Metal', obsidian: 'Glass', glass: 'Glass', brick: 'Brick', stone: 'Brick', plaster: 'Brick', concrete: ''};
/** Event: recording, loudness, distance at which it has half of it (0: always at the ear). */
const RECORDED = {scope: ['S_Scope', 0.6], blast: ['S_Blast', 1.35, 30], knock: ['S_Knock', 0.5, 7], glass: ['S_Glass', 0.7, 10], down: ['S_BotDown', 0.7, 11], sentHome: ['S_SendHome', 0.5, 9], alert: ['S_BotAlert', 0.4, 12], step: ['S_Step', 0.35, 0], reload: ['S_Reload', 0.6, 0],
  pickup: ['S_Pickup', 0.5, 0], lesson: ['S_Lesson', 0.4, 0], learned: ['S_Unlock', 0.6, 0], token: ['S_Token', 0.5, 0], unlocked: ['S_Unlock', 0.6, 0], coin: ['S_Unlock', 0.7, 0], secured: ['S_Win', 0.7, 0],
  rewind: ['S_Rewind', 0.7, 0], torchOn: ['S_TorchOn', 0.6, 0], torchOff: ['S_TorchOff', 0.5, 0], torchLow: ['S_TorchLow', 0.5, 0], dropped: ['S_Drop', 0.5, 0], no: ['S_No', 0.5, 0], crash: ['S_Crash', 0.8, 14], skid: ['S_Skid', 0.35, 0], door: ['S_Door', 0.6, 7], slash: ['S_Slash', 0.7, 7], horn: ['S_Horn', 0.6, 14], cash: ['S_Cash', 0.5, 0], coins: ['S_Coins', 0.5, 0], bell: ['S_Bell', 0.35, 0], bag: ['S_Bag', 0.5, 0], eat: ['S_Eat', 0.6, 0], bandage: ['S_Bandage', 0.6, 0], pills: ['S_Pills', 0.6, 0], pour: ['S_Pour', 0.6, 0], beep: ['S_Beep', 0.8, 1e4], paper: ['S_Paper', 0.6, 0], hurt: ['S_HitCoat', 0.5, 0], empty: ['S_Empty', 0.45, 0], select: ['S_Select', 0.35, 0], wanted: ['S_Alarm', 0.35, 0], arrested: ['S_Cuffs', 0.7, 0], shopDoor: ['S_Slide', 0.4, 6], clothes: ['S_Cloth', 0.5, 0], ringCloses: ['S_RingWarn', 0.7, 0], errand: ['S_Lesson', 0.35, 0], errandWon: ['S_Win', 0.45, 0], drink: ['S_Drink', 0.5, 0], click: ['S_UIPick', 0.35, 0]};

export class Sound {
  constructor() { this.volume = 0.8; this.musicVolume = 1; this.context = null; this.beat = 0; this.lit = null; this.voices = new Map(); this.files = new Map(); this.loops = new Map(); this.lastTake = {}; this.nextCall = [0, 0, 0]; this.nextOf = {}; this.lastOf = {}; this.glow = 0; this.asked = new Map(); this.stays = false; }
  /** Browsers allow sound only after a click or a key. */
  /** Loads everything at the first click. The world sounds only while somebody plays. */
  start(play = false) {
    if (!this.context) {
      const Context = window.AudioContext || window.webkitAudioContext;
      if (!Context) return;
      const c = this.context = new Context(), limit = c.createDynamicsCompressor();
      this.out = c.createGain();
      this.soft = c.createBiquadFilter(); // the world sounds dull in torch light
      this.soft.type = 'lowpass';
      this.soft.frequency.value = 18000;
      this.out.connect(limit).connect(c.destination);
      this.soft.connect(this.out);
      this.music = c.createGain();
      this.music.gain.value = this.musicVolume;
      this.music.connect(this.soft);
      this.noise = c.createBuffer(1, c.sampleRate, c.sampleRate);
      const d = this.noise.getChannelData(0);
      for (let k = 0; k < d.length; ++k) d[k] = Math.random() * 2 - 1;
      this.setVolume(this.volume);
      this.next = c.currentTime + 0.2;
      this.load();
    }
    if (play || this.stays) this.context.resume().catch(() => {}); else this.pause();
  }
  /** A recording that only some places need: music of the shops, what people say. Fetched once, when it is asked for. */
  want(name) {
    if (!this.context) return Promise.resolve();
    if (this.files.has(name)) return Promise.resolve();
    if (!this.asked.has(name)) this.asked.set(name, fetch(new URL(`sound/${name}.mp3`, import.meta.url)).then(r => r.ok ? r.arrayBuffer() : Promise.reject(new Error(r.status)))
      .then(b => this.context.decodeAudioData(b)).then(b => { this.files.set(name, b); }).catch(() => {}));
    return this.asked.get(name);
  }
  /** One of the recordings of the people, at the ear; quiet() ends it. */
  tell(name) { this.quiet(); return this.says(name, {x: 1, y: 0}, {x: 0, y: 0, yaw: 0}); }
  quiet() { this.lastSaid = null; if (this.person) { this.person.onended = null; this.person.stop(); this.person = null; } }
  /** Somebody next to the player speaks; whoever spoke before stops. */
  async says(name, at, ear) {
    const c = this.context;
    if (!c || c.state !== 'running') return;
    const asked = c.currentTime, turn = this.lastSaid = {};
    await this.want(name);
    const buffer = this.files.get(name), to = buffer && this.lastSaid === turn && c.currentTime < asked + 2 && this.place(at, ear, 1.1, 8);
    if (!to) return;
    if (this.person) { this.person.onended = null; this.person.stop(); }
    const s = this.person = c.createBufferSource();
    s.buffer = buffer;
    s.playbackRate.value = 1 - 0.3 * this.glow;
    s.connect(to);
    s.onended = () => { if (this.person === s) this.person = null; };
    s.start();
    this.nextCall.fill(c.currentTime + buffer.duration + 0.4);
  }
  /** A musician in the street, or null: heard from where they stand. */
  busker(at, ear, song = 'M_Busker') {
    const c = this.context;
    if (!c || c.state !== 'running' || (!at && !this.guitar)) return;
    if (at) this.want(song);
    if (this.guitar && this.guitar.song !== song && this.files.has(song)) { this.guitar.loop.gain.setTargetAtTime(0, c.currentTime, 0.5); this.guitar = null; }
    if (!this.guitar && this.files.has(song)) {
      const way = c.createStereoPanner ? c.createStereoPanner() : c.createGain();
      way.connect(this.soft);
      this.guitar = {way, song, loop: this.alone(song, way)};
    }
    if (!this.guitar) return;
    const dx = at ? at.x - ear.x : 0, dy = at ? at.y - ear.y : 0, d = Math.hypot(dx, dy);
    this.guitar.loop.gain.setTargetAtTime(at ? 0.55 * Math.max(0, 1 / (1 + (d / 9) ** 2) - 0.03) : 0, c.currentTime, 0.15);
    this.guitar.loop.rate.setTargetAtTime(1 - 0.38 * this.glow, c.currentTime, 0.1);
    if (at && this.guitar.way.pan) this.guitar.way.pan.setTargetAtTime(d > 1 ? Math.max(-0.8, Math.min(0.8, (-dx * Math.sin(ear.yaw) + dy * Math.cos(ear.yaw)) / d)) : 0, c.currentTime, 0.1);
  }
  /** A recording that goes on beside the one of the same name in the music. */
  alone(name, to) {
    const c = this.context, s = c.createBufferSource(), g = c.createGain();
    s.buffer = this.files.get(name);
    s.loop = true;
    g.gain.value = 0;
    s.connect(g).connect(to);
    s.start();
    this.loops.set(name + ' alone', {gain: g.gain, rate: s.playbackRate});
    return this.loops.get(name + ' alone');
  }
  /** The bomb of a side job that can be heard, or null; far: metres. */
  ticking(at, ear, high) {
    const c = this.context;
    if (!c || c.state !== 'running' || (!at && !this.loops.has('S_Ticking'))) return;
    this.want('S_Ticking');
    const l = this.loop('S_Ticking', this.soft), d = at ? Math.hypot(at.x - ear.x, at.y - ear.y, 3 * high) : 1e9;
    if (!l) return;
    l.gain.setTargetAtTime(0.8 / (1 + (d / 7) ** 2), c.currentTime, 0.1);
    l.rate.setTargetAtTime(1 - 0.5 * this.glow, c.currentTime, 0.1);
  }
  /** The curtain of a camera opens and closes. */
  shutter() {
    const c = this.small;
    if (!c || !this.volume) return;
    if (this.files.has('S_Shutter')) {
      const s = c.createBufferSource(), g = c.createGain();
      s.buffer = this.files.get('S_Shutter');
      g.gain.value = 0.7 * this.volume ** 2;
      s.connect(g).connect(c.destination);
      s.start();
      return;
    }
    for (const [at, high, loud] of [[0.005, 3400, 1], [0.075, 2300, 0.8]]) {
      const n = Math.round(c.sampleRate * 0.035), b = c.createBuffer(1, n, c.sampleRate), d = b.getChannelData(0), s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain();
      for (let k = 0; k < n; ++k) d[k] = (Math.random() * 2 - 1) * Math.exp(-k / n * 6);
      s.buffer = b;
      f.type = 'bandpass'; f.frequency.value = high; f.Q.value = 1.1;
      g.gain.value = 0.5 * loud * this.volume ** 2;
      s.connect(f).connect(g).connect(c.destination);
      s.start(c.currentTime + at);
    }
  }
  /** The menus have a context of their own, so that a click does not wake the siren and the engine behind them. */
  click() {
    const Context = window.AudioContext || window.webkitAudioContext;
    if (!Context || !this.volume) return;
    const c = this.small ||= new Context(), t = c.currentTime + 0.002, o = c.createOscillator(), g = c.createGain();
    if (c.state === 'suspended') c.resume().catch(() => {});
    o.type = 'triangle';
    o.frequency.setValueAtTime(700, t);
    o.frequency.exponentialRampToValueAtTime(620, t + 0.05);
    g.gain.setValueAtTime(0.084 * this.volume ** 2, t);
    g.gain.exponentialRampToValueAtTime(0.0008, t + 0.05);
    o.connect(g).connect(c.destination);
    o.start(t);
    o.stop(t + 0.07);
  }
  /** A new run: nothing of the last one goes on. */
  silence() {
    this.hush();
    if (!this.context) return;
    const off = p => { p.cancelScheduledValues(0); p.value = 0; };
    for (const l of this.loops.values()) off(l.gain);
    if (this.engine) for (const g of [this.engine.loud, this.engine.wail, this.engine.hum]) off(g.gain);
  }
  pause() { if (this.context) this.context.suspend().catch(() => {}); }
  setMusic(v) { this.musicVolume = v; if (this.music) { this.music.gain.cancelScheduledValues(0); this.music.gain.value = v; } }
  setVolume(v) { this.volume = v; if (this.out) this.out.gain.value = v * v; }

  /** The short sounds first, the music last. */
  async load() {
    for (const name of FILES) {
      try {
        const r = await fetch(new URL(`sound/${name}.mp3`, import.meta.url));
        if (r.ok) this.files.set(name, await this.context.decodeAudioData(await r.arrayBuffer()));
      } catch { /* the calculated sound stays */ }
    }
    // Pain cannot wait for a file.
    for (let k = 1; k <= CALLS.H_Hurt[0]; ++k) this.want((this.man ? 'HM_Hurt' : 'H_Hurt') + k);
  }
  /** One of the takes of a sound, never the same twice in a row. */
  take(name) {
    const count = TAKES[name];
    if (!count) return this.files.get(name);
    const k = this.lastTake[name] = ((this.lastTake[name] || 0) + 1 + Math.floor(Math.random() * (count - 1))) % count;
    return this.files.get(k ? name + (k + 1) : name) || this.files.get(name);
  }
  /** Plays a recording once; false when there is none. */
  play(name, to, rate = 1, wait = 0) {
    const buffer = this.take(name);
    if (!buffer) return false;
    if (!to) return true; // too far away
    const s = this.context.createBufferSource();
    s.buffer = buffer;
    s.playbackRate.value = rate * (0.96 + Math.random() * 0.08);
    s.connect(to);
    s.start(wait ? this.context.currentTime + wait : 0);
    return true;
  }
  /** A recording that goes on: its volume and speed, or null when there is none. */
  loop(name, to, when = 0) {
    let l = this.loops.get(name);
    if (!l && this.files.has(name)) {
      const c = this.context, s = c.createBufferSource(), g = c.createGain();
      s.buffer = this.files.get(name);
      s.loop = true;
      g.gain.value = 0;
      s.connect(g).connect(to);
      s.start(when);
      this.loops.set(name, l = {gain: g.gain, rate: s.playbackRate});
    }
    return l || null;
  }
  /** Somebody calls out, or the player (at: null). Machines, people and police one at a time; zombies and the player beside them. Never over the radio, slower in torch light. */
  async call(group, at, ear, pitch = 1) {
    // Machines with a pistol have the voice of the player.
    if (this.man && group.startsWith('B_')) group = 'BM' + group.slice(1);
    if (!CALLS[group]) return;
    const c = this.context, now = c.currentTime, [count, gap, channel] = CALLS[group];
    if (this.voice || now < this.nextCall[channel] || now < (this.nextOf[group] || 0) || (at && Math.hypot(at.x - ear.x, at.y - ear.y) > VOICES.ears)) return;
    const k = this.lastOf[group] = ((this.lastOf[group] ?? Math.floor(Math.random() * count)) + 1 + Math.floor(Math.random() * Math.max(1, count - 1))) % count, name = group + (k + 1);
    // Each is fetched when it is heard for the first time. What comes too late is not said.
    this.nextCall[channel] = now + 1.2;
    await this.want(name);
    const buffer = this.files.get(name), rate = pitch * (1 - 0.3 * this.glow);
    if (!buffer || this.voice || c.currentTime > now + 1.2) return;
    this.play(name, this.place(at, ear, at ? 0.9 : 0.6, 12), rate);
    this.nextCall[channel] = c.currentTime + buffer.duration / rate + 0.4;
    this.nextOf[group] = now + gap;
  }
  /** What can be heard around the player: {recording: loudness}. What is not named fades out. */
  air(levels) {
    const c = this.context;
    if (!c || c.state !== 'running') return;
    for (const name of AIRS) {
      const loud = levels[name] || 0;
      if (loud) this.want(name);
      const l = loud ? this.loop(name, this.soft) : this.loops.get(name);
      if (l) l.gain.setTargetAtTime(loud, c.currentTime, name.startsWith('S_') ? 0.15 : 0.5);
    }
  }
  /** Something far away, from any side: thunder, a horn, a bell. */
  far(name) {
    const c = this.context;
    if (!c || c.state !== 'running') return;
    this.want(name).then(() => {
      if (!this.files.has(name) || c.state !== 'running') return;
      const g = c.createGain(), way = c.createStereoPanner ? c.createStereoPanner() : c.createGain();
      g.gain.value = 0.22 + 0.16 * Math.random();
      if (way.pan) way.pan.value = Math.random() * 1.4 - 0.7;
      g.connect(way).connect(this.soft);
      this.play(name, g);
    });
  }
  /** The theme of the title. An element of its own: the world sounds only while somebody plays. */
  title(on) {
    if (on && !this.theme) { this.theme = new Audio(new URL('sound/M_Title.mp3', import.meta.url).href); this.theme.loop = true; }
    if (!this.theme) return;
    this.theme.volume = Math.min(1, 0.4 * this.musicVolume * this.volume ** 2);
    if (on) { if (this.theme.paused) this.theme.play().catch(() => {}); } else if (!this.theme.paused) { this.theme.pause(); this.theme.currentTime = 0; }
  }

  /** Loads a radio line ahead of time. Without the file the line is only a subtitle. */
  loadVoice(id) {
    if (!this.context || this.voices.has(id)) return;
    const v = {buffer: null, done: false};
    this.voices.set(id, v);
    fetch(new URL(`voice/${id}.mp3`, import.meta.url)).then(r => r.ok ? r.arrayBuffer() : Promise.reject(new Error(r.status)))
      .then(b => this.context.decodeAudioData(b)).then(b => { v.buffer = b; }).catch(() => {}).finally(() => { v.done = true; });
  }
  voiceReady(id) { const v = this.voices.get(id); return !v || v.done; }
  /** Speaks a radio line and returns its length in seconds, 0 without a recording. */
  speak(id) {
    this.hush();
    const v = this.voices.get(id);
    if (!v || !v.buffer) return 0;
    const s = this.voice = this.context.createBufferSource();
    s.buffer = v.buffer;
    s.connect(this.out); // not dulled by the torch: the radio is in the ear
    s.onended = () => { if (this.voice === s) this.hush(); };
    this.music.gain.setTargetAtTime(this.musicVolume * 0.45, this.context.currentTime, 0.1);
    s.start();
    return v.buffer.duration;
  }
  hush() {
    if (!this.voice) return;
    const s = this.voice;
    this.voice = null;
    s.onended = null;
    s.stop();
    s.disconnect();
    this.music.gain.setTargetAtTime(this.musicVolume, this.context.currentTime, 0.3);
  }

  /** Where a sound comes from: volume by distance, left or right by the view. */
  place(at, ear, gain, reach) {
    const c = this.context, g = c.createGain();
    let level = gain, pan = 0;
    if (at && ear) {
      const dx = at.x - ear.x, dy = at.y - ear.y, d = Math.hypot(dx, dy);
      level *= 1 / (1 + (d / reach) ** 2);
      pan = d > 0.5 ? Math.max(-0.8, Math.min(0.8, (-dx * Math.sin(ear.yaw) + dy * Math.cos(ear.yaw)) / d)) : 0;
    }
    if (level < 0.004) return null;
    g.gain.value = level;
    if (pan && c.createStereoPanner) { const p = c.createStereoPanner(); p.pan.value = pan; g.connect(p).connect(this.soft); } else g.connect(this.soft);
    return g;
  }
  hiss(to, when, length, gain, type, from, end = from, q = 0.8) {
    if (!to) return;
    const c = this.context, s = c.createBufferSource(), f = c.createBiquadFilter(), g = c.createGain();
    s.buffer = this.noise;
    s.loop = true;
    f.type = type; f.Q.value = q;
    f.frequency.setValueAtTime(from, when);
    f.frequency.exponentialRampToValueAtTime(Math.max(20, end), when + length);
    g.gain.setValueAtTime(gain, when);
    g.gain.exponentialRampToValueAtTime(0.0008, when + length);
    s.connect(f).connect(g).connect(to);
    s.start(when, Math.random() * 0.9);
    s.stop(when + length + 0.02);
  }
  tone(to, when, length, gain, from, end = from, type = 'sine', attack = 0.004) {
    if (!to) return;
    const c = this.context, o = c.createOscillator(), g = c.createGain();
    o.type = type;
    o.frequency.setValueAtTime(from, when);
    o.frequency.exponentialRampToValueAtTime(Math.max(20, end), when + length);
    g.gain.setValueAtTime(0.0008, when);
    g.gain.exponentialRampToValueAtTime(gain, when + attack);
    g.gain.exponentialRampToValueAtTime(0.0008, when + length);
    o.connect(g).connect(to);
    o.start(when);
    o.stop(when + length + 0.02);
  }

  event(e, ear) {
    const c = this.context;
    if (!c || c.state !== 'running') return;
    const t = c.currentTime + 0.002, own = (gain = 1) => this.place(null, null, gain, 1);
    if (e.type === 'call') { this.call(e.own ? (this.man ? 'HM_' : 'H_') + e.group : e.group, e.own ? null : e, ear, e.pitch); return; }
    if (e.voice && e.type === 'alert') this.call(e.voice + 'Seen', e, ear, e.pitch);
    if (e.voice && e.type === 'down') this.call(e.voice + 'Down', e, ear, e.pitch);
    // Zombies and people are no machines: no beeps and no iron.
    if ((e.zombie || e.person) && e.type === 'alert') return;
    if ((e.zombie || e.person) && e.type === 'down' && this.play('S_Thud', this.place(e, ear, 0.5, 8))) return;
    if (e.zombie && e.type === 'slash' && this.play('S_Claw', this.place(e, ear, 0.8, 7))) return;
    if (e.type === 'hurt' && e.burns) return; // the edge of the ring has a sound that goes on
    if (e.type === 'hurt') { if (e.dead) this.nextCall[2] = 0; this.call((this.man ? 'HM_' : 'H_') + (e.dead ? 'Down' : 'Hurt'), null, ear); }
    const matter = e.material !== undefined ? MATTER[e.material] : '';
    // Now and then a bullet glances off iron or thick glass.
    if (e.type === 'impact' && (matter === 'Metal' || matter === 'Glass' || (e.machine && !e.coat)) && Math.random() < SHOUTS.glance && t > (this.glanced || 0)) { this.glanced = t + 0.25; this.play('S_Ricochet', this.place(e, ear, 0.3, 8)); }
    if (e.type === 'whizz') { if (t > (this.whizzed || 0)) { this.whizzed = t + 0.14; this.play('S_Whizz', this.place(e, ear, 0.5, 8)); } return; }
    if (e.type === 'shot' && e.own && e.weapon < 4 && e.hard && t > (this.shell || 0)) { this.shell = t + 0.14; this.play(e.weapon === 2 ? 'S_ShellShot' : 'S_Shell', own(0.13), 1, e.weapon === 2 ? 0.75 : 0.45); }
    if (e.type === 'reload' && this.play(RELOADS[e.weapon || 0], this.place(e.far ? e : null, ear, e.far ? 0.4 : 0.6, 6))) return;
    if (e.type === 'reload' && e.far) return;
    if (e.type === 'tread') { this.play(e.step, this.place(e, ear, 0.75 * e.loud, 6)); return; }
    // The wind in the ears of somebody who falls, until they are down.
    if (e.type === 'rush' && this.files.has('S_Fall')) {
      const s = c.createBufferSource(), g = this.wind = own(0.01);
      s.buffer = this.files.get('S_Fall');
      s.connect(g);
      g.gain.setValueAtTime(0.01, t);
      g.gain.exponentialRampToValueAtTime(0.6, t + 0.15);
      s.start();
      return;
    }
    if (e.type === 'land' && this.wind) { this.wind.gain.cancelScheduledValues(0); this.wind.gain.setTargetAtTime(0, t, 0.03); this.wind = null; }
    if (e.type === 'land' && e.hurts) this.play('S_LandHard', own(0.6));
    if (e.type === 'jump' || e.type === 'land') { this.play(e.type === 'jump' ? 'S_Jump' : 'S_Land', own(e.type === 'jump' ? 0.22 : 0.34)); return; }
    // Something in a room breaks, and somebody comes down from a window.
    if (e.type === 'rage') { this.play(e.zombie ? 'S_Claw' : 'S_HitCoat', this.place(e, ear, 0.5, 7)); if (!e.glass) { this.play('S_Thud', this.place(e, ear, 0.5, 9), 0.85 + Math.random() * 0.3); this.play('S_Smash', this.place(e, ear, 0.6, 9)); } return; }
    // The special kinds (kinds.mjs): the same sounds as in the Windows edition.
    if (e.type === 'beam') { this.play('S_Scope', this.place(e, ear, 0.9, 25), 0.9); return; }
    if (e.type === 'throw' && e.far) { this.play('S_Throw', this.place(e, ear, 0.9, 12)); return; }
    if (e.type === 'shield') { this.play(e.broken ? 'S_CrumbleMetal' : 'S_Steel', this.place(e, ear, 0.8, 10), 0.92 + Math.random() * 0.16); return; }
    if (e.type === 'heal') { this.play('S_Beep', this.place(e, ear, 0.4, 7), 1.3); return; }
    if (e.type === 'scream') { this.play('S_Siren', this.place(e, ear, 0.35, 25), 1.9); this.call(e.voice + 'Seen', e, ear, 1.35); return; }
    if (e.type === 'spit' || e.type === 'splash') { this.play('S_Wet', this.place(e, ear, 0.8, 8), e.type === 'spit' ? 1.6 : 1.25); return; }
    if (e.type === 'burst') { this.play('S_Blast', this.place(e, ear, 0.45, 20), 1.35); this.play('S_Wet', this.place(e, ear, 1, 12), 0.7); return; }
    if (e.type === 'thud') { this.play('S_Thud', this.place(e, ear, 0.4 + 0.4 * e.hard, 8), 1.1); return; }
    if (e.type === 'drive') { this.play(this.files.has(STARTS[e.motor || 0]) ? STARTS[e.motor || 0] : 'S_CarStart', this.place(e, ear, 0.45, 9), 1, e.open ? 0.1 : 0.7); if (e.open || this.play('S_CarDoor', this.place(e, ear, 0.6, 7))) return; e = {...e, type: 'door'}; }
    if (e.type === 'air') { this.play('S_AirBrake', this.place(e, ear, 0.3, 9)); return; }
    if (e.type === 'horn' && (e.truck || e.bike) && this.play(e.truck ? 'S_HornTruck' : 'S_HornBike', this.place(e, ear, 0.45, 16))) return;
    if (e.type === 'impact' && matter && this.play('S_Hit' + matter, this.place(e, ear, 0.34, 6))) return;
    if (e.type === 'crack' && (this.play('S_Crack' + matter, this.place(e, ear, 0.5, 8)) || this.play('S_Crack', this.place(e, ear, 0.5, 8)))) return;
    if (e.type === 'crumble' && (this.play('S_Crumble' + matter, this.place(e, ear, 0.8, 12)) || this.play('S_Crumble', this.place(e, ear, 0.8, 12)))) return;
    if (e.type === 'impact' && this.play(e.wood ? 'S_HitWood' : e.coat ? 'S_HitCoat' : e.machine ? 'S_HitBot' : 'S_HitWall', this.place(e, ear, 0.34, 6))) return;
    if (e.type === 'crawl') { this.play('S_Cloth', own(e.loud), e.down ? 0.8 : 1.15 + 0.2 * Math.random()); if (e.ground) this.play(e.ground, own(0.4 * e.loud), 0.8); return; }
    if (e.type === 'step' && e.ground && this.play(e.ground, own(0.35 * e.loud))) return;
    if (e.type === 'royale' && this.play(e.place === 1 ? 'S_Champion' : 'S_Lose', own(0.7))) return;
    if (e.type === 'errandLost' && this.play(e.froze ? 'S_Freeze' : 'S_Lose', own(e.froze ? 0.8 : 0.45))) return;
    if (e.type === 'shot' && e.weapon === 6 && e.own && e.left) this.play('S_Bolt', own(0.6), 1, 0.5); // loading the next magazine has its own
    if (e.type === 'shot' && this.play(SHOTS[e.weapon], this.place(e.own ? null : e, ear, e.weapon === 2 || e.weapon === 6 ? 0.75 : 0.55, 9))) return;
    const r = RECORDED[e.type];
    if (r && this.play(r[0], this.place(r[2] ? e : null, ear, r[1] * (e.loud || e.hard || 1), r[2] || 1))) return;
    switch (e.type) {
      case 'shot': {
        const [low, length, crack, gain] = [[150, 0.16, 3200, 0.5], [190, 0.10, 4200, 0.34], [90, 0.34, 2100, 0.8], [120, 0.22, 3000, 0.6], [300, 0.06, 900, 0.12], [110, 0.5, 2600, 0.7]][e.weapon] || [150, 0.1, 3000, 0.4], to = this.place(e.own ? null : e, ear, gain, 9);
        this.hiss(to, t, length, 0.9, 'lowpass', crack, 260);
        this.hiss(to, t, 0.03, 0.7, 'highpass', 2600, 1800);
        this.tone(to, t, length * 0.8, 0.9, low, low * 0.35);
        this.hiss(to, t + 0.05, length * 3.2, 0.16, 'bandpass', 900, 280);
        break;
      }
      case 'impact': this.tone(this.place(e, ear, 0.16, 6), t, 0.06, 0.8, e.machine ? 1900 + Math.random() * 900 : 900, 500, 'triangle'); this.hiss(this.place(e, ear, 0.14, 6), t, 0.07, 0.8, 'bandpass', 2400, 900); break;
      case 'hit': this.tone(own(0.14), t, e.killed ? 0.16 : 0.05, 0.8, e.killed ? 720 : 1500, e.killed ? 1450 : 1500, 'square'); break;
      case 'down': { const to = this.place(e, ear, 0.6, 11); this.tone(to, t, 0.7, 0.6, 420, 38, 'sawtooth'); this.hiss(to, t, 0.5, 0.6, 'bandpass', 2600, 300); this.tone(to, t + 0.22, 0.2, 0.9, 90, 40); break; }
      case 'sentHome': this.hiss(this.place(e, ear, 0.4, 9), t, 0.5, 0.6, 'bandpass', 500, 5200, 2); break;
      case 'slash': this.hiss(this.place(e, ear, 0.6, 7), t, 0.16, 0.8, 'bandpass', 1600, 5200, 2); break;
      case 'hurt': this.tone(own(0.5), t, 0.18, 0.8, 130, 60); this.hiss(own(0.3), t, 0.12, 0.7, 'lowpass', 900, 200); break;
      case 'alert': { const to = this.place(e, ear, 0.34, 12); this.tone(to, t, 0.11, 0.6, 620, 640, 'square'); this.tone(to, t + 0.13, 0.17, 0.6, 930, 900, 'square'); break; }
      case 'step': this.hiss(own(0.16 * e.loud), t, 0.07, 0.8, 'lowpass', 700 + Math.random() * 300, 180); this.tone(own(0.12 * e.loud), t, 0.06, 0.8, 95, 55); break;
      case 'reload': for (const [d, f] of [[0.08, 1900], [0.42, 1300], [0.9, 2300]]) { this.hiss(own(0.2), t + d, 0.05, 0.8, 'bandpass', f, f * 0.7, 3); this.tone(own(0.1), t + d, 0.04, 0.7, f * 0.5, f * 0.3, 'square'); } break;
      case 'blast': { const to = this.place(e, ear, 1.2, 30); this.hiss(to, t, 0.9, 1, 'lowpass', 1500, 90); this.hiss(to, t, 0.05, 0.8, 'highpass', 2200, 900); this.tone(to, t, 0.7, 1, 74, 26); this.hiss(to, t + 0.2, 1.6, 0.2, 'bandpass', 700, 200); break; }
      case 'crack': this.hiss(this.place(e, ear, 0.4, 8), t, 0.12, 0.9, 'bandpass', matter === 'Hedge' ? 3600 : 1900, 600); this.tone(this.place(e, ear, 0.3, 8), t, 0.09, 0.8, matter === 'Metal' ? 640 : 150, 60, 'triangle'); break;
      case 'crumble': { // it breaks, falls and rolls
        const to = this.place(e, ear, 0.75, 12), [high, low] = {Hedge: [4200, 900], Metal: [2600, 500], Glass: [5200, 1200]}[matter] || [1300, 180];
        this.hiss(to, t, 0.3, 0.9, 'lowpass', high, low);
        this.tone(to, t + 0.05, 0.3, 0.8, matter === 'Metal' ? 210 : 88, 38, matter === 'Metal' ? 'sawtooth' : 'sine');
        for (let k = 0; k < 6; ++k) this.hiss(to, t + 0.2 + k * 0.09 + Math.random() * 0.07, 0.06, 0.45 - k * 0.05, 'bandpass', high * (0.5 + Math.random() * 0.7), low, 3);
        break;
      }
      case 'knock': this.tone(this.place(e, ear, 0.3 * e.loud, 7), t, 0.05, 0.8, 1500, 900, 'triangle'); break;
      case 'glass': for (const [d, f] of [[0, 5200], [0.05, 6900], [0.12, 4300], [0.2, 7600]]) this.hiss(this.place(e, ear, 0.3, 10), t + d, 0.09, 0.7, 'bandpass', f, f * 0.7, 6); break;
      case 'select': this.hiss(own(0.2), t, 0.06, 0.8, 'bandpass', 2000, 1200, 3); break;
      case 'empty': this.tone(own(0.16), t, 0.05, 0.8, 320, 240, 'square'); break;
      case 'cash': case 'coins': this.tone(own(0.16), t, 0.08, 0.7, 1760, 1760, 'triangle'); this.tone(own(0.16), t + 0.08, 0.2, 0.7, 2350, 2350, 'triangle'); break;
      case 'pickup': this.tone(own(0.2), t, 0.09, 0.7, 660, 700, 'triangle'); this.tone(own(0.2), t + 0.07, 0.14, 0.7, 990, 1000, 'triangle'); break;
      case 'lesson': this.tone(own(0.16), t, 0.2, 0.7, 880, 880, 'triangle'); break;
      case 'token': this.chord([523, 784, 1047], 0.09); break;
      case 'unlocked': this.hiss(own(0.4), t, 0.1, 0.8, 'bandpass', 1500, 700, 3); this.chord([392, 523, 784, 1047], 0.1); break;
      case 'coin': this.chord([523, 659, 784, 1047, 1319], 0.07); this.tone(own(0.35), t + 0.5, 1.3, 0.6, 98, 92, 'sawtooth', 0.2); break;
      case 'secured': this.chord([392, 523, 659, 784, 1047, 1319], 0.12, 1.4); break;
      case 'rewind': this.hiss(own(0.5), t, 1.5, 0.5, 'bandpass', 5200, 220, 2); this.tone(own(0.3), t, 1.6, 0.6, 900, 70, 'sawtooth'); break;
      case 'torchOn': this.hiss(own(0.5), t, 0.5, 0.6, 'bandpass', 300, 2600, 1.4); this.tone(own(0.4), t, 0.7, 0.6, 320, 90); break;
      case 'torchOff': this.hiss(own(0.3), t, 0.4, 0.5, 'bandpass', 1800, 300, 1.4); this.tone(own(0.25), t, 0.4, 0.5, 110, 260); break;
      case 'crash': { const to = this.place(e, ear, 0.75 * e.hard, 14); this.hiss(to, t, 0.35, 0.9, 'lowpass', 2600, 200); this.tone(to, t, 0.22, 0.9, 120, 45); this.hiss(to, t + 0.04, 0.3, 0.35, 'bandpass', 4200, 2600, 2); break; }
      case 'shopDoor': this.hiss(this.place(e, ear, 0.3, 6), t, 0.22, 0.35, 'lowpass', 1400, 500); this.tone(this.place(e, ear, 0.16, 7), t + 0.05, 0.35, 0.5, 1320, 1310); this.tone(this.place(e, ear, 0.12, 7), t + 0.17, 0.45, 0.5, 990, 985); break;
      case 'door': this.hiss(this.place(e, ear, 0.4, 7), t, 0.09, 0.9, 'lowpass', 900, 160); this.tone(this.place(e, ear, 0.4, 7), t + 0.02, 0.1, 0.8, 110, 60); break;
      case 'horn': { const to = this.place(e, ear, 0.3, 14); this.tone(to, t, 0.4, 0.5, 420, 420, 'square'); this.tone(to, t, 0.4, 0.5, 510, 510, 'square'); break; }
      case 'skid': this.hiss(own(0.22), t, 0.55, 0.8, 'bandpass', 1700, 1250, 6); this.hiss(own(0.14), t, 0.5, 0.8, 'bandpass', 2500, 1900, 7); break;
      case 'wanted': for (let k = 0; k < e.level; ++k) { this.tone(own(0.2), t + k * 0.2, 0.09, 0.7, 880, 880, 'square'); this.tone(own(0.2), t + k * 0.2 + 0.09, 0.09, 0.7, 660, 660, 'square'); } break;
      case 'arrested': this.hiss(own(0.35), t, 0.05, 0.8, 'bandpass', 3200, 2200, 4); this.hiss(own(0.35), t + 0.16, 0.05, 0.8, 'bandpass', 3400, 2300, 4); this.chord([392, 330, 262], 0.16); break;
    }
  }
  chord(notes, gap, length = 0.7) {
    const t = this.context.currentTime + 0.002;
    notes.forEach((f, k) => { this.tone(this.place(null, null, 0.2, 1), t + k * gap, length, 0.7, f, f, 'triangle'); this.tone(this.place(null, null, 0.07, 1), t + k * gap, length * 0.6, 0.7, f * 2.01); });
  }

  /** Sounds that go on: the own engine, the nearest siren and the hum of the city. car: the own one; siren: {x, y} or null. */
  streets(car, siren, city, ear) {
    const c = this.context;
    if (!c || c.state !== 'running') return;
    if (!this.engine) {
      const gain = (to = this.soft) => { const g = c.createGain(); g.gain.value = 0; g.connect(to); return g; }, osc = (type, to) => { const o = c.createOscillator(); o.type = type; o.connect(to); o.start(); return o; };
      const loud = gain(), muffle = c.createBiquadFilter(), wail = gain(), way = c.createStereoPanner ? c.createStereoPanner() : c.createGain(), hum = gain(), low = c.createBiquadFilter(), air = c.createBufferSource();
      muffle.type = low.type = 'lowpass'; muffle.Q.value = 2; low.frequency.value = 260;
      const level = gain(way);
      muffle.connect(loud); way.connect(wail);
      air.buffer = this.noise; air.loop = true; air.connect(low).connect(hum); air.start();
      this.engine = {loud, muffle, a: osc('sawtooth', muffle), b: osc('square', muffle), wail, way, level, s: osc('triangle', level), hum};
    }
    // Every kind of engine has its own recording; the others are silent.
    const kind = car ? car.kind : null, mine = kind && this.files.has(MOTORS[kind.motor]) ? MOTORS[kind.motor] : 'S_Engine';
    for (const name of MOTORS) if (name !== mine && this.loops.has(name)) this.loops.get(name).gain.setTargetAtTime(0, c.currentTime, 0.08);
    const motor = this.loop(mine, this.soft), horn = this.loop('S_Siren', this.engine.way), town = this.files.has('A_City');
    const t = c.currentTime, e = this.engine, kmh = car ? car.fast * 3.6 : 0, gear = kind && kind.motor === 2 ? 22 : 40, pitch = (kind && kind.motor === 3 ? 0.6 + Math.min(kmh / 90, 1.1) : 0.7 + Math.min(kmh, gear * 3.99) / gear % 1 * 0.65 + Math.min(kmh / 400, 0.4)) * (kind ? kind.pitch : 1), to = (p, v, s = 0.05) => p.setTargetAtTime(v, t, s);
    const push = car ? 0.11 + 0.09 * Math.abs(car.throttle) : 0;
    to(e.loud.gain, motor ? 0 : push, 0.08);
    if (motor) { to(motor.gain, push * 2.2, 0.08); to(motor.rate, pitch); }
    if (horn) { to(horn.gain, siren ? 2.6 : 0, 0.1); to(e.level.gain, 0); } else to(e.level.gain, 1);
    to(e.a.frequency, 52 * pitch); to(e.b.frequency, 26.4 * pitch); to(e.muffle.frequency, 240 + 420 * pitch * (0.5 + Math.abs(car ? car.throttle : 0)));
    to(e.hum.gain, town ? 0 : city * 0.10, 0.5);
    const dx = siren ? siren.x - ear.x : 0, dy = siren ? siren.y - ear.y : 0, d = Math.hypot(dx, dy);
    to(e.wail.gain, siren ? 0.10 / (1 + (d / 28) ** 2) : 0, 0.1);
    if (siren && e.way.pan) to(e.way.pan, d > 1 ? Math.max(-0.8, Math.min(0.8, (-dx * Math.sin(ear.yaw) + dy * Math.cos(ear.yaw)) / d)) : 0);
    to(e.s.frequency, 980 + 380 * Math.sin(t * 2 * Math.PI / (d < 30 ? 0.36 : 2.6)), 0.03);
  }

  /** The clock in the walls: a tick, and a bass that comes when machines hunt. heat 0 to 1, glow of the torch 0 to 1. track: city, vault, chase or escape. */
  /** still: the city of the mode ZOMBIES has its own music. place: the piece of the shop the player is in, of the battle royale, or of a hunt in the city. */
  update(heat, glow, hurry, track = 'city', still = false, place = '') {
    const c = this.context;
    if (!c || c.state !== 'running') return;
    this.soft.frequency.setTargetAtTime(18000 - 16600 * glow, c.currentTime, 0.06);
    this.glow = glow;
    const quiet = this.loop('M_Still', this.music), calm = this.loop('M_City', this.music), pieces = Object.values(TOGETHER);
    if (calm && pieces.every(([name]) => this.files.has(name))) {
      const start = c.currentTime + 0.05, quick = track === 'chase' || track === 'escape';
      const set = (l, v) => { l.gain.setTargetAtTime(v, c.currentTime, quick ? 0.25 : 0.8); l.rate.setTargetAtTime((hurry ? 1.08 : 1) * (1 - 0.38 * glow), c.currentTime, 0.1); };
      if (SONG.includes(place)) { for (const name of SONG) this.want(name); if (SONG.every(name => this.files.has(name))) for (const name of SONG) this.loop(name, this.music, start); } else if (place) this.want(place);
      const here = track === 'city' && place && (!SONG.includes(place) || this.loops.has(place)) && this.loop(place, this.music);
      for (const [name, loud] of Object.entries(PLACES)) { const l = this.loops.get(name); if (l) set(l, here && name === place ? loud : 0); }
      set(calm, track === 'city' && !here && !(still && quiet) ? 0.32 : 0);
      if (quiet) set(quiet, track === 'city' && still && !here ? 0.4 : 0);
      for (const [key, [name, loud]] of Object.entries(TOGETHER)) set(this.loop(name, this.music, start), track === key ? loud : 0);
      this.next = c.currentTime;
      return;
    }
    if (this.next < c.currentTime - 1) this.next = c.currentTime;
    while (this.next < c.currentTime + 0.15) {
      const t = this.next, beat = this.beat++, step = beat % 16, tempo = (hurry ? 138 : 96 + 28 * heat) * (1 - 0.45 * glow), to = this.music;
      if (beat % 4 === 0) this.tone(to, t, 0.03, 0.035 + (hurry ? 0.06 : 0), beat % 8 ? 1500 : 2000, 1400, 'square');
      const bass = [55, 0, 0, 55, 0, 0, 65.4, 0, 55, 0, 0, 55, 0, 82.4, 73.4, 0][step];
      if (bass && heat > 0.05) this.tone(to, t, 0.24, 0.20 * heat, bass, bass * 0.98, 'sawtooth', 0.01);
      if (heat > 0.3 && step % 4 === 0) this.tone(to, t, 0.16, 0.34 * heat, 110, 42);
      if (heat > 0.5 && step % 2) this.hiss(to, t, 0.04, 0.05 * heat, 'highpass', 7000, 7000);
      if (step === 0) [110, 164.8, beat % 32 ? 196 : 220].forEach(f => this.tone(to, t, 240 / tempo, 0.022, f, f, 'triangle', 0.8));
      this.next += 15 / tempo;
    }
  }
}
