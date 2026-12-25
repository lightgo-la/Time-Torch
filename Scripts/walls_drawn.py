"""The surfaces of the maze walls calculated without any service: what Scripts/walls.py uses where no picture was generated.

Every function returns (colour, height) of a square that repeats without a seam. The square covers 2.4 m of the wall.
"""
import numpy as np

N = 1024


def noise(rng, cells, octaves=4):
    """Clouds from 0 to 1 that repeat."""
    total, weight = np.zeros((N, N)), 1.0
    for _ in range(octaves):
        if cells > N // 2:
            break
        grid = rng.random((cells, cells))
        at = np.arange(N) * cells / N
        i, f = at.astype(int), at % 1
        f = f * f * (3 - 2 * f)
        rows = grid[i] * (1 - f[:, None]) + grid[(i + 1) % cells] * f[:, None]
        total += weight * (rows[:, i] * (1 - f) + rows[:, (i + 1) % cells] * f)
        cells, weight = cells * 2, weight * .5
    total -= total.min()
    return total / total.max()


def warped(rng, cells, much):
    """Pixel positions pushed about by clouds: straight joints become worn ones."""
    y, x = np.mgrid[0:N, 0:N].astype(float)
    return (x + (noise(rng, cells) - .5) * much) % N, (y + (noise(rng, cells) - .5) * much) % N


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def mix(a, b, t):
    t = t[..., None] if np.ndim(t) == 2 else t
    return np.asarray(a, float) * (1 - t) + np.asarray(b, float) * t


def hedge(rng):
    """Some thousand leaves, painted from the dark inside of the hedge to its light outside."""
    color, height = np.zeros((N, N, 3)) + (.012, .02, .008), np.zeros((N, N))
    clump, count = noise(rng, 5, 3), 9500
    for k in range(count):
        depth = k / count
        x, y, turn = rng.random() * N, rng.random() * N, rng.normal(np.pi / 2, .9)
        long, wide = rng.uniform(13, 24), rng.uniform(5.5, 9.5)
        r = int(long) + 2
        gx, gy = np.meshgrid(np.arange(int(x) - r, int(x) + r + 1), np.arange(int(y) - r, int(y) + r + 1))
        u = ((gx - x) * np.cos(turn) + (gy - y) * np.sin(turn)) / long
        v = (-(gx - x) * np.sin(turn) + (gy - y) * np.cos(turn)) / wide
        inside = (np.abs(u) < 1) & (np.abs(v) < (1 - u * u) * (1 - .25 * u))
        if not inside.any():
            continue
        px, py = gx[inside] % N, gy[inside] % N
        u, v = u[inside], v[inside]
        bright = (.10 + .90 * depth ** 1.7) * (.62 + .55 * clump[int(y) % N, int(x) % N]) * rng.uniform(.8, 1.15)
        tone = mix((.075, .19, .045), (.24, .36, .08), rng.random() ** 2.2)
        if rng.random() < .012:
            tone = np.array((.34, .23, .07))
        vein = 1 + .35 * np.exp(-(v * 6) ** 2) + .07 * np.sin(u * 16 + np.abs(v) * 7)
        side = 1 + .22 * np.sign(v) * np.cos(turn) - .12 * u * np.sin(turn)
        color[py, px] = tone * (bright * vein * side)[:, None]
        height[py, px] = depth * 1.1 - .25 * np.abs(v) - .16 * u * u
    return color, height


def brick(rng):
    rows, across = 24, 8
    x, y = warped(rng, 40, 5)
    row = (y * rows / N).astype(int)
    shifted = x / N * across + .5 * (row % 2)
    column = shifted.astype(int) % across
    fx, fy = np.abs(shifted % 1 - .5) * N / across, np.abs(y * rows / N % 1 - .5) * N / rows
    edge = np.minimum(N / across / 2 - fx, N / rows / 2 - fy)
    solid = smooth(2.2, 5.5, edge + (noise(rng, 90, 2) - .5) * 3)
    tone, dark = rng.random((rows, across))[row, column], rng.random((rows, across))[row, column]
    grain, cloud = noise(rng, 128, 3), noise(rng, 6)
    c = mix((.30, .085, .05), (.47, .17, .09), tone)
    c = mix(c, (.13, .06, .05), (dark > .88) * .75)
    c = c * (.72 + .36 * grain + .22 * cloud)[..., None]
    c = mix(c, (.55, .47, .40), smooth(.74, .95, noise(rng, 14)) * .28)  # lime that came out of the wall
    joint = np.array((.40, .37, .33)) * (.62 + .45 * grain)[..., None]
    return mix(joint, c, solid), solid * (.55 + .12 * tone) + grain * .10


def stone(rng):
    rows = 5
    x, y = warped(rng, 9, 26)
    row = (y * rows / N).astype(int)
    edge, block = np.zeros((N, N)), np.zeros((N, N), int)
    for r in range(rows):
        many = 3 + r % 2
        cuts = np.sort((np.arange(many) + rng.uniform(-.2, .2, many) + r * .37) / many % 1) * N
        here = row == r
        k = np.searchsorted(cuts, x[here]) % many
        left, right = cuts[k - 1], cuts[k]
        width = (right - left) % N
        from_left = (x[here] - left) % N
        fy = y[here] - r * N / rows
        edge[here] = np.minimum(np.minimum(from_left, width - from_left), np.minimum(fy, N / rows - fy))
        block[here] = r * 5 + k
    solid = smooth(4, 20, edge)
    tone = rng.random(rows * 5)[block]
    grain, cloud, pits = noise(rng, 100, 3), noise(rng, 7, 5), noise(rng, 40, 3)
    c = mix((.20, .20, .19), (.36, .35, .32), tone) * (.55 + .5 * cloud + .35 * grain)[..., None]
    c = c * (1 - .45 * smooth(.68, .8, pits))[..., None]
    c = mix((.03, .032, .028), c, smooth(1, 12, edge))
    moss = np.clip(smooth(46, 0, edge) * 1.1 * smooth(.35, .62, noise(rng, 5, 4)) + smooth(.62, .8, noise(rng, 6, 5)) * .8, 0, 1) * smooth(.2, .5, noise(rng, 70, 3) + .15)
    c = mix(c, mix((.05, .11, .02), (.17, .25, .05), grain), moss * .92)
    return c, solid * .9 + cloud * .25 - smooth(.68, .8, pits) * .15 + moss * .22 * grain


def steel(rng):
    plates = 2
    size = N / plates
    y, x = np.mgrid[0:N, 0:N].astype(float)
    fx, fy = x % size, y % size
    edge = np.minimum(np.minimum(fx, size - fx), np.minimum(fy, size - fy))
    plate = (y // size).astype(int) * plates + (x // size).astype(int)
    step = size / 8
    bolts = np.full((N, N), 99.0)
    for a, b in ((fx, fy), (fy, fx)):
        far = np.minimum(b, size - b) - 30
        bolts = np.minimum(bolts, np.hypot((a % step) - step / 2, far))
    head = smooth(10.5, 8.5, bolts)
    grain, cloud = noise(rng, 128, 3), noise(rng, 6, 5)
    streaks = np.repeat(noise(rng, 128, 2)[:1], N, 0) * .6 + noise(rng, 32, 2) * .4  # rain runs down in straight lines
    rust = np.clip(smooth(.52, .8, cloud) + smooth(26, 0, edge) * .75 * smooth(.3, .6, noise(rng, 20)) + smooth(.62, .82, streaks) * .6, 0, 1)
    rust *= smooth(.15, .6, noise(rng, 60, 3) + .12)
    c = np.array((.115, .13, .145)) * (np.array((.85, 1.1, 1.0, .92))[plate] * (.75 + .3 * cloud + .2 * grain))[..., None]
    scratch = np.zeros((N, N))
    for _ in range(90):
        sx, sy, a, n = rng.random() * N, rng.random() * N, rng.normal(0, .5), int(rng.uniform(20, 130))
        t = np.arange(n)
        scratch[(sy + t * np.sin(a)).astype(int) % N, (sx + t * np.cos(a)).astype(int) % N] = rng.uniform(.3, 1)
    c = mix(c, (.36, .38, .40), scratch * .6)
    c = mix(c, mix((.16, .055, .02), (.42, .17, .05), grain), rust * .85)
    c = c * (1 + .45 * head - .5 * smooth(17, 11, bolts) * (1 - head))[..., None]
    c = mix((.012, .012, .014), c, smooth(1.5, 5, edge))
    return c, smooth(1, 9, edge) * .8 + head * np.sqrt(np.clip(1 - (bolts / 11) ** 2, 0, 1)) * .7 + rust * grain * .12


def nearest(rng, count, much):
    """The nearest and second nearest of some points, for facets and cracks: (number, distance to the border)."""
    points, (x, y) = rng.random((count, 2)) * N, warped(rng, 6, much)
    first, second, who = np.full((N, N), 1e9), np.full((N, N), 1e9), np.zeros((N, N), int)
    for k, (px, py) in enumerate(points):
        dx, dy = np.abs(x - px), np.abs(y - py)
        d = np.hypot(np.minimum(dx, N - dx), np.minimum(dy, N - dy))
        closer = d < first
        second = np.where(closer, first, np.minimum(second, d))
        who, first = np.where(closer, k, who), np.where(closer, d, first)
    return who, second - first


def obsidian(rng):
    facet, border = nearest(rng, 70, 10)
    _, crack = nearest(rng, 9, 120)
    y, x = np.mgrid[0:N, 0:N].astype(float)
    tilt = rng.uniform(-1, 1, (70, 2))[facet]
    wave = np.sin(2 * np.pi * (np.round(tilt[..., 0] * 3) * x + np.round(tilt[..., 1] * 3) * y) / N)
    cloud, grain = noise(rng, 6, 5), noise(rng, 128, 2)
    c = mix((.012, .012, .018), (.075, .07, .095), np.clip(rng.random(70)[facet] * .6 + wave * .22 + cloud * .25, 0, 1))
    c = mix(c, (.16, .15, .20), smooth(4, 0, border) * .55)
    broken = smooth(.30, .5, noise(rng, 7, 4))
    vein = smooth(5.5, 1.0, crack) * broken
    c = c + np.array((.30, .13, .02)) * (np.exp(-(crack / 16) ** 2) * .30 * broken)[..., None]
    c = mix(c, mix((.95, .52, .08), (1.0, .78, .30), grain), vein)
    return c, wave * .16 + smooth(0, 7, border) * .5 - vein * .25


def drawn(name):
    """(colour, height) with values from 0 to 1, ready to be saved like a photograph."""
    color, height = globals()[name](np.random.default_rng(sum(map(ord, name))))
    return np.clip(color, 0, 1) ** (1 / 2.2), height
