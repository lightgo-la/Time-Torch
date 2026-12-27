// An automatic player for the battle royale: goes from corner to corner into the ring, takes what lies there and shoots at whom it sees.
import {Game} from '../../site/play/game.mjs';
import {cornerLine, nearestLine} from '../../site/play/royale.mjs';
import {CX} from '../../site/play/city.mjs';

/** The same numbers in every run, so that a test never fails by bad luck. */
const dice = seed => () => { seed = seed + 0x6D2B79F5 | 0; let t = Math.imul(seed ^ seed >>> 15, 1 | seed); t = t + Math.imul(t ^ t >>> 7, 61 | t) ^ t; return ((t ^ t >>> 14) >>> 0) / 4294967296; };
export function playRoyale(match) {
  const random = Math.random;
  Math.random = dice(match.seed * 1000 + match.level * 31 + match.rivals);
  try { return play(match); } finally { Math.random = random; }
}
/** skill 0 to 1: how fast and how well it aims. Returns {game, events, seconds}. */
function play({level, rivals, seed, skill = 0.6, limit = 900, farm = false, each = null}) {
  const game = new Game({level, rivals, seed, place: 'city', lesson: 99}), p = game.player, events = [], dt = 1 / 40, at = k => cornerLine(k) / 100;
  const input = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
  let i = nearestLine((p.x - CX) * 100), j = nearestLine(p.y * 100), foe = null, find = null, since = 0, wait = 0, off = [0, 0];
  for (let t = 0; t < limit && game.state !== 'complete'; t += dt) {
    const ring = game.royale.ring, far = m => Math.hypot(m.x - p.x, m.y - p.y), inside = (a, b) => Math.hypot(at(a) + CX - ring.nextX, at(b) - ring.nextY) < ring.next;
    if (Math.round(t / dt) % 8 === 0) {
      const best = game.everyMachine.filter(m => !m.dead && far(m) < 42 && game.walls.sees(p.x, p.y, 1.5, m.x, m.y, 1.1 * m.size)).sort((a, b) => far(a) - far(b) - (a.hunting ? 8 : 0) + (b.hunting ? 8 : 0))[0] || null;
      if (best !== foe) { foe = best; since = t; }
      off = [(Math.random() - 0.5) * 0.09 * (1 - skill), (Math.random() - 0.5) * 0.06 * (1 - skill)];
    }
    const tx = at(i) + CX, ty = at(j), left = Math.hypot(tx - p.x, ty - p.y), late = game.royale.way().far > 0;
    if (left < 0.8 && (wait -= dt) <= 0) {
      let a = i, b = j;
      const item = game.things.filter(o => Math.hypot(o.x - p.x, o.y - p.y) < 75 && (o.kind === 'health' ? p.health < 100 : true)).sort((c, d) => Math.hypot(c.x - p.x, c.y - p.y) - Math.hypot(d.x - p.x, d.y - p.y))[0];
      const goal = late ? [ring.nextX, ring.nextY] : item ? [item.x, item.y] : null;
      if (goal) { const x = goal[0] - tx, y = goal[1] - ty; if (Math.abs(x) > 3 && (Math.abs(y) < 3 || Math.random() < 0.5)) a += Math.sign(x); else if (Math.abs(y) > 3) b += Math.sign(y); } else { wait = 2; if (Math.random() < 0.4) { const w = Math.floor(Math.random() * 4); a += (w === 0) - (w === 1); b += (w === 2) - (w === 3); } }
      a = Math.max(0, Math.min(15, a)); b = Math.max(0, Math.min(15, b));
      if (late || inside(a, b)) { i = a; j = b; }
    }
    let aim = [at(i) + CX, at(j)];
    // Two who see each other through two doors could shoot for ever: after a while it goes there. With farm it also looks into the houses.
    if (foe && t - since > 12) aim = game.indoors.way(p.x, p.y, foe.x, foe.y, p.z, foe.z);
    else if (farm && !foe && !late) {
      if (!find || find.gone || Math.hypot(find.x - p.x, find.y - p.y) > 40) find = game.things.filter(o => o.indoors && !o.gone && Math.hypot(o.x - p.x, o.y - p.y) < 25 && (o.kind !== 'health' || p.health < 100)).sort((c, d) => Math.hypot(c.x - p.x, c.y - p.y) - Math.hypot(d.x - p.x, d.y - p.y))[0] || null;
      if (find) aim = game.indoors.way(p.x, p.y, find.x, find.y, p.z, find.z);
    }
    if (!find && aim[0] === at(i) + CX) aim = game.indoors.way(p.x, p.y, ...aim, p.z);
    const walk = Math.atan2(aim[1] - p.y, aim[0] - p.x);
    input.fire = input.aim = false;
    if (foe && !foe.dead) {
      const c = game.cam, dx = foe.x - c.x, dy = foe.y - c.y;
      input.yaw = Math.atan2(dy, dx) + off[0];
      input.pitch = Math.atan2(1.1 * foe.size + foe.z - c.z, Math.hypot(dx, dy)) + off[1];
      input.aim = t - since > 0.2;
      input.fire = t - since > 0.7 - 0.45 * skill && t * 10 % 2 < 1;
    } else { input.yaw = walk; input.pitch = -0.05; }
    input.sprint = !foe || late;
    const go = left < 0.4 && Math.hypot(aim[0] - tx, aim[1] - ty) < 0.1 ? 0 : 1;
    input.forward = Math.cos(walk - input.yaw) * go;
    input.right = Math.sin(walk - input.yaw) * go;
    input.weapon = (foe && far(foe) < 9 ? [2, 1, 3, 0] : [3, 1, 0, 2]).find(k => p.owned[k] && p.ammo[k].mag + Math.max(0, p.ammo[k].reserve) > 0) ?? 0;
    game.update(dt, input);
    events.push(...game.events.splice(0));
    if (each) each(game, t);
  }
  return {game, events, result: game.royale.result};
}
