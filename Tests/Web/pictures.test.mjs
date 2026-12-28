// The drawings of Scripts/drawings on their pictures: right number, right size, for both editions.
import test from 'node:test';
import assert from 'node:assert/strict';
import {readFileSync, statSync} from 'node:fs';
import {fileURLToPath} from 'node:url';
import * as S from '../../site/play/street.mjs';

const file = name => fileURLToPath(new URL('../../' + name, import.meta.url));
const png = name => { const b = readFileSync(file(name)); assert.equal(b.toString('latin1', 1, 4), 'PNG'); return [b.readUInt32BE(16), b.readUInt32BE(20)]; };
/** The size of a JPEG: the first frame header. */
const jpg = name => {
  const b = readFileSync(file(name));
  for (let k = 2; k < b.length; k += 2 + b.readUInt16BE(k + 2)) if (b[k] === 0xff && b[k + 1] >= 0xc0 && b[k + 1] <= 0xc2) return [b.readUInt16BE(k + 7), b.readUInt16BE(k + 5)];
};

test('the pictures have the size the places are counted for', () => {
  assert.deepEqual(png('Textures/T_Icons.png'), [1024, 1024]);
  assert.deepEqual(png('Textures/T_Signs.png'), [2048, 2048]);
  assert.deepEqual(png('Textures/T_Posters.png'), [2048, 2048]);
  assert.deepEqual(png('Textures/T_Modes.png'), [1024, 2048]);
  assert.deepEqual(png('site/play/pic/icons.png'), [1024, 1024]);
  for (const name of ['signs', 'posters']) { const [w, h] = jpg(`site/play/pic/${name}.jpg`); assert.ok(w === h && w >= 1024); }
  let bytes = 0;
  for (const name of ['icons.png', 'signs.jpg', 'posters.jpg', 'heist.jpg', 'zombies.jpg', 'royale.jpg']) bytes += statSync(file('site/play/pic/' + name)).size;
  assert.ok(bytes < 1.6e6, 'the browser edition stays quick to load');
});

test('every drawing has a place, and every place a drawing', () => {
  const drawn = readFileSync(file('Scripts/drawings/street.py'), 'utf8');
  assert.equal(drawn.match(/^SHOPS = \(([\s\S]*?)\)$/m)[1].match(/'[^']+'|"[^"]+"/g).length, S.SHOPS);
  for (const [cell, n] of [[S.shopCell, S.SHOPS], [S.boardCell, S.BOARDS], [S.posterCell, S.POSTERS]]) {
    const all = Array.from({length: n}, (_, k) => cell(k));
    assert.equal(new Set(all.map(String)).size, n);
    for (const [x, y, w, h] of all) assert.ok(x >= 0 && y >= 0 && w > 0 && h > 0 && x + w <= 1 && y + h <= 1);
  }
  for (const id of ['heist', 'zombies', 'royale']) assert.deepEqual(jpg(`site/play/pic/${id}.jpg`), [960, 540]);
});
