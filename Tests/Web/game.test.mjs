// An automatic player goes through the browser edition without a browser.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game, LESSONS} from '../../site/play/game.mjs';
import {CELL, LEVELS, ZOMBIES} from '../../site/play/rules.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};

/** Walks to the nearest goal or to the gate and fights what it sees. Returns the events of the run. */
function play(game, seconds, until) {
  const input = {...STILL}, all = [], dt = 1 / 40;
  for (let t = 0; t < seconds; t += dt) {
    const p = game.player, maze = game.maze, at = maze.at(p.x, p.y);
    let to;
    if (at < 0) to = game.state === 'escaping' || game.state === 'complete' ? [-9, 0] : p.x < -1.5 ? [-1.2, 0] : [2.1, 0];
    else {
      const goal = game.state === 'escaping' ? null : game.goals()[0], end = goal ? maze.at(goal.x, goal.y) : maze.entrance, way = maze.path(at, end);
      to = way.length > 1 ? [maze.x(way[1]), maze.y(way[1])] : goal ? [goal.x, goal.y] : [-3, 0];
    }
    const walk = Math.atan2(to[1] - p.y, to[0] - p.x), far = m => Math.hypot(m.x - p.x, m.y - p.y);
    const foe = game.machines.filter(m => !m.dead && far(m) < 25 && game.walls.sees(p.x, p.y, 1.5, m.x, m.y, 1.1 * m.size)).sort((a, b) => far(a) - far(b))[0];
    input.fire = input.aim = input.torch = false;
    if (foe) {
      const c = game.cam, dx = foe.x - c.x, dy = foe.y - c.y;
      input.yaw = Math.atan2(dy, dx);
      input.pitch = Math.atan2(1.1 * foe.size - c.z, Math.hypot(dx, dy));
      input.aim = input.torch = true;
      input.fire = t * 10 % 2 < 1;
    } else { input.yaw = walk; input.pitch = -0.05; }
    input.sprint = !foe;
    input.forward = Math.cos(walk - input.yaw);
    input.right = Math.sin(walk - input.yaw);
    input.weapon = [3, 1, 2, 0].find(k => p.owned[k] && p.ammo[k].mag + Math.max(0, p.ammo[k].reserve) > 0) ?? 0;
    game.update(dt, input);
    for (const v of [p.x, p.y, p.health, game.cam.x, game.cam.z, game.time]) assert.ok(Number.isFinite(v), 'numbers stay finite');
    for (const b of game.walls.near(p.x, p.y)) assert.ok(!(p.x > b.x0 && p.x < b.x1 && p.y > b.y0 && p.y < b.y1), 'nobody stands in a wall');
    all.push(...game.events.splice(0));
    if (until(all)) return all;
  }
  return all;
}
const secured = n => all => all.reduce((k, e) => k + (e.type === 'secured'), 0) >= n;

test('explorer mode: five chapters and a sixth vault can be finished, without machines or weapons', () => {
  const game = new Game({level: 0, explorer: true, seed: 77}), all = play(game, 1500, secured(6)), done = all.filter(e => e.type === 'secured');
  assert.deepEqual(done.map(e => e.vault), [1, 2, 3, 4, 5, 6]);
  assert.ok(done.every(e => e.rewinds === 0 && e.rank === 4), 'a run without detours is an S');
  assert.ok(!all.some(e => e.type === 'shot') && game.crewSize === 0);
});

test('the full game: the first vault is won on BEGINNER 1, NORMAL 1 and HARD 1', () => {
  for (const level of [0, 5, 10]) {
    const all = play(new Game({level, seed: 4242}), 2400, secured(1)), done = all.find(e => e.type === 'secured');
    assert.ok(done, LEVELS[level].name);
    assert.ok(all.some(e => e.type === 'shot' && e.own) && all.some(e => e.type === 'down'), 'there was a fight');
    console.log(`  ${LEVELS[level].name}: ${done.seconds.toFixed(0)} s of ${done.par.toFixed(0)} s, ${done.sent} of ${done.crew} machines, ${done.rewinds} rewinds`);
  }
});

test('a machine hurts who stands in front of it and the torch rewinds the player', () => {
  const game = new Game({level: 5, seed: 9}), m = game.machines[0], cell = game.maze.at(m.x, m.y);
  m.yaw = 0;
  m.x = game.maze.x(cell) - 1.2;
  game.player.x = game.maze.x(cell) + 1.2;
  game.player.y = m.y;
  let hurt = 0, rewound = false;
  for (let k = 0; k < 2400 && !rewound; ++k) {
    game.update(1 / 40, STILL);
    for (const e of game.events.splice(0)) { hurt += e.type === 'hurt'; rewound ||= e.type === 'rewind'; }
  }
  assert.ok(hurt > 0 && rewound);
  for (let k = 0; k < 120; ++k) game.update(1 / 40, STILL);
  assert.ok(game.player.x < 0 && game.player.health === game.player.maxHealth && game.alive === game.crewSize, 'back at the gate, the crew is complete again');
});

test('nobody is seen outside the gate', () => {
  const game = new Game({level: 5, seed: 9});
  for (let k = 0; k < 1200; ++k) game.update(1 / 40, STILL);
  assert.ok(!game.events.some(e => e.type === 'hurt' || e.type === 'alert'));
});

test('guards stand in sight of the start, wait until the player comes or shoots, and stay at the gate', () => {
  for (let level = 0; level < LEVELS.length; ++level) {
    const game = new Game({level, seed: 20 + level}), p = game.player, guards = game.machines.filter(m => m.post);
    assert.equal(guards.length, game.crewSize > 4 ? 2 : 1, LEVELS[level].name);
    assert.equal(game.alive, game.crewSize, 'they belong to the crew');
    for (const m of guards) assert.ok(m.type !== 4 && game.walls.sees(game.cam.x, game.cam.y, game.cam.z, m.x, m.y, 1.2), 'seen from the first moment');
  }
  const game = new Game({level: 5, seed: 9}), [a] = game.machines.filter(m => m.post), run = (seconds, more) => { const out = []; for (let k = 0; k < seconds * 40; ++k) { game.update(1 / 40, {...STILL, ...more}); out.push(...game.events.splice(0)); } return out; };
  run(5);
  assert.ok(game.player.ready && !a.hunting, 'the weapon is up before the fight');
  const shot = run(0.1, {fire: true});
  assert.ok(shot.some(e => e.type === 'shot' && e.own) && a.hunting && game.traffic.level === 0, 'a shot wakes them; the police do not mind');
  game.player.maxHealth = game.player.health = 1e6;
  run(20);
  assert.ok(Math.hypot(a.x - game.player.x, a.y) < 25 && a.x < 0, 'they come out to the player');
  Object.assign(game.player, {x: -200, y: 0});
  run(40);
  assert.ok(!a.hunting && Math.hypot(a.x - a.post[0], a.y - a.post[1]) < 1, 'and go back to the gate');
  game.rewind(false);
  run(3);
  assert.ok(!game.machines.some(m => m.post), 'after a rewind nobody stands in front of the player');
});

test('from VERY HARD 1 on a machine that was sent home stays away after a rewind', () => {
  for (const [level, away] of [[14, 0], [15, 1]]) {
    const game = new Game({level, seed: 5});
    game.hurtMachine(game.machines[3], 1e5);
    assert.equal(game.sent, 1);
    game.rewind(false);
    for (let k = 0; k < 120; ++k) game.update(1 / 40, STILL);
    assert.equal(game.sent, away, LEVELS[level].name);
  }
});

test('the closing gate shuts and costs a rewind; torch light slows it down', () => {
  const run = torch => {
    const game = new Game({level: 5, vault: 3, seed: 3, explorer: true});
    game.player.x = game.maze.x(game.maze.box);
    game.player.y = game.maze.y(game.maze.box);
    let t = 0;
    for (; t < 400 && !game.rewinds; t += 1 / 40) game.update(1 / 40, {...STILL, torch});
    assert.equal(game.rewinds, 1);
    return t;
  };
  const plain = run(false), lit = run(true);
  assert.ok(lit > plain + 3, `${lit.toFixed(1)} s with the torch, ${plain.toFixed(1)} s without`);
});

test('the locked case opens only with the key cards', () => {
  const game = new Game({level: 0, vault: 2, seed: 8, explorer: true}), at = c => { game.player.x = game.maze.x(c); game.player.y = game.maze.y(c); game.update(1 / 40, STILL); };
  at(game.maze.box);
  assert.ok(!game.boxTaken);
  for (const t of [...game.things]) at(game.maze.at(t.x, t.y));
  assert.equal(game.tokensLeft, 0);
  at(game.maze.box);
  assert.equal(game.state, 'escaping');
});

test('the tutorial ends when everything was really done', () => {
  const game = new Game({level: 0, explorer: true, seed: 21});
  assert.equal(LESSONS.length, 11);
  const input = {...STILL};
  const go = (seconds, more) => { Object.assign(input, {forward: 0, sprint: false, torch: false}, more); for (let k = 0; k < seconds * 40; ++k) game.update(1 / 40, input); };
  go(0.5, {yaw: 1});
  assert.equal(game.lesson, 1);
  go(1.5, {yaw: 0, forward: 0.5});
  go(1.2, {forward: 1, sprint: true});
  go(1.5, {torch: true});
  assert.ok(game.lesson >= 7, `lesson ${game.lesson}: at the gate nobody has to find a car`);
  play(game, 400, secured(1));
  assert.equal(game.lesson, 11);
});

test('the largest level runs faster than real time', () => {
  const game = new Game({level: 24, vault: 9, seed: 11}), start = performance.now();
  game.alertNear(0, 0, 1e6, null, false);
  for (let k = 0; k < 600; ++k) { game.update(1 / 60, {...STILL, forward: 1, sprint: true}); game.events.length = 0; }
  const share = (performance.now() - start) / 10000;
  console.log(`  ${game.crewSize} machines: ${(share * 100).toFixed(1)}% of one core`);
  assert.ok(game.crewSize === 70 && share < 1);
});

test('the vault guard speaks once per vault, before it is switched off and after', () => {
  let heard = 0;
  for (const seed of [306, 21, 5]) {
    const game = new Game({level: 5, vault: 4, seed, place: 'gate', lesson: LESSONS.length});
    const said = play(game, 240, all => all.some(e => e.type === 'secured')).filter(e => e.type === 'radio').flatMap(e => e.lines).filter(l => l[0] === 'ELDER').map(l => l[2]);
    assert.equal(new Set(said).size, said.length, 'nothing twice in one vault');
    assert.ok(said.length <= 2 && (said.length < 2 || said[0] === 'Guard4' && said[1] === 'GuardDown'), said.join());
    heard += said.length;
  }
  assert.ok(heard > 0, 'somebody met the guard');
});

test('ZOMBIES: the first vaults are won, nobody shoots at the player, and nobody else is in the city', () => {
  for (const level of [0, 5, 10]) {
    const game = new Game({level, seed: 4242, zombies: true}), all = play(game, 2400, secured(2)), done = all.find(e => e.type === 'secured');
    assert.ok(done, LEVELS[level].name);
    assert.ok(all.every(e => e.type !== 'shot' || e.own) && all.some(e => e.type === 'down' && e.zombie), 'bare hands');
    assert.ok(all.every(e => e.type !== 'message' || !/MACHINE|ROBBER/.test(e.text)), 'the words fit');
    console.log(`  ${LEVELS[level].name}: ${done.seconds.toFixed(0)} s of ${done.par.toFixed(0)} s, ${done.sent} of ${done.crew} zombies, ${done.rewinds} rewinds`);
  }
  assert.ok(new Game({zombies: true, explorer: true}).zombies === false, 'explorer mode comes first');
});

test('ZOMBIES: in the maze the light of the torch calls who is near, also behind a wall', () => {
  const game = new Game({level: 5, seed: 9, zombies: true}), m = game.machines.find(o => o.type === 0 && !o.post), p = game.player;
  for (const o of game.machines) if (o !== m) o.dead = true;
  // The next cell behind a wall.
  const at = game.maze.at(m.x, m.y), d = [0, 1, 2, 3].find(k => !(game.maze.open[at] >> k & 1));
  assert.ok(d !== undefined);
  [p.x, p.y] = [m.x + [4.2, 0, -4.2, 0][d], m.y + [0, 4.2, 0, -4.2][d]];
  m.wait = 99;
  for (let k = 0; k < 40; ++k) game.update(1 / 40, STILL);
  assert.ok(!m.hunting, 'in the dark nobody comes');
  for (let k = 0; k < 40; ++k) game.update(1 / 40, {...STILL, torch: true});
  assert.ok(m.hunting, 'the light is seen');
});

test('ZOMBIES: in the city they come up around the player, follow a shot, strike, and cannot reach into a car', () => {
  const game = new Game({level: 5, seed: 9, zombies: true, place: 'city', lesson: LESSONS.length}), p = game.player, run = (s, input = STILL) => { for (let t = 0; t < s; t += 1 / 40) game.update(1 / 40, input); };
  run(8);
  assert.ok(game.streets.walkers.length >= 8 && game.streets.walkers.length <= ZOMBIES.street, String(game.streets.walkers.length));
  assert.ok(!game.traffic.people.length && game.traffic.cars.length > 8 && game.traffic.cars.every(c => !c.driver && !c.police), 'nobody drives or walks');
  const m = game.streets.walkers[0];
  m.x = p.x + 6; m.y = p.y; m.z = p.z; m.yaw = 0;
  game.streets.call(p.x, p.y, 35);
  assert.ok(m.hunting);
  run(5);
  assert.ok(p.health < p.maxHealth, 'it strikes');
  game.traffic.report('murder', p.x, p.y);
  assert.equal(game.traffic.level, 0, 'no police');
  const car = game.traffic.nearest() || game.traffic.cars[0];
  [p.x, p.y] = [car.x, car.y + 2];
  game.traffic.take(car);
  const health = p.health = 100;
  for (const o of game.streets.walkers.slice(0, 4)) Object.assign(o, {x: car.x + 1, y: car.y + 1.6, hunting: true, known: {x: car.x, y: car.y}});
  run(4);
  assert.ok(p.car && p.health >= health, 'safe in the car');
  run(20, {...STILL, forward: 1});
  assert.ok(game.streets.walkers.every(o => Math.hypot(o.x - p.x, o.y - p.y) < 111), 'who is left behind goes');
  // Back to the heist and to the maze.
  game.setMode(false, false);
  assert.ok(!game.zombies && !game.streets.walkers.length && game.traffic.people.length > 20 && game.machines.every(o => !o.zombie));
  game.setMode(true, true);
  assert.ok(!game.zombies && !game.machines.length);
});

test('ZOMBIES: the largest horde on the largest level runs faster than real time', () => {
  const game = new Game({level: 24, vault: 9, seed: 3, zombies: true}), t = performance.now();
  for (const m of game.machines) { m.hunting = true; m.known = {x: 60, y: 0}; }
  Object.assign(game.player, {x: game.maze.x(game.maze.box), y: game.maze.y(game.maze.box), health: 1e9});
  for (let k = 0; k < 400; ++k) game.update(1 / 40, STILL);
  const used = performance.now() - t;
  console.log(`  ${game.crewSize} zombies: 10 s in ${used.toFixed(0)} ms`);
  assert.ok(used < 10000);
});

test('RESTART works while time rewinds and puts the player at the gate at once', () => {
  const g = new Game({level: 5, seed: 9, lesson: LESSONS.length});
  g.rewind(false);
  assert.ok(g.respawn > 0 && g.rewinds === 1);
  g.restart(7);
  assert.equal(g.respawn, 0);
  assert.equal(g.rewinds, 0);
  assert.equal(g.level, 7);
  assert.equal(g.maze.size, LEVELS[7].cells);
  assert.ok(g.maze.at(g.player.x, g.player.y) < 0 && g.player.x > -4);
});

test('a larger maze does not grow around the player', () => {
  const g = new Game({level: 0, seed: 9, lesson: LESSONS.length}), half = g.maze.size * CELL / 2;
  Object.assign(g.player, {x: 8, y: half + 3});
  assert.ok(!g.maze.inside(g.player.x, g.player.y));
  g.level = 24;
  g.open();
  assert.ok(!g.maze.inside(g.player.x, g.player.y));
});

test('another weapon does not shorten the pause after a shot', () => {
  const g = new Game({level: 5, seed: 9, lesson: LESSONS.length}), p = g.player;
  p.nextShot = p.own + 0.9;
  g.select(0);
  g.select(2);
  assert.ok(p.nextShot >= p.own + 0.9);
  p.nextShot = 0;
  g.select(0);
  assert.equal(p.nextShot, p.own + 0.25);
});

test('guard machines on MASTER do not follow into the city', () => {
  const g = new Game({level: 24, seed: 9, lesson: LESSONS.length}), p = g.player;
  Object.assign(p, {x: -30, y: 0, health: 1e9});
  const crew = g.machines.slice(0, 5);
  crew.forEach((m, k) => { Object.assign(m, {x: -5, y: k * 1.6 - 3, post: null}); g.alert(m, p.x, p.y, false); });
  for (let t = 0; t < 12; t += 1 / 40) { g.update(1 / 40, STILL); g.events.length = 0; Object.assign(p, {x: -30, y: 0, health: 1e9}); }
  for (const m of crew) assert.ok(m.x > -18, `machine at ${m.x.toFixed(1)}`);
});

test('the level says how much health both sides have: in the heist, among zombies and in the battle royale', () => {
  LEVELS.forEach((l, k) => assert.ok(!k || l.own <= LEVELS[k - 1].own && l.health >= LEVELS[k - 1].health, l.name));
  assert.ok(LEVELS[0].own >= 180 && LEVELS[5].own === 150 && LEVELS[24].own >= 100 && LEVELS[24].own < 150);
  for (const level of [0, 5, 12, 24]) {
    for (const more of [{}, {zombies: true}, {rivals: 1000}]) assert.equal(new Game({level, seed: 3, ...more}).player.maxHealth, LEVELS[level].own);
    const g = new Game({level, seed: 3}), guard = g.machines.find(m => m.type === 0), other = new Game({level: 5, seed: 3}).machines.find(m => m.type === guard?.type);
    assert.ok(guard && other, "a guard to compare");
    assert.ok(Math.abs(guard.maxHealth / other.maxHealth - LEVELS[level].health / LEVELS[5].health) < 0.02, `${guard.maxHealth} and ${other.maxHealth}`);
  }
  // Another level in the menu: the same share of the health is left.
  const g = new Game({level: 5, seed: 3});
  g.player.health = 75;
  g.restart(24);
  assert.equal(g.player.maxHealth, LEVELS[24].own);
  assert.ok(g.player.health <= g.player.maxHealth && g.player.health >= 0.49 * g.player.maxHealth);
});

test('from the third try on a machine that goes down stays down and the others keep their damage, on the upper levels at once', () => {
  for (const [level, help] of [[5, 2], [10, 2], [15, 0], [24, 0]]) {
    const g = new Game({level, seed: 9, lesson: LESSONS.length}), crew = g.machines.length;
    let gone = 0, hurt = 0;
    for (let turn = 0; turn < 4; ++turn) {
      g.hurtMachine(g.machines.find(m => m.type !== 4), 1e6);
      g.hurtMachine(g.machines.find(m => m.number === 0), 30);
      if (turn >= help) { ++gone; hurt += 30; }
      g.rewind(false);
      const words = g.events.filter(e => e.type === 'say').map(e => e.text).join(' ') || JSON.stringify(g.events);
      assert.equal(words.includes('STAYS DOWN'), help > 0 && turn + 1 === help, `level ${level}, try ${turn}: ${words.slice(0, 200)}`);
      g.events.length = 0;
      g.respawn = 0;
      g.comeBack();
      assert.equal(g.machines.length, crew - gone, `level ${level}, try ${turn}`);
      const guard = g.machines.find(m => m.number === 0);
      assert.ok(Math.abs(guard.maxHealth - guard.health - hurt) < 1e-6, `level ${level}, try ${turn}: the vault guard has ${guard.health} of ${guard.maxHealth}`);
    }
    g.restart();
    assert.equal(g.machines.length, crew);
    assert.ok(g.machines.every(m => m.health === m.maxHealth));
  }
});
