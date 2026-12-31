"""Writes site/play/base.mjs: what stands in, on and at the houses on the Moon and on Mars, for both editions.

    python Scripts/art/base_shapes.py

Every shape takes the place of one of the shapes of the other maps and has its size and its middle, so that the rules of the rooms (TTHouseLogic.h, TTTrimLogic.h) hold for both.
Centimetres; the front looks to +x, long things lie along y. "tint" is painted in the colour of the house, "lamp" gives light."""
import json, math, os

HERE = os.path.dirname(os.path.abspath(__file__))
WHITE, PALE, GREY, DARK, BLACK = [.72, .73, .74], [.52, .54, .56], [.30, .32, .34], [.075, .08, .09], [.02, .022, .026]
STEEL, GOLD, ORANGE, YELLOW, OWN = [.55, .56, .58], [.80, .50, .14], [.78, .24, .03], [.80, .55, .04], [1, 1, 1]
COOL, WARM, GROW, SCREEN, GO, STOP = [.80, .92, 1], [1, .80, .52], [.92, .42, .95], [.10, .55, .78], [.15, .85, .35], [1, .10, .04]
CELLS, LEAVES, SOIL, SEAT = [.010, .020, .070], [.06, .20, .035], [.05, .035, .025], [.42, .42, .42]
FRONT, BACK = [0, -90, 0], [0, 90, 0]      # a cylinder whose foot lies on the wall and that points to the front, or to the back
RIGHT, LEFT = [-90, 0, 0], [90, 0, 0]      # ... that goes to +y, to -y


def neat(v):
    if isinstance(v, (list, tuple)): return [neat(x) for x in v]
    if isinstance(v, str): return v
    v = round(v, 3) if abs(v) < 1 else round(v, 1)
    return int(v) if v == int(v) else v


class Shape:
    def __init__(self): self.parts = []

    def box(self, size, at, color=WHITE, of='matte', edge=0, rot=None):
        self.parts.append(['box', size, at, color, of, edge] + ([rot] if rot else [])); return self

    def cyl(self, r, high, at, color=STEEL, of='metal', top=None, rot=None, steps=12):
        self.parts.append(['cyl', r, high, at, color, of, r if top is None else top, rot or [0, 0, 0], steps]); return self

    def ball(self, r, at, color=WHITE, of='matte', steps=14):
        self.parts.append(['ball', r if isinstance(r, (list, tuple)) else [r, r, r], at, color, of, steps]); return self

    def ring(self, wide, thick, at, color=STEEL, of='metal', rot=None, steps=24):
        self.parts.append(['ring', wide, thick, at, color, of, rot or [0, 0, 0], steps]); return self

    def rod(self, a, b, r, color=STEEL, of='metal', steps=8):
        """A round bar from a to b."""
        d = [q - p for p, q in zip(a, b)]; l = math.sqrt(sum(v * v for v in d))
        return self.cyl(r, l, a, color, of, None, [0, -math.degrees(math.acos(max(-1, min(1, d[2] / l)))), math.degrees(math.atan2(d[1], d[0]))], steps)

    def stripes(self, wide, high, at, n=6):
        """Black and yellow on a board that looks to the front."""
        for k in range(n): self.box([.8, wide / n, high], [at[0], at[1] - wide / 2 + (k + .5) * wide / n, at[2]], YELLOW if k % 2 else BLACK)
        return self


ALL = {}


def shape(name):
    ALL[name] = Shape()
    return ALL[name]


# ---- in the rooms (THINGS in houses.mjs) ---------------------------------------------------------

m = shape('shelf')                                                          # a rack with boxes and bottles behind nets
m.box([3, 193, 203], [-21, 0, 102], PALE)
for y in (-98, 0, 98): m.box([44, 4, 205], [0, y, 102], GREY, 'metal')
for k, z in enumerate((5, 53, 101, 149, 202)):
    m.box([44, 196, 4], [0, 0, z], GREY, 'metal').box([1, 192, 1.4], [22.4, 0, z], COOL, 'lamp')
    if k == 4: break
    for i, y in enumerate((-74, -26, 24, 73)):
        what = (k * 3 + i * 2 + (k >> 1)) % 5
        if what == 0:
            for d in (-15, 0, 15): m.cyl(6.6, 30, [2, y + d, z + 2], (WHITE, OWN, STEEL)[(k + i) % 3], ('matte', 'tint', 'metal')[(k + i) % 3], steps=10).cyl(2.6, 5, [2, y + d, z + 32], DARK, 'metal', steps=6)
        else:
            high = (0, 34, 26, 36, 30)[what]
            m.box([36, 41, high], [1, y, z + 2 + high / 2], (WHITE, WHITE, PALE, ORANGE, WHITE)[what], 'matte', 2).box([1, 24, 8], [19.6, y, z + 2 + high * .62], SEAT, 'tint').box([2, 16, 3], [20, y, z + 2 + high * .3], DARK, 'metal')

m = shape('island')                                                         # plants in three trays below lamps
m.box([90, 200, 12], [0, 0, 6], GREY, 'metal', 2)
for x in (-41, 41):
    for y in (-97, 97): m.box([5, 5, 131], [x, y, 76], STEEL, 'metal')
for k, z in enumerate((18, 60, 102)):
    m.box([84, 194, 9], [0, 0, z], WHITE, 'matte', 2).box([74, 184, 1], [0, 0, z + 4.6], SOIL)
    for i in range(8):
        for x in (-20, 20): m.ball([15, 11, 8 + (i * 5 + k * 3) % 7], [x + (i % 2) * 5 - 2, -81 + i * 23, z + 11], [v * (.8 + (i * 7 + k) % 5 * .13) for v in LEAVES], 'matte', 7)
    m.box([66, 186, 2], [0, 0, z + 34], DARK, 'metal').box([44, 180, 1], [0, 0, z + 32.6], GROW, 'lamp')
m.box([90, 200, 6], [0, 0, 142], WHITE, 'matte', 2).box([1, 120, 5], [45.4, 0, 142], SEAT, 'tint')

m = shape('counter')                                                        # a console: who works there stands behind it and looks to the front
m.box([52, 212, 84], [0, 0, 46], WHITE, 'matte', 5).box([48, 206, 6], [0, 0, 3], DARK).box([64, 220, 6], [0, 0, 90], PALE, 'matte', 2)
m.box([1, 196, 16], [26.4, 0, 62], SEAT, 'tint').box([1, 196, 2], [26.6, 0, 50], COOL, 'lamp')
for y in (-70, 0, 70): m.box([1, 58, 26], [26.4, y, 28], PALE, 'matte')
for i, y in enumerate((-72, 0, 72)):
    m.box([5, 62, 36], [14, y, 114], DARK, 'matte', 1.5, [0, -14, 0]).box([1, 56, 30], [11.2, y, 113.5], (SCREEN, [.10, .60, .40], SCREEN)[i], 'lamp', 0, [0, -14, 0]).box([10, 14, 10], [16, y, 96], DARK, 'metal')
    m.box([22, 50, 3], [-14, y, 94], GREY, 'matte', 1)
    for k in range(5): m.box([4, 5, 1.6], [-19 + k % 2 * 9, y - 18 + k * 9, 96], (GO, YELLOW, STOP, COOL, SEAT)[(k + i) % 5], 'lamp' if (k + i) % 5 < 4 else 'tint')

m = shape('table')                                                          # one foot, a round top with light below its edge, two stools
m.cyl(30, 3, [0, 0, 0], GREY, 'metal', 26, steps=18).cyl(6, 68, [0, 0, 3], WHITE, 'matte', 9, steps=12).cyl(41, 4, [0, 0, 72], WHITE, 'matte', steps=24).ring(38, 1.2, [0, 0, 71], COOL, 'lamp', steps=24)
m.box([17, 24, 1.4], [8, -10, 76.7], DARK, 'matte').box([15, 21, .6], [8, -10, 77.6], SCREEN, 'lamp').cyl(4, 9, [-14, 15, 76], OWN, 'tint', steps=10)
for s in (-1, 1): m.cyl(19, 3, [0, s * 73, 0], GREY, 'metal', 16, steps=14).cyl(4, 34, [0, s * 73, 3], STEEL, steps=8).cyl(15, 8, [0, s * 73, 37], WHITE, 'matte', 20, steps=16).cyl(18, 3, [0, s * 73, 45], SEAT, 'tint', steps=16)

m = shape('sofa')                                                           # a moulded bench
m.box([80, 188, 26], [2, 0, 19], WHITE, 'matte', 7).box([18, 188, 58], [-31, 0, 50], WHITE, 'matte', 6, [0, 8, 0]).box([1, 170, 2.4], [42.4, 0, 12], COOL, 'lamp').box([66, 176, 6], [2, 0, 3], DARK)
for y in (-58, 0, 58): m.box([58, 54, 10], [10, y, 36], SEAT, 'tint', 4).box([9, 52, 34], [-20, y, 58], SEAT, 'tint', 4, [0, 8, 0])
for s in (-1, 1): m.box([72, 9, 26], [2, s * 89, 42], WHITE, 'matte', 4)

m = shape('crates')                                                         # cases for freight with corners of metal
for i, (x, y, z, s) in enumerate(((0, -38, 0, 72), (2, 39, 0, 70), (-4, -30, 72, 66), (8, 42, 70, 48))):
    m.box([s - 4, s - 4, s - 3], [x, y, z + s / 2], (WHITE, ORANGE, PALE, WHITE)[i], 'matte', 3).box([s - 2, s - 2, s * .16], [x, y, z + s * .60], (SEAT, WHITE, SEAT, YELLOW)[i], ('tint', 'matte', 'tint', 'matte')[i])
    for a in (-1, 1):
        for b in (-1, 1):
            for c in (0, 1): m.box([11, 11, 11], [x + a * (s / 2 - 5), y + b * (s / 2 - 5), z + 5.5 + c * (s - 11)], GREY, 'metal', 2)
    m.box([2, s * .4, 5], [x + s / 2 - .6, y, z + s * .34], DARK, 'metal').box([1, 9, 3], [x + s / 2 - .8, y + s * .28, z + s * .78], (GO, STOP, GO, GO)[i], 'lamp')

m = shape('plant')                                                          # a tree in a cage of light
m.cyl(29, 26, [0, 0, 0], WHITE, 'matte', 27, steps=18).ring(27, 1.5, [0, 0, 27], COOL, 'lamp').cyl(24, 1.5, [0, 0, 25], SOIL, 'matte', steps=16).cyl(2.4, 58, [0, 0, 26], [.13, .09, .05], 'matte', steps=6)
for i in range(6): m.ball([14, 14, 13], [math.cos(i * 2.4) * (i and 9), math.sin(i * 2.4) * (i and 9), 76 + i * 8], [v * (.8 + i * .1) for v in LEAVES], 'matte', 8)
for i in range(6): m.cyl(1.3, 112, [math.cos(i * math.pi / 3) * 26, math.sin(i * math.pi / 3) * 26, 26], STEEL, steps=6)
m.cyl(29, 10, [0, 0, 138], WHITE, 'matte', 24, steps=18).cyl(21, 1, [0, 0, 137], GROW, 'lamp', steps=16).ring(26.4, 1.1, [0, 0, 84], STEEL)

m = shape('bed')                                                            # a sleeping capsule, open on both sides
m.box([92, 202, 36], [0, 0, 24], WHITE, 'matte', 9).box([84, 190, 6], [0, 0, 3], DARK).box([80, 184, 14], [0, 2, 48], [.62, .66, .70], 'matte', 5).box([82, 116, 5], [0, 34, 56], SEAT, 'tint', 2).box([56, 34, 9], [0, -70, 58], [.80, .80, .80], 'matte', 4)
m.box([90, 10, 60], [0, -97, 70], WHITE, 'matte', 4).box([90, 46, 7], [0, -78, 101], WHITE, 'matte', 3, [-8, 0, 0]).box([50, 26, 1.4], [0, -76, 96.6], WARM, 'lamp', 0, [-8, 0, 0]).box([30, 1, 18], [16, -91.4, 82], SCREEN, 'lamp')
for s in (-1, 1): m.box([6, 46, 46], [s * 43, -78, 78], WHITE, 'matte', 2).box([1, 150, 2.4], [s * 46.2, 10, 30], COOL, 'lamp')

m = shape('locker')                                                         # three suits in their niches
m.box([5, 199, 192], [-22, 0, 98], PALE).box([48, 200, 8], [0, 0, 4], GREY, 'metal').box([48, 200, 9], [0, 0, 191], WHITE, 'matte', 2).box([1, 188, 2], [24.4, 0, 184], COOL, 'lamp')
for k, y in enumerate((-98, -33, 33, 98)): m.box([46, 5, 184], [0, y, 98], WHITE, 'matte', 1.5)
for k, y in enumerate((-65, 0, 65)):
    m.box([1, 46, 5], [24, y, 6], SEAT, 'tint').box([24, 34, 54], [-3, y, 112], WHITE, 'matte', 8).box([4, 22, 15], [10, y, 116], GREY, 'metal', 1).box([1, 6, 2.4], [12.4, y - 5, 118], GO, 'lamp').box([25, 35, 4], [-3, y, 92], ORANGE)
    for s in (-1, 1):
        m.cyl(7, 44, [-2, y + s * 22, 88], WHITE, 'matte', 8, steps=10).ball(6.4, [-2, y + s * 22, 85], GREY, 'matte', 8).cyl(9, 68, [-2, y + s * 9, 18], WHITE, 'matte', 9.4, steps=10).box([30, 14, 12], [2, y + s * 9, 14], GREY, 'matte', 3)
    m.ball([15.5, 15, 16], [-1, y, 157], WHITE, 'matte', 14).ball([13, 12, 11.4], [5.5, y, 157], GOLD, 'metal', 14).ring(13, 1.8, [-2, y, 142], ORANGE, 'matte', steps=16)

m = shape('stairs')                                                         # as the stairs of every house: 20 steps up towards -x, rails on both sides and round the opening above
for i in range(20):
    m.box([28, 148, 17 * i + 13], [266 - 28 * i, 0, (17 * i + 13) / 2], PALE).box([31, 148, 4], [267 - 28 * i, 0, 17 * i + 15], GREY, 'metal').box([1.4, 140, 1.4], [283 - 28 * i, 0, 17 * i + 14.4], COOL, 'lamp')
for s in (-1, 1):
    m.box([655, 5, 34], [0, s * 77, 166], WHITE, 'matte', 0, [0, -31.26, 0]).rod([276, s * 76, 100.5], [-276, s * 76, 435.5], 3.6, ORANGE, 'matte', 8).rod([276, s * 76, 60], [-276, s * 76, 395], 1.4, STEEL, 'metal', 6)
    for i in range(20): m.box([2.4, 2.4, 86], [266 - 28 * i, s * 76, 17 * i + 60], STEEL, 'metal')
    for x, z, h in ((277, 0, 104), (-277, 322, 118), (277, 340, 97)): m.cyl(4.6, h, [x, s * 76, z], WHITE, 'matte', steps=10).cyl(5.4, 3, [x, s * 76, z + h - 2], COOL, 'lamp', steps=10)
    m.cyl(3.6, 554, [-277, s * 76, 436], ORANGE, 'matte', rot=FRONT, steps=8).box([554, 6, 5], [0, s * 76, 342], WHITE)
    for z in (366, 390, 413): m.cyl(1.2, 554, [-277, s * 76, z], STEEL, rot=FRONT, steps=6)
    for i in range(1, 9): m.box([3, 3, 94], [-277 + 61.6 * i, s * 76, 388], STEEL, 'metal')
for s in (-1, 1):                                                           # below the steps: stores with doors, a grid for the air, a line of light under the edge
    m.box([548, 3, 13], [2, s * 75, 6.5], DARK, 'metal').box([600, 1, 2], [4, s * 80, 142], COOL, 'lamp', 0, [0, -31.26, 0])
    for x, h in ((-225, 200), (-125, 150), (-25, 100)):
        m.box([92, 1.2, h + 4], [x, s * 74.8, 18 + h / 2], DARK).box([87, 2, h], [x, s * 75.4, 18 + h / 2], WHITE, 'matte', .6).box([16, 2.4, 4], [x + 30, s * 76.6, 16 + h * .55], ORANGE).box([30, .8, 9], [x - 18, s * 76.8, h + 2], GREY, 'metal')
        m.box([3, 1.4, 3], [x + 38, s * 76.4, h + 8], GO, 'lamp')
    m.box([84, 1.2, 44], [74, s * 74.8, 40], DARK)
    for k in range(5): m.box([78, 2, 3], [74, s * 75.6, 24 + k * 8], STEEL, 'metal')
m.cyl(3.6, 152, [277, -76, 436], ORANGE, 'matte', rot=RIGHT, steps=8).box([6, 152, 5], [277, 0, 342], WHITE)
for z in (366, 390, 413): m.cyl(1.2, 152, [277, -76, z], STEEL, rot=RIGHT, steps=6)

# ---- on the roofs --------------------------------------------------------------------------------

m = shape('unit')                                                           # what cleans the air: two fans, a tank, a control box
m.box([196, 116, 74], [0, 0, 45], WHITE, 'matte', 6).box([188, 108, 8], [0, 0, 4], DARK, 'metal').box([198, 40, 7], [0, 0, 64], SEAT, 'tint')
for x in (-54, 30): m.cyl(38, 12, [x, 0, 82], GREY, 'metal', 36, steps=20).cyl(33, 1.4, [x, 0, 93], BLACK, 'matte', steps=18).ring(35, 2, [x, 0, 95], STEEL)
for x in (-54, 30):
    for a in (0, 45, 90, 135): m.box([64, 6, 1.4], [x, 0, 95], STEEL, 'metal', 0, [0, 0, a])
m.cyl(13, 92, [80, -46, 96], WHITE, 'matte', rot=RIGHT, steps=12)
for y in (-46, 46): m.ball([13, 9, 13], [80, y, 96], GOLD, 'metal', 10)
m.box([2, 30, 30], [98.6, -26, 42], GREY, 'metal').box([1, 8, 5], [99.8, -32, 48], GO, 'lamp').box([1, 8, 5], [99.8, -20, 48], STOP, 'lamp')

m = shape('tank')                                                           # a ball full of oxygen on legs
m.ball(122, [0, 0, 250], WHITE, 'matte', 26).ring(122.6, 4, [0, 0, 250], GREY, 'metal', steps=36).cyl(123.4, 26, [0, 0, 268], OWN, 'tint', 119.6, steps=32).cyl(34, 16, [0, 0, 366], GREY, 'metal', 28, steps=16).cyl(4, 70, [0, 0, 380], STEEL).ball(7, [0, 0, 455], STOP, 'lamp', 8)
for i in range(6):
    a = (i + .5) * math.pi / 3; x, y = math.cos(a) * 112, math.sin(a) * 112
    m.cyl(7, 250, [x, y, 0], STEEL, steps=8).cyl(16, 5, [x, y, 0], DARK, 'metal', steps=10)
    b = a + math.pi / 3; m.rod([x, y, 30], [math.cos(b) * 112, math.sin(b) * 112, 130], 2.6, STEEL, steps=6)
for y in (-19, 19): m.cyl(2.4, 250, [128, y, 0], STEEL, steps=6)
for k in range(11): m.cyl(1.6, 38, [128, -19, 14 + k * 23], STEEL, rot=RIGHT, steps=6)
m.cyl(9, 130, [0, 0, 0], GOLD, 'metal', steps=10)

m = shape('solar')                                                          # two wings on one post that turns with the sun
m.cyl(11, 40, [0, 0, 0], WHITE, 'matte', 8, steps=12).cyl(24, 5, [0, 0, 0], GREY, 'metal', steps=14).cyl(4, 196, [0, -98, 50], STEEL, rot=RIGHT, steps=8).box([26, 26, 20], [0, 0, 47], WHITE, 'matte', 4)
for y in (-57, 57):
    m.box([148, 92, 3], [0, y, 54], CELLS, 'glass', 0, [0, 24, 0]).box([152, 96, 2.4], [.8, y, 52], GOLD, 'metal', 0, [0, 24, 0])
    for k in range(-2, 3): m.box([147, 1, .8], [-.7, y + k * 18, 55.8], STEEL, 'metal', 0, [0, 24, 0])
    for k in range(-3, 4): m.box([1, 91, .8], [-.7 + k * 21 * .9135, y, 55.8 + k * 21 * .4067], STEEL, 'metal', 0, [0, 24, 0])

m = shape('seat')                                                           # a bench of white bars
for k in range(4): m.box([10, 176, 3.4], [-19 + k * 13, 0, 44], WHITE, 'matte', 1)
for k in range(3): m.box([3, 176, 10], [-29 - k * 2.4, 0, 56 + k * 13], WHITE, 'matte', 1, [0, 10, 0])
for y in (-70, 70): m.box([54, 6, 6], [-2, y, 39], GREY, 'metal').box([6, 6, 38], [18, y, 19], GREY, 'metal').box([6, 6, 84], [-29, y, 43], GREY, 'metal', 0, [0, 6, 0])
m.box([1, 150, 1.6], [25.4, 0, 43], COOL, 'lamp')

m = shape('garden')                                                         # a greenhouse: ribs over a bed, with a lamp in its ridge
m.box([90, 210, 28], [0, 0, 14], WHITE, 'matte', 4).box([78, 198, 2], [0, 0, 28.4], SOIL).box([92, 150, 5], [0, 0, 19], SEAT, 'tint')
for i in range(9):
    for x in (-19, 19): m.ball([15, 11, 12 + (i * 5 + (x > 0) * 3) % 9], [x, -88 + i * 22, 37], [v * (.75 + (i * 3 + (x > 0)) % 4 * .18) for v in LEAVES], 'matte', 8)
for y in (-101, -50, 0, 50, 101): m.ring(43, 1.8, [0, y, 42], STEEL, rot=[90, 0, 0], steps=24)
for a in (25, 90, 155): m.cyl(1.5, 204, [math.cos(math.radians(a)) * 43, -102, 42 + math.sin(math.radians(a)) * 43], STEEL, rot=RIGHT, steps=6)
m.box([10, 190, 2], [0, 0, 82], GROW, 'lamp')

m = shape('duct')                                                           # three pipes with flanges and a wheel to close them
for i, (x, z, r, c) in enumerate(((-20, 24, 12, WHITE), (6, 24, 9, GOLD), (-8, 50, 11, WHITE))):
    m.cyl(r, 226, [x, -113, z], c, 'metal' if c is GOLD else 'matte', rot=RIGHT, steps=12)
    for y in (-92, -20, 52, 104): m.cyl(r + 3.4, 5, [x, y, z], GREY, 'metal', rot=RIGHT, steps=12)
for y in (-84, 0, 84): m.box([64, 7, 12], [-6, y, 6], DARK, 'metal').box([5, 6, 60], [-34, y, 30], DARK, 'metal')
m.cyl(2.4, 16, [6, 20, 32], STEEL, steps=8).ring(10, 1.6, [6, 20, 48], STOP, 'matte', steps=16).box([18, 2.4, 1.6], [6, 20, 48], STOP).box([2.4, 18, 1.6], [6, 20, 48], STOP)

m = shape('skylight')                                                       # two domes; they must not reach through the ceiling below, 24 cm under the roof
m.box([150, 240, 10], [0, 0, 5], WHITE, 'matte', 3)
for y in (-58, 58):
    m.cyl(54, 12, [0, y, 10], GREY, 'metal', 48, steps=24).ball([40, 40, 40], [0, y, 19], [.10, .17, .22], 'glass', 20).ring(47, 1.6, [0, y, 22.6], COOL, 'lamp', steps=28)
    for a in (0, 60, 120): m.ring(39.6, 1.7, [0, y, 19], WHITE, 'matte', [90, 0, a], 28)
    m.ring(28, 1.7, [0, y, 47], WHITE, 'matte', steps=20)

m = shape('mast')                                                           # an aerial with a dish that looks to the Earth
m.cyl(48, 12, [0, 0, 0], WHITE, 'matte', 42, steps=16)
for i in range(3):
    a = i * 2 * math.pi / 3; x, y = math.cos(a), math.sin(a)
    m.rod([x * 30, y * 30, 10], [x * 7, y * 7, 404], 2.6, STEEL, steps=6)
    for k in range(5):
        b = a + 2 * math.pi / 3; r0, r1 = 30 - 23 * k / 5, 30 - 23 * (k + 1) / 5
        m.rod([x * r0, y * r0, 10 + k * 79], [math.cos(b) * r1, math.sin(b) * r1, 10 + (k + 1) * 79], 1.5, STEEL, steps=6)
for z, r in ((90, 26), (248, 16)): m.ring(r, 1.6, [0, 0, z], STEEL, steps=18)
m.ball([10, 44, 44], [26, 0, 300], WHITE, 'matte', 18).ring(43, 2, [28, 0, 300], GREY, 'metal', [0, 90, 0], 26).rod([30, 0, 300], [58, 0, 300], 1.6, STEEL, steps=6).ball(4, [60, 0, 300], GOLD, 'metal', 8)
m.ball([6, 20, 20], [16, 16, 190], WHITE, 'matte', 12).box([26, 5, 5], [6, 0, 300], GREY, 'metal').ball(6, [0, 0, 412], STOP, 'lamp', 10)

m = shape('rooftable')                                                      # a telescope and two seats
m.cyl(26, 4, [0, 0, 0], GREY, 'metal', 22, steps=16).cyl(6, 96, [0, 0, 4], WHITE, 'matte', steps=12).box([18, 24, 20], [0, 0, 106], GREY, 'metal', 4).rod([-44, 0, 92], [58, 0, 146], 13, WHITE, 'matte', 16).rod([58, 0, 146], [63, 0, 148.6], 14.6, OWN, 'tint', 16).rod([-60, 0, 83.6], [-44, 0, 92], 5, DARK, 'metal', 10)
for s in (-1, 1): m.cyl(18, 3, [0, s * 88, 0], GREY, 'metal', 15, steps=14).cyl(4, 36, [0, s * 88, 3], STEEL, steps=8).cyl(15, 7, [0, s * 88, 38], WHITE, 'matte', 20, steps=16).cyl(18, 3, [0, s * 88, 45], [.9, .9, .9], 'tint', steps=16)

m = shape('hutframe')                                                       # round the hatch to the roof
m.box([14, 176, 12], [0, 0, 226], WHITE, 'matte', 3).box([10, 90, 4], [7, 0, 219], COOL, 'lamp').ball([6, 9, 9], [10, 0, 240], ORANGE, 'lamp', 10)
for s in (-1, 1): m.box([14, 12, 230], [0, s * 84, 115], WHITE, 'matte', 3).box([1, 6, 180], [7.4, s * 84, 118], SEAT, 'tint').box([12, 26, 9], [0, s * 74, 212], WHITE, 'matte', 2, [s * 45, 0, 0])

# ---- doors: 170 wide and 244 high is the way through; x looks to the street, 0 is the outer face ----

m = shape('doorframe')                                                      # an airlock
m.box([46, 194, 12], [-14, 0, 251], WHITE, 'matte', 3).box([44, 172, 3], [-14, 0, 1], GREY, 'metal').box([12, 120, 4], [8, 0, 246], COOL, 'lamp')
for s in (-1, 1):
    m.box([46, 12, 252], [-14, s * 91, 126], WHITE, 'matte', 3).box([1, 4, 210], [9.4, s * 91, 122], COOL, 'lamp').box([40, 34, 9], [-14, s * 76, 236], GREY, 'metal', 2, [s * 45, 0, 0])
    m.box([2, 8, 14], [9, s * 91, 238], GO, 'lamp')
m.stripes(176, 5, [9.6, 0, 256], 12)

m = shape('doorleaf')                                                       # one of two leaves; it slides along y. One looks through its window.
m.box([3, 50, 116], [0, -41, 150], [.10, .13, .14], 'glass')
m.box([7, 82, 62], [0, -41, 32], WHITE, 'matte', 2).box([7, 82, 26], [0, -41, 226], WHITE, 'matte', 2)
for y in (-8, -74): m.box([7, 15, 152], [0, y, 138], WHITE, 'matte', 2)
for y in (-19, -63):
    for z in (100, 200): m.box([6, 14, 5], [0, y, z], WHITE, 'matte', 0, [45 if (y > -40) == (z > 150) else -45, 0, 0])
for x in (-3.8, 3.8): m.stripes(80, 6, [x, -41, 58], 8).box([1, 60, 3], [x, -41, 84], OWN, 'tint')
m.box([10, 4, 34], [0, -68, 118], STEEL, 'metal', 1)

m = shape('ceilinglamp')
m.box([42, 156, 6], [0, 0, -3.4], WHITE, 'matte', 2)
for x in (-11, 11): m.box([14, 146, 1.6], [x, 0, -7], COOL, 'lamp')

# ---- on the floors and walls of the rooms (DECORS in trims.mjs) ----------------------------------

m = shape('rug')                                                            # a plate of the deck with a painted edge
m.box([120, 200, 1.2], [0, 0, .6], GREY, 'metal').box([112, 192, .8], [0, 0, 1.2], OWN, 'tint').box([104, 184, .8], [0, 0, 1.5], [.22, .235, .25])
for y in (-62, 0, 62):
    for x in (-34, 0, 34): m.box([26, 50, .5], [x, y, 2], [.27, .285, .30])
for a in (-1, 1):
    for b in (-1, 1): m.box([12, 3, .5], [a * 46, b * 88, 2.1], YELLOW).box([3, 12, .5], [a * 50, b * 83, 2.1], YELLOW)

m = shape('picture')                                                        # a screen that shows the Earth
m.box([5, 74, 94], [2.5, 0, 0], WHITE, 'matte', 2).box([1, 66, 84], [5, 0, 0], [.004, .006, .012]).cyl(25, .8, [5.4, 2, 2], [.03, .16, .42], 'lamp', rot=FRONT, steps=26)
for y, z, a, b, c in ((-6, 12, 9, 7, 0), (9, 6, 7, 11, 0), (4, -10, 11, 6, 0), (-8, -4, 12, 3, 1), (12, 16, 10, 2.4, 1), (3, 20, 13, 2.4, 1)): m.ball([.7, a, b], [6.2, y, z], ([.10, .30, .08], [.70, .76, .80])[c], 'lamp', 10)
m.box([.6, 40, 2], [5.6, 0, -36], SCREEN, 'lamp').box([1, 5, 2.4], [5.2, 30, -44], GO, 'lamp')

m = shape('print')                                                          # a display with curves and bars
m.box([5, 98, 66], [2.5, 0, 0], WHITE, 'matte', 2).box([1, 90, 57], [5, 0, 0], [.006, .014, .022])
for k in range(9): m.box([.6, 4, 8 + (k * 7 + k * k) % 19], [5.7, -36 + k * 6, -21 + (8 + (k * 7 + k * k) % 19) / 2], (SCREEN, GO)[k % 4 == 3], 'lamp')
for k in range(3): m.box([.6, 25, 3.2], [5.7, 29, 18 - k * 9], [v * (.9 - k * .25) for v in SCREEN], 'lamp')
m.cyl(10, .6, [5.5, 30, -15], [.05, .24, .32], 'lamp', rot=FRONT, steps=18).ring(10, .7, [5.9, 30, -15], COOL, 'lamp', [0, 90, 0], 20).box([.6, 50, 1.2], [5.7, -13, 14], YELLOW, 'lamp', 0, [9, 0, 0])

m = shape('clock')                                                          # figures of light: 07:07, the hour of the story
m.box([5, 46, 22], [2.5, 0, 0], WHITE, 'matte', 3).box([1, 40, 15], [5, 0, 0], BLACK)
for y, bars in ((-14, '123456'), (-6, '123'), (6, '123456'), (14, '123')):                                  # seen from the room, y goes to the left
    for bar in bars: m.box([.6, 5 if bar in '147' else 1.2, 1.2 if bar in '147' else 5], [5.7, -y + {'2': 2.2, '3': 2.2, '5': -2.2, '6': -2.2}.get(bar, 0) * -1, {'1': 5, '7': 0, '4': -5, '2': 2.6, '6': 2.6, '3': -2.6, '5': -2.6}[bar]], ORANGE, 'lamp')
for z in (-2.4, 2.4): m.box([.6, 1.4, 1.4], [5.7, 0, z], ORANGE, 'lamp')

m = shape('radiator')                                                       # pipes and cables in a box below the window
m.box([7, 92, 40], [3.5, 0, 0], WHITE, 'matte', 2).box([1, 80, 5], [7.4, 0, 12], SEAT, 'tint')
for k in range(6): m.box([1.4, 60, 2], [7.6, -10, -14 + k * 4], GREY, 'metal')
for z in (-15, 15): m.cyl(2.6, 112, [6, -56, z * 1.7], (GOLD, STEEL)[z > 0], rot=RIGHT, steps=8)
m.box([1, 7, 4], [7.6, 34, -8], GO, 'lamp').box([1, 7, 4], [7.6, 34, -1], YELLOW, 'lamp')

m = shape('curtain')                                                        # shutters of steel that stand beside the window
for s in (-1, 1):
    m.box([4, 22, 236], [5, s * 112, -10], WHITE, 'matte', 1.5).box([1, 5, 220], [7.6, s * 112, -10], SEAT, 'tint')
    for z in (-100, -40, 20, 80): m.box([2, 18, 2], [7.6, s * 112, z], GREY, 'metal')
m.box([9, 252, 7], [5, 0, 109], GREY, 'metal', 1).box([1, 200, 1.4], [9.6, 0, 107], COOL, 'lamp')

m = shape('blind')                                                          # slats that keep out the sun
m.box([7, 196, 7], [4, 0, -3], GREY, 'metal', 1)
for k in range(8): m.box([7, 190, 1], [4, 0, -11 - k * 11.6], [.62, .64, .66], 'metal', 0, [0, -38, 0])
for y in (-70, 70): m.box([1, 1, 92], [4, y, -50], STEEL, 'metal')

m = shape('switch')                                                         # a panel beside the door
m.box([4, 16, 24], [2, 0, 0], WHITE, 'matte', 1.5).box([1, 11, 9], [4.2, 0, 5], SCREEN, 'lamp').box([1, 4.4, 3.4], [4.2, -3, -6], GO, 'lamp').box([1, 4.4, 3.4], [4.2, 3, -6], STOP, 'lamp')

m = shape('extinguisher')                                                   # a mask and its bottle
m.box([3, 26, 52], [1.5, 0, 4], WHITE, 'matte', 1).cyl(6.6, 38, [9, 0, -18], GO, 'matte', steps=12).ball([6.6, 6.6, 5], [9, 0, 20], WHITE, 'matte', 10).cyl(2, 6, [9, 0, 23], STEEL, steps=8)
for z in (-10, 12): m.ring(7.2, .9, [9, 0, z], DARK, 'metal', steps=14)
m.box([1, 20, 6], [3.2, 0, 26], ORANGE, 'lamp')

m = shape('vent')                                                           # in the ceiling, which is at 0
m.box([62, 62, 4], [0, 0, -2], WHITE, 'matte', 1.5).box([52, 52, 1], [0, 0, -4.2], BLACK)
for k in range(8): m.box([5, 52, 1.2], [-22.4 + k * 6.4, 0, -4.6], STEEL, 'metal', 0, [0, 35, 0])
for a in (-1, 1):
    for b in (-1, 1): m.cyl(1.4, 1, [b * 28.5, a * 28.5, -4.8], GREY, 'metal', steps=6)

m = shape('mat')                                                            # a grid inside the airlock that takes the dust
m.box([80, 150, 1], [0, 0, .5], DARK, 'metal')
for k in range(9): m.box([4, 144, 1.6], [-34 + k * 8.5, 0, 1.4], GREY, 'metal')
for y in (-73, 73): m.box([80, 4, 2.2], [0, y, 1.2], YELLOW)

m = shape('notice')                                                         # tools on a board
m.box([3, 96, 62], [1.5, 0, 0], PALE, 'matte', 1).box([1, 92, 8], [3.4, 0, 25], SEAT, 'tint')
for y, l in ((-36, 34), (-26, 28), (-16, 38)): m.box([2, 3.4, l], [4.4, y, 14 - l / 2], STEEL, 'metal').box([3, 6, 9], [4.6, y, 14 - l], ORANGE)
m.ring(9, 1.6, [4.6, 6, 6], ORANGE, 'matte', [0, 90, 0], 16).box([4, 22, 30], [5, 32, -1], DARK, 'matte', 1).box([1, 18, 24], [7.2, 32, 0], SCREEN, 'lamp').box([5, 26, 9], [5, -3, -20], WHITE, 'matte', 1)

m = shape('pendant')                                                        # a ring of light on three wires, below the ceiling at 0
m.ring(24, 2.4, [0, 0, -104], WHITE, 'matte', steps=28).ring(24, 1.5, [0, 0, -106], COOL, 'lamp', steps=28).cyl(7, 3, [0, 0, -3], WHITE, 'matte', steps=12)
for i in range(3): m.rod([math.cos(i * 2.094) * 24, math.sin(i * 2.094) * 24, -102], [0, 0, -2], .5, STEEL, steps=4)

# ---- on the fronts (DECOS in trims.mjs) ----------------------------------------------------------
# x = 0 is the wall. What is made wider and higher than it is here (SHAPES in trims.mjs) consists of straight boxes only.

shape('hood').box([12, 100, 10], [5, 0, 7], OWN, 'tint', 2).box([26, 100, 4], [13, 0, 13.4], OWN, 'tint', 1, [0, -10, 0]).box([1, 92, 1.6], [11, 0, 1.6], COOL, 'lamp')

m = shape('flowers')                                                        # three bottles of air
for x, z, c, of in ((10, 9, OWN, 'tint'), (10, 26, WHITE, 'matte'), (24, 15, OWN, 'tint')):
    m.cyl(7.6, 84, [x, -42, z], c, of, rot=RIGHT, steps=12)
    for s in (-1, 1): m.ball([7.6, 7, 7.6], [x, s * 42, z], c, of, 10)
    m.cyl(2.2, 9, [x, 47, z], STEEL, rot=RIGHT, steps=6)
for y in (-26, 26): m.box([32, 3, 3], [16, y, 1], GREY, 'metal').box([3, 3, 36], [2, y, 17], GREY, 'metal').box([28, 3, 2], [15, y, 34.4], GREY, 'metal')

m = shape('awning')                                                         # a wing of solar cells that throws its shadow on the window
m.box([118, 100, 3], [54, 0, 20], CELLS, 'glass', 0, [0, -34, 0]).box([121, 100, 2], [53, 0, 18], OWN, 'tint', 0, [0, -34, 0])
for k in range(-4, 5): m.box([117, .7, 1], [54.8, k * 11.4, 21.6], STEEL, 'metal', 0, [0, -34, 0])
for k in range(-2, 3): m.box([1.2, 99, 1], [54.8 + k * 23 * .829, 0, 21.6 - k * 23 * .559], STEEL, 'metal', 0, [0, -34, 0])
for y in (-47, 47): m.box([104, 1.6, 3], [52, y, -13], GREY, 'metal').box([3, 1.8, 70], [1.5, y, 18], GREY, 'metal')

m = shape('visor')                                                          # a shell over the window; its light falls on who stands below
for k in range(6):
    a, b = math.radians(k * 15), math.radians(k * 15 + 15)
    x, z = (100 * math.sin(a), 100 * math.sin(b)), (-30 + 96 * math.cos(a), -30 + 96 * math.cos(b)); l, t = math.hypot(x[1] - x[0], z[1] - z[0]) + 1.6, math.degrees(math.atan2(z[1] - z[0], x[1] - x[0]))
    m.box([l, 100, 2], [sum(x) / 2, 0, sum(z) / 2], WHITE if k % 5 else OWN, 'matte' if k % 5 else 'tint', 0, [0, t, 0])
    for y in (-49, 0, 49): m.box([l, 1.6, 5], [sum(x) / 2, y, sum(z) / 2 - 1], GREY, 'metal', 0, [0, t, 0])
m.box([4, 100, 9], [99, 0, -34], OWN, 'tint').box([3, 92, 1.4], [97, 0, -39], COOL, 'lamp')

m = shape('porch')                                                          # the gate of an airlock: two posts down to the ground and a hood between them
m.box([84, 240, 36], [42, 0, 14], WHITE, 'matte', 9).box([1.4, 200, 9], [84.4, 0, 20], OWN, 'tint').box([14, 176, 2], [52, 0, -4.4], COOL, 'lamp').stripes(196, 6, [84.6, 0, 5], 14)
for s in (-1, 1):
    m.box([30, 24, 250], [15, s * 108, -122], WHITE, 'matte', 4).box([1, 6, 200], [30.4, s * 108, -118], OWN, 'tint').box([34, 28, 14], [16, s * 108, -255], GREY, 'metal', 3)
    m.ball([7, 7, 8], [70, s * 100, 34], ORANGE, 'lamp', 10).cyl(9, 3, [70, s * 100, 31], DARK, 'metal', steps=12)

m = shape('pipe')                                                           # three pipes side by side
for x, y, r, c, of in ((8, 0, 5, OWN, 'tint'), (6, -12, 3.6, GOLD, 'metal'), (6, 11, 3.2, STEEL, 'metal')): m.cyl(r, 340, [x, y, 0], c, of, steps=8)
for z in (30, 200): m.box([5, 34, 6], [3, 0, z + 3], GREY, 'metal').box([16, 13, 5], [8, 0, z + 3], GREY, 'metal', 1)

m = shape('cooler')                                                         # what makes the air of a room
m.box([34, 80, 52], [19, 0, 30], WHITE, 'matte', 6).cyl(20, 2.4, [35.4, -14, 30], GREY, 'metal', 18, FRONT, 18).cyl(16, 1, [37.4, -14, 30], BLACK, 'matte', rot=FRONT, steps=16)
for k in range(3): m.box([1.2, 34, 3], [38.8, -14, 30], STEEL, 'metal', 0, [k * 60, 0, 0])
m.box([1, 26, 5], [36.4, 22, 44], OWN, 'tint').box([1, 5, 3], [36.4, 14, 35], GO, 'lamp').box([1, 5, 3], [36.4, 22, 35], COOL, 'lamp')
for y, c in ((18, GOLD), (28, STEEL)): m.cyl(2.6, 26, [20, y, -20], c, steps=8).cyl(2.6, 20, [0, y, -20], c, rot=FRONT, steps=8)
for y in (-30, 30): m.box([30, 4, 4], [16, y, 2], DARK, 'metal').box([4, 4, 26], [2, y, -8], DARK, 'metal')

m = shape('walllamp')                                                       # a light behind bars
m.box([4, 14, 30], [2, 0, 17], WHITE, 'matte', 1.5).cyl(5, 20, [12, 0, 7], COOL, 'lamp', steps=10).cyl(7, 3, [12, 0, 27], OWN, 'tint', 5, steps=10).cyl(5, 3, [12, 0, 4], OWN, 'tint', 7, steps=10).box([8, 6, 4], [6, 0, 29], GREY, 'metal')
for x, y in ((12, 7), (12, -7), (19, 0)): m.box([1, 1, 22], [x, y, 16], GREY, 'metal')

m = shape('escape')                                                         # a ladder in a cage
for y in (-24, 24): m.cyl(2.2, 340, [18, y, 0], OWN, 'tint', steps=8)
for k in range(11): m.cyl(1.5, 48, [18, -24, 14 + k * 31], OWN, 'tint', rot=RIGHT, steps=6)
for z in (46, 159, 272):
    m.ring(36, 1.4, [44, 0, z], OWN, 'tint', steps=18)
    for y in (-24, 24): m.box([18, 3, 3], [9, y, z], OWN, 'tint')
for a in (-75, -37, 0, 37, 75): m.box([1.4, 4, 340], [44 + math.cos(math.radians(a)) * 36, math.sin(math.radians(a)) * 36, 170], OWN, 'tint', 0, [0, 0, a])

shape('fin').box([14, 7, 100], [6, 0, 50], OWN, 'tint').box([5, 20, 100], [1.5, 0, 50], OWN, 'tint')
shape('belt').box([18, 100, 12], [8, 0, 6], OWN, 'tint').box([24, 100, 5], [11, 0, 14.5], OWN, 'tint').box([1.6, 98, 2.4], [17.4, 0, 2], COOL, 'lamp')
shape('pier').box([12, 34, 100], [5, 0, 50], OWN, 'tint').box([20, 18, 100], [9, 0, 50], OWN, 'tint')

m = shape('dish')                                                           # an aerial
m.box([4, 16, 20], [2, 0, 18], GREY, 'metal', 1).rod([3, 0, 18], [26, 0, 30], 2.6, STEEL).ball([8, 30, 30], [30, 0, 33], OWN, 'tint', 16).ring(29.4, 1.4, [31.4, 0, 33], STEEL, 'metal', [0, 90, 0], 22).ball(3.6, [56, 0, 33], GOLD, 'metal', 8)
for a in (90, 210, 330): m.rod([33, math.cos(math.radians(a)) * 24, 33 + math.sin(math.radians(a)) * 24], [56, 0, 33], .8, STEEL, steps=4)

m = shape('grille')                                                         # an opening for air
m.box([8, 90, 40], [3, 0, 20], WHITE, 'matte', 3).box([1, 78, 28], [7.2, 0, 20], BLACK)
for k in range(5): m.box([6, 78, 1.6], [8, 0, 9 + k * 5.6], STEEL, 'metal', 0, [0, -35, 0])

m = shape('spots')                                                          # a bar of light over a name
m.box([9, 344, 7], [58, 0, 17], OWN, 'tint', 2).box([5, 334, 1.4], [58, 0, 12.8], COOL, 'lamp')
for y in (-130, 0, 130): m.box([4, 12, 12], [2, y, 22], GREY, 'metal', 1).box([58, 3, 3], [30, y, 20], GREY, 'metal', 0, [0, -3, 0])

m = shape('strut')                                                          # the round corner of a house: its corner is at y = 30
m.cyl(42, 100, [-20, 10, 0], OWN, 'tint', steps=24).box([2.4, 7, 100], [-20 + 42 * .7071, 10 + 42 * .7071, 50], COOL, 'lamp', 0, [0, 0, 45])


if __name__ == '__main__':
    path = os.path.join(HERE, '..', '..', 'site', 'play', 'base.mjs')
    lines = ',\n'.join(json.dumps(k) + ': [\n' + ',\n'.join('  ' + json.dumps(neat(p), separators=(', ', ': ')) for p in s.parts) + ']' for k, s in ALL.items())
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        f.write('// Generated by Scripts/art/base_shapes.py. Do not edit.\n'
                '// What stands in, on and at the houses on the Moon and on Mars, in centimetres. The parts are written as in cars.mjs. Scripts/art/meshes.py reads this file as well: everything after the = has to stay JSON.\n'
                'export const BASE = {\n' + lines + '};\n')
    print(len(ALL), 'shapes,', sum(len(s.parts) for s in ALL.values()), 'parts,', os.path.getsize(path), 'bytes')
