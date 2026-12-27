// Whole matches of the battle royale with a player that is steered by the test. Used by royale.test.mjs and crowds.test.mjs.
import assert from 'node:assert/strict';
import {playRoyale} from './royale_bot.mjs';

/** Four matches. Checks that each ends properly; returns the mean place and how fast the player lost health: shares of all of it per minute. */
export function fourMatches(level, rivals, seeds = [11, 22, 33, 44]) {
  let sum = 0, lost = 0, minutes = 0;
  for (const seed of seeds) {
    const {game, events, result: r} = playRoyale({level, rivals, seed, skill: 0.3}), at = `level ${level}, ${rivals} rivals, seed ${seed}`;
    assert.ok(r, `${at}: the match ends`);
    assert.ok(r.place >= 1 && r.place <= rivals + 1 && r.seconds < 860, `${at}: place ${r.place} after ${r.seconds} s`);
    assert.equal(events.filter(e => e.type === 'royale').length, 1, `${at}: one result`);
    assert.ok(r.place > 1 === game.player.dead, `${at}: who stands has won`);
    assert.equal(game.royale.alive, r.place - 1, at);
    for (const p of [game.player, ...game.royale.bodies]) assert.ok(Number.isFinite(p.x + p.y + p.z), `${at}: numbers stay finite`);
    sum += r.place;
    lost += events.filter(e => e.type === 'hurt' && !e.burns).reduce((a, e) => a + e.damage, 0) / game.player.maxHealth;
    minutes += r.seconds / 60;
  }
  return {place: sum / seeds.length, danger: lost / minutes};
}
