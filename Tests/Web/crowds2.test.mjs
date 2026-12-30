// Matches with 1000 rivals, beside crowds.test.mjs.
import test from 'node:test';
import {fourMatches} from './matches.mjs';

test('matches with 1000 rivals end', () => { console.log('  1000:', JSON.stringify(fourMatches(5, 1000, [11, 22]))); });
