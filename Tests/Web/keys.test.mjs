// Other keys for the actions of the game, in the browser edition.
import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync} from 'node:fs';
import {KEYS} from '../../site/play/data.mjs';
import * as K from '../../site/play/keys.mjs';

const at = id => KEYS.actions.findIndex(a => a.id === id);

test('from the start every key means itself', () => {
  for (const [, code] of KEYS.keys) assert.equal(K.means(K.first(), code), code);
  for (const code of ['Escape', 'KeyP', 'KeyT', 'Digit3', 'ControlLeft', 'ShiftRight', 'F5']) { assert.equal(K.means(K.first(), code), code); assert.equal(K.nameOf(code), undefined); }
});
test('a free key takes over, a used one changes places', () => {
  let list = K.assign(K.first(), at('torch'), 'E');
  assert.equal(K.means(list, 'KeyE'), 'KeyQ');
  assert.equal(K.means(list, 'KeyQ'), '');
  list = K.assign(list, at('run'), 'F');
  assert.equal(K.means(list, 'KeyF'), 'ShiftLeft');
  assert.equal(K.means(list, 'ShiftLeft'), 'KeyF');
  assert.equal(K.written('Hold [Q], then [F] or [Shift] - not [LT] or [1]', list), 'Hold [E], then [Shift] or [F] - not [LT] or [1]');
  assert.equal(K.keyOf(list, 'use'), 'Shift');
  assert.deepEqual(K.checked(list), list);
  assert.deepEqual(K.assign(list, 0, 'P'), list, 'P stays what it is');
});
test('damaged settings do no harm', () => {
  for (const bad of [null, 'x', [], ['S'], [1, 2], Array(99).fill('Q')]) assert.deepEqual(K.checked(bad), K.first());
});
test('every key the game asks for belongs to an action, or cannot be changed', () => {
  const main = readFileSync(new URL('../../site/play/main.mjs', import.meta.url), 'utf8'), first = new Set(KEYS.actions.map(a => new Map(KEYS.keys).get(a.key)));
  const asked = new Set([...main.matchAll(/(?:(?<!e\.)\bcode === |\bk\()'([A-Z]\w+)'/g)].map(m => m[1]));
  assert.ok(asked.size > 15, [...asked].join(' '));
  for (const code of asked) assert.ok(first.has(code) || ['Escape', 'KeyP', 'KeyT', 'ShiftRight'].includes(code) || code.startsWith('Arrow'), code);
  for (const code of first) assert.ok(asked.has(code), `${code} does nothing`);
});
