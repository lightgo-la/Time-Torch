// Crouching and cover: smaller, slower, steadier, seen later, hidden behind low things, and on the feet again to take aim. Barriers stand in every maze.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game, LESSONS} from '../../site/play/game.mjs';
import {COVER} from '../../site/play/data.mjs';
import {barriers, behind} from '../../site/play/rules.mjs';
import {pose} from '../../site/play/bodies.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1}, DT = 1 / 30;
const game = more => { const g = new Game({level: 5, seed: 4, vault: 1, place: 'gate', lesson: LESSONS.length, ...more}); g.hurtPlayer = () => {}; return g; };
const run = (g, seconds, input = {}) => { for (let t = 0; t < seconds; t += DT) g.update(DT, {...STILL, ...input}); };
const alone = g => { for (const m of g.machines) m.dead = true; g.traffic.cars.length = g.traffic.people.length = 0; g.traffic.update = () => {}; return g; };

test('crouching: smaller and slower, up again to run and to jump', () => {
  const g = alone(game()), p = g.player, was = g.marks(p).map(m => m[2] - p.z);
  assert.deepEqual(was, COVER.marks);
  g.update(DT, {...STILL, crouch: true});
  run(g, 0.4);
  assert.ok(p.crouch && p.low === 1);
  g.marks(p).forEach((m, k) => assert.ok(Math.abs(m[2] - p.z - COVER.lowMarks[k]) < 1e-9));
  const up = g.cam.z;
  p.yaw = Math.PI;
  run(g, 1, {forward: 1, yaw: Math.PI});
  assert.ok(Math.hypot(p.vx, p.vy) < 2.3, 'slowly');
  run(g, 0.5, {forward: 1, yaw: Math.PI, sprint: true});
  assert.ok(!p.crouch && p.low === 0 && Math.hypot(p.vx, p.vy) > 5, 'who runs stands up');
  run(g, 0.5);
  assert.ok(g.cam.z > up + 0.2, 'the camera goes up again');
  g.update(DT, {...STILL, crouch: true});
  g.update(DT, {...STILL, brake: true});
  assert.ok(!p.crouch && !p.rise, 'the first jump only stands up');
});

test('lying down: on the knees first, flat behind a low thing, slow, and up again the same way', () => {
  const g = alone(game()), p = g.player, F = COVER.flat;
  g.update(DT, {...STILL, lie: true});
  run(g, 0.15);
  assert.ok(p.lies && p.low > 0 && p.low <= 1 && p.flat === 0, 'to the knees first');
  run(g, 1);
  assert.ok(p.flat === 1 && p.low === 1);
  g.marks(p).forEach((m, k) => assert.ok(Math.abs(m[2] - p.z - F.marks[k]) < 1e-9, 'seen close to the ground'));
  assert.ok(g.cam.z < p.z + 1.1 && g.cam.z > p.z + 0.2, `the camera goes down as well: ${g.cam.z - p.z}`);
  const from = p.walked;
  run(g, 2, {forward: 1, yaw: Math.PI});
  const fast = (p.walked - from) / 2;
  assert.ok(fast > 0.6 && fast < 1.1, `crawls at ${fast} m/s`);
  assert.ok(Math.cos(p.face - Math.PI) > 0.95, 'the body has turned');
  assert.ok(g.muzzle()[2] - p.z < 0.5, 'the weapon is close to the ground');
  g.update(DT, {...STILL, crouch: true, yaw: Math.PI});
  run(g, 0.8, {yaw: Math.PI});
  assert.ok(p.crouch && !p.lies && p.flat === 0 && p.low === 1, 'X: up to the knees');
  g.update(DT, {...STILL, lie: true});
  run(g, 1);
  g.update(DT, {...STILL, brake: true});
  assert.ok(!p.rise && !p.crouch && !p.lies, 'the first jump only stands up');
  run(g, 0.9);
  assert.ok(p.flat === 0 && p.low === 0);
  g.update(DT, {...STILL, lie: true});
  run(g, 1);
  run(g, 0.9, {forward: 1, sprint: true, yaw: Math.PI});
  assert.ok(!p.lies && p.low === 0, 'who runs stands up');
  g.update(DT, {...STILL, lie: true});
  run(g, 1);
  g.update(DT, {...STILL, lie: true});
  assert.ok(!p.lies && !p.crouch, 'the same key again: up to the feet');
});

test('who lies is hardly seen by those who do not look for them, and shoots straighter', () => {
  const g = game(), m = g.machines.find(m => m.type === 0), p = g.player;
  Object.assign(m, {x: -40, y: 0, yaw: 0, post: null, hunting: false, dead: false});
  g.sighted = () => true;
  const reach = m.spec.sight * m.skill.sight, sees = (low, flat, share) => { m.hunting = false; m.visible = false; Object.assign(p, {low, flat, x: m.x + reach * share, y: 0}); g.perceive(m); return m.visible; };
  assert.ok(sees(1, 0, 0.6) && !sees(1, 1, 0.6) && sees(1, 1, 0.3));
  assert.ok(COVER.flat.steady < COVER.steady && COVER.flat.speed < COVER.speed);
});

test('the lying body: along the ground, weapon ahead, arms and legs in turn, and no jump on the way down', () => {
  for (const gun of [-1, 0, 1, 2, 3, 4, 5, 6]) {
    const o = {speed: 0, walked: 0, aim: gun >= 0, gun, pitch: 0, kick: 0, torch: 0, time: 0, low: 1, flat: 1}, j = pose(o), z = j.bones.map(b => b[11]);
    assert.ok(Math.max(...z) < (gun === 4 ? 0.62 : 0.52) && Math.min(...z) > 0.02, `gun ${gun}: ${z.map(v => v.toFixed(2))}`);
    assert.ok(j.bones[2][9] > 0.6 && Math.min(j.bones[5][9], j.bones[8][9]) < -0.6, 'head ahead, feet behind');
    if (gun > 0 && gun !== 4) assert.ok(j.gun.at[2] > 0.1 && j.gun.at[2] < 0.8 && j.gun.at[0] > 0.5, `${j.gun.at}`);
    const feet = [], hands = [];
    for (let k = 0; k < 24; ++k) { const q = pose({...o, speed: 0.9, walked: k * 0.04}); feet.push(q.bones[5][9] - q.bones[8][9]); hands.push(q.left[0] - q.right[0]); for (const b of q.bones) assert.ok(b.every(Number.isFinite) && b[11] > 0.01, `${b[11]}`); }
    assert.ok(Math.max(...feet) > 0.25 && Math.min(...feet) < -0.25, 'one leg after the other');
    let was = pose({...o, flat: 0});
    for (let f = 0.02; f <= 1.001; f += 0.02) { const now = pose({...o, flat: f}); now.bones.forEach((b, n) => { const w = was.bones[n]; assert.ok(Math.hypot(b[9] - w[9], b[10] - w[10], b[11] - w[11]) < 0.09, `gun ${gun}, bone ${n} at ${f}`); }); was = now; }
  }
});

test('stairs and walls: the body lies along them and does not reach through', () => {
  const g = alone(game()), p = g.player;
  g.update(DT, {...STILL, lie: true});
  run(g, 1);
  g.walls.ray = (x, y, z, dx, dy, dz, most) => ({t: dx > 0 ? 0.4 : most});
  g.indoors.floor = (x, y, z) => p.z + (x - p.x) * 0.5;
  p.face = 0;
  for (let k = 0; k < 60; ++k) g.settles(DT);
  assert.ok(Math.abs(p.slide + (COVER.flat.long - 0.4)) < 0.05, `back from the wall: ${p.slide}`);
  assert.ok(p.slope > 0.2 && p.slope < 0.6, `${p.slope}`);
});

test('every maze has barriers beside the way, the same ones every time', () => {
  let all = 0, cells = 0;
  for (const size of [15, 23, 41, 61]) {
    const g = game({level: size === 61 ? 24 : size === 41 ? 15 : 5}), list = g.walls.barriers, maze = g.maze;
    assert.deepEqual(barriers(maze), list);
    all += list.length; cells += maze.open.length;
    for (const b of list) {
      const open = maze.open[b.c] & 15, off = b.alongX ? b.x - maze.x(b.c) : b.y - maze.y(b.c);
      assert.ok(open === (b.alongX ? 10 : 5) && b.c !== maze.box, 'in a straight corridor');
      assert.ok(Math.abs(off) - COVER.barrier[0] / 2 > 0.55, 'the middle of the way is free');
    }
  }
  assert.ok(all / cells > 0.02 && all / cells < 0.12, `${all} in ${cells} cells`);
});

test('behind a barrier nobody sees who crouches, and taking aim is enough to stand up and shoot over it', () => {
  const g = alone(game()), p = g.player, b = g.walls.barriers[0], dir = b.alongX ? [0, 1] : [1, 0], far = [b.x + dir[0] * 3.5, b.y + dir[1] * 3.5], [x, y] = behind(b, ...far);
  Object.assign(p, {x, y, vx: 0, vy: 0});
  const yaw = Math.atan2(dir[1], dir[0]);
  run(g, 0.2, {yaw});
  assert.ok(g.sighted(...far, 1.5), 'on the feet they are seen');
  g.update(DT, {...STILL, yaw, crouch: true});
  run(g, 0.4, {yaw});
  assert.ok(p.covers, 'in cover');
  assert.ok(!g.sighted(...far, 1.5), 'crouched they are not');
  const [mx, my] = g.muzzle();
  assert.ok(Number.isFinite(mx + my));
  run(g, 0.4, {yaw, aim: true});
  assert.ok(p.crouch && p.low === 0 && g.sighted(...far, 1.5), 'up to take aim');
  run(g, 0.4, {yaw});
  assert.ok(p.low === 1 && !g.sighted(...far, 1.5), 'and down again');
});

test('who does not look for the player sees them later when they crouch', () => {
  const g = game(), m = g.machines.find(m => m.type === 0), p = g.player;
  Object.assign(m, {x: -40, y: 0, yaw: 0, post: null, hunting: false, dead: false});
  g.sighted = () => true;
  const reach = m.spec.sight * m.skill.sight, sees = low => { m.hunting = false; m.visible = false; p.low = low; p.x = m.x + reach * 0.8; p.y = 0; g.perceive(m); return m.visible; };
  assert.ok(sees(0) && !sees(1));
  m.hunting = true;
  p.low = 1;
  g.perceive(m);
  assert.ok(m.visible, 'who looks for them does not lose them for it');
});

test('hurt machines run behind a barrier, crouch there, and come out again', () => {
  let n = 0, low = 0, unseen = 0, out = 0;
  for (let seed = 1; seed < 13; ++seed) {
    const g = game({level: 20, seed}), p = g.player, m = g.machines.find(m => m.type === 0 && m.number > 2 && !m.blade);
    for (const o of g.machines) if (o !== m) o.dead = true;
    // In front of a barrier, the player further along the same corridor.
    const b = m && g.walls.barriers.find(b => [-4.6, 4.6].some(d => {
      const x = b.x + (b.alongX ? 0 : d), y = b.y + (b.alongX ? d : 0);
      return g.maze.at(x, y) >= 0 && g.walls.sees(x, y, 1.5, b.x + (b.alongX ? 0 : d / 4), b.y + (b.alongX ? d / 4 : 0), 1.4) && Object.assign(p, {x, y});
    }));
    if (!b) continue;
    Object.assign(m, {x: g.maze.x(b.c) + (p.x - b.x) / 6, y: g.maze.y(b.c) + (p.y - b.y) / 6, hunting: true, visible: true, path: [], brave: 0});
    m.health = 1;
    ++n;
    let down = 0, hid = 0;
    for (let t = 0; t < 9 && !(down && !m.crouch); t += DT) {
      g.time += DT;
      m.visible = true;
      g.hides(m, DT, 4, {cover: 0.5});
      g.indoors.stand(m, DT);
      if (m.crouch) { ++down; hid += !g.walls.sees(p.x, p.y, 1.5, m.x, m.y, COVER.lowMarks[0] * m.size); }
    }
    low += down > 10; unseen += down > 10 && hid === down; out += down > 10 && !m.crouch;
  }
  assert.ok(n > 5 && low >= n * 0.5, `${low} of ${n} behind a barrier`);
  assert.ok(unseen >= low * 0.9 && out === low, `${unseen} unseen, ${out} came out`);
});

test('the figure bends its knees and keeps its feet on the ground', () => {
  const o = {speed: 0, walked: 0, gun: 0, time: 0, aim: true}, up = pose(o), low = pose({...o, low: 1}), slow = pose({...o, low: 1, speed: 1.8, walked: 0.7});
  assert.ok(up.head[11] - low.head[11] > 0.4 && up.head[11] - low.head[11] < 0.65, `${up.head[11]} ${low.head[11]}`);
  for (const j of [up, low, slow]) for (const k of [5, 8]) assert.ok(j.bones[k][11] > 0.05 && j.bones[k][11] < 0.4, `foot at ${j.bones[k][11]}`);
  assert.ok(low.gun.at[2] < up.gun.at[2] - 0.35);
});
