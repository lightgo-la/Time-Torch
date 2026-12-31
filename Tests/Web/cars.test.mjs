// The kinds of vehicles of the browser edition (TTCarLogic.h): every one drives, brakes and turns, trailers follow, riders sit where they should.
import test from 'node:test';
import assert from 'node:assert/strict';
import * as C from '../../site/play/city.mjs';
import {CARS, KERB, LONG, TRAILERS} from '../../site/play/data.mjs';
import {SHAPES} from '../../site/play/cars.mjs';
import {Game} from '../../site/play/game.mjs';
import {buildProps} from '../../site/play/shapes.mjs';
import {pose} from '../../site/play/bodies.mjs';
import {Car, MODELS, Person, parkedKind, pickKind, throttleFor} from '../../site/play/traffic.mjs';

const STILL = {forward: 0, right: 0, yaw: 0, pitch: 0, weapon: -1};
const angle = a => Math.atan2(Math.sin(a), Math.cos(a));

test('every kind: how fast it gets, how long it takes to stop, how wide it turns', () => {
  const lines = [];
  CARS.forEach((K, n) => {
    const car = new Car(0, 0, 0, false, n);
    car.brake = false; car.throttle = 1;
    let quick = 0;
    for (let k = 0; k < 60 * 60; ++k) { car.drive(1 / 60); if (!quick && car.fast > 10) quick = k / 60; }
    const top = car.fast;
    assert.ok(Math.abs(car.yaw) < 0.01 && Math.abs(car.y) < 0.5, `${K.name} drives straight on`);
    assert.ok(top > (C.inSpace() ? 8 : 9) && top < 60, `${K.name}: ${top} m/s`);
    car.throttle = -1;
    const from = car.x, fast = car.fast;
    for (let k = 0; k < 60 * 30 && car.speed > 0.9; ++k) car.drive(1 / 60);
    const stop = car.x - from;
    assert.ok(stop < fast * fast / 2 / (K.brake * 0.7) + 2, `${K.name}: ${stop} m to stop from ${fast} m/s`);
    Object.assign(car, {x: 0, y: 0, yaw: 0, turned: 0, vx: 6, vy: 0, spin: 0, steer: 0, wheel: 1});
    let x0 = 0, x1 = 0, y1 = 0;
    for (let k = 0; k < 60 * 25; ++k) {
      car.throttle = throttleFor(6, car.speed); car.drive(1 / 60);
      x0 = Math.min(x0, car.x); x1 = Math.max(x1, car.x); y1 = Math.max(y1, car.y);
      if (K.trailer >= 0) assert.ok(Math.abs(angle(car.turned - car.yaw)) <= LONG.fold + 1e-6);
    }
    assert.ok(y1 > 3 && y1 < 32, `${K.name}: a circle of ${y1} m`);
    if (K.trailer >= 0) assert.ok(Math.abs(angle(car.turned - car.yaw)) > 0.2, 'the trailer cuts the corner');
    if (!K.track) assert.ok(car.lean < -0.1, 'something on two wheels leans into the curve');
    lines.push(`${K.name} ${(top * 3.6).toFixed(0)} km/h, 0-36 in ${quick.toFixed(1)} s, circle ${y1.toFixed(0)} m`);
  });
  console.log('  ' + lines.join('\n  '));
});

test('a trailer comes back behind the tractor when it goes straight on', () => {
  for (const n of CARS.flatMap((k, n) => k.trailer >= 0 ? [n] : [])) {
    const car = new Car(0, 0, 0, false, n);
    Object.assign(car, {turned: -0.8, brake: false});
    for (let k = 0; k < 60 * 12; ++k) { car.throttle = throttleFor(8, car.speed); car.drive(1 / 60); }
    assert.ok(Math.abs(angle(car.turned - car.yaw)) < 0.05, `${angle(car.turned - car.yaw)}`);
    const [hx, hy] = car.hitch, end = car.rounds().at(-1), T = TRAILERS[CARS[n].trailer];
    assert.ok(Math.abs(Math.hypot(end[0] - hx, end[1] - hy) - (T.tail - T.wide)) < 1e-6, 'its end is as far behind the hitch as it is long');
    assert.ok(car.covers(hx - 6, hy, 0) && !car.covers(hx - 6, hy + 3, 0) && !car.covers(hx - T.tail - 1, hy, 0));
    // A shot from the side hits the load, one below it between the axles goes through.
    assert.ok(Number.isFinite(car.ray(hx - 2.2, hy + 6, 2.4, 0, -1, 0)) && !Number.isFinite(car.ray(hx - 2.2, hy + 6, 0.6, 0, -1, 0)));
  }
});

test('the shapes: all there, all finite, as large as the table says', () => {
  const all = buildProps();
  for (const K of CARS.slice(5)) assert.ok(all['car' + K.shape], K.shape);
  for (const T of TRAILERS) assert.ok(all['car' + T.shape], T.shape);
  for (const name of Object.keys(SHAPES)) {
    const m = all['car' + name], low = [1e9, 1e9, 1e9], high = [-1e9, -1e9, -1e9];
    for (let i = 0; i < m.pos.length; ++i) { assert.ok(Number.isFinite(m.pos[i])); low[i % 3] = Math.min(low[i % 3], m.pos[i]); high[i % 3] = Math.max(high[i % 3], m.pos[i]); }
    const K = CARS.find(k => k.shape === name);
    if (!K) continue;
    assert.ok(high[0] < K.long + 0.32 && low[0] > -K.long - 0.32 && high[0] > K.long - 0.35 && low[0] < -K.long + 0.35, `${name} from ${low[0]} to ${high[0]}, half length ${K.long}`);
    assert.ok(high[1] < K.wide + 0.36 && Math.abs(high[1] + low[1]) < 0.4, `${name}: ${high[1]} wide`);
    assert.ok(low[2] > -0.02 && low[2] < 1.1 && high[2] > K.high - 0.5, `${name}: ${low[2]} to ${high[2]} high`);
  }
});

test('who comes along: cars and trucks on Earth, rovers in space, all of them now and then', () => {
  for (const space of [false, true]) {
    const count = CARS.map(() => 0);
    for (let r = 0; r < 20000; ++r) ++count[pickKind(space, r, true)];
    CARS.forEach((K, n) => assert.equal(count[n] > 0, (space ? K.space : K.earth) > 0, K.name));
    for (let r = 0; r < 500; ++r) assert.equal(CARS[pickKind(space, r, false)].trailer, -1);
    for (let place = 0; place < 8; ++place) for (let r = 0; r < 40; ++r) { const K = CARS[parkedKind(space, place, r)]; assert.ok((space ? K.space : K.earth) > 0 && K.trailer < 0); }
    assert.ok(KERB[space ? 1 : 0].every(list => CARS[list[1]].seat === 1), 'something with a saddle always stands near the start');
  }
});

test('a rider sits on the saddle, the hands at the bars, the feet on the rests', () => {
  for (const K of CARS.filter(k => k.seat)) for (const steer of [-0.4, 0, 0.4]) {
    const j = pose({ride: K.ride, steer, time: 1}), [pelvis, , , , , footL, , , footR] = j.bones;
    assert.equal(j.bones.length, 15);
    for (const b of j.bones) for (const v of b) assert.ok(Number.isFinite(v));
    assert.ok(Math.hypot(pelvis[9] - K.ride.hip[0], pelvis[10] - K.ride.hip[1], pelvis[11] - K.ride.hip[2]) < 0.01);
    for (const [hand, s] of [[j.left, -1], [j.right, 1]]) assert.ok(Math.hypot(hand[0] - K.ride.hand[0], hand[1] - K.ride.hip[1] - s * K.ride.hand[1], hand[2] - K.ride.hand[2]) < 0.24, `${K.name}: a hand ${hand.map(v => v.toFixed(2))}`);
    for (const [f, s] of [[footL, -1], [footR, 1]]) assert.ok(Math.hypot(f[9] - K.ride.foot[0], f[10] - K.ride.hip[1] - s * K.ride.foot[1]) < 0.12, `${K.name}: a foot`);
  }
});

test('the player gets on and in, drives and gets off beside it; who was riding stands there', () => {
  for (let n = 0; n < CARS.length; ++n) {
    const g = new Game({level: 3, seed: 40 + n, place: 'city'}), T = g.traffic, p = g.player, a = C.node(4, 4), [x, y] = C.lanePoint(a, C.step(a, 0), 0.5);
    T.cars = []; T.people = []; T.spawnCar = () => {}; T.spawnPerson = T.spawnPerson && (() => {});
    const c = new Car(x, y, Math.atan2(C.DIR[0][1], C.DIR[0][0]), false, n);
    T.cars.push(c);
    Object.assign(c, {driver: true, mode: 'traffic', from: a, to: C.step(a, 0), rider: MODELS[n].seat ? new Person(x, y) : null});
    const rider = c.rider;
    [p.x, p.y] = c.side(true); p.vx = p.vy = 0;
    assert.equal(T.nearest(), c, CARS[n].name);
    T.enter ? T.enter(c) : T.take(c);
    assert.equal(p.car, c);
    if (rider) assert.ok(T.people.includes(rider) && !c.rider, 'the rider stands beside it');
    for (let k = 0; k < 90; ++k) { g.update(1 / 60, {...STILL, forward: 1}); g.events.length = 0; }
    assert.ok(c.fast > 2 && Math.hypot(p.x - c.x, p.y - c.y) < 0.6, `${CARS[n].name}: ${c.fast} m/s`);
    for (let k = 0; k < 240 && c.fast < 6; ++k) g.update(1 / 60, {...STILL, forward: 1});
    g.events.length = 0;
    for (let k = 0; k < 240 && c.fast > 0.1; ++k) g.update(1 / 60, {...STILL, brake: true});
    assert.equal(g.events.filter(e => e.type === 'air').length, CARS[n].motor === 2 ? 1 : 0, `${CARS[n].name}: the air of its brakes`);
    c.vx = c.vy = 0;
    T.leave();
    assert.ok(!p.car && !c.covers(p.x, p.y, 0.3), `${CARS[n].name}: beside it`);
  }
});

test('the heavier one gives way less, and a rider is hurt by a crash', () => {
  const meet = (na, nb) => {
    const g = new Game({level: 3, seed: 9, place: 'city'}), T = g.traffic, a = C.node(4, 4), [x, y] = C.lanePoint(a, C.step(a, 0), 0.5, 0), yaw = Math.atan2(C.DIR[0][1], C.DIR[0][0]);
    const one = new Car(x, y, yaw, false, na), two = new Car(x + Math.cos(yaw) * (MODELS[na].long + MODELS[nb].back + 0.5), y + Math.sin(yaw) * (MODELS[na].long + MODELS[nb].back + 0.5), yaw + Math.PI * 0, false, nb);
    T.cars = [one, two]; T.people = []; T.spawnCar = () => {};
    Object.assign(one, {vx: Math.cos(yaw) * 14, vy: Math.sin(yaw) * 14, brake: false, player: true}); Object.assign(g.player, {car: one, x, y});
    const was = g.player.health;
    for (let k = 0; k < 30; ++k) { g.update(1 / 60, STILL); g.events.length = 0; }
    return {slow: 14 - one.fast, pushed: two.fast, hurt: was - g.player.health};
  };
  const truck = CARS.findIndex(k => k.name === 'DUMP TRUCK'), bike = CARS.findIndex(k => k.name === 'MOTORCYCLE');
  const heavy = meet(truck, 0), light = meet(0, truck), ride = meet(bike, 0);
  assert.ok(heavy.slow < light.slow, `the truck loses ${heavy.slow} m/s, the car ${light.slow}`);
  assert.ok(heavy.pushed > light.pushed);
  assert.equal(heavy.hurt, 0);
  assert.ok(ride.hurt > 5 && ride.hurt <= 40, `${ride.hurt}`);
});

test('a freight truck finds its way through the city for four minutes', () => {
  for (const n of CARS.flatMap((k, n) => k.trailer >= 0 ? [n] : [])) {
    const g = new Game({level: 3, seed: 70 + n, place: 'city'}), T = g.traffic;
    let c = null, far = 0, stood = 0, most = 0, folded = 0;
    const put = () => {
      for (let k = 0; k < 400; ++k) {
        const a = Math.floor(Math.random() * C.LINES * C.LINES), d = Math.floor(Math.random() * 4);
        if (!C.hasStreet(a, d)) continue;
        const b = C.step(a, d), [x, y] = C.lanePoint(a, b, 0.6, MODELS[n].lane);
        if (!T.free(x, y, 11)) continue;
        c = new Car(x, y, Math.atan2(C.DIR[d][1], C.DIR[d][0]), false, n);
        Object.assign(c, {driver: true, mode: 'traffic', brake: false, from: a, to: b});
        if (T.route) T.route(c); T.cars.push(c); return;
      }
    };
    put();
    let [x, y] = [c.x, c.y];
    for (let k = 0; k < 60 * 240; ++k) {
      if (!T.cars.includes(c)) { put(); [x, y] = [c.x, c.y]; }
      g.update(1 / 60, STILL); g.events.length = 0;
      far += Math.hypot(c.x - x, c.y - y); [x, y] = [c.x, c.y];
      stood = c.fast < 0.3 ? stood + 1 / 60 : 0; most = Math.max(most, stood); folded = Math.max(folded, Math.abs(angle(c.turned - c.yaw)));
    }
    console.log(`  ${CARS[n].name}: ${far.toFixed(0)} m, longest stop ${most.toFixed(0)} s, trailer turned up to ${(folded * 57).toFixed(0)} degrees, damage ${c.damage.toFixed(2)}`);
    assert.ok(far > 500 && most < 60, `${far} m, ${most} s`);
  }
});
