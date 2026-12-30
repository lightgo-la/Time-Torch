// Matches with 500 and 1000 rivals, beside crowds.test.mjs.
import test from 'node:test';
import {fourMatches} from './matches.mjs';

test('matches with 500 rivals, and more with 1000, end', () => { console.log('  500:', JSON.stringify(fourMatches(5, 500)), '1000:', JSON.stringify(fourMatches(5, 1000, [33, 44]))); });
