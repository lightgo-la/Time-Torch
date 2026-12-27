// Sharing a result: the text, the addresses of the networks and a picture. Same rules as Source/TimeTorch/TTShareLogic.h.
// Nothing is posted from here: the page of the network opens with the text filled in, and the player decides there.
// The name of the character is left out on purpose, for it may be a real one.
import {LEVELS, RANKS, clock} from './rules.mjs';
import {SHARE} from './data.mjs';
import {outWord, royaleText} from './royale.mjs';

export const shareText = r => r.royale ? royaleText(r) : `I brought the coin out of vault ${r.vault} in ${clock(r.seconds)} on ${LEVELS[r.level].name}: rank ${RANKS[r.rank]}, ${r.score} points. Can you beat that? #TimeTorch`;
export const shareLink = (site, text) => `${site.address}?${site.text ? `${site.text}=${encodeURIComponent(text)}&` : ''}${site.link}=${encodeURIComponent(SHARE.page)}`;

/** The picture: what the game showed, and the result. shot: a canvas that has just been drawn. Returns a canvas of 1200 x 630. */
export function shareCard(shot, r) {
  const card = document.createElement('canvas'), W = card.width = 1200, H = card.height = 630, g = card.getContext('2d');
  const k = Math.max(W / shot.width, H / shot.height), w = shot.width * k, h = shot.height * k;
  g.drawImage(shot, (W - w) / 2, (H - h) / 2, w, h);
  const shade = g.createLinearGradient(0, 260, 0, 400);
  shade.addColorStop(0, '#02030500');
  shade.addColorStop(1, '#020305dd');
  g.fillStyle = shade;
  g.fillRect(0, 260, W, H - 260);
  g.fillStyle = '#ffc46b';
  g.fillRect(0, H - 6, W, 6);
  const text = (t, x, y, size, color, align = 'left', weight = 700) => { g.font = `${weight} ${size}px "Segoe UI", system-ui, sans-serif`; g.textAlign = align; g.fillStyle = color; g.fillText(t, x, y); };
  g.shadowColor = '#000c';
  g.shadowBlur = 8;
  text('TIME TORCH', 60, 84, 48, '#ffc46b');
  text(r.royale ? r.place === 1 ? 'LAST ONE STANDING' : `PLACE ${r.place} OF ${r.crowd + 1}` : `VAULT ${r.vault} SECURED`, 60, 446, 60, '#ffc46b');
  text(`${LEVELS[r.level].name}     time ${clock(r.seconds)}     ${r.royale ? `${r.out} ${outWord(r.crowd)}     ` : ''}${r.score} points`, 60, 506, 34, '#f3efe6', 'left', 400);
  text(`Can you beat that?   ${SHARE.page.replace('https://', '').replace(/\/$/, '')}`, 60, 572, 25, '#f3efe6');
  text('RANK', 1140, 400, 24, '#f3efe6', 'right');
  text(RANKS[r.rank], 1140, 560, 190, '#ffc46b', 'right');
  return card;
}
