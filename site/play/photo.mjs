// Photos of the player: what the arms do, and the words on the picture. Same rules as Source/TimeTorch/TTPhotoLogic.h.
// The name of the character is not on the picture, for it may be a real one.
import {LEVELS, RANKS} from './rules.mjs';
import {PHOTO, SHARE} from './data.mjs';

export const SELFIE = 0, BODY = 1, PLACE = 2;
const {poses} = PHOTO, UP = Math.PI / 180;

/** What an arm does in this view. In a selfie one hand holds the camera: the left one, unless it holds the torch. */
export const armFor = (pose, view, left) => view === SELFIE && left !== !!poses[pose].torch ? PHOTO.camera : view !== SELFIE && left && poses[pose].torch ? PHOTO.lift : left ? poses[pose].left : poses[pose].right;
/** No torch in the battle royale, no weapon in explorer mode, and both hands at the weapon leave none for the camera. */
export const isAllowed = (pose, view, explorer, royale) => !(poses[pose].torch && royale) && !(poses[pose].weapon && (explorer || view === SELFIE));
/** The next one that is allowed; step 0 keeps the pose if it can. */
export function nextPose(pose, step, view, explorer, royale) {
  const by = step < 0 ? poses.length - 1 : 1;
  if (step) pose = (pose + by) % poses.length;
  while (!isAllowed(pose, view, explorer, royale)) pose = (pose + by) % poses.length;
  return pose;
}
/** For pose() in bodies.mjs. */
export const stance = (pose, view) => ({arms: [armFor(pose, view, true), armFor(pose, view, false)], tilt: poses[pose].tilt * UP, turn: poses[pose].turn * UP, torch: poses[pose].torch, weapon: poses[pose].weapon});

/** m: vault, level, maze, coin, zombies, explorer, secured, rank, points, royale, alive, crowd, won */
export const photoTitle = m => m.royale ? m.won ? 'THE LAST ONE STANDING' : `STILL STANDING: ${m.alive} RIVALS LEFT`
  : m.secured ? `VAULT ${m.vault} SECURED: RANK ${RANKS[m.rank]}` : `VAULT ${m.vault}${m.coin ? ': THE COIN IS MINE' : m.maze ? ': IN THE MAZE' : ': ON THE WAY'}`;
export const photoUnder = m => `${LEVELS[m.level].name}${m.royale ? `, battle royale with ${m.crowd} rivals` : m.zombies ? ', zombies' : m.explorer ? ', explorer mode' : ''}${m.secured && !m.royale ? `, ${m.points} points` : ''}`;
export function photoWords(m) {
  const level = LEVELS[m.level].name, vault = 'vault ' + m.vault;
  return (m.royale ? m.won ? `The last one standing of ${m.crowd + 1} on ${level}.` : `Still standing on ${level}: ${m.alive} of ${m.crowd} rivals are left.`
    : m.secured ? `I brought the coin out of ${vault} on ${level}: rank ${RANKS[m.rank]}. Here is the proof.`
      : m.coin ? `I have the coin of ${vault} on ${level}. Now I only have to get out.` : m.maze ? `Greetings from the maze of ${vault} on ${level}.` : `Greetings from the city, on the way to ${vault}.`) + ' #TimeTorch';
}
const MONTHS = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October', 'November', 'December'], two = n => String(n).padStart(2, '0');
export const photoDate = (year, month, day, hour, minute) => `${day} ${MONTHS[month - 1]} ${year}, ${two(hour)}:${two(minute)}`;

/** The picture as the camera saw it, with the stamp that tells where and when. shot: a canvas that has just been drawn. */
export function photoCard(shot, m, stamp, now = new Date()) {
  // At least as many dots as a screen has, so that the words stay sharp.
  const k = Math.max(1, 1080 / Math.min(shot.width, shot.height)), card = document.createElement('canvas'), W = card.width = Math.round(shot.width * k), H = card.height = Math.round(shot.height * k), g = card.getContext('2d');
  g.imageSmoothingQuality = 'high';
  g.drawImage(shot, 0, 0, W, H);
  if (!stamp) return card;
  const u = Math.min(W / 1500, H / 1000), wide = Math.min(W, 1150 * u), shade = g.createRadialGradient(0, 0, 0, 0, 0, wide);
  // Dark only behind the words, so that it does not lie on the face.
  shade.addColorStop(0, '#020305e6');
  shade.addColorStop(0.5, '#020305a0');
  shade.addColorStop(1, '#02030500');
  g.save();
  g.translate(0, H);
  g.scale(1, 330 * u / wide);
  g.fillStyle = shade;
  g.fillRect(0, -wide, wide, wide);
  g.restore();
  g.fillStyle = '#ffc46b';
  g.fillRect(0, H - 6 * u, W, 6 * u);
  g.shadowColor = '#000c';
  g.shadowBlur = 8 * u;
  const left = 56 * u, room = W - 2 * left;
  const text = (t, x, y, size, color, align = 'left', weight = 700) => { g.font = `${weight} ${size}px "Segoe UI", system-ui, sans-serif`; const wide = g.measureText(t).width; if (wide > room) g.font = `${weight} ${size * room / wide}px "Segoe UI", system-ui, sans-serif`; g.textAlign = align; g.fillStyle = color; g.fillText(t, x, y); };
  text('TIME TORCH', left, 76 * u, 44 * u, '#ffc46b');
  text(photoTitle(m), left, H - 122 * u, 56 * u, '#ffc46b');
  text(photoUnder(m), left, H - 78 * u, 30 * u, '#f3efe6', 'left', 400);
  text(`${photoDate(now.getFullYear(), now.getMonth() + 1, now.getDate(), now.getHours(), now.getMinutes())}     ${SHARE.page.replace('https://', '').replace(/\/$/, '')}`, left, H - 34 * u, 24 * u, '#f3efe6', 'left', 400);
  return card;
}
