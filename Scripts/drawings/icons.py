"""Icons of the clothing items and of what is in the bag (96 x 96) and of the weapons (192 x 96, white with holes, so that the game can colour them)."""
import math
import os
import re

from .pen import circle, fade, flame, group, line, oval, path, picture, rect, tones

HERE = os.path.dirname(os.path.abspath(__file__))
WEAPONS = ('Pistol', 'SMG', 'Shotgun', 'Rifle', 'Grenade', 'Bazooka', 'Sniper')


def items():
    """[(name, shape, linear colour)], sorted by number, from the rules of the wardrobe."""
    with open(os.path.join(HERE, '..', '..', 'Source', 'TimeTorch', 'TTWardrobeLogic.h'), encoding='utf8') as f:
        found = re.findall(r'Item\((\d+), "([^"]+)", "(\w+)", ([\d.]+), ([\d.]+), ([\d.]+)\)', f.read())
    return [(name, shape, tuple(map(float, color))) for _, name, shape, *color in sorted(found, key=lambda i: int(i[0]))]


def beanie(s, c, l, w):
    ribs = ''.join(line(f'M{x},58 V76', s, 2.4) for x in range(21, 80, 8))
    folds = ''.join(line(f'M{48 + k * 9},57 C{48 + k * 9},42 {48 + k * 4.5},30 {48 + k * 1.5},25', s, 2, opacity=.75) for k in (-3, -2, -1, 0, 1, 2, 3))
    return (path('M17,60 C15,34 30,21 48,21 C66,21 81,34 79,60 Z', c) + path('M20,56 C20,36 32,25 45,24 C34,31 29,42 29,56 Z', l) + folds
            + rect(12, 56, 72, 22, c, 9) + rect(12, 56, 72, 9, l, 6) + ribs + circle(48, 17, 11, '#f0ece2') + path('M38,14 A11,11 0 0 0 57,23 A13,13 0 0 1 38,14 Z', '#c4beb0'))


def hard_hat(s, c, l, w):
    return (path('M14,62 C14,34 29,20 48,20 C67,20 82,34 82,62 Z', c) + path('M18,60 C18,38 29,26 42,23 C31,33 28,46 28,60 Z', l)
            + path('M41,62 V20 C41,14 55,14 55,20 V62 Z', c) + path('M41,62 V20 C41,16 45,15 47,15 V62 Z', w) + line('M55.5,21 V60', s, 2)
            + path('M6,66 C6,58 20,58 48,58 C76,58 90,58 90,66 C90,74 78,76 48,76 C18,76 6,74 6,66 Z', c) + path('M8,64 C10,59 24,60 48,60 C72,60 86,59 88,64 C80,66 66,66 48,66 C30,66 16,66 8,64 Z', l)
            + rect(38, 40, 20, 13, '#f4f1e6', 3) + circle(48, 46.5, 3.6, s))


def top_hat(s, c, l, w):
    return (oval(48, 71, 42, 11, s) + oval(48, 68.5, 42, 10, c) + oval(48, 67, 30, 6, s)
            + path('M25,20 C28,38 27,52 24,67 C36,74 60,74 72,67 C69,52 68,38 71,20 Z', c) + path('M29,24 C32,40 31,54 28,68 C31,70 35,71 38,71.5 C38,54 38,38 37,26 Z', l)
            + path('M25.6,54 C40,60 56,60 70.4,54 C70.6,59 71,63 72,67 C60,74 36,74 24,67 C25,63 25.4,59 25.6,54 Z', '#b3202a') + path('M25.6,54 C40,60 56,60 70.4,54 L70.6,57 C56,63 40,63 25.4,57 Z', '#e0525a')
            + oval(48, 20, 23, 6, l) + oval(48, 20.6, 19, 4.2, s))


def headphones(s, c, l, w):
    return (line('M19,56 C17,12 79,12 77,56', '#2c2f38', 10) + line('M20,52 C20,17 76,17 76,52', '#747a88', 3)
            + rect(9, 45, 21, 34, s, 10) + rect(13, 45, 17, 34, c, 8) + rect(66, 45, 21, 34, s, 10) + rect(66, 45, 17, 34, c, 8)
            + rect(28, 47, 9, 30, '#20222a', 4.5) + rect(59, 47, 9, 30, '#20222a', 4.5) + rect(16, 50, 4.5, 22, l, 2.2) + rect(75, 50, 4.5, 22, l, 2.2))


def shades(s, c, l, w):
    d, glass = fade((0, '#20222b'), (1, '#5b6173'))
    left, right = 'M10,39 C10,35 14,34 20,34 L38,35.5 C43,36 44,39 43,46 C41,59 35,64 27,64 C15,64 10,53 10,39 Z', 'M86,39 C86,35 82,34 76,34 L58,35.5 C53,36 52,39 53,46 C55,59 61,64 69,64 C81,64 86,53 86,39 Z'
    return (f'<defs>{d}</defs>' + line('M9,36 C5,33 4,30 4,27 M87,36 C91,33 92,30 92,27', '#8d93a3', 3.6) + line('M41,39 C45,34 51,34 55,39', '#8d93a3', 4.4)
            + path(left, glass, stroke='#8d93a3', stroke_width=3.2) + path(right, glass, stroke='#8d93a3', stroke_width=3.2)
            + line('M18,42 L27,54 M24,41 L30,49', '#ffffff', 2.8, opacity=.7) + line('M62,42 L71,54 M68,41 L74,49', '#ffffff', 2.8, opacity=.7))


def round_glasses(s, c, l, w):
    ring = lambda x: circle(x, 51, 19, '#a9d4e6', fill_opacity=.28, stroke=c, stroke_width=5) + path(f'M{x - 14},43 A16,16 0 0 1 {x - 2},35.5', stroke=w, stroke_width=2.6, stroke_linecap='round')
    return line('M9,45 C6,40 5,36 5,31 M87,45 C90,40 91,36 91,31', s, 4) + line('M43,46 C46,42 50,42 53,46', c, 4.6) + ring(26) + ring(70) + line('M20,56 L31,45 M64,56 L75,45', '#ffffff', 2.4, opacity=.55)


def goggles(s, c, l, w):
    d, amber = fade((0, '#ffd27a'), (.5, '#f08a1e'), (1, '#8e3a08'))
    face = 'M20,32 H76 C86,32 88,38 88,47 C88,60 81,66 70,66 C60,66 57,58 48,58 C39,58 36,66 26,66 C15,66 8,60 8,47 C8,38 10,32 20,32 Z'
    glass = 'M22,38 H74 C81,38 82,42 82,48 C82,57 77,60 70,60 C62,60 58,52 48,52 C38,52 34,60 26,60 C19,60 14,57 14,48 C14,42 15,38 22,38 Z'
    return (f'<defs>{d}</defs>' + rect(1, 40, 13, 16, '#3a3d48', 3) + rect(82, 40, 13, 16, '#3a3d48', 3) + line('M2,45 H12 M2,50 H12 M84,45 H94 M84,50 H94', '#777d8c', 1.6)
            + path(face, c, stroke=l, stroke_width=2.4) + path(glass, amber) + path('M24,41 H50 L34,55 C30,58 22,58 19,54 C17,50 17,44 24,41 Z', '#fff3d0', opacity=.45) + line('M60,42 H72', '#fff8e6', 3, opacity=.8))


def scarf(s, c, l, w):
    fringe = lambda x0, x1, y: line(' '.join(f'M{x},{y} v7' for x in range(x0, x1, 4)), '#eee7d8', 2.4)
    return (fringe(33, 47, 83) + fringe(52, 67, 71)
            + path('M50,42 L68,46 L67,72 L51,72 Z', s) + rect(51, 60, 16.6, 5, '#eee7d8') + path('M30,40 L50,44 L48,84 L31,84 Z', c) + path('M30,40 L37,41.5 L37,84 L31,84 Z', l) + rect(31, 70, 17.4, 6, '#eee7d8')
            + path('M12,30 C12,15 30,10 48,10 C66,10 84,15 84,30 C84,45 66,50 48,50 C30,50 12,45 12,30 Z', c) + oval(48, 25, 24, 9, s) + path('M15,34 C22,45 35,49 48,49.5 C35,46 25,40 20,29 C18,26 14,29 15,34 Z', l)
            + line('M24,37 C32,42 42,44 50,44 M66,41 C73,38 77,34 79,29', s, 2.4, opacity=.8) + path('M32,38 C36,32 52,32 56,39 C58,45 54,53 48,54 C38,55 30,47 32,38 Z', c) + path('M34,39 C37,34 47,34 51,37 C44,38 39,42 38,49 C35,46 33,43 34,39 Z', l))


def chain(s, c, l, w):
    out = ''
    for k in range(15):
        a = math.radians(205 - k * 230 / 14)
        x, y = 48 + 33 * math.cos(a), 34 + 33 * math.sin(a) * 1.02
        out += circle(round(x, 1), round(y, 1), 5.4, c, stroke=s, stroke_width=1.6) + circle(round(x - 1.5, 1), round(y - 1.7, 1), 1.9, w)
    return (out + circle(48, 76, 15, s) + circle(48, 75, 14, c) + circle(48, 75, 10.4, 'none', stroke=s, stroke_width=1.6) + path('M42,68 H54 L48.8,75 L54,82 H42 L47.2,75 Z', '#fff4d2') + path('M37,69 A13,13 0 0 1 46,62.4', stroke=w, stroke_width=2.4, stroke_linecap='round'))


def backpack(s, c, l, w):
    return (line('M39,16 C39,6 57,6 57,16', '#20232b', 5) + rect(12, 44, 10, 32, s, 5) + rect(74, 44, 10, 32, s, 5)
            + path('M20,36 C20,18 32,13 48,13 C64,13 76,18 76,36 V78 C76,85 72,88 65,88 H31 C24,88 20,85 20,78 Z', c) + path('M24,37 C24,24 32,18 42,17 C33,23 31,30 31,40 V84 C26,84 24,81 24,77 Z', l)
            + line('M29,42 C36,37 60,37 67,42', s, 3) + rect(29, 54, 38, 27, s, 6) + rect(29, 52, 38, 26, c, 6) + rect(29, 52, 38, 8, l, 4) + line('M34,62 H62', '#d9dbe0', 2.2) + rect(56, 60, 4, 9, '#d9dbe0', 2)
            + rect(41, 26, 14, 8, '#20232b', 2) + rect(43, 28, 10, 4, '#d9dbe0', 1))


def guitar_case(s, c, l, w):
    body = ('M43,8 H53 C55,8 56,9 56,11 L57,36 C66,38 70,44 67,51 C66,54 66,56 69,59 C76,66 74,90 48,90 C22,90 20,66 27,59 C30,56 30,54 29,51 C26,44 30,38 39,36 L40,11 C40,9 41,8 43,8 Z')
    return group(path(body, c, stroke=l, stroke_width=2.6) + path('M43,11 H47 L47,38 C37,40 32,44 35,51 C37,56 35,60 32,63 C27,69 28,80 37,85 C24,81 22,67 29,61 C33,57 33,54 32,50 C29,43 34,39 42,38 Z', w, opacity=.35)
                 + circle(48, 68, 8, s) + line('M48,14 V60', s, 3) + rect(66, 66, 8, 6, '#e2b45a', 1.5) + rect(64, 44, 7, 5, '#e2b45a', 1.5) + rect(22, 66, 8, 6, '#e2b45a', 1.5) + line('M36,42 C40,45 56,45 60,42', '#e2b45a', 2.2), transform='rotate(18 48 48)')


def rocket_pack(s, c, l, w):
    def tank(x):
        return (path(f'M{x - 7},74 h14 l3,8 h-20 Z', '#3b3f4b') + path(f'M{x - 7},83 C{x - 9},90 {x - 3},89 {x},96 C{x + 3},89 {x + 9},90 {x + 7},83 Z', '#ff8a1f') + path(f'M{x - 3.4},83 C{x - 4},88 {x - 1},88 {x},92 C{x + 1},88 {x + 4},88 {x + 3.4},83 Z', '#ffe9a8')
                + path(f'M{x - 13},30 C{x - 13},14 {x - 4},7 {x},4 C{x + 4},7 {x + 13},14 {x + 13},30 Z', '#d7d4c9') + path(f'M{x - 10},30 C{x - 10},18 {x - 4},11 {x},7 C{x - 3},14 {x - 4},22 {x - 4},30 Z', '#ffffff')
                + rect(x - 13, 28, 26, 48, c, 4) + rect(x - 10, 30, 5.5, 44, l, 2.7) + rect(x - 13, 46, 26, 6, '#22252e'))
    return rect(38, 32, 20, 36, '#6d7280', 4) + rect(42, 38, 12, 9, '#2a2d37', 2) + circle(48, 57, 5, '#ffc46b') + tank(25) + tank(71)


def puffer(s, c, l, w):
    body = 'M30,14 C34,20 40,22 48,22 C56,22 62,20 66,14 L80,20 C76,30 74,36 80,46 V80 C80,84 77,86 73,86 H23 C19,86 16,84 16,80 V46 C22,36 20,30 16,20 Z'
    seams = ''.join(line(f'M17,{y} C28,{y + 5} 40,{y + 5} 47,{y + 1} M49,{y + 1} C56,{y + 5} 68,{y + 5} 79,{y}', s, 2.6) for y in (44, 57, 70))
    shine = ''.join(line(f'M23,{y} C28,{y - 3} 36,{y - 3} 42,{y} M55,{y} C60,{y - 3} 67,{y - 3} 73,{y}', l, 4, opacity=.95) for y in (37, 51, 64, 78))
    return path(body, c) + shine + seams + path('M30,14 C34,20 40,22 48,22 C56,22 62,20 66,14 L62,9 C58,13 38,13 34,9 Z', l) + line('M48,22 V85', s, 3.4) + line('M48,24 V84', '#d9dbe0', 1.6, stroke_dasharray='2.4 2.6', cap='butt') + rect(46, 28, 4, 7, '#d9dbe0', 1.5)


def life_jacket(s, c, l, w):
    half = 'M24,10 H36 C40,22 42,30 45,36 V84 C45,86 44,87 42,87 H20 C15,87 13,84 13,80 V46 C21,40 23,28 24,10 Z'
    side = lambda flip: group(path(half, c) + path('M27,13 H31 C30,32 26,44 19,50 V82 C16,81 16,78 16,74 V48 C24,41 26,30 27,13 Z', l) + line('M24,54 H42 M24,70 H42', s, 2, opacity=.7), transform='translate(96 0) scale(-1 1)' if flip else '')
    belt = lambda y: rect(12, y, 72, 7, '#23262f') + rect(41, y - 2, 14, 11, '#d9dbe0', 2) + rect(45, y + 1, 6, 5, '#23262f', 1)
    return side(False) + side(True) + belt(52) + belt(72) + rect(25, 26, 10, 5, '#f6f2df', 1) + rect(61, 26, 10, 5, '#f6f2df', 1)


def tactical_vest(s, c, l, w):
    pouch = lambda x: rect(x, 57, 18, 24, s, 3) + rect(x, 55, 18, 24, c, 3) + rect(x, 55, 18, 9, l, 3) + rect(x + 7, 61, 4, 6, '#1e2017', 1)
    return (rect(24, 8, 12, 24, s, 3) + rect(60, 8, 12, 24, s, 3) + line('M30,12 V28 M66,12 V28', l, 2, stroke_dasharray='3 3')
            + path('M22,24 H38 C40,32 56,32 58,24 H74 V38 C74,44 80,46 80,50 V84 C80,87 78,88 76,88 H20 C18,88 16,87 16,84 V50 C16,46 22,44 22,38 Z', c) + path('M24,26 H30 V40 C30,47 23,48 22,52 V84 C19,85 18,84 18,82 V50 C19,46 24,45 24,38 Z', l)
            + line('M24,42 H72 M22,48 H74', s, 2.6) + rect(28, 34, 16, 7, '#e7e3cf', 1.5) + pouch(19) + pouch(39) + pouch(59))


def gloves(s, c, l, w):
    hand = ('M30,88 C28,74 20,64 14,52 C10,45 17,40 22,46 L29,54 L25,22 C24,14 33,13 34,20 L38,44 L40,14 C40,6 50,6 50,14 L50,44 L55,18 C56,11 65,12 64,20 L61,47 L68,30 C71,24 78,27 76,34 C73,48 71,58 69,66 C67,74 66,80 66,88 Z')
    return (path(hand, c) + path('M33,86 C31,73 24,63 17,51 C16,47 19,46 21,49 L32,62 L28,22 C28,18 31,18 31,21 L36,52 C38,64 38,76 38,86 Z', l) + line('M38,46 L39,54 M50,46 V54 M61,49 L59,56', s, 2.6)
            + rect(26, 74, 44, 16, s, 5) + rect(26, 73, 44, 14, c, 5) + rect(26, 73, 44, 5, l, 2.5) + line('M34,68 C44,72 54,72 63,67', s, 2.2))


def shoe(s, c, l, w):
    white, grey = '#f2eee3', '#bfb9aa'
    return (path('M8,38 C10,28 26,26 34,30 C36,38 42,42 50,46 C62,51 82,49 88,59 C91,64 91,68 90,72 H9 C7,60 6,48 8,38 Z', c) + path('M11,38 C14,31 24,30 31,33 C26,38 20,48 19,64 H12 C10,54 10,46 11,38 Z', l)
            + path('M61,50.5 C73,50.5 83,51 88,59 C91,64 91,68 90,71 H68 C68,62 65,56 60,51 Z', l) + path('M6,68 H90 C92,74 90,79 85,79 H13 C7,79 5,74 6,68 Z', white) + path('M6,73 H91 C90,77 88,79 85,79 H13 C8,79 6,77 6,73 Z', grey)
            + line('M36,40 L45,32 M43,45 L52,37 M51,49 L59,42', white, 3.4) + path('M22,60 C32,60 42,57 50,49 C46,60 36,67 24,67 Z', white, opacity=.92) + line('M9,37 C16,31 28,31 34,34', s, 3))


def boot(s, c, l, w):
    return (path('M20,12 H54 C55,26 54,36 56,44 C60,52 84,50 88,62 C90,68 89,72 88,76 H16 C15,64 22,50 21,36 C21,28 20,20 20,12 Z', c, stroke=l, stroke_width=1.6) + path('M24,15 H32 C32,32 34,46 27,58 C24,64 23,69 22,74 H18 C18,62 25,50 24,36 Z', l)
            + path('M62,52 C74,53 85,55 87,63 C88,67 88,71 87,74 H70 C71,64 68,57 62,52 Z', l) + line('M46,20 L58,18 M46,28 L58,26 M47,36 L59,34 M50,43 L61,40', '#d8cdb8', 2.8) + rect(18, 9, 38, 7, l, 3)
            + path('M13,74 H90 V80 C90,84 87,85 84,85 H46 L43,80 H36 V85 H19 C15,85 13,83 13,79 Z', '#4a3a2c') + line('M15,76 H88', '#8a6d50', 2))


DRAW = {'Beanie': beanie, 'HardHat': hard_hat, 'TopHat': top_hat, 'Headphones': headphones, 'Shades': shades, 'RoundGlasses': round_glasses, 'Goggles': goggles, 'Scarf': scarf, 'Chain': chain, 'Backpack': backpack,
        'GuitarCase': guitar_case, 'RocketPack': rocket_pack, 'Puffer': puffer, 'LifeJacket': life_jacket, 'TacticalVest': tactical_vest, 'Gloves': gloves, 'Shoes': shoe}
RIM = ('<filter id="rim" x="-10%" y="-10%" width="120%" height="120%"><feMorphology in="SourceAlpha" operator="dilate" radius="1.1" result="m"/><feFlood flood-color="#fff" flood-opacity=".34"/><feComposite in2="m" operator="in" result="r"/>'
       '<feMerge><feMergeNode in="r"/><feMergeNode in="SourceGraphic"/></feMerge></filter>')


def clothing(name, shape, color):
    draw = boot if 'BOOT' in name else DRAW[shape]
    return picture(group(group(draw(*tones(color)), filter='url(#rim)'), transform='translate(5 5) scale(.896)'), 128, 128, (96, 96), RIM)


# ---- weapons: the muzzle looks to the left ---------------------------------------------------------

def solid(*shapes, holes=''):
    """White shapes; what holes draws in black is cut out."""
    return f'<mask id="cut" maskUnits="userSpaceOnUse" x="0" y="0" width="192" height="96"><rect width="192" height="96" fill="#fff"/>{holes}</mask>' + group(''.join(shapes), mask='url(#cut)')


W, H, B = '#ffffff', '#c9ccd4', '#000000'


def pistol():
    return solid(
        path('M50,22 H134 C137,22 139,24 139,27 V42 H50 C47,42 46,40 46,37 V27 C46,24 47,22 50,22 Z', W), rect(52, 17, 6, 6, W, 1), rect(126, 16, 9, 7, W, 1),
        path('M56,42 H138 C142,42 144,46 143,50 L139,55 L148,84 C149,87 147,89 144,89 H124 C121,89 119,88 118,85 L110,60 H86 C80,60 78,57 77,53 H60 C57,53 56,51 56,48 Z', H),
        path('M79,58 C80,72 87,76 99,75 L113,73 L111,68 C102,71 88,72 87,59 Z', H),
        holes=line('M112,26 V38 M118,26 V38 M124,26 V38 M130,26 V38', B, 2.6) + rect(74, 26, 24, 7, B, 1.5) + line('M124,62 L131,82 M129,60 L136,80', B, 2.4) + line('M96,60 C96,64 97,67 99,69', B, 3.4))


def smg():
    return solid(
        rect(14, 35, 24, 8, W, 2), rect(10, 32.5, 10, 13, W, 2), rect(36, 28, 40, 22, H, 5), rect(74, 25, 62, 27, W, 5), rect(44, 21, 88, 5, H, 1.5), rect(88, 13, 18, 9, W, 2),
        path('M40,49 H54 L58,72 C58,75 48,76 46,72 Z', H), path('M84,51 H102 L99,66 L91,90 H75 L80,68 Z', W), path('M116,51 H134 L143,82 C144,86 129,87 127,83 Z', H), path('M102,53 H121 V67 H102 Z', H),
        rect(134, 30, 38, 4.5, W, 1), rect(134, 42, 38, 4.5, W, 1), rect(170, 25, 8, 34, W, 3),
        holes=rect(43, 34, 6, 8, B, 2) + rect(53, 34, 6, 8, B, 2) + rect(63, 34, 6, 8, B, 2) + rect(105, 55, 12, 9, B, 3) + rect(94, 32, 24, 7, B, 1.5) + rect(92, 15.5, 10, 4, B) + line('M84,62 L98,62 M82,70 L95,70 M80,78 L92,78', B, 2) + line('M130,60 L134,76', B, 2.4))


def shotgun():
    return solid(
        rect(6, 31, 100, 7, W, 2), rect(6, 27, 5, 5, W, 1), rect(16, 41, 84, 7, H, 2), rect(34, 38, 42, 14, W, 5), path('M98,28 H132 C137,28 139,31 140,35 L142,50 H98 Z', W),
        path('M138,33 C150,36 168,38 184,38 C187,38 188,40 188,42 V68 C188,71 186,72 183,71 L156,59 C150,57 146,58 143,61 L136,72 C133,76 124,74 126,69 L132,50 Z', H), path('M106,50 H130 V64 H112 C108,64 106,62 106,58 Z', H),
        holes=line('M42,41 V49 M49,41 V49 M56,41 V49 M63,41 V49 M70,41 V49', B, 2.4) + rect(106, 33, 18, 7, B, 2) + rect(111, 53, 14, 7.5, B, 3) + line('M182,40 V69', B, 3))


def rifle():
    return solid(
        rect(4, 36, 34, 5.5, W, 1.5), rect(2, 33.5, 11, 10.5, W, 2), rect(34, 29, 44, 20, H, 4), rect(76, 27, 58, 25, W, 4), rect(40, 23, 92, 5, H, 1.5), rect(84, 8, 34, 11, W, 4), rect(90, 18, 5, 7, W), rect(107, 18, 5, 7, W),
        path('M84,51 H103 C103,64 99,76 92,88 L76,82 C82,72 85,62 84,51 Z', W), path('M118,50 H134 L143,76 C144,81 130,82 128,78 Z', H), path('M102,52 H122 V66 H106 C103,66 102,64 102,61 Z', H),
        path('M134,32 H158 L166,28 H184 C187,28 188,30 188,32 V60 C188,63 186,64 183,63 L160,52 H134 Z', H), path('M50,48 H64 L62,66 C61,69 53,69 52,66 Z', W),
        holes=rect(41, 34, 8, 5, B, 2) + rect(53, 34, 8, 5, B, 2) + rect(65, 34, 8, 5, B, 2) + rect(107, 55, 11, 7.5, B, 3) + rect(92, 33, 24, 6, B, 1.5) + line('M87,60 H101 M85,68 H98 M82,76 H95', B, 2) + circle(101, 13.5, 2.4, B) + line('M150,38 H172', B, 3) + line('M182,32 V59', B, 2.6))


def grenade():
    return solid(
        path('M84,30 C100,30 116,42 116,60 C116,78 102,90 84,90 C66,90 52,78 52,60 C52,42 68,30 84,30 Z', W), rect(74, 18, 21, 14, H, 2), rect(70, 11, 30, 9, W, 3),
        path('M98,12 C112,12 122,22 127,36 L133,56 C134,60 128,62 126,58 L119,40 C115,30 109,24 98,23 Z', H),
        holes=line('M54,52 H114 M54,68 H114 M70,32 V88 M84,32 V90 M98,32 V88', B, 2.6) + line('M70,21 H98', B, 2)) + circle(62, 15, 8, 'none', stroke=H, stroke_width=3.6)


def bazooka():
    return solid(
        path('M4,38 L24,27 H34 V49 H24 Z', H), rect(32, 27, 128, 22, W, 3), path('M158,24 H178 L186,18 V58 L178,52 H158 Z', W), rect(60, 22, 8, 32, H, 1.5), rect(128, 22, 8, 32, H, 1.5),
        rect(84, 14, 5, 14, H, 1), rect(78, 9, 26, 8, W, 2), path('M76,48 H90 L86,76 C85,79 74,79 74,75 Z', H), path('M106,48 H121 L128,76 C129,80 115,82 113,77 Z', H), path('M88,49 H108 V62 H92 C89,62 88,60 88,57 Z', H),
        holes=line('M20,32 V46', B, 2.4) + rect(74, 33, 48, 5, B, 2) + rect(92, 52, 11, 6.5, B, 2) + line('M142,30 V46 M148,30 V46', B, 2.4) + rect(84, 11.5, 14, 3, B, 1))


def sniper():
    return solid(
        rect(2, 35, 78, 4.6, W, 1), rect(0, 32.6, 13, 9.4, H, 2), rect(70, 33, 40, 10, W, 2), rect(104, 31, 40, 14, H, 3),
        rect(92, 13, 46, 9, W, 3), path('M80,10 H94 V25 H80 C78,25 77,24 77,22 V13 C77,11 78,10 80,10 Z', W), path('M136,12 H148 C150,12 151,13 151,15 V20 C151,22 150,23 148,23 H136 Z', W), rect(112, 8, 7, 7, H, 1.5), rect(100, 21, 6, 11, H, 1), rect(126, 21, 6, 11, H, 1),
        path('M70,43 H128 V52 H80 C74,52 70,49 70,45 Z', W), path('M108,51 H121 L119,67 H107 Z', H), path('M130,44 H144 L149,71 C150,75 138,76 136,72 Z', H),
        path('M142,34 H188 C190,34 191,35 191,37 V62 C191,64 189,65 187,64 L160,50 H142 Z', W), path('M84,50 L76,82 H71 L78,50 Z', H), path('M90,50 L94,82 H99 L96,50 Z', H), path('M136,30 L146,24 L149,28 L140,34 Z', H),
        holes=line('M4,37.4 H10', B, 2) + line('M84,14 V21 M145,15 V20', B, 2) + path('M156,40 H176 L172,49 Z', B) + line('M184,38 V60', B, 2.4) + rect(122, 52, 10, 6.5, B, 2.5) + rect(110, 35, 18, 4.5, B, 1.5))


GUNS = {'Sniper': sniper, 'Pistol': pistol, 'SMG': smg, 'Shotgun': shotgun, 'Rifle': rifle, 'Grenade': grenade, 'Bazooka': bazooka}


def weapon(name):
    return picture(group(GUNS[name](), transform='translate(6 3) scale(.9375)'), 256, 128, (192, 96))

# ---- what is carried in the bag, in the order of TTBagLogic.h ------------------------------------------------------------------

def first_aid():
    red, dark = '#d0202a', '#8f1119'
    return (line('M35,27 C35,14 61,14 61,27', '#2a2d37', 6) + rect(8, 27, 80, 57, '#b9b5a8', 9) + rect(8, 25, 80, 56, '#f1eee4', 9) + rect(12, 29, 72, 10, '#ffffff', 5) + line('M8,45 H88', '#cfcabb', 2)
            + rect(20, 40, 10, 9, '#8d93a3', 2) + rect(66, 40, 10, 9, '#8d93a3', 2) + rect(39.5, 41, 17, 37, dark, 2.5) + rect(29.5, 51, 37, 17, dark, 2.5) + rect(39.5, 39.5, 17, 37, red, 2.5) + rect(29.5, 49.5, 37, 17, red, 2.5) + rect(42.5, 42, 4, 32, '#ec5a5f', 2))


def sandwich():
    lettuce = 'M9,53 C13,47 17,57 22,51 C27,45 31,57 36,51 C41,45 45,57 50,51 C55,45 59,57 64,51 C69,45 73,57 78,51 C82,47 85,52 87,53 L85,61 H11 Z'
    return (path('M10,66 H86 C89,66 90,70 89,74 C88,80 84,83 78,83 H18 C12,83 8,80 7,74 C6,70 7,66 10,66 Z', '#b97a36') + path('M10,66 H86 C88,66 89,67.500 89.4,69 H6.6 C7,67.500 8,66 10,66 Z', '#f0cf96')
            + rect(9, 58, 78, 9, '#c4524a', 4) + rect(12, 58.5, 70, 3, '#e07c70', 1.5) + path('M12,56 H84 L78,64 L68,58 L57,65 L46,58 L34,64 L24,58 Z', '#f4b52e') + path(lettuce, '#4f9a3a') + path(lettuce, '#7cc25a', transform='translate(0 -2.5) scale(1 .97)')
            + path('M7,46 C7,26 25,15 48,15 C71,15 89,26 89,46 C89,49 86,50 83,50 H13 C10,50 7,49 7,46 Z', '#c98a40') + path('M13,42 C14,29 29,20 48,19 C36,24 27,32 25,46 H16 C14,46 13,45 13,42 Z', '#e9b566')
            + ''.join(oval(x, y, 2.6, 1.6, '#f7e6bd', transform=f'rotate({a} {x} {y})') for x, y, a in ((38, 27, -20), (52, 23, 10), (66, 29, 25), (57, 34, -10), (72, 38, 30), (43, 37, 15), (32, 37, -30))))


def tablets():
    return (rect(24, 6, 40, 17, '#c9ccd4', 4) + rect(24, 6, 40, 6, '#f2f3f6', 3) + line('M31,14 V21 M38,14 V21 M45,14 V21 M52,14 V21 M59,14 V21', '#8d93a3', 2) + path('M27,23 H61 V27 C67,29 70,33 70,38 V80 C70,85 67,88 62,88 H26 C21,88 18,85 18,80 V38 C18,33 21,29 27,27 Z', '#d9661c')
            + path('M23,38 C23,34 25,31 29,30 V84 C25,84 23,82 23,79 Z', '#ff9a4d') + rect(18, 44, 52, 28, '#f6f3ea') + rect(18, 44, 52, 6, '#2a5aa8') + line('M26,58 H52 M26,65 H44', '#a9a597', 3)
            + group(rect(55, 70, 34, 16, '#f6f3ea', 8) + path('M72,70 H81 A8,8 0 0 1 81,86 H72 Z', '#d0202a') + rect(60, 72.5, 23, 3.6, '#ffffff', 1.8, opacity=.7), transform='rotate(-24 72 78)'))


def cup():
    steam = line('M39,17 C34,12 44,8 39,2 M52,17 C47,12 57,8 52,2', '#dfe3ea', 3.6, opacity=.8)
    return (steam + path('M22,30 H74 L68,84 C67.5,88 65,90 61,90 H35 C31,90 28.5,88 28,84 Z', '#f1eee4') + path('M26,30 H36 L39,90 H35 C31,90 28.5,88 28,84 Z', '#ffffff') + path('M24.500,46 H71.500 L68.600,72 H27.400 Z', '#8a5a2e') + path('M24.500,46 H35 L36.500,72 H27.400 Z', '#a9743f')
            + path('M48,51 C56,51 57,59 48,67 C39,59 40,51 48,51 Z', '#f1e3c8') + line('M49.500,52 C45,57 51,60 47,65', '#8a5a2e', 2) + path('M24,20 H72 L75,30 H21 Z', '#2f8f6b') + rect(18, 28, 60, 7, '#1f6b4f', 3.5) + rect(27, 21.5, 22, 3.6, '#6cc7a3', 1.8) + rect(56, 17, 9, 4, '#1f6b4f', 1.5))


def vitamins():
    return (path('M50,28 C50,16 60,9 72,9 C72,21 64,28 50,28 Z', '#4f9a3a') + path('M50,28 C54,20 61,14 72,9', stroke='#a6dc86', stroke_width=2.4) + line('M48,32 C48,26 46,22 42,18', '#6b4a22', 4.4)
            + circle(46, 58, 31, '#d9720f') + circle(46, 56.5, 30, '#f59a23') + path('M20,55 C21,40 31,31 44,29 C34,36 29,46 29,60 C29,68 31,74 34,79 C25,74 20,66 20,55 Z', '#ffc56a')
            + ''.join(circle(x, y, 1.3, '#c8650a') for x, y in ((46, 42), (58, 46), (66, 58), (53, 60), (42, 66), (60, 72), (48, 79)))
            + circle(71, 72, 18, '#1f6b4f') + circle(71, 71, 17, '#38b27c') + rect(68, 60, 6, 22, '#ffffff', 2) + rect(60, 68, 22, 6, '#ffffff', 2))


def oil_can():
    d, glow = fade((0, '#ffd27a'), (1, '#e07a12'))
    return (f'<defs>{d}</defs>' + line('M66,42 C80,40 82,28 88,14', '#8a5a14', 9) + line('M66,42 C80,40 82,28 88,14', '#e2b45a', 5) + line('M22,40 C6,42 6,74 22,76', '#8a5a14', 7) + line('M22,40 C8,43 8,72 22,75', '#e2b45a', 3)
            + rect(35, 12, 18, 9, '#8a5a14', 3) + rect(38, 19, 12, 9, '#c08a2a') + path('M26,34 C30,28 36,26 44,26 C52,26 58,28 62,34 L70,40 V82 C70,87 67,89 62,89 H26 C21,89 18,87 18,82 V40 Z', '#c08a2a') + path('M23,42 C27,34 32,30 38,29 V86 H27 C24,86 23,84 23,82 Z', '#f0cb78')
            + rect(18, 78, 52, 5, '#8a5a14') + circle(46, 58, 16, '#4a2e08') + circle(46, 58, 13.5, glow) + flame(46, 68, 20))


GOODS = (first_aid, sandwich, tablets, cup, vitamins, oil_can)


def good(draw):
    return picture(group(group(draw(), filter='url(#rim)'), transform='translate(5 5) scale(.896)'), 128, 128, (96, 96), RIM)


def sheet():
    """One picture for all: 8 x 3 fields of 128 for the items by their number, below 4 fields of 256 x 128 for the first weapons, then a row for the bag and one for the other weapons. (picture, width, height)"""
    out = ''.join(group(clothing(*item), transform=f'translate({k % 8 * 128} {k // 8 * 128})') for k, item in enumerate(items()))
    # The masks of the weapons are measured in their own field, so each one needs its own name.
    out += ''.join(group(weapon(name).replace('id="cut"', f'id="cut{k}"').replace('#cut)', f'#cut{k})'), transform=f'translate({k % 4 * 256} {384 + k // 4 * 256})') for k, name in enumerate(WEAPONS))
    out += ''.join(group(good(draw), transform=f'translate({k * 128} 512)') for k, draw in enumerate(GOODS))
    return picture(out, 1024, 1024), 1024, 1024
