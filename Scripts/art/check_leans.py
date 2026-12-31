"""Do turned parts lean the same way in both editions?   python Scripts/art/check_leans.py   (needs node, but no engine)

Most shapes are written twice, in meshes.py for the engine and in site/play/shapes.mjs for the browser, and the two count their angles differently (see xf in meshes.py).
A handrail with the wrong sign crosses the stairs instead of following them. This puts the parts of both next to each other and names those whose corners lie elsewhere."""
import json, math, os, subprocess, sys
from unittest.mock import MagicMock

HERE = os.path.dirname(os.path.abspath(__file__))
SHAPES = os.path.join(HERE, '..', '..', 'site', 'play', 'shapes.mjs')
READ = """
const {pathToFileURL} = await import('node:url'), S = await import(pathToFileURL(process.argv[1])), P = S.Model.prototype, out = {};
const note = (name, f) => { const old = P[name]; P[name] = function (...a) { (this.log ??= []).push(f(...a)); return old.apply(this, a); }; };
note('box', (size, at, color, of, rot = [0, 0, 0]) => ({kind: 'box', size, at, rot}));
note('cyl', (r, h, at, color, of, {top = r, rot = [0, 0, 0]} = {}) => ({kind: 'cyl', size: [r, top, h], at, rot}));
for (const [where, all] of [['', S.buildProps()], ['front ', S.buildTrims(false)], ['front in space ', S.buildTrims(true)]]) for (const [n, m] of Object.entries(all)) if (m.log) out[where + n] = m.log;
console.log(JSON.stringify(out));"""

sys.modules['unreal'] = MagicMock()
sys.path.insert(0, HERE)
import meshes

SAVED = {}


class Note(meshes.Model):
    """Writes down its boxes and cylinders instead of making them."""
    def __init__(self): self.parts, self.mesh = [], MagicMock(**{'get_triangle_count.return_value': 100})
    def add(self, *a, **k): return self
    def ball(self, *a, **k): return self
    def lathe(self, *a, **k): return self
    def loft(self, *a, **k): return self
    def save_far(self, *a): pass
    def save(self, name, *a, **k): SAVED[name] = self.parts; return MagicMock()

    def box(self, size, loc, color=0, finish=1, slot=0, bevel=0, rot=(0, 0, 0), fine=2):
        self.parts.append(dict(kind='box', size=list(size), at=list(loc), rot=list(rot))); return self

    def cyl(self, r, h, loc, color=0, finish=1, slot=0, rot=(0, 0, 0), top=None, steps=20):
        self.parts.append(dict(kind='cyl', size=[r, r if top is None else top, h], at=list(loc), rot=list(rot))); return self


def engine(v, turn):
    """FRotationMatrix; turn = (roll, pitch, yaw)."""
    (sr, sp, sy), (cr, cp, cy) = ([f(math.radians(q)) for q in turn] for f in (math.sin, math.cos))
    axes = (cp * cy, cp * sy, sp), (sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, -sr * cp), (-(cr * sp * cy + sr * sy), cy * sr - cr * sp * sy, cr * cp)
    return [sum(v[i] * axes[i][k] for i in range(3)) for k in range(3)]


def browser(v, turn):
    """spin() in shapes.mjs."""
    x, y, z = v
    (sx, sy, sz), (cx, cy, cz) = ([f(math.radians(q)) for q in turn] for f in (math.sin, math.cos))
    y, z = y * cx - z * sx, y * sx + z * cx
    x, z = x * cy - z * sy, x * sy + z * cy
    return [x * cz - y * sz, x * sz + y * cz, z]


def corners(part, turned):
    a, b, c = part['size']
    own = [(x * a / 2, y * b / 2, z * c / 2) for x in (-1, 1) for y in (-1, 1) for z in (-1, 1)] if part['kind'] == 'box' else [(0, 0, 0), (0, 0, c)]
    return [[p + q for p, q in zip(turned(v, part['rot']), part['at'])] for v in own]


def apart(a, b): return max(min(math.dist(p, q) for q in corners(b, browser)) for p in corners(a, engine))
def alike(a, b): return a['kind'] == b['kind'] and math.dist(a['at'], b['at']) < 2.5 and all(abs(p - q) < 1.2 + .02 * abs(p) for p, q in zip(a['size'], b['size']))


if __name__ == '__main__':
    other = json.loads(subprocess.run(['node', '--input-type=module', '-e', READ, os.path.abspath(SHAPES)], capture_output=True, text=True, encoding='utf-8', check=True).stdout)
    meshes.Model, meshes.far_shapes, meshes.add_buffers = Note, lambda *a: None, lambda *a, **k: None
    for make in (meshes.street, meshes.landmarks, meshes.beyond, meshes.roofs, meshes.trims, meshes.interior, meshes.bases, meshes.trucks, meshes.people_props): make()
    seen = wrong = alone = 0
    for name, parts in sorted(SAVED.items()):
        turned = [p for p in parts if any(p['rot'])]
        twin = max(other, key=lambda k: (sum(any(alike(p, q) for q in other[k]) for p in parts), -len(other[k])))
        if sum(any(alike(p, q) for q in other[twin]) for p in parts) < max(2, .3 * len(parts)): alone += len(turned); continue
        for p in turned:
            near = [q for q in other[twin] if alike(p, q)]
            if not near: alone += 1; continue
            seen += 1
            if (far := min(apart(p, q) for q in near)) > .3:
                wrong += 1; print(f'{name} and {twin}: {far:.1f} cm apart, {p["kind"]} {p["size"]} at {p["at"]}: {p["rot"]} here, {near[0]["rot"]} there')
    print(f'{len(SAVED)} shapes, {seen} turned parts in both editions, {wrong} of them lean differently; {alone} are only in one')
    sys.exit(bool(wrong))
