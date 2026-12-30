// An imperfect automatic player for the vaults, as in Source/TimeTorch/Tests/TTBalanceTest.cpp: it knows the way, but needs time to react and
// does not aim perfectly. Measures how hard a vault is for people of different skill, and how much the things from the shops help:
//   node Tests/Web/heist_bot.mjs level vault runs tries help player
import {pathToFileURL} from 'node:url';
import {Game} from '../../site/play/game.mjs';
import {LEVELS, WEAPONS, Rng} from '../../site/play/rules.mjs';

const DT = 1 / 30, angle = a => Math.atan2(Math.sin(a), Math.cos(a));
/** What somebody has bought: for good, and before every try. */
export const HELP = {
  none: {}, pills: {pills: true}, coffee: {coffee: true}, wick: {upgrades: 3}, vest: {upgrades: 12}, upgrades: {upgrades: 15}, all: {upgrades: 15, pills: true, coffee: true},
};

/** People. react: seconds until they aim; off: how far they aim beside; turn: how fast the hand is; click: seconds between two shots with the pistol. The average one is what all levels were measured with so far. */
export const PLAYERS = {
  first: {react: 0.7, off: 2.4, turn: 5, click: 0.4}, casual: {react: 0.5, off: 1.6, turn: 7, click: 0.28}, average: {react: 0.35, off: 1, turn: 10, click: 0.2}, good: {react: 0.28, off: 0.7, turn: 13, click: 0.16}, best: {react: 0.22, off: 0.45, turn: 16, click: 0.13},
};

export function playHeist({level, vault, seed, tries = 8, help = {}, player = PLAYERS.average, zombies = false}) {
  const g = new Game({level, vault, seed, place: 'gate', lesson: 99, zombies, upgrades: help.upgrades || 0}), p = g.player, rng = new Rng(seed * 31 + 7), roll = () => rng.unit() * 2 - 1;
  g.traffic.maintain = () => {};
  g.traffic.people = [];
  g.traffic.cars = [];
  let yaw = 0, pitch = -0.08, enemy = null, since = 0, lastHit = 0, health = 0, moveUntil = -1, lastEnemy = -100, nextAim = 0, nextClick = 0, nextPath = 0, off = [0, 0], fire = false, path = [], at = 0, goal = -1, goalFor = '', done = 0, clock = 0;
  const drink = () => { if (help.pills) p.toughUntil = g.real + 90; if (help.coffee) p.quickUntil = g.real + 90; };
  drink();
  const turn = (y, q, speed) => { const k = Math.min(1, speed * DT); yaw += angle(y - yaw) * k; pitch += (q - pitch) * k; };
  let tried = 1, down = false, carried = false;
  const fails = {before: 0, after: 0, gate: 0};
  for (; clock < 4000; clock += DT) {
    const input = {forward: 0, right: 0, yaw, pitch, weapon: -1};
    if (g.respawn > 0) {
      if (!down) { down = true; ++fails[p.health > 0 ? 'gate' : carried ? 'after' : 'before']; if (++tried > tries) return {won: false, tries, fails, share: 0}; path = []; enemy = null; fire = false; }
      g.update(DT, input);
      if (g.respawn <= 0) { if (p.x < -20) Object.assign(p, {x: -14, y: 0, yaw: 0}); yaw = p.yaw; pitch = p.pitch; drink(); } // whoever went down in front of the gate comes back from the hospital
      continue;
    }
    down = false;
    carried = g.state === 'escaping';
    if (g.state === 'complete') return {won: true, tries: tried, fails, share: g.runSeconds / g.par};
    let best = null, near = 26;
    for (const m of g.machines) { const d = Math.hypot(m.x - p.x, m.y - p.y); if (!m.dead && d < near && g.walls.sees(p.x, p.y, 1.5, m.x, m.y, 1.2)) { near = d; best = m; } }
    if (best && clock >= moveUntil) {
      if (enemy !== best) { enemy = best; since = lastHit = clock; health = best.health; }
      if (best.health < health) { health = best.health; lastHit = clock; }
      if (clock - lastHit > 4) { moveUntil = clock + 2.5; lastHit = clock + 2.5; }
      lastEnemy = clock;
      path = [];
      const has = k => p.owned[k] && (p.ammo[k].mag + p.ammo[k].reserve > 0 || p.ammo[k].reserve < 0), w = has(2) && near < 7 ? 2 : has(3) ? 3 : has(1) && near < 18 ? 1 : 0;
      Object.assign(input, {aim: true, torch: true, right: clock % 1.8 < 0.9 ? 1 : -1, weapon: p.weapon === w ? -1 : w});
      if (clock - since >= player.react) {
        if (clock > nextAim) { nextAim = clock + 0.35; off = [(roll() + roll()) * 0.0157 * player.off, (roll() + roll()) * 0.0157 * player.off]; }
        const cam = g.cam, y = Math.atan2(best.y - cam.y, best.x - cam.x) + off[0], q = Math.atan2(1.15 * (best.size || 1) - cam.z, Math.hypot(best.x - cam.x, best.y - cam.y)) + off[1];
        turn(y, q, player.turn);
        if (clock > nextClick) { fire = Math.abs(angle(yaw - y)) < 0.07 && !fire; nextClick = clock + (!fire ? 0.1 : WEAPONS[p.weapon].automatic || WEAPONS[p.weapon].auto ? 0.6 : player.click); }
        input.fire = fire;
      }
    } else {
      fire = false;
      const full = p.maxHealth * LEVELS[level].regen;
      if (!(p.health < Math.min(90, full - 2) && clock - lastEnemy > 1 && g.gateLeft < 0)) {
        const m = g.maze, inside = m.inside(p.x, p.y), here = inside ? m.at(p.x, p.y) : m.entrance, left = `${g.state} ${g.tokensLeft} ${g.goals().length}`;
        if (left !== goalFor) { goal = -1; goalFor = left; }
        if (!path.length || clock > nextPath) {
          nextPath = clock + 2;
          let to = m.entrance;
          if (g.state !== 'escaping') { if (goal < 0) { const t = g.goals()[0]; goal = t ? m.at(t.x, t.y) : m.box; } to = goal; }
          if (inside && p.health < 95) { let least = 16; for (const t of g.things) if (t.kind === 'health' && m.inside(t.x, t.y)) { const n = m.path(here, m.at(t.x, t.y)).length; if (n < least) { least = n; to = m.at(t.x, t.y); } } }
          path = m.path(here, to);
          if (!path.length) path = [to];
          at = inside ? 1 : 0;
        }
        const m2 = g.maze;
        while (at < path.length && Math.hypot(m2.x(path[at]) - p.x, m2.y(path[at]) - p.y) < (at + 1 === path.length ? 0.6 : 1.3)) ++at;
        const aim = at < path.length ? [m2.x(path[at]), m2.y(path[at])] : g.state === 'escaping' ? [-3, 0] : [m2.x(path[path.length - 1]), m2.y(path[path.length - 1])], y = Math.atan2(aim[1] - p.y, aim[0] - p.x);
        turn(y, -0.07, 9);
        const o = Math.abs(angle(yaw - y));
        if (o < 1.05) input.forward = 1;
        input.sprint = o < 0.52;
      }
    }
    input.yaw = yaw; input.pitch = pitch;
    g.update(DT, input);
    g.events.length = 0;
  }
  return {won: false, tries: tried, fails, share: 0, stuck: [p.x, p.y, g.state]};
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const [level, vault, runs, tries] = process.argv.slice(2, 6).map(Number), help = process.argv[6] || 'none', player = process.argv[7] || 'average', all = Array.from({length: runs}, (_, k) => playHeist({level, vault, seed: 1000 * vault + 77 * k + 13, tries, help: HELP[help], player: PLAYERS[player]}));
  const sum = f => all.reduce((n, r) => n + f(r), 0), won = sum(r => r.won);
  console.log(JSON.stringify({level, vault, help, player, runs, won, first: sum(r => r.won && r.tries === 1), tries: +(sum(r => r.tries) / runs).toFixed(2), before: sum(r => r.fails.before), after: sum(r => r.fails.after), gate: sum(r => r.fails.gate), share: +(sum(r => r.share) / Math.max(1, won)).toFixed(2), stuck: all.filter(r => r.stuck).map(r => r.stuck)}));
}
