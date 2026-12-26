// Time Torch for the Mac: the browser edition (site/play) in a window of its own. Built by build.mjs, tested by test.mjs.
// Nothing is loaded from the network. Links open in the browser of the player.
const {app, BrowserWindow, Menu, protocol, session, shell} = require('electron');
const fs = require('node:fs'), path = require('node:path');

const HOME = 'timetorch://game/play/index.html', SITE = 'https://lightgo-la.github.io/Time-Torch/';
const ROOT = __dirname, PLAY = path.join(ROOT, 'play') + path.sep;
const TYPES = {'.html': 'text/html; charset=utf-8', '.mjs': 'text/javascript; charset=utf-8', '.css': 'text/css; charset=utf-8', '.mp3': 'audio/mpeg', '.jpg': 'image/jpeg', '.png': 'image/png'};

// Scripts and settings need an address with an origin, which a file on the disk does not have.
protocol.registerSchemesAsPrivileged([{scheme: 'timetorch', privileges: {standard: true, secure: true, supportFetchAPI: true}}]);

async function serve(request) {
  const file = path.normalize(path.join(ROOT, decodeURIComponent(new URL(request.url).pathname)));
  const type = TYPES[path.extname(file)];
  if (!file.startsWith(PLAY) || !type) return new Response('', {status: 404});
  try { return new Response(await fs.promises.readFile(file), {headers: {'content-type': type}}); } catch { return new Response('', {status: 404}); }
}
const outside = url => { if (/^https:\/\//.test(url)) shell.openExternal(url); };

function open() {
  const win = new BrowserWindow({width: 1280, height: 800, minWidth: 480, minHeight: 320, title: 'Time Torch', backgroundColor: '#020305', webPreferences: {contextIsolation: true, sandbox: true, nodeIntegration: false}});
  win.webContents.setWindowOpenHandler(({url}) => { outside(url); return {action: 'deny'}; });
  win.webContents.on('will-navigate', (e, url) => {
    if (url.startsWith('timetorch://game/play/')) return;
    e.preventDefault();
    outside(url.replace(/^timetorch:\/\/game\//, SITE)); // the link to the Windows version leads to the page above the game
  });
  win.loadURL(HOME);
}

if (!app.requestSingleInstanceLock()) app.quit();
app.on('second-instance', () => { const [win] = BrowserWindow.getAllWindows(); if (win) { if (win.isMinimized()) win.restore(); win.focus(); } });
app.whenReady().then(() => {
  protocol.handle('timetorch', serve);
  // The game holds the mouse and copies a text; it needs nothing else of the computer.
  const allowed = new Set(['pointerLock', 'fullscreen', 'clipboard-sanitized-write']);
  session.defaultSession.setPermissionRequestHandler((_, what, answer) => answer(allowed.has(what)));
  session.defaultSession.setPermissionCheckHandler((_, what) => allowed.has(what));
  // Pictures go to the downloads without a question, as the game says.
  session.defaultSession.on('will-download', (_, item) => {
    const {name, ext} = path.parse(path.basename(item.getFilename())), folder = app.getPath('downloads');
    let file = path.join(folder, name + ext);
    for (let k = 2; fs.existsSync(file); ++k) file = path.join(folder, `${name} ${k}${ext}`);
    item.setSavePath(file);
  });
  Menu.setApplicationMenu(Menu.buildFromTemplate([{role: 'appMenu'}, {role: 'editMenu'}, {label: 'View', submenu: [{role: 'togglefullscreen'}]}, {role: 'windowMenu'}]));
  open();
  app.on('activate', () => { if (!BrowserWindow.getAllWindows().length) open(); });
});
app.on('window-all-closed', () => app.quit()); // a game without a window has nothing to do
