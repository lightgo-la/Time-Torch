// Whole matches of the battle royale in the browser game: the first levels are friendly.
import test from 'node:test';
import assert from 'node:assert/strict';
import {fourMatches} from './matches.mjs';

test('BATTLE ROYALE in the browser: every match ends, the first levels can be won', () => {
  const places = {}, danger = [];
  for (const [level, rivals] of [[0, 50], [0, 100], [5, 50], [5, 200]]) { const four = fourMatches(level, rivals); places[`${level}/${rivals}`] = four.place; if (!level) danger.push(four.danger); }
  console.log(' ', JSON.stringify(places), JSON.stringify(danger));
  assert.ok(places['0/50'] < 5 && places['0/100'] < 8, 'BEGINNER 1 is friendly');
  assert.ok((danger[0] + danger[1]) / 2 < 0.45, `the player loses ${danger} of the health per minute`);
});
