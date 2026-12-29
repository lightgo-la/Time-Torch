// What hangs in the streets and where each drawing is on its picture: the rules of TTStreetLogic.h for the browser.
// The drawings are made by Scripts/drawings: pic/signs.jpg, pic/posters.jpg and pic/icons.png.

export const SHOPS = 18, BOARDS = 4, POSTERS = 12;
/** left, top, width and height, each from 0 to 1; one dot at the edges stays out. */
const part = (x, y, w, h) => [x + 1, y + 1, w - 2, h - 2].map(v => v / 2048);
export const shopCell = k => part(k % 2 * 1024, (k >> 1) * 128, 1024, 128);
export const boardCell = k => part(k % 2 * 1024, 1152 + (k >> 1) * 448, 896, 448);
export const posterCell = k => part(k % 4 * 512, (k >> 2) * 683, 512, 682);

// Icons: 8 x 3 fields for the things by their number, below them 4 wide ones for the weapons, the goods of the bag and the other weapons. For the class "icon" of play.css.
export const thingIcon = id => `--x:${id % 8};--y:${id >> 3}`;
export const goodIcon = good => `--x:${good};--y:4`;
export const weaponIcon = k => `--x:${k % 4 * 2};--y:${3 + (k >> 2) * 2}`;

// house: the number of a house, side 0: the front along y, 1: the one along x, bay: the shop window.
const sum = (house, side, bay, a, b) => (house + bay * a + side * b) >>> 0, third = (n, k) => Math.floor(n / k);
/** The name over a door: every door has one. */
export const shopIndex = (house, side, bay) => sum(third(house, 11), side, bay, 5, 7) % SHOPS;
/** The shop over a window, -1 = no name there: every other window has one. */
export const shopAt = (house, side, bay) => sum(house, side, bay, 1, 1) % 2 ? -1 : shopIndex(house, side, bay);
/** The poster in a window without a name, -1 = none: two of three have one. */
export const posterAt = (house, side, bay) => shopAt(house, side, bay) >= 0 || sum(third(house, 3), side, bay, 1, 1) % 3 === 0 ? -1 : sum(third(house, 5), side, bay, 7, 3) % POSTERS;
/** The billboard on a roof, -1 = none. Only on low houses, where it can be read from the street. */
export const boardAt = (house, floors) => floors > 9 || third(house, 13) % 5 > 1 ? -1 : third(house, 17) % BOARDS;
export const boardSide = house => third(house, 29) % 2;
/** The two posters of a bus stop, face 0 and 1. */
export const stopPoster = (stop, face) => (third(stop, 3) + face * 5) % POSTERS;
