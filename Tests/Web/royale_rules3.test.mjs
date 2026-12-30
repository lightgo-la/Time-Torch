// Every third match of the battle royale, compared with the C++ version (royale_rules.mjs).
import test from 'node:test';
import {wholeMatches} from './royale_rules.mjs';

test('whole matches with 50 to 1500 rivals on many levels equal the C++ version, part 3 of 3', () => wholeMatches(2, 3));
