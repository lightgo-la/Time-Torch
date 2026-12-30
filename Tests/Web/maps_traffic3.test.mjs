// Every third of the other maps, see maps_traffic.mjs.
import test from 'node:test';
import {MAPS} from '../../site/play/maps.mjs';
import {trafficOn} from './maps_traffic.mjs';

test('traffic, people and police on every map for a minute and a half, part 3 of 3', () => trafficOn(MAPS.map((m, k) => k).slice(1).filter(k => k % 3 === 2)));
