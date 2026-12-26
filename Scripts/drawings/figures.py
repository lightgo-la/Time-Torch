"""People, sleepers and machines as silhouettes. x, y is the ground between the feet, h the height."""
import random

from .pen import circle, flame, group, line, oval, path, rect


def limb(points, color, width):
    return line('M' + ' L'.join(f'{x:.1f},{y:.1f}' for x, y in points), color, width)


def carrier(x, y, h, color, torch=True, light=None):
    """Whoever carries the Time Torch, from behind, with a scarf in the wind. light: the colour of the edge towards the flame."""
    def body(c, d=0):
        leg = lambda s: path(f'M{d},-48 L{s * 9.6 + d},-48 C{s * 10.6 + d},-34 {s * 9.4 + d},-26 {s * 9.6 + d},-20 L{s * 10 + d},-3 L{s * 13.4 + d},-.4 H{s * 4.6 + d} C{s * 4.4 + d},-14 {s * 3.6 + d},-26 {s * 1.2 + d},-40 L{d},-42 Z', c)
        arm = lambda s: limb([(s * 11.6 + d, -75), (s * 16.6 + d, -60), (s * 15.4 + d, -46)], c, 5.8) + circle(s * 15.2 + d, -43.4, 2.9, c)
        return (leg(-1) + leg(1) + path(f'M{-12 + d},-79 C{-8 + d},-83 {8 + d},-83 {12 + d},-79 C{15.4 + d},-74 {13 + d},-64 {10.4 + d},-57 C{10 + d},-52 {11.6 + d},-48 {12.2 + d},-43 C{6 + d},-40.6 {-6 + d},-40.6 {-12.2 + d},-43 C{-11.6 + d},-48 {-10 + d},-52 {-10.4 + d},-57 C{-13 + d},-64 {-15.4 + d},-74 {-12 + d},-79 Z', c)
                + rect(-3.2 + d, -88, 6.4, 9, c) + path(f'M{-7 + d},-92 C{-7.6 + d},-102.6 {7.6 + d},-102.6 {7 + d},-92 C{7.4 + d},-88 {8.6 + d},-85 {6.4 + d},-82.4 C{3 + d},-84.4 {-3 + d},-84.4 {-6.4 + d},-82.4 C{-8.6 + d},-85 {-7.4 + d},-88 {-7 + d},-92 Z', c) + arm(-1)
                + (limb([(11.6 + d, -75.5), (22.4 + d, -76), (26 + d, -92)], c, 5.8) + circle(26.6 + d, -94, 3.1, c) if torch else arm(1)))
    out = (body(light, .8) if light else '') + path('M-5,-82 C-14,-86 -20,-78 -29,-81 C-27,-77 -25,-75 -30,-71 C-20,-69 -14,-76 -4,-78 Z', '#a8321f' if light else color) + body(color) + path('M-7,-83.6 C-3,-81 3,-81 7,-83.6 L7.6,-79.4 C3,-76.6 -3,-76.6 -7.6,-79.4 Z', '#c8402a' if light else color)
    if torch:
        out += line('M25.8,-88 L28.6,-108', '#6b4a2e' if light else color, 3.4) + line('M28,-105 L28.7,-110', '#c08a34', 5.2, cap='butt') + flame(28.8, -109, 24)
    return group(out, transform=f'translate({x} {y}) scale({h / 100:.3f})')


def asleep(x, y, h, color, seed, light=None):
    """Somebody who has fallen asleep on their feet: the head to one side, the arms to the front."""
    r = random.Random(seed)
    side, head, lean, stride = r.choice((-1, 1)), r.uniform(-7, 9), r.uniform(-3, 9), r.uniform(5, 11)
    up, up2, bent = r.uniform(-12, 5), r.uniform(-6, 12), r.uniform(-3, 5)

    def body(c, d=0):
        return (limb([(-3 + d, -45), (-4 - stride * .4 + d, -23), (-5 - stride + d, -2)], c, 8) + limb([(4 + d, -45), (8 + stride * .5 + d, -24), (5 + stride + d, -2)], c, 8) + oval(-3 - stride + d, -1.6, 5.6, 2.3, c) + oval(8 + stride + d, -1.6, 5.6, 2.3, c)
                + path(f'M{-10 + d},-77 C{-4 + d},-83 {8 + d},-82 {12 + d},-76 C{14 + d},-66 {10 + d},-58 {10 + d},-42 H{-9 + d} C{-9 + d},-58 {-13 + d},-68 {-10 + d},-77 Z', c)
                + limb([(1 + d, -80), (2 + head * .3 + d, -86)], c, 6) + oval(3 + head * .7 + d, -91.5, 6.8, 8, c, transform=f'rotate({head * 3:.0f} {3 + head * .7 + d:.1f} -88)')
                + limb([(9 + d, -74), (21 + d, -68 + up * .5), (34 + d, -70 + up), (38 + d, -67 + up)], c, 5.4) + limb([(4 + d, -73), (17 + d, -63 + up2 * .4 + bent), (30 + d, -62 + up2), (34 + d, -58 + up2)], c, 5.4))
    return group((body(light, 1) if light else '') + body(color), transform=f'translate({x} {y}) scale({side * h / 100:.3f} {h / 100:.3f}) rotate({lean:.1f})')


def machine(x, y, h, color, eye='#ff4a2c', light=None):
    """A guard machine from the front: broad shoulders, joints, one red band for eyes."""
    def body(c, d=0):
        return (''.join(limb([(s * 7 + d, -46), (s * 9 + d, -25)], c, 9) + limb([(s * 9 + d, -22), (s * 10 + d, -4)], c, 7.6) + rect(s * 10.5 - 6 + d, -5, 12, 5, c, 1.6)
                        + limb([(s * 19 + d, -74), (s * 23 + d, -59)], c, 7.4) + limb([(s * 23 + d, -56), (s * 21 + d, -41)], c, 6.2) + circle(s * 17.5 + d, -77, 6.4, c) for s in (-1, 1))
                + path(f'M{-17 + d},-80 H{17 + d} L{14 + d},-60 L{10 + d},-54 H{-10 + d} L{-14 + d},-60 Z', c, stroke=c, stroke_width=3, stroke_linejoin='round') + rect(-7 + d, -57, 14, 10, c) + rect(-11 + d, -50, 22, 8, c, 3) + rect(-3.5 + d, -86, 7, 7, c)
                + path(f'M{-6.6 + d},-97 C{-6 + d},-102 {6 + d},-102 {6.6 + d},-97 L{5.6 + d},-87 L{3 + d},-84 H{-3 + d} L{-5.6 + d},-87 Z', c))
    return group((body(light, .8) if light else '') + body(color) + rect(-5.4, -95.6, 10.8, 2.8, eye, 1.4), transform=f'translate({x} {y}) scale({h / 100:.3f})')
