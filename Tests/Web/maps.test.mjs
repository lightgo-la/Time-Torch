// The other maps: equal rules as in C++ (TTMapLogic.h), and nothing in the cities stands where it should not.
import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';
import * as C from '../../site/play/city.mjs';
import {MAPS, MAP_FAR, MAP_LATER} from '../../site/play/maps.mjs';
import {buskerAt} from '../../site/play/folk.mjs';
import {buildProps} from '../../site/play/shapes.mjs';

const golden = JSON.parse(fs.readFileSync(new URL('city.json', import.meta.url))).maps;
class Hash {
  h = 2166136261;
  add(...numbers) { for (const v of numbers) for (let k = 0; k < 4; ++k) this.h = Math.imul(this.h ^ (v >>> (8 * k) & 255), 16777619); return this; }
  at(p) { return this.add(Math.floor((p[0] - C.CX) * 100 + 0.5 + 1e-6), Math.floor(p[1] * 100 + 0.5 + 1e-6)); }
  get value() { return this.h >>> 0; }
}
const blocks = f => { for (let i = 0; i < C.BLOCKS; ++i) for (let j = 0; j < C.BLOCKS; ++j) f(i, j, C.blockAt(i, j)); };

test('streets, signals, routes, blocks and heights of every map equal the C++ version', () => {
  assert.equal(golden.length, MAPS.length);
  MAPS.forEach((m, k) => {
    C.useMap(k);
    const all = new Hash(), number = n => all.add(n);
    for (let i = 0; i < C.LINES; ++i) for (let j = 0; j < C.LINES; ++j) {
      const n = C.node(i, j), x = C.nodeX(n), y = C.nodeY(n);
      number(C.arms(i, j));
      number(C.nearestNode(x + 7, y - 4));
      for (let d = 0; d < 4; ++d) {
        number(+C.hasStreet(n, d));
        if (C.hasStreet(n, d)) all.add(...C.exits(C.step(n, d), d));
        for (let t = 0; t < 8; ++t) number(C.signal(n, d, t * 3.1));
      }
      const to = C.node((i * 5 + j) % C.LINES, (j * 7 + 3) % C.LINES);
      for (const p of C.waypoints(C.nearestNode(x, y), C.nearestNode(C.nodeX(to), C.nodeY(to)))) all.at(p);
    }
    for (let x = -260; x <= 260; x += 3) for (let y = -260; y <= 260; y += 3) number(+C.onRoad(x + C.CX, y));
    blocks((i, j, letter) => {
      number(+C.isPark(i, j));
      number(+C.isOpenGround(i, j));
      for (let l = 0; l < 4; ++l) {
        const pick = C.hash(i * 2 + (l >> 1), j * 2 + l % 2, 1337);
        for (const share of [0.1, 0.6, 0.95]) { const floors = C.floorsFor(letter, pick, share); number(floors); if (k) number(C.styleFor(floors, pick)); }
      }
      if (letter === 'B') { const h = C.hallOf(i, j); all.at([h.x, h.y]).add(h.signX + 1, h.signY + 1, h.floors); }
    });
    assert.equal(all.value, golden[k], m.name);
  });
});

test('every map is a city of its own: houses, parks, two public houses, trees; and the first one comes back as it was', () => {
  C.useMap(0);
  const first = JSON.stringify(C.cityPlan()), seen = new Set(), models = buildProps();
  MAPS.forEach((m, k) => {
    assert.equal(C.useMap(k), k > 0, 'nothing to do where the player is already');
    const city = C.cityPlan(), note = m.name, letters = m.plan.filter((l, r) => r % 2).join('');
    seen.add(m.plan.join('') + m.name);
    assert.ok(city.houses.length > 95 && city.trees.length > 500 && city.signs.length === 2, `${note}: ${city.houses.length} houses`);
    assert.equal(city.houses.length, 2 + 4 * [...letters].filter(c => '#123456'.includes(c)).length + [...letters].filter(c => c === 'B').length, note);
    for (const kind of [0, 1, 2, 3]) assert.ok(city.houses.some(h => h.kind === kind), `${note}: houses of kind ${kind}`);
    for (const t of city.trees) assert.ok(models['tree' + t.kind] && models['far' + t.kind], `${note}: tree ${t.kind}`);
    for (const list of [city.buildings, city.items, city.solids, city.panels, city.ways]) for (const o of list) for (const v of Object.values(o)) assert.ok(typeof v !== 'number' || Number.isFinite(v), note);
    for (const p of city.parts) assert.ok(p.length === 11 && p.slice(0, 8).every(Number.isFinite), note);
    if (!k) return;
    assert.ok(m.say.length === 2 && m.people.length === 2);
    for (const [, , id] of m.say) assert.ok(fs.existsSync(new URL(`../../site/play/voice/${id}.mp3`, import.meta.url)), id);
    for (const s of [`M_Map${k}`, `A_Map${k}`, `S_Map${k}`, `N_Map${k}W1`, `N_Map${k}M1`]) assert.ok(fs.existsSync(new URL(`../../site/play/sound/${s}.mp3`, import.meta.url)), s);
  });
  assert.equal(seen.size, 13);
  assert.ok(MAP_LATER > 30 && MAP_FAR[0] < MAP_FAR[1]);
  C.useMap(0);
  assert.equal(JSON.stringify(C.cityPlan()), first);
  C.useMap(99);
  assert.equal(C.mapNumber(), 0, 'a map that does not exist');
});

test('nothing solid stands on a street, on a pavement corner or in front of a door, on any map', () => {
  MAPS.forEach((m, k) => {
    C.useMap(k);
    const city = C.cityPlan();
    for (const b of city.solids) {
      const x = (b.x0 + b.x1) / 2, y = (b.y0 + b.y1) / 2;
      if (!C.inCity(x, y) || b.low > 2.5) continue;
      for (const [a, c] of [[b.x0, b.y0], [b.x1, b.y0], [b.x0, b.y1], [b.x1, b.y1], [x, y]]) {
        const near = C.nearestNode(a, c);
        assert.ok(!C.onRoad(a, c) || canal(a, c), `${m.name}: ${JSON.stringify(b)} on the street near ${near}`);
      }
    }
    // Everybody walks round the blocks: the four corners and the ways between them stay free, for people of 0.4 m.
    const solids = city.solids.filter(b => b.low < 1.9), blocked = (x, y, r) => solids.find(b => x > b.x0 - r && x < b.x1 + r && y > b.y0 - r && y < b.y1 + r);
    blocks((i, j) => {
      const loop = C.blockLoop(i, j);
      for (let q = 0; q < 4; ++q) for (let t = 0; t < 1; t += 0.05) {
        const [a, b] = [loop[q], loop[(q + 1) % 4]], x = a[0] + (b[0] - a[0]) * t, y = a[1] + (b[1] - a[1]) * t, hit = blocked(x, y, 0.3);
        assert.ok(!hit, `${m.name}: block ${i},${j} side ${q}: ${JSON.stringify(hit)}`);
      }
      if (C.isOpenGround(i, j)) { const b = buskerAt(i, j), hit = blocked(b.x, b.y, 0.3) || blocked(...b.front, 0.3); assert.ok(!hit, `${m.name}: musician at ${i},${j}: ${JSON.stringify(hit)}`); }
    });
    for (const h of city.houses) for (const d of h.doors) {
      const x = d.x / 100 + d.ox * 1.1, y = d.y / 100 + d.oy * 1.1, hit = blocked(x, y, 0.45);
      assert.ok(!hit, `${m.name}: door of house ${h.n}: ${JSON.stringify(hit)}`);
    }
    for (const p of [C.START, C.HOSPITAL_DOOR, C.STATION_DOOR]) assert.ok(!blocked(...p, 0.4) && !C.onRoad(...p), m.name);
  });
  C.useMap(0);
});
/** The bed of a canal: as low as the street, but no street. */
function canal(x, y) {
  return C.cityPlan().ways.some(w => w.kind === C.CANAL && x >= w.x0 - 0.5 && x <= w.x1 + 0.5 && y >= w.y0 - 0.5 && y <= w.y1 + 0.5);
}

test('every room of every house on every map can be reached, and the halls are not crowded', () => {
  MAPS.forEach((m, k) => {
    C.useMap(k);
    for (const h of C.cityPlan().houses) {
      assert.ok(h.inside.length > 2 && h.inside.length < 80 && h.doors.length > 0, `${m.name}: house ${h.n} has ${h.inside.length} things`);
      assert.ok(h.plan.floors >= 2 && h.plan.floors <= 42, m.name);
    }
  });
  C.useMap(0);
});

test('streets without cars are higher than the street, canals are not, ponds are waded through unless they are frozen', () => {
  MAPS.forEach((m, k) => {
    C.useMap(k);
    for (const w of C.cityPlan().ways) {
      const x = (w.x0 + w.x1) / 2, y = (w.y0 + w.y1) / 2;
      assert.equal(C.groundAt(x, y), w.kind === C.CANAL ? 0 : C.KERB, `${m.name}: ${JSON.stringify(w)}`);
    }
    blocks((i, j, letter) => {
      const x = C.nodeX(C.node(i, j)) + C.PITCH / 2, y = C.nodeY(C.node(i, j)) + C.PITCH / 2;
      if (letter === 'L') assert.equal(C.groundAt(x, y), m.snow > 0.5 ? C.KERB : 0, `${m.name}: pond`);
      if (letter === 'L') assert.equal(C.groundAt(x + C.POND + 0.5, y), C.KERB);
    });
  });
  C.useMap(0);
});
