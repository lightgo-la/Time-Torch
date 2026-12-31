// Colors for players who tell some of them apart badly: the whole page goes through a filter that moves the difference which they
// do not see to where they do see it. Nothing is drawn differently, and without the setting there is no filter at all.

export const SIGHTS = ['NORMAL', 'GREEN-WEAK', 'RED-WEAK', 'BLUE-WEAK'];
/** How somebody without one kind of cones sees linear colors (Machado, Oliveira and Fernandes, 2009). */
const SEEN = [null,
  [[0.367322, 0.860646, -0.227968], [0.280085, 0.672501, 0.047413], [-0.011820, 0.042940, 0.968881]],
  [[0.152286, 1.052583, -0.204868], [0.114503, 0.786281, 0.099216], [-0.003882, -0.048116, 1.051998]],
  [[1.255528, -0.076749, -0.178779], [-0.078411, 0.930809, 0.147602], [0.004733, 0.691367, 0.303900]]];
/** Where the difference goes: that of red and green to blue and to the brightness, that of blue and yellow to red and green. Grey stays grey. */
const RED_GREEN = [[0.85, 0.15, 0], [0, 1, 0], [0.7, -0.7, 1]], BLUE = [[0.7, -0.3, 0.6], [0.15, 1.15, -0.3], [0, 0, 1]], SAME = [[1, 0, 0], [0, 1, 0], [0, 0, 1]];

export const checkedSight = v => Number.isInteger(v) && v > 0 && v < SIGHTS.length ? v : 0;
export const seen = (sight, c) => SEEN[sight] ? SEEN[sight].map(row => row.reduce((sum, w, k) => sum + w * c[k], 0)) : c;
/** What the filter makes of a linear color: a matrix of 3 x 3. */
export const matrix = sight => sight === 3 ? BLUE : SEEN[sight] ? RED_GREEN : SAME;
/** Puts the filter on the page, or takes it off. */
export function useSight(sight, page = document) {
  let svg = page.getElementById('sight');
  if (svg) svg.remove();
  page.documentElement.style.filter = '';
  if (!SEEN[sight]) return;
  const values = matrix(sight).map(row => [...row, 0, 0].map(v => v.toFixed(4)).join(' ')).join(' ') + ' 0 0 0 1 0';
  page.body.insertAdjacentHTML('beforeend', `<svg id="sight" width="0" height="0" aria-hidden="true" style="position:absolute"><filter id="sightFilter"><feColorMatrix type="matrix" values="${values}"/></filter></svg>`);
  page.documentElement.style.filter = 'url(#sightFilter)';
}
