"""What hangs in the streets of the city: the signs of the 18 shops, four large billboards and twelve posters. Every shop, event and place is invented."""
import math

from .figures import asleep, carrier
from .pen import circle, fade, flame, group, hourglass, line, oval, path, picture, rect, text

# In the order of the names in TTCityGenerator.cpp and city.mjs.
SHOPS = ('WICK & SONS', 'SLOW COFFEE', 'LAST MINUTE', 'NOON BAKERY', 'SECOND HAND', 'TICK TOCK REPAIRS', 'EARLY BIRD', 'CANDLE HOUSE', 'HALF PAST EIGHT', 'OLD TIMES BOOKS', 'THE LONG LUNCH', 'LEAP YEAR FLOWERS',
         'MIDNIGHT NOODLES', 'PENDULUM DANCE', 'SUNDIAL TRAVEL', "TOMORROW'S NEWS", 'QUARTER MARKET', 'SPARE HOUR GAMES')
SIGN, BOARD, POSTER = (1024, 128), (896, 448), (512, 683)


# ---- shop signs, 1024 x 128 ------------------------------------------------------------------------

def clock(x, y, r, face, hands, hour, minute, rim=None):
    h, m = math.radians(hour * 30 + minute / 2 - 90), math.radians(minute * 6 - 90)
    return (circle(x, y, r, face, stroke=rim or hands, stroke_width=r * .13) + line(f'M{x},{y} L{x + math.cos(h) * r * .5:.1f},{y + math.sin(h) * r * .5:.1f}', hands, r * .14) + line(f'M{x},{y} L{x + math.cos(m) * r * .74:.1f},{y + math.sin(m) * r * .74:.1f}', hands, r * .09)
            + circle(x, y, r * .09, hands))


def candle(x, y, h, wax, fire=True):
    return rect(x - h * .15, y - h * .55, h * .30, h * .55, wax, h * .05) + (flame(x, y - h * .58, h * .44) if fire else '')


def cup(x, y, s, c, steam=None):
    k = s / 100
    out = path(f'M{x - 38 * k},{y - 20 * k} H{x + 30 * k} C{x + 30 * k},{y + 14 * k} {x + 18 * k},{y + 30 * k} {x - 4 * k},{y + 30 * k} C{x - 26 * k},{y + 30 * k} {x - 38 * k},{y + 14 * k} {x - 38 * k},{y - 20 * k} Z', c)
    out += line(f'M{x + 29 * k},{y - 12 * k} C{x + 50 * k},{y - 14 * k} {x + 46 * k},{y + 14 * k} {x + 20 * k},{y + 12 * k}', c, 7 * k) + rect(x - 46 * k, y + 35 * k, 84 * k, 6 * k, c, 3 * k)
    if steam:
        for dx in (-20, -2, 16):
            out += line(f'M{x + dx * k},{y - 28 * k} c{-9 * k},{-9 * k} {9 * k},{-15 * k} 0,{-26 * k}', steam, 5 * k)
    return out


def flower(x, y, r, petal, heart, n=6):
    return ''.join(oval(x + r * .62, y, r * .42, r * .26, petal, transform=f'rotate({k * 360 / n} {x} {y})') for k in range(n)) + circle(x, y, r * .26, heart)


def shop(k):
    w, h = SIGN
    name = SHOPS[k]
    both = lambda f: f(74) + f(950)
    if k == 0:
        return rect(0, 0, w, h, '#1d3b2f') + rect(9, 9, w - 18, h - 18, 'none', 6, stroke='#d9b15f', stroke_width=3) + both(lambda x: candle(x, 104, 78, '#f3e6c8')) + text('WICK & SONS', 512, 87, 70, '#f1d58f', 700, space=10)
    if k == 1:
        return rect(0, 0, w, h, '#5a3420') + rect(0, 104, w, 24, '#3d2114') + cup(110, 62, 88, '#fbf1dd', '#d9b48c') + text('slow coffee', 200, 84, 84, '#fbf1dd', 300, 'start', 6) + ''.join(circle(930 - i * 34, 62, 9 - i, '#d9b48c') for i in range(5))
    if k == 2:
        return rect(0, 0, w, h, '#c4161c') + group(''.join(rect(i * 70 - 40, -10, 26, 150, '#b51218') for i in range(17)), transform='skewX(-20) translate(40 0)') + clock(92, 64, 44, '#ffffff', '#1a1a1c', 11, 59) + text('LAST MINUTE', 520, 98, 100, '#ffffff', 900, font_style='italic', space=2)
    if k == 3:
        rays = ''.join(line(f'M{100 + 40 * math.cos(a):.1f},{92 + 40 * math.sin(a):.1f} L{100 + 62 * math.cos(a):.1f},{92 + 62 * math.sin(a):.1f}', '#c86a1b', 7) for a in [math.pi + i * math.pi / 6 for i in range(7)])
        loaf = path('M850,88 C840,60 870,44 912,44 C954,44 984,60 974,88 C974,96 850,96 850,88 Z', '#c86a1b') + line('M880,54 L892,78 M908,50 L920,76 M936,52 L948,76', '#ffe9c2', 6)
        return rect(0, 0, w, h, '#ffdf9e') + rect(0, 108, w, 20, '#c86a1b') + rays + path('M70,92 A30,30 0 0 1 130,92 Z', '#c86a1b') + loaf + text('NOON BAKERY', 490, 88, 78, '#6b2f10', 900, space=4)
    if k == 4:
        hanger = lambda x: line(f'M{x},46 c0,-18 22,-18 18,-4 c-3,8 -18,6 -18,18 M{x},60 L{x + 52},92 H{x - 52} Z', '#f7f0d2', 7)
        return rect(0, 0, w, h, '#2f6b3a') + rect(0, 0, w, 14, '#f0c23e') + rect(0, 114, w, 14, '#f0c23e') + both(lambda x: hanger(x + (18 if x < 500 else -18))) + text('SECOND', 340, 90, 78, '#f7f0d2', 900, space=2) + text('hand', 700, 90, 88, '#f0c23e', 700, font_style='italic')
    if k == 5:
        gear = ''.join(rect(79, 14, 18, 24, '#e9eef3', 3, transform=f'rotate({i * 45} 88 64)') for i in range(8)) + circle(88, 64, 36, '#e9eef3') + clock(88, 64, 26, '#17324f', '#ffc46b', 10, 9, '#17324f')
        return rect(0, 0, w, h, '#17324f') + gear + text('TICK TOCK', 162, 86, 74, '#ffc46b', 900, 'start', 3) + text('REPAIRS', 624, 86, 74, '#e9eef3', 300, 'start', 6)
    if k == 6:
        bird = path('M60,72 C60,44 86,34 106,42 C112,30 128,28 136,38 L152,44 L137,50 C137,78 116,96 90,94 L52,98 L64,84 C61,80 60,76 60,72 Z', '#12343d') + path('M78,62 C92,54 108,60 110,74 C98,84 82,80 78,62 Z', '#ff8a5b') + circle(127, 41, 3.6, '#ffffff')
        return rect(0, 0, w, h, '#ffb59a') + circle(930, 128, 78, '#ff8a5b') + circle(930, 128, 56, '#ffe08a') + bird + text('EARLY BIRD', 500, 90, 82, '#12343d', 900, space=6)
    if k == 7:
        row = ''.join(candle(60 + i * 38, 112, 60 + (i * 29) % 34, ('#fff1d6', '#f2b8a0', '#e08a7a')[i % 3]) for i in range(4)) + ''.join(candle(850 + i * 38, 112, 92 - (i * 23) % 36, ('#e08a7a', '#fff1d6', '#f2b8a0')[i % 3]) for i in range(4))
        return rect(0, 0, w, h, '#3b1730') + rect(0, 110, w, 18, '#260c1f') + row + text('candle house', 512, 84, 80, '#ffd9b0', 300, space=4)
    if k == 8:
        return rect(0, 0, w, h, '#f4f1ea') + rect(0, 0, 190, h, '#101318') + clock(95, 64, 48, '#f4f1ea', '#101318', 8, 30, '#ffb347') + text('HALF PAST', 236, 88, 78, '#101318', 300, 'start', 4) + text('EIGHT', 700, 90, 84, '#c4541a', 900, 'start', 2)
    if k == 9:
        spines = ''.join(rect(24 + i * 25, 112 - hh, 21, hh, c, 2) + rect(24 + i * 25, 112 - hh + 12, 21, 5, '#f2dfb4') for i, (hh, c) in enumerate(((84, '#8c2f28'), (70, '#2f5a4e'), (92, '#c08a34'), (76, '#33466f'), (88, '#6b2f4e'))))
        return rect(0, 0, w, h, '#ead9b0') + rect(0, 112, w, 16, '#7a4a26') + spines + group(spines, transform=f'translate({w} 0) scale(-1 1)') + text('OLD TIMES BOOKS', 512, 86, 70, '#4a2712', 700, space=4)
    if k == 10:
        fork = path('M80,18 V46 C80,56 86,60 90,62 V112 H100 V62 C104,60 110,56 110,46 V18 H104 V44 H99 V18 H91 V44 H86 V18 Z', '#ffffff') + path('M140,18 C126,26 124,52 130,66 H136 V112 H146 V18 Z', '#ffffff')
        return ''.join(rect(i * 64, 0, 32, h, '#d2413a') + rect(i * 64 + 32, 0, 32, h, '#f6efe2') for i in range(16)) + rect(40, 10, 944, 108, '#8f1f1d', 12) + fork + text('THE L', 176, 88, 68, '#ffffff', 900, 'start', 3) + ''.join(circle(x, 64, 21, stroke='#ffd277', stroke_width=10) for x in (398, 448, 498, 548)) + text('NG LUNCH', 582, 88, 68, '#ffffff', 900, 'start', 3)
    if k == 11:
        return rect(0, 0, w, h, '#f7d6df') + ''.join(flower(x, y, r, p, c) for x, y, r, p, c in ((60, 52, 40, '#d23b6b', '#ffd25e'), (134, 86, 32, '#ffffff', '#ffb020'), (26, 106, 26, '#7b4fb0', '#ffd25e'), (962, 46, 38, '#7b4fb0', '#ffd25e'), (896, 90, 30, '#d23b6b', '#ffd25e'), (1000, 104, 28, '#ffffff', '#ffb020'))) + text('LEAP YEAR', 178, 88, 72, '#2f5a3a', 900, 'start', 1) + text('flowers', 588, 88, 74, '#d23b6b', 300, 'start', 1)
    if k == 12:
        bowl = path('M52,60 H168 C168,92 146,112 110,112 C74,112 52,92 52,60 Z', '#e5383b') + line('M70,58 C70,40 84,40 84,58 M92,58 C92,36 108,36 108,58 M116,58 C116,40 130,40 130,58', '#ffe3a3', 7) + line('M120,56 L176,14 M134,58 L186,24', '#d6b27a', 5)
        return rect(0, 0, w, h, '#0f1230') + ''.join(circle((i * 173) % 1000 + 12, (i * 47) % 100 + 12, 1.6 + i % 3, '#c9d3ff', opacity=.8) for i in range(26)) + bowl + path('M944,20 A44,44 0 1 0 984,96 A52,52 0 0 1 944,20 Z', '#ffe9a8') + text('MIDNIGHT', 206, 86, 66, '#ffe9a8', 700, 'start', 1) + text('NOODLES', 552, 86, 66, '#ff5a5f', 900, 'start', 1)
    if k == 13:
        swing = ''.join(line(f'M512,-90 L{512 + 470 * math.sin(a):.1f},{-90 + 200 * math.cos(a) + 60 * abs(math.sin(a)):.1f}', '#b04bd8', 3, opacity=.35 + .1 * i) for i, a in enumerate((-1.0, -.86, -.7, .7, .86, 1.0)))
        return rect(0, 0, w, h, '#1b0a2a') + swing + circle(76, 78, 30, '#ff3fa4') + circle(948, 78, 30, '#37e0e6') + text('PENDULUM', 136, 89, 72, '#ff3fa4', 900, 'start', 3) + text('DANCE', 600, 89, 72, '#37e0e6', 300, 'start', 10)
    if k == 14:
        sun = circle(110, 76, 34, '#ffcf4a') + ''.join(line(f'M{110 + 44 * math.cos(a):.1f},{76 + 44 * math.sin(a):.1f} L{110 + 60 * math.cos(a):.1f},{76 + 60 * math.sin(a):.1f}', '#ffcf4a', 7) for a in [math.pi + i * math.pi / 6 for i in range(7)])
        waves = ''.join(path(f'M0,{y} ' + ' '.join(f'q32,-14 64,0 t64,0' for _ in range(8)) + ' V128 H0 Z', c) for y, c in ((98, '#0f7f95'), (112, '#0a5f74')))
        return rect(0, 0, w, h, '#19a7b8') + sun + waves + text('SUNDIAL TRAVEL', 560, 82, 74, '#ffffff', 900, space=6)
    if k == 15:
        return rect(0, 0, w, h, '#fbfbf7') + rect(0, 0, w, 10, '#111111') + rect(0, 118, w, 10, '#111111') + ''.join(line(f'M22,{y} H{e} M{1002 - e + 22},{y} H1002', '#8d8d88', 5) for y, e in ((36, 120), (54, 140), (72, 112), (90, 132))) + text("TOMORROW'S NEWS", 512, 90, 80, '#111111', 'cond', space=3)
    if k == 16:
        pie = circle(90, 64, 44, '#ffffff') + path('M90,64 V20 A44,44 0 0 1 134,64 Z', '#f4b41a')
        fruit = circle(890, 72, 26, '#e5383b') + circle(940, 66, 30, '#f4b41a') + circle(984, 78, 22, '#8fd05a') + line('M890,46 c2,-12 10,-16 18,-16 M940,36 c0,-10 6,-16 14,-18', '#ffffff', 5)
        return rect(0, 0, w, h, '#157a45') + pie + fruit + text('QUARTER', 160, 90, 74, '#ffffff', 900, 'start', 1) + text('MARKET', 524, 90, 74, '#f4b41a', 900, 'start', 1)
    pad = path('M46,46 C64,34 124,34 142,46 C160,60 168,104 150,106 C136,108 128,88 116,88 H72 C60,88 52,108 38,106 C20,104 28,60 46,46 Z', '#ffd23f') + line('M66,54 V74 M56,64 H76', '#14213d', 7) + circle(118, 58, 6, '#14213d') + circle(132, 70, 6, '#14213d')
    dots = ''.join(rect(884 + (i % 6) * 22, 22 + i // 6 * 22, 16, 16, ('#ff5d8f', '#37e0e6', '#ffd23f')[(i * 5 + i // 6) % 3]) for i in range(24) if (i * 7) % 5)
    return rect(0, 0, w, h, '#14213d') + pad + dots + text('SPARE HOUR', 188, 88, 68, '#ffffff', 900, 'start', 1) + text('GAMES', 618, 88, 68, '#ff5d8f', 900, 'start', 1)


# ---- billboards, 896 x 448 -------------------------------------------------------------------------

def skyline(w, y, seed, color, low, high, lit=None):
    out, x = '', -20
    k = seed
    while x < w:
        k = (k * 1103515245 + 12345) % 2147483648
        bw, bh = 34 + k // 7 % 60, low + k // 911 % max(1, high - low)
        out += rect(x, y - bh, bw + 1, bh + 4, color)
        if lit:
            for i in range(int(bw // 14)):
                for j in range(int(bh // 20)):
                    if (k // (i * 13 + j * 7 + 3)) % 5 == 0:
                        out += rect(x + 5 + i * 14, y - bh + 8 + j * 20, 6, 9, lit)
        x += bw
    return out


def board(k):
    w, h = BOARD
    if k == 0:                                                                                      # the game itself
        d, sky = fade((0, '#0c0f1f'), (.6, '#3a1c2e'), (1, '#c4541a'))
        g, glow = fade((0, '#ffb347', .9), (1, '#ffb347', 0), radial=('50%', '50%', '50%'))
        return (f'<defs>{d}{g}</defs>' + rect(0, 0, w, h, sky) + skyline(w, h - 40, 77, '#1a1424', 60, 190, '#4a3134') + skyline(w, h, 5, '#0a0a12', 40, 110) + circle(170, 214, 230, glow)
                + rect(152, 236, 36, 170, '#6b4a2e', 8) + rect(140, 222, 60, 34, '#c08a34', 8) + flame(170, 228, 190)
                + text('BURN A LITTLE TIME.', 330, 160, 52, '#ffffff', 900, 'start') + text('BRING THE COIN HOME.', 330, 222, 47, '#ffc46b', 300, 'start') + rect(332, 254, 500, 4, '#ffb347') + text('TIME TORCH', 330, 344, 84, '#ffb347', 900, 'start', 2))
    if k == 1:                                                                                      # repairs
        return (rect(0, 0, w, h, '#17324f') + circle(220, 224, 300, '#1f4268') + ''.join(rect(202, 24, 36, 48, '#c9d3dd', 6, transform=f'rotate({i * 30} 220 224)') for i in range(12)) + circle(220, 224, 168, '#c9d3dd') + clock(220, 224, 136, '#fbf8ef', '#17324f', 10, 9, '#ffc46b')
                + ''.join(rect(217, 100, 6, 18, '#17324f', 2, transform=f'rotate({i * 30} 220 224)') for i in range(12)) + line('M250,190 L300,120', '#e5383b', 5)
                + text('We fix what', 440, 160, 66, '#ffffff', 300, 'start') + text('time breaks.', 440, 234, 72, '#ffc46b', 900, 'start') + rect(442, 268, 80, 6, '#e5383b') + text('TICK TOCK REPAIRS', 440, 330, 42, '#ffffff', 900, 'start', 1) + text('Yesterday, if you hurry.', 440, 378, 32, '#c9d3dd', 400, 'start', font_style='italic'))
    if k == 2:                                                                                      # travel
        d, sky = fade((0, '#0f7f95'), (.55, '#5fd0c8'), (.56, '#ffe3a3'), (1, '#ffc46b'))
        waves = ''.join(path(f'M0,{y} ' + ' '.join('q56,-22 112,0 t112,0' for _ in range(5)) + f' V{h} H0 Z', c) for y, c in ((276, '#0f7f95'), (308, '#0a6076'), (344, '#07465a')))
        rays = ''.join(path(f'M640,250 L{640 + 700 * math.cos(a):.0f},{250 + 700 * math.sin(a):.0f} L{640 + 700 * math.cos(a + .1):.0f},{250 + 700 * math.sin(a + .1):.0f} Z', '#ffffff', opacity=.16) for a in [math.pi + i * math.pi / 14 for i in range(14)])
        boat = path('M560,262 H720 L694,298 H588 Z', '#ffffff') + path('M636,252 V120 C690,160 704,210 706,252 Z', '#ff5a3c') + path('M626,252 V150 C592,180 574,220 570,252 Z', '#ffe9c2')
        return f'<defs>{d}</defs>' + rect(0, 0, w, h, sky) + rays + circle(640, 250, 120, '#fff4cf') + boat + waves + text('THE SEA', 60, 130, 92, '#ffffff', 900, 'start', 2) + text('HAS NO CLOCK', 62, 190, 50, '#07465a', 900, 'start', 1) + text('SUNDIAL TRAVEL', 60, 412, 36, '#ffffff', 700, 'start', 6)
    # the newspaper
    column = lambda x, n: ''.join(line(f'M{x},{212 + i * 18} H{x + (150 if i % 5 != 4 else 96)}', '#b9b7ae', 6) for i in range(n))
    return (rect(0, 0, w, h, '#f4b41a') + group(rect(0, 0, 470, 470, '#fbfbf7') + text("TOMORROW'S NEWS", 235, 74, 50, '#111111', 'cond', space=1) + rect(24, 92, 422, 5, '#111111') + text('COIN IS BACK', 24, 156, 58, '#111111', 900, 'start') + text('City will sleep well, says everybody', 25, 188, 21, '#55534c', 400, 'start', font_style='italic')
                                              + rect(24, 206, 232, 170, '#2a2d37') + hourglass(140, 290, 130, '#ffc46b', '#ffb347') + column(276, 14), transform='translate(400 34) rotate(5)')
            + text('READ IT', 44, 150, 84, '#111111', 900, 'start') + text('TODAY.', 44, 236, 84, '#c4161c', 900, 'start') + rect(46, 268, 70, 6, '#111111') + text('Every evening,', 44, 324, 32, '#111111', 500, 'start') + text('one day early.', 44, 364, 32, '#111111', 500, 'start'))


# ---- posters, 512 x 683 ----------------------------------------------------------------------------

def robot(x, y, s, body, eye):
    """The head and shoulders of a guard machine from the front; x, y is the chin."""
    k = s / 100
    return (path(f'M{x - 74 * k},{y + 66 * k} C{x - 72 * k},{y + 24 * k} {x - 46 * k},{y + 14 * k} {x - 20 * k},{y + 10 * k} V{y - 6 * k} H{x + 20 * k} V{y + 10 * k} C{x + 46 * k},{y + 14 * k} {x + 72 * k},{y + 24 * k} {x + 74 * k},{y + 66 * k} Z', body)
            + path(f'M{x - 32 * k},{y - 66 * k} C{x - 30 * k},{y - 92 * k} {x + 30 * k},{y - 92 * k} {x + 32 * k},{y - 66 * k} L{x + 27 * k},{y - 12 * k} L{x + 14 * k},{y} H{x - 14 * k} L{x - 27 * k},{y - 12 * k} Z', body) + rect(x - 27 * k, y - 58 * k, 54 * k, 13 * k, eye, 6 * k))


def maze(x, y, cell, rows, color, width):
    return ''.join(rect(x + i * cell, y + j * cell, width, width, color) for j, row in enumerate(rows) for i, c in enumerate(row) if c == '#')


def ground(*stops):
    d, f = fade(*stops)
    return f'<defs>{d}</defs>' + rect(0, 0, *POSTER, f)


def poster(k):
    w, h = POSTER
    mid = w / 2
    if k == 0:                                                                                      # the police
        return (rect(0, 0, w, h, '#efe4c8') + rect(16, 16, w - 32, h - 32, 'none', 0, stroke='#2a1c12', stroke_width=5) + text('WANTED', mid, 124, 108, '#2a1c12', 900, space=4) + rect(40, 146, w - 80, 5, '#2a1c12') + text('FOR TAKING OTHER PEOPLE\'S TIME', mid, 182, 25, '#2a1c12', 700, space=1)
                + rect(66, 202, w - 132, 268, '#c9b68c') + ''.join(line(f'M66,{y} H446', '#b39e70', 2) for y in range(236, 470, 34)) + '<clipPath id="photo"><rect x="66" y="202" width="380" height="268"/></clipPath>' + group(robot(160, 398, 118, '#4a4e5a', '#ff4a2c') + robot(352, 398, 118, '#4a4e5a', '#ff4a2c') + robot(256, 412, 150, '#23252d', '#ff4a2c'), clip_path='url(#photo)') + rect(66, 202, w - 132, 268, 'none', stroke='#2a1c12', stroke_width=4)
                + text('THE HOURGLASS CREW', mid, 522, 42, '#8c1d18', 900) + text('Do not talk to them. They have no', mid, 562, 24, '#2a1c12', 400) + text('small talk, and very large friends.', mid, 592, 24, '#2a1c12', 400) + rect(40, 612, w - 80, 4, '#2a1c12') + text('CITY POLICE', mid, 652, 30, '#2a1c12', 700, space=8))
    if k == 1:                                                                                      # the game as a film
        g, glow = fade((0, '#ffb347', .95), (.4, '#ff7a1c', .4), (1, '#ff7a1c', 0), radial=('50%', '50%', '50%'))
        return (ground((0, '#0a0d1c'), (.55, '#2a1530'), (1, '#0a0a12')) + f'<defs>{g}</defs>' + skyline(w, 520, 41, '#171528', 120, 330, '#5a4a4e') + circle(mid, 300, 290, glow) + skyline(w, 560, 9, '#0c0c16', 30, 120) + rect(0, 540, w, 150, '#07070d')
                + rect(mid - 17, 306, 34, 150, '#5a3d27', 8) + rect(mid - 30, 290, 60, 32, '#c08a34', 7) + flame(mid, 296, 190) + carrier(mid - 122, 556, 176, '#07070d', False) + carrier(mid + 122, 556, 168, '#07070d', False)
                + text('TIME TORCH', mid, 104, 82, '#ffc46b', 900, space=1) + text('BURN A LITTLE TIME.', mid, 604, 36, '#ffffff', 300, space=4) + text('BRING THE COIN HOME.', mid, 648, 36, '#ffc46b', 700, space=2))
    if k == 2:                                                                                      # coffee
        steam = ''.join(line(f'M{x},262 c-30,-34 30,-60 0,-104', '#ffffff', 11, opacity=.5) for x in (170, 330))
        return (rect(0, 0, w, h, '#d9b48c') + circle(mid, 330, 214, '#c79a6a') + steam + hourglass(mid, 190, 150, '#fbf1dd', '#7a4526', w=88) + cup(mid + 8, 396, 330, '#fbf1dd') + oval(mid - 5, 331, 112, 17, '#5a3420')
                + text('Take five.', mid, 78, 74, '#4a2712', 900) + text('We mean hours.', mid, 590, 50, '#4a2712', 300) + rect(0, 620, w, 63, '#4a2712') + text('slow coffee', mid, 663, 38, '#fbf1dd', 400, space=5))
    if k == 3:                                                                                      # travel
        rays = ''.join(path(f'M256,372 L{256 + 640 * math.cos(a):.0f},{372 + 640 * math.sin(a):.0f} L{256 + 640 * math.cos(a + .11):.0f},{372 + 640 * math.sin(a + .11):.0f} Z', '#ffe9a8', opacity=.45) for a in [math.pi + i * math.pi / 13 for i in range(13)])
        palm = line('M108,560 C120,470 112,400 146,330', '#5a3420', 15) + ''.join(path(f'M146,330 q{a},{b} {c},{d} q{e},{f} {-c},{-d} Z', '#1d6b52') for a, b, c, d, e, f in ((60, -50, 126, -6, -70, -8), (50, 0, 104, 62, -34, -50), (-20, -70, 26, -112, -8, 50), (-60, -40, -116, 0, 60, -6), (-50, 10, -86, 74, 24, -44)))
        return ground((0, '#f2703a'), (.55, '#ffc46b')) + rays + circle(mid, 372, 92, '#fff1c4') + rect(0, 372, w, 130, '#1295a8') + ''.join(line(f'M{x},{y} h{l}', '#8fe0dc', 5) for x, y, l in ((190, 394, 130), (214, 414, 84), (170, 436, 60), (290, 440, 70), (226, 462, 60))) + path('M0,496 C140,470 330,480 512,520 V683 H0 Z', '#ffdf9e') + palm + text('SAND,', 36, 96, 84, '#ffffff', 900, 'start') + text('BUT NOT IN A GLASS', 38, 140, 38, '#5a1f10', 900, 'start') + text('SUNDIAL TRAVEL', mid, 648, 42, '#0a5f74', 900, space=4)
    if k == 4:                                                                                      # noodles
        stars = ''.join(circle((i * 137) % 500 + 6, (i * 71) % 330 + 8, 1.4 + i % 3 * .8, '#c9d3ff', opacity=.85) for i in range(48))
        noodles = ''.join(line(f'M{x},{402 - (i % 2) * 6} C{x - 8},{352 - i % 3 * 8} {x + 34},{352 - i % 3 * 8} {x + 26},{402}', '#ffe3a3', 11) for i, x in enumerate(range(118, 372, 28)))
        return ground((0, '#0b0e2a'), (1, '#2a1a5a')) + stars + circle(mid, 236, 150, '#ffe9a8') + circle(206, 200, 22, '#f2d58a') + circle(300, 262, 30, '#f2d58a') + circle(222, 292, 14, '#f2d58a') + noodles + line('M286,380 L470,150 M318,386 L492,184', '#d6a05a', 11) + path('M82,400 H430 C430,500 368,560 256,560 C144,560 82,500 82,400 Z', '#e5383b') + line('M96,430 H416', '#ffd0a0', 7) + rect(196, 556, 120, 22, '#b3202a', 5) + text('MIDNIGHT NOODLES', mid, 70, 50, '#ffffff', 900) + text('Open until tomorrow.', mid, 646, 42, '#ffe9a8', 300)
    if k == 5:                                                                                      # dance
        arms = ''.join(line(f'M256,-30 L{256 + 460 * math.sin(a):.1f},{-30 + 460 * math.cos(a):.1f}', '#ffffff', 3, opacity=o) + circle(round(256 + 460 * math.sin(a), 1), round(-30 + 460 * math.cos(a), 1), 40, c, opacity=o) for a, c, o in ((-.52, '#37e0e6', .35), (-.35, '#37e0e6', .6), (-.17, '#37e0e6', 1), (.52, '#ff3fa4', .35), (.35, '#ff3fa4', .6), (.17, '#ff3fa4', 1)))
        return ground((0, '#160722'), (1, '#4b1470')) + arms + circle(256, 432, 46, '#ffe08a') + text('PENDULUM', mid, 552, 88, '#ff3fa4', 900) + text('DANCE', mid, 604, 50, '#37e0e6', 300, space=34) + text('Every Friday, there and back', mid, 652, 28, '#ffffff', 400)
    if k == 6:                                                                                      # the match of the machines
        rings = ''.join(oval(mid, 420, 80 + i * 62, 26 + i * 20, 'none', stroke='#ff9d2e', stroke_width=7 - i, opacity=1 - i * .2) for i in range(5))
        g, glow = fade((0, '#ff9d2e', 0), (1, '#ff9d2e', .55))
        far = ''.join(robot(x, y, s, '#101a2c', '#ff4a2c') for x, y, s in ((52, 520, 62), (142, 548, 72), (244, 560, 78), (352, 552, 74), (458, 526, 64)))
        return ground((0, '#071224'), (.6, '#12365a'), (1, '#050b16')) + f'<defs>{g}</defs>' + skyline(w, 360, 19, '#0c2038', 60, 190, '#2f6a94') + rect(mid - 78, 120, 156, 300, glow) + rings + carrier(mid, 424, 118, '#ffffff', False) + far + rect(0, 566, w, 117, '#050b16') + text('500 GO IN.', mid, 84, 76, '#ffffff', 900) + text('ONE WALKS OUT.', mid, 626, 52, '#ff9d2e', 900) + text('The great match of the machines, city centre', mid, 660, 21, '#9fc3dd', 400)
    if k == 7:                                                                                      # the film about the zombies
        crowd = ''.join(asleep(x, y, s, c, seed) for x, y, s, c, seed in ((36, 520, 104, '#1d5a45', 3), (108, 524, 112, '#1d5a45', 4), (190, 520, 106, '#1d5a45', 5), (322, 522, 108, '#1d5a45', 6), (398, 524, 114, '#1d5a45', 7), (474, 520, 106, '#1d5a45', 8), (84, 578, 210, '#07140f', 11), (256, 590, 226, '#07140f', 13), (424, 580, 212, '#07140f', 12)))
        return ground((0, '#0b2a22'), (.6, '#3f8a5a'), (1, '#c7d98a')) + skyline(w, 480, 63, '#154534', 90, 240) + clock(mid, 236, 116, '#eef3c8', '#0b2a22', 12, 0) + ''.join(rect(mid - 3, 134, 6, 14, '#0b2a22', transform=f'rotate({i * 30} {mid} 236)') for i in range(12)) + rect(0, 536, w, 150, '#07140f') + crowd + text('THE NIGHT', mid, 66, 58, '#eef3c8', 900, space=3) + text('THE CLOCK STOPPED', mid, 618, 48, '#eef3c8', 900) + text('In the cinema. Nobody knows when.', mid, 656, 25, '#9cc07a', 400)
    if k == 8:                                                                                      # flowers
        stems = ''.join(line(f'M{x},{y} C{x + (256 - x) * .1:.0f},{y + 120} {256 + (x - 256) * .3:.0f},400 {256 + (x - 256) * .16:.0f},470', '#3c7a4c', 8) for x, y in ((130, 190), (256, 150), (384, 190), (190, 290), (322, 286)))
        return rect(0, 0, w, h, '#fdeef2') + stems + flower(130, 190, 82, '#d23b6b', '#ffd25e', 8) + flower(256, 150, 90, '#f2a03d', '#7a3b16', 9) + flower(384, 190, 82, '#7b4fb0', '#ffd25e', 8) + flower(190, 296, 68, '#ffffff', '#ffb020', 7) + flower(322, 292, 72, '#e86a9a', '#fff1c4', 8) + path('M176,392 H336 L314,536 H198 Z', '#2f7a86') + rect(166, 380, 180, 28, '#3f97a5', 6) + text('Fresh every', mid, 596, 46, '#2f5a3a', 300) + text('four years.', mid, 640, 50, '#d23b6b', 900) + text('LEAP YEAR FLOWERS', mid, 670, 21, '#2f5a3a', 700, space=4)
    if k == 9:                                                                                      # the maze
        rows = ('###########', '#.....#...#', '#.###.#.#.#', '#.#.....#.#', '#.#.###.###', '#...#c#...#', '###.#.#.#.#', '#.....#.#.#', '#.#####.#.#', '#.......#.#', '#####.#####')
        c = 34
        return rect(0, 0, w, h, '#123a3a') + maze(69, 150, c, rows, '#f0e6c8', c + .5) + circle(69 + 5.5 * c, 150 + 5.55 * c, 15, '#ffb347') + text('B', 69 + 5.5 * c, 150 + 5.55 * c + 8, 22, '#123a3a', 900) + text('LEFT, LEFT, RIGHT', mid, 72, 50, '#f0e6c8', 900) + text('and then you are lost.', mid, 116, 36, '#ffb347', 300) + text('THE VAULT MAZE', mid, 594, 52, '#f0e6c8', 900, space=1) + text('Do not go in. It changes when you do.', mid, 642, 27, '#9cc9bd', 400)
    if k == 10:                                                                                     # the bus
        bus = rect(56, 232, 400, 226, '#ffc21a', 28) + rect(56, 392, 400, 26, '#d8940a') + ''.join(rect(82 + i * 92, 262, 78, 86, '#17324f', 9) + path(f'M{88 + i * 92},{340} L{128 + i * 92},{268} h18 L{106 + i * 92},{340} Z', '#4f7ea8', opacity=.7) for i in range(4)) + ''.join(circle(x, 458, 42, '#1a1c22') + circle(x, 458, 18, '#c9d3dd') for x in (146, 366)) + rect(436, 366, 24, 22, '#fff4cf', 5)
        return rect(0, 0, w, h, '#1f6fb5') + rect(0, 498, w, 185, '#17324f') + ''.join(rect(i * 130 + 14, 520, 74, 9, '#ffffff') for i in range(4)) + ''.join(line(f'M{x},{y} h{-l}', '#8fc4ee', 7) for x, y, l in ((40, 292, 60), (34, 336, 90), (42, 380, 50))) + bus + text('The bus is late.', mid, 88, 60, '#ffffff', 300) + text('YOU ARE NOT.', mid, 160, 72, '#ffc21a', 900) + text('CITY LINE 24', mid, 606, 56, '#ffffff', 900, space=2) + text('every ten minutes, more or less', mid, 648, 27, '#8fc4ee', 400)
    # the road
    car = path('M118,420 C122,392 142,386 166,384 L206,336 C214,326 224,322 238,322 H330 C346,322 356,328 364,340 L390,384 C420,388 432,398 434,424 V446 C434,454 428,458 420,458 H132 C122,458 116,452 116,444 Z', '#e5383b') + path('M218,344 C222,338 228,336 236,336 H270 V382 H188 Z', '#bfe3f2') + path('M284,336 H328 C338,336 344,340 348,346 L368,382 H284 Z', '#bfe3f2') + ''.join(circle(x, 456, 34, '#1a1c22') + circle(x, 456, 15, '#c9d3dd') for x in (184, 366)) + rect(414, 404, 20, 14, '#fff4cf', 5)
    return rect(0, 0, w, h, '#f2f0e6') + circle(mid, 372, 196, '#ffd23f') + path('M0,456 H512 V552 H0 Z', '#3a3d48') + ''.join(rect(i * 120 + 24, 508, 70, 9, '#f2f0e6') for i in range(5)) + car + hourglass(mid, 246, 88, '#17324f', '#e5383b') + text('SLOW DOWN.', mid, 104, 78, '#17324f', 900) + text('It feels good.', mid, 154, 44, '#e5383b', 300) + text('Children, trees and lamp posts', mid, 604, 31, '#17324f', 500) + text('say thank you.', mid, 642, 31, '#17324f', 500)


POSTERS, BOARDS = 12, 4


def signs():
    """2048 x 2048: the signs of the shops in two columns of eight rows and one more row, below the billboards two by two. (picture, width, height)"""
    out = ''.join(group(picture(shop(k), *SIGN), transform=f'translate({k % 2 * 1024} {k // 2 * 128})') for k in range(len(SHOPS)))
    out += ''.join(group(picture(board(k), *BOARD), transform=f'translate({k % 2 * 1024} {1152 + k // 2 * 448})') for k in range(BOARDS))
    return picture(out, 2048, 2048), 2048, 2048


def posters():
    """2048 x 2048: four by three posters of 512 x 683, the last row two pixels lower than the picture. (picture, width, height)"""
    return picture(''.join(group(picture(poster(k), *POSTER), transform=f'translate({k % 4 * 512} {k // 4 * 683})') for k in range(POSTERS)), 2048, 2048), 2048, 2048
