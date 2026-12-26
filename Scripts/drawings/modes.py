"""The pictures of the three game modes, 960 x 540: a corridor of the vault, the street of the sleepers, and the city inside the ring of light."""
import math
import random

from .figures import asleep, carrier, machine
from .pen import circle, fade, group, hexa, line, mix, oval, path, picture, rect, text

W, H = 960, 540
BLUR = ''.join(f'<filter id="soft{n}" x="-60%" y="-60%" width="220%" height="220%"><feGaussianBlur stdDeviation="{n}"/></filter>' for n in (3, 8, 26))


def rgb(h):
    return tuple(int(h[i:i + 2], 16) for i in (1, 3, 5))


def glow(x, y, r, color, much=.9):
    d, f = fade((0, color, much), (.35, color, much * .42), (1, color, 0), radial=('50%', '50%', '50%'))
    return f'<defs>{d}</defs>' + circle(x, y, r, f)


def polygon(points, fill, **more):
    return path('M' + ' L'.join(f'{x:.1f},{y:.1f}' for x, y in points) + ' Z', fill, **more)


def heist():
    """Down a corridor of the maze to the coin."""
    vx, vy, f, eye, half, high = 480, 236, 470, 1.62, 2.0, 3.1
    at = lambda x, y, z: (vx + f * x / z, vy - f * (y - eye) / z)
    d, sky = fade((0, '#070a18'), (.5, '#1a1c3c'), (1, '#4a2a3a'))
    r = random.Random(4)
    out = f'<defs>{d}</defs>' + rect(0, 0, W, H, sky) + ''.join(circle(r.randrange(W), r.randrange(170), r.uniform(.6, 1.7), '#dfe6ff', opacity=round(r.uniform(.3, .9), 2)) for _ in range(90))
    end = 13.0
    # The beam that shows where the coin is.
    b, beam = fade((0, '#ffb347', 0), (.5, '#ffd98a', .75), (1, '#ffb347', 0), x2=1, y2=0)
    out += f'<defs>{b}</defs>' + rect(vx - 26, 0, 52, 200, beam) + glow(vx, 150, 250, '#ffb347', .45)
    # Wall at the end with the open door of the vault.
    out += polygon([at(-half, 0, end), at(-half, high, end), at(half, high, end), at(half, 0, end)], '#2b2a3c')
    x, y = at(0, 1.5, end)
    # The floor, one row of slabs after the other.
    deep = [end * .80 ** k for k in range(12)]
    for a, z in zip(deep, deep[1:]):
        warm = max(0, 1 - (end - a) / 8)
        near = max(0, 1 - abs(z - 2.9) / 1.9)
        for i in range(4):
            x0, x1 = -half + i, -half + i + 1
            c = mix(mix(rgb('#20222f'), rgb('#7a4a2e'), .75 * warm), rgb('#8a5230'), .55 * near)
            c = mix(c, (0, 0, 0), .10 if (i + deep.index(a)) % 2 else 0)
            out += polygon([at(x0, 0, a), at(x1, 0, a), at(x1, 0, z), at(x0, 0, z)], hexa(c), stroke='#0d0e16', stroke_width=round(1 + 3 / z, 1))
    # Walls: plates with rivets, a line of light on top, gaps where other corridors start.
    for s in (-1, 1):
        for k, (a, z) in enumerate(zip(deep, deep[1:])):
            warm, near = max(0, 1 - (end - a) / 7), max(0, 1 - abs(z - 2.8) / 2.2)
            if (k == 4 and s < 0) or (k == 5 and s > 0):
                out += polygon([at(s * half, 0, a), at(s * half, high, a), at(s * (half + 2), high, a), at(s * (half + 2), 0, a)], '#1b1c2b') + polygon([at(s * half, high, a), at(s * (half + 2), high, a), at(s * (half + 2), high - .07, a), at(s * half, high - .07, a)], '#ffb347', opacity=.8)
                out += polygon([at(s * half, 0, a), at(s * (half + 2), 0, a), at(s * (half + 2), 0, z), at(s * half, 0, z)], '#171824')
                continue
            c = mix(mix(rgb('#2f3346'), rgb('#8a5636'), .7 * warm), rgb('#9a6238'), .5 * near)
            out += polygon([at(s * half, 0, a), at(s * half, high, a), at(s * half, high, z), at(s * half, 0, z)], hexa(c), stroke='#11121c', stroke_width=round(1.2 + 4 / z, 1))
            m0, m1 = a - (a - z) * .12, z + (a - z) * .12
            out += polygon([at(s * half, .35, m0), at(s * half, high - .45, m0), at(s * half, high - .45, m1), at(s * half, .35, m1)], hexa(mix(c, (0, 0, 0), .16)))
            for q in (m0, m1):
                for v in (.2, high - .3):
                    p = at(s * half, v, q)
                    out += circle(round(p[0], 1), round(p[1], 1), round(9 / q, 1), hexa(mix(c, (255, 220, 180), .35)))
            out += polygon([at(s * half, high, a), at(s * half, high + .13, a), at(s * half, high + .13, z), at(s * half, high, z)], '#ffc46b')
    # The door and the coin.
    out += glow(x, y, 150, '#ffb347', .9) + circle(x, y, 47, '#6d7180') + circle(x, y, 47, stroke='#c9d0dd', stroke_width=3) + ''.join(rect(x - 3, y - 45, 6, 8, '#2a2d3a', 2, transform=f'rotate({i * 30} {x} {y})') for i in range(12)) + circle(x, y, 34, '#fff0c4')
    out += circle(x, y, 23, '#d98a1c') + circle(x, y, 21, '#ffc14d') + circle(x, y, 16.5, stroke='#d98a1c', stroke_width=1.6) + text('B', x, y + 10, 27, '#a85f0c', 900) + line(f'M{x - 4},{y - 13} v4 M{x + 3},{y - 13} v4 M{x - 4},{y + 9} v4 M{x + 3},{y + 9} v4', '#a85f0c', 2.4)
    # Guards: one in the light of the door, two at the corners.
    p, q = at(-1.2, 0, 7.4), at(1.42, 0, 4.9)
    out += machine(round(p[0]), round(p[1]), 122, '#12131d', light='#e0a050') + machine(round(q[0]), round(q[1]), 178, '#0f1019', light='#e0a050')
    # Whoever comes for it.
    out += glow(588, 256, 230, '#ff9d2e', .8) + oval(482, 526, 150, 15, '#05060b', opacity=.55, filter='url(#soft8)') + carrier(480, 530, 262, '#0b0c14', light='#ffb35c')
    return finish(out)


def zombies():
    """The street of the sleepers under a clock that has stopped."""
    d, sky = fade((0, '#04120f'), (.45, '#0f4236'), (.8, '#5f9a5c'), (1, '#c9d98a'))
    r = random.Random(12)
    out = f'<defs>{d}</defs>' + rect(0, 0, W, 420, sky)

    def houses(base, low, high, color, lit, seed, gap=None):
        q, x, o = random.Random(seed), -10, ''
        while x < W:
            w, h = q.randrange(46, 104), q.randrange(low, high)
            if not gap or x + w < gap[0] or x > gap[1]:
                o += rect(x, base - h, w + 1, h + 60, color) + (rect(x + w * .3, base - h - 18, 5, 20, color) if q.random() < .4 else '')
                o += ''.join(rect(x + 9 + i * 16, base - h + 14 + j * 24, 8, 12, lit) for i in range(int((w - 12) // 16)) for j in range(int(h // 24)) if q.random() < .13)
            x += w
        return o
    out += houses(400, 120, 230, '#1c5442', '#7fae6c', 5)
    # The tower with the clock.
    out += glow(480, 150, 330, '#e6f0a8', .5) + rect(414, 96, 132, 330, '#0e3329') + path('M400,96 H560 L540,64 H420 Z', '#0b2a22') + path('M430,64 L480,-14 L530,64 Z', '#0e3329') + ''.join(rect(432 + i * 36, 262, 24, 60, '#0a241d', 12) for i in range(3)) + rect(402, 236, 156, 9, '#0b2a22')
    out += circle(480, 166, 62, '#0b2a22') + circle(480, 166, 54, '#f3f5cf') + ''.join(rect(477.5, 117, 5, 11 if i % 3 else 17, '#0b2a22', transform=f'rotate({i * 30} 480 166)') for i in range(12)) + line('M480,166 V136', '#0b2a22', 7) + line('M480,166 V124', '#0b2a22', 4) + circle(480, 166, 5.5, '#0b2a22')
    out += line('M498,186 L512,206 L506,214 L520,232', '#0b2a22', 2.4)                                      # a crack
    out += houses(430, 150, 300, '#0f382d', '#a8c878', 9, (330, 620)) + houses(470, 210, 360, '#0a271f', '#c7d98a', 23, (210, 750))
    # The street and its fog.
    g, street = fade((0, '#3f6b4a'), (1, '#07130f'))
    m, fog = fade((0, '#c9d98a', 0), (.5, '#c9d98a', .5), (1, '#c9d98a', 0))
    out += f'<defs>{g}{m}</defs>' + polygon([(0, 420), (W, 420), (W, H), (0, H)], street) + polygon([(470, 420), (490, 420), (530, H), (430, H)], '#c9d98a', opacity=.16) + rect(0, 366, W, 100, fog)
    for row, (y, h, c, count, edge) in enumerate(((436, 84, '#2c6b50', 19, None), (456, 122, '#17493a', 14, None), (484, 176, '#0c2c23', 9, '#7fae6c'))):
        for k in range(count):
            x = (k + .5) * W / count + r.uniform(-16, 16)
            if abs(x - 480) > (24, 70, 150)[row]:
                out += asleep(round(x), y + r.randrange(-4, 5), h * r.uniform(.92, 1.08), c, row * 40 + k, edge)
        out += rect(0, y - 46, W, 70, fog, opacity=.55)
    out += glow(560, 330, 250, '#ff9d2e', .85) + oval(484, 528, 130, 13, '#030806', opacity=.6, filter='url(#soft8)') + carrier(480, 530, 220, '#050c0a', light='#ffb35c')
    out += asleep(92, 566, 330, '#030a08', 71, '#9cc07a') + asleep(868, 570, 340, '#030a08', 76, '#9cc07a')
    return finish(out)


def royale():
    """The whole city from a roof: the ring of light closes, red eyes everywhere."""
    cam, look, f = (0.0, -400.0, 262.0), math.radians(27), 660
    cs, sn = math.cos(look), math.sin(look)

    def at(x, y, z):
        dx, dy, dz = x - cam[0], y - cam[1], z - cam[2]
        deep, up = dy * cs - dz * sn, dy * sn + dz * cs
        return W / 2 + f * dx / deep, H * .60 - f * up / deep
    d, haze = fade((0, '#ff9a4a', .95), (.3, '#c8553c', .6), (1, '#7a3a4a', 0))
    out = f'<defs>{d}</defs>' + rect(0, 0, W, H, '#5a3040')
    r, ring, middle = random.Random(21), 225, (30, 190)
    inside = lambda x, y: math.hypot(x - middle[0], y - middle[1]) < ring
    grid, eyes = 50, ''
    blocks = [(i * grid, j * grid) for i in range(-24, 25) for j in range(-6, 52) if abs(i) < 9 + j * .8 + 6]
    out += polygon([at(-900, -200, 0), at(-900, 700, 0), at(900, 700, 0), at(900, -200, 0)], '#141a2e')
    # The ground inside the ring is lit.
    circle_at = lambda z, n=72, start=0, end=360: [at(middle[0] + ring * math.cos(math.radians(start + (end - start) * k / n)), middle[1] + ring * math.sin(math.radians(start + (end - start) * k / n)), z) for k in range(n + 1)]
    out += polygon(circle_at(0), '#6a4a4e')
    # The ring: a wall of light. Its parts stand between the houses, so everything is drawn from the back to the front.
    low, high = circle_at(0), circle_at(150)
    parts = [(middle[1] + ring * math.sin(math.radians((k + .5) * 5)), k) for k in range(72)]
    for y, what in sorted([(b[1], b) for b in blocks] + parts, key=lambda p: (-p[0], -abs(p[1][0]) if isinstance(p[1], tuple) else 0)):
        if isinstance(what, int):
            k, back = what, y > middle[1]
            g, wall = fade((0, '#ffb347', 0), (1, '#ff9d2e', round((.66 if back else .40) * (1 + .2 * math.sin(k * 1.9)), 2)))
            foot = f'M{low[k][0]:.1f},{low[k][1]:.1f} L{low[k + 1][0]:.1f},{low[k + 1][1]:.1f}'
            out += f'<defs>{g}</defs>' + polygon([high[k], high[k + 1], low[k + 1], low[k]], wall) + line(foot, '#ff9d2e', 8, opacity=.45) + line(foot, '#ffe9c0', 2.8)
            continue
        x = what[0]
        lit, far = inside(x + 17, y + 17), min(1, max(0, (y - 100) / 1500))
        size, tall = 33, r.uniform(16, 46) + (r.uniform(20, 92) if math.hypot(x - 30, y - 210) < 170 else 0)
        if y < -120:
            tall = min(tall, 24)
        base = rgb('#7a5a6a') if lit else rgb('#262c4a')
        base = mix(base, rgb('#a85444'), far ** .7 * .85)
        base = mix(base, (255, 240, 220), r.uniform(0, .10))
        top, front, side = mix(base, (255, 214, 160), .30 if lit else .10), mix(base, (0, 0, 10), .30), mix(base, (0, 0, 10), .52)
        x1, y1 = x + size, y + size
        out += polygon([at(x, y, 0), at(x, y, tall), at(x1, y, tall), at(x1, y, 0)], hexa(front))
        if x > 0:
            out += polygon([at(x, y, 0), at(x, y, tall), at(x, y1, tall), at(x, y1, 0)], hexa(side))
        elif x1 < 0:
            out += polygon([at(x1, y, 0), at(x1, y, tall), at(x1, y1, tall), at(x1, y1, 0)], hexa(side))
        out += polygon([at(x, y, tall), at(x1, y, tall), at(x1, y1, tall), at(x, y1, tall)], hexa(top))
        if y < 520:
            for i in range(4):
                for j in range(int(tall // 9)):
                    if r.random() < (.42 if lit else .16):
                        a, b = at(x + 4 + i * 7.4, y, tall - 5 - j * 9), at(x + 8.4 + i * 7.4, y, tall - 9.4 - j * 9)
                        out += rect(round(a[0], 1), round(a[1], 1), round(b[0] - a[0], 1), round(b[1] - a[1], 1), '#ffd58a' if lit else '#7f8ac0', opacity=.9)
        if r.random() < .34 and y < 700:
            e = at(x + r.uniform(4, 29), y + r.uniform(4, 28), tall + 3) if r.random() < .5 else at(x + 39, y + r.uniform(0, 40), 2)
            s = 700 / (y - cam[1] + 60)
            eyes += circle(round(e[0], 1), round(e[1], 1), round(s * 1.35, 1), '#ff3b22') + circle(round(e[0], 1), round(e[1], 1), round(s * 4.4, 1), '#ff3b22', opacity=.28)
    out += rect(0, 0, W, 190, haze) + eyes + polygon(low, 'none', stroke='#ff9d2e', stroke_width=12, opacity=.35, filter='url(#soft3)') + polygon(low, 'none', stroke='#ffe9c0', stroke_width=2.6, opacity=.72)
    # The roof in front, and whoever wants to be the last one.
    out += glow(300, 470, 260, '#ff9d2e', .30) + polygon([(0, 474), (430, 440), (560, H), (0, H)], '#090b16') + polygon([(0, 462), (430, 428), (440, 440), (0, 476)], '#1a1d30') + line('M0,462 L430,428', '#ffb35c', 2.4) + line('M430,428 L440,441 L566,H'.replace('H', str(H)), '#5a3d3a', 2)
    out += rect(36, 396, 74, 80, '#0d1020') + rect(36, 396, 74, 7, '#2a2d46') + line('M36,396 H110', '#ffb35c', 1.6) + line('M70,396 V330', '#0d1020', 4) + line('M58,340 H82 M61,352 H79', '#0d1020', 3)
    out += carrier(262, 508, 236, '#05060d', torch=False, light='#ffb35c')
    out += machine(806, 556, 176, '#080a14', light='#c0533a') + machine(902, 570, 214, '#05060d', light='#c0533a')
    return finish(out)


def finish(inner):
    """Dark corners, and light that spreads a little."""
    d, dark = fade((0, '#000', 0), (.62, '#000', 0), (1, '#000', .62), radial=('50%', '46%', '72%'))
    return picture(inner + f'<defs>{d}</defs>' + rect(0, 0, W, H, dark), W, H, defs=BLUR)


MODES = (('heist', heist), ('zombies', zombies), ('royale', royale))


def sheet():
    """1024 x 2048: the three pictures one below the other. (picture, width, height)"""
    out = ''
    for k, (_, draw) in enumerate(MODES):
        svg = draw()
        for n in (3, 8, 26):                                                                       # a name counts for the whole page
            svg = svg.replace(f'soft{n}"', f'soft{n}_{k}"').replace(f'#soft{n})', f'#soft{n}_{k})')
        out += group(svg, transform=f'translate(0 {k * 640}) scale(1.06667)')
    return picture(out, 1024, 2048), 1024, 2048
