// Draws a Game with WebGL 2. No library and no picture files: every surface is calculated.
import {CELL, WALL_HEIGHT, Rng} from './rules.mjs';
import {APRON} from './walls.mjs';
import * as S from './shaders.mjs';
import {MESHES, Scene, GLOWS, frame, put, drawPlayer, drawMachine, drawCoin, drawCase, drawThing, drawTree} from './figures.mjs';

const unit = v => { const l = Math.hypot(...v); return v.map(x => x / l); };
const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
const SUN = unit([-0.42, -0.5, 0.76]);
const SHADOW = 2048, SHADOW_HALF = 34, SHADOW_DEEP = 70, NEAR = 0.08, FAR = 1100;
const KIND = {wall: 0, paving: 1, apron: 2, grass: 3, dark: 4, trim: 5, house: 6, plain: 7, street: 8};
const CHUNK = CELL * 8;

/** Quads of the maze and the city, sorted into chunks. */
class Builder {
  constructor() { this.chunks = new Map(); }
  quad(points, n, kind, color, place) {
    const key = place || `${Math.floor(points[0][0] / CHUNK)},${Math.floor(points[0][1] / CHUNK)}`;
    let c = this.chunks.get(key);
    if (!c) this.chunks.set(key, c = {pos: [], more: [], lo: [1e9, 1e9, 1e9], hi: [-1e9, -1e9, -1e9]});
    for (const p of points) {
      c.pos.push(...p);
      c.more.push(n[0], n[1], n[2], kind, ...color);
      for (let k = 0; k < 3; ++k) { c.lo[k] = Math.min(c.lo[k], p[k]); c.hi[k] = Math.max(c.hi[k], p[k]); }
    }
  }
  box(x0, y0, z0, x1, y1, z1, kind, color = [0, 0, 0, 0], place) {
    this.quad([[x0, y0, z1], [x1, y0, z1], [x1, y1, z1], [x0, y1, z1]], [0, 0, 1], kind, color, place);
    if (z0 > 0.5) this.quad([[x0, y0, z0], [x1, y0, z0], [x1, y1, z0], [x0, y1, z0]], [0, 0, -1], kind, color, place);
    for (const [x, s] of [[x0, -1], [x1, 1]]) this.quad([[x, y0, z0], [x, y1, z0], [x, y1, z1], [x, y0, z1]], [s, 0, 0], kind, color, place);
    for (const [y, s] of [[y0, -1], [y1, 1]]) this.quad([[x0, y, z0], [x1, y, z0], [x1, y, z1], [x0, y, z1]], [0, s, 0], kind, color, place);
  }
}

export class Renderer {
  constructor(canvas) {
    this.canvas = canvas;
    const gl = this.gl = canvas.getContext('webgl2', {antialias: false, alpha: false, depth: false, powerPreference: 'high-performance'});
    if (!gl) throw new Error('This browser or graphics card has no WebGL 2.');
    this.hdr = !!gl.getExtension('EXT_color_buffer_float') || !!gl.getExtension('EXT_color_buffer_half_float');
    this.scale = 1;
    this.slow = 0;
    this.frames = 0;
    this.calm = false;
    this.setup();
  }
  setup() {
    const gl = this.gl;
    this.programs = {
      world: this.program(S.WORLD_VS, S.WORLD_FS), thing: this.program(S.THING_VS, S.THING_FS), sky: this.program(S.FULL_VS, S.SKY_FS),
      shadowWorld: this.program(S.SHADOW_WORLD_VS, S.SHADOW_FS), shadowThing: this.program(S.SHADOW_THING_VS, S.SHADOW_FS),
      beam: this.program(S.SPRITE_VS, S.BEAM_FS), sign: this.program(S.SPRITE_VS, S.SIGN_FS),
      down: this.program(S.FULL_VS, S.DOWN_FS), up: this.program(S.FULL_VS, S.UP_FS), final: this.program(S.FULL_VS, S.FINAL_FS)
    };
    this.empty = gl.createVertexArray();
    this.scene = new Scene();
    this.trees = new Scene();
    this.batches = [this.scene, this.trees].map(() => this.makeBatches());
    this.noise = this.makeNoise();
    this.sign = this.makeSign('VAULT MAZE');
    this.mazeTexture = gl.createTexture();
    this.shadowMap = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, this.shadowMap);
    gl.texStorage2D(gl.TEXTURE_2D, 1, gl.DEPTH_COMPONENT24, SHADOW, SHADOW);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_COMPARE_MODE, gl.COMPARE_REF_TO_TEXTURE);
    this.sampling(gl.LINEAR, gl.CLAMP_TO_EDGE);
    this.shadowTarget = gl.createFramebuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.shadowTarget);
    gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.DEPTH_ATTACHMENT, gl.TEXTURE_2D, this.shadowMap, 0);
    gl.drawBuffers([gl.NONE]);
    gl.readBuffer(gl.NONE);
    this.sparks = [];
    this.tracers = [];
    this.flashes = [];
    this.world = null;
    this.maze = null;
    this.size = '';
  }
  program(vs, fs) {
    const gl = this.gl, p = gl.createProgram();
    for (const [type, text] of [[gl.VERTEX_SHADER, vs], [gl.FRAGMENT_SHADER, fs]]) {
      const s = gl.createShader(type);
      gl.shaderSource(s, text);
      gl.compileShader(s);
      gl.attachShader(p, s);
      p.parts = [...(p.parts || []), s];
    }
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS) && !gl.isContextLost()) throw new Error('Shader: ' + p.parts.map(s => gl.getShaderInfoLog(s)).join('\n') + gl.getProgramInfoLog(p));
    const u = {}, units = {uShadowMap: 0, uNoise: 1, uMaze: 2, uImage: 3, uBloom: 4};
    gl.useProgram(p);
    for (let k = 0, n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS) || 0; k < n; ++k) {
      const name = gl.getActiveUniform(p, k).name.replace('[0]', '');
      u[name] = gl.getUniformLocation(p, name);
      if (name in units) gl.uniform1i(u[name], units[name]);
    }
    return {p, u};
  }
  sampling(filter, wrap, min = filter) {
    const gl = this.gl;
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, min);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, filter);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, wrap);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, wrap);
  }
  bind(slot, texture) { const gl = this.gl; gl.activeTexture(gl.TEXTURE0 + slot); gl.bindTexture(gl.TEXTURE_2D, texture); }

  /** Seamless noise: clouds in red, grain in green, patches in blue. */
  makeNoise() {
    const gl = this.gl, n = 256, rng = new Rng(20261217), out = new Uint8Array(n * n * 4);
    const layer = (cells, octaves) => {
      const sum = new Float32Array(n * n);
      for (let o = 0, c = cells, a = 1; o < octaves && c <= n; ++o, c *= 2, a *= 0.5) {
        const grid = Float32Array.from({length: c * c}, () => rng.unit()), s = c / n;
        for (let y = 0; y < n; ++y) for (let x = 0; x < n; ++x) {
          const i = Math.floor(x * s), j = Math.floor(y * s), u = x * s - i, v = y * s - j, p = u * u * (3 - 2 * u), q = v * v * (3 - 2 * v), i1 = (i + 1) % c, j1 = (j + 1) % c;
          sum[y * n + x] += a * ((grid[j * c + i] * (1 - p) + grid[j * c + i1] * p) * (1 - q) + (grid[j1 * c + i] * (1 - p) + grid[j1 * c + i1] * p) * q);
        }
      }
      let lo = 1e9, hi = -1e9;
      for (const v of sum) { lo = Math.min(lo, v); hi = Math.max(hi, v); }
      return sum.map(v => (v - lo) / (hi - lo) * 255);
    };
    [layer(4, 6), layer(64, 2), layer(12, 4)].forEach((l, k) => l.forEach((v, i) => { out[i * 4 + k] = v; }));
    const t = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, n, n, 0, gl.RGBA, gl.UNSIGNED_BYTE, out);
    gl.generateMipmap(gl.TEXTURE_2D);
    this.sampling(gl.LINEAR, gl.REPEAT, gl.LINEAR_MIPMAP_LINEAR);
    const more = gl.getExtension('EXT_texture_filter_anisotropic');
    if (more) gl.texParameterf(gl.TEXTURE_2D, more.TEXTURE_MAX_ANISOTROPY_EXT, 8);
    return t;
  }
  makeSign(text) {
    const gl = this.gl, c = document.createElement('canvas');
    c.width = 1024; c.height = 160;
    const g = c.getContext('2d');
    g.font = '700 118px Arial, sans-serif';
    g.textAlign = 'center';
    g.textBaseline = 'middle';
    g.fillStyle = '#ffb347';
    g.fillText(text, 512, 88, 1000);
    const t = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, t);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, gl.RGBA, gl.UNSIGNED_BYTE, c);
    gl.generateMipmap(gl.TEXTURE_2D);
    this.sampling(gl.LINEAR, gl.CLAMP_TO_EDGE, gl.LINEAR_MIPMAP_LINEAR);
    return t;
  }

  /** One buffer of instances for each mesh. */
  makeBatches() {
    const gl = this.gl;
    return Object.fromEntries(Object.entries(MESHES).map(([name, m]) => {
      const vao = gl.createVertexArray(), data = new Float32Array(m.pos.length * 2);
      for (let k = 0; k < m.pos.length; k += 3) { data.set(m.pos.slice(k, k + 3), k * 2); data.set(m.nrm.slice(k, k + 3), k * 2 + 3); }
      gl.bindVertexArray(vao);
      gl.bindBuffer(gl.ARRAY_BUFFER, gl.createBuffer());
      gl.bufferData(gl.ARRAY_BUFFER, data, gl.STATIC_DRAW);
      for (const a of [0, 1]) { gl.enableVertexAttribArray(a); gl.vertexAttribPointer(a, 3, gl.FLOAT, false, 24, a * 12); }
      gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, gl.createBuffer());
      gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, new Uint16Array(m.idx), gl.STATIC_DRAW);
      const buffer = gl.createBuffer();
      gl.bindBuffer(gl.ARRAY_BUFFER, buffer);
      for (let a = 0; a < 5; ++a) { gl.enableVertexAttribArray(2 + a); gl.vertexAttribPointer(2 + a, 4, gl.FLOAT, false, 80, a * 16); gl.vertexAttribDivisor(2 + a, 1); }
      gl.bindVertexArray(null);
      return [name, {vao, buffer, count: m.idx.length, room: 0, n: 0}];
    }));
  }
  upload(scene, batches) {
    const gl = this.gl;
    for (const name in batches) {
      const l = scene.lists[name], b = batches[name];
      b.n = l.n;
      if (!l.n) continue;
      gl.bindBuffer(gl.ARRAY_BUFFER, b.buffer);
      if (b.room < l.data.length) { b.room = l.data.length; gl.bufferData(gl.ARRAY_BUFFER, l.data.byteLength, gl.DYNAMIC_DRAW); }
      gl.bufferSubData(gl.ARRAY_BUFFER, 0, l.data, 0, l.n * 20);
    }
  }
  drawBatches(batches) {
    const gl = this.gl;
    for (const name in batches) {
      const b = batches[name];
      if (!b.n) continue;
      gl.bindVertexArray(b.vao);
      gl.drawElementsInstanced(gl.TRIANGLES, b.count, gl.UNSIGNED_SHORT, 0, b.n);
    }
  }

  // ---- the place -------------------------------------------------------------------------------

  setMaze(game) {
    const gl = this.gl, maze = game.maze, b = new Builder(), half = maze.size * CELL / 2, far = maze.size * CELL;
    this.maze = maze;
    gl.bindTexture(gl.TEXTURE_2D, this.mazeTexture);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.R8UI, maze.size, maze.size, 0, gl.RED_INTEGER, gl.UNSIGNED_BYTE, maze.open);
    gl.pixelStorei(gl.UNPACK_ALIGNMENT, 4);
    this.sampling(gl.NEAREST, gl.CLAMP_TO_EDGE);

    for (const w of game.walls.list) {
      if (w.kind === 'bollard') { b.box(w.x0, w.y0, 0, w.x1, w.y1, w.h, KIND.dark); b.box(w.x0 - 0.01, w.y0 - 0.01, w.h - 0.16, w.x1 + 0.01, w.y1 + 0.01, w.h - 0.1, KIND.trim); continue; }
      b.box(w.x0, w.y0, 0, w.x1, w.y1, w.h, w.kind === 'kerb' ? KIND.plain : KIND.wall);
      if (w.kind === 'kerb') { b.box(w.x0 - 0.04, w.y0 - 0.04, w.h, w.x1 + 0.04, w.y1 + 0.04, w.h + 0.07, KIND.plain); continue; }
      b.box(w.x0 - 0.03, w.y0 - 0.03, w.h, w.x1 + 0.03, w.y1 + 0.03, w.h + 0.09, KIND.dark);
      const z = w.kind === 'pillar' ? WALL_HEIGHT + 0.9 : 3.83;
      b.box(w.x0 - 0.014, w.y0 - 0.014, z, w.x1 + 0.014, w.y1 + 0.014, z + 0.055, KIND.trim);
    }
    // The beam over the gate.
    b.box(-0.42, -2.1, 3.55, 0.42, 2.1, 5.0, KIND.plain);
    b.box(-0.45, -2.1, 5.0, 0.45, 2.1, 5.09, KIND.dark);
    b.box(-0.44, -2.1, 3.55, 0.44, 2.1, 3.6, KIND.trim);
    const A = APRON, flat = (x0, y0, x1, y1, z, kind) => b.quad([[x0, y0, z], [x1, y0, z], [x1, y1, z], [x0, y1, z]], [0, 0, 1], kind, [0, 0, 0, 0], 'ground');
    flat(0, -half, far, half, 0, KIND.paving);
    flat(A.x0, -A.y, 0, A.y, 0, KIND.apron);
    const edge = half + 24, side = Math.max(half, A.y);
    flat(A.x0 - 12, A.y, 0, edge, 0, KIND.grass); flat(A.x0 - 12, -edge, 0, -A.y, 0, KIND.grass);
    flat(A.x0 - 12, -A.y, A.x0, A.y, 0, KIND.grass);
    flat(0, half, far + 24, edge, 0, KIND.grass); flat(0, -edge, far + 24, -half, 0, KIND.grass); flat(far, -half, far + 24, half, 0, KIND.grass);
    const L = {x0: A.x0 - 12, x1: far + 24, y0: -edge, y1: edge}, wide = 900;
    flat(L.x0 - wide, L.y0 - wide, L.x0, L.y1 + wide, 0, KIND.street); flat(L.x1, L.y0 - wide, L.x1 + wide, L.y1 + wide, 0, KIND.street);
    flat(L.x0, L.y0 - wide, L.x1, L.y0, 0, KIND.street); flat(L.x0, L.y1, L.x1, L.y1 + wide, 0, KIND.street);

    // The city stands around the park with the maze.
    const r = new Rng(game.seed ^ 0x51AB1E), tones = [[0.50, 0.30, 0.22], [0.55, 0.46, 0.36], [0.42, 0.42, 0.44], [0.62, 0.58, 0.52], [0.30, 0.34, 0.40], [0.46, 0.36, 0.30]];
    const house = (x, y, sx, sy, h) => {
      const t = tones[r.range(tones.length)], k = 0.8 + 0.3 * r.unit(), glass = h > 60 && r.unit() < 0.6 ? 0.65 + 0.3 * r.unit() : 0.5 * r.unit(), c = [...t.map(v => Math.min(255, v * k * 255)), glass * 255], key = `h${Math.round(x / 90)},${Math.round(y / 90)}`;
      b.box(x - sx, y - sy, 0, x + sx, y + sy, h, KIND.house, c, key);
      b.box(x - sx - 0.3, y - sy - 0.3, h, x + sx + 0.3, y + sy + 0.3, h + 0.9, KIND.dark, c, key);
      if (h > 45) { const q = 0.55 + 0.25 * r.unit(); b.box(x - sx * q, y - sy * q, h, x + sx * q, y + sy * q, h * (1.12 + 0.3 * r.unit()), KIND.house, c, key); }
      else if (r.unit() < 0.6) b.box(x - 2, y - 2, h, x + 1.5, y + 1.5, h + 3.2, KIND.dark, c, key);
    };
    const step = 34, row = 13;
    for (let ring = 0; ring < 6; ++ring) {
      const d = row + 8 + ring * 40, X0 = L.x0 - d, X1 = L.x1 + d, Y0 = L.y0 - d, Y1 = L.y1 + d;
      const height = () => ring ? 18 + 26 * ring * (0.35 + r.unit()) * (r.unit() < 0.25 ? 1.9 : 0.8) : 13 + 19 * r.unit();
      for (let x = X0; x <= X1; x += step) for (const y of [Y0, Y1]) if (r.unit() > 0.1) house(x, y, 11 + 4 * r.unit(), 10 + 3 * r.unit(), height());
      for (let y = Y0 + step; y < Y1; y += step) for (const x of [X0, X1]) if (r.unit() > 0.1) house(x, y, 10 + 3 * r.unit(), 11 + 4 * r.unit(), height());
    }
    if (this.world) { gl.deleteVertexArray(this.world.vao); this.world.buffers.forEach(x => gl.deleteBuffer(x)); }
    const vao = gl.createVertexArray(), buffers = [0, 1, 2].map(() => gl.createBuffer()), chunks = [...b.chunks.values()];
    let quads = 0;
    for (const c of chunks) { c.first = quads * 6; c.count = c.pos.length / 2; quads += c.pos.length / 12; }
    const pos = new Float32Array(quads * 12), more = new Uint8Array(quads * 32), idx = new Uint32Array(quads * 6);
    let at = 0;
    for (const c of chunks) { pos.set(c.pos, at * 12); more.set(c.more.map(v => v & 255), at * 32); at += c.pos.length / 12; c.pos = c.more = null; }
    for (let q = 0; q < quads; ++q) idx.set([q * 4, q * 4 + 1, q * 4 + 2, q * 4, q * 4 + 2, q * 4 + 3], q * 6);
    gl.bindVertexArray(vao);
    gl.bindBuffer(gl.ARRAY_BUFFER, buffers[0]); gl.bufferData(gl.ARRAY_BUFFER, pos, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(0); gl.vertexAttribPointer(0, 3, gl.FLOAT, false, 0, 0);
    gl.bindBuffer(gl.ARRAY_BUFFER, buffers[1]); gl.bufferData(gl.ARRAY_BUFFER, more, gl.STATIC_DRAW);
    gl.enableVertexAttribArray(1); gl.vertexAttribPointer(1, 4, gl.BYTE, false, 8, 0);
    gl.enableVertexAttribArray(2); gl.vertexAttribPointer(2, 4, gl.UNSIGNED_BYTE, true, 8, 4);
    gl.bindBuffer(gl.ELEMENT_ARRAY_BUFFER, buffers[2]); gl.bufferData(gl.ELEMENT_ARRAY_BUFFER, idx, gl.STATIC_DRAW);
    gl.bindVertexArray(null);
    this.world = {vao, buffers, chunks};

    this.trees.clear();
    const tree = (x, y) => drawTree(this.trees, {x, y, turn: r.unit() * 6.3, size: 0.85 + 0.5 * r.unit(), tone: 0.8 + 0.9 * r.unit()});
    for (let y = -side - 16; y <= side + 16; y += 9) { tree(far + 10 + 8 * r.unit(), y); if (Math.abs(y) > A.y + 3) tree(A.x0 + 6 * r.unit(), y); else tree(A.x0 - 7 + 2 * r.unit(), y); }
    for (let x = 2; x < far; x += 9) for (const s of [-1, 1]) tree(x, s * (side + 7 + 9 * r.unit()));
    this.upload(this.trees, this.batches[1]);
  }

  // ---- effects ---------------------------------------------------------------------------------

  event(e) {
    if (e.type === 'impact') this.spray(e, e.machine ? 10 : 6, e.n, e.machine ? [8, 4.5, 1.4] : [4, 2.6, 1.2]);
    else if (e.type === 'tracer') this.tracers.push({...e, life: 0.07});
    else if (e.type === 'shot' && !this.calm) this.flashes.push({x: e.x, y: e.y, z: e.z, life: 0.05, size: e.weapon === 2 ? 1.5 : 1});
    else if (e.type === 'down') this.spray({x: e.x, y: e.y, z: 1.1 * e.size}, 26, [0, 0, 1], [8, 4, 1]);
    else if (e.type === 'sentHome') for (let k = 0; k < 30; ++k) this.spray({x: e.x + (Math.random() - 0.5) * 1.5, y: e.y + (Math.random() - 0.5) * 1.2, z: 0.2}, 1, [0, 0, 1.6], [5, 2.8, 0.7], 1.1);
    else if (e.type === 'maze' || e.type === 'rewind') { this.sparks.length = 0; this.tracers.length = 0; }
    if (this.tracers.length > 80) this.tracers.splice(0, this.tracers.length - 80);
  }
  spray(at, n, way, color, life = 0.5) {
    for (let k = 0; k < n && this.sparks.length < 400; ++k) {
      const v = [0, 1, 2].map(i => way[i] * (1 + Math.random() * 3) + (Math.random() - 0.5) * 5);
      this.sparks.push({x: at.x, y: at.y, z: at.z, v, life: life * (0.4 + Math.random()), color});
    }
  }
  moveEffects(dt) {
    for (const s of this.sparks) {
      s.life -= dt;
      s.v[2] -= 9 * dt;
      s.x += s.v[0] * dt; s.y += s.v[1] * dt; s.z += s.v[2] * dt;
      if (s.z < 0.02) { s.z = 0.02; s.v[2] *= -0.4; s.v[0] *= 0.6; s.v[1] *= 0.6; }
    }
    for (const list of [this.tracers, this.flashes]) for (const t of list) t.life -= dt;
    for (const k of ['sparks', 'tracers', 'flashes']) this[k] = this[k].filter(t => t.life > 0);
  }

  // ---- the picture -----------------------------------------------------------------------------

  resize() {
    const gl = this.gl, c = this.canvas, ratio = Math.min(window.devicePixelRatio || 1, 2);
    // At most 1440 lines, then as many as the graphics card manages.
    const full = Math.min(1, 1440 / Math.max(1, c.clientHeight * ratio)), k = ratio * full * this.scale;
    const w = Math.max(16, Math.round(c.clientWidth * k)), h = Math.max(16, Math.round(c.clientHeight * k)), key = w + 'x' + h;
    if (key === this.size) return;
    this.size = key;
    c.width = w; c.height = h;
    const format = this.hdr ? gl.RGBA16F : gl.RGBA8;
    for (const t of this.targets || []) { gl.deleteFramebuffer(t.frame); if (t.texture) gl.deleteTexture(t.texture); (t.buffers || []).forEach(b => gl.deleteRenderbuffer(b)); }
    const target = (tw, th) => {
      const texture = gl.createTexture(), f = gl.createFramebuffer();
      gl.bindTexture(gl.TEXTURE_2D, texture);
      gl.texStorage2D(gl.TEXTURE_2D, 1, format, tw, th);
      this.sampling(gl.LINEAR, gl.CLAMP_TO_EDGE);
      gl.bindFramebuffer(gl.FRAMEBUFFER, f);
      gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, texture, 0);
      return {texture, frame: f, w: tw, h: th};
    };
    this.picture = target(w, h);
    const samples = this.low ? 0 : Math.min(4, (gl.getInternalformatParameter(gl.RENDERBUFFER, format, gl.SAMPLES) || [0])[0] || 0);
    const f = gl.createFramebuffer(), color = gl.createRenderbuffer(), depth = gl.createRenderbuffer();
    gl.bindFramebuffer(gl.FRAMEBUFFER, f);
    for (const [b, type, place] of [[color, format, gl.COLOR_ATTACHMENT0], [depth, gl.DEPTH_COMPONENT24, gl.DEPTH_ATTACHMENT]]) {
      gl.bindRenderbuffer(gl.RENDERBUFFER, b);
      gl.renderbufferStorageMultisample(gl.RENDERBUFFER, samples, type, w, h);
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER, place, gl.RENDERBUFFER, b);
    }
    this.main = {frame: f, buffers: [color, depth], w, h};
    this.bloom = [];
    for (let k2 = 1; k2 <= 5 && (h >> k2) > 8; ++k2) this.bloom.push(target(Math.max(1, w >> k2), Math.max(1, h >> k2)));
    this.targets = [this.main, this.picture, ...this.bloom];
  }
  /** Fewer dots while the pictures come too slowly. seconds: time since the last picture. */
  adapt(seconds) {
    if (seconds > 0.2) return;
    this.slow += seconds;
    if (++this.frames < 45) return;
    const mean = this.slow / this.frames;
    this.slow = this.frames = 0;
    if (mean > 0.028 && this.scale <= 0.5 && !this.low) { this.low = true; this.size = ''; } // no smooth edges any more
    else if (mean > 0.024 && this.scale > 0.5) { this.scale = Math.max(0.5, this.scale * 0.85); this.good = 0; }
    else if (mean < 0.0172 && this.scale < 1 && ++this.good > 8) { this.scale = Math.min(1, this.scale * 1.1); this.good = 0; }
  }
  full(program, target) {
    const gl = this.gl;
    gl.bindFramebuffer(gl.FRAMEBUFFER, target ? target.frame : null);
    gl.viewport(0, 0, target ? target.w : this.canvas.width, target ? target.h : this.canvas.height);
    gl.useProgram(program.p);
    gl.bindVertexArray(this.empty);
    gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
  }

  /** look: {eye, forward, right, up, fov} replaces the camera of the player (title screen). */
  draw(game, dt, look) {
    const gl = this.gl;
    if (gl.isContextLost()) return;
    if (this.maze !== game.maze) this.setMaze(game);
    this.resize();
    this.moveEffects(dt * (1 - 0.68 * game.glow));
    const p = game.player, cam = look || {eye: [game.cam.x, game.cam.y, game.cam.z], forward: game.cam.forward, right: game.cam.right, up: game.cam.up, fov: 68 - 14 * (3.8 - p.arm) / 1.9 + (p.sprinting ? 3 : 0)};
    this.fov = this.fov && !look ? this.fov + (cam.fov - this.fov) * Math.min(1, dt * 8) : cam.fov;
    const aspect = this.canvas.width / this.canvas.height, ly = Math.tan(this.fov * Math.PI / 360) * (aspect < 1 ? 1.25 : 1), lx = ly * aspect, eye = cam.eye;
    const rows = (r, u, f, e, sx, sy, zs, zo, w) => new Float32Array([
      r[0] / sx, u[0] / sy, f[0] * zs, f[0] * w, r[1] / sx, u[1] / sy, f[1] * zs, f[1] * w, r[2] / sx, u[2] / sy, f[2] * zs, f[2] * w,
      -dot(r, e) / sx, -dot(u, e) / sy, -dot(f, e) * zs + zo, w ? -dot(f, e) : 1]);
    const view = rows(cam.right, cam.up, cam.forward, eye, lx, ly, (FAR + NEAR) / (FAR - NEAR), -2 * FAR * NEAR / (FAR - NEAR), 1);
    this.view = {cam, lx, ly};

    // The shadows cover the ground in front of the camera; the middle moves in whole dots.
    const sf = SUN.map(v => -v), sr = unit(cross(sf, [0, 0, 1])), su = cross(sr, sf), flat = unit([cam.forward[0], cam.forward[1], 1e-4]);
    let mid = [eye[0] + flat[0] * SHADOW_HALF * 0.62, eye[1] + flat[1] * SHADOW_HALF * 0.62, 1];
    const dotSize = 2 * SHADOW_HALF / SHADOW, snap = [sr, su].map(a => { const d = dot(a, mid); return Math.round(d / dotSize) * dotSize - d; });
    mid = mid.map((v, k) => v + sr[k] * snap[0] + su[k] * snap[1]);
    const shadow = rows(sr, su, sf, mid, SHADOW_HALF, SHADOW_HALF, 1 / SHADOW_DEEP, 0, 0);

    const lamps = this.fill(game, cam, look);
    this.upload(this.scene, this.batches[0]);

    const visible = (c, e, f, r, u, sx, sy, ortho) => {
      for (const [a, k] of [[r, sx], [u, sy]]) for (const s of [-1, 1]) {
        // The corner that reaches furthest to the inside of this plane.
        const n = [0, 1, 2].map(i => ortho ? -s * a[i] : f[i] * k - s * a[i]);
        let d = ortho ? k : 0;
        for (let i = 0; i < 3; ++i) d += n[i] * ((n[i] > 0 ? c.hi[i] : c.lo[i]) - e[i]);
        if (d < 0) return false;
      }
      return true;
    };
    const drawWorld = test => {
      gl.bindVertexArray(this.world.vao);
      for (const c of this.world.chunks) if (test(c)) gl.drawElements(gl.TRIANGLES, c.count, gl.UNSIGNED_INT, c.first * 4);
    };
    gl.disable(gl.BLEND);
    gl.enable(gl.DEPTH_TEST);
    gl.depthMask(true);
    gl.depthFunc(gl.LEQUAL);
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.shadowTarget);
    gl.viewport(0, 0, SHADOW, SHADOW);
    gl.clear(gl.DEPTH_BUFFER_BIT);
    gl.enable(gl.POLYGON_OFFSET_FILL);
    gl.polygonOffset(1.5, 3);
    gl.useProgram(this.programs.shadowWorld.p);
    gl.uniformMatrix4fv(this.programs.shadowWorld.u.uView, false, shadow);
    drawWorld(c => visible(c, mid, sf, sr, su, SHADOW_HALF, SHADOW_HALF, true));
    gl.useProgram(this.programs.shadowThing.p);
    gl.uniformMatrix4fv(this.programs.shadowThing.u.uView, false, shadow);
    this.batches.forEach(b => this.drawBatches(b));
    gl.disable(gl.POLYGON_OFFSET_FILL);

    this.bind(0, this.shadowMap);
    this.bind(1, this.noise);
    this.bind(2, this.mazeTexture);
    const time = game.real, places = new Float32Array(24), colors = new Float32Array(18);
    lamps.slice(0, 6).forEach((l, k) => { places.set([l.x, l.y, l.z, l.reach], k * 4); colors.set(l.color, k * 3); });
    for (const {p: program, u} of [this.programs.world, this.programs.thing, this.programs.sky]) {
      gl.useProgram(program);
      gl.uniform3fv(u.uSun, SUN);
      if (u.uEye) gl.uniform3fv(u.uEye, eye);
      if (u.uView) gl.uniformMatrix4fv(u.uView, false, view);
      if (u.uShadow) gl.uniformMatrix4fv(u.uShadow, false, shadow);
      if (u.uMazeInfo) gl.uniform3f(u.uMazeInfo, this.maze.size, this.maze.minY, 1);
      if (u.uLampCount) gl.uniform1i(u.uLampCount, Math.min(6, lamps.length));
      if (u.uLamps) gl.uniform4fv(u.uLamps, places);
      if (u.uLampColors) gl.uniform3fv(u.uLampColors, colors);
      if (u.uTrim) gl.uniform1f(u.uTrim, 1);
    }
    gl.bindFramebuffer(gl.FRAMEBUFFER, this.main.frame);
    gl.viewport(0, 0, this.main.w, this.main.h);
    gl.clear(gl.DEPTH_BUFFER_BIT | gl.COLOR_BUFFER_BIT);
    gl.useProgram(this.programs.thing.p);
    this.batches.forEach(b => this.drawBatches(b));
    gl.useProgram(this.programs.world.p);
    drawWorld(c => visible(c, eye, cam.forward, cam.right, cam.up, lx, ly, false));

    // The sky only where nothing else is.
    const sky = this.programs.sky;
    gl.useProgram(sky.p);
    gl.uniform3fv(sky.u.uForward, cam.forward);
    gl.uniform3fv(sky.u.uRight, cam.right);
    gl.uniform3fv(sky.u.uUp, cam.up);
    gl.uniform2f(sky.u.uLens, lx, ly);
    gl.uniform1f(sky.u.uTime, time);
    gl.depthMask(false);
    gl.bindVertexArray(this.empty);
    gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);

    const sign = this.programs.sign;
    gl.useProgram(sign.p);
    gl.uniformMatrix4fv(sign.u.uView, false, view);
    this.bind(3, this.sign);
    gl.uniform3f(sign.u.uAt, -0.44, 0, 4.02);
    gl.uniform3f(sign.u.uAcross, 0, 3.9, 0);
    gl.uniform3f(sign.u.uAlong, 0, 0, 0.61);
    gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);

    // Beams of light stand over what has to be found.
    const beam = this.programs.beam;
    gl.enable(gl.BLEND);
    gl.blendFunc(gl.ONE, gl.ONE);
    gl.useProgram(beam.p);
    gl.uniformMatrix4fv(beam.u.uView, false, view);
    for (const b of this.beams) {
      const d = Math.hypot(b.x - eye[0], b.y - eye[1]), wide = b.wide * (1 + d * 0.012), fade = Math.min(1, d / 4) * b.strength;
      gl.uniform3f(beam.u.uAt, b.x, b.y, 0.5);
      gl.uniform3f(beam.u.uAcross, cam.right[0] * wide, cam.right[1] * wide, 0);
      gl.uniform3f(beam.u.uAlong, 0, 0, b.tall);
      gl.uniform3f(beam.u.uColor, b.color[0] * fade, b.color[1] * fade, b.color[2] * fade);
      gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
    }
    gl.disable(gl.BLEND);
    gl.disable(gl.DEPTH_TEST);

    gl.bindFramebuffer(gl.READ_FRAMEBUFFER, this.main.frame);
    gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, this.picture.frame);
    gl.blitFramebuffer(0, 0, this.main.w, this.main.h, 0, 0, this.main.w, this.main.h, gl.COLOR_BUFFER_BIT, gl.NEAREST);
    gl.invalidateFramebuffer(gl.READ_FRAMEBUFFER, [gl.COLOR_ATTACHMENT0, gl.DEPTH_ATTACHMENT]);
    const {down, up, final} = this.programs;
    let from = this.picture;
    this.bloom.forEach((t, k) => {
      gl.useProgram(down.p);
      gl.uniform1f(down.u.uFirst, k ? 0 : 1);
      this.bind(3, from.texture);
      this.full(down, t);
      from = t;
    });
    gl.enable(gl.BLEND);
    for (let k = this.bloom.length - 1; k > 0; --k) { this.bind(3, this.bloom[k].texture); this.full(up, this.bloom[k - 1]); }
    gl.disable(gl.BLEND);
    gl.useProgram(final.p);
    const hurt = Math.max(0, 1 - (game.real - p.hurtAt) * 2) * (this.calm ? 0.35 : 0.8) + (p.health < 45 && !look ? 0.3 : 0);
    gl.uniform1f(final.u.uGlow, game.glow);
    gl.uniform1f(final.u.uHurt, look ? 0 : Math.min(1, hurt));
    gl.uniform1f(final.u.uCalm, this.calm ? 1 : 0);
    gl.uniform1f(final.u.uFade, game.respawn > 0 ? Math.max(0, 1 - game.respawn / 0.7) * (this.calm ? 0.4 : 0.9) : 0);
    gl.uniform1f(final.u.uTime, time % 10);
    this.bind(3, this.picture.texture);
    this.bind(4, this.bloom[0].texture);
    this.full(final, null);
  }

  /** Puts the figures and things into the scene; returns the lamps, the most important first. */
  fill(game, cam, look) {
    const s = this.scene, p = game.player, eye = cam.eye, lamps = [], time = game.time;
    s.clear();
    this.beams = [];
    const seen = (x, y, z) => game.walls.sees(eye[0], eye[1], Math.min(eye[2], 4.1), x, y, Math.min(z, 4.1));
    const gold = [1, 0.55, 0.14];

    if (look || game.cam.distance > 0.75) {
      const down = p.dead ? Math.min(1, (game.real - p.deadAt) * 2.2) : 0;
      drawPlayer(s, frame(p.x, p.y, 0, p.face), {speed: p.speed, walked: p.walked, aim: p.combat, pitch: p.pitch, gun: game.explorer ? -1 : p.weapon, kick: Math.max(0, 1 - (game.real - p.shotAt) * 8), torch: game.glow, calm: this.calm, down});
    }
    if (game.glow > 0.01) lamps.push({x: p.x + Math.cos(p.face) * 0.9, y: p.y + Math.sin(p.face) * 0.9, z: 1.9, reach: 10, color: [1.1 * game.glow, 0.55 * game.glow, 0.14 * game.glow]});
    for (const f of this.flashes) {
      s.put('ball', frame(f.x, f.y, f.z), 0, 0, 0, 0.16 * f.size, 0.16 * f.size, 0.16 * f.size, gold, 0.5, [22, 13, 5]);
      lamps.push({x: f.x, y: f.y, z: f.z, reach: 8, color: [5, 3, 1.1]});
    }
    const near = [];
    for (const m of game.machines) {
      const d = Math.hypot(m.x - eye[0], m.y - eye[1]);
      if (d > 90) continue;
      if (d > 11 && !seen(m.x, m.y, 1.4) && !seen(m.x, m.y, m.height)) continue;
      if (d > 11 && (m.x - eye[0]) * cam.forward[0] + (m.y - eye[1]) * cam.forward[1] < 0) continue;
      const plate = m.type === 4 ? [0.13, 0.12, 0.12] : [[0.34, 0.36, 0.40], [0.40, 0.30, 0.22], [0.26, 0.33, 0.27], [0.30, 0.26, 0.38]][m.type];
      drawMachine(s, frame(m.x, m.y, 0, m.yaw, m.size), {type: m.type, gun: m.spec.gun, speed: m.speed / m.size, walked: m.walked / m.size, aim: m.aiming || (m.type === 3 && m.hunting), pitch: m.pitch, hunting: m.hunting, plate,
        kick: Math.max(0, 1 - (time - m.shotAt) * (m.type === 3 ? 3 : 8)), off: m.dead ? Math.max(0.001, (time - m.deadAt) / 1.6) : 0, flash: !this.calm && time - m.hitAt < 0.07});
      if (!m.dead && d < 22) near.push({d, x: m.x + Math.cos(m.yaw) * 0.4, y: m.y + Math.sin(m.yaw) * 0.4, z: 1.2 * m.size, reach: 4.5, color: (m.hunting ? [1, 0.12, 0.06] : GLOWS[m.type]).map(v => v * 1.5)});
    }
    for (const t of game.things) {
      const d = Math.hypot(t.x - eye[0], t.y - eye[1]), goal = t.kind === 'key' || t.kind === 'piece';
      if (goal) this.beams.push({x: t.x, y: t.y, wide: 1.1, tall: 26, color: [2.6, 1.35, 0.3], strength: 1});
      else if (d < 40) this.beams.push({x: t.x, y: t.y, wide: 0.6, tall: 2.6, color: t.kind === 'health' ? [0.9, 0.14, 0.1] : [0.25, 0.5, 0.95], strength: 0.8});
      if (d < 60) drawThing(s, t, game.real);
      if (goal && d < 25) near.push({d, x: t.x, y: t.y, z: 1.2, reach: 7, color: gold.map(v => v * 4)});
    }
    const maze = game.maze, bx = maze.x(maze.box), by = maze.y(maze.box), d = Math.hypot(bx - eye[0], by - eye[1]);
    if (!game.boxTaken) {
      const locked = game.job.keys > 0 && game.tokensLeft > 0, piece = game.job.pieces > 0;
      if (d < 70) {
        const f = frame(bx, by, 0, Math.PI);
        drawCase(s, f, locked);
        drawCoin(s, frame(bx, by, 1.15 + Math.sin(game.real * 1.8) * 0.06, game.real * 1.1), piece ? 0.7 : 0.78, piece ? 3 : 0);
      }
      const color = locked ? [1.6, 0.2, 0.1] : [2.8, 1.5, 0.35];
      this.beams.push({x: bx, y: by, wide: 1.5, tall: 34, color, strength: 1});
      if (d < 30) near.push({d: d - 4, x: bx, y: by, z: 1.5, reach: 8.5, color: locked ? [4, 0.5, 0.2] : gold.map(v => v * 5.5)});
    } else if (game.state === 'escaping') drawCoin(s, frame(p.x - Math.cos(p.face) * 0.3, p.y - Math.sin(p.face) * 0.3, 1.3, p.face), 0.34);
    near.sort((a, b) => a.d - b.d);
    lamps.push(...near);

    // The gate comes down while it closes.
    const share = game.gateEnd > 0 ? 1 - game.gateLeft / game.gateTotal : 0;
    if (Math.abs(eye[0]) < 120 && share > 0) {
      const f = frame(0, 0, 0), z = 3.6 * (1 - share), tall = 3.6 - z;
      for (let k = -4; k <= 4; ++k) s.put('rod', f, 0, k * 0.46, z + tall / 2, 0.07, 0.07, tall, [0.1, 0.1, 0.1], 0.4, [0, 0, 0], 0.8);
      s.put('box', f, 0, 0, z + 0.06, 0.16, 4.1, 0.12, [0.5, 0.1, 0.05], 0.4, [5, 0.5, 0.15]);
    }
    if (game.state === 'goToMaze' || game.state === 'escaping') this.beams.push({x: 0, y: 0, wide: 2.6, tall: 22, color: game.state === 'escaping' ? [0.3, 1.7, 0.6] : [1.2, 0.66, 0.16], strength: 0.55});

    for (const t of this.tracers) s.limb(frame(0, 0, 0), t.from, t.to, 0.018, gold, 0.5, t.own ? [9, 5.5, 2] : [9, 2.2, 0.8], 0, 'box');
    for (const k of this.sparks) {
      const q = 0.028 * Math.min(1, k.life * 4);
      s.put('box', frame(k.x, k.y, k.z, k.life * 9), 0, 0, 0, q, q, q * 2, gold, 0.5, k.color);
    }
    if (look && look.extra) look.extra(s, put, lamps);
    return lamps;
  }
  /** Place on the screen (0 to 1, y down), or behind: true. */
  project(x, y, z) {
    const {cam, lx, ly} = this.view, d = [x - cam.eye[0], y - cam.eye[1], z - cam.eye[2]], w = dot(cam.forward, d), sx = dot(cam.right, d) / lx, sy = dot(cam.up, d) / ly;
    return {x: 0.5 + sx / Math.max(Math.abs(w), 0.01) / 2, y: 0.5 - sy / Math.max(Math.abs(w), 0.01) / 2, behind: w < 0.1, side: sx};
  }
}
