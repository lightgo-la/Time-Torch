"""Original meshes of Time Torch, modelled in code with Geometry Script. Units: cm, X forward, Z up."""
import json
import math
import os
import random
import heads
import unreal

G = unreal
ROOT = '/Game/TT/Meshes'
PRIM, EDIT, NORM = G.GeometryScript_Primitives, G.GeometryScript_MeshEdits, G.GeometryScript_Normals
CENTER = G.GeometryScriptPrimitiveOriginMode.CENTER
BASE = G.GeometryScriptPrimitiveOriginMode.BASE
MAT = lambda n: unreal.load_asset(f'/Game/TT/Materials/{n}')
V = lambda x, y, z: unreal.Vector(x, y, z)

PAINTED, METAL, LAMP = 1.0, 0.5, 0.0


def xf(loc=(0, 0, 0), rot=(0, 0, 0), scale=(1, 1, 1)):
    """rot = (roll, pitch, yaw) in degrees: +pitch lifts +X and takes the top of what stands to -X, +roll takes it to +Y. In the browser edition the first angle has the other sign."""
    return unreal.Transform(V(*loc), unreal.Rotator(*rot), V(*scale))


class Model:
    """Collects parts. Every part has a material slot, a vertex colour and a finish (vertex alpha)."""

    def __init__(self):
        self.mesh = unreal.DynamicMesh()

    def _add(self, part, color, finish, slot, smooth_angle):
        opt, split = G.GeometryScriptCalculateNormalsOptions(), G.GeometryScriptSplitNormalsOptions()
        split.set_editor_property('split_by_opening_angle', True)
        split.set_editor_property('opening_angle_deg', smooth_angle)
        split.set_editor_property('split_by_face_group', False)
        NORM.compute_split_normals(part, split, opt)
        G.GeometryScript_VertexColors.set_mesh_constant_vertex_color(part, unreal.LinearColor(*color, finish), G.GeometryScriptColorFlags(), True)
        G.GeometryScript_Materials.enable_material_i_ds(part)
        if slot:
            G.GeometryScript_Materials.remap_material_i_ds(part, 0, slot)
        EDIT.append_mesh(self.mesh, part, xf())

    def add(self, build, color=(.5, .5, .5), finish=PAINTED, slot=0, smooth=35):
        part = unreal.DynamicMesh()
        build(part, G.GeometryScriptPrimitiveOptions())
        self._add(part, color, finish, slot, smooth)
        return self

    def box(self, size, loc, color=(.5, .5, .5), finish=PAINTED, slot=0, bevel=0.0, rot=(0, 0, 0), fine=2):
        def build(p, o):
            PRIM.append_box(p, o, xf(loc, rot), *size, origin=CENTER)
            if bevel:
                b = G.GeometryScriptMeshBevelOptions()
                b.set_editor_property('bevel_distance', bevel)
                b.set_editor_property('subdivisions', fine)
                G.GeometryScript_MeshModeling.apply_mesh_polygroup_bevel(p, b)
        return self.add(build, color, finish, slot, 50)

    def cyl(self, r, h, loc, color=(.5, .5, .5), finish=PAINTED, slot=0, rot=(0, 0, 0), top=None, steps=20):
        return self.add(lambda p, o: PRIM.append_cone(p, o, xf(loc, rot), r, r if top is None else max(top, .05), h, steps, 0, True, BASE), color, finish, slot)

    def ball(self, r, loc, color=(.5, .5, .5), finish=PAINTED, slot=0, scale=(1, 1, 1), steps=8):
        return self.add(lambda p, o: PRIM.append_sphere_box(p, o, xf(loc, (0, 0, 0), scale), r, steps, steps, steps, CENTER), color, finish, slot, 80)

    def lathe(self, profile, loc, color=(.5, .5, .5), finish=PAINTED, slot=0, wide=(1, 1), steps=28, smooth=40):
        """A profile of (radius, place on the way to the front, +Y) turned around that way; the left side of its way is the outside. wide: how far the ring reaches to the side and up."""
        verts, tris, last = [], [], len(profile) - 1
        for r, t in profile:
            for k in range(steps):
                a = 2 * math.pi * k / steps
                verts.append((loc[0] - r * math.cos(a) * wide[0], loc[1] + t, loc[2] + r * math.sin(a) * wide[1]))
        for i in range(last):
            for k in range(steps):
                a, b = i * steps + k, i * steps + (k + 1) % steps
                if profile[i][0] > .01: tris.append((a, a + steps, b))
                if profile[i + 1][0] > .01: tris.append((b, a + steps, b + steps))
        return self.add(lambda p, o: add_buffers(p, verts, tris), color, finish, slot, smooth)

    def loft(self, stations, color=(.5, .5, .5), finish=PAINTED, slot=0, n=28, power=4.0, cut=None, smooth=38):
        """Skins a car-body-like shape through stations (x, z_bottom, z_top, half_width[, half_width_at_top])."""
        verts, tris = [], []
        for st in stations:
            x, zb, zt, hw = st[:4]
            tw = st[4] if len(st) > 4 else hw
            for k in range(n):
                a = 2 * math.pi * (k + .5) / n
                c, s = math.cos(a), math.sin(a)
                cy = math.copysign(abs(c) ** (2 / power), c)
                cz = math.copysign(abs(s) ** (2 / power), s)
                w = hw + (tw - hw) * (cz * .5 + .5)
                verts.append((x, cy * w, (zb + zt) / 2 + cz * (zt - zb) / 2))
        m = len(stations)
        for i in range(m - 1):
            for k in range(n):
                a, b = i * n + k, i * n + (k + 1) % n
                c, d = a + n, b + n
                tris += [(a, c, b), (b, c, d)]   # Unreal is left-handed: clockwise seen from outside
        for i, flip in ((0, True), (m - 1, False)):
            x, zb, zt = stations[i][0], stations[i][1], stations[i][2]
            verts.append((x, 0, (zb + zt) / 2))
            for k in range(n):
                a, b = i * n + k, i * n + (k + 1) % n
                tris.append((len(verts) - 1, a, b) if flip else (len(verts) - 1, b, a))

        def build(p, o):
            add_buffers(p, verts, tris)
            for tool in cut or []:
                t = unreal.DynamicMesh()
                tool(t, G.GeometryScriptPrimitiveOptions())
                G.GeometryScript_MeshBooleans.apply_mesh_boolean(p, xf(), t, xf(), G.GeometryScriptBooleanOperation.SUBTRACT, G.GeometryScriptMeshBooleanOptions())
        return self.add(build, color, finish, slot, smooth)

    def save(self, name, materials=('M_Prop',), collision=False, nanite=False, hull=False):
        o = G.GeometryScriptCreateNewStaticMeshAssetOptions()
        o.set_editor_property('enable_recompute_normals', False)
        o.set_editor_property('enable_recompute_tangents', True)
        o.set_editor_property('enable_collision', collision)
        o.set_editor_property('enable_nanite', nanite)
        asset, _ = G.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(self.mesh, f'{ROOT}/{name}', o)
        if not asset:
            raise RuntimeError(f'could not create {name}')
        if collision:
            c = G.GeometryScriptCollisionFromMeshOptions()
            c.set_editor_property('method', getattr(G.GeometryScriptCollisionGenerationMethod, 'CONVEX_HULLS' if hull else 'ALIGNED_BOXES'))
            G.GeometryScript_Collision.set_static_mesh_collision_from_mesh(self.mesh, asset, c)
        slots = []
        for i, m in enumerate(materials):
            s = unreal.StaticMaterial()
            s.set_editor_property('material_interface', MAT(m))
            s.set_editor_property('material_slot_name', f'Slot{i}')
            slots.append(s)
        asset.set_editor_property('static_materials', slots)
        unreal.EditorAssetLibrary.save_loaded_asset(asset)
        unreal.log(f'TTART mesh {name}: {asset.get_num_triangles(0)} triangles')
        return asset

    def save_far(self, asset, lod):
        """Adds this model to a saved mesh as its simpler shape for far away."""
        o = G.GeometryScriptCopyMeshToAssetOptions()
        o.set_editor_property('enable_recompute_normals', False)
        o.set_editor_property('enable_recompute_tangents', True)
        to = G.GeometryScriptMeshWriteLOD()
        to.set_editor_property('lod_index', lod)
        G.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(self.mesh, asset, o, to)


def far_shapes(asset, models, sizes):
    """Simpler shapes, used when the thing covers less than this share of the screen."""
    for k, m in enumerate(models):
        m.save_far(asset, k + 1)
    tool = unreal.get_default_object(unreal.StaticMeshEditorSubsystem)   # without a window there is no other one
    if not tool.set_lod_screen_sizes(asset, [1.0, *sizes]):
        raise RuntimeError(f'{asset.get_name()}: could not set the distances of the far shapes')
    unreal.EditorAssetLibrary.save_loaded_asset(asset)
    count = [asset.get_num_triangles(k) for k in range(asset.get_num_lods())]
    if len(count) != len(models) + 1 or any(b * 2 > a for a, b in zip(count, count[1:])):
        raise RuntimeError(f'{asset.get_name()}: the far shapes are not simpler: {count}')
    unreal.log(f'TTART far shapes {asset.get_name()}: {count} triangles')


def add_buffers(p, verts, tris, normals=None, colors=None, uvs=None):
    b = G.GeometryScriptSimpleMeshBuffers()
    b.set_editor_property('vertices', [V(*v) for v in verts])
    b.set_editor_property('triangles', [unreal.IntVector(*t) for t in tris])
    b.set_editor_property('uv0', [unreal.Vector2D(*uv) for uv in uvs or [(v[0] * .01, v[2] * .01) for v in verts]])
    if normals:
        b.set_editor_property('normals', [V(*n) for n in normals])
    if colors:
        b.set_editor_property('vertex_colors', [unreal.LinearColor(*c) for c in colors])
    EDIT.append_buffers_to_mesh(p, b)


# ------------------------------------------------------------------------------------------- nature

def tree(name, seed, height, spread, blobs, leaves):
    """Thousands of small leaves near the player; far away fewer and larger ones. Most trees are far away."""
    asset = tree_shape(seed, height, spread, blobs, leaves).save(name, ('M_Prop', 'M_Leaf'))
    far_shapes(asset, [tree_shape(seed, height, spread, blobs, leaves // 5, 1.9, 4), tree_shape(seed, height, spread, blobs, leaves // 28, 3.6, 3)], (.2, .075))


def tree_shape(seed, height, spread, blobs, leaves, large=1.0, steps=5):
    """A tapered trunk with branches and a crown of leaves with crown-shaped normals."""
    rnd = random.Random(seed)
    m = Model()
    bark = (.085, .055, .035)
    m.cyl(17, height * .52, (0, 0, -10), bark, top=10, steps=12 if large == 1 else 6)
    centres = []
    for i in range(blobs):
        a = 2.4 * i + rnd.random()
        ring = 0 if i == 0 else spread * (.42 + .3 * rnd.random())
        z = height * (.80 if i == 0 else .56 + .26 * rnd.random())
        r = spread * (.62 if i == 0 else .42 + .16 * rnd.random())
        centres.append((math.cos(a) * ring, math.sin(a) * ring, z, r))
        if i:
            base = (0, 0, height * (.28 + .16 * rnd.random()))
            d = [centres[-1][k] - base[k] for k in range(3)]
            ln = math.sqrt(sum(q * q for q in d))
            pitch, yaw = math.degrees(math.acos(d[2] / ln)), math.degrees(math.atan2(d[1], d[0]))
            m.cyl(6.5, ln * .9, base, bark, rot=(0, -pitch, yaw), top=2, steps=7 if large == 1 else 3)
    crown = unreal.DynamicMesh()
    verts, tris, normals, colors = [], [], [], []
    for _ in range(leaves):
        cx, cy, cz, r = rnd.choice(centres)
        u, t = rnd.uniform(-1, 1), rnd.uniform(0, 2 * math.pi)
        s = math.sqrt(1 - u * u)
        n = (s * math.cos(t), s * math.sin(t), u)
        depth = rnd.random() ** .35
        p = (cx + n[0] * r * depth, cy + n[1] * r * depth, cz + n[2] * r * .8 * depth)
        if any((p[0] - c[0]) ** 2 + (p[1] - c[1]) ** 2 + ((p[2] - c[2]) / .8) ** 2 < (c[3] * .72) ** 2 for c in centres):
            continue   # hidden inside the crown
        size = rnd.uniform(13, 23) * large
        a = [rnd.gauss(0, 1) + n[k] * -.2 for k in range(3)]
        d = sum(a[k] * n[k] for k in range(3)) * .75
        a = [a[k] - d * n[k] for k in range(3)]
        la = math.sqrt(sum(q * q for q in a)) or 1
        a = [q / la for q in a]
        b = [n[1] * a[2] - n[2] * a[1], n[2] * a[0] - n[0] * a[2], n[0] * a[1] - n[1] * a[0]]
        k0 = len(verts)
        for fa, fb in ((-1, 0), (0, -.46), (1, 0), (0, .46)):
            verts.append(tuple(p[k] + (a[k] * fa + b[k] * fb) * size for k in range(3)))
            up = (n[0] * .85, n[1] * .85, n[2] * .85 + .35)
            lu = math.sqrt(sum(q * q for q in up))
            normals.append(tuple(q / lu for q in up))
            shade = min(1, max(0, .25 + .55 * depth * (.5 + .5 * n[2]) + rnd.uniform(0, .2)))
            colors.append((1, shade, 1, 1))
        tris += [(k0, k0 + 1, k0 + 2), (k0, k0 + 2, k0 + 3)]
    add_buffers(crown, verts, tris, normals, colors)
    G.GeometryScript_Materials.enable_material_i_ds(crown)
    G.GeometryScript_Materials.remap_material_i_ds(crown, 0, 1)
    EDIT.append_mesh(m.mesh, crown, xf())
    for c in centres:
        m.ball(c[3] * .74, (c[0], c[1], c[2]), (1, .12, 1), slot=1, scale=(1, 1, .8), steps=steps)
    return m


def grass_tuft():
    rnd = random.Random(5)
    verts, tris, normals, colors = [], [], [], []
    for _ in range(46):
        x, y, a = rnd.gauss(0, 17), rnd.gauss(0, 17), rnd.uniform(0, 6.283)
        h, w, lean = rnd.uniform(9, 21), rnd.uniform(.8, 1.4), rnd.uniform(2, 9)
        dx, dy = math.cos(a), math.sin(a)
        k = len(verts)
        verts += [(x - dy * w, y + dx * w, -1), (x + dy * w, y - dx * w, -1), (x + dx * lean, y + dy * lean, h)]
        normals += [(0, 0, 1)] * 3
        colors += [(1, .15, 1, 1), (1, .15, 1, 1), (1, .95, 1, 1)]
        tris.append((k, k + 1, k + 2))
    m = Model()
    add_buffers(m.mesh, verts, tris, normals, colors)
    m.save('SM_Grass', ('M_Bush',))


def hedge():
    """A 2 m piece of clipped hedge, 90 cm high."""
    far_shapes(hedge_shape(1500).save('SM_Hedge', ('M_Bush',)), [hedge_shape(300, 2.0, 0), hedge_shape(60, 4.0, 0)], (.09, .04))


def hedge_shape(leaves, large=1.0, bevel=8):
    rnd = random.Random(9)
    m = Model()
    m.box((196, 52, 80), (0, 0, 42), (1, .1, 1), bevel=bevel)
    verts, tris, normals, colors = [], [], [], []
    for _ in range(leaves):
        f = rnd.choice(('x', 'y', 'y', 'z', 'z'))
        s = rnd.choice((-1, 1))
        p = [rnd.uniform(-100, 100), rnd.uniform(-28, 28), rnd.uniform(2, 86)]
        n = [0, 0, 0]
        if f == 'x': p[0], n[0] = s * 99, s
        elif f == 'y': p[1], n[1] = s * 27, s
        else: p[2], n[2] = 84, 1
        a = [rnd.gauss(0, 1) for _ in range(3)]; b = [rnd.gauss(0, 1) for _ in range(3)]
        k = len(verts)
        for fa, fb in ((-4.5, 0), (0, -2.3), (4.5, 0), (0, 2.3)):
            verts.append(tuple(p[q] + (a[q] * fa + b[q] * fb) * .6 * large for q in range(3)))
            normals.append((n[0] * .8, n[1] * .8, n[2] * .8 + .5)); colors.append((1, rnd.uniform(.35, .95), 1, 1))
        tris += [(k, k + 1, k + 2), (k, k + 2, k + 3)]
    add_buffers(m.mesh, verts, tris, normals, colors)
    return m


# ------------------------------------------------------------------------------------------- the other maps (TTMapLogic.h)

BARK, LEAF = (.13, .085, .055), 1


def spun(v, rot):
    """v turned like the parts: rot = (roll, pitch, yaw) in degrees."""
    r = unreal.MathLibrary.greater_greater_vector_rotator(V(*v), unreal.Rotator(*rot))
    return (r.x, r.y, r.z)


def fringe(m, blades, slot=LEAF):
    """Thin leaves: (foot, tip, half width, normal, shade)."""
    verts, tris, normals, colors = [], [], [], []
    for a, b, wide, n, shade in blades:
        d = [b[k] - a[k] for k in range(3)]
        side = (d[1] * n[2] - d[2] * n[1], d[2] * n[0] - d[0] * n[2], d[0] * n[1] - d[1] * n[0])
        l = math.sqrt(sum(q * q for q in side)) or 1
        side = [q / l * wide for q in side]
        mid = [a[k] + d[k] * .4 for k in range(3)]
        k0 = len(verts)
        verts += [tuple(a), tuple(mid[k] - side[k] for k in range(3)), tuple(b), tuple(mid[k] + side[k] for k in range(3))]
        normals += [n] * 4
        colors += [(1, shade * .8, 1, 1), (1, shade, 1, 1), (1, min(1, shade * 1.25), 1, 1), (1, shade, 1, 1)]
        tris += [(k0, k0 + 1, k0 + 2), (k0, k0 + 2, k0 + 3)]
    part = unreal.DynamicMesh()
    add_buffers(part, verts, tris, normals, colors)
    G.GeometryScript_Materials.enable_material_i_ds(part)
    if slot:
        G.GeometryScript_Materials.remap_material_i_ds(part, 0, slot)
    EDIT.append_mesh(m.mesh, part, xf())


def unit(v):
    l = math.sqrt(sum(q * q for q in v)) or 1
    return tuple(q / l for q in v)


def pine_shape(seed, trunk, high, wide, floors, detail):
    """Floors of hanging branches, each covered with needles. detail: 2 near, 1 farther away, 0 far away."""
    rnd = random.Random(seed)
    m = Model()
    m.cyl(trunk * 1.3, high * .92, (0, 0, -8), BARK, top=2, steps=(4, 6, 10)[detail])
    n = (3, floors, floors + 3)[detail]
    blades = []
    for i in range(n):
        q = i / n
        r, z = wide * (1 - q * .84), 110 + (high - 150) * q
        h = (high - z) * (.62 if detail == 0 else .42) + 34
        a = i * 1.7
        m.cyl(r * (1 if detail == 0 else .74), h, (math.cos(a) * 4, math.sin(a) * 4, z), (1, .10 + .22 * q, 1), slot=LEAF, top=1 if i == n - 1 else r * .2, steps=(6, 9, 12)[detail])
        for b in range((0, 26, 74)[detail]):
            c = rnd.uniform(0, 6.283); up = rnd.random() ** 1.3
            foot, out = r * (.62 * (1 - up) + .12), r * (1.06 - .80 * up) * rnd.uniform(.86, 1.08)
            z0 = z + h * up * .8 + 12
            tip = (math.cos(c) * out, math.sin(c) * out, z0 - rnd.uniform(10, 34) * (1 - up * .5))
            blades.append(((math.cos(c) * foot, math.sin(c) * foot, z0 + 8), tip, rnd.uniform(9, 16) * (1.9 if detail == 1 else 1) * (.6 + .4 * (1 - q)), unit((math.cos(c) * .5, math.sin(c) * .5, .8)), .35 + .3 * q + rnd.uniform(0, .25)))
    if blades:
        fringe(m, blades)
    return m


def palm_shape(high, lean, fronds, turn, detail):
    m = Model()
    n = (3, 5, 9)[detail]
    at = lambda q: (lean * high * q * q, .04 * high * q * q, high * q)
    for i in range(n):
        a, b = at(i / n), at((i + 1) / n)
        d = [b[k] - a[k] for k in range(3)]
        l = math.sqrt(sum(q * q for q in d))
        pitch, yaw = math.degrees(math.acos(d[2] / l)), math.degrees(math.atan2(d[1], d[0]))
        shade = 1 if i % 2 else .82
        m.cyl(17 - 6 * i / n, l + 3, (a[0], a[1], a[2] - 3), tuple(c * shade for c in (.27, .20, .13)), rot=(0, -pitch, yaw), top=15 - 6 * (i + 1) / n, steps=(5, 7, 12)[detail])
    c = at(1)
    blades = []
    for i in range((7, fronds, fronds + 5)[detail]):
        yaw, tilt = math.radians(i / (7, fronds, fronds + 5)[detail] * 360 + turn), math.radians(42 - i % 3 * 20)
        p, steps = list(c), (3, 5, 9)[detail]
        for k in range(steps):
            q = k / steps
            d = (math.cos(yaw) * math.cos(tilt), math.sin(yaw) * math.cos(tilt), math.sin(tilt))
            step = 300 / steps
            e = [p[j] + d[j] * step for j in range(3)]
            side, up = (-math.sin(yaw), math.cos(yaw), 0), (-math.cos(yaw) * math.sin(tilt), -math.sin(yaw) * math.sin(tilt), math.cos(tilt))
            blades.append((p, [e[j] + d[j] * 4 for j in range(3)], 3.5 if detail else 16, up, .6))
            for s in (-1, 1):
                for t in range((1, 2, 3)[detail]):   # the leaflets hang to both sides
                    f = [p[j] + d[j] * step * t / (1, 2, 3)[detail] for j in range(3)]
                    long = (30 + 62 * math.sin(math.pi * min(1, q * .82 + .16))) * 1.1
                    tip = [f[j] + side[j] * s * long * .82 + d[j] * long * .55 - (0, 0, long * .38)[j] for j in range(3)]
                    blades.append((f, tip, (22, 10, 5.5)[detail], unit([up[j] + side[j] * s * .45 for j in range(3)]), .38 + .4 * q))
            p = e
            tilt -= math.radians(118 / steps)
    fringe(m, blades)
    if detail:
        for i in range(5):
            m.ball(12, (c[0] + math.cos(i * 1.3) * 18, c[1] + math.sin(i * 1.3) * 18, c[2] - 13), (.16, .10, .045), steps=5)
    return m


def cactus_shape(kind, detail):
    m = Model()
    green, steps = (1, .42, 1), (6, 10, 18)[detail]

    def limb(x, y, z, r, h):
        m.cyl(r, h, (x, y, z), green, slot=LEAF, steps=steps).ball(r, (x, y, z + h), green, slot=LEAF, steps=(2, 4, 7)[detail])
        for k in range((0, 0, 9)[detail]):   # ribs
            a = k / 9 * 6.283
            m.box((3.2, 3.2, h), (x + math.cos(a) * r, y + math.sin(a) * r, z + h / 2), (1, .72, 1), slot=LEAF, rot=(0, 0, math.degrees(a)))
    if kind == 1:
        limb(0, 0, -5, 27, 395)
        for s, z, out, up in ((1, 165, 82, 150), (-1, 220, 74, 108)):
            m.cyl(17, out, (0, 0, z), green, slot=LEAF, rot=(s * -90, 0, 0), steps=steps).ball(18, (0, s * out, z), green, slot=LEAF, steps=(2, 4, 6)[detail])
            limb(0, s * out, z, 17, up)
    else:
        for x, y, r, h in ((0, 0, 44, 62), (66, 22, 30, 40), (-30, 62, 26, 34), (-58, -34, 34, 46)):
            m.ball(1, (x, y, h * .8), green, slot=LEAF, scale=(r, r, h), steps=(2, 5, 9)[detail])
            for k in range((0, 0, 11)[detail]):
                a = k / 11 * 6.283
                m.ball(1, (x + math.cos(a) * r * .55, y + math.sin(a) * r * .55, h * .8), (1, .7, 1), slot=LEAF, scale=(r * .5, r * .5, h * .93), steps=4)
        for i in range(5 if detail else 0):
            m.ball(6, (math.cos(i * 1.3) * 15, math.sin(i * 1.3) * 15, 112), (.75, .16, .28), steps=4)
    return m


def bare_shape(seed, color, tall, detail):
    rnd = random.Random(seed)
    m = Model()

    def branch(p, long, thick, tilt, turn, left):
        d = spun((0, 0, 1), (0, -tilt, turn))
        m.cyl(thick, long, p, color, top=thick * .62, rot=(0, -tilt, turn), steps=(3, 4, 9)[detail] if left > 1 else (3, 3, 5)[detail])
        e = tuple(p[k] + d[k] * long * .97 for k in range(3))
        n = 4 if left > 2 else 3
        for i in range(n if left else 0):
            branch(e, long * rnd.uniform(.60, .76), thick * .58, min(98, tilt + rnd.uniform(16, 42)), turn + i / n * 360 + rnd.uniform(0, 70), left - 1)
    branch((0, 0, -5), tall, 17, 3, 40, (2, 3, 4)[detail])
    return m


def more_trees():
    """Pines, palms, cacti and bare trees."""
    makers = {'SM_Pine1': lambda d: pine_shape(3, 11, 760, 185, 6, d), 'SM_Pine2': lambda d: pine_shape(8, 10, 960, 150, 8, d),
              'SM_Palm1': lambda d: palm_shape(640, .10, 11, 0, d), 'SM_Palm2': lambda d: palm_shape(500, -.17, 9, 13, d),
              'SM_Cactus1': lambda d: cactus_shape(1, d), 'SM_Cactus2': lambda d: cactus_shape(2, d),
              'SM_Bare1': lambda d: bare_shape(3, (.13, .115, .105), 215, d), 'SM_Bare2': lambda d: bare_shape(8, (.17, .15, .135), 265, d)}
    for name, make in makers.items():
        far_shapes(make(2).save(name, ('M_Prop', 'M_Leaf')), [make(1), make(0)], (.2, .075))


def horizon():
    """What stands on the horizon, 1 m high and with a radius of 1 m; the game makes it big. Rock, snow and fire by the height."""
    wave = lambda a, z, seed: math.sin(a * 3 + seed) * .5 + math.sin(a * 7 + z * 9 + seed * 2.3) * .3 + math.sin(a * 13 - z * 14 + seed * 4.1) * .2

    def make(name, sides, rings, shape, paint, smooth=False):
        P = []
        for i in range(rings + 1):
            for k in range(sides):
                r, z = shape(i / rings, k / sides * 2 * math.pi)
                a = k / sides * 2 * math.pi
                P.append((math.cos(a) * r * 100, math.sin(a) * r * 100, z * 100))
        verts, tris, normals, colors = [], [], [], []
        for i in range(rings):
            for k in range(sides):
                a, b, c, d = i * sides + k, i * sides + (k + 1) % sides, (i + 1) * sides + k, (i + 1) * sides + (k + 1) % sides
                for t in ((a, c, b), (b, c, d)):
                    p, q, r = (P[x] for x in t)
                    u, v = [q[j] - p[j] for j in range(3)], [r[j] - p[j] for j in range(3)]
                    n = (v[1] * u[2] - v[2] * u[1], v[2] * u[0] - v[0] * u[2], v[0] * u[1] - v[1] * u[0])
                    if math.sqrt(sum(x * x for x in n)) < 1e-3:
                        continue
                    n = unit(n)
                    if n[2] < 0: n = tuple(-x for x in n)
                    color = paint((p[2] + q[2] + r[2]) / 300, n, i * 31 + k)
                    k0 = len(verts)
                    verts += [p, q, r]; normals += [n] * 3; colors += [color if len(color) == 4 else (*color, 1)] * 3
                    tris.append((k0, k0 + 1, k0 + 2))
        if smooth: # the same normal for all corners at one place
            total = {}
            for v, n in zip(verts, normals):
                k = tuple(round(x, 2) for x in v)
                total[k] = tuple(x + y for x, y in zip(total.get(k, (0, 0, 0)), n))
            normals = [unit(total[tuple(round(x, 2) for x in v)]) for v in verts]
        m = Model()
        add_buffers(m.mesh, verts, tris, normals, colors)
        m.save(name, ('M_Far',))

    tone = lambda c, k: tuple(v * (.88 + (k * 37 % 11) / 45) for v in c)

    def value(x, y, seed):
        """Smooth noise from -1 to 1."""
        i, j = math.floor(x), math.floor(y)
        u, v = (t * t * (3 - 2 * t) for t in (x - i, y - j))
        at = lambda p, q: math.modf(abs(math.sin((i + p) * 127.1 + (j + q) * 311.7 + seed * 74.7) * 43758.5453))[0]
        return 2 * ((at(0, 0) * (1 - u) + at(1, 0) * u) * (1 - v) + (at(0, 1) * (1 - u) + at(1, 1) * u) * v) - 1

    def ridges(x, y, seed):
        """Sharp crests with valleys between them, 0 to 1."""
        total, share, of = 0, .5, 0
        for k in range(4):
            total += share * (1 - abs(value(x, y, seed + k))) ** 2
            of += share
            x, y, share = x * 2.1 + 3.7, y * 2.1 - 1.9, share * .5
        return total / of

    for k, seed in enumerate((1, 5)):
        def peak(t, a, seed=seed):
            r = 1 - t
            x, y = math.cos(a) * r, math.sin(a) * r
            return r, max(0, .78 * t ** 1.5 + min(1, 3 * r) * .42 * t * (ridges(x * 2.2, y * 2.2, seed) - .32) + .22 * t ** 6)
        make(f'SM_Peak{k + 1}', 84, 30, peak, lambda z, n, q: tone((.82, .85, .9), q) if z > .22 + .05 * math.sin(q) and n[2] > .42 - z * .25 else tone((.20, .21, .24), q))
    def hill(t, a):
        r = math.cos(t * math.pi / 2) * (1 + .07 * math.sin(a * 3 + 4) + .04 * math.sin(a * 5 + 1))
        x, y = math.cos(a) * r, math.sin(a) * r
        return r, math.sin(t * math.pi / 2) ** 1.6 * (.86 + .22 * value(x * 1.7, y * 1.7, 3) + .10 * value(x * 4.1, y * 4.1, 8))
    make('SM_Hill', 60, 18, hill, lambda z, n, q: (.27, .27, .27), smooth=True)
    def bowl(x, y, w):
        d = math.hypot(x, y) / w
        return 0 if d > 1.5 else (1.5 - d) * .16 if d > 1 else d * d * .34 - .26

    def crater(t, a):
        """A hill on the Moon: old, round, with craters in it."""
        r = 1 - t
        x, y = math.cos(a) * r, math.sin(a) * r
        return r, max(0, math.sin(t * math.pi / 2) ** 1.4 * .86 + .12 * value(x * 2.6, y * 2.6, 5) * min(1, 4 * r + .2) + .03 * value(x * 7.1, y * 7.1, 9) * min(1, 6 * r)
                      + bowl(x - .35, y - .2, .26) + bowl(x + .3, y - .42, .18) + bowl(x + .1, y + .45, .30) + .5 * bowl(x + .55, y + .1, .12) + .5 * bowl(x - .5, y + .4, .10)) * min(1, t * 9)
    make('SM_Crater', 84, 26, crater, lambda z, n, q: (.27, .27, .27), smooth=True)
    make('SM_Mesa', 34, 12, lambda t, a: (1.25 - t * .9 + .08 * wave(a, 0, 3), t * .8) if t < .45 else (.80 - t * .1 + .08 * wave(a, 0, 3), .36 + (t - .45) * 1.42) if t < .9 else ((1 - t) * 7, 1),
         lambda z, n, q: tone((.44, .20, .10) if int(z * 9) % 2 else (.52, .29, .15), q))
    make('SM_Volcano', 48, 18, lambda t, a: (.10 * (1 - t) / .08, .93) if t > .92 else (.12 + .88 * (1 - t / .92) ** 1.7 * (1 + .07 * wave(a, t, 6)), t / .92 * (1 + .03 * wave(a, t, 1))),
         lambda z, n, q: (1, .24, .04, 0) if z > .9 and n[2] > .95 else (1, .20, .03, 0) if q % 31 in (5, 17) and z > .35 else tone((.085, .078, .078), q))


def landmarks():
    """Bodies of TTMap::Parts, 1 m in every direction with the middle at 0 (cone and pyramid stand on it); a container and a bollard in their real size."""
    white = (1, 1, 1)
    Model().cyl(50, 100, (0, 0, -50), white, steps=40).save('SM_Round', ('M_Part',), collision=True, hull=True)
    Model().cyl(50, 100, (0, 0, 0), white, top=.4, steps=40).save('SM_Cone', ('M_Part',), collision=True, hull=True)
    m = Model()
    corners = [(-50, -50, 0), (50, -50, 0), (50, 50, 0), (-50, 50, 0)]
    m.add(lambda p, o: add_buffers(p, corners + [(0, 0, 100)], [(1, 0, 4), (2, 1, 4), (3, 2, 4), (0, 3, 4), (0, 1, 2), (0, 2, 3)]), white, smooth=10)
    m.save('SM_Pyramid', ('M_Part',), collision=True, hull=True)
    rings, steps = 12, 40                                    # the upper half of a ball
    verts = [(math.cos(k / steps * 2 * math.pi) * 50 * math.cos(i / rings * math.pi / 2), math.sin(k / steps * 2 * math.pi) * 50 * math.cos(i / rings * math.pi / 2), 100 * math.sin(i / rings * math.pi / 2)) for i in range(rings) for k in range(steps)] + [(0, 0, 100), (0, 0, 0)]
    tris = [t for i in range(rings - 1) for k in range(steps) for a, b in ((i * steps + k, i * steps + (k + 1) % steps),) for t in ((a, a + steps, b), (b, a + steps, b + steps))]
    top = (rings - 1) * steps
    tris += [(top + k, rings * steps, top + (k + 1) % steps) for k in range(steps)] + [((k + 1) % steps, rings * steps + 1, k) for k in range(steps)]
    m = Model()
    m.add(lambda p, o: add_buffers(p, verts, tris), white, smooth=30)
    m.save('SM_Dome', ('M_Part',), collision=True, hull=True)
    m = Model()                                             # 606 x 244 x 259, the middle at 0
    m.box((598, 232, 250), (0, 0, 0), (.62, .62, .62))
    for s in (-1, 1):
        for k in range(26): m.box((11.5, 7, 226), (-287 + k * 22.9, s * 117.5, 0), white, bevel=2)
        for z in (-1, 1):
            m.box((606, 12, 13), (0, s * 116, z * 123), (.85, .85, .85)); m.box((12, 244, 13), (s * 297, 0, z * 123), (.85, .85, .85))
        for y in (-1, 1): m.box((13, 13, 259), (s * 296.5, y * 115.5, 0), (.9, .9, .9))
    for k in range(11): m.box((560, 11, 5), (0, -105 + k * 21, 126), white)
    for s in (-1, 1): m.box((6, 108, 232), (299, s * 56, 0), white, bevel=1.5)
    for y in (-88, -28, 28, 88): m.cyl(2.2, 226, (304, y, -113), (1.5, 1.5, 1.5), steps=8)
    m.save('SM_Container', ('M_Part',), collision=False)
    m = Model()
    m.cyl(11, 92, (0, 0, 0), (.035, .038, .042), METAL, steps=20).cyl(11.6, 7, (0, 0, 76), (.75, .56, .2), steps=20).ball(11, (0, 0, 92), (.035, .038, .042), METAL, scale=(1, 1, .5), steps=6)
    m.save('SM_StreetPost')

    # Along a canal: posts with a ball, a handrail and three bars; 4.2 m long, the water is on the side of +Y. A lifebuoy hangs at the middle post.
    m = Model().cyl(3, 420, (-210, 0, 96), DARK, METAL, rot=(0, -90, 0), steps=12)
    for z in (24, 48, 72): m.cyl(1.4, 412, (-206, 0, z), DARK, METAL, rot=(0, -90, 0), steps=8)
    for x in (-206, 0, 206): m.box((8, 8, 98), (x, 0, 49), DARK, METAL, bevel=1).box((15, 15, 4), (x, 0, 2), DARK, METAL, bevel=1).ball(5.5, (x, 0, 103), (.62, .44, .16), METAL, steps=5)
    for k in range(14):
        a = k / 14 * 2 * math.pi
        m.box((15.5, 6, 8), (math.sin(a) * 27, -8, 56 + math.cos(a) * 27), (.85, .85, .82) if k % 7 < 2 else (.72, .09, .03), rot=(0, -math.degrees(a), 0), bevel=2)
    m.save('SM_QuayRail')


def stone(m, r, at, seed, sides, rings):
    """A boulder: a ball that has lost pieces along flat cracks, with hard edges between its sides; the same as in site/play/shapes.mjs, with more sides close by."""
    cuts = []
    for k in range(9):
        a, z = seed * 1.9 + k * 2.4, math.sin(seed * 3.1 + k * 1.7) * .75 + .15
        q = math.sqrt(max(0, 1 - min(1, z * z)))
        cuts.append((math.cos(a) * q, math.sin(a) * q, z, .70 + .16 * abs(math.sin(seed + k * 5.3))))
    P = []
    for i in range(rings + 1):
        for k in range(sides):
            t, a = i / rings * math.pi, (k + (i % 2) * .5) / sides * 2 * math.pi
            u = (math.sin(t) * math.cos(a), math.sin(t) * math.sin(a), -math.cos(t))
            f = 1
            for x, y, z, d in cuts:
                q = u[0] * x + u[1] * y + u[2] * z
                if q > 0: f = min(f, d / q)
            f *= 1 + .05 * math.sin(u[0] * 9 + seed) * math.sin(u[1] * 8 - seed * 2 + u[2] * 7) + (.02 * math.sin(u[0] * 31 + seed) * math.sin(u[1] * 29 + u[2] * 23) if sides > 13 else 0)
            P.append(tuple(u[j] * r[j] * f * 1.12 + at[j] for j in range(3)))
    verts, tris, normals, colors = [], [], [], []
    for i in range(rings):
        for k in range(sides):
            a, b, c, d = i * sides + k, i * sides + (k + 1) % sides, (i + 1) * sides + k, (i + 1) * sides + (k + 1) % sides
            for t in ((a, c, b), (b, c, d)):
                p, q, s = (P[x] for x in t)
                u, v = [q[j] - p[j] for j in range(3)], [s[j] - p[j] for j in range(3)]
                n = (v[1] * u[2] - v[2] * u[1], v[2] * u[0] - v[0] * u[2], v[0] * u[1] - v[1] * u[0])
                if math.sqrt(sum(x * x for x in n)) < 1e-3: continue
                n = unit(n)
                if sum(n[j] * (p[j] - at[j]) for j in range(3)) < 0: n = tuple(-x for x in n)
                tone, k0 = .42 * (.90 + .16 * abs(math.sin(i * 7.1 + k * 3.3 + seed))), len(verts)
                verts += [p, q, s]; normals += [n] * 3; colors += [(tone, tone, tone, 1)] * 3
                tris.append((k0, k0 + 1, k0 + 2))
    add_buffers(m.mesh, verts, tris, normals, colors)
    return m


def pod_shape(kind, detail):
    """A plant under its own glass on a foot of metal. detail: 2 close by, 0 far away."""
    white, soil, R, foot, steps = (.62, .63, .65), (.10, .07, .05), 44, 74, (8, 16, 28)[detail]
    m = Model().cyl(40, 14, (0, 0, 0), (.10, .10, .11), top=36, steps=steps).cyl(22, foot - 26, (0, 0, 14), white, METAL, steps=steps).cyl(24, 20, (0, 0, foot - 20), white, METAL, top=46, steps=steps)
    m.cyl(47, 9, (0, 0, foot), white, METAL, steps=steps).cyl(40, 5, (0, 0, foot + 7), soil, steps=steps)
    if detail:
        for i in range(6):
            a = i * 60
            for q in range(5):
                t0, t1 = math.radians(q * 18), math.radians(q * 18 + 18)
                p, u = (math.cos(t0) * R, math.sin(t0) * R * 1.55), (math.cos(t1) * R, math.sin(t1) * R * 1.55)
                tilt, at = math.degrees(math.atan2(u[1] - p[1], u[0] - p[0])), (p[0] + u[0]) / 2
                m.box((math.hypot(u[0] - p[0], u[1] - p[1]) + 1, 2.2, 2.2), (at * math.cos(math.radians(a)), at * math.sin(math.radians(a)), (p[1] + u[1]) / 2 + foot + 9), white, METAL, rot=(0, tilt, a))
        for i in range(12):
            a = math.radians(i * 30 + 15)
            m.box((R * .5, 1.8, 1.8), (R * .773 * math.cos(a), R * .773 * math.sin(a), foot + 9 + R * .93), white, METAL, rot=(0, 0, i * 30 + 105))
    m.cyl(9, 7, (0, 0, foot + 9 + R * 1.55 - 4), white, METAL, steps=steps).cyl(7, 1.5, (0, 0, foot + 9 + R * 1.55 - 6), (1, .86, .60), LAMP, steps=8)
    leaves = lambda r, at, shade: m.ball(1, at, (1, shade, 1), slot=1, scale=r, steps=(2, 4, 6)[detail])
    if kind:   # a small tree with fruit
        m.cyl(3.4, 26, (0, 0, foot + 10), (.16, .10, .06), top=2.4, steps=6)
        for i in range((1, 5, 9)[detail]):
            a = i * 2.4
            leaves((15, 15, 12) if i else (21, 21, 17), (math.cos(a) * (13 if i else 0), math.sin(a) * (13 if i else 0), foot + 44 + (i * 5 % 9 - 4 if i else 0)), .35 + .1 * (i % 5))
        if detail:
            for i in range((0, 5, 9)[detail]): m.ball(3.2, (math.cos(i * 2.4) * 24, math.sin(i * 2.4) * 24, foot + 34 + i * 3 % 14), (.72, .20, .04), steps=4)
    else:      # salad and herbs
        n = (4, 13, 19)[detail]
        for i in range(n):
            a, r = i * 2.4, 5 + 24 * math.sqrt(i / n)
            leaves((8.5, 8.5, 13 - r * .16), (math.cos(a) * r, math.sin(a) * r, foot + 18), .2 + .15 * (i % 5))
    if detail:   # the glass
        verts, tris, rings = [], [], (0, 4, 8)[detail]
        for i in range(rings + 1):
            t = i / rings * math.pi / 2
            for k in range(steps): verts.append((math.cos(k / steps * 2 * math.pi) * 43 * math.cos(t), math.sin(k / steps * 2 * math.pi) * 43 * math.cos(t), foot + 9 + 66 * math.sin(t)))
        for i in range(rings):
            for k in range(steps):
                a, b = i * steps + k, i * steps + (k + 1) % steps
                tris.append((a, a + steps, b))
                if i < rings - 1: tris.append((b, a + steps, b + steps))
        m.add(lambda p, o: add_buffers(p, verts, tris), (1, 1, 1), slot=2, smooth=80)
    return m


def beyond():
    """What stands in the streets and parks of the Moon and of Mars instead of trees, hedges and planters."""
    for k in (0, 1):
        far_shapes(pod_shape(k, 2).save(f'SM_Pod{k + 1}', ('M_Prop', 'M_Leaf', 'M_Visor')), [pod_shape(k, 1), pod_shape(k, 0)], (.16, .05))
    rocks = {'SM_Rock1': [((82, 68, 62), (0, 0, 34), 2), ((30, 26, 24), (86, 40, 12), 5), ((16, 18, 13), (-60, 74, 6), 9)],
             'SM_Rock2': [((62, 74, 78), (6, 0, 42), 7), ((44, 38, 34), (-62, -46, 20), 11), ((20, 17, 15), (58, -66, 8), 3), ((13, 12, 9), (-20, 84, 4), 1)]}
    for name, parts in rocks.items():
        def make(sides, rings):
            m = Model()
            for part in parts[:9 if sides > 9 else 2]: stone(m, *part, sides, rings)
            return m
        far_shapes(make(26, 16).save(name, ('M_Stone',)), [make(13, 8), make(7, 4)], (.2, .06))
    def row(sides, rings):
        m = Model()
        for i in range(7):
            h = 17 + (i * 7) % 5 * 5
            stone(m, (17 + i * 3 % 4 * 2, 15 + i % 3 * 3, h), (-84 + i * 28, math.sin(i * 2.1) * 6, h * .55), i * 3 + 1, sides, rings)
        return m
    far_shapes(row(13, 8).save('SM_Stones', ('M_Stone',)), [row(7, 4)], (.08,))
    white = (.62, .63, .65)
    m = Model().box((190, 190, 46), (0, 0, 23), white, METAL, bevel=5).box((170, 170, 6), (0, 0, 46), (.10, .07, .05))
    for i in range(25):
        m.ball(1, ((i % 5 - 2) * 32, (i // 5 - 2) * 32, 58), (1, .2 + .12 * (i * 5 % 7), 1), slot=1, scale=(15, 15, 15 + i * 7 % 5 * 4), steps=5)
        if i % 6 == 2: m.ball(4, ((i % 5 - 2) * 32 + 4, (i // 5 - 2) * 32 - 5, 74 + i * 7 % 5 * 4), (.62, .10, .32), steps=4).ball(3.4, ((i % 5 - 2) * 32 - 7, (i // 5 - 2) * 32 + 4, 71 + i * 7 % 5 * 4), (.72, .20, .34), steps=4)
    for s in (-1, 1):
        for q in (-1, 0, 1): m.box((3, 116, 3), (q * 92, s * 47, 82), white, METAL, rot=(s * 38, 0, 0))
        m.box((188, 3, 3), (0, s * 93, 47), white, METAL)
        verts = [(-92, s * 93, 47), (92, s * 93, 47), (92, s * 1, 118), (-92, s * 1, 118)]
        m.add(lambda p, o, v=verts, s=s: add_buffers(p, v, [(0, 2, 1), (0, 3, 2)] if s < 0 else [(0, 1, 2), (0, 2, 3)]), (1, 1, 1), slot=2)
    m.box((190, 4, 4), (0, 0, 118), white, METAL)
    m.save('SM_GlassBed', ('M_Prop', 'M_Leaf', 'M_Visor'))


def weather():
    """Quads that M_Weather moves. The place in a box of 10 m in every direction and the colour are random numbers, the corners of a quad lie 1 cm from its middle."""
    rnd = random.Random(12)
    verts, tris, colors, uvs = [], [], [], []
    for _ in range(9000):
        x, y, z = (rnd.uniform(-1000, 1000) for _ in range(3))
        k, d = len(verts), rnd.random()
        for u, v in ((0, 0), (1, 0), (1, 1), (0, 1)):
            verts.append((x + u * 2 - 1, y + v * 2 - 1, z)); uvs.append((u, v)); colors.append((d, d, d, 1))
        tris += [(k, k + 2, k + 1), (k, k + 3, k + 2)]
    m = Model()
    add_buffers(m.mesh, verts, tris, [(0, 0, 1)] * len(verts), colors, uvs)
    m.save('SM_Weather', ('M_Weather',))


# ------------------------------------------------------------------------------------------- street

STEEL, DARK, WARM = (.42, .43, .45), (.035, .038, .042), (1, .78, .5)


def street():
    m = Model()                                             # street lamp, arm along +X
    m.cyl(15, 10, (0, 0, 0), DARK, METAL).cyl(8, 60, (0, 0, 8), DARK, METAL, top=6).cyl(5.5, 700, (0, 0, 60), DARK, METAL, top=4)
    m.box((190, 7, 6), (88, 0, 757), DARK, METAL, bevel=2, rot=(0, 4, 0)).box((74, 24, 8), (176, 0, 763), DARK, METAL, bevel=3)
    m.box((60, 17, 2), (178, 0, 758), WARM, LAMP)
    m.save('SM_Lamp')

    m = Model()                                             # bench, seat faces +X
    for i in range(5): m.box((8.5, 180, 4), (-18 + i * 10, 0, 45), (.32, .17, .075), bevel=1)
    for i in range(3): m.box((4, 180, 9), (-27 - i * 3, 0, 58 + i * 12), (.32, .17, .075), bevel=1, rot=(0, 14, 0))
    for y in (-72, 72): m.box((46, 5, 4), (0, y, 41), DARK, METAL).box((5, 5, 41), (18, y, 20), DARK, METAL).box((5, 5, 90), (-26, y, 43), DARK, METAL, rot=(0, 8, 0))
    m.save('SM_Bench')

    m = Model().cyl(26, 78, (0, 0, 4), (.05, .12, .075), METAL, top=29).cyl(31, 7, (0, 0, 82), DARK, METAL).cyl(20, 2, (0, 0, 89), (.01, .01, .01)).cyl(22, 5, (0, 0, 0), DARK, METAL)
    for i in range(12):
        a = i * math.pi / 6
        m.box((2, 3, 70), (math.cos(a) * 28, math.sin(a) * 28, 43), (.07, .16, .10), METAL, rot=(0, 0, math.degrees(a)))
    m.save('SM_Bin')

    red = (.55, .035, .025)
    m = Model().cyl(15, 6, (0, 0, 0), red).cyl(11, 52, (0, 0, 5), red).cyl(14, 4, (0, 0, 56), red).ball(11, (0, 0, 60), red)
    m.cyl(6, 40, (0, -20, 40), red, rot=(90, 0, 0)).cyl(7.5, 19, (0, 0, 38), STEEL, METAL, rot=(0, -90, 0)).cyl(4, 6, (0, 0, 70), STEEL, METAL, steps=6)
    m.save('SM_Hydrant')

    m = Model().box((150, 150, 46), (0, 0, 23), (.33, .32, .30), bevel=5).box((128, 128, 4), (0, 0, 45), (.05, .035, .025))
    m.save('SM_Planter')

    m = Model().box((200, 120, 110), (0, 0, 62), (.40, .41, .42), METAL, bevel=3)                 # roof unit
    for x in (-48, 48): m.cyl(42, 8, (x, 0, 116), DARK, METAL).cyl(36, 3, (x, 0, 123), (.12, .12, .13), METAL)
    for i in range(7): m.box((190, 3, 5), (0, -61, 25 + i * 12), (.18, .18, .19), METAL, rot=(-25, 0, 0))
    m.save('SM_RoofUnit')

    m = Model().cyl(130, 250, (0, 0, 150), (.20, .115, .06)).cyl(140, 80, (0, 0, 400), (.10, .10, .10), METAL, top=8)
    for z in (180, 260, 350): m.cyl(133, 6, (0, 0, z), DARK, METAL)
    for x in (-80, 80):
        for y in (-80, 80): m.box((12, 12, 152), (x, y, 76), DARK, METAL)
    m.save('SM_WaterTank')

    m = Model().cyl(9, 100, (0, 0, 0), (.75, .48, .04), top=9).ball(9, (0, 0, 100), (.75, .48, .04)).cyl(9.5, 14, (0, 0, 66), (.02, .02, .02)).cyl(13, 4, (0, 0, 0), DARK, METAL)
    m.save('SM_Bollard', collision=True)

    m = Model().cyl(13, 12, (0, 0, 0), DARK, METAL).cyl(7.5, 590, (0, 0, 10), DARK, METAL, top=6)    # traffic light: lamps face +X, arm along +Y
    m.box((7, 350, 7), (0, 172, 585), DARK, METAL, bevel=2)
    for y, z in ((330, 560), (0, 330)):
        x = 0 if y else 12
        m.box((20, 34, 96), (x, y, z), (.03, .03, .032), bevel=3).box((3, 48, 110), (x - 9, y, z), (.015, .015, .016), bevel=1)
        for k, color in enumerate(((1, .03, .01), (1, .5, .02), (.05, 1, .35))):
            m.cyl(11, 3, (x + 9, y, z + 30 - 30 * k), color, LAMP, rot=(0, -90, 0)).box((13, 25, 1.6), (x + 16, y, z + 42.5 - 30 * k), (.015, .015, .016))
            for s in (-1, 1): m.box((11, 1.4, 12), (x + 15, y + s * 12, z + 37 - 30 * k), (.015, .015, .016))
    m.save('SM_Signal', ('M_Signal',))

    m = Model()                                             # bus shelter, opens towards +X
    for y in (-190, 190): m.box((8, 8, 250), (-55, y, 125), DARK, METAL).box((8, 8, 250), (45, y, 125), DARK, METAL)
    m.box((150, 420, 10), (0, 0, 254), DARK, METAL, bevel=2).box((3, 372, 190), (-57, 0, 130), slot=1)
    m.box((126, 17, 172), (0, 194, 128), DARK, METAL, bevel=2).box((40, 250, 5), (-32, 0, 46), (.32, .17, .075), bevel=1).box((4, 10, 46), (-32, 0, 23), DARK, METAL)
    m.box((120, 12, 18), (0, -120, 244), (.05, .25, .75), LAMP)
    m.save('SM_BusStop', ('M_Prop', 'M_Glass'))

    m = Model().box((14, 1024, 524), (-9, 0, 390), DARK, METAL, bevel=2).box((60, 1000, 5), (28, 0, 116), STEEL, METAL)     # billboard, 10 m wide, the board looks to +X
    for y in (-420, -140, 140, 420): m.box((12, 12, 400), (-22, y, 200), DARK, METAL).box((9, 9, 300), (-90, y, 130), DARK, METAL, rot=(0, -26, 0))
    for y in (-330, 0, 330): m.box((84, 5, 5), (42, y, 128), DARK, METAL).box((16, 40, 9), (82, y, 132), DARK, METAL).box((4, 34, 5), (73, y, 136), WARM, LAMP)
    m.save('SM_Billboard')

    m = Model()                                             # 1 m x 1 m, looks to +X: signs and posters
    add_buffers(m.mesh, [(0, 50, 50), (0, -50, 50), (0, -50, -50), (0, 50, -50)], [(0, 2, 1), (0, 3, 2)], [(1, 0, 0)] * 4, uvs=[(0, 0), (1, 0), (1, 1), (0, 1)])
    G.GeometryScript_Materials.enable_material_i_ds(m.mesh)
    m.save('SM_Panel', ('M_Signs',))

    m = Model().box((100, 100, 100), (0, 0, 0), (1, 1, 1), bevel=6)
    m.save('SM_Box', ('M_Solid',))


TINT = .75   # in the colour of the house, see M_Interior


def roofs():
    """What stands on the roofs (Thing in TTHouseLogic.h, the same shapes as in site/play/shapes.mjs): the front looks to +X, long along Y. Finish 0.75 = in the colour of the instance."""
    tin, stone, cells, wood, own = (.46, .47, .48), (.36, .35, .33), (.012, .022, .06), (.32, .17, .075), .75
    detail = ('M_Detail',)

    m = Model()
    for y in (-52, 52):
        m.box((158, 100, 4), (0, y, 56), cells, METAL, rot=(0, -24, 0)).box((162, 104, 3), (.8, y, 53.5), tin, METAL, rot=(0, -24, 0))
        for k in (-2, -1, 0, 1, 2): m.box((156, .9, .8), (-.9, y + k * 19.6, 58.2), tin, METAL, rot=(0, -24, 0))
        for k in (-1, 0, 1): m.box((.9, 99, .8), (-.9 + k * 47, y, 58.2 - k * 20.9), tin, METAL, rot=(0, -24, 0))
    for y in (-92, 0, 92):
        m.box((5, 5, 84), (-58, y, 42), tin, METAL).box((5, 5, 34), (58, y, 17), tin, METAL).box((136, 6, 5), (0, y, 6), tin, METAL)
        m.box((26, 22, 11), (-58, y, 5), stone).box((26, 22, 11), (58, y, 5), stone)
    m.save('SM_RoofSolar', detail)

    m = Model().box((90, 210, 42), (0, 0, 25), wood, bevel=2).box((78, 198, 4), (0, 0, 45), (.05, .035, .025))
    for y in (-99, -33, 33, 99):
        for x in (-44, 44): m.box((5, 7, 46), (x, y, 24), (.22, .12, .05))
    for i in range(8):
        y, x, bloom = -84 + i * 24, 14 if i % 2 else -14, ((.75, .1, .12), (.8, .55, .08), (.5, .2, .55), (.8, .75, .7))[i % 4]
        m.ball(24, (x, y, 60), (.055 + i % 3 * .012, .15, .035), scale=(1, .95, .92 + i * 5 % 9 / 25), steps=5)
        for k in range(3): m.ball(4.5, (x + math.cos(i + k * 2.1) * 13, y + math.sin(i + k * 2.1) * 13, 80 + k * 2), bloom, steps=2)
    m.save('SM_RoofGarden', detail)

    m = Model().box((50, 176, 46), (0, 18, 46), tin, METAL, bevel=2).box((50, 50, 62), (0, -88, 40), tin, METAL, bevel=2)
    for y in (-58, 0, 58, 104): m.box((56, 5, 52), (0, y, 46), (.38, .39, .40), METAL)
    for y in (-30, 34, 92): m.box((62, 7, 22), (0, y, 11), DARK, METAL)
    m.box((3, 40, 36), (26, -88, 46), DARK, METAL)
    for i in range(6): m.box((4, 40, 2), (28, -88, 32 + i * 6), tin, METAL, rot=(0, -32, 0))
    m.cyl(17, 16, (0, 66, 68), tin, METAL, steps=12).ball(22, (0, 66, 88), (.55, .56, .57), METAL, scale=(1, 1, .64), steps=5)
    m.save('SM_RoofDuct', detail)

    m = Model().box((150, 240, 26), (0, 0, 13), stone, bevel=2)
    for s in (-1, 1):
        m.box((80, 226, 2.5), (s * 34, 0, 42), (.05, .075, .085), METAL, rot=(0, -s * 24, 0))
        for y in (-114, -57, 0, 57, 114): m.box((80, 4, 5), (s * 34, y, 43), tin, METAL, rot=(0, -s * 24, 0))
        m.box((70, 3, 20), (0, s * 113, 34), tin, METAL)
    m.box((7, 232, 5), (0, 0, 59), tin, METAL)
    m.save('SM_RoofSkylight', detail)

    m = Model().box((96, 96, 14), (0, 0, 7), stone, bevel=2).cyl(9, 400, (0, 0, 12), tin, METAL, top=5, steps=8)
    for a in (0, 2.1, 4.2):
        m.box((7, 17, 96), (math.cos(a) * 26, math.sin(a) * 26, 330), (.72, .73, .74), bevel=2, rot=(0, 0, math.degrees(a)))
        m.box((24, 4, 4), (math.cos(a) * 13, math.sin(a) * 13, 330), tin, METAL, rot=(0, 0, math.degrees(a)))
    for z, y, s in ((210, 24, 30), (145, -22, 24)):
        m.ball(s, (18, y, z), (.70, .71, .72), scale=(7 / s, 1, 1), steps=5).cyl(1.8, 24, (22, y, z), DARK, METAL, rot=(0, -90, 0), steps=6).box((20, 5, 5), (6, y / 2, z), tin, METAL)
    for a in (.8, 2.9, 5): m.box((5, 5, 210), (math.cos(a) * 24, math.sin(a) * 24, 108), DARK, METAL, rot=(-math.sin(a) * 11, math.cos(a) * 11, 0))
    m.ball(5.5, (0, 0, 417), (1, .05, .03), LAMP, steps=3)
    m.save('SM_RoofMast', detail)

    m = Model().cyl(500, 2.2, (0, 0, 0), (.075, .085, .085), steps=40)                                   # a place to land, 10 m wide
    for i in range(40):
        a = (i + .5) / 40 * 2 * math.pi
        m.box((22, 64, .8), (math.cos(a) * 440, math.sin(a) * 440, 2.5), (.72, .60, .16), rot=(0, 0, math.degrees(a)))
        if i % 5 == 0: m.cyl(9, 9, (math.cos(a) * 484, math.sin(a) * 484, 0), DARK, METAL, steps=8).ball(6, (math.cos(a) * 484, math.sin(a) * 484, 10), (1, .75, .3), LAMP, steps=3)
    for y in (-110, 110): m.box((380, 46, .8), (0, y, 2.5), (.78, .78, .76))
    m.box((46, 180, .8), (0, 0, 2.5), (.78, .78, .76))
    m.save('SM_RoofPad', detail)

    m = Model().box((12, 170, 8), (0, 0, 226), DARK, METAL).box((10, 60, 6), (10, 0, 221), (1, .85, .6), LAMP)   # round the way out of the house over the stairs
    for s in (-1, 1): m.box((12, 8, 230), (0, s * 82, 115), DARK, METAL)
    m.save('SM_HutFrame', detail)

    # A table with a parasol, and an armchair with a cushion in the colour of the instance.
    m = Model().cyl(52, 4, (0, 0, 70), wood, steps=24).cyl(5, 70, (0, 0, 0), DARK, METAL, steps=10).cyl(28, 4, (0, 0, 0), DARK, METAL).cyl(2.4, 165, (0, 0, 74), (.72, .70, .66), METAL, steps=8)
    m.cyl(118, 34, (0, 0, 208), (.95, .95, .95), own, top=4, steps=8).cyl(5, 8, (0, 0, 240), wood, top=2, steps=8)
    for s in (-1, 1): m.box((36, 40, 5), (0, s * 88, 44), wood, bevel=1).box((36, 4, 44), (0, s * 106, 66), wood, bevel=1).box((34, 36, 5), (0, s * 88, 48), (.9, .9, .9), own, bevel=2)
    for s in (-1, 1):
        for x in (-15, 15):
            for y in (72, 104): m.box((4, 4, 43), (x, s * y, 21), DARK, METAL)
    m.save('SM_RoofTable', detail)


def trims():
    """What hangs on the fronts of the houses (Deco in TTTrimLogic.h, the same shapes as in site/play/shapes.mjs): the wall is at x = 0, the front looks to +X, long along Y, the foot at z = 0. Finish 0.75 = in the colour of the instance."""
    own, warm, pale, detail = .75, (1, .8, .52), (.82, .80, .74), ('M_Detail',)
    tint, steel = (1, 1, 1), (.5, .5, .52)

    Model().box((17, 100, 8), (5.5, 0, 4), tint, own).save('SM_TrimSill', detail)
    Model().box((11, 100, 12), (4, 0, 6), tint, own).box((19, 100, 4.5), (7, 0, 13.7), tint, own).save('SM_TrimHood', detail)

    m = Model().box((25, 110, 20), (15.5, 0, 10), tint, own, bevel=2).box((20, 104, 3), (15.5, 0, 19.5), (.06, .04, .03))
    for k in range(7): m.ball(13, (14 + k * 5 % 7, -46 + k * 15.4, 25 + k * 7 % 5), (.055, .15 + k % 3 * .03, .035), scale=(.92, 1, .77), steps=3)
    for k in range(15): m.ball(3.4, (18 + k * 7 % 10, -50 + k * 7.2, 31 + k * 5 % 7), ((.85, .12, .2), (.92, .88, .8), (.95, .6, .08))[k % 3], steps=2)
    m.save('SM_TrimFlowers', detail)

    m = Model()                                                                                         # cloth over a shop, open at the sides, on two thin arms
    for k in range(8):
        y, c, f = -43.75 + k * 12.5, pale if k % 2 else tint, PAINTED if k % 2 else own
        m.box((146.5, 12.5, 1.6), (56, y, 19), c, f, rot=(0, -40, 0)).box((1.6, 12.5, 15), (112, y, -35), c, f).box((1.6, 6.5, 5), (112, y, -44.5), c, f)
    for y in (-49, 49): m.box((112, .8, 2.6), (56, y, -26), DARK, METAL).box((3, .8, 92), (1.5, y, 20), DARK, METAL)
    m.save('SM_TrimAwning', detail)

    m = Model()
    for k in range(6):                                                                                  # a quarter of a round
        a, b = math.radians(k * 15), math.radians(k * 15 + 15)
        x, z = (100 * math.sin(a), 100 * math.sin(b)), (-30 + 96 * math.cos(a), -30 + 96 * math.cos(b))
        m.box((math.hypot(x[1] - x[0], z[1] - z[0]) + 1.6, 100, 1.6), ((x[0] + x[1]) / 2, 0, (z[0] + z[1]) / 2), tint, own, rot=(0, math.degrees(math.atan2(z[1] - z[0], x[1] - x[0])), 0))
    m.box((1.6, 100, 13), (100, 0, -36.5), tint, own).box((2, 100, 2.6), (100.4, 0, -41), pale)
    for y in (-49.5, 49.5): m.box((98, .8, 2.6), (50, y, -30), DARK, METAL)
    m.save('SM_TrimBlind', detail)

    m = Model().box((108, 230, 9), (54, 0, 4.5), tint, own, bevel=1.5).box((3, 234, 15), (109, 0, 4), steel, METAL).box((104, 216, 1.2), (54, 0, 9.6), (.16, .17, .17)).box((12, 170, 2), (58, 0, -1), warm, LAMP)
    for y in (-96, 96): m.box((106, 2.4, 2.4), (50, y, 32), steel, METAL, rot=(0, -27, 0)).box((3, 12, 12), (1.5, y, 57), steel, METAL).box((7, 7, 4), (97, y, 10), steel, METAL)
    m.save('SM_TrimPorch', detail)

    m = Model().cyl(5.5, 340, (10, 0, 0), tint, own, steps=10)
    for z in (30, 200): m.cyl(7, 7, (10, 0, z), tint, own, steps=10).box((10, 3, 5), (4, 0, z + 3.5), tint, own)
    m.save('SM_TrimPipe', detail)

    m = Model().box((33, 80, 54), (20, 0, 31), tint, own, bevel=2).box((1, 74, 1.4), (37, 0, 12), DARK).cyl(21, 1.6, (36.2, -13, 32), (.03, .03, .032), rot=(0, -90, 0), steps=20).cyl(4, 2.4, (36.4, -13, 32), tint, own, rot=(0, -90, 0), steps=8)
    for k in range(3): m.box((1.2, 42, 1.2), (38.2, -13, 32), tint, own, rot=(-k * 60, 0, 0))
    for k in range(6): m.box((1.4, 20, 2), (36.6, 24, 17 + k * 6), (.1, .1, .1))
    for y in (-28, 28): m.box((36, 4, 4), (18, y, 2), DARK, METAL).box((4, 4, 22), (2, y, -9), DARK, METAL).box((36, 3, 3), (17, y, -9), DARK, METAL, rot=(0, 32, 0))
    m.save('SM_TrimCooler', detail)

    m = Model().box((3, 11, 24), (1.5, 0, 17), tint, own, bevel=1).box((14, 3, 3), (9, 0, 27), tint, own).cyl(6, 15, (17, 0, 8), warm, LAMP, top=7, steps=8).cyl(9.5, 6, (17, 0, 23), tint, own, top=2.5, steps=8).cyl(6.6, 2, (17, 0, 6), tint, own, steps=8)
    for x, y in ((10.5, 0), (23.5, 0), (17, 6.5), (17, -6.5)): m.box((.9, .9, 16), (x, y, 16), tint, own)
    m.save('SM_TrimLamp', detail)

    m = Model()                                                                                         # iron stairs: a landing of bars on every floor, a rail around it, a ladder up to the next
    rail = lambda size, at, rot=(0, 0, 0): m.box(size, at, tint, own, rot=rot)
    for k in range(12): rail((84, 2.4, 2.4), (42, -55 + k * 10, 0))
    for x in (2, 42, 82): rail((4, 116, 5), (x, 0, -3))
    for z in (50, 98):
        rail((3, 116, 3), (83, 0, z))
        for y in (-57, 57): rail((84, 3, 3), (42, y, z))
    for k in range(9): rail((2, 2, 98), (83, -56 + k * 14, 49))
    for y in (-57, 57):
        for x in (4, 28, 56): rail((2, 2, 98), (x, y, 49))
    for y in (-50, 50): rail((92, 3.4, 3.4), (40, y, -25), (0, 31, 0))
    for y in (8, 46): rail((4, 2.4, 341), (48, y, 170), (0, 7, 0))
    for k in range(11): rail((3, 38, 2.4), (67 - k * 3.75, 27, 18 + k * 30.5))
    m.save('SM_TrimEscape', detail)

    Model().box((14, 6, 100), (6, 0, 50), tint, own).save('SM_TrimFin', detail)
    Model().box((10, 100, 12), (4, 0, 6), tint, own).box((17, 100, 6), (6.5, 0, 15), tint, own).save('SM_TrimBelt', detail)
    Model().box((9, 34, 100), (3, 0, 50), tint, own).save('SM_TrimPier', detail)

    m = Model().box((26, 4, 4), (13, 0, 18), DARK, METAL).box((4, 14, 18), (2, 0, 18), DARK, METAL).ball(30, (27, 0, 33), tint, own, scale=(7 / 30, 1, 1), steps=5).box((30, 1.6, 1.6), (44, 0, 20), DARK, METAL, rot=(0, 26, 0)).box((6, 7, 6), (57, 0, 28), (.3, .3, .3))
    m.save('SM_TrimDish', detail)

    m = Model().box((6, 90, 40), (2, 0, 20), tint, own).box((1, 82, 32), (5, 0, 20), (.012, .012, .012))
    for k in range(5): m.box((6, 82, 1.4), (6, 0, 8 + k * 6.2), (.30, .31, .32), METAL, rot=(0, -35, 0))
    m.save('SM_TrimVent', detail)

    m = Model()
    for y in (-130, 0, 130): m.box((3, 9, 9), (1.5, y, 22), tint, own).box((42, 2.6, 2.6), (20, y, 30), tint, own, rot=(0, 22, 0)).box((22, 2.6, 2.6), (49, y, 34), tint, own, rot=(0, -26, 0)).cyl(12, 13, (60, y, 14), tint, own, top=3.5, steps=12).cyl(9, 1.4, (60, y, 13), warm, LAMP, steps=12)
    m.save('SM_TrimSpots', detail)


def interior():
    """Ground floors of the houses. The front looks to +X, long along Y; sizes as in SizeOf (TTHouseLogic.h). The same shapes as in site/play/shapes.mjs."""
    wood, pale = (.36, .20, .09), (.62, .60, .55)
    goods_colors = ((.5, .09, .06), (.75, .5, .08), (.08, .24, .36), (.68, .64, .55), (.1, .3, .14), (.36, .12, .3))
    own = ('M_Interior',)

    def goods(m, x, wide, z, high, seed):
        y, k = -wide / 2 + 6, seed
        while y < wide / 2 - 8:
            w, h = 9 + k * 7 % 13, high * (.5 + (k * 5 % 9) / 20)
            if k % 6 != 5:
                m.box((20, w - 2, h), (x, y + w / 2, z + h / 2), goods_colors[(k * 7 + (k >> 2)) % 6], PAINTED if k % 3 else TINT)
            y += w
            k += 1

    m = Model().box((3, 200, 205), (-21, 0, 102), wood)
    for y in (-98.5, 98.5): m.box((45, 3, 205), (0, y, 102), wood)
    for k, z in enumerate((4, 52, 100, 148, 203)):
        m.box((42, 194, 3), (1, 0, z), wood)
        if k < 4: goods(m, 4, 194, z + 1.5, 36, k * 11 + 3)
    m.save('SM_InShelf', own)

    m = Model().box((5, 193, 137), (0, 0, 76), pale).box((90, 200, 10), (0, 0, 5), DARK, METAL)
    for y in (-98, 98): m.box((90, 4, 140), (0, y, 75), DARK, METAL)
    for k, z in enumerate((10, 56, 102)):
        for s in (-1, 1):
            m.box((40, 192, 3), (s * 23, 0, z), pale, METAL)
            goods(m, s * 25, 190, z + 1.5, 36, k * 17 + (5 if s > 0 else 9))
    m.save('SM_InIsland', own)

    m = Model().box((58, 210, 96), (-3, 0, 48), wood, bevel=1).box((70, 220, 6), (0, 0, 101), (.16, .15, .14), bevel=1.5).box((3, 200, 60), (27, 0, 50), (.45, .45, .45), TINT)
    m.box((34, 30, 5), (-6, -62, 106), DARK, METAL).box((4, 34, 26), (2, -62, 122), DARK, rot=(0, -14, 0), bevel=1).box((1, 30, 21), (-1, -62, 122), (.25, .5, .55), LAMP, rot=(0, -14, 0))
    m.cyl(7, 14, (0, 48, 104), (.6, .55, .4), steps=10).box((24, 34, 8), (2, 78, 108), goods_colors[0])
    m.save('SM_InCounter', own)

    m = Model().cyl(4, 70, (0, 0, 2), DARK, METAL, steps=8).cyl(26, 2, (0, 0, 0), DARK, METAL).cyl(40, 4, (0, 0, 72), wood)
    m.cyl(4, 9, (12, 10, 76), pale, steps=8).cyl(4, 9, (-10, -14, 76), goods_colors[0], steps=8)
    for s in (-1, 1):
        m.cyl(19, 7, (0, s * 73, 43), (.4, .4, .4), TINT, steps=14).cyl(3, 43, (0, s * 73, 0), DARK, METAL, steps=6).cyl(17, 2, (0, s * 73, 0), DARK, METAL, steps=14)
        m.box((4, 34, 30), (-17, s * 73, 66), (.4, .4, .4), TINT, bevel=1)
    m.save('SM_InTable', own)

    m = Model().box((80, 186, 26), (2, 0, 25), (.4, .4, .4), TINT, bevel=5).box((20, 186, 50), (-31, 0, 53), (.4, .4, .4), TINT, rot=(0, 8, 0), bevel=6).box((70, 170, 8), (0, 0, 8), DARK)
    for s in (-1, 1): m.box((78, 20, 34), (2, s * 84, 44), (.4, .4, .4), TINT, bevel=5).box((58, 70, 12), (10, s * 36, 43), (.46, .46, .46), TINT, bevel=4)
    m.save('SM_InSofa', own)

    m = Model()
    for x, y, z, s, c in ((0, -38, 0, 72, .9), (2, 39, 0, 70, 1.15), (-4, -30, 72, 66, 1.05), (8, 42, 70, 48, .8)):
        m.box((s, s, s), (x, y, z + s / 2), tuple(q * c * 1.25 for q in wood))
        for q in (-1, 1): m.box((s + 3, 7, s + 1), (x, y + q * (s / 2 - 3), z + s / 2), wood).box((s + 2, s + 2, 7), (x, y, z + s / 2 + q * (s / 2 - 4)), wood)
    m.save('SM_InCrates', own)

    m = Model().cyl(20, 44, (0, 0, 0), (.55, .52, .48), top=27).cyl(26, 2, (0, 0, 42.8), (.05, .035, .025)).cyl(2.5, 50, (0, 0, 44), (.12, .08, .04), steps=6)
    rnd = random.Random(12)
    for i in range(34):   # long leaves that bend outwards
        a, up, ln = i * 2.4, rnd.uniform(15, 75), rnd.uniform(34, 60)
        m.box((ln, 7, .8), (math.cos(a) * ln * .42 * math.cos(math.radians(up)), math.sin(a) * ln * .42 * math.cos(math.radians(up)), 84 + (i % 6) * 6 + ln * .4 * math.sin(math.radians(up))),
              (.05, .15 + .08 * rnd.random(), .035), rot=(0, up, math.degrees(a)))
    m.save('SM_InPlant', own)

    m = Model().box((86, 196, 10), (0, 0, 42), (.5, .52, .54), METAL, bevel=1).box((82, 190, 16), (0, 0, 55), (.75, .77, .78), bevel=5).box((84, 120, 5), (0, 34, 64), (.22, .42, .45), bevel=2)
    m.box((60, 36, 10), (0, -74, 67), (.8, .8, .8), bevel=4).box((88, 4, 42), (0, -99, 57), (.6, .62, .64), METAL, bevel=1).box((88, 4, 30), (0, 99, 50), (.6, .62, .64), METAL, bevel=1)
    for x in (-36, 36):
        for y in (-84, 84): m.cyl(3, 38, (x, y, 0), DARK, METAL, steps=6)
    m.save('SM_InBed', own)

    m = Model().box((48, 200, 190), (0, 0, 99), (.2, .26, .32), METAL).box((44, 196, 8), (0, 0, 4), DARK)
    for i in range(5):
        y = -80 + i * 40
        m.box((3, 37, 182), (24, y, 99), (.26, .33, .4), METAL, bevel=1).box((4, 3, 14), (26, y + 13, 100), STEEL, METAL)
        for z in (168, 173, 178): m.box((1, 20, 2), (26, y, z), DARK)
    m.save('SM_InLocker', own)

    # 20 steps up towards -X with an edge of brass, a handrail with two bars on every step, and a railing round the opening in the floor above.
    m, brass = Model(), (.62, .44, .16)
    for i in range(20): m.box((28, 148, 17 * i + 13), (266 - 28 * i, 0, (17 * i + 13) / 2), (.36, .35, .33)).box((31, 148, 4), (267 - 28 * i, 0, 17 * i + 15), wood).box((3, 146, 1), (280.5 - 28 * i, 0, 17 * i + 17.2), brass, METAL)
    for s in (-1, 1):
        m.box((655, 5, 30), (0, s * 77, 166), DARK, METAL, rot=(0, -31.26, 0)).box((642, 7, 6), (0, s * 76, 268), wood, rot=(0, -31.26, 0), bevel=2.4).box((640, 2.4, 2.4), (0, s * 76, 192), DARK, METAL, rot=(0, -31.26, 0))
        for i in range(20):
            for x, h in ((273, 82), (259, 90)): m.box((2, 2, h), (x - 28 * i, s * 76, 17 * i + 17 + h / 2), DARK, METAL)
        for x, z, h in ((277, 0, 112), (-277, 322, 118), (277, 340, 100)):   # posts with a ball
            m.box((9, 9, h), (x, s * 76, z + h / 2), wood, bevel=1).box((11.5, 11.5, 2.5), (x, s * 76, z + h + 1), wood, bevel=.8).ball(5, (x, s * 76, z + h + 6), wood, steps=5)
        m.box((548, 7, 6), (0, s * 76, 434), wood, bevel=2.4).box((554, 6, 4), (0, s * 76, 342), wood).box((550, 2.4, 2.4), (0, s * 76, 420), DARK, METAL)
        for i in range(1, 39): m.box((2, 2, 88), (-277 + 14.2 * i, s * 76, 388), DARK, METAL)
    m.box((7, 146, 6), (277, 0, 434), wood, bevel=2.4).box((6, 150, 4), (277, 0, 342), wood).box((2.4, 148, 2.4), (277, 0, 420), DARK, METAL)
    for i in range(1, 11): m.box((2, 2, 88), (277, -76 + i * 13.8, 388), DARK, METAL)
    m.save('SM_InStairs', own)

    # Rugs, pictures and clocks (Decor in TTTrimLogic.h): a rug lies with its middle at 0, the others hang on a wall at x = 0 with their middle at 0.
    cream, east = (.78, .74, .66), (0, -90, 0)
    m = Model().box((120, 200, 1), (0, 0, .5), (.42, .40, .40), TINT).box((108, 188, 1), (0, 0, .8), cream).box((102, 182, 1), (0, 0, 1.1), (.34, .32, .32), TINT)
    for y in (-60, 0, 60): m.box((44, 44, 1), (0, y, 1.4), cream, rot=(0, 0, 45)).box((32, 32, 1), (0, y, 1.7), (.55, .52, .52), TINT, rot=(0, 0, 45))
    for y in (-103, 103):
        for k in range(15): m.box((2, 7, .5), (-56 + k * 8, y, .4), cream)
    m.save('SM_InRug', own)

    m = Model().box((4, 74, 94), (2, 0, 0), (.09, .05, .03), bevel=1).box((1, 66, 86), (4, 0, 0), (.80, .78, .73)).box((1, 46, 58), (4.4, 0, 4), (.50, .62, .68))
    m.box((1, 46, 20), (4.8, 0, -15), (.6, .6, .6), TINT).box((1, 26, 26), (4.7, -8, -5), (.3, .3, .3), TINT, rot=(45, 0, 0)).cyl(7, 1, (4.6, 11, 20), (.92, .62, .18), rot=east, steps=20)
    m.save('SM_InPicture', own)

    m = Model().box((4, 98, 66), (2, 0, 0), (.50, .42, .30), bevel=1).box((1, 90, 58), (4, 0, 0), (.82, .80, .76))
    for y, w, h, c, f in ((-32, 14, 40, (.1, .1, .12), PAINTED), (-14, 14, 26, (.8, .8, .8), TINT), (4, 14, 46, (.45, .45, .45), TINT), (22, 14, 32, (.85, .55, .12), PAINTED), (36, 6, 44, (.1, .1, .12), PAINTED)):
        m.box((1, w, h), (4.4, y, (h - 48) / 2), c, f)
    m.save('SM_InPrint', own)

    m = Model().cyl(23, 5, (0, 0, 0), DARK, METAL, rot=east, steps=32).cyl(20.5, .6, (5, 0, 0), (.86, .85, .81), rot=east, steps=32)
    for k in range(12): m.box((.6, 2 if k % 3 == 0 else 1, 4), (5.9, math.sin(math.radians(k * 30)) * 17, math.cos(math.radians(k * 30)) * 17), DARK, rot=(k * 30, 0, 0))
    m.box((.6, 1.8, 13), (6.3, -4.4, 4), DARK, rot=(-48, 0, 0)).box((.6, 1.2, 18), (6.6, 4, 7), DARK, rot=(30, 0, 0)).cyl(1.8, 1.2, (6, 0, 0), (.75, .3, .06), rot=east, steps=12)
    m.save('SM_InClock', own)

    # What every building has at its walls, windows and ceilings. The way out can be read from inside, so its letters run towards -Y.
    white, red, gilt = (.8, .8, .77), (.62, .035, .025), (.4, .29, .13)
    m = Model().box((3, 88, 44), (7, 0, 0), white, bevel=1).cyl(1.6, 16, (8, -47, -38), white, METAL, steps=8).cyl(1.6, 16, (8, 47, -38), white, METAL, steps=8).cyl(2.8, 6, (8, 47, 18), white, steps=10)
    for i in range(11): m.box((6, 5.4, 48), (8, -40 + 8 * i, 0), white, bevel=1.6)
    for y in (-34, 34): m.box((6, 3, 5), (3, y, 12), DARK, METAL)
    m.save('SM_InRadiator', own)

    m = Model().cyl(1.7, 250, (10, -125, 108), gilt, METAL, rot=(90, 0, 0), steps=10)
    for s in (-1, 1):
        m.ball(3.4, (10, s * 126, 108), gilt, METAL, steps=5).box((10, 2, 3), (5, s * 119, 108), gilt, METAL)
        for k in range(6): m.box((5, 5.2, 210), (9 + (2.6 if k % 2 else -1.4), s * (91 + 4.6 * k), 2), (.44, .42, .40), TINT, bevel=1.8)
        m.box((11, 27, 5), (9.6, s * 102.5, -22), (.7, .66, .55), TINT, bevel=1.5)
    m.save('SM_InCurtain', own)

    m = Model().box((9, 206, 9), (6, 0, -3), white, METAL, bevel=1).box((4, 200, 3), (6, 0, -99), white, METAL, bevel=1).cyl(.4, 96, (11, 92, -100), white, steps=6).cyl(1.3, 5, (11, 92, -104), white, steps=8)
    for k in range(15): m.box((5, 199, .8), (6, 0, -11 - 6 * k), (.74, .72, .66), rot=(0, 38, 0))
    m.save('SM_InBlind', own)

    m = Model().box((7, 70, 26), (3.5, 0, 0), (.12, .13, .13), METAL, bevel=1).box((1, 65, 21.5), (7.2, 0, 0), (.02, .42, .16), LAMP)
    letters = {'E': ((2, 13, -4, 0, 0), (8, 2.2, 0, 5.4, 0), (7, 2.2, -.5, 0, 0), (8, 2.2, 0, -5.4, 0)), 'X': ((2, 14.6, 0, 0, 33), (2, 14.6, 0, 0, -33)), 'I': ((2.2, 13, 0, 0, 0),), 'T': ((2.2, 13, 0, 0, 0), (9.5, 2.2, 0, 5.4, 0))}
    for c, at in zip('EXIT', (22, 7.5, -5.5, -18)):
        for w, h, y, z, turn in letters[c]: m.box((.8, w, h), (7.7, at - y, z), (.95, 1, .95), LAMP, rot=(turn, 0, 0))
    m.save('SM_InExit', own)

    m = Model().box((1.6, 9, 13), (.8, 0, 0), white, bevel=.6).box((1.4, 5.2, 8.4), (1.9, 0, 0), (.86, .86, .83), rot=(0, 6, 0), bevel=.4).box((.6, 1.2, 1.2), (2.4, 0, -2.6), (1, .3, .1), LAMP)
    m.save('SM_InSwitch', own)

    m = Model().box((1.6, 17, 9), (.8, 0, 0), white, bevel=.6)
    for y in (-4, 4):
        m.cyl(3.1, .5, (1.6, y, 0), (.62, .62, .6), rot=east, steps=14)
        for q in (-1.2, 1.2): m.box((.4, .9, .9), (2.1, y + q, 0), (.012, .012, .014))
    m.save('SM_InSocket', own)

    m = Model().cyl(7.5, 40, (11, 0, -30), red, steps=20).cyl(7.5, 7, (11, 0, 10), red, top=3, steps=20).cyl(2.4, 5, (11, 0, 17), DARK, METAL, steps=10).box((12, 3, 2), (15, 0, 23), DARK, METAL, rot=(0, 14, 0)).box((11, 3, 2), (15, 0, 19), DARK, METAL)
    m.cyl(1.1, 34, (14, 7.4, -16), (.012, .012, .014), steps=8).box((4, 17, 3), (3, 0, 4), DARK, METAL).box((.6, 9, 13), (18.4, 0, -10), (.85, .83, .75))
    m.box((1, 19, 19), (.8, 0, 52), red).box((.6, 15.5, 1.4), (1.5, 0, 45.5), white).cyl(3, 9, (1.5, 3, 47.5), white, top=2, steps=8).box((.6, 2.4, 9), (1.6, -3.6, 53), white, rot=(-24, 0, 0)).box((.6, 2, 6), (1.6, -5.4, 51), white, rot=(20, 0, 0))
    m.save('SM_InExtinguisher', own)

    m = Model().box((62, 62, 2), (0, 0, -1), (.72, .72, .7), METAL, bevel=.8).box((52, 52, 1), (0, 0, -2.2), (.012, .012, .014))
    for k in range(7): m.box((5.5, 52, 1), (-23 + 7.7 * k, 0, -3.2), (.72, .72, .7), METAL, rot=(0, -26, 0))
    m.save('SM_InVent', own)

    m = Model().cyl(7, 2, (0, 0, -2), white, steps=20).cyl(4, 3.4, (0, 0, -5.4), white, top=6, steps=20).ball(.8, (4.4, 0, -4.6), (1, .12, .05), LAMP, steps=4)
    m.save('SM_InDetector', own)

    m = Model().box((92, 154, 1.2), (0, 0, .6), (.012, .012, .014), bevel=.5).box((82, 144, .8), (0, 0, 1.3), (.12, .1, .085))
    for k in range(9): m.box((3, 142, .6), (-36 + 9 * k, 0, 1.8), (.2, .17, .14))
    m.save('SM_InMat', own)

    m = Model().box((3, 112, 78), (1.5, 0, 0), (.4, .4, .42), METAL, bevel=.8).box((1, 105, 71), (3, 0, 0), (.42, .26, .13))
    for y, z, w, h, turn, c in ((-38, 14, 21, 29, 2, white), (-36, -20, 24, 17, -3, (.75, .62, .15)), (-10, 8, 23, 32, -2, white), (-8, -24, 18, 13, 5, (.2, .45, .6)), (16, 18, 21, 15, 3, (.7, .3, .2)), (17, -10, 21, 29, -1, white), (40, 6, 20, 28, 2, (.72, .8, .7)), (40, -22, 14, 14, -6, (.8, .7, .2))):
        m.box((.4, w, h), (3.8, y, z), c, rot=(-turn, 0, 0)).ball(1.1, (4.4, y, z + h * .42), red, steps=4)
        if h > 25:
            for k in range(5): m.box((.2, w * (.72 if k else .5), 1 if k else 2.4), (4.1, y, z + h * .26 - k * 4), DARK, rot=(-turn, 0, 0))
    m.save('SM_InNotice', own)

    m = Model().cyl(5, 2.5, (0, 0, -2.5), DARK, METAL, steps=16).cyl(.6, 90, (0, 0, -92), (.012, .012, .014), steps=6).cyl(3, 7, (0, 0, -98), brass, METAL, steps=12).cyl(21, 19, (0, 0, -116), (.42, .40, .40), TINT, top=4, steps=24).cyl(19.5, .8, (0, 0, -115.4), (1, .82, .55), LAMP, steps=24)
    m.save('SM_InPendant', own)

    m = Model().box((34, 150, 7), (0, 0, -4), (.6, .6, .6), METAL, bevel=1).box((27, 144, 2), (0, 0, -8), (1, .93, .8), LAMP)
    m.save('SM_InLamp', own)

    # Door: the frame covers the cut in the wall. X looks to the street, 0 is the outer face.
    m = Model().box((42, 183, 9), (-15, 0, 249), DARK, METAL).box((44, 172, 3), (-14, 0, 1), (.1, .1, .1), METAL).box((14, 120, 5), (13, 0, 249), WARM, LAMP)
    for s in (-1, 1): m.box((42, 9, 251), (-15, s * 87, 125), DARK, METAL)
    m.save('SM_DoorFrame')
    m = Model().box((2, 74, 226), (0, -41, 120), slot=1)      # one of two leaves; it slides along Y
    for y in (-3, -79): m.box((5, 7, 238), (0, y, 120), DARK, METAL)
    for z in (6, 235): m.box((5, 80, 10), (0, -41, z), DARK, METAL)
    m.box((11, 4, 50), (0, -68, 112), STEEL, METAL)
    m.save('SM_DoorLeaf', ('M_Prop', 'M_Glass'))


def house(name, wall, roof, size, floors, garage):
    """Small house for the suburbs: gable roof along X, seen from a distance only."""
    w, d = size
    h = 290 * floors
    m = Model().box((w, d, h), (0, 0, h / 2), wall)
    rise, over = d * .42, 45
    a, b = w / 2 + over, d / 2 + over
    verts = [(-a, -b, h - 15), (a, -b, h - 15), (a, 0, h + rise), (-a, 0, h + rise), (-a, b, h - 15), (a, b, h - 15)]
    tris = [(0, 2, 1), (0, 3, 2), (3, 5, 2), (3, 4, 5), (0, 4, 3), (1, 2, 5), (0, 1, 5), (0, 5, 4)]
    m.add(lambda p, o: add_buffers(p, verts, tris), roof, smooth=10)
    m.box((70, 70, 150), (w * .28, d * .12, h + rise * .8), (.30, .16, .11))
    for f in range(floors):
        for x in (-.32, 0, .32):
            for s in (-1, 1):
                if not (f == 0 and x == 0 and s == 1): m.box((120, 6, 125), (x * w, s * d / 2, 165 + 290 * f), slot=1).box((140, 8, 12), (x * w, s * d / 2, 95 + 290 * f), (.72, .71, .68))
        for s in (-1, 1): m.box((6, 130, 125), (s * w / 2, 0, 165 + 290 * f), slot=1)
    m.box((105, 10, 215), (0, d / 2, 107), (.20, .10, .06))
    if garage: m.box((400, d * .8, 270), (w / 2 + 190, 0, 135), wall).box((430, d * .8 + 40, 25), (w / 2 + 190, 0, 280), roof).box((290, 10, 215), (w / 2 + 190, d * .4, 108), (.55, .55, .53))
    m.save(name, ('M_Prop', 'M_Glass'))


# ------------------------------------------------------------------------------------------- cars

def car(name, body, cabin, pillars, roof, length, width, wheels=(138, -138), lamp_z=74, grille=True, sign=False, tail=None, window=None):
    """Slots: 0 paint, 1 glass, 2 trim (vertex colours)."""
    black = (.012, .012, .014)
    arches = []
    for x in wheels:
        for s in (-1, 1):
            arches.append(lambda p, o, x=x, s=s: PRIM.append_cylinder(p, o, xf((x, s * (width / 2 + 12), 35), (90, 0, 0)), 43, 70, 28, 0, True, CENTER))
    m = Model()
    m.loft(body, cut=arches, power=5.2)
    m.loft(cabin, slot=1, power=4.6)
    for st in pillars: m.loft(st, power=4.6)
    if roof: m.loft(roof, power=5)
    if window: m.loft([(x, window[2], hi, a - 11, b - 11) for x, lo, hi, a, b in pillar(*window[:2], cabin, 2.6)], slot=1, power=7)   # rear window
    # underbody and arch liners
    m.box((length * .84, width * .62, 22), (0, 0, 30), black, slot=2)
    for x in wheels: m.box((92, width * .66, 44), (x, 0, 50), black, slot=2)
    front, rear = length / 2, tail or -length / 2
    for s in (-1, 1):
        m.box((16, 40, 11), (front - 10, s * (width * .5 - 30), lamp_z), (1, .95, .86), LAMP, 2, bevel=3, rot=(0, 0, s * 16))
        if tail:                                            # van: tall lamps beside two doors with windows
            m.box((5, 10, 44), (rear + 1, s * (width * .5 - 18), lamp_z + 22), (.75, .012, .008), LAMP, 2, bevel=2)
            m.box((3, 52, 46), (rear - .3, s * 32, 156), (.02, .025, .03), METAL, 2, bevel=1.2).box((2.4, 1.2, 130), (rear - .4, 0, 122), black, slot=2).box((4, 14, 3), (rear - 1, s * 10, 112), black, slot=2, bevel=1)
        else: m.box((9, 42, 12), (rear + 5, s * (width * .5 - 29), lamp_z + 9), (.75, .012, .008), LAMP, 2, bevel=2, rot=(0, 0, -s * 10))
        m.box((15, 20, 13), (62, s * (width * .5 + 8), 101), black, slot=2, bevel=4).box((16, 2, 3), (-8, s * (width * .5 + .2), 82), (.5, .5, .52), METAL, 2, bevel=.8)
        m.box((length * .5, 4, 9), (0, s * (width * .5 - 3), 27), black, slot=2, bevel=1.5)
        m.box((5, 17, 9), (front - 1.5, s * (width * .5 - 34), 44), (.9, .88, .8), METAL, 2, bevel=2)      # fog lamps
        m.box((4, 15, 5), (rear + 1.5, s * (width * .5 - 30), 45), (.6, .015, .01), METAL, 2, bevel=1)     # reflectors
    if grille:
        m.box((8, width * .48, 15), (front - 3, 0, lamp_z - 16), black, slot=2, bevel=2)
        for i in range(4): m.box((2, width * .46, 1.2), (front + 1.4, 0, lamp_z - 21 + i * 3.4), (.5, .5, .52), METAL, 2)
    m.box((12, width * .80, 13), (front - 6, 0, 40), black, slot=2, bevel=3).box((12, width * .80, 13), (rear + 6, 0, 43), black, slot=2, bevel=3)
    m.box((1.5, 46, 12), (rear + .2, 0, 62), (.78, .78, .74), slot=2).box((1.5, 46, 12), (front + .8, 0, 41), (.78, .78, .74), slot=2)
    for y in (-46, -57): m.cyl(3.6, 9, (rear + 4, y, 30), (.42, .42, .44), METAL, rot=(0, 90, 0), steps=16)   # exhaust
    if sign: m.box((24, 62, 16), (-20, 0, 157), (1, .72, .2), LAMP, 2, bevel=4).box((28, 66, 3), (-20, 0, 148), black, slot=2)
    m.save(name, ('M_Paint', 'M_Glass', 'M_Prop'))


def pillar(x0, x1, cabin, grow=1.2):
    """A painted band over the cabin glass between two x positions."""
    def at(x):
        for a, b in zip(cabin, cabin[1:]):
            if a[0] <= x <= b[0]:
                t = (x - a[0]) / (b[0] - a[0])
                return [p + (q - p) * t for p, q in zip(a, b)]
        return list(cabin[-1])
    out = []
    for x in sorted({x0, x1, *[s[0] for s in cabin if x0 < s[0] < x1]}):
        s = at(x)
        out.append((x, s[1], s[2] + grow, s[3] + grow, s[4] + grow))
    return out


def cars():
    sedan = [(-226, 44, 78, 66), (-220, 34, 92, 80), (-200, 27, 99, 89), (-150, 23, 102, 92), (-60, 21, 99, 93), (60, 21, 97, 93), (130, 23, 92, 92), (180, 27, 85, 89), (212, 32, 76, 82), (226, 42, 66, 68)]
    cab = [(-176, 92, 98, 74, 72), (-140, 90, 124, 80, 68), (-100, 90, 142, 82, 64), (-50, 90, 148, 83, 63), (0, 90, 146, 83, 63), (36, 90, 136, 82, 64), (72, 88, 116, 80, 68), (104, 86, 92, 76, 74)]
    bands = [pillar(-176, -108, cab), pillar(-30, -20, cab), pillar(34, 41, cab)]
    roof = [(-112, 134, 143, 62), (-100, 138, 146, 64), (-50, 142, 151, 64), (0, 141, 149.5, 64), (30, 134, 141, 63), (38, 131, 137, 61)]
    car('SM_Sedan', sedan, cab, bands, roof, 452, 186, window=(-160, -117, 107))
    car('SM_Taxi', sedan, cab, bands, roof, 452, 186, sign=True, window=(-160, -117, 107))

    hatch = [(-196, 44, 82, 66), (-190, 34, 98, 80), (-172, 27, 104, 88), (-110, 23, 104, 90), (0, 21, 101, 91), (100, 23, 97, 90), (160, 27, 90, 87), (190, 32, 80, 80), (204, 42, 70, 66)]
    cab = [(-186, 96, 112, 74, 70), (-172, 94, 136, 78, 66), (-130, 94, 152, 80, 64), (-60, 94, 157, 81, 63), (0, 94, 154, 81, 63), (34, 92, 142, 80, 64), (70, 90, 120, 78, 67), (98, 88, 96, 74, 72)]
    car('SM_Hatch', hatch, cab, [pillar(-186, -140, cab), pillar(-52, -42, cab), pillar(30, 38, cab)],
        [(-168, 138, 146, 60), (-130, 146, 155, 64), (-60, 151, 160, 64), (0, 149, 157, 64), (26, 142, 149, 62), (34, 138, 145, 60)], 400, 182, wheels=(128, -122), lamp_z=78, window=(-185, -170, 109))

    suv = [(-222, 50, 96, 70), (-216, 38, 112, 84), (-196, 32, 118, 92), (-120, 30, 120, 95), (0, 28, 118, 95), (110, 30, 114, 95), (180, 34, 108, 92), (212, 40, 98, 86), (224, 50, 84, 72)]
    cab = [(-212, 112, 128, 80, 76), (-200, 110, 160, 84, 72), (-150, 110, 174, 86, 70), (-50, 110, 178, 87, 70), (10, 110, 175, 87, 70), (48, 108, 160, 86, 71), (84, 106, 130, 84, 75), (104, 104, 110, 80, 78)]
    car('SM_SUV', suv, cab, [pillar(-212, -196, cab), pillar(-120, -108, cab), pillar(-34, -22, cab), pillar(44, 52, cab)],
        [(-200, 158, 168, 68), (-150, 168, 178, 70), (-50, 173, 183, 71), (10, 170, 180, 71), (42, 160, 168, 69), (50, 156, 163, 67)], 446, 190, lamp_z=92, window=(-211, -194, 124))

    van = [(-232, 46, 196, 84), (-228, 34, 210, 92), (-200, 30, 216, 96), (40, 28, 216, 96), (70, 28, 206, 96), (84, 28, 124, 96), (150, 30, 112, 94), (196, 34, 100, 88), (212, 44, 84, 74)]
    cab = [(44, 110, 204, 93, 88), (70, 108, 200, 93, 87), (104, 106, 158, 91, 87), (136, 104, 112, 88, 86)]
    car('SM_Van', van, cab, [pillar(44, 58, cab, 4), pillar(88, 94, cab, 1.4)], None, 440, 192, lamp_z=84, tail=-232)


def shared(file, name):
    """Shapes that both editions read: everything after the = is JSON. sync_workdir.ps1 puts copies next to this file."""
    here = os.path.dirname(os.path.abspath(__file__))
    path = next(p for p in (os.path.join(here, file), os.path.join(here, '..', '..', 'site', 'play', file)) if os.path.exists(p))
    with open(path, encoding='utf-8') as f:
        return json.loads(f.read().split(f'export const {name} =', 1)[1].rstrip().rstrip(';'))


def lean(r):
    """The angles of the browser edition as in xf()."""
    return -r[0], r[1], r[2]


def trucks():
    """Motorcycles, trucks, trailers, rovers and their wheels. The shapes are shared with the browser edition (site/play/cars.mjs). Slots as in car(); a wheel has only the trim."""
    shapes = shared('cars.mjs', 'SHAPES')
    finish = {'metal': METAL, 'lamp': LAMP, 'head': LAMP, 'tail': LAMP}

    def shape(parts, only, detail):
        """detail: 2 near, 1 without rounded edges, 0 only what can be seen from far away."""
        m = Model()
        for kind, *a in parts:
            what = a[{'box': 3, 'cyl': 4, 'ball': 3, 'ring': 4, 'loft': 2}[kind]]
            slot = 0 if only else {'paint': 0, 'tint': 0, 'glass': 1}.get(what, 2)
            look = {'finish': finish.get(what, PAINTED), 'slot': slot}
            if kind == 'box':
                size, at, color, _, edge, *turn = a
                if not detail and max(size) < 34: continue
                edge = min(edge, min(size) * .45) if detail == 2 or (detail and edge >= 5) else 0
                m.box(size, at, color, bevel=edge, rot=lean(turn[0]) if turn else (0, 0, 0), fine=2 if edge >= 4 and detail == 2 else 1, **look)
            elif kind == 'cyl':
                r, h, at, color, _, top, rot, steps = a
                if not detail and max(2 * r, h) < 34: continue
                m.cyl(r, h, at, color, rot=lean(rot), top=top, steps=(5, max(6, steps // 2), steps)[detail], **look)
            elif kind == 'ball':
                r, at, color, _, steps = a
                if not detail and max(r) < 12: continue
                m.ball(1, at, color, scale=r, steps=(2, max(2, steps // 4), max(3, steps // 2))[detail], **look)
            elif kind == 'ring':
                R, r, at, color, _, rot, steps = a
                if not detail and R < 20: continue
                m.add(lambda p, o: PRIM.append_torus(p, o, xf(at, lean(rot)), G.GeometryScriptRevolveOptions(), R, r, (10, steps // 2, steps)[detail], (3, 4, 7)[detail], CENTER), color, look['finish'], slot, 60)
            else:
                stations, color, _, power, n = a[:5]
                m.loft(stations, color, power=power, n=(10, 16, n)[detail], **look)
        return m

    for name, parts in shapes.items():
        only = name.startswith('Wheel')
        near = shape(parts, only, 2)
        asset, last, far = near.save('SM_' + name, ('M_Prop',) if only else ('M_Paint', 'M_Glass', 'M_Prop')), near.mesh.get_triangle_count(), []
        for m in (shape(parts, only, 1), shape(parts, only, 0)):
            if m.mesh.get_triangle_count() * 2 < last: far.append(m); last = m.mesh.get_triangle_count()
        if far: far_shapes(asset, far, (.22, .06) if len(far) > 1 else (.12,))


# What stands in, on and at the houses in space (site/play/base.mjs) and the shape of the other maps whose place it takes: SM_InShelf and SM_Base_InShelf (TTArt::HouseMesh).
IN_SPACE = {
    'M_Interior': {'shelf': 'InShelf', 'island': 'InIsland', 'counter': 'InCounter', 'table': 'InTable', 'sofa': 'InSofa', 'crates': 'InCrates', 'plant': 'InPlant', 'bed': 'InBed', 'locker': 'InLocker', 'stairs': 'InStairs',
                   'rug': 'InRug', 'picture': 'InPicture', 'print': 'InPrint', 'clock': 'InClock', 'radiator': 'InRadiator', 'curtain': 'InCurtain', 'blind': 'InBlind', 'switch': 'InSwitch', 'extinguisher': 'InExtinguisher',
                   'vent': 'InVent', 'mat': 'InMat', 'notice': 'InNotice', 'pendant': 'InPendant'},
    'M_Detail': {'unit': 'RoofUnit', 'tank': 'WaterTank', 'solar': 'RoofSolar', 'seat': 'Bench', 'garden': 'RoofGarden', 'duct': 'RoofDuct', 'skylight': 'RoofSkylight', 'mast': 'RoofMast', 'rooftable': 'RoofTable', 'hutframe': 'HutFrame',
                 'hood': 'TrimHood', 'flowers': 'TrimFlowers', 'awning': 'TrimAwning', 'visor': 'TrimBlind', 'porch': 'TrimPorch', 'pipe': 'TrimPipe', 'cooler': 'TrimCooler', 'walllamp': 'TrimLamp', 'escape': 'TrimEscape', 'fin': 'TrimFin',
                 'belt': 'TrimBelt', 'pier': 'TrimPier', 'dish': 'TrimDish', 'grille': 'TrimVent', 'spots': 'TrimSpots', 'strut': 'TrimStrut'},
    'M_Prop': {'doorframe': 'DoorFrame', 'doorleaf': 'DoorLeaf', 'ceilinglamp': 'InLamp'}}


def bases():
    """Houses on the Moon and on Mars. Finish 0.75 = in the colour of the instance, see TINT."""
    shapes = shared('base.mjs', 'BASE')
    if set(shapes) != {name for names in IN_SPACE.values() for name in names}:
        raise RuntimeError('base.mjs and IN_SPACE do not have the same shapes')

    def shape(parts, material, detail, small=0):
        """detail: 2 near, 1 without rounded edges, 0 without what is smaller than small."""
        m = Model()
        for kind, *a in parts:
            size, at, color, what = (a[0], a[1], a[2], a[3]) if kind in ('box', 'ball') else ((a[0], a[0], a[1]) if kind == 'cyl' else (a[0], a[0], a[1]), *a[2:5])
            if not detail and max(size) * (1 if kind == 'box' or (kind == 'cyl' and a[1] > a[0]) else 2) < small: continue
            window = what == 'glass' and material == 'M_Prop'
            if what == 'glass' and not window: color = [v * .5 for v in color]      # only dark and smooth
            look = {'finish': {'metal': METAL, 'glass': METAL, 'lamp': LAMP, 'tint': PAINTED if material == 'M_Prop' else TINT}.get(what, PAINTED), 'slot': 1 if window else 0}
            if kind == 'box':
                edge, turn = a[4], a[5] if len(a) > 5 else (0, 0, 0)
                m.box(size, at, color, bevel=min(edge, min(size) * .45) if detail == 2 else 0, rot=lean(turn), fine=1, **look)
            elif kind == 'cyl':
                r, h, _, _, _, top, turn, steps = a
                m.cyl(r, h, at, color, rot=lean(turn), top=top, steps=(6, max(6, steps // 2), steps)[detail], **look)
            elif kind == 'ball':
                m.ball(1, at, color, scale=size, steps=(2, max(2, a[4] // 4), max(3, a[4] // 2))[detail], **look)
            else:
                R, r, _, _, _, turn, steps = a
                m.add(lambda p, o: PRIM.append_torus(p, o, xf(at, lean(turn)), G.GeometryScriptRevolveOptions(), R, r, (8, max(8, steps // 2), steps)[detail], (3, 4, 7)[detail], CENTER), color, look['finish'], look['slot'], 60)
        return m

    for material, names in IN_SPACE.items():
        for name, old in names.items():
            near = shape(shapes[name], material, 2)
            asset, last, far = near.save('SM_Base_' + old, ('M_Prop', 'M_Glass') if name == 'doorleaf' else (material,)), near.mesh.get_triangle_count(), []
            if material != 'M_Detail' or last < 400: continue      # rooms are only drawn from close by
            for m in (shape(shapes[name], material, 1), shape(shapes[name], material, 0, 40)):
                if 0 < m.mesh.get_triangle_count() * 2 < last: far.append(m); last = m.mesh.get_triangle_count()
            if far: far_shapes(asset, far, (.2, .06) if len(far) > 1 else (.12,))


def wheel():
    """Tyre and five-spoke rim. Axis along Y, outside towards +Y, radius 35."""
    m = Model()
    prof = [(22, -11), (33, -11.5), (34.6, -9.5), (35, -6), (35, 6), (34.6, 9.5), (33, 11.5), (22, 11)]
    n, verts, tris = 36, [], []
    for i in range(n):
        a = 2 * math.pi * i / n
        verts += [(math.cos(a) * r, y, math.sin(a) * r) for r, y in prof]
    k = len(prof)
    for i in range(n):
        for j in range(k):
            a, b = i * k + j, i * k + (j + 1) % k
            c, d = ((i + 1) % n) * k + j, ((i + 1) % n) * k + (j + 1) % k
            tris += [(a, c, b), (b, c, d)]
    m.add(lambda p, o: add_buffers(p, verts, tris), (.014, .014, .015), smooth=45)
    m.cyl(23.5, 3, (0, 8.6, 0), (.03, .03, .033), METAL, rot=(90, 0, 0), steps=30)
    m.cyl(23.4, 2, (0, -9, 0), (.02, .02, .02), rot=(90, 0, 0), steps=30)
    for i in range(5):
        a = 72 * i
        r = math.radians(a)
        m.box((19, 4, 5.4), (math.cos(r) * 13, 10, math.sin(r) * 13), (.55, .56, .58), METAL, bevel=1.2, rot=(0, a, 0))
    m.add(lambda p, o: PRIM.append_torus(p, o, xf((0, 11.6, 0), (90, 0, 0)), G.GeometryScriptRevolveOptions(), 22.6, 1.5, 36, 8, CENTER), (.55, .56, .58), METAL)
    m.cyl(4.6, 4, (0, 13, 0), (.50, .51, .53), METAL, rot=(90, 0, 0))
    m.save('SM_Wheel')


def people_props():
    m = Model()                                             # cap: origin = crown of the head, visor towards +X
    m.add(lambda p, o: PRIM.append_sphere_box(p, o, xf((0, 0, -4), (0, 0, 0), (1.12, 1, .82)), 10.6, 9, 9, 9, CENTER), (1, 1, 1), smooth=80)
    m.box((11, 15, 1.2), (14, 0, -6), (1, 1, 1), bevel=.5, rot=(0, -10, 0))
    m.save('SM_Cap', ('M_Solid',))

    m = Model().box((11, 46, 5), (0, 0, 0), (.02, .02, .022), bevel=1.5)                         # police light bar (lamps are separate)
    m.box((24, 120, 4), (0, 0, -4), (.03, .03, .035), METAL, bevel=1)
    m.save('SM_LightBar')

    gold, dark = (.95, .52, .06), (.05, .045, .04)
    m = Model().box((80, 54, 40), (0, 0, 0), (.06, .06, .07), METAL, bevel=3)                    # the Bitcoin vault case
    for x in (-30, 30): m.box((7, 57, 43), (x, 0, 0), gold, METAL, bevel=1)
    for x in (-39, 39):
        for y in (-26, 26): m.box((6, 6, 44), (x, y, 0), gold, METAL, bevel=1.5)
    m.box((82, 56, 2.4), (0, 0, 8), (1, .55, .08), LAMP).box((16, 4, 12), (0, 28, 6), gold, METAL, bevel=1).box((26, 3, 5), (0, 0, 24), dark, METAL, bevel=1)
    m.save('SM_Vault')

    m = Model().cyl(26, 4, (0, 0, -2), gold, METAL, steps=40).cyl(21, 5, (0, 0, -2.5), (.30, .13, .015), METAL, steps=40)   # coin with a B
    for s in (-1, 1):
        z, ink = 3 * s, (1, .62, .16)
        m.box((4, 26, 2), (-6, 0, z), ink, LAMP)                                              # an upright B with the two ticks
        for y in (-11, 0, 11): m.box((13, 3.6, 2), (0, y, z), ink, LAMP)
        for y in (-5.5, 5.5): m.box((3.8, 8.5, 2), (7, y, z), ink, LAMP)
        for y in (-14.5, 14.5):
            for x in (-2.5, 3): m.box((2.4, 4, 2), (x, y, z), ink, LAMP)
    m.save('SM_Coin')

    m = Model().box((50, 34, 28), (0, 0, 0), (.055, .065, .05), METAL, bevel=2.5).box((51, 7, 29), (0, 0, 0), (.02, .02, .02), METAL, bevel=1)
    m.box((6, 35.4, 5), (-14, 0, 6), STEEL, METAL).box((6, 35.4, 5), (14, 0, 6), STEEL, METAL)
    m.save('SM_AmmoCase')
    m = Model().box((46, 32, 26), (0, 0, 0), (.82, .82, .80), bevel=4)
    for s in (-1, 1): m.box((18, 1, 6), (0, s * 16.2, 0), (.75, .02, .02)).box((6, 1, 18), (0, s * 16.2, 0), (.75, .02, .02))
    m.box((18, 6, 1), (0, 0, 13.2), (.75, .02, .02)).box((6, 18, 1), (0, 0, 13.2), (.75, .02, .02)).box((16, 4, 4), (0, 0, 15), DARK, bevel=1)
    m.save('SM_MedKit')
    m = Model()                                             # two bundles of notes and a few coins
    for z, a in ((-8, 0), (1, 17)): m.box((17, 36, 7.5), (0, 0, z), (.05, .16, .06), rot=(0, 0, a), bevel=.6).box((18, 6, 8.3), (0, 0, z), (.62, .58, .42), rot=(0, 0, a))
    for x, y, z in ((2, 10, 5), (-3, 6, 7), (4, -10, 5)): m.cyl(2.6, 1.4, (x, y, z), gold, METAL, steps=12)
    m.save('SM_Cash')

    # Goods for the bag (TTBagLogic.h).
    m = Model().cyl(17, 7, (0, 0, -13), (.60, .33, .12), steps=28, top=18).cyl(17.6, 4, (0, 0, -6), (.30, .10, .05), steps=28).cyl(19, 3, (0, 0, -2), (.25, .52, .14), steps=14)
    m.cyl(18, 1.6, (0, 0, 1), (.95, .62, .10), steps=4).ball(17.6, (0, 0, 2), (.72, .42, .16), scale=(1, 1, .62), steps=12)    # a sandwich in a round roll
    for x, y in ((0, 0), (8, 3), (-7, 5), (2, -9), (-4, -6), (4, 9)): m.ball(1.1, (x, y, 2 + 10.9 * (1 - (x * x + y * y) / 310) ** .5), (.95, .88, .66), scale=(1, 1.5, .7), steps=3)
    m.save('SM_Meal')
    m = Model().cyl(10, 26, (0, 0, -17), (.75, .24, .04), steps=28).cyl(10.3, 14, (0, 0, -12), (.88, .86, .80), steps=28).cyl(10.5, 2.4, (0, 0, -4), (.06, .22, .55), steps=28)
    m.cyl(8.5, 9, (0, 0, 9), (.86, .87, .90), steps=22)        # painkillers
    m.save('SM_Pills')
    m = Model().cyl(7.6, 33, (0, 0, -18), (.88, .86, .80), steps=28, top=10.4).cyl(8.6, 14, (0, 0, -9), (.36, .20, .09), steps=28, top=10.0)
    m.cyl(11, 2.6, (0, 0, 14), (.05, .30, .19), steps=28).cyl(9.4, 3, (0, 0, 16.4), (.05, .30, .19), steps=28, top=8.8).box((2.6, 1.4, .6), (6.4, 0, 19.5), DARK)
    m.save('SM_Coffee')                                     # a paper cup
    m = Model().ball(15, (0, 0, -2), (.95, .42, .04), scale=(1, 1, .94), steps=14).cyl(1.1, 6, (0, 0, 11), (.22, .13, .05), steps=8).ball(6, (0, 6, 15.5), (.14, .45, .10), scale=(.55, 1, .16), steps=6)
    m.save('SM_Vitamins')                                   # an orange
    m = Model().cyl(15, 22, (0, 0, -16), (.72, .45, .10), METAL, steps=28).cyl(15.5, 5, (0, 0, -8), (1, .5, .08), LAMP, steps=28).cyl(15, 9, (0, 0, 6), (.72, .45, .10), METAL, steps=28, top=5)
    m.cyl(4.6, 5, (0, 0, 15), DARK, steps=16).cyl(2.4, 27, (0, 11, 4), (.72, .45, .10), METAL, steps=12, top=1.3, rot=(38, 0, 0))
    for z in (-10, 3): m.box((2.4, 9, 2.4), (0, -18, z), (.72, .45, .10), METAL)
    m.box((2.4, 2.4, 15.4), (0, -22, -3.5), (.72, .45, .10), METAL)
    m.save('SM_Oil')                                        # a can of torch oil

    # Things of the side jobs. A page of the lost song, on both sides four lines with a note on each.
    ink = (.04, .04, .05)
    m = Model().box((1.2, 30, 42), (0, 0, 0), (.86, .82, .70))
    for s in (-1, 1):
        for k in range(4): m.box((.4, 24, 1.2), (s * .7, 0, 12 - 9 * k), ink).box((.5, 3, 3), (s * .8, -8 + 5 * (k * 3 % 4), 13.5 - 9 * k), ink)
    m.save('SM_Page')
    m = Model().box((24, 36, 26), (0, 0, 14), (.06, .07, .08), METAL, bevel=1.5)                  # a hidden transmitter with an aerial; it stands on the floor
    m.cyl(1, 80, (0, 12, 22), (.30, .30, .32), METAL, steps=10).ball(4.5, (0, 12, 104), (1, .06, .03), LAMP).box((1, 16, 8), (12.4, -6, 17), (.1, 1, .35), LAMP)
    m.save('SM_Beacon')
    m = Model().box((20, 34, 10), (0, 0, 5), (.42, .06, .05), bevel=1.2).box((17, 31, 1.2), (0, 0, 10.5), (.50, .48, .44), METAL, bevel=.4).box((10, 17, 1), (-2, 0, 11.3), (.03, .03, .035), bevel=.3)
    for y in (-4.2, 4.2): m.cyl(2.5, .7, (-2, y, 11.8), (.85, .82, .74), steps=14).cyl(1, 1, (-2, y, 11.9), DARK, steps=6)     # a small recorder with a cassette: Rosa's tapes
    for k in range(5): m.box((2.8, 3.6, 1.8), (7, -10 + 5 * k, 11.8), (.75, .10, .06) if k == 3 else (.12, .12, .13), bevel=.3)
    m.box((1.4, 30, 2), (-11.5, 0, 13), (.12, .12, .13), bevel=.5).ball(1.2, (3, 12, 11.6), (1, .08, .05), LAMP)
    for y in (-15, 15): m.box((2, 2, 7), (-10.5, y, 10), (.12, .12, .13), bevel=.4)
    m.save('SM_Tape')
    m = Model()                                             # a clock bomb: an alarm clock between two cartridges of light
    for y in (-17, 17): m.cyl(11, 42, (0, y, 3), (.62, .28, .05), METAL, steps=24).cyl(11.4, 4, (0, y, 14), (1, .5, .08), LAMP, steps=24).cyl(11.4, 4, (0, y, 30), (1, .5, .08), LAMP, steps=24)
    m.box((12, 50, 5), (0, 0, 24), DARK, bevel=1).ball(15, (2, 0, 32), gold, METAL, scale=(.7, 1, 1)).ball(11, (9, 0, 32), (.85, .82, .70), scale=(.4, 1, 1))
    m.box((1.2, 2, 9), (14.2, 0, 35), DARK).box((1.2, 7, 2), (14.2, 2.5, 32), DARK).ball(3.5, (0, 0, 50), (1, .08, .04), LAMP)
    m.save('SM_Bomb')
    glass = (1.0, .56, .16)                                 # an old lantern that somebody has lit; it stands on the floor
    m = Model().box((20, 20, 5), (0, 0, 2.5), DARK, METAL, bevel=1).box((13, 13, 24), (0, 0, 19), glass, LAMP, bevel=1).box((21, 21, 4), (0, 0, 34), DARK, METAL, bevel=1)
    m.cyl(7, 5, (0, 0, 36), DARK, METAL, top=2.5, steps=12)
    for x in (-8, 8):
        for y in (-8, 8): m.cyl(1, 28, (x, y, 5), DARK, METAL, steps=8)
    for y in (-6, 6): m.box((1.2, 1.2, 9), (0, y, 44), DARK, METAL)
    m.box((1.2, 13, 1.2), (0, 0, 48.5), DARK, METAL)
    m.save('SM_Lantern')
    m = Model().box((2, 6, 58), (0, 0, 10), gold, METAL, bevel=.6).box((2.1, 15, 8), (0, 0, 34), gold, METAL, bevel=.6)   # the hour hand of the city clock
    m.ball(9, (0, 0, -18), gold, METAL, scale=(.3, 1, 1)).cyl(2.4, 5, (-2.5, 0, -18), DARK, METAL, rot=(0, -90, 0), steps=12)
    m.save('SM_Hand')

    m = Model().cyl(2.0, 40, (0, 0, -20), (.10, .06, .035), top=2.9, steps=10).cyl(4.4, 9, (0, 0, 18), gold, METAL, top=5.6, steps=14).ball(4.8, (0, 0, 30), (1, .62, .18), LAMP, scale=(1, 1, 1.5))
    m.save('SM_Torch')                                      # the Time Torch

    blue = (.10, .75, 1.0)
    m = Model().box((34, 3, 22), (0, 0, 0), (.06, .07, .09), METAL, bevel=1).box((35, 3.4, 3), (0, 0, 5), blue, LAMP)        # key card
    m.box((8, 3.6, 7), (-9, 0, -4), gold, METAL, bevel=.6)
    for k in range(3): m.box((11, 3.5, 1.4), (7, 0, -2 - 3 * k), blue, LAMP)
    m.save('SM_KeyCard')

    m = Model()                                             # a third of the coin with a broken edge
    edge = [(0, 0)] + [(26 * math.cos(math.radians(t)), 26 * math.sin(math.radians(t))) for t in range(30, 151, 8)]
    edge[0] = (1.5, -2)
    def wedge(p, o, z0=-3, z1=3):
        n = len(edge)
        v = [(x, 0 * z0 + z0, y - 13) for x, y in edge] + [(x, z1, y - 13) for x, y in edge]
        t = []
        for k in range(1, n - 1): t += [(0, k, k + 1), (n, n + k + 1, n + k)]
        for k in range(n):
            j = (k + 1) % n
            t += [(k, n + k, j), (j, n + k, n + j)]
        add_buffers(p, v, t)
    m.add(wedge, gold, METAL, smooth=20)
    for s in (-1, 1): m.box((20, 1, 3), (0, s * 3.4, 3), (1, .62, .16), LAMP).box((3, 1, 9), (3, s * 3.4, -1), (1, .62, .16), LAMP)
    m.save('SM_CoinPiece')


def smg():
    """A short machine pistol: barrel along +Y, the pistol grip at the origin (as the weapons of the template)."""
    dark, mid, black = (.045, .047, .052), (.13, .135, .145), (.016, .016, .018)
    m = Model()
    m.box((4.0, 27, 6.6), (0, 6.5, 6.2), mid, METAL, bevel=.9)                                    # receiver
    m.box((3.2, 25, 1.4), (0, 6.5, 10.0), dark, METAL, bevel=.4)                                  # rail
    for k in range(9):
        m.box((3.6, 1.1, .7), (0, -4 + k * 2.6, 10.9), dark, METAL)
    m.box((4.6, 13, 5.4), (0, 25.5, 6.2), dark, METAL, bevel=1.1)                                 # shroud
    for k in range(4):
        m.box((4.9, 1.5, 2.0), (0, 21 + k * 3, 6.8), black, bevel=.4)
    m.cyl(1.15, 8, (0, 31, 6.4), mid, METAL, rot=(90, 0, 0), steps=18)                           # barrel and brake
    m.cyl(1.7, 3.6, (0, 36.4, 6.4), dark, METAL, rot=(90, 0, 0), steps=18)
    m.box((3.0, 5.0, 11.5), (0, -1.6, -3.0), black, bevel=1.1, rot=(14, 0, 0))                   # grip
    m.box((.8, 7.5, .7), (0, 4.6, -1.0), dark, METAL, bevel=.2)                                   # guard and trigger
    m.box((.8, .8, 3.6), (0, 8.1, .8), dark, METAL, bevel=.2)
    m.box((.7, .9, 2.6), (0, 3.6, 1.0), dark, METAL, bevel=.2, rot=(12, 0, 0))
    m.box((3.0, 5.4, 4.4), (0, 12.0, 1.4), mid, METAL, bevel=.6)                                  # magazine, slightly bent
    m.box((2.4, 4.2, 10.5), (0, 12.4, -4.2), dark, METAL, bevel=.4, rot=(-4, 0, 0)).box((2.4, 4.2, 9.5), (0, 13.9, -12.4), dark, METAL, bevel=.4, rot=(-13, 0, 0)).box((2.8, 4.8, 1.2), (0, 15.2, -17.2), black, bevel=.3, rot=(-13, 0, 0))
    m.box((2.6, 3.4, 7.4), (0, 24.6, -.4), black, bevel=1.0, rot=(8, 0, 0))                       # front grip
    for x in (-1.5, 1.5):                                                                         # folding stock
        m.box((.8, 17, 1.1), (x, -14.5, 7.6), dark, METAL, bevel=.3)
    m.box((4.0, 1.6, 9.0), (0, -23.2, 5.0), black, bevel=.7)
    m.box((3.2, 4.2, .9), (0, 2, 11.6), black, METAL, bevel=.3)                                   # small sight
    m.box((.5, 3.6, 2.6), (-1.5, 2, 13.0), black, METAL, bevel=.2).box((.5, 3.6, 2.6), (1.5, 2, 13.0), black, METAL, bevel=.2).box((3.4, 3.6, .5), (0, 2, 14.4), black, METAL, bevel=.2)
    m.box((1.0, 3.2, 1.0), (2.3, 13.5, 8.2), black, METAL, bevel=.3)                              # bolt handle
    m.save('SM_SMG', ('M_GunPlain',))


def blasts():
    """A grenade in the palm, a bazooka (its tube lies on the shoulder) and its rocket. Measures as in the browser edition (site/play/shapes.mjs); weapons point along +Y, the rocket flies along +X."""
    dark, mid, black, olive, band = (.045, .047, .052), (.13, .135, .145), (.016, .016, .018), (.075, .095, .035), (.62, .45, .05)
    m = Model()
    m.ball(1, (0, 3, 0), olive, scale=(3.3, 3.3, 4.2), steps=10).cyl(3.38, .7, (0, 3, .3), band, steps=28)
    for k in (-1, 0, 1): m.cyl(3.36 - abs(k) * .22, .25, (0, 3, k * 1.7 - .4), black, steps=28)
    m.cyl(1.5, 2.2, (0, 3, 3.4), mid, METAL).cyl(1.9, .9, (0, 3, 5.2), mid, METAL)
    m.box((1.2, 1.5, 6.4), (0, 5.7, 3.0), mid, METAL, bevel=.3, rot=(-24, 0, 0))                    # lever
    for k in range(10):                                                                           # the ring of the pin
        a = math.radians(36 * k); m.box((.35, 1.0, .35), (2.6 + 1.3 * math.cos(a), 3, 5.4 + 1.3 * math.sin(a)), dark, METAL)
    m.save('SM_Grenade', ('M_GunPlain',))

    def bar(m, h, r, y, z, color, finish=METAL, top=None, steps=24): m.cyl(r, h, (0, y, z), color, finish, rot=(90, 0, 0), top=top, steps=steps)
    m = Model()
    bar(m, 116, 5.4, -62, 11, olive, PAINTED, steps=32)
    bar(m, .6, 4.7, 53.7, 11, black, PAINTED)                                                     # dark inside of the muzzle
    for y, r, h in ((50, 6.3, 5), (14, 6.1, 4), (-30, 6.1, 4)): bar(m, h, r, y, 11, dark)
    bar(m, 15, 8.6, -77, 11, dark, top=5.4); bar(m, .6, 7.6, -77.4, 11, black, PAINTED)           # cone for the exhaust
    m.box((3.2, 4.6, 12), (0, -1, -1), black, bevel=1.0, rot=(12, 0, 0)).box((3.2, 4.6, 11), (0, 23, 0), black, bevel=1.0, rot=(-8, 0, 0))
    m.box((2, 10, 1), (0, 5, 1), dark, METAL, bevel=.2).box((.8, .9, 2.6), (0, 3.4, 3.0), dark, METAL, bevel=.2, rot=(-12, 0, 0)).box((4.4, 14, 3.4), (0, -22, 4.4), black, bevel=1.2)
    m.box((3, 12, 4.6), (5.4, 10, 18.4), dark, METAL, bevel=.8).box((2.2, 2, 5), (4.4, 10, 15), dark, METAL, bevel=.3).box((2, .6, 3), (5.4, 16.2, 18.4), (.1, .35, .5), METAL)
    for s in (-1, 1): m.box((.4, 9, 2.6), (s * 5.35, 36, 11), band)
    m.save('SM_Bazooka', ('M_GunPlain',))

    m = Model()
    def along(h, r, x, color, finish=METAL, top=None): m.cyl(r, h, (x, 0, 0), color, finish, rot=(0, -90, 0), top=top, steps=20)
    along(44, 3.4, -30, olive, PAINTED); along(12, 5.0, 14, olive, PAINTED); along(1.6, 5.1, 17, band, PAINTED); along(15, 5.0, 26, (.42, .06, .035), PAINTED, top=.6); along(3, 2.4, -33, dark)
    for a in range(0, 360, 90):
        m.box((11, .5, 4.4), (-24, 4.6 * math.sin(math.radians(a)), 4.6 * math.cos(math.radians(a))), mid, METAL, rot=(a, 0, 0))
    m.save('SM_Rocket', ('M_GunPlain',))


def sniper():
    """A long rifle with a telescope, a bolt at the side and two legs folded up below the barrel. Measures as in the browser edition (site/play/shapes.mjs)."""
    dark, mid, black, sand = (.045, .047, .052), (.13, .135, .145), (.016, .016, .018), (.16, .13, .075)
    m = Model()
    def bar(h, r, y, z, color, finish=METAL, top=None): m.cyl(r, h, (0, y, z), color, finish, rot=(90, 0, 0), top=top, steps=24)
    bar(62, 1.35, 30, 6.4, dark); bar(7, 2.1, 90, 6.4, mid); bar(1, 1.0, 96.6, 6.4, black, PAINTED)  # barrel, brake
    for y in (91.6, 94.0): m.box((4.4, .9, 1.6), (0, y, 6.4), black, METAL, bevel=.2)
    m.box((4.4, 34, 6), (0, 10, 6), mid, METAL, bevel=1.1).box((5, 36, 4.6), (0, 26, 2.9), sand, bevel=1.4).box((4.8, 12, 5.4), (0, -9, 3.6), sand, bevel=1.2).box((4.4, 24, 9.4), (0, -25, 1.6), sand, bevel=1.6, rot=(-5, 0, 0))
    m.box((4.6, 1.6, 12), (0, -37.4, 1.0), black, bevel=.6).box((3.6, 15, 2.4), (0, -24, 7.6), sand, bevel=.8).box((3.4, 5, 12), (0, -1.6, -3.4), sand, bevel=1.0, rot=(14, 0, 0))
    m.box((1, 7, .8), (0, 5, -1.4), dark, METAL, bevel=.2).box((1, .8, 3), (0, 8.4, .2), dark, METAL, bevel=.2).box((.7, .9, 2.6), (0, 3.8, .6), dark, METAL, bevel=.2, rot=(-12, 0, 0))
    m.box((3, 8, 7), (0, 14, -2.4), dark, METAL, bevel=.5, rot=(-4, 0, 0))                           # magazine
    m.box((6, 1.4, 1.4), (4.4, -1, 7.4), mid, METAL, bevel=.4).ball(1, (7.6, -1, 7.0), dark, scale=(1.3, 1.3, 1.3), steps=8)
    for s in (-1, 1): m.box((1.1, 24, 1.3), (s * 1.9, 44, 3.9), dark, METAL, bevel=.3).box((1.5, 2.2, 1.7), (s * 1.9, 56.5, 3.9), black, bevel=.4)
    for k in range(5): m.box((5.15, 2.2, .7), (0, 16 + k * 5, 3.4), black, bevel=.2)
    bar(27, 1.75, -4, 13.4, dark); bar(11, 2.9, 21, 13.4, dark, top=3.1); bar(7, 2.3, -11, 13.4, dark, top=2.0)                    # telescope
    bar(.4, 2.8, 32, 13.4, (.10, .22, .45)); bar(.4, 2.0, -11.3, 13.4, (.06, .14, .24))
    m.cyl(1.4, 2.4, (0, 6, 14.8), mid, METAL).box((2.4, 2, 1.4), (2.4, 6, 13.4), mid, METAL, bevel=.3)
    for y in (0, 13): m.box((3.4, 2.6, 4.4), (0, y, 10.8), mid, METAL, bevel=.5)
    m.save('SM_Sniper', ('M_GunPlain',))


def ruins():
    """What is left where a wall broke, as in the browser edition (site/play/shapes.mjs): edges of 100 x 100 cm with X through the wall, Y along the edge and Z into the hole;
    cracks on a wall that looks along +X; and what lies below. The colour comes from the instances (M_Ruin)."""
    rnd = random.Random(7)
    any_ = rnd.uniform

    def grey(a, b):
        v = any_(a, b)
        return v, v * any_(.96, 1.02), v * any_(.92, 1)

    m, y = Model(), -50.0                                          # stones and mortar
    m.box((99, 100, 3), (0, 0, 0), grey(.72, .8))                  # hides the cut through the wall
    while y < 48:
        w, h, deep = min(any_(9, 19), 52 - y), any_(3, 17), any_(72, 97)
        m.box((deep, w - .8, h + 6), (any_(-1, 1) * (97 - deep) / 2, y + w / 2, h / 2 - 3), grey(.75, 1.1), rot=(any_(-7, 7), 0, 0), bevel=1.2)
        y += w
    for _ in range(6):
        m.box((any_(20, 40), any_(5, 11), any_(4, 9)), (any_(-26, 26), any_(-46, 46), any_(8, 19)), grey(.7, 1.05), rot=(any_(-40, 40), any_(-20, 20), any_(-20, 20)), bevel=1)
    m.save('SM_RuinJag', ('M_Ruin',))

    m, y = Model(), -49.0                                          # splinters of steel and obsidian
    while y < 49:
        w, h = any_(7, 15), any_(6, 26)
        m.cyl(w * .62, h + 4, (any_(-22, 22), y + w / 2, -4), grey(.7, 1.15), top=.3, steps=3, rot=(any_(-26, 26), any_(-24, 24), any_(0, 90)))
        y += w * .72
    m.save('SM_RuinShard', ('M_Ruin',))

    m = Model()                                                    # twigs and leaves
    for _ in range(17):
        m.cyl(any_(.5, 1.3), any_(12, 34), (any_(-34, 34), any_(-46, 46), -4), (.17, .10, .055), top=.25, steps=5, rot=(any_(-48, 48), any_(-34, 34), 0))
    for k in range(11):
        m.ball(1, (any_(-26, 26), -48 + k * 9.6, any_(-1, 7)), (.10, .17, .05), scale=(any_(14, 26), any_(8, 14), any_(5, 10)), steps=4)
    m.save('SM_RuinTwig', ('M_Ruin',))

    for name, arms, far in (('SM_RuinCrack1', 6, 56), ('SM_RuinCrack2', 11, 72)):
        m = Model()

        def line(y0, z0, y1, z1, w):
            m.box((.5, math.hypot(y1 - y0, z1 - z0) + w * .6, w), (0, (y0 + y1) / 2, (z0 + z1) / 2), (.018, .016, .015), rot=(-math.degrees(math.atan2(z1 - z0, y1 - y0)), 0, 0))
        for k in range(arms):
            a, y, z, steps = (k + any_(-.3, .3)) / arms * 2 * math.pi, 0, 0, 5
            step = far * any_(.65, 1) / steps
            for s in range(steps):
                a += any_(-.55, .55)
                y1, z1, w = y + math.cos(a) * step, z + math.sin(a) * step, (1 - s / steps) * (1.3 if arms > 6 else .75) + .22
                line(y, z, y1, z1, w)
                if s == 2 or (arms > 6 and s == 1):
                    b, n = a + rnd.choice((-1, 1)) * any_(.7, 1.2), step * any_(.7, 1.3)
                    line(y1, z1, y1 + math.cos(b) * n, z1 + math.sin(b) * n, w * .55)
                y, z = y1, z1
        for _ in range(9 if arms > 6 else 0):                      # small pieces have come off
            y, z = any_(-30, 30), any_(-30, 30)
            line(y, z, y + any_(-9, 9), z + any_(-9, 9), any_(.8, 2.2))
        m.save(name, ('M_Ruin',))

    m = Model()
    m.ball(1, (0, 0, -1), grey(.5, .6), scale=(58, 48, 8), steps=6)
    for _ in range(24):
        a, r = any_(0, 6.283), math.sqrt(any_(0, 1)) * 60
        s = any_(5, 21) * (1.15 - r / 90)
        m.box((s * any_(.9, 1.7), s, s * any_(.5, .9)), (math.cos(a) * r, math.sin(a) * r * .85, s * .25 + (1 - r / 60) * any_(0, 13)), grey(.62, 1.1), rot=(any_(-28, 28), any_(-28, 28), any_(0, 180)), bevel=1)
    m.save('SM_RuinRubble', ('M_Ruin',))


def wear():
    """Clothing items. The shapes are shared with the browser edition (site/play/wear.mjs, x to the front); here in the space of the reference pose, y to the front."""
    here = os.path.dirname(os.path.abspath(__file__))
    path = next(p for p in (os.path.join(here, 'wear.mjs'), os.path.join(here, '..', '..', 'site', 'play', 'wear.mjs')) if os.path.exists(p))
    with open(path, encoding='utf-8') as f:
        shapes = json.loads(f.read().split('export const WEAR =', 1)[1])
    on_head = ('Beanie', 'HardHat', 'TopHat', 'Headphones', 'Shades', 'RoundGlasses', 'Goggles', 'Gloves', 'Shoes', 'SpaceHelmet', 'SpaceVisor', 'RideHelmet')

    def fit(x, half):
        """The chest of the mannequin stands 4 cm further out than that of the browser edition: front parts move, parts around the body grow."""
        if half > 9 and abs(x) < 5:
            return x + 2, half + 2
        t = min(1, max(0, x / 8))
        return x + 4 * t * t * (3 - 2 * t), half

    for name, parts in shapes.items():
        m = Model()
        for kind, *a in parts:
            if name not in on_head and kind not in ('cyl', 'lathe'):
                size, at = list(a[0]), list(a[1])
                k = 1 if kind == 'ball' else .5
                at[0], half = fit(at[0], size[0] * k)
                size[0] = half / k
                a[0], a[1] = size, at
            if kind == 'cyl':
                r, h, (x, y, z), color, top = a
                m.cyl(r, h, (-y, x, z), color or (1, 1, 1), slot=1 if color else 0, top=top, steps=28)
            elif kind == 'ball':
                (rx, ry, rz), (x, y, z), color = a
                m.ball(1, (-y, x, z), color or (1, 1, 1), slot=1 if color else 0, scale=(ry, rx, rz), steps=6 if max(rx, ry, rz) < 2 else 12)
            elif kind == 'lathe':
                _, profile, (x, y, z), color, wide = a
                m.lathe(profile, (-y, x, z), color or (1, 1, 1), slot=1 if color else 0, wide=wide, steps=40)
            else:
                (sx, sy, sz), (x, y, z), color, edge, *turn = a
                rx, ry, rz = turn[0] if turn else (0, 0, 0)   # about its own axes; every box turns about one of them
                m.box((sy, sx, sz), (-y, x, z), color or (1, 1, 1), slot=1 if color else 0, bevel=min(edge, min(sx, sy, sz) * .45), rot=(-ry, rx, rz))
        m.save('SM_Wear_' + name, ('M_Visor',) if name == 'SpaceVisor' else ('M_Solid', 'M_Prop'))


def machines():
    """Parts of the guard machines, modelled on the mannequin's reference pose: X to the side, +Y to the front, Z up."""
    dark, steel, shell = (.03, .033, .04), (.22, .23, .25), (.60, .62, .65)
    for name, plate, trim, boss, screen in (('SM_Android_Head', shell, steel, False, 0), ('SM_Android_Boss', (.05, .05, .055), gold_trim(), True, 4), *((f'SM_Android_Head{k}', shell, steel, False, k) for k in range(1, 5))):
        m = Model()                                         # pivot 165 cm up, as the human heads; slot 1 = light
        for k in range(5): m.cyl(4.6 - .1 * k, 1.5, (0, -2.4, -18 + 2.3 * k), dark if k % 2 else steel, METAL)
        m.cyl(1.0, 13, (2.9, 2.0, -17), steel, METAL).cyl(1.0, 13, (-2.9, 2.0, -17), steel, METAL)
        m.ball(1, (0, -1.4, 2.6), dark, METAL, scale=(7.2, 8.9, 8.8), steps=12)                               # skull
        m.ball(1, (0, -1.7, 4.0), plate, scale=(7.35, 9.0, 8.3), steps=12)                                    # dome
        m.ball(1, (0, 0.2, -3.2), plate, scale=(5.9, 7.6, 6.2), steps=12)                                     # jaw
        black = (.004, .004, .005)                                                                            # what M_Screen lights lies in slot 1; screen as in TTFace::Screen
        if screen == 0:                                                                                       # a slot from side to side
            m.ball(1, (0, .35, 1.0), black, METAL, scale=(7.55, 9.1, 2.6), steps=12).ball(1, (0, .5, 1.0), slot=1, scale=(7.5, 9.25, 2.1), steps=14)
        elif screen == 1:                                                                                     # two lamps
            for s in (-1, 1):
                m.cyl(3.0, 3.6, (s * 3.7, 5.2, 1.2), dark, METAL, rot=(90, 0, 0), steps=28).ball(1, (s * 3.7, 8.0, 1.2), slot=1, scale=(2.45, 1.7, 2.45), steps=12)
        elif screen == 2:                                                                                     # one big lens
            m.cyl(5.3, 3.4, (0, 5.6, 1.0), dark, METAL, rot=(90, 0, 0), top=4.8, steps=36).ball(1, (0, 8.6, 1.0), slot=1, scale=(4.4, 1.6, 4.4), steps=14)
        elif screen == 3:                                                                                     # a bent slot
            for s in (-1, 1):
                for k in range(8):
                    x = .5 + 1.0 * k
                    y = 9.1 * math.sqrt(max(.05, 1 - (x / 8.1) ** 2)) - .4
                    m.box((1.35, 3.0, 5.2), (s * x, y - 1.6, .4 * x - .4), black, METAL, rot=(0, s * -21.8, s * -8.0 * k)).box((1.3, 1.0, 4.6), (s * x, y - .35, .4 * x - .4), slot=1, rot=(0, s * -21.8, s * -8.0 * k))
        else:                                                                                                 # a screen with a whole face
            m.box((14.6, 5.0, 14.4), (0, 5.4, -1.3), dark, METAL, bevel=1.6).box((13.2, 1.0, 13.0), (0, 7.75, -1.3), slot=1, bevel=.4)
        if screen in (0, 2, 3):
            m.box((4.4, 2.0, 3.6), (0, 6.9, -6.0), dark, METAL, bevel=.5)                                     # speaker
            for k in range(3): m.box((3.6, 2.4, .35), (0, 7.0, -4.9 - 1.1 * k), steel, METAL)
        elif screen == 1:
            m.box((9.0, 2.4, 5.6), (0, 6.6, -5.9), dark, METAL, bevel=.6).box((8.0, .8, 4.6), (0, 7.6, -5.9), slot=1)
        for s in (-1, 1):
            m.cyl(3.1, 1.7, (s * 6.5, -1.6, .4), steel, METAL, rot=(0, s * -90, 0)).cyl(2.2, .5, (s * 8.1, -1.6, .4), slot=1, rot=(0, s * -90, 0)).cyl(1.5, .8, (s * 8.1, -1.6, .4), dark, METAL, rot=(0, s * -90, 0))
            m.box((.5, 9, .5), (s * 4.0, -2, 10.4), dark, METAL)
        m.cyl(.28, 8.5, (8.1, -3.0, 1.5), steel, METAL).ball(.55, (8.1, -3.0, 10.2), slot=1)                  # aerial
        m.box((1.5, 15, 1.4), (0, -2.2, 12.0), trim, METAL, bevel=.4)
        if boss:
            for s in (-1, 0, 1): m.box((.8, 11, 5.5), (s * 3.2, -3.4, 13.6 - abs(s) * 1.0), trim, METAL, bevel=.3, rot=(0, 0, 0))
            m.box((6.5, 1.0, 1.0), (0, 8.6, 4.9), trim, METAL, bevel=.3)
        if screen == 3:
            for s in (-1, 1): m.box((.7, 10, 3.4), (s * 6.2, -4.5, 8.6), trim, METAL, bevel=.2, rot=(24, s * 30, 0))     # fins
        m.save(name, ('M_Prop', 'M_Screen'))
        if screen and not boss: continue

        tail = '_Boss' if boss else ''
        grow = 1.18 if boss else 1
        m = Model()                                         # shoulder: pivot = the joint, +X outwards
        m.ball(1, (2.2, 0, 1.2), plate, scale=(8.3 * grow, 8.2 * grow, 7.2 * grow), steps=12).ball(1, (2.4, 0, .2), dark, METAL, scale=(8.7 * grow, 7.4 * grow, 5.4 * grow), steps=12)
        m.box((9 * grow, 3, 1.2), (4.2, 0, 7.4 * grow), trim, METAL, bevel=.4).cyl(1.5, .9, (5.4, 7.4 * grow, .6), slot=1, rot=(90, 0, 0))
        m.save('SM_Android_Shoulder' + tail, ('M_Prop', 'M_Solid'))

        m = Model()                                         # chest and back: pivot = 130 cm up
        m.cyl(5.6, 2.2, (0, 10.6, 3.5), steel, METAL, rot=(90, 0, 0), top=4.6, steps=28).cyl(3.6, .5, (0, 12.7, 3.5), slot=1, rot=(90, 0, 0), steps=28).cyl(1.5, .8, (0, 12.7, 3.5), dark, METAL, rot=(90, 0, 0))
        m.box((24, 8, 24), (0, -14.0, 4), plate, bevel=2.5).box((14, 3, 20), (0, -18.0, 4), dark, METAL, bevel=1)
        for k in range(4): m.box((10, 1, 1.0), (0, -19.7, -2 + 4 * k), slot=1)
        for s in (-1, 1): m.cyl(2.6, 22, (s * 9.2, -18.0, -7), steel, METAL).cyl(2.9, 2, (s * 9.2, -18.0, 12), trim, METAL)
        m.save('SM_Android_Chest' + tail, ('M_Prop', 'M_Solid'))


def gold_trim():
    return (.95, .55, .08)


def people_heads():
    for name in heads.HEADS:
        verts, tris, normals, colors = heads.build(name)
        m = Model()
        part = unreal.DynamicMesh()
        add_buffers(part, [(x, y, z - heads.CENTRE_Z) for x, y, z in verts], tris, normals, colors)   # pivot inside the head
        G.GeometryScript_Materials.enable_material_i_ds(part)
        EDIT.append_mesh(m.mesh, part, xf())
        m.save(f'SM_Head_{name}', ('M_Face',), nanite=True)


def build_all():
    tree('SM_Tree1', 3, 720, 260, 7, 5200)
    tree('SM_Tree2', 11, 600, 215, 6, 4200)
    tree('SM_Tree3', 29, 840, 235, 8, 5600)
    more_trees(); beyond(); horizon(); landmarks(); weather()
    grass_tuft(); hedge(); street(); roofs(); trims(); interior(); bases(); cars(); trucks(); wheel(); people_props(); people_heads(); smg(); blasts(); sniper(); ruins(); wear(); machines()
    house('SM_House1', (.62, .57, .48), (.24, .07, .045), (1000, 800), 1, True)
    house('SM_House2', (.50, .20, .13), (.09, .09, .10), (900, 760), 2, False)
    house('SM_House3', (.68, .68, .66), (.13, .15, .19), (1150, 820), 2, True)
