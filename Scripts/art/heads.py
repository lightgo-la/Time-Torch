"""Sculpts ordinary human heads in code (no scans, no photos, nobody's likeness).

A head is a distance field made of smoothly joined simple shapes. The surface is found by shooting rays from the
inside, with more rays on the face than on the back of the head. Colours are drawn by M_Face, which reads four
fields from the vertex colour: hair, lips, mask (0.5 = the edge) and shade. Units: cm in the space of the
mannequin's reference pose: X to the side, +Y to the front, Z up. Runs without Unreal as well (see preview).
"""
import math

EYE = (3.15, 6.95, 165.4)     # centre of the eyeball; M_Face uses the same numbers
EYE_R = 1.22
CENTRE_Z = 165.0

BASE = dict(width=1.0, face=1.0, jaw=1.0, chin=1.0, brow=1.0, nose=1.0, nose_w=1.0, lips=1.0, lid=1.0, cheek=1.0, hair='short', line=0.0, mask=False)
HEADS = {
    # body 0 (Manny)
    'M0': dict(hair='short'),
    'M1': dict(hair='side', width=1.03, jaw=1.12, nose=.9, nose_w=1.15, lips=1.1, brow=1.15, line=.4),
    'M2': dict(hair='crop', width=.98, jaw=.94, nose=1.15, nose_w=.95, lips=.85, cheek=.8, line=1.0),
    # The rest of the cuts in TTFaceLogic.h. Everything else about a face is done by M_Face, which pulls every head into a shape of its own.
    'M3': dict(hair='quiff', jaw=1.04, brow=1.05, line=.5),
    'M4': dict(hair='curls', width=1.01, nose_w=1.1, lips=1.1),
    'M5': dict(hair='bald', width=1.02, jaw=1.08, brow=1.1),
    'M6': dict(hair='mane', width=.98, jaw=.96, line=.3),
    # body 1 (Quinn)
    'F0': dict(hair='bob', width=.96, jaw=.80, chin=.82, brow=.45, nose=.82, nose_w=.85, lips=1.25, lid=1.12, cheek=1.1),
    'F1': dict(hair='bun', width=.95, jaw=.76, chin=.80, brow=.4, nose=.78, nose_w=.95, lips=1.35, lid=1.08, cheek=1.2, face=.97),
    'F2': dict(hair='long', width=.97, jaw=.84, chin=.86, brow=.5, nose=.9, nose_w=.8, lips=1.15, lid=1.15, cheek=.95, face=1.02),
    'F3': dict(hair='tail', width=.95, jaw=.80, chin=.82, brow=.42, nose=.84, nose_w=.86, lips=1.2, lid=1.12, cheek=1.05),
    'F4': dict(hair='curly', width=.96, jaw=.80, chin=.82, brow=.42, nose=.84, nose_w=1.0, lips=1.35, lid=1.1, cheek=1.1),
    'F5': dict(hair='pixie', width=.95, jaw=.78, chin=.80, brow=.42, nose=.80, nose_w=.85, lips=1.2, lid=1.12, cheek=1.1),
}
SHORT = ('short', 'side', 'crop', 'quiff', 'curls', 'bald', 'pixie')
NO_EARS = ('bob', 'long', 'mane', 'curly')                      # hair hangs over them


def smin(a, b, k):
    h = k - abs(a - b)
    return (a if a < b else b) - (h * h / (4 * k) if h > 0 else 0)


def smax(a, b, k):
    return -smin(-a, -b, k)


def ellipsoid(x, y, z, c, r):
    a, b, d = (x - c[0]) / r[0], (y - c[1]) / r[1], (z - c[2]) / r[2]
    k0 = math.sqrt(a * a + b * b + d * d)
    a, b, d = a / r[0], b / r[1], d / r[2]
    k1 = math.sqrt(a * a + b * b + d * d)
    return k0 * (k0 - 1) / k1 if k1 > 1e-6 else -min(r)


def capsule(x, y, z, a, b, ra, rb):
    ux, uy, uz = b[0] - a[0], b[1] - a[1], b[2] - a[2]
    px, py, pz = x - a[0], y - a[1], z - a[2]
    t = (px * ux + py * uy + pz * uz) / (ux * ux + uy * uy + uz * uz)
    t = 0 if t < 0 else 1 if t > 1 else t
    px, py, pz = px - ux * t, py - uy * t, pz - uz * t
    return math.sqrt(px * px + py * py + pz * pz) - (ra + (rb - ra) * t)


def ball(x, y, z, c, r):
    return math.sqrt((x - c[0]) ** 2 + (y - c[1]) ** 2 + (z - c[2]) ** 2) - r


def step(a, b, v):
    t = (v - a) / (b - a)
    t = 0 if t < 0 else 1 if t > 1 else t
    return t * t * (3 - 2 * t)


def skin(x, y, z, q, soft=False):
    """Distance to the bare head. soft = without nose wings, lips and lids (under a mask)."""
    ax = abs(x)
    w, j = q['width'], q['jaw']
    d = ellipsoid(ax, y, z, (0, -1.0, 167.9), (7.45 * w, 9.2, 8.9))
    d = smin(d, ellipsoid(ax, y, z, (0, 2.3, 162.2), (5.7 * w, 6.3, 7.6 * q['face'])), 2.6)
    d = smin(d, capsule(ax, y, z, (4.35 * w * (.55 + .45 * j), .3, 158.8), (1.1 * j, 6.6, 155.6), 1.5 * j, 1.35 * q['chin']), 2.4)
    d = smin(d, ball(ax, y, z, (3.9 * w, 5.3, 162.0), 1.9 + .25 * q['cheek']), 2.2)
    d = smin(d, ball(ax, y, z, (0, 7.2, 155.5), 1.25 * q['chin'] + .1), 1.6)
    d = smin(d, capsule(ax, y, z, (0, -2.0, 160), (0, -3.6, 140), 4.9, 5.5), 1.8)
    d = smin(d, ellipsoid(ax, y, z, (0, 2.6, 158.6), (4.7 * (.6 + .4 * j), 5.3, 4.4)), 1.8)                   # full cheeks around the mouth
    d = smin(d, ellipsoid(ax, y, z, (0, 7.0, 158.4), (2.9, 1.9, 2.3)), 1.4)                     # the muzzle the lips sit on
    if z < 152 and not soft:
        return d
    d = smin(d, capsule(ax, y, z, (1.5, 7.55, 167.7), (4.2 * w, 6.35, 167.8), .45 + .25 * q['brow'], .5), 1.9)
    n = q['nose']
    tip = 9.2 + .95 * n
    if y > 4 and ax < 7:
        # Eye sockets, then the ball and the lids around it.
        d = smax(d, -ellipsoid(ax, y, z, (3.0, 9.3, 165.2), (1.95, 1.55, 1.25)), 1.5)
        nose = capsule(ax, y, z, (0, 7.9, 166.6), (0, tip - .55, 161.9), .55, .72)
        nose = smin(nose, ball(ax, y, z, (0, tip - .65, 161.65), .86), .7)
        if not soft:
            nose = smin(nose, ellipsoid(ax, y, z, (.98 * q['nose_w'], tip - 1.55, 161.35), (.62, .85, .6)), .45)
        d = smin(d, nose, 1.15)
        if not soft:
            d = smax(d, -ellipsoid(ax, y, z, (.5 * q['nose_w'], tip - 1.05, 160.75), (.25, .42, .26)), .18)
            fl = q['lips']
            up = capsule(ax, y, z, (.35, 8.72, 158.86), (2.45, 7.4, 158.5), .25 * fl, .12)
            low = capsule(ax, y, z, (0, 8.62, 158.12), (2.05, 7.55, 158.35), .30 * fl, .12)
            d = smin(d, smin(up, low, .1), .42)
            groove = capsule(ax, y, z, (0, 9.3, 158.52), (2.65, 7.75, 158.45), .1, .06)
            d = smax(d, -groove, .22)
            d = smax(d, -capsule(ax, y, z, (0, 9.45, 160.4), (0, 9.2, 159.5), .16, .2), .4)       # philtrum
        ex, ey, ez = ax - EYE[0], y - EYE[1], z - EYE[2]
        e = math.sqrt(ex * ex + ey * ey + ez * ez)
        if e < 3.2:
            s = ex / 1.62
            open_up = .56 * q['lid'] * max(0, 1 - s * s) + .05 * ex
            open_low = .40 * max(0, 1 - s * s) - .05 * ex
            lid = e - (EYE_R + .17)
            gap = min(open_up - ez, ez + open_low) if abs(s) < 1 else -abs(s) + 1
            lid = smax(lid, gap * .9, .1)
            crease = abs(ez - open_up - .42)                                                    # fold of the upper lid
            if ez > 0 and abs(s) < 1.1:
                lid += .09 * max(0, 1 - crease / .16)
            d = smin(smax(d, -(e - EYE_R - .1), .1), lid, .3)
            d = min(d, e - EYE_R)
    return d


EAR = (7.15, -.6, 164.2)


def ear(x, y, z, q):
    """Distance to the ear on the +X side: a bowl with a rim and a lobe, leaning away from the head."""
    x, y, z = x - EAR[0] * q['width'], y - EAR[1], z - EAR[2]
    x, y = x * .94 + y * .34, y * .94 - x * .34                  # opens to the front
    y += .16 * z
    d = ellipsoid(x, y, z, (.15, 0, .35), (.55, 1.65, 2.75))
    d = smin(d, ellipsoid(x, y, z, (.05, .45, -1.9), (.42, .75, 1.0)), .5)
    d = smax(d, -ellipsoid(x, y, z, (.75, .25, .45), (.55, 1.05, 1.95)), .3)
    d = smin(d, capsule(x, y, z, (.28, -.25, 1.5), (.22, -.45, -.9), .2, .24), .25)
    return d


def hair_height(x, y, z, q):
    """Thickness of the hair above the skin; below zero is bare skin."""
    ax, style = abs(x), q['hair']
    # Hair line: over the forehead, down the temples, around the ear, into the neck.
    front = 171.9 + .35 * q['line'] - .030 * ax * ax + (.5 * q['line'] * max(0, 1 - (ax - 4.2) ** 2 / 3))
    temple = 166.2 if style in SHORT else 165.0
    line = front + (temple - front) * step(6.4, 2.6, y)
    line = line + (167.0 - line) * step(2.2, 1.4, y) * step(-3.4, -2.4, y)
    line = line + ((158.2 if style in ('crop', 'bald') else 157.0) - line) * step(-1.8, -3.6, y)
    over = z - line + .16 * math.sin(x * 5.1 + y * 3) + .10 * math.sin(x * 11.7 + z * 2)
    grow = step(0, {'crop': 5.0, 'short': 3.6, 'side': 2.8, 'quiff': 3.4, 'curls': 3.0, 'pixie': 3.2}.get(style, 2.2), over)
    top = step(167, 175, z)
    base = {'crop': .28, 'short': .55 + .75 * top, 'side': .55 + 1.15 * top, 'bob': 1.1, 'bun': .75, 'long': 1.15,
            'quiff': .45 + .8 * top, 'curls': 1.15 + .75 * top, 'bald': 0, 'mane': .95, 'tail': .75, 'curly': 1.3, 'pixie': .6 + .6 * top}[style]
    h = base * grow
    if style == 'side':
        part = math.exp(-((x - 3.0) / .42) ** 2) * step(171, 174, z)                            # the parting
        h *= 1 - .75 * part
    strands = math.sin(x * 6.3 + 1.7 * math.sin(y * .8)) * .5 + math.sin(x * 13.1 + y * 2.1 + z * .7) * .3
    if style in ('bun', 'tail'):
        strands = math.sin((z + y * .5) * 6 + ax) * .6
    h += .05 * strands * step(.1, .6, h)
    if style == 'curls':
        h += .34 * curl(x, y, z) * step(.1, .8, h)
    return over, h


def curl(x, y, z):
    return math.sin(x * 2.9 + 1.6 * math.sin(z * 1.3)) * math.sin(y * 3.1 + 1.6 * math.sin(x * 1.2)) + .8 * math.sin(z * 3.0 + 1.5 * math.sin(y * 1.4))


def hair_volume(x, y, z, q):
    """Hair that hangs or is tied, as its own shape (distance), or None."""
    ax, style = abs(x), q['hair']
    wave = .10 * math.sin(math.atan2(x, -y) * 34) + .05 * math.sin(math.atan2(x, -y) * 71 + z)
    if style == 'bob':
        d = ellipsoid(ax, y, z, (0, -1.9, 165.2), (9.1, 9.2, 10.2)) + wave
        d = smax(d, 156.6 + .25 * ax - z, .8)
        return smax(d, y - (2.6 - .16 * max(0, 168 - z)), 1.2)
    if style == 'long':
        d = ellipsoid(ax, y, z, (0, -2.2, 164.6), (8.9, 9.0, 10.6)) + wave
        d = smin(d, ellipsoid(ax, y, z, (0, -4.6, 154.5), (8.0, 4.4, 10.5)) + wave, 1.5)
        return smax(d, y - (2.4 - .26 * max(0, 168 - z)), 1.2)
    if style == 'bun':
        return ellipsoid(x, y, z, (0, -10.6, 171.4), (3.1, 2.6, 2.9)) + .10 * math.sin(math.atan2(x, z - 171.4) * 3 + y * 5)
    if style == 'mane':
        d = ellipsoid(ax, y, z, (0, -2.2, 165.2), (8.5, 8.8, 10.0)) + wave
        d = smin(d, ellipsoid(ax, y, z, (0, -4.0, 157.5), (7.7, 4.6, 7.6)) + wave, 1.5)
        return smax(d, y - (1.8 - .20 * max(0, 168 - z)), 1.2)
    if style == 'curly':
        d = ellipsoid(ax, y, z, (0, -2.6, 167.4), (10.2, 9.8, 10.6)) - .42 * curl(x, y, z)
        d = smax(d, min(y - 1.6, 172.2 - .03 * ax * ax - z), .9)
        return smax(d, 157.8 + .3 * max(0, y + 2) - z, .9)
    if style == 'tail':
        d = ellipsoid(x, y, z, (0, -10.4, 171.2), (1.9, 2.0, 1.9))
        d = smin(d, capsule(x, y, z, (0, -11.6, 170.6), (0, -13.0, 164.5), 2.0, 2.2), .8)
        return smin(d, capsule(x, y, z, (0, -13.0, 164.5), (.4, -11.8, 154.0), 2.2, .9), .8) + .10 * math.sin(math.atan2(x, -y - 11.5) * 9 + z * .5)
    if style == 'quiff':
        return smin(capsule(x, y, z, (-3.3, 4.7, 175.0), (3.2, 4.9, 176.2), 2.1, 2.5), ellipsoid(x, y, z, (0, .6, 175.8), (5.2, 5.4, 2.4)), 1.6) + .07 * math.sin(x * 6 + y)
    if style == 'pixie':
        return capsule(x, y, z, (4.4, 5.6, 172.0), (-3.4, 5.4, 174.6), 1.0, 1.6) + .06 * math.sin(x * 5 - y * 3)
    return None


def mask_field(x, y, z):
    """Cloth mask: positive inside. From the bridge of the nose to under the chin, with bands to the ears."""
    ax = abs(x)
    top = 163.6 - .018 * ax * ax - .25 * max(0, ax - 5)
    inside = min(top - z, z - 153.0 + .25 * max(0, y - 4), y - 2.4)
    band = min(.42 - abs(z - (162.1 + .12 * (4 - y))), 4 - y, y + .6)
    return max(inside, band)


def surface(q):
    """Returns the distance function and the function that names what a point on it is."""
    masked = q['mask']

    def dist(x, y, z):
        d = skin(x, y, z, q)
        if masked and y > -1.5 and 151 < z < 166:
            m = mask_field(x, y, z)
            if m > -.4:
                cloth = min(skin(x, y, z, q, True), d) - .22
                cloth += .06 * max(0, math.sin((z + abs(x) * .12) * 2.6)) ** 6 * step(3, 5, y)      # pleats
                d = d + (min(d, cloth) - d) * step(-.02, .12, m)
        over, h = hair_height(x, y, z, q)
        if over > 0:
            d -= h
        v = hair_volume(x, y, z, q)
        return d if v is None else smin(d, v, .25)

    def fields(x, y, z):
        over, _ = hair_height(x, y, z, q)
        v = hair_volume(x, y, z, q)
        hair = over * .35 if q['hair'] != 'bald' else min(over * .35, -.10)          # shaved: only a shadow
        if v is not None:
            hair = max(hair, .5 - 2.2 * v)
        ax = abs(x)
        lip = -1.0
        if y > 6:
            peak = 159.17 + .18 * (q['lips'] - 1) * 2 - .10 * max(0, 1 - ax / .45) - .085 * ax * ax
            floor = 157.72 - .18 * (q['lips'] - 1) * 2 + .10 * ax * ax
            lip = min(peak - z, z - floor, 2.6 - ax)
        m = mask_field(x, y, z) if masked else -1
        shade = 1.0
        if y > 7 and ax < 1.3 and 160.2 < z < 161.2:
            shade = .45 + .55 * step(.1, .5, math.hypot(ax - .5 * q['nose_w'], (z - 160.75) * 1.1))
        return tuple(min(1, max(0, t)) for t in (.5 + hair * .5, .5 + lip * .8, .5 + m * 1.2, shade))
    return dist, fields


def spread(n, dense):
    """n values 0..1 placed by a density function."""
    steps = 4000
    total, acc = 0.0, [0.0]
    for i in range(steps):
        total += dense((i + .5) / steps)
        acc.append(total)
    out, k = [], 0
    for i in range(n):
        want = total * i / (n - 1)
        while k < steps - 1 and acc[k + 1] < want:
            k += 1
        out.append((k + (want - acc[k]) / (acc[k + 1] - acc[k])) / steps)
    return out


def add_ear(q, side, verts, tris, colors, cols=36, rows=26):
    cx, cy, cz = EAR[0] * q['width'] + .05, EAR[1], EAR[2] + .2
    first = len(verts)
    for j in range(rows):
        el = math.pi * (j + .5) / rows - math.pi / 2
        for i in range(cols):
            a = 2 * math.pi * i / cols
            dx, dy, dz = math.sin(a) * math.cos(el), math.cos(a) * math.cos(el), -math.sin(el)
            r = 4.0
            for _ in range(60):
                d = ear(cx + dx * r, cy + dy * r, cz + dz * r, q)
                if d < .004:
                    break
                r = max(.02, r - min(d * .8, .5))
            p = (cx + dx * r, cy + dy * r, cz + dz * r)
            verts.append((p[0] * side, p[1], p[2]))
            hollow = math.hypot((p[1] - cy + .16 * (p[2] - cz)) / 1.1, (p[2] - cz - .3) / 1.9)
            colors.append((0.0, 0.0, 0.0, .62 + .38 * step(.5, 1.05, hollow)))
    for j in range(rows - 1):
        for i in range(cols):
            a, b = first + j * cols + i, first + j * cols + (i + 1) % cols
            c, d = a + cols, b + cols
            tris += [(a, b, c), (b, d, c)] if side > 0 else [(a, c, b), (b, c, d)]


def build(name, cols=200, rows=150):
    """Returns vertices, triangles, normals and colours of one head."""
    q = dict(BASE, **HEADS[name])
    dist, fields = surface(q)
    # Columns: angle from the front. Rows: from the crown to below the chin, then down the neck.
    around = [(u - .5) * 2 * math.pi for u in spread(cols + 1, lambda u: 1 / (.35 + 10 * max(0, abs(u - .5) - .13)) + .35)][:cols]
    down = spread(rows, lambda v: .45 + 1.5 * step(.18, .36, v) * step(.90, .78, v) + 1.6 * step(.49, .53, v) * step(.62, .585, v))
    low = 146.0 if q['hair'] == 'long' else 149.0
    rays = []
    for v in down:
        if v < .86:
            rays.append((CENTRE_Z, math.pi / 2 - (v / .86) * math.radians(141)))
        else:
            rays.append((CENTRE_Z - (v - .86) / .14 * (CENTRE_Z - low - 5.5 * math.tan(math.radians(51))), -math.radians(51)))
    verts, last = [], [13.0] * cols
    for cz, el in rays:
        ce, se = math.cos(el), math.sin(el)
        for i, a in enumerate(around):
            dx, dy, dz = math.sin(a) * ce, math.cos(a) * ce, se
            r = max(last[i], last[i - 1]) + 1.2
            while dist(dx * r, dy * r, cz + dz * r) < .05 and r < 34:
                r += 1.5
            for _ in range(60):
                d = dist(dx * r, dy * r, cz + dz * r)
                if d < .004:
                    break
                r -= min(d * .8, .9)
                if r < .5:
                    break
            last[i] = r
            verts.append((dx * r, dy * r, cz + dz * r))
    tris = []
    for j in range(rows - 1):
        for i in range(cols):
            a, b = j * cols + i, j * cols + (i + 1) % cols
            c, d = a + cols, b + cols
            tris += [(a, b, c), (b, d, c)]
    colors = [fields(*v) for v in verts]
    if q['hair'] not in NO_EARS:
        for side in (1, -1):
            add_ear(q, side, verts, tris, colors)
    normals = [[0.0, 0.0, 0.0] for _ in verts]
    for a, b, c in tris:
        p, q1, r1 = verts[a], verts[b], verts[c]
        u = [q1[k] - p[k] for k in range(3)]
        w = [r1[k] - p[k] for k in range(3)]
        n = (u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0])
        for t in (a, b, c):
            for k in range(3):
                normals[t][k] += n[k]
    flip = 0
    for v, n in zip(verts, normals):
        flip += v[0] * n[0] + v[1] * n[1]
        ln = math.sqrt(n[0] ** 2 + n[1] ** 2 + n[2] ** 2) or 1
        n[0], n[1], n[2] = n[0] / ln, n[1] / ln, n[2] / ln
    if flip < 0:                                              # normals outwards
        normals = [[-c for c in n] for n in normals]
    else:                                                     # Unreal: clockwise seen from outside
        tris = [(a, c, b) for a, b, c in tris]
    return verts, tris, normals, colors
