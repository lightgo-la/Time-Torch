"""Small helpers for SVG drawings."""
import itertools

_ids = itertools.count()


def srgb(linear):
    """A colour as the game stores it, for a drawing."""
    return tuple(255 * (12.92 * c if c <= .0031308 else 1.055 * min(1, c) ** (1 / 2.4) - .055) for c in linear)


def hexa(c):
    return '#%02x%02x%02x' % tuple(max(0, min(255, round(v))) for v in c)


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def tones(linear):
    """Shade, colour, light and shine of a thing. Black things get enough light to be seen on a dark ground."""
    c = srgb(linear)
    if max(c) < 92:
        c = mix(tuple(v * 92 / max(c) for v in c), (74, 77, 88), .25)
    return hexa(mix(c, (8, 8, 20), .48)), hexa(c), hexa(mix(c, (255, 244, 226), .26)), hexa(mix(c, (255, 250, 240), .62))


def fade(*stops, x1=0, y1=0, x2=0, y2=1, radial=None):
    """(definition, 'url(#name)') of a gradient. stops: (place, colour[, opacity])."""
    name = f'g{next(_ids)}'
    inner = ''.join(f'<stop offset="{s[0]}" stop-color="{s[1]}"{f" stop-opacity=\"{s[2]}\"" if len(s) > 2 else ""}/>' for s in stops)
    if radial:
        cx, cy, r = radial
        return f'<radialGradient id="{name}" cx="{cx}" cy="{cy}" r="{r}">{inner}</radialGradient>', f'url(#{name})'
    return f'<linearGradient id="{name}" x1="{x1}" y1="{y1}" x2="{x2}" y2="{y2}">{inner}</linearGradient>', f'url(#{name})'


def path(d, fill='none', **more):
    return f'<path d="{d}" fill="{fill}"{attributes(more)}/>'


def attributes(more):
    return ''.join(f' {k.rstrip("_").replace("_", "-")}="{v}"' for k, v in more.items())


def line(d, color, width, **more):
    return path(d, stroke=color, stroke_width=width, stroke_linecap=more.pop('cap', 'round'), stroke_linejoin='round', **more)


def circle(x, y, r, fill='none', **more):
    return f'<circle cx="{x}" cy="{y}" r="{r}" fill="{fill}"{attributes(more)}/>'


def oval(x, y, rx, ry, fill='none', **more):
    return f'<ellipse cx="{x}" cy="{y}" rx="{rx}" ry="{ry}" fill="{fill}"{attributes(more)}/>'


def rect(x, y, w, h, fill='none', r=0, **more):
    return f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{fill}"{attributes(more)}/>'


def text(words, x, y, size, fill, weight=700, anchor='middle', space=0, **more):
    """Roboto. weight: 300, 400, 500, 700, 900 or 'cond' for the narrow bold one."""
    family, w = ('Narrow', 700) if weight == 'cond' else ('Roboto', weight)
    words = words.replace('&', '&amp;')
    return f'<text x="{x}" y="{y}" font-family="{family}" font-weight="{w}" font-size="{size}" fill="{fill}" text-anchor="{anchor}" letter-spacing="{space}"{attributes(more)}>{words}</text>'


def group(inner, **more):
    return f'<g{attributes(more)}>{inner}</g>'


def hourglass(x, y, h, frame, sand, glass='none', w=None):
    """The sign of the game: two bars and a glass. x, y is the middle."""
    w = w or h * .62
    a, b, t = w / 2, h / 2, h * .11
    g = w * .40
    neck = h * .035
    body = f'M{x - g},{y - b + t} H{x + g} C{x + g},{y - h * .16} {x + neck},{y - h * .10} {x + neck},{y} C{x + neck},{y + h * .10} {x + g},{y + h * .16} {x + g},{y + b - t} H{x - g} C{x - g},{y + h * .16} {x - neck},{y + h * .10} {x - neck},{y} C{x - neck},{y - h * .10} {x - g},{y - h * .16} {x - g},{y - b + t} Z'
    s = g * .72
    return (path(body, glass, stroke=frame, stroke_width=h * .045, stroke_linejoin='round')
            + path(f'M{x - s},{y - h * .20} H{x + s} C{x + s * .75},{y - h * .13} {x + neck * .6},{y - h * .08} {x},{y} C{x - neck * .6},{y - h * .08} {x - s * .75},{y - h * .13} {x - s},{y - h * .20} Z', sand)
            + line(f'M{x},{y} V{y + h * .3}', sand, h * .02)
            + path(f'M{x - g * .92},{y + b - t - h * .01} C{x - g * .6},{y + h * .24} {x - g * .25},{y + h * .19} {x},{y + h * .17} C{x + g * .25},{y + h * .19} {x + g * .6},{y + h * .24} {x + g * .92},{y + b - t - h * .01} Z', sand)
            + rect(x - a, y - b, w, t, frame, t * .3) + rect(x - a, y + b - t, w, t, frame, t * .3))


def flame(x, y, h, outer='#ff7a1c', middle='#ffb347', inner='#fff1c4'):
    """The flame of the torch; x, y is the foot."""
    def shape(s, lift):
        k, b = h * s, y - h * lift
        return f'M{x},{b} C{x - k * .42},{b} {x - k * .40},{b - k * .36} {x - k * .20},{b - k * .58} C{x - k * .16},{b - k * .44} {x - k * .10},{b - k * .40} {x - k * .06},{b - k * .46} C{x - k * .10},{b - k * .70} {x + k * .02},{b - k * .86} {x + k * .10},{b - k} C{x + k * .08},{b - k * .78} {x + k * .34},{b - k * .60} {x + k * .34},{b - k * .30} C{x + k * .34},{b - k * .10} {x + k * .18},{b} {x},{b} Z'
    return path(shape(1, 0), outer) + path(shape(.72, .03), middle) + path(shape(.42, .05), inner)


def picture(inner, w, h, box=None, defs=''):
    return f'<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {box[0] if box else w} {box[1] if box else h}"><defs>{defs}</defs>{inner}</svg>'
