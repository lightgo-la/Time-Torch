// node --test Web/gate.test.mjs
import test from 'node:test';
import assert from 'node:assert/strict';
import http from 'node:http';
import net from 'node:net';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { createGate, Line } from './gate.mjs';

const listen = s => new Promise(r => s.listen(0, '127.0.0.1', () => r(s.address().port)));

async function setup(options = {}) {
  const game = http.createServer((q, r) => { r.setHeader('content-type', 'text/html'); r.end(`<body>GAME ${q.url} cookie=${q.headers.cookie ?? '-'}</body>`); });
  game.on('upgrade', (q, s) => { s.write('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n\r\n'); s.on('data', d => s.write('echo:' + d)); s.on('error', () => {}); });
  const targetPort = await listen(game);
  const open = [];
  for (const server of [game]) server.on('connection', s => open.push(s));
  const clock = { t: 1e6 };
  const gate = createGate({ targetPort, now: () => clock.t, ...options });
  const port = await listen(gate);
  // Visitors "from outside": another host name than localhost.
  const ask = (url, { cookie, method = 'GET', body, headers = {} } = {}) => new Promise((ok, bad) => {
    const q = http.request({ host: '127.0.0.1', port, path: url, method, headers: { host: 'game.example', ...(cookie && { cookie }), ...(body && { 'content-type': 'application/x-www-form-urlencoded' }), ...headers } }, r => {
      let text = ''; r.on('data', d => text += d).on('end', () => ok({ status: r.statusCode, text, cookie: r.headers['set-cookie']?.[0].split(';')[0] }));
    });
    q.on('error', bad); q.end(body);
  });
  const ws = (cookie, origin = 'http://game.example') => new Promise(ok => {
    const s = net.connect(port, '127.0.0.1', () => s.write(`GET / HTTP/1.1\r\nHost: game.example\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nOrigin: ${origin}\r\nCookie: ${cookie}\r\n\r\n`));
    open.push(s); s.on('error', () => {}); s.once('data', d => ok({ s, line: String(d).split('\r\n')[0] }));
  });
  const enter = async code => (await ask('/gate/enter', { method: 'POST', body: 'code=' + encodeURIComponent(code) }));
  const close = () => { open.forEach(s => s.destroy()); gate.closeAllConnections(); gate.close(); game.closeAllConnections(); game.close(); };
  return { ask, ws, enter, close, clock, gate };
}

test('without the code nothing of the game is served', async () => {
  const g = await setup({ code: '482913' });
  assert.match((await g.ask('/')).text, /Access code/);
  assert.equal((await g.ask('/player.js')).status, 403);
  assert.equal((await g.ask('/gate/state')).status, 403);
  assert.equal((await g.ask('/', { cookie: 'tt_gate=' + 'a'.repeat(32) })).text.includes('GAME'), false);
  assert.match((await g.ws('tt_gate=' + 'a'.repeat(32))).line, /403/);
  g.close();
});

test('the code opens the game, guessing is slowed down', async () => {
  const g = await setup({ code: '482913' });
  for (let k = 0; k < 5; ++k) assert.equal((await g.enter('wrong')).status, 403);
  assert.equal((await g.enter('482913')).status, 429, 'also the right code has to wait now');
  g.clock.t += 61_000;
  const r = await g.enter(' 482913 ');
  assert.equal(r.status, 303);
  const seen = await g.ask('/', { cookie: r.cookie });
  assert.match(seen.text, /GAME/);
  assert.match(seen.text, /cookie=-/, 'the cookie stays at the gate');
  assert.match(seen.text, /turn\.js/);
  g.close();
});

test('only a browser on this PC needs no code, not a tunnel', async () => {
  const g = await setup({ code: '482913' });
  assert.match((await g.ask('/', { headers: { host: 'localhost:8080' } })).text, /GAME/);
  assert.match((await g.ask('/', { headers: { host: 'localhost:8080', 'x-forwarded-for': '1.2.3.4' } })).text, /Access code/);
  assert.match((await g.ask('/', { headers: { host: 'abc.tunnel.example' } })).text, /Access code/);
  g.close();
});

test('one plays, the others wait and follow in order', async () => {
  const g = await setup();
  const [a, b, c] = [await g.ask('/'), await g.ask('/'), await g.ask('/')];
  assert.match(a.text, /GAME/);
  assert.match(b.text, /place in line: 1/);
  assert.match(c.text, /place in line: 2/);
  assert.match((await g.ws(b.cookie)).line, /403/, 'the waiting one cannot take over');
  assert.match((await g.ws(a.cookie, 'http://evil.example')).line, /403/, 'other sites cannot connect');
  const { s, line } = await g.ws(a.cookie);
  assert.match(line, /101/);
  s.write('hi');
  assert.equal(String(await new Promise(r => s.once('data', r))), 'echo:hi');
  s.destroy();
  await new Promise(r => setTimeout(r, 50));
  for (const step of [10_000, 11_000]) { g.clock.t += step; await g.ask('/gate/state', { cookie: c.cookie }); await g.ask('/gate/state', { cookie: b.cookie }); }
  assert.match((await g.ask('/', { cookie: b.cookie })).text, /GAME/);
  assert.match((await g.ask('/', { cookie: c.cookie })).text, /place in line: 1/);
  g.close();
});

test('a turn ends only while others wait, and the next one gets a new game', async () => {
  const freshFile = path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'ttgate-')), 'fresh');
  const g = await setup({ minutes: 1, freshFile });
  const a = await g.ask('/');
  const { s } = await g.ws(a.cookie);
  g.clock.t += 600_000;
  assert.equal(JSON.parse((await g.ask('/gate/state', { cookie: a.cookie })).text).play, true, 'nobody waits: no limit');
  const gone = new Promise(r => s.once('close', r));
  const b = await g.ask('/');
  assert.match(b.text, /prepared|line/);
  await g.ask('/gate/state', { cookie: b.cookie });
  await gone;
  assert.equal(fs.existsSync(freshFile), true);
  assert.equal(JSON.parse((await g.ask('/gate/state', { cookie: b.cookie })).text).play, false, 'waits for the new game');
  fs.unlinkSync(freshFile);
  assert.equal(JSON.parse((await g.ask('/gate/state', { cookie: b.cookie })).text).play, true);
  g.close();
});

test('whoever closes the page loses the place in line', () => {
  let t = 0;
  const line = new Line({ now: () => t });
  line.ask('a'); line.admit('a'); line.opened('a');
  assert.equal(line.ask('b'), 1);
  assert.equal(line.ask('c'), 2);
  t += 13_000;
  assert.equal(line.ask('c'), 1);
  assert.equal(line.plays('a'), true);
});
