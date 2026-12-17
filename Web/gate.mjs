// Time Torch - the door in front of the browser version. One copy of the game serves one player, so this small
// proxy asks for an access code and lets visitors wait in line. Only Node.js itself is needed, no packages.
//
//   browser -> gate.mjs (port 8080, every address) -> Epic's web server (port 8081, this PC only) -> game
//
// Settings (environment): GATE_PORT, GATE_TARGET_PORT, GATE_CODE (empty = no code), GATE_MINUTES (length of a turn while
// others wait, 0 = no limit), GATE_FRESH_FILE (created when the game has to start over for the next player;
// whoever restarts the game deletes it).
import http from 'node:http';
import net from 'node:net';
import fs from 'node:fs';
import { createHash, randomBytes, timingSafeEqual } from 'node:crypto';
import { pathToFileURL } from 'node:url';

const STALE = 12_000;      // somebody in line who has not asked for this long has gone
const GRACE = 20_000;      // a player may lose the connection for this long, for example while reloading the page
const FIRST = 60_000;      // time to open the stream after being let in
const SESSION = 12 * 3600_000;

/** Who plays and who waits. Knows nothing about HTTP, so it can be tested with any clock. */
export class Line {
  constructor({ turnMs = 0, now = Date.now, onFree = () => {} } = {}) {
    Object.assign(this, { turnMs, now, onFree, player: null, waiting: [] });
  }

  /** The visitor asks for a place; returns 0 = plays, 1.. = place in line. */
  ask(id) {
    this.sweep();
    const t = this.now();
    if (this.player?.id === id) { this.player.seen = t; return 0; }
    const known = this.waiting.find(w => w.id === id);
    if (known) known.seen = t; else this.waiting.push({ id, seen: t });
    return this.waiting.findIndex(w => w.id === id) + 1;
  }

  /** Lets the first one in. Called by ask() of the visitor, once the game is ready. */
  admit(id) {
    if (this.player || this.waiting[0]?.id !== id) return false;
    const t = this.now();
    this.waiting.shift();
    this.player = { id, since: t, seen: t, open: false, until: t + FIRST };
    return true;
  }

  plays(id) { this.sweep(); return !!id && this.player?.id === id; }
  opened(id) { if (this.player?.id === id) this.player.open = true; }
  closed(id) { if (this.player?.id === id) Object.assign(this.player, { open: false, until: this.now() + GRACE }); }
  /** Seconds left, or -1 while nobody else waits. */
  left() { return this.player && this.turnMs && this.waiting.length ? Math.max(0, Math.ceil((this.player.since + this.turnMs - this.now()) / 1000)) : -1; }

  sweep() {
    const t = this.now();
    this.waiting = this.waiting.filter(w => t - w.seen < STALE);
    const p = this.player;
    if (p && ((!p.open && t > p.until) || (this.turnMs && this.waiting.length && t - p.since > this.turnMs))) {
      this.player = null;
      this.onFree(p.id);
    }
  }
}

const TEXT = {
  code: 'Access code', hint: 'Ask the host of this game for the code.', enter: 'Enter', wrong: 'That is not the code.', slow: 'Too many tries. Please wait a minute.',
  wait: 'Somebody is playing right now', place: n => `Your place in line: ${n}`, soon: 'The game is being prepared for you ...', keep: 'Keep this page open. The game starts here by itself.', left: 's left - others are waiting',
};

const page = body => `<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width"><title>Time Torch</title><style>
body{margin:0;min-height:100vh;display:grid;place-items:center;background:#10141f;color:#e8e6e0;font:18px/1.6 system-ui,sans-serif}
main{width:min(90vw,420px)}h1{color:#ffc24d;letter-spacing:.04em;margin:0 0 1rem}input,button{font:inherit;padding:.6rem .8rem;border-radius:6px;border:1px solid #4a5268;background:#1a2031;color:inherit;box-sizing:border-box;width:100%}
button{background:#ffc24d;color:#10141f;border:0;font-weight:600;margin-top:.7rem;cursor:pointer}:focus-visible{outline:3px solid #7fd4ff}p{margin:.4rem 0}.bad{color:#ff9d8a}</style></head><body><main><h1>TIME TORCH</h1>${body}</main></body></html>`;

/** Shown on top of the game: the time that is left, and back to the line when the turn is over. */
const TURN_JS = `(()=>{const b=document.createElement('div');b.style.cssText='position:fixed;top:1%;left:50%;transform:translateX(-50%);z-index:9999;padding:.3em .8em;border-radius:6px;background:#10141fcc;color:#ffc24d;font:16px system-ui;display:none;pointer-events:none';
document.body.append(b);setInterval(async()=>{try{const s=await(await fetch('/gate/state',{cache:'no-store'})).json();if(!s.play)location.reload();b.style.display=s.left>=0&&s.left<=120?'block':'none';b.textContent=s.left+s.leftText}catch{}},3000)})()`;

export function createGate({ targetPort, code = '', minutes = 0, freshFile = '', now = Date.now } = {}) {
  const sessions = new Map();   // cookie -> { ok, seen }
  const tries = new Map();      // address -> times of wrong codes
  const sockets = new Map();    // session -> open connection to the game
  const secret = code && createHash('sha256').update(code).digest();
  const ready = () => !freshFile || !fs.existsSync(freshFile);

  const line = new Line({ turnMs: minutes * 60_000, now, onFree: id => {
    sockets.get(id)?.destroy();
    sockets.delete(id);
    // The next player gets a new game: own age question, own progress.
    if (freshFile) fs.writeFileSync(freshFile, String(now()));
  } });

  /** A browser on this PC itself. Programs that pass on requests from the internet also connect from here, but leave traces. */
  const isLocal = req => /^(::1|(::ffff:)?127\.0\.0\.1)$/.test(req.socket.remoteAddress ?? '') && /^(localhost|127\.0\.0\.1|\[::1\])(:\d+)?$/i.test(req.headers.host ?? '')
    && !Object.keys(req.headers).some(h => h === 'forwarded' || h === 'via' || h.startsWith('x-forwarded') || h.startsWith('cf-'));

  const sessionOf = req => {
    const id = /(?:^|;\s*)tt_gate=([\w-]{32})(?:;|$)/.exec(req.headers.cookie ?? '')?.[1];
    const s = id && sessions.get(id);
    if (!s || now() - s.seen > SESSION) return null;
    s.seen = now();
    return { id, ok: s.ok };
  };
  const open = (res, ok) => {
    const id = randomBytes(24).toString('base64url');
    sessions.set(id, { ok, seen: now() });
    if (sessions.size > 5000) sessions.delete(sessions.keys().next().value);
    res.setHeader('Set-Cookie', `tt_gate=${id}; Path=/; HttpOnly; SameSite=Strict; Max-Age=${SESSION / 1000}`);
    return { id, ok };
  };
  const tooMany = address => {
    const recent = (tries.get(address) ?? []).filter(t => now() - t < 60_000);
    if (recent.length) tries.set(address, recent); else tries.delete(address);
    const all = [...tries.values()].flat().filter(t => now() - t < 60_000).length;
    return recent.length >= 5 || all >= 60;
  };
  const html = (res, status, body) => { res.writeHead(status, { 'Content-Type': 'text/html; charset=utf-8', 'Cache-Control': 'no-store', 'X-Frame-Options': 'DENY', 'Referrer-Policy': 'no-referrer' }); res.end(page(body)); };
  const codePage = (res, status, error = '') =>
    html(res, status, `<form method="post" action="/gate/enter"><label for="c">${TEXT.code}</label><input id="c" name="code" autocomplete="off" autofocus required maxlength="64">${error && `<p class="bad" role="alert">${error}</p>`}<button>${TEXT.enter}</button><p>${TEXT.hint}</p></form>`);

  const state = id => {
    const place = line.ask(id);
    if (place === 1 && ready() && line.admit(id)) return { play: true, place: 0 };
    return { play: place === 0, place, free: !line.player };
  };

  const server = http.createServer((req, res) => {
    const path = req.url.split('?')[0];
    let s = sessionOf(req);
    if (!s?.ok && (!secret || isLocal(req))) s = open(res, true);

    if (req.method === 'POST' && path === '/gate/enter') {
      const address = req.socket.remoteAddress;
      let body = '';
      req.setEncoding('utf8');
      req.on('data', d => { body += d; if (body.length > 1000) req.destroy(); });
      req.on('end', () => {
        if (tooMany(address)) return codePage(res, 429, TEXT.slow);
        const given = createHash('sha256').update((new URLSearchParams(body).get('code') ?? '').trim()).digest();
        if (secret && !timingSafeEqual(given, secret)) {
          tries.set(address, [...(tries.get(address) ?? []), now()]);
          return codePage(res, 403, TEXT.wrong);
        }
        open(res, true);
        res.writeHead(303, { Location: '/' });
        res.end();
      });
      return;
    }
    if (!s?.ok) {
      if (path === '/') return codePage(res, 200);
      res.writeHead(403);
      return res.end();
    }
    if (path === '/gate/state') {
      const now_ = state(s.id);
      res.writeHead(200, { 'Content-Type': 'application/json', 'Cache-Control': 'no-store' });
      return res.end(JSON.stringify({ ...now_, left: now_.play ? line.left() : -1, leftText: ' ' + TEXT.left, text: now_.free ? TEXT.soon : TEXT.place(now_.place) }));
    }
    if (path === '/gate/turn.js') {
      res.writeHead(200, { 'Content-Type': 'text/javascript', 'Cache-Control': 'no-store' });
      return res.end(TURN_JS);
    }
    const st = path === '/' ? state(s.id) : { play: line.plays(s.id) };
    if (!st.play) {
      if (path !== '/') { res.writeHead(403); return res.end(); }
      return html(res, 200, `<p>${st.free ? '' : TEXT.wait}</p><p id="p" aria-live="polite">${st.free ? TEXT.soon : TEXT.place(st.place)}</p><p>${TEXT.keep}</p>
<script>setInterval(async()=>{try{const s=await(await fetch('/gate/state',{cache:'no-store'})).json();if(s.play)location.reload();else if(p.textContent!==s.text)p.textContent=s.text}catch{}},2000)</script>`);
    }
    proxy(req, res, path === '/');
  });

  const clean = headers => Object.fromEntries(Object.entries(headers).filter(([k]) => k !== 'cookie' && !k.startsWith('x-forwarded')));

  function proxy(req, res, isPage) {
    const headers = clean(req.headers);
    if (isPage) { delete headers['accept-encoding']; delete headers['if-none-match']; delete headers['if-modified-since']; }
    const up = http.request({ host: '127.0.0.1', port: targetPort, method: req.method, path: req.url, headers }, from => {
      if (!isPage || from.statusCode !== 200) { res.writeHead(from.statusCode, from.headers); return from.pipe(res); }
      const parts = [];
      from.on('data', d => parts.push(d)).on('end', () => {
        const body = Buffer.from(Buffer.concat(parts).toString('utf8').replace('</body>', '<script src="/gate/turn.js"></script></body>'));
        const { etag, 'last-modified': _, ...rest } = from.headers;
        res.writeHead(200, { ...rest, 'content-length': body.length, 'cache-control': 'no-store' });
        res.end(body);
      });
    });
    up.on('error', () => { if (!res.headersSent) res.writeHead(502); res.end(); });
    req.pipe(up);
  }

  server.on('upgrade', (req, socket, head) => {
    const s = sessionOf(req);
    let sameSite = false;
    try { sameSite = new URL(req.headers.origin).host === req.headers.host; } catch { /* no or broken origin */ }
    socket.on('error', () => socket.destroy());
    if (!s?.ok || !sameSite || !line.plays(s.id)) return socket.end('HTTP/1.1 403 Forbidden\r\nConnection: close\r\n\r\n');
    sockets.get(s.id)?.destroy();   // one connection per player
    sockets.set(s.id, socket);
    const up = net.connect(targetPort, '127.0.0.1', () => {
      const headers = Object.entries(clean(req.headers)).map(([k, v]) => `${k}: ${v}\r\n`).join('');
      up.write(`GET ${req.url} HTTP/1.1\r\n${headers}\r\n`);
      up.write(head);
      up.pipe(socket);
      socket.pipe(up);
      line.opened(s.id);
    });
    up.on('error', () => socket.destroy());
    up.on('close', () => socket.destroy());
    socket.on('end', () => socket.destroy());   // the browser is gone; the other side may stay open for long
    socket.on('close', () => {
      up.destroy();
      if (sockets.get(s.id) === socket) { sockets.delete(s.id); line.closed(s.id); }
    });
  });

  const timer = setInterval(() => line.sweep(), 1000);
  timer.unref();
  server.on('close', () => { clearInterval(timer); for (const s of sockets.values()) s.destroy(); });
  server.line = line;
  return server;
}

if (process.argv[1] && import.meta.url === pathToFileURL(process.argv[1]).href) {
  const { GATE_PORT = '8080', GATE_TARGET_PORT = '8081', GATE_CODE = '', GATE_MINUTES = '15', GATE_FRESH_FILE = '' } = process.env;
  createGate({ targetPort: +GATE_TARGET_PORT, code: GATE_CODE, minutes: +GATE_MINUTES, freshFile: GATE_FRESH_FILE })
    .listen(+GATE_PORT, () => console.log(`Gate on port ${GATE_PORT}${GATE_CODE ? ', access code needed' : ''}`));
}
