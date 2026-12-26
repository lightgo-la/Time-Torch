import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {CUTS, ITEMS, LEVELS, WARDROBE} from '../../site/play/data.mjs';
import {Game} from '../../site/play/game.mjs';
import {WEAR} from '../../site/play/wear.mjs';
import {wearSize} from '../../site/play/shapes.mjs';
import {nextItem, placeOf} from '../../site/play/clothes.mjs';
import {CAP, FACE, OUTFIT, GUNS, NECK, SHOES, THINGS, checkFound, isThing, slotToEmpty, checkLook, dress, earned, isOpen, nextChoice, opened, slots, tiles, toggled} from '../../site/play/wardrobe.mjs';

const none = {vaults: 0, ranks: {}, place: 0}, start = WARDROBE.map(() => 0);

test('the start look is free, rewards are not', () => {
  for (const w of WARDROBE) {
    assert.ok(isOpen(w.choices[0], none));
    assert.ok(w.choices.filter(c => isOpen(c, none)).length >= (WARDROBE.indexOf(w) > GUNS ? 1 : 3));
    for (const c of w.choices) assert.equal(c.how === '', isOpen(c, none));
  }
  assert.equal(CUTS.length, WARDROBE[OUTFIT].choices.length);
});

test('rewards open at the same results as in the Windows version', () => {
  assert.deepEqual(earned(none, {...none, vaults: 2}), []);
  assert.deepEqual(earned(none, {...none, vaults: 3}), ['COURIER']);
  assert.deepEqual(earned(none, {...none, ranks: {4: 4}}), []);
  assert.deepEqual(earned(none, {...none, ranks: {5: 3}}), ['VAULT RUNNER']);
  assert.deepEqual(earned(none, {...none, ranks: {[LEVELS.length - 1]: 4}}).sort(), ['GOLD WEAPONS', 'TIME KEEPER', 'VAULT RUNNER']);
  assert.deepEqual(earned(none, {...none, place: 11}), []);
  assert.deepEqual(earned(none, {...none, place: 10}), ['EMBER WEAPONS']);
  assert.deepEqual(earned(none, {...none, place: 1}), ['LAST ONE', 'EMBER WEAPONS']);
});

test('every choice can be reached, in explorer mode without the rewards of the battle royale', () => {
  for (const explorer of [false, true]) for (const s of slots(explorer)) {
    const seen = new Set(); let at = 0;
    do { const to = nextChoice(s, at, 1, explorer); assert.equal(nextChoice(s, to, -1, explorer), at); at = to; seen.add(at); } while (at);
    assert.equal(seen.size, WARDROBE[s].choices.filter(c => !explorer || c.need[0] !== 3).length);
  }
  assert.ok(!slots(true).includes(GUNS) && !slots(false).includes(FACE));
});

test('a damaged or locked look falls back to the start', () => {
  for (const bad of [null, {}, 'x', [], [99, -1, 1.5, '2', null, NaN, {}, 99]]) assert.deepEqual(checkLook(bad, none), start);
  const look = start.map((v, s) => s === OUTFIT ? 4 : s === 1 ? 2 : 0);
  assert.equal(checkLook(look, none)[OUTFIT], 0);
  assert.equal(checkLook(look, none)[1], 2);
  assert.deepEqual(checkLook(look, {...none, vaults: 3}), look);
});

test('every look gives numbers for the picture', () => {
  WARDROBE.forEach((w, s) => w.choices.forEach((_, k) => {
    const d = dress(start.map((v, i) => i === s ? k : v));
    for (const c of [d.hair, d.skin, d.shirt, d.pants, d.trim, d.cap || [0, 0, 0], d.gun || [0, 0, 0]]) assert.ok(c.length === 3 && c.every(Number.isFinite));
    assert.ok([0, 1, 2].includes(d.piping) && Number.isFinite(d.glow) && d.wears < 32);
  }));
});

test('a result opens something once', () => {
  const state = {cleared: 2, ranks: {}, place: 0}, progress = () => ({vaults: state.cleared, ranks: {...state.ranks}, place: state.place, found: []});
  assert.deepEqual(opened(progress, () => { ++state.cleared; }), ['COURIER']);
  assert.deepEqual(opened(progress, () => { ++state.cleared; }), []);
  assert.deepEqual(opened(progress, () => { state.place = 10; }), ['EMBER WEAPONS']);
  assert.deepEqual(opened(progress, () => { state.place = 9; }), []);
});

// ---- things that lie around ----------------------------------------------------------------------

const idle = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
const run = (g, seconds) => { for (let t = 0; t < seconds; t += 1 / 30) g.update(1 / 30, idle); };

test('every item has a place in the wardrobe and a shape', () => {
  for (let id = 0; id < ITEMS.count; ++id) {
    const {slot, choice} = placeOf(id), c = WARDROBE[slot].choices[choice];
    assert.ok(isThing(slot) && WEAR[c.shape], c.name);
    const {middle, size} = wearSize(c.shape);
    assert.ok(middle.every(Number.isFinite) && size >= 0.8 && size <= 2.2);
    assert.ok(!isOpen(c, none) && isOpen(c, {...none, found: [id]}));
  }
  assert.equal(placeOf(ITEMS.count), null);
  assert.deepEqual(checkFound([3, 3, -1, 99, '4', 1.5, 7]), [3, 7]);
  assert.deepEqual(checkFound('x'), []);
});

test('what is missing comes first, and nothing twice', () => {
  const found = [];
  for (let k = 0; k < ITEMS.count; ++k) { const id = nextItem(found, [], k * 977 + 5); assert.ok(!found.includes(id)); found.push(id); }
  assert.equal(nextItem(found, found, 7), 7);
  assert.equal(nextItem([], found.filter(k => k !== 3), 12345), 3);
});

test('the key takes off what was put on last, then from the outside to the inside', () => {
  const look = start.slice();
  assert.equal(slotToEmpty(look, -1), -1);
  look[6] = 2; // a plain cap stays in the wardrobe
  assert.equal(slotToEmpty(look, 6), -1);
  look[NECK] = 1; look[SHOES] = 2;
  assert.equal(slotToEmpty(look, SHOES), SHOES);
  assert.equal(slotToEmpty(look, -1), NECK);
});

test('the character window has a tile for every item, row by row from head to foot', () => {
  const all = tiles();
  assert.deepEqual(all.map(k => k.id).sort((a, b) => a - b), [...Array(ITEMS.count).keys()]);
  assert.deepEqual([...new Set(all.map(k => k.slot))], THINGS);
  for (const s of THINGS) { const row = all.filter(k => k.slot === s); assert.ok(isThing(s) && row.length >= 3 && row.length <= 4, 'the page has four columns'); }
  for (const k of all) { assert.deepEqual(placeOf(k.id), {slot: k.slot, choice: k.choice}); assert.equal(toggled(toggled(0, k.choice), k.choice), 0); }
  assert.equal(toggled(all[0].choice, all[1].choice), all[1].choice);
  assert.equal(all[0].slot, CAP);
});

test('things put down in a row do not lie in each other', () => {
  const g = new Game({level: 5, seed: 7, place: 'city', lesson: 99});
  run(g, 0.2);
  g.clothes.list.length = 0;
  for (const id of [0, 4, 7, 10, 13]) g.clothes.putDown(id);
  const at = g.clothes.list;
  assert.equal(at.length, 5);
  for (const a of at) for (const b of at) if (a !== b) assert.ok(Math.hypot(a.x - b.x, a.y - b.y) > 0.5, `${a.id} and ${b.id} lie apart`);
});

test('items lie in the streets and in the maze, are taken by walking over them and can be put down', () => {
  for (const options of [{}, {explorer: true}, {zombies: true}, {rivals: 50}]) {
    const g = new Game({level: 5, seed: 7, place: 'city', lesson: 99, ...options});
    run(g, 0.2);
    const street = g.clothes.list.filter(c => c.street);
    assert.equal(street.length, ITEMS.city);
    assert.ok(street.filter(c => Math.hypot(c.x - g.player.x, c.y - g.player.y) < 91).length >= 3, 'some are near');
    assert.equal(g.clothes.list.filter(c => c.maze).length, options.rivals ? 0 : 1);
    assert.equal(new Set(g.clothes.list.map(c => c.id)).size, Math.min(ITEMS.count, g.clothes.list.length), 'nothing twice, as long as there is something else');
    if (options.rivals) continue; // somebody may shoot
    const c = street[0], near = {x: c.x, y: c.y};
    Object.assign(g.player, near); g.events.length = 0;
    run(g, 0.1);
    assert.ok(g.events.some(e => e.type === 'clothes' && e.id === c.id) && g.clothes.found.has(c.id) && !g.clothes.list.includes(c));
    g.clothes.putDown(c.id); g.events.length = 0;
    run(g, 0.5);
    assert.ok(!g.events.some(e => e.type === 'clothes'), 'it stays on the ground at first');
    const at = g.clothes.list.find(k => k.id === c.id && k.held); // the same may lie somewhere else as well
    assert.ok(at && Math.hypot(at.x - g.player.x, at.y - g.player.y) < 2);
    g.player.x += 4; run(g, 0.1);
    Object.assign(g.player, {x: at.x, y: at.y}); run(g, 0.1);
    assert.ok(g.events.some(e => e.type === 'clothes' && e.id === c.id), 'after a few steps it can be taken again');
  }
});

test('a rewind puts one new item into the maze, not two', () => {
  const g = new Game({level: 5, seed: 7, lesson: 99});
  g.populate(); g.populate();
  assert.equal(g.clothes.list.filter(c => c.maze).length, 1);
});

test('the shapes stay readable for the art scripts', () => {
  const text = readFileSync(new URL('../../site/play/wear.mjs', import.meta.url), 'utf8');
  assert.deepEqual(JSON.parse(text.split('export const WEAR =')[1]), WEAR);
});
