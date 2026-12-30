// One more match with 1500 rivals, beside crowds.test.mjs.
import test from 'node:test';
import {fourMatches} from './matches.mjs';

test('another match with 1500 rivals ends', () => { console.log('  1500:', JSON.stringify(fourMatches(5, 1500, [22]))); });
