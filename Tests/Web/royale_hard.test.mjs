// Whole matches of the battle royale in the browser game: a higher level is harder.
import test from 'node:test';
import assert from 'node:assert/strict';
import {fourMatches} from './matches.mjs';

test('BATTLE ROYALE in the browser: every match ends, a higher level is harder', () => {
  const places = {}, danger = {};
  for (const [level, rivals] of [[0, 50], [12, 100], [24, 50], [24, 100], [24, 200]]) { const four = fourMatches(level, rivals); places[`${level}/${rivals}`] = four.place; (danger[level] ||= []).push(four.danger); }
  console.log(' ', JSON.stringify(places), JSON.stringify(danger));
  // The place depends on luck, even over four matches; how fast the player loses health does not.
  const mean = l => danger[l].reduce((x, y) => x + y) / danger[l].length;
  assert.ok(mean(24) > 2 * mean(0), `MASTER 5 is harder: ${mean(24).toFixed(2)} of the health per minute instead of ${mean(0).toFixed(2)}`);
});
