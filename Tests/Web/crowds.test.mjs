// The largest crowds of the battle royale, in a file of their own so that they run beside the other tests: 1500 rivals are machines, zombies and people.
import test from 'node:test';
import assert from 'node:assert/strict';
import {Game} from '../../site/play/game.mjs';
import {ROYALE, CALLS} from '../../site/play/data.mjs';
import {whoFor} from '../../site/play/royale.mjs';
import {voiceOf} from '../../site/play/rules.mjs';
import {fourMatches} from './matches.mjs';

test('500 machines, 500 zombies and 500 people: twelve characters with their own clothes and voices', () => {
  const g = new Game({level: 5, rivals: 1500, seed: 5, place: 'city', lesson: 99}), all = g.royale.bodies, people = all.filter(m => m.person);
  assert.equal(whoFor(1500), '500 machines, 500 zombies and 500 people');
  assert.deepEqual([all.filter(m => !m.zombie && !m.person).length, all.filter(m => m.zombie).length, people.length], [500, 500, 500]);
  for (let k = 0; k < ROYALE.characters.length; ++k) {
    const some = people.filter(m => m.who === k), {look, title} = ROYALE.characters[k];
    assert.ok(some.length >= 41 && some.every(m => m.woman === (look.who === 1) && m.person.worn.length === look.worn.length && m.type !== 4), title);
    assert.ok(new Set(some.map(m => m.person.shirt.join())).size > 5, `${title}: not all the same`);
    for (const what of ['Seen', 'Hurt', 'Down', 'Fire', 'Won']) assert.ok(CALLS[voiceOf(some[0]) + what], `${title}: ${what}`);
  }
  assert.ok(new Set(ROYALE.characters.map(c => JSON.stringify(c.look))).size === 12);
  assert.ok(new Set(all.map(voiceOf)).size === 19, '5 kinds of machines, 2 of zombies, 12 characters');
});

test('matches with 1500 rivals end', () => { console.log('  1500:', JSON.stringify(fourMatches(5, 1500, [11, 22]))); });
