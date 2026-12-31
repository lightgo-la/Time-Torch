"""Materials of Time Torch. Everything is computed in the shader except the walls of the maze and what is drawn (Textures/, made by Scripts/walls.py and Scripts/pictures.py)."""
import os
import unreal

MEL = unreal.MaterialEditingLibrary
MP = unreal.MaterialProperty
ROOT = '/Game/TT/Materials'

# HLSL helpers pasted in front of every custom node.
NOISE = """
struct TTNoise
{
    float h1(float2 p) { float3 q = frac(float3(p.xyx) * .1031); q += dot(q, q.yzx + 33.33); return frac((q.x + q.y) * q.z); }
    float2 h2(float2 p) { return float2(h1(p), h1(p + 71.7)); }
    float vn(float2 p)
    {
        float2 i = floor(p), f = frac(p); f = f * f * (3 - 2 * f);
        return lerp(lerp(h1(i), h1(i + float2(1, 0)), f.x), lerp(h1(i + float2(0, 1)), h1(i + float2(1, 1)), f.x), f.y);
    }
    float fbm(float2 p) { return vn(p) * .5 + vn(p * 2.03 + 17.1) * .27 + vn(p * 4.1 + 41.3) * .15 + vn(p * 8.3 + 5.7) * .08; }
    float edge(float2 p)
    {
        float2 n = floor(p), f = frac(p); float a = 8, b = 8;
        for (int j = -1; j <= 1; j++) for (int i = -1; i <= 1; i++)
        {
            float2 g = float2(i, j); float2 r = g + h2(n + g) - f; float d = dot(r, r);
            if (d < a) { b = a; a = d; } else if (d < b) b = d;
        }
        return sqrt(b) - sqrt(a);
    }
};
TTNoise N_;
"""

# The look of the map in use (TTMapLogic.h). The game writes it into this collection (ATTEnvironment::SetMap); what stands here is the first city.
LOOK = 'MPC_Map'
LOOK_NUMBERS = {'Snow': 0, 'Wet': 0, 'Dark': 0, 'Space': 0}   # Space: 1 the Moon, 2 Mars
LOOK_COLOURS = {
    'GroundA': (.050, .088, .028), 'GroundB': (.112, .138, .048), 'GroundC': (.20, .18, .085),   # grass, or what lies in its place
    'SandA': (.46, .37, .25), 'SandB': (.58, .49, .34),
    'Leaf': (.085, .135, .042), 'Leaf2': (.085, .135, .042), 'Bush': (.085, .135, .042),          # trees, some of the trees, hedges and tufts
    'Coast': (0, 0, 0, 0),                                                                        # sea on all sides: south, north, west and east edge of the land
    'Open1': (0, 0, -1e6, 0), 'Open2': (0, 0, -1e6, 0)}                                           # the two houses with all their floors: middle x/y and how high the rooms are there

# Snow that lies on something: not everywhere the same.
SNOWY = """
float3 white = float3(.78, .81, .86); float drift = smoothstep(.30, .55, N_.fbm(P.xy * .0022) * .7 + N_.vn(P.xy * .021) * .4);
"""

# The craters of another world in three sizes. xy: the slope of the ground there, z: how fresh the stone of a rim is (as in site/play/shaders.mjs).
CRATERS = """
struct TTCraters
{
    float3 At(float2 p, float dots)
    {
        float3 all = 0;
        for (int k = 0; k < 3; k++)
        {
            float s = k == 0 ? 2300 : k == 1 ? 610 : 160, seen = saturate(1.2 - dots * 9 / s); if (seen <= 0) continue;
            float2 q = p / s + k * 3.7, id = floor(q); float r, l, w; TTNoise N;
            float4 h = float4(N.h1(id), N.h1(id + 31.7), N.h1(id + 73.1), N.h1(id + 11.9));
            r = .07 + .24 * h.z * h.z; float2 d = q - id - .5 - (h.xy - .5) * (1 - 3 * r); l = length(d) / r;
            if (h.w < .42 || l > 1.5 || l < .001) continue;
            w = (.35 + .65 * frac(h.w * 7.7)) * seen;
            all.xy += d / (l * r) * (l < 1 ? .62 * l * smoothstep(1, .86, l) : -1.5 * (1.5 - l) * smoothstep(1, 1.1, l)) * w;
            all.z += smoothstep(.35, 0, abs(l - 1.02)) * w - .35 * smoothstep(.9, .2, l) * w;
        }
        return all;
    }
};
TTCraters C_;
"""


def look():
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    c = tools.create_asset(LOOK, ROOT, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    numbers, colours = [], []
    for name, value in LOOK_NUMBERS.items():
        v = unreal.CollectionScalarParameter()
        v.set_editor_property('parameter_name', name); v.set_editor_property('default_value', value)
        numbers.append(v)
    for name, value in LOOK_COLOURS.items():
        v = unreal.CollectionVectorParameter()
        v.set_editor_property('parameter_name', name); v.set_editor_property('default_value', unreal.LinearColor(*value, *([1] if len(value) == 3 else [])))
        colours.append(v)
    c.set_editor_property('scalar_parameters', numbers)
    c.set_editor_property('vector_parameters', colours)
    unreal.EditorAssetLibrary.save_loaded_asset(c)


class Builder:
    def __init__(self, name, blend='BLEND_OPAQUE', shading='MSM_DEFAULT_LIT', two_sided=False, skeletal=False, world_normal=False):
        tools = unreal.AssetToolsHelpers.get_asset_tools()
        self.m = tools.create_asset(name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
        self.m.set_editor_property('blend_mode', getattr(unreal.BlendMode, blend))
        self.m.set_editor_property('shading_model', getattr(unreal.MaterialShadingModel, shading))
        self.m.set_editor_property('two_sided', two_sided)
        self.m.set_editor_property('tangent_space_normal', not world_normal)
        usage = unreal.MaterialUsage
        MEL.set_material_usage(self.m, usage.MATUSAGE_SKELETAL_MESH if skeletal else usage.MATUSAGE_INSTANCED_STATIC_MESHES)
        self.y = 0

    def node(self, cls, **props):
        e = MEL.create_material_expression(self.m, getattr(unreal, 'MaterialExpression' + cls), -800, self.y)
        self.y += 120
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def vec(self, name, rgb):
        return self.node('VectorParameter', parameter_name=name, default_value=unreal.LinearColor(*rgb, 1))

    def num(self, name, value):
        return self.node('ScalarParameter', parameter_name=name, default_value=value)

    def look(self, name):
        """A value of the map in use."""
        e = self.node('CollectionParameter', collection=unreal.load_asset(f'{ROOT}/{LOOK}'), parameter_name=name)
        if len(LOOK_COLOURS.get(name, ())) != 3:
            return e
        rgb = self.node('ComponentMask', r=True, g=True, b=True, a=False)
        self.link(e, rgb, '')
        return rgb

    def link(self, a, b, pin, out=''):
        if not MEL.connect_material_expressions(a, out, b, pin):
            raise RuntimeError(f'{self.m.get_name()}: cannot connect {a.get_name()}.{out} -> {b.get_name()}.{pin}')

    def position(self):
        w = self.node('WorldPosition')
        t = self.node('TruncateLWC')
        self.link(w, t, '')
        return t

    def custom(self, code, inputs, outputs=(), result=3):
        """inputs: {name: node or (node, output)}; outputs: extra [(name, components)]."""
        e = self.node('Custom', code=NOISE + code, description=self.m.get_name(),
                      output_type=getattr(unreal.CustomMaterialOutputType, f'CMOT_FLOAT{result}'))
        ins = []
        for n in inputs:
            i = unreal.CustomInput()
            i.set_editor_property('input_name', n)
            ins.append(i)
        e.set_editor_property('inputs', ins)
        outs = []
        for n, c in outputs:
            o = unreal.CustomOutput()
            o.set_editor_property('output_name', n)
            o.set_editor_property('output_type', getattr(unreal.CustomMaterialOutputType, f'CMOT_FLOAT{c}'))
            outs.append(o)
        e.set_editor_property('additional_outputs', outs)
        for n, src in inputs.items():
            src, out = src if isinstance(src, tuple) else (src, '')
            self.link(src, e, n, out)
        return e

    def out(self, node, prop, pin=''):
        if not MEL.connect_material_property(node, pin, getattr(MP, 'MP_' + prop)):
            raise RuntimeError(f'{self.m.get_name()}: cannot connect {pin} to {prop}')

    def done(self):
        MEL.recompile_material(self.m)
        unreal.EditorAssetLibrary.save_loaded_asset(self.m)
        return self.m


def solid():
    """One colour with optional fine surface variation; the workhorse for small props."""
    b = Builder('M_Solid')
    c = b.custom("""
float n = N_.fbm(P.xy * .013 + P.z * .017) - .5;
Rough = saturate(R + n * .25 * Var);
Glow = C * E;
return lerp(C * (1 + n * .35 * Var), float3(.76, .79, .84), Lie * Snow * step(.6, Nv.z) * smoothstep(.38, .55, n + .5));""",
                 {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'C': b.vec('Color', (.5, .5, .5)), 'R': b.num('Roughness', .55), 'E': b.num('Emissive', 0), 'Var': b.num('Variation', 0),
                  'Lie': b.num('SnowLies', 0), 'Snow': b.look('Snow')},
                 [('Rough', 1), ('Glow', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'EMISSIVE_COLOR', 'Glow')
    b.out(b.num('Metallic', 0), 'METALLIC')
    return b.done()


def prop():
    """Vertex colour = paint. Vertex alpha: 1 painted, 0.5 metal, 0 light source."""
    b = Builder('M_Prop')
    v = b.node('VertexColor')
    c = b.custom("""
float lamp = step(A, .25), metal = step(A, .75) * (1 - lamp);
Rough = lerp(.55, .28, metal); Metal = metal * .9; Glow = C * lamp * E;
return C;""", {'C': v, 'A': (v, 'A'), 'E': b.num('Emissive', 6)}, [('Rough', 1), ('Metal', 1), ('Glow', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'METALLIC', 'Metal'); b.out(c, 'EMISSIVE_COLOR', 'Glow')
    return b.done()


def detail():
    """Small parts of houses. Vertex colour = paint; vertex alpha: 1 painted, 0.75 in the colour of the instance, 0.5 metal, 0 light source. Custom data per instance: colour, and 1 = all of it in that colour (plain cubes), 2 = the deck of a roof in space."""
    b = Builder('M_Detail')
    v = b.node('VertexColor')
    tint = b.node('PerInstanceCustomData3Vector', data_index=0, const_default_value=unreal.LinearColor(.6, .6, .6, 1))
    whole = b.node('PerInstanceCustomData', data_index=3, const_default_value=0)
    c = b.custom("""
if (Space > .5 && W > .5) { float3 deck = T; float plates = step(1.5, W) * step(.5, Nv.z);""" + DECK + """ Rough = .6; Metal = 0; Glow = 0; return deck; }
float all = step(.5, W), lamp = step(A, .25) * (1 - all), metal = step(A, .62) * (1 - lamp) * (1 - all), own = max(all, step(.62, A) * step(A, .88));
float n = N_.fbm(P.xy * .012 + P.z * .015) - .5, g = N_.vn(float2(P.x + P.y, P.z) * .42) - .5;
float up = smoothstep(.55, .8, Nv.z), lie = Snow * up * smoothstep(.36, .56, n + .5) * (1 - lamp);
float3 col = lerp(C, T * lerp(C, 1, all), own) * (1 + n * .22 + g * .07 * (1 - metal));
// Rain runs down from the edges and leaves dark streaks on plaster and stone.
col *= 1 - .16 * all * (1 - up) * smoothstep(.55, .85, N_.vn(float2((P.x + P.y) * .09, P.z * .006)));
Rough = lerp(lerp(.8, .34 + n * .2, metal), .75, lie); Metal = metal * .9 * (1 - lie); Glow = C * lamp * 6;
return lerp(col, float3(.76, .79, .84), lie);""", {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'C': v, 'A': (v, 'A'), 'T': tint, 'W': whole, 'Snow': b.look('Snow'), 'Space': b.look('Space')}, [('Rough', 1), ('Metal', 1), ('Glow', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'METALLIC', 'Metal'); b.out(c, 'EMISSIVE_COLOR', 'Glow')
    return b.done()


def ruin():
    """Pieces of broken walls. Custom data per instance: colour and roughness; the vertex colour makes each stone a little different."""
    b = Builder('M_Ruin')
    tint = b.node('PerInstanceCustomData3Vector', data_index=0, const_default_value=unreal.LinearColor(.5, .5, .5, 1))
    rough = b.node('PerInstanceCustomData', data_index=3, const_default_value=.95)
    c = b.custom("""
float n = N_.fbm(P.xy * .06 + P.z * .05), g = N_.vn(float2(P.x + P.y, P.z) * .5);
Rough = saturate(R + (n - .5) * .2);
return C * T * (.72 + .42 * n + .14 * g);""", {'P': b.position(), 'C': b.node('VertexColor'), 'T': tint, 'R': rough}, [('Rough', 1)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough')
    return b.done()


def paint():
    """Glossy car paint (the clear coat model renders black in 5.9 with Lumen); Livery > 0 paints the doors in a second colour (police cars), or everything below Belt. Seams: 0 for what has no doors of a car (trucks, motorcycles)."""
    b = Builder('M_Paint')
    lp = b.node('LocalPosition')
    c = b.custom("""
float door = (Belt > 1 ? step(L.z, Belt) : step(abs(L.x + 18), 78) * step(L.z, 96) * step(40, abs(L.y))) * Livery;
float band = (Belt > 1 ? step(abs(L.z - Belt - 8), 5) : step(abs(L.z - 62), 4) * step(60, abs(L.y))) * Livery;
float3 col = lerp(lerp(C, C2, door), float3(.02, .09, .5), band);
float2 q = float2(L.x + L.y * .8, L.z) * .05; float worn = N_.fbm(q * 1.3) * .75 + N_.vn(float2(L.x * .9, L.z * .12 + L.y * .1)) * .4;
// Gaps around the front door, the bonnet, the boot and the filler cap.
float2 a = abs(L.xy); float side = step(66, a.y) * step(33, L.z) * step(L.z, 100); float gap = side * max(smoothstep(.75, .3, abs(L.x - 62)), smoothstep(.75, .3, abs(L.x + 22)));
gap = max(gap, side * step(-22, L.x) * step(L.x, 62) * smoothstep(.75, .3, abs(L.z - 36)));
gap = max(gap, smoothstep(.75, .3, abs(a.y - 64)) * step(104, a.x) * step(a.x, 204) * step(72, L.z) * step(L.z, 104) * step(.6, abs(Nw.z)));
gap = max(gap, step(66, L.y) * smoothstep(.7, .3, abs(length(float2(L.x + 176, L.z - 86)) - 7)));
col *= 1 - .82 * gap * Seams;
float bare = smoothstep(1.02 - Damage * .62, 1.10 - Damage * .62, worn) * step(.01, Damage);
Rough = lerp(R, .62, bare); return lerp(col, float3(.07, .065, .06), bare * .85);""",
                 {'L': lp, 'Nw': b.node('VertexNormalWS'), 'Damage': b.num('Damage', 0), 'R': b.num('Roughness', .2), 'C': b.vec('Color', (.5, .05, .05)), 'C2': b.vec('Color2', (.01, .01, .012)), 'Livery': b.num('Livery', 0), 'Belt': b.num('Belt', 0), 'Seams': b.num('Seams', 1)}, [('Rough', 1)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough')
    b.out(b.custom('float n = N_.vn(float2(L.x + L.y * .7, L.z * 1.3) * .035 + 3); return -Nv * smoothstep(.45, .9, n) * Damage * 11;',
                   {'L': lp, 'Nv': b.node('VertexNormalWS'), 'Damage': b.num('Damage', 0)}), 'WORLD_POSITION_OFFSET')
    b.out(b.num('Metallic', .1), 'METALLIC'); b.out(b.num('Specular', .75), 'SPECULAR')
    return b.done()


def glass():
    b = Builder('M_Glass')
    b.out(b.vec('Color', (.012, .016, .02)), 'BASE_COLOR')
    b.out(b.num('Roughness', .05), 'ROUGHNESS'); b.out(b.num('Specular', .9), 'SPECULAR')
    return b.done()


def road():
    b = Builder('M_Road', world_normal=True)
    c = b.custom("""
float2 p = P.xy; float aa = max(fwidth(p.x), fwidth(p.y)) + .001; float nearF = saturate(1 - aa / 1.5);
float big = N_.fbm(p * .0011), mid = N_.fbm(p * .009 + 9);
float grain = N_.vn(p * .9) * .6 + N_.vn(p * 2.1) * .4;
float2 r = abs(frac((p + 3000 + 24000) / 6000) * 6000 - 3000);
float lane = r.x < r.y ? r.x : r.y;                        // distance to the nearest road centre line
float tyre = exp(-pow((abs(lane - 350) - 85) / 55, 2.0)) * step(lane, 700);
float crack = smoothstep(.035, .0, N_.edge(p * .0042 + mid * .6)) * smoothstep(.52, .62, big) * nearF;
float puddle = smoothstep(.70 - .25 * Wet, .74 - .19 * Wet, N_.fbm(p * .0024 + 31) + mid * .08) * (1 - tyre * .5) * saturate(1 + Wet * 4);   // below 0: dry, as in the desert
float3 col = lerp(float3(.095, .097, .103), float3(.15, .15, .152), big * .7 + mid * .3);
col *= 1 - tyre * .22; col *= 1 + (grain - .5) * .5 * nearF;
// Stones in the tar, places that were mended with seams of tar around them, spots of oil in the lanes, lids of the drains (as in site/play/shaders.mjs).
col *= 1 + (N_.vn(p * 5.3) - .5) * .55 * saturate(1 - aa / .5);
float2 cell = floor(p / 900), at = p - (cell + .5) * 900; float h0 = N_.h1(cell), h1 = N_.h1(cell + 17.3);
if (h0 > .62)
{
    float2 q = abs(at - (float2(h1, h0) - .5) * 300) - float2(70 + 160 * h1, 60 + 200 * frac(h0 * 7)); float rim = max(q.x, q.y) + (mid - .5) * 12;
    col = lerp(col, col * (.62 + .55 * frac(h1 * 13)), 1 - smoothstep(-aa, aa, rim)); col *= 1 - .55 * (1 - smoothstep(2, 5 + aa, abs(rim)));
}
col *= 1 - .5 * smoothstep(.60, .78, N_.fbm(p * .0125 + 5)) * exp(-pow((lane - 350) / 60, 2.0)) * step(700, max(r.x, r.y));
float2 sr = frac((p + 3000 + 24000) / 6000) * 6000 - 3000, lid = (r.x < r.y ? float2(sr.x, frac((p.y + 24900) / 4000) * 4000 - 2000) : float2(sr.y, frac((p.x + 24900) / 4000) * 4000 - 2000)) - float2(175, 0);
float ring = length(lid), iron = 0;
if (ring < 42 && max(r.x, r.y) > 1000)
{
    float ribs = smoothstep(.35, .5, abs(frac(lid.x * .09) - .5) + abs(frac(lid.y * .09) - .5) * .5) * nearF; iron = smoothstep(36, 34, ring);
    col = lerp(col * .7, float3(.085, .082, .08) * (.7 + .6 * ribs), iron) * (1 - .7 * smoothstep(1.2 + aa, 0, abs(ring - 33)));
}
col *= 1 - crack * .75; col *= 1 - puddle * .45; col *= 1 - Wet * .45;
Rough = lerp(lerp(lerp(.86, .70, tyre) + (grain - .5) * .12, .5, iron) - Wet * .42, .07, puddle);
float e = .7; float hx = N_.vn((p + float2(e, 0)) * .9) - N_.vn((p - float2(e, 0)) * .9), hy = N_.vn((p + float2(0, e)) * .9) - N_.vn((p - float2(0, e)) * .9);
Nrm = normalize(float3(-hx, -hy, 2.2 / max(nearF * (1 - puddle) * (1 - Wet * .7), .02)));
if (Snow > 0)
{
    // Ploughed: least where the tyres run, most at the kerb.""" + SNOWY + """
    float s = saturate(Snow * drift * (1 - .8 * tyre) * smoothstep(150, 640, lane + mid * 220) * 1.25); col = lerp(col, white * (.92 + .12 * grain), s); Rough = lerp(Rough, .92, s);
}
if (Space > .5) { float dust = .75 * smoothstep(220, 740, lane + (mid + grain - 1) * 400) * (1 - .6 * tyre); col = lerp(col, Sand, dust); Rough = lerp(Rough, .95, dust); }   // nobody sweeps here
return col;""", {'Space': b.look('Space'), 'Sand': b.look('SandA'), 'P': b.position(), 'Snow': b.look('Snow'), 'Wet': b.look('Wet')}, [('Rough', 1), ('Nrm', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'NORMAL', 'Nrm')
    return b.done()


def marking():
    b = Builder('M_Marking')
    c = b.custom("""
float w = smoothstep(.56, .72, N_.fbm(P.xy * .05) * .6 + N_.vn(P.xy * 1.1) * .28 + N_.vn(P.xy * .35) * .2);
float3 col = lerp(C, float3(.12, .12, .125), w * .7);
if (Snow > 0) {""" + SNOWY + """col = lerp(col, white, saturate(Snow * (.35 + .65 * drift))); }
return col * (1 - Wet * .35);""", {'P': b.position(), 'C': b.vec('Color', (.8, .8, .8)), 'Snow': b.look('Snow'), 'Wet': b.look('Wet')})
    b.out(c, 'BASE_COLOR'); b.out(b.num('Roughness', .55), 'ROUGHNESS')
    return b.done()


def paving():
    """Sidewalk slabs; also used for plazas and kerbs (Tile = slab size in cm)."""
    b = Builder('M_Paving', world_normal=True)
    c = b.custom("""
float2 p = abs(Nv.z) > .5 ? P.xy : float2(P.x + P.y, P.z); float3 C = C1;
if (Rings > 0) { float2 l = frac((P.xy + 24000) / 6000) * 6000 - 3000; C = lerp(C1, C2, step(.8, frac(length(l) / 340))) * lerp(1, .62, step(1850, max(abs(l.x), abs(l.y)))); }
float aa = max(fwidth(p.x), fwidth(p.y)) + .001; float nearF = saturate(1 - aa / 6);
float2 q = p / Tile; q.x += .5 * fmod(abs(floor(q.y)), 2); float2 id = floor(q), f = (q - id) * Tile;
float2 dd = min(f, Tile - f); float d = min(dd.x, dd.y);
float joint = 1 - smoothstep(.6, 1.4 + aa, d);
float tone = N_.h1(id) - .5, dirt = N_.fbm(p * .006), grain = N_.vn(p * 1.3) - .5;
float3 col = C * (1 + tone * .16 * nearF + (dirt - .5) * .35 + grain * .12 * nearF);
col *= 1 - joint * .55 * nearF;
Rough = .78 - dirt * .15 + grain * .08;
float2 g = (dd.x < dd.y ? float2(f.x < Tile * .5 ? -1 : 1, 0) : float2(0, f.y < Tile * .5 ? -1 : 1)) * smoothstep(2.5, .5, d) * .35 * nearF;
Nrm = Nv.z > .5 ? normalize(float3(g, 1)) : Nv;
if (Nv.z > .5 && Snow > 0) {""" + SNOWY + """float s = Snow * drift * Lies; col = lerp(col, white * (.94 + .12 * (grain + .5)), s); Rough = lerp(Rough, .92, s); }
if (Nv.z > .5 && Wet > 0) { float film = smoothstep(.40, .62, N_.fbm(p * .0031 + 7)); col *= 1 - Wet * .35; Rough = lerp(Rough, lerp(.34, .09, film), Wet * .8); }
return col;""", {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'C1': b.vec('Color', (.40, .39, .37)), 'C2': b.vec('Color2', (.40, .39, .37)), 'Rings': b.num('Rings', 0), 'Tile': b.num('Tile', 60),
                 'Lies': b.num('SnowLies', .85), 'Snow': b.look('Snow'), 'Wet': b.look('Wet')},
                 [('Rough', 1), ('Nrm', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'NORMAL', 'Nrm')
    return b.done()


def grass():
    b = Builder('M_Grass', world_normal=True)
    c = b.custom(CRATERS + """
float2 p = P.xy; float aa = max(fwidth(p.x), fwidth(p.y)) + .001; float nearF = saturate(1 - aa / 3);
float big = N_.fbm(p * .0008), mid = N_.fbm(p * .006 + 3), fine = N_.vn(float2(p.x * .45, p.y * .18)) * .5 + N_.vn(float2(p.x * .2, p.y * .5) + 8) * .5;
float3 col = lerp(GA, GB, big * .6 + mid * .4);
col = lerp(col, GC, smoothstep(.58, .78, mid) * .45);
col *= 1 + (fine - .5) * lerp(.9, .16, Snow) * nearF;
float e = 1.2; float hx = N_.vn((p + float2(e, 0)) * .3) - N_.vn((p - float2(e, 0)) * .3), hy = N_.vn((p + float2(0, e)) * .3) - N_.vn((p - float2(0, e)) * .3);
Nrm = normalize(float3(-hx, -hy, lerp(.8, 2.6, Snow) / max(nearF, .05)));
if (Space > .5)   // no grass: dust with craters
{
    float3 k = C_.At(p, aa); col = lerp(GA, GB, big * .6 + mid * .4); col = lerp(col, GC, smoothstep(.58, .78, mid) * .4);
    col *= (.92 + .26 * k.z) * (1 + (fine - .5) * .34 * nearF); Nrm = normalize(float3(-k.xy - float2(hx, hy) * .30 * nearF, 1)); return col;
}
return col * (1 - Wet * .2);""", {'Space': b.look('Space'), 'P': b.position(), 'GA': b.look('GroundA'), 'GB': b.look('GroundB'), 'GC': b.look('GroundC'), 'Snow': b.look('Snow'), 'Wet': b.look('Wet')}, [('Nrm', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(b.num('Roughness', .92), 'ROUGHNESS'); b.out(b.num('Specular', .2), 'SPECULAR'); b.out(c, 'NORMAL', 'Nrm')
    return b.done()


def sand():
    b = Builder('M_Sand', world_normal=True)
    c = b.custom(CRATERS + """
float n = N_.fbm(P.xy * .004), f = N_.vn(P.xy * .25); Nrm = Nv; float3 col = lerp(SA, SB, n) * (.92 + f * .14);
if (Space > .5) { float3 k = C_.At(P.xy, max(fwidth(P.x), fwidth(P.y))); col *= .92 + .26 * k.z; Nrm = normalize(float3(Nv.xy - k.xy, Nv.z)); }
return col;""", {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'SA': b.look('SandA'), 'SB': b.look('SandB'), 'Space': b.look('Space')}, [('Nrm', 3)])
    b.out(c, 'NORMAL', 'Nrm')
    b.out(c, 'BASE_COLOR', 'return'); b.out(b.num('Roughness', .95), 'ROUGHNESS')
    return b.done()


def water():
    b = Builder('M_Water', world_normal=True)
    c = b.custom("""
float2 p = P.xy; float2 g = 0; float aa = max(fwidth(p.x), fwidth(p.y));
float amp = .16; float k = .0032; float a = .4;
for (int i = 0; i < 7; i++)
{
    float2 d = float2(cos(a), sin(a)); float ph = dot(p, d) * k + T * sqrt(k * 980) * .55 + i * 1.7;
    float fade = saturate(1 - aa * k * .5);
    g += d * cos(ph + sin(ph * .5) * .8) * amp * fade; k *= 1.73; a += 1.9; amp *= .86;
}
Nrm = normalize(float3(-g * .42, 1));
float shore = smoothstep(-31500, -28600, p.x);
if (Coast.y > Coast.x) shore = 1 - smoothstep(0, 3400, max(max(Coast.x - p.x, p.x - Coast.y), max(Coast.z - p.y, p.y - Coast.w)));   // an island
return lerp(float3(.006, .035, .05), float3(.03, .12, .12), shore);""", {'P': b.position(), 'T': b.node('Time'), 'Coast': b.custom('return C;', {'C': b.look('Coast')}, result=4)}, [('Nrm', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(b.num('Roughness', .09), 'ROUGHNESS'); b.out(b.num('Specular', .6), 'SPECULAR'); b.out(c, 'NORMAL', 'Nrm')
    return b.done()


def pond():
    """Calm water in ponds and canals; ice where it snows."""
    b = Builder('M_Pond', world_normal=True)
    c = b.custom("""
float2 p = P.xy;
if (Snow > .5)
{
    float crack = smoothstep(.05, .0, N_.edge(p * .0040 + N_.fbm(p * .004) * .8)), white = smoothstep(.45, .75, N_.fbm(p * .0045 + 4));
    Nrm = float3(0, 0, 1); Rough = lerp(.10, .6, white);
    return lerp(float3(.20, .31, .39), float3(.70, .75, .81), max(crack * .6, white * .85));
}
float2 g = 0; float amp = .10, k = .011, a = .7; float aa = max(fwidth(p.x), fwidth(p.y));
for (int i = 0; i < 5; i++) { float2 d = float2(cos(a), sin(a)); g += d * cos(dot(p, d) * k + T * sqrt(k * 300) * .5 + i * 2.1) * amp * saturate(1 - aa * k * .5); k *= 1.9; a += 2.1; amp *= .8; }
Nrm = normalize(float3(-g * .30, 1)); Rough = .05;
return lerp(float3(.010, .038, .038), float3(.026, .075, .060), N_.fbm(p * .0019 + T * .01));""", {'P': b.position(), 'T': b.node('Time'), 'Snow': b.look('Snow')}, [('Nrm', 3), ('Rough', 1)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(b.num('Specular', .6), 'SPECULAR'); b.out(c, 'NORMAL', 'Nrm')
    return b.done()


def lava():
    """Black stones with fire in their cracks: the land around the volcano."""
    b = Builder('M_Lava')
    c = b.custom("""
float2 p = P.xy; float n = N_.fbm(p * .0011), e = N_.edge(p * .00042 + n * 1.3), where = smoothstep(.40, .62, N_.fbm(p * .00019 + 3));
float hot = smoothstep(.055, .0, e) * where, core = smoothstep(.022, .0, e) * where;
Glow = (float3(1.0, .16, .015) * hot * 2.2 + float3(1.0, .55, .12) * core * 3.0) * (.75 + .25 * sin(T * .7 + n * 20));
return float3(.045, .040, .038) * (.6 + .9 * n);""", {'P': b.position(), 'T': b.node('Time')}, [('Glow', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'EMISSIVE_COLOR', 'Glow'); b.out(b.num('Roughness', .9), 'ROUGHNESS')
    return b.done()


def part():
    """Landmarks, containers and gates of the maps (TTMap::Parts). Custom data: colour and light of its own. Vertex colour: light and shade of the mesh."""
    b = Builder('M_Part')
    c = b.custom("""
float n = N_.fbm(P.xy * .012 + P.z * .009), rust = smoothstep(.60, .78, N_.fbm(float2(P.x + P.y, P.z * .35) * .011 + 3));
float3 col = C.rgb * V.rgb * (.82 + .36 * n); float own = saturate(G);
col = lerp(col, col * float3(.55, .42, .36), rust * .5 * (1 - own));
col = lerp(col, float3(.78, .81, .86), Snow * .9 * smoothstep(.45, .75, Nv.z) * smoothstep(.3, .5, n) * (1 - own));
col *= 1 - Wet * .25 * (1 - own); Rough = lerp(.72, .22, Wet * (1 - own)); Glow = C.rgb * G * (1 + Dark * .6);
return col;""", {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'V': b.node('VertexColor'), 'C': b.node('PerInstanceCustomData3Vector', data_index=0, const_default_value=unreal.LinearColor(.5, .5, .5, 1)),
                 'G': b.node('PerInstanceCustomData', data_index=3, const_default_value=0), 'Snow': b.look('Snow'), 'Wet': b.look('Wet'), 'Dark': b.look('Dark')}, [('Glow', 3), ('Rough', 1)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'EMISSIVE_COLOR', 'Glow'); b.out(c, 'ROUGHNESS', 'Rough')
    return b.done()


def far():
    """Mountains, hills and rocks on the horizon. Custom data: a tint. Vertex alpha 0: it burns."""
    b = Builder('M_Far')
    v = b.node('VertexColor')
    c = b.custom("""
float n = N_.fbm(P.xy * .00031 + P.z * .0004), m = N_.fbm(P.xy * .0021 + P.z * .0017); float hot = step(A, .25);
Glow = V * hot * 2.5;
return V * T.rgb * (.70 + .40 * n + .30 * m) * (1 - hot);""", {'P': b.position(), 'V': v, 'A': (v, 'A'), 'T': b.node('PerInstanceCustomData3Vector', data_index=0, const_default_value=unreal.LinearColor(1, 1, 1, 1))}, [('Glow', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'EMISSIVE_COLOR', 'Glow'); b.out(b.num('Roughness', .95), 'ROUGHNESS'); b.out(b.num('Specular', .15), 'SPECULAR')
    return b.done()


def stone():
    """The boulders of the Moon and of Mars, in the colour that the map has for them; dust lies on their tops."""
    b = Builder('M_Stone')
    c = b.custom("""
float3 w = abs(Nv); w /= dot(w, 1); float n = N_.fbm(P.yz * .024) * w.x + N_.fbm(P.xz * .024) * w.y + N_.fbm(P.xy * .024) * w.z, f = N_.vn(P.yz * .31) * w.x + N_.vn(P.xz * .31) * w.y + N_.vn(P.xy * .31) * w.z;
float crack = smoothstep(.035, 0, N_.edge(float2(P.x + P.y * .6, P.z * .8 + P.y * .3) * .013 + n));
float3 col = C * V.rgb * (.62 + .60 * n) * (.86 + .28 * f) * (1 - .35 * crack);
return lerp(col, Sand * (.8 + .4 * f), smoothstep(.62, .95, Nv.z) * smoothstep(.35, .55, n) * .7);""", {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'V': b.node('VertexColor'), 'C': b.look('Bush'), 'Sand': b.look('SandA')})
    b.out(c, 'BASE_COLOR'); b.out(b.num('Roughness', .95), 'ROUGHNESS'); b.out(b.num('Specular', .2), 'SPECULAR')
    return b.done()


def visor():
    """Glass that one looks through: the visor of a space suit, coated with a little gold, and the glass over plants."""
    b = Builder('M_Visor', blend='BLEND_TRANSLUCENT', two_sided=False)
    b.m.set_editor_property('translucency_lighting_mode', unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    c = b.custom("""
float edge = pow(1 - saturate(dot(Nv, V)), 3); float3 R = reflect(-V, Nv);
Op = lerp(.14, .80, edge); Glow = lerp(Low, High, saturate(R.z * .5 + .5)) * (.05 + .55 * edge);
return Tint;""", {'Nv': b.node('VertexNormalWS'), 'V': b.node('CameraVectorWS'), 'Tint': b.vec('Color', (.22, .15, .05)), 'Low': b.vec('Low', (.10, .09, .08)), 'High': b.vec('High', (.32, .36, .42))}, [('Op', 1), ('Glow', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'OPACITY', 'Op'); b.out(c, 'EMISSIVE_COLOR', 'Glow'); b.out(b.num('Roughness', .06), 'ROUGHNESS'); b.out(b.num('Specular', 1), 'SPECULAR')
    return b.done()


def space_sky():
    """The sky of the Moon (Space 1: stars and the Earth) and of Mars (Space 2: dust, thin ice, two small moons, a small sun), on a ball around the city. As in site/play/shaders.mjs."""
    b = Builder('M_SpaceSky', shading='MSM_UNLIT', two_sided=True)
    b.m.set_editor_property('is_sky', True)
    c = b.custom("""
struct Space_
{
    float3 Stars(float3 d)
    {
        TTNoise N; float3 sum = 0; float band = exp(-pow(dot(d, normalize(float3(.35, -.62, .70))) * 3.2, 2.0));
        for (int k = 0; k < 2; k++)
        {
            float3 g = d * (k == 0 ? 62 : 150), id = floor(g), f = g - id - .5, h = frac(sin(float3(dot(id, float3(12.9898, 78.233, 37.719)), dot(id, float3(39.346, 11.135, 83.155)), dot(id, float3(73.156, 52.235, 9.151)))) * 43758.5453);
            float size = (k == 0 ? .10 : .17) * (.6 + .6 * h.y);
            sum += lerp(float3(1, .78, .58), float3(.72, .84, 1), h.z) * smoothstep(size, size * .3, length(f - (h - .5) * .5)) * step(k == 0 ? .925 : .90 - .10 * band, h.x) * (k == 0 ? .35 + 2.2 * h.y * h.y * h.y : .30);
        }
        return sum + float3(.055, .058, .080) * band * N.fbm(d.xy * 7 + d.z * 5) * N.fbm(d.yz * 17) * 1.6;
    }
    float3 Earth(float3 d, float3 c, float3 Sun, float T)
    {
        TTNoise N; float3 E = normalize(float3(.80, .42, .37)); if (dot(d, E) < .9) return c;
        float3 a = normalize(cross(float3(0, 0, 1), E)), b = cross(E, a); float2 q = float2(dot(d, a), dot(d, b)) / .088; float l = length(q), w = fwidth(l) + 1e-4; if (l > 1.6) return c;
        float z = sqrt(max(0, 1 - min(l, 1) * min(l, 1))); float3 n = normalize(a * q.x + b * q.y - E * z), g = float3(q, z); g.xy = float2(.92 * g.x - .39 * g.y, .39 * g.x + .92 * g.y);
        float light = dot(n, Sun), day = smoothstep(-.10, .45, light), lat = asin(clamp(g.y, -1, 1)), lon = atan2(g.x, g.z) + T * .004; float2 u = float2(lon * 1.35, lat * 1.7);
        float land = smoothstep(.50, .55, N.fbm(u + 3.23) + .10 * (N.fbm(u * 5) - .5)), dry = N.fbm(u * 1.9 + 9.5), white = N.fbm(u * float2(1.4, 2.6) + float2(T * .003, 5.1)) * .7 + N.fbm(u * 6) * .35;
        float3 ground = lerp(float3(.016, .075, .24), lerp(float3(.07, .17, .045), float3(.42, .30, .15), smoothstep(.40, .62, dry)), land);
        ground = lerp(ground, float3(.88, .92, .97), smoothstep(1.12, 1.25, abs(lat) + .12 * dry)); ground = lerp(ground, float3(.95, .96, 1), .92 * smoothstep(.50, .68, white));
        float3 seen = (ground * 1.7 + float3(.16, .40, 1) * pow(1 - z, 2.6) * 1.1) * day + float3(.002, .003, .006);
        c += float3(.05, .13, .34) * exp(-max(l - 1, 0) * 13) * smoothstep(-.2, .5, light) * step(1, l);
        return lerp(c, seen, 1 - smoothstep(1 - w, 1 + w, l));
    }
    float3 Pebble(float3 d, float3 c, float3 at, float R, float3 Sun)
    {
        TTNoise N; at = normalize(at); if (dot(d, at) < .9) return c;
        float3 a = normalize(cross(float3(0, 0, 1), at)), b = cross(at, a); float2 q = float2(dot(d, a), dot(d, b)) / R; float w = fwidth(q.x) + fwidth(q.y), l = length(q * float2(1, 1.35)) * (1 + .10 * sin(atan2(q.y, q.x) * 3 + .7)), z = sqrt(max(0, 1 - l * l));
        float day = max(0, dot(normalize(a * q.x + b * q.y - at * z), Sun));
        return lerp(c, c * .72 + float3(.34, .27, .22) * day * (.7 + .6 * N.fbm(q * 1.3)), 1 - smoothstep(1 - w, 1, l));
    }
}; Space_ S_;
float3 d = -normalize(V), Sun = normalize(SunDir); float to = max(dot(d, Sun), 0); bool moon = Space < 1.5;
if (moon && View.RealTimeReflectionCapture > 0) return Fill;   // what shade gets on the Moon: the light of the ground around it, not of the sky
float3 night = S_.Stars(d) * smoothstep(-.02, .05, d.z), c;
if (moon) c = S_.Earth(d, float3(.0035, .0038, .0055) + night + float3(1, .97, .93) * (.02 * pow(to, 60) + .15 * pow(to, 900)), Sun, T);
else
{
    c = lerp(Zenith, Horizon, pow(1 - saturate(d.z), 2.6)); c += float3(.30, .46, .62) * (.10 * pow(to, 5) + .24 * pow(to, 40) + .5 * pow(to, 500)); c *= 1 - .86 * Night;   // the dust makes the light around the sun blue
    float2 u = d.xy / (d.z + .16) * .75 + T * .0034;
    if (d.z > 0) c = lerp(c, Horizon * float3(1.12, 1.18, 1.3) * (1 - .86 * Night), smoothstep(.50, .80, N_.fbm(float2(u.x * .8 + u.y * .5, u.y * 3 - u.x) * .6 + 4.6)) * .22 * smoothstep(.02, .3, d.z));
    c = S_.Pebble(d, S_.Pebble(d, c, float3(.72, .52, .50), .017, Sun), float3(.62, -.46, .66), .006, Sun) + night * Night * .5;
}
if (View.RealTimeReflectionCapture > 0) return c * Bright;   // the sun is a light of its own
return (c + (moon ? float3(1, .98, .94) * 60 : float3(.95, .97, 1) * 18) * (1 - .9 * Night) * smoothstep(moon ? .99980 : .99988, moon ? .99988 : .99994, to)) * Bright;""",
                 {'V': b.node('CameraVectorWS'), 'T': b.node('Time'), 'Space': b.look('Space'), 'SunDir': b.vec('SunDir', (-.4, -.8, .4)), 'Night': b.num('Night', 0), 'Bright': b.num('Bright', .85),
                  'Horizon': b.vec('Horizon', (.80, .55, .36)), 'Zenith': b.vec('Zenith', (.42, .27, .18)), 'Fill': b.vec('Fill', (.030, .031, .034))})
    b.out(c, 'EMISSIVE_COLOR')
    return b.done()


def weather():
    """Snow, rain, petals, leaves, dust and ash (Kind 1 to 6 as in TTMap::Air). The quads of SM_Weather fill a box around the camera: nothing falls inside the houses Room0 to Room4 (middle and half size; from and to which height)."""
    b = Builder('M_Weather', blend='BLEND_TRANSLUCENT', shading='MSM_UNLIT', two_sided=True)
    v = b.node('VertexColor')
    inputs = {'P': b.position(), 'L': b.node('LocalPosition'), 'UV': b.node('TextureCoordinate'), 'V': v, 'T': b.node('Time'), 'Eye': b.custom('return E;', {'E': b.node('CameraPositionWS')}),
              'Kind': b.num('Kind', 0), 'Thick': b.num('Thick', 1)}
    for k in range(5):
        inputs[f'R{k}'] = b.custom('return A;', {'A': (b.vec(f'Room{k}', (0, 0, -1)), 'RGBA')}, result=4)
        inputs[f'S{k}'] = b.vec(f'Span{k}', (0, 0, 0))
    move = b.custom("""
float2 corner = UV * 2 - 1; float3 seed = (L - float3(corner.x, corner.y, 0)) / 1000; float d = V.r, a = frac(seed.x * 7.13 + .5), i = seed.y * 97 + seed.z * 31; int kind = (int)(Kind + .5); bool grain = kind == 5 && frac(d * 31.7) > .05;   // dust: some clouds, and sand that flies low
float reach = grain ? 1900 : kind == 5 ? 3400 : kind == 2 ? 1400 : 1900;
float3 way = kind == 1 ? float3(50, 35, -115) : kind == 2 ? float3(90, 50, -1100) : kind == 3 ? float3(80, 50, -75) : kind == 4 ? float3(130, 70, -100) : kind == 5 ? float3(360, 160, 0) : float3(50, -30, -62);
if (grain) way *= 1.8;
float3 p = seed * reach + way * T * (.75 + .5 * d);
if (kind != 2) p += float3(sin(T * (.7 + d) + i), cos(T * (.6 + a) + i * 1.3), .25 * sin(T * (1.1 + d) + i)) * (kind == 5 && !grain ? 150 : 45);
p = frac((p - Eye) / (2 * reach)) * 2 * reach - reach;                       // from the eye
p.z = p.z * (kind == 5 ? .12 : .62) + (kind == 5 ? 0 : 400);
float away = length(p), fade = smoothstep(60, 180, away) * (1 - smoothstep(reach * .72, reach * .98, away)); if (kind == 5 && !grain) fade = smoothstep(200, 900, away) * (1 - smoothstep(reach * .7, reach, away));
float size = kind == 1 ? 1.5 + 1.9 * d : kind == 2 ? .6 : kind == 3 ? 2.5 + 1.5 * d : kind == 4 ? 3.8 + 2.6 * d : grain ? .8 + .9 * a : kind == 5 ? 260 + 300 * d : d > .93 ? 1.3 : 1.7 + 2 * a;
float3 to = p / max(away, 1), x = normalize(cross(float3(0, 0, 1), to)), y = cross(to, x);
if (kind == 2) y = normalize(way) * -(34 / size);
else if (kind == 3 || kind == 4) { float turn = i + T * (1 + 2.5 * d), cs = cos(turn), sn = sin(turn); float3 u = x * cs + y * sn, w = (y * cs - x * sn) * (.35 + .65 * abs(sin(turn * .7 + i))); x = u; y = w; }
float3 at = p + Eye; float4 rooms[5] = {R0, R1, R2, R3, R4}; float3 spans[5] = {S0, S1, S2, S3, S4};
for (int k = 0; k < 5; ++k) { float2 q = abs(at.xy - rooms[k].xy) - rooms[k].zw; if (rooms[k].w > 0 && at.z > spans[k].x && at.z < spans[k].y && max(q.x, q.y) < 35) fade = 0; }
if (frac(d * 13.7 + a * 5.3) > Thick * (kind == 3 ? .85 : kind == 4 ? .75 : kind == 6 ? .5 : 1)) fade = 0;   // petals, leaves and ash are few and large
Fade = fade; Id = float2(a, d);
return at + (x * corner.x + y * corner.y) * size * step(.01, fade) - P;""", inputs, [('Fade', 1), ('Id', 2)])
    b.out(move, 'WORLD_POSITION_OFFSET', 'return')
    kept = b.node('VertexInterpolator')
    b.link(b.custom('return float3(F, I);', {'F': (move, 'Fade'), 'I': (move, 'Id')}), kept, 'VS')
    c = b.custom("""
int kind = (int)(Kind + .5); float2 q = UV * 2 - 1; float r = length(q), a = K.y, d = K.z; bool grain = kind == 5 && frac(d * 31.7) > .05;
float shape = kind == 2 ? 1 - abs(q.x) : kind == 4 ? smoothstep(1, .86, abs(q.x) * 1.9 + q.y * q.y) : kind == 3 ? smoothstep(1, .8, abs(q.x) * 1.25 + q.y * q.y * .9) : kind == 5 && !grain ? pow(saturate(1 - r), 1.5) : smoothstep(1, kind == 1 ? .2 : .75, r);
float4 c = kind == 1 ? float4(.92, .95, 1, .9) : kind == 2 ? float4(.62, .70, .82, .30) : kind == 3 ? float4(lerp(float3(.95, .36, .52), float3(1, .66, .77), a), 1)
    : kind == 4 ? float4(lerp(float3(.55, .13, .02), float3(.72, .42, .06), a), 1) : kind == 5 ? float4(.72, .52, .32, grain ? .55 : .075) : float4(.20, .19, .19, .85);
bool ember = kind == 6 && d > .93; Opac = saturate(shape * c.a * K.x);
return ember ? float3(7, 1.7, .25) : c.rgb * Light;""", {'UV': b.node('TextureCoordinate'), 'K': kept, 'Kind': b.num('Kind', 0), 'Light': b.vec('Light', (.8, .8, .8))}, [('Opac', 1)])
    b.out(c, 'EMISSIVE_COLOR', 'return'); b.out(c, 'OPACITY', 'Opac')
    return b.done()


def field():
    """Farm land outside the city, only seen from far away: every field has its own crop and direction."""
    b = Builder('M_Field', world_normal=True)
    c = b.custom("""
float2 id = floor(P.xy / 4200 + .31); float h = N_.h1(id), k = N_.h1(id + 7); float v = h > .5 ? P.x : P.y; float aa = fwidth(v);
float row = lerp(.5, .5 + .5 * sin(v * .045), saturate(1 - aa / 60)), n = N_.fbm(P.xy * .0016), m = N_.fbm(P.xy * .02);
float3 crop = k < .4 ? float3(.34, .25, .075) : k < .75 ? float3(.085, .16, .035) : float3(.15, .10, .055);
return crop * (.65 + .35 * row) * (.75 + .5 * n) * (.85 + .3 * m);""", {'P': b.position()})
    b.out(c, 'BASE_COLOR'); b.out(b.num('Roughness', .95), 'ROUGHNESS'); b.out(b.num('Specular', .15), 'SPECULAR')
    return b.done()


def concrete():
    """Maze walls: cast panels with joints, tie holes and grime."""
    b = Builder('M_Concrete', world_normal=True)
    c = b.custom("""
float2 p = abs(Nv.z) > .5 ? P.xy : float2(abs(Nv.x) > .5 ? P.y : P.x, P.z);
float aa = max(fwidth(p.x), fwidth(p.y)) + .001; float nearF = saturate(1 - aa / 4);
float2 cell = float2(210, 140); float2 q = p / cell; float2 id = floor(q), f = (q - id) * cell;
float2 dd = min(f, cell - f); float d = min(dd.x, dd.y);
float joint = 1 - smoothstep(.8, 1.8 + aa, d);
float hole = 1 - smoothstep(2.2, 3.2 + aa, length(dd - float2(32, 30)));
float n = N_.fbm(p * .012), pit = N_.vn(p * .8), streak = N_.fbm(float2(p.x * .05, p.y * .004));
float3 col = C * (.82 + n * .38 + (N_.h1(id) - .5) * .10);
col *= 1 - streak * .28; col *= 1 - smoothstep(90, 0, P.z) * .4 * step(abs(Nv.z), .5);
col *= 1 - joint * .6 * nearF; col *= 1 - hole * .75 * nearF; col *= 1 - smoothstep(.83, .95, pit) * .35 * nearF;
Rough = .72 + (n - .5) * .2; return col;""",
                 {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'C': b.vec('Color', (.36, .35, .33))}, [('Rough', 1)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(b.node('VertexNormalWS'), 'NORMAL')
    return b.done()


def picture(name, normal=False):
    """Brings Textures/<name>.png into the game."""
    source = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'Textures', name + '.png'))
    t = unreal.AssetImportTask()
    for key, value in (('filename', source), ('destination_path', ROOT), ('destination_name', name), ('automated', True), ('replace_existing', True), ('save', False)):
        t.set_editor_property(key, value)
    unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
    asset = unreal.load_asset(f'{ROOT}/{name}')
    if not asset:
        raise RuntimeError(f'could not import {source}')
    asset.set_editor_property('srgb', not normal)
    asset.set_editor_property('compression_settings', getattr(unreal.TextureCompressionSettings, 'TC_NORMALMAP' if normal else 'TC_DEFAULT'))
    unreal.EditorAssetLibrary.save_loaded_asset(asset)
    return asset


def drawn():
    """What Scripts/pictures.py has drawn: signs and posters for the streets, icons and pictures of the modes for the HUD."""
    for name in ('T_Icons', 'T_Modes'):
        t = picture(name)
        # Always there in full, in all its colours, and with smaller versions for small windows.
        for key, value in (('never_stream', True), ('compression_settings', unreal.TextureCompressionSettings.TC_EDITOR_ICON if name == 'T_Icons' else unreal.TextureCompressionSettings.TC_BC7),
                           ('address_x', unreal.TextureAddress.TA_CLAMP), ('address_y', unreal.TextureAddress.TA_CLAMP)):
            t.set_editor_property(key, value)
        unreal.EditorAssetLibrary.save_loaded_asset(t)
    # Custom data per instance: left, top, width, height on the picture, light of its own.
    for name in ('Signs', 'Posters'):
        b = Builder(f'M_{name}')
        uv = b.custom('return D.xy + UV * D.zw;', {'UV': b.node('TextureCoordinate'), 'D': b.custom('return float4(A, B, C, D);', {k: b.node('PerInstanceCustomData', data_index=i, const_default_value=v) for i, (k, v) in enumerate((('A', 0), ('B', 0), ('C', 1), ('D', 1)))}, result=4)}, result=2)
        color = b.node('TextureSample', texture=picture(f'T_{name}'))
        b.link(uv, color, 'UVs')
        b.out(b.custom('return T * .8;', {'T': (color, 'RGB')}), 'BASE_COLOR')
        b.out(b.custom('return T * L;', {'T': (color, 'RGB'), 'L': b.node('PerInstanceCustomData', data_index=4, const_default_value=.2)}), 'EMISSIVE_COLOR')
        b.out(b.num('Roughness', .45), 'ROUGHNESS')
        b.done()


def walls():
    """The walls of the maze on the five tiers. A picture covers 2.4 m; clouds as large as a corridor hide that it repeats."""
    # Roughness, metal, and how much the bright gold of the picture shines.
    for k, (rough, metal, shine) in enumerate(((.85, 0, 0), (.9, 0, 0), (.88, 0, 0), (.5, .55, 0), (.16, 0, 3))):
        b = Builder(f'M_Wall{k}', world_normal=True)
        at, nv = b.position(), b.node('VertexNormalWS')
        uv = b.custom("""
return (abs(Nv.z) > .5 ? float2(P.x, -P.y) : float2(abs(Nv.x) > .5 ? P.y : P.x, -P.z)) / 240;""", {'P': at, 'Nv': nv}, result=2)
        color = b.node('TextureSample', texture=picture(f'T_Wall{k}'))
        relief = b.node('TextureSample', texture=picture(f'T_Wall{k}_N', True), sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        b.link(uv, color, 'UVs'); b.link(uv, relief, 'UVs')
        c = b.custom("""
float2 p = abs(Nv.z) > .5 ? P.xy : float2(P.x + P.y, P.z);
bool side = abs(Nv.z) < .5;
float cloud = N_.fbm(p * .0045), dirt = N_.fbm(float2(p.x * .02, p.y * .006));
float3 col = T * (.62 + .75 * cloud) * (1 - .25 * dirt);
if (side) col *= lerp(.55, 1, smoothstep(0, 110, P.z));
float gold = saturate((T.r - T.b * 1.6) * 3) * Shine;
Glow = T * gold; Rough = saturate(Base + (dirt - .5) * .25 + gold * .1);
float3 u = side ? (abs(Nv.x) > .5 ? float3(0, 1, 0) : float3(1, 0, 0)) : float3(1, 0, 0), v = side ? float3(0, 0, 1) : float3(0, 1, 0);
Nrm = normalize(Nv * R.z + u * R.x + v * R.y);
return col;""", {'P': at, 'Nv': nv, 'T': (color, 'RGB'), 'R': (relief, 'RGB'), 'Base': b.num('Roughness', rough), 'Shine': b.num('Shine', shine)},
                     [('Glow', 3), ('Rough', 1), ('Nrm', 3)])
        b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'NORMAL', 'Nrm'); b.out(c, 'EMISSIVE_COLOR', 'Glow')
        b.out(b.num('Metallic', metal), 'METALLIC')
        b.done()


# The windows of a front (TTHouse::GlassOf, PaneOf). In: u along the front of the width W, z from the ground, style, Space. Out: d, how far inside the opening; fw, the width of the frame; ci and fl, which window;
# mid, its middle in its bay; rim2, where its nearest edge is; ends, how far from the corners of the house one can look through. In space the windows are round at their corners.
WINDOWS = """
const float FH = 340; float fl = floor(z / FH), cz = z - fl * FH; bool ground = fl < .5;
float bay = style == 0 ? 340 : style == 1 ? 190 : style == 2 ? 290 : 420; if (ground) bay = 480;
float nb = max(1, floor(W / bay + .5)), bw = W / nb, ci = floor(u / bw), fu = u - ci * bw;
float hw = style == 0 ? bw * .31 : style == 1 ? bw * .5 - 3 : style == 2 ? bw * .25 : bw * .5 - 4;
float z0 = style == 0 ? 90 : style == 1 ? 16 : style == 2 ? 78 : 118, z1 = style == 0 ? 272 : style == 1 ? 330 : style == 2 ? 284 : 276;
if (ground) { hw = bw * .5 - 22; z0 = 24; z1 = 258; }
bool base = Space > .5; float mid = bw * .5, ends = base ? 74 : 30;
if (base) { float2 wto = clamp(float2(ci * bw + mid - hw, ci * bw + mid + hw), 74, W - 74); mid = (wto.x + wto.y) * .5 - ci * bw; hw = (wto.y - wto.x) * .5; }
float2 wc = float2(abs(fu - mid), abs(cz - (z0 + z1) * .5)); float2 wh = float2(hw, (z1 - z0) * .5);
float2 dd = wh - wc; float d = min(dd.x, dd.y); float fw = ground ? 7 : 5.5; float2 rim2 = dd.x < dd.y ? float2(1, 0) : float2(0, 1);
if (base) { float wr = .75 * min(wh.x, wh.y); float2 wq = wc - wh + wr; d = wr - length(max(wq, 0)) - min(max(wq.x, wq.y), 0); if (wq.x > 0 && wq.y > 0) rim2 = normalize(wq); }
"""

# Can one look and shoot through this window? On the floors whose rooms are there (ATTHouses), not at the corners, where the other walls end (TTHouse::CornerOf), and only close to the eye: farther away the
# rooms are painted, see FACADE. Out: opn, 0 to 1. The measures are those of TTHouseLogic.h: walls 30, clear height 316, pavement 15.
OPEN = """
float top = 15 + 2 * FH; if (abs(D0.x - O1.x) + abs(D0.y - O1.y) < 2) top = max(top, O1.z); if (abs(D0.x - O2.x) + abs(D0.y - O2.y) < 2) top = max(top, O2.z);
float opn = P.z < top && cz < 316 && d > fw && abs(u - W * .5) < W * .5 - ends ? saturate((3600 - length(P - Eye)) / 700) : 0;
"""

# The front of a house on the Moon or on Mars: plates of metal with rivets (style 0), foil of gold below the windows (2), bands between panes (1), or printed from the dust of the place (3). As hull() in site/play/shaders.mjs.
HULL = """
    int k = (int)fmod(seed + .5, 5);
    float3 accent = k == 0 ? float3(.60, .20, .03) : k == 1 ? float3(.04, .08, .26) : k == 2 ? float3(.55, .33, .05) : k == 3 ? float3(.03, .22, .25) : float3(.42, .05, .04), dust = Space < 1.5 ? float3(.40, .40, .41) : float3(.50, .24, .13);
    float2 plate = float2(bw / (bw > 360 ? 3 : style == 1 ? 1 : 2), style == 1 ? 340 : 170), pid = floor(float2(u, z) / plate), q = float2(u, z) - pid * plate, e = min(q, plate - q);
    float who = N_.h1(pid + seed * 1.7), seam = 1 - smoothstep(.7, 1.8 + aa, min(e.x, e.y)), small = saturate(1.4 - aa / 1.6);
    rough = .5;
    if (style == 3 && !ground)   // layers as they came out of the nozzle
    {
        float at = z / 7 + (grime - .5) * .7, r = frac(at) - .5;
        wcol *= (.90 + .16 * N_.h1(float2(floor(at), seed))) * (.86 + .28 * fine) * (1 - .32 * smoothstep(.30, .5, abs(r)) * small); rough = .95;
        bend.z += r * .9 * small; seam = 0;
    }
    else
    {
        wcol *= .93 + .12 * who; wcol = lerp(wcol, float3(.30, .315, .335), step(.87, who));   // a plate that was put in later
        wcol *= 1 - .62 * seam * nearF;
        bend += (Ud * sign(q.x - plate.x * .5) * step(e.x, e.y) + float3(0, 0, sign(q.y - plate.y * .5)) * step(e.y, e.x)) * smoothstep(5, 1, min(e.x, e.y)) * .35 * nearF;
        float2 c1 = float2(e.x - 7, frac(q.y / 17) * 17 - 8.5), c2 = float2(frac(q.x / 17) * 17 - 8.5, e.y - 7);   // rivets along the seams
        wcol = lerp(wcol, float3(.36, .37, .39), smoothstep(1.7 + aa, 1.1, min(length(c1), length(c2))) * small * .8); metal = .35;
        if (style == 2 && !ground && cz < z0 - 14 && abs(fu - bw * .5) < bw * .32)   // foil that keeps the warmth in
        {
            float a = N_.fbm(float2(u, z) * .055), b = N_.fbm(float2(z, u) * .09 + 40);
            wcol = float3(.80, .47, .13) * (.6 + .7 * a); rough = .28; metal = .9; bend = (Ud * (a - .5) + float3(0, 0, b - .5)) * 2.2 * nearF;
        }
        if (who > .62 && who < .70 && e.x > 14 && e.y > 40 && d < -16) { wcol *= .45 + .5 * step(.45, frac(q.y / 6)); rough = .6; }   // a grid that lets heat out
    }
    if (ground)   // the lowest module is darker, with a line of paint
    {
        wcol = lerp(C * .55, float3(.16, .17, .185), .45) * (1 - .6 * seam * nearF); rough = .55; metal = .2;
        wcol = lerp(wcol, float3(.05, .055, .065), step(272, cz) * step(cz, 328)); wcol = lerp(wcol, accent, step(263, cz) * step(cz, 270));
        if (cz < 20) wcol = lerp(.015, float3(.62, .42, .03), smoothstep(-.02, .02, abs(frac((u + z) / 26) - .5) - .25)) * (1 - .5 * grime);
    }
    else if (fmod(fl, 3) < .5) glow += float3(.62, .85, 1) * step(abs(cz - 321), 1.6 + aa * .4) * step(z1 + 3, cz) * 1.6;   // a line of light on every third floor
    if (style != 1 || ground)   // the ring that holds the window
    {
        float flange = smoothstep(-13 - aa, -13, d) * step(d, 0);
        wcol = lerp(wcol, float3(.33, .345, .365), flange); rough = lerp(rough, .35, flange); metal = max(metal, flange * .6);
        bend += (Ud * sign(fu - mid) * rim2.x + float3(0, 0, sign(cz - (z0 + z1) * .5)) * rim2.y) * smoothstep(-9, -13, d) * flange * .35 * nearF;
    }
    float lies = clamp(.75 * smoothstep(260, 0, z) * (.35 + grime) + .16 * grime, 0, .8); wcol = lerp(wcol, dust, lies); metal *= 1 - lies; rough = lerp(rough, .9, lies); wcol *= .90 + .2 * grime;
"""

# The deck of a roof in space: plates of 2.4 m, some of them darker, and the dust that settles. In: P, Nv, plates (1 = there are some). Out: deck.
DECK = """
    float2 did = floor(P.xy / 240), dq = abs(frac(P.xy / 240) - .5) * 240; float dw = max(max(fwidth(P.x), fwidth(P.y)), .4), dn = N_.fbm(P.xy * .011);
    float dseam = smoothstep(117 - dw, 118.5, max(dq.x, dq.y)) * saturate(1.2 - dw * .06);
    if (plates > .5) deck = lerp(float3(.30, .31, .33), float3(.42, .43, .45), N_.h1(did)) * (1 - .6 * dseam) * (1 - .35 * step(.86, N_.h1(did + 7.3)));
    deck = lerp(deck, Space < 1.5 ? float3(.36, .36, .37) : float3(.50, .25, .14), .55 * smoothstep(.45, .75, N_.fbm(P.xy * .0022 + 9)) * step(.5, Nv.z)) * (.85 + .3 * dn);
"""

FACADE = """
float2 sz = D1.xy; float H = D1.z; float seed = D2.x; int style = (int)(D2.y + .5) & 7;
float3 L = P - float3(D0.xy, D0.z);
if (Nv.z > .5)
{
    float n = N_.fbm(P.xy * .01); Rough = lerp(.9, .25, Wet * .8); Glow = 0; Spec = .3; Nrm = Nv; Metal = 0;
    if (Space > .5) { float3 deck = 0; float plates = 1;""" + DECK + """ Rough = .6; return deck; }
    return lerp(float3(.17, .165, .16) * (.75 + n * .5) * (1 - .4 * step(.97, N_.vn(P.xy * .5))), float3(.76, .79, .84), saturate(Snow * 1.25) * smoothstep(.28, .5, n));
}
bool xf = abs(Nv.x) > .5; float s = xf ? sign(Nv.x) : sign(Nv.y);
float3 Ud = xf ? float3(0, -s, 0) : float3(s, 0, 0);
float W = xf ? sz.y : sz.x; float u = dot(L, Ud) + W * .5, z = L.z;
float aa = max(fwidth(u), fwidth(z)) + .01; float nearF = saturate(1.15 - aa / 9);
""" + WINDOWS + """
float win = smoothstep(-aa * .5, aa * .5, d);
float frame = win * (1 - smoothstep(fw - aa * .5, fw + aa * .5, d));
float mull = 0;
if (!base && (style == 0 || style == 2 || ground)) mull = 1 - smoothstep(2, 2 + aa, abs(fu - bw * .5));
if (!base && style == 2) mull = max(mull, 1 - smoothstep(2, 2 + aa, abs(cz - lerp(z0, z1, .62))));
frame = saturate(frame + mull * win);
float2 id = float2(ci + (xf ? 7 : 0) + s * 31 + seed * 13, fl + seed * 5); float r1 = N_.h1(id), r2 = N_.h1(id + 19.7), r3 = N_.h1(id + 47.1);

// Rooms behind the glass: the view ray is followed into a box per window.
float3 R = -V; float3 ray = float3(dot(R, Ud), R.z, max(.05, -dot(R, Nv)));
float3 pos = float3(fu, cz, 0), lo = float3(0, 0, 0), hi = float3(bw, FH, ground ? 620 : 420);
float3 t3 = (lerp(lo, hi, step(0, ray)) - pos) / (abs(ray) < 1e-4 ? (ray < 0 ? -1e-4 : 1e-4) : ray); float t = min(t3.x, min(t3.y, t3.z));
float3 h = pos + ray * t; float depth = h.z / hi.z;
float3 wall = lerp(base ? float3(.50, .53, .56) : float3(.55, .50, .43), float3(.36, .42, .48), r2);
float3 room = t == t3.z ? wall * .85 : t == t3.y ? (ray.y > 0 ? float3(.75, .74, .7) : base ? float3(.17, .18, .20) : float3(.22, .15, .10)) : wall;
if (base && t != t3.y) room *= 1 - .45 * step(.94, frac((t == t3.z ? h.x : h.z) / 118)) - .4 * step(abs(h.y - 96), 3);
float item = step(.35, N_.vn(float2(floor(h.x / 45) + r1 * 90, 3))) * step(h.y, ground ? 150 : 110 + r3 * 50) * (t == t3.z);
room = lerp(room, (base ? float3(.30, .32, .35) : float3(.16, .12, .10)) + r3 * .12, item * .8);
if (ground && t != t3.y && h.y < 236)
{
    // Shops: shelves with goods along the walls.
    float along = t == t3.z ? h.x : h.z; float2 sc = float2(along / 15, h.y / 47), si = floor(sc), sf = sc - si; float g1 = N_.h1(si + id * 3 + (t == t3.z ? 0 : 50)), g2 = N_.h1(si + id * 3 + 77);
    float3 goods = lerp(float3(.30, .24, .18), .26 + .24 * cos(6.283 * (g1 * .45 + r2 + float3(0, .3, .6))), .6) * (.25 + g2 * .4);
    if (base) goods = lerp(goods, float3(.40, .41, .43), step(.4, g2) * .85);
    room = lerp(room * .55, goods, step(sf.y, .55 + g2 * .3) * step(abs(sf.x - .5), .46) * step(.05, g1));
    room = lerp(room, base ? float3(.34, .36, .38) : float3(.30, .22, .15), step(.93, sf.y));
}
float lit = step(r1, ground ? .85 : D2.z);
float lampd = (t == t3.y && ray.y > 0) ? smoothstep(70, 30, length(float2(h.x - bw * .5, h.z - hi.z * .5))) : 0;
float3 warm = lerp(float3(1, .72, .42), float3(.85, .92, 1), step(base ? .22 : .7, r2));
float3 inside = room * (1 - depth * .55) * lerp(.10, 1, lit);
float blind = step(.45, r3) * step(z1 - (z1 - z0) * frac(r3 * 7.3) * .75, cz) * (ground ? 0 : 1) * (style == 1 ? .6 : 1);
inside = lerp(inside, float3(.62, .60, .55) * (.8 + .2 * step(.5, frac(cz / 9))) * lerp(.35, .75, lit), blind);
inside *= smoothstep(0, 26, z1 - cz) * .6 + .4;
inside = lerp(float3(.10, .12, .14), inside, nearF * .85 + .15);

// Solid wall.
float3 wcol = C; float rough = .82; float grime = N_.fbm(float2(u, z) * .004 + seed), fine = N_.fbm(float2(u, z) * .03 + seed);
float metal = 0; float3 glow = 0, bend = 0;
if (base)
{""" + HULL + """}
else if (style == 2)
{
    float2 bq = float2(u / 24, z / 8); bq.x += .5 * fmod(abs(floor(bq.y)), 2); float2 bi = floor(bq), bf = (bq - bi) * float2(24, 8);
    float2 be = min(bf, float2(24, 8) - bf); float bn = saturate(1 - aa / 2.2);
    wcol *= 1 + (N_.h1(bi) - .5) * .45 * bn; wcol = lerp(wcol, float3(.42, .39, .35), (1 - smoothstep(.3, .9, min(be.x, be.y))) * bn * .8); rough = .9;
}
else if (style == 0) wcol *= 1 + (fine - .5) * .14;
else { float jd = min(min(fu, bw - fu), min(cz, FH - cz)); wcol *= 1 - (1 - smoothstep(.8, 2 + aa, jd)) * .5 * nearF; wcol *= 1 + (fine - .5) * .12; }
if (!base)
{
float sill = step(z0 - 12, cz) * step(cz, z0) * step(wc.x, hw + 8) * (style == 0 || style == 2) * !ground; wcol = lerp(wcol, float3(.62, .60, .56), sill * .8);
float slab = smoothstep(9 + aa, 9, cz) * !ground * (style != 1); wcol = lerp(wcol, C * 1.25 + .03, slab * .6);
wcol *= 1 - smoothstep(z0, z0 - 90, cz) * step(wc.x, hw) * grime * .35; wcol *= lerp(.72, 1, smoothstep(0, 260, z)); wcol *= .86 + grime * .28;
}
if (ground && !base)
{
    wcol = lerp(C * .55, float3(.10, .10, .11), .55); float sg = step(272, cz) * step(cz, 328) * step(wc.x, hw);
    float3 hue = .5 + .5 * cos(6.283 * (N_.h1(id + 3) + float3(0, .33, .67))); hue = lerp(dot(hue, .333), hue, .6);
    wcol = lerp(wcol, hue * .16 + .01, sg); glow += hue * sg * .03; rough = lerp(rough, .4, sg);
}
float3 fcol = base ? float3(.045, .048, .055) : style == 0 ? float3(.72, .71, .68) : style == 2 ? float3(.09, .10, .10) : float3(.05, .055, .06);
float g = win * (1 - frame);
float3 col = lerp(lerp(wcol, fcol, frame), inside * .55, g);
Rough = lerp(lerp(rough, .4, frame), .045 + .05 * N_.vn(float2(u, z) * .006), g); Spec = lerp(.45, .85, g); Metal = metal * (1 - win);
Glow = glow + g * (inside * lit * warm * (ground ? 1.6 : 1.25) + lampd * lit * warm * 6) * nearF + g * lit * warm * .22 * (1 - nearF);
// Recessed windows: bend the normal along the reveal, plus slightly uneven panes.
float3 nn = Nv; float rim = smoothstep(7, 0, abs(d)) * nearF * (1 - g);
nn += bend * (1 - win) + (Ud * sign(fu - mid) * rim2.x + float3(0, 0, sign(cz - (z0 + z1) * .5)) * rim2.y) * rim * .5 * (style == 1 ? .3 : 1);
nn += (Ud * (r2 - .5) + float3(0, 0, r3 - .5)) * g * .012; Nrm = normalize(nn);
return col;"""


# The fronts of the houses are thin boxes (ShellOf in TTCityGenerator.cpp, OuterWall = 18). Their inner sides are drawn together into
# one point: nobody would see them but somebody who looks out of a window, and there they would hide the city.
INNER = """
float2 q = P.xy - D0.xy, edge = D1.xy * .5 - 19; float3 n = round(Nv);
bool inner = (abs(n.x) > .5 && n.x * q.x < 0 && abs(q.x) > edge.x) || (abs(n.y) > .5 && n.y * q.y < 0 && abs(q.y) > edge.y);
return inner ? D0 - P : float3(0, 0, 0);"""


# Holes in the fronts. The shadows and the light of the city see closed walls: the rooms have light of their own.
HOLES = """
int style = (int)(D2.y + .5); if (style < 8 || abs(Nv.z) > .5) return 1;
#if defined(LUMEN_CARD_CAPTURE) && LUMEN_CARD_CAPTURE
return 1;
#else
if (GetShadowReplaceState() || length(P - Eye) > 3600) return 1;
style &= 7; float3 L = P - D0; bool xf = abs(Nv.x) > .5; float s = xf ? sign(Nv.x) : sign(Nv.y);
float W = xf ? D1.y : D1.x; float u = (xf ? -s * L.y : s * L.x) + W * .5, z = L.z;""" + WINDOWS + OPEN + """
if (!base && (style == 0 || style == 2 || ground) && wc.x < 2) opn = 0;
if (!base && style == 2 && abs(cz - lerp(z0, z1, .62)) < 2) opn = 0;
float dither = frac(52.9829189 * frac(dot(Parameters.SvPosition.xy + 5.588238 * (float)View.StateFrameIndexMod8, float2(.06711056, .00583715))));
return opn > .02 + .96 * dither ? 0 : 1;
#endif"""


def eye(b):
    """Where the camera is."""
    t = b.node('TruncateLWC')
    b.link(b.node('CameraPositionWS'), t, '')
    return t


def facade():
    """Buildings. Custom data per instance: centre x/y, base z, size x/y, height, seed, style, lit share, colour."""
    b = Builder('M_Facade', blend='BLEND_MASKED', world_normal=True)
    zero = unreal.LinearColor(0, 0, 0, 1)
    d = [b.node('PerInstanceCustomData3Vector', data_index=i * 3, const_default_value=zero) for i in range(4)]
    c = b.custom(FACADE, {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'V': b.node('CameraVectorWS'), 'D0': d[0], 'D1': d[1], 'D2': d[2], 'C': d[3], 'Snow': b.look('Snow'), 'Wet': b.look('Wet'), 'Space': b.look('Space')},
                 [('Rough', 1), ('Spec', 1), ('Metal', 1), ('Glow', 3), ('Nrm', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'METALLIC', 'Metal'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'SPECULAR', 'Spec'); b.out(c, 'EMISSIVE_COLOR', 'Glow'); b.out(c, 'NORMAL', 'Nrm')
    b.out(b.custom(INNER, {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'D0': d[0], 'D1': d[1]}), 'WORLD_POSITION_OFFSET')
    b.out(b.custom(HOLES, {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'D0': d[0], 'D1': d[1], 'D2': d[2], 'Eye': eye(b), 'O1': b.look('Open1'), 'O2': b.look('Open2'), 'Space': b.look('Space')}, result=1), 'OPACITY_MASK')
    return b.done()


MOST_BROKEN = 16   # ATTCityGenerator::MostBroken

GLASS = """
// The glass of the windows that are open to look through: the sky in it, and what is left of a broken one.
float3 n = normalize(Nv); Opacity = 0; if (abs(n.z) > .5) return 0;
int style = (int)(D2.y + .5) & 7; float seed = D2.x; float3 L = P - D0; bool xf = abs(n.x) > .5; float s = xf ? sign(n.x) : sign(n.y);
// The inner side has the same windows, counted from the same end.
bool inside = xf ? n.x * L.x < 0 : n.y * L.y < 0; if (inside) s = -s;
float3 Ud = xf ? float3(0, -s, 0) : float3(s, 0, 0); float W = xf ? D1.y : D1.x; float u = dot(L, Ud) + W * .5, z = L.z;""" + WINDOWS + OPEN + """
if (opn <= 0) return 0;
float a = .05 + .70 * pow(1 - saturate(abs(dot(n, V))), 4), shine = 0;
float4 B[""" + str(MOST_BROKEN) + """] = {""" + ', '.join(f'B{k}' for k in range(MOST_BROKEN)) + """};
for (int k = 0; k < """ + str(MOST_BROKEN) + """; ++k)
{
    float3 q = B[k].xyz - D0;
    if (B[k].w < .5 || abs(dot(B[k].xyz - P, n)) > 60 || floor((dot(q, Ud) + W * .5) / bw) != ci || floor(q.z / FH) != fl) continue;
    float2 p = float2(u, z); float left = 40 * pow(N_.fbm(p * .035 + seed), 1.6) + 14 * abs(frac((u + z) / 23) - .5) - 9 - (d - fw);   // pieces in the frame
    if (left < 0) return 0;
    shine = smoothstep(1.6, 0, left) * .5;
}
Opacity = saturate(a + shine) * opn; return Sky * (1 + shine);"""


def house_glass():
    """Custom data as M_Facade. The sky in it comes from the sky light; no pane hangs quite straight."""
    b = Builder('M_HouseGlass', blend='BLEND_TRANSLUCENT', shading='MSM_UNLIT')
    zero = unreal.LinearColor(0, 0, 0, 1)
    d = [b.node('PerInstanceCustomData3Vector', data_index=i * 3, const_default_value=zero) for i in range(3)]
    way = b.custom('float3 n = normalize(Nv), r = reflect(-V, n); float2 id = floor((P.xy + P.yx * .37) / 210) + floor(P.z / 340); r += (float3(N_.h1(id), N_.h1(id + 7.7), N_.h1(id + 3.1)) - .5) * .12; return normalize(float3(r.xy, abs(r.z) + .04));',
                   {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'V': b.node('CameraVectorWS')})
    sky = b.node('SkyLightEnvMapSample')
    b.link(way, sky, 'Direction')
    b.link(b.num('Blur', .12), sky, 'Roughness')
    inputs = {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'V': b.node('CameraVectorWS'), 'D0': d[0], 'D1': d[1], 'D2': d[2], 'Eye': eye(b), 'O1': b.look('Open1'), 'O2': b.look('Open2'), 'Space': b.look('Space'), 'Sky': sky}
    for k in range(MOST_BROKEN):
        v = b.node('VectorParameter', parameter_name=f'Broken{k}', default_value=unreal.LinearColor(0, 0, 0, 0))
        inputs[f'B{k}'] = v_rgba(b, v)
    c = b.custom(GLASS, inputs, [('Opacity', 1)])
    b.out(c, 'EMISSIVE_COLOR', 'return'); b.out(c, 'OPACITY', 'Opacity')
    return b.done()


INTERIOR = """
// Ground floors of the houses. They have light of their own: four lamps below the ceiling and what the walls give back.
float3 q = P - D0; float2 H = D1.xy; int surf = (int)(D1.z + .5), house = (int)(D2.x + .5); float seed = D2.y;
float3 n = normalize(Nv), v = V;
float aa = max(fwidth(P.x) + fwidth(P.y), fwidth(P.z)) + .001, nearF = saturate(1.2 - aa / 5);
float f = N_.fbm(P.xy * .011 + P.z * .007 + seed), g = N_.vn(float2(P.x + P.y, P.z) * .13);
float3 c = C.rgb, glow = 0; float rough = .6, metal = 0; Hole = 0;
float3 accent = house == 0 ? float3(.62, .20, .03) : house == 1 ? float3(.55, .33, .05) : house == 2 ? float3(.05, .13, .34) : house == 3 ? float3(.60, .42, .04) : house == 4 ? float3(.03, .30, .30) : float3(.05, .12, .36);   // in space
if (surf == 0)
{
    // Furniture: the vertex alpha says painted (1), cloth or label in the colour of the house (.75), metal (.5) or light (0).
    int k = (int)fmod(seed, 6);
    float3 tone = k == 0 ? float3(.9, .35, .25) : k == 1 ? float3(.35, .6, .75) : k == 2 ? float3(.85, .65, .3) : k == 3 ? float3(.45, .6, .4) : k == 4 ? float3(.75, .72, .66) : float3(.5, .4, .6);
    float lamp = step(A, .25); metal = step(.25, A) * step(A, .62); float tint = step(.62, A) * step(A, .87);
    c *= lerp(float3(1, 1, 1), tone, tint) * (.86 + .28 * f); rough = lerp(rough, .35, metal); glow = c * lamp * 1.6;
}
else if (surf == 1 && Space > .5)   // panels, a line of light and a band in the colour of the house, cables below the ceiling
{
    bool across = abs(n.x) > .5; float along = across ? P.y : P.x, up = q.z, id = floor(along / 120), x = (frac(along / 120) - .5) * 120, e = 60 - abs(x);
    float who = frac(sin(id * 12.9898 + floor(D0.z / 340) * 3.1 + (across ? 5 : 0)) * 43758.5453), small = saturate(1.3 - aa * .6);
    c = float3(.60, .62, .645) * (.95 + .08 * who + .05 * f); rough = .42;
    if (up < 92) c = lerp(float3(.30, .315, .335), float3(.24, .25, .27), step(.7, who));
    float seam = max(1 - smoothstep(.4, .9 + aa, e), max(1 - smoothstep(.4, .9 + aa, abs(up - 92)), 1 - smoothstep(.4, .9 + aa, abs(up - 186)))); c *= 1 - .6 * seam * small;
    c = lerp(c, .30, smoothstep(1.2 + aa, .8, length(float2(e - 5, min(abs(up - 100), min(abs(up - 180), abs(up - 192)))))) * small);
    if (who > .72 && up > 110 && up < 174 && abs(x) < 44)   // switches and small lamps
    {
        float2 g2 = float2(x + 44, up - 110) / 8.8, cell = floor(g2), off = abs(frac(g2) - .5); float h1 = frac(sin(dot(cell + id, float2(12.9898, 78.233))) * 43758.5453);
        c = float3(.09, .095, .105);
        if (max(off.x, off.y) < .33 && h1 > .35) { c = float3(.26, .27, .29); if (h1 > .72) glow += (h1 > .93 ? float3(1, .16, .05) : h1 > .84 ? float3(1, .62, .12) : float3(.2, .85, 1)) * .9 * small; }
    }
    else if (who > .58 && who < .66 && up > 12 && up < 80 && abs(x) < 46) c *= .35 + .65 * step(.4, frac(up / 5.5));   // a grid for the air
    c = lerp(c, accent, step(abs(up - 252), 5));
    if (up > 266) { c = float3(.20, .21, .225) * (.55 + .6 * abs(sin(up * .42))); rough = .5; }
    if (abs(up - 96.5) < 1.4) { c = .7; glow += float3(.55, .80, 1) * 1.5; }
    if (up < 13) c = float3(.06, .063, .07);
    if (D2.z > .5)   // the windows of the front, as below
    {
        int style = (int)(D2.z + .5) - 1; float W = 2 * ((across ? H.y : H.x) + 30), u = (across ? q.y : q.x) + W * .5, z = q.z + (style > 3 ? 0 : 340);
        style &= 3;""" + WINDOWS + """
        float ed = d - fw;
        if (ed > -16.5 && abs(u - W * .5) < W * .5 - 30)   // a ring of metal, the frame, and what there is outside
        {
            float pane = step(0, ed); Hole = pane; rough = .35;
            c = ed > -7 ? float3(.05, .053, .06) : float3(.36, .375, .395); glow = 0;
            if (pane > .5) c = Space < 1.5 ? lerp(float3(.16, .16, .165), float3(.004, .004, .006), step(105, q.z)) : lerp(float3(.34, .17, .09), float3(.52, .36, .25), saturate((q.z - 95) / 60));
        }
    }
}
else if (surf == 1)
{
    c = house == 0 ? float3(.62, .56, .45) : house == 1 ? float3(.50, .30, .19) : house == 2 ? float3(.55, .55, .56) : house == 3 ? float3(.42, .41, .39) : house == 4 ? float3(.66, .72, .68) : float3(.48, .54, .62);
    float3 base = house == 1 ? float3(.17, .095, .05) : house == 3 ? c * .8 : c * float3(.50, .56, .58);
    if (house == 1) { float w = frac((P.x + P.y) / 13); base *= 1 - .5 * smoothstep(.06 + aa / 13, .03, min(w, 1 - w)) * nearF; }
    c = lerp(c, base, smoothstep(109, 108.4, q.z)) * (.88 + .16 * f + .08 * g);
    if (house != 3) c *= 1 - .5 * smoothstep(3, 1.6, abs(q.z - 110)) * nearF;
    c = lerp(c, float3(.10, .09, .08), step(q.z, 14)); rough = .85;
    if (D2.z > .5)   // the windows of the front, seen from inside: 1 and its style, 4 more for shop windows
    {
        int style = (int)(D2.z + .5) - 1; float W = 2 * ((abs(n.x) > .5 ? H.y : H.x) + 30), u = (abs(n.x) > .5 ? q.y : q.x) + W * .5, z = q.z + (style > 3 ? 0 : 340);
        style &= 3;""" + WINDOWS + """
        float night = step(Light, .4), ed = d - fw;
        if (ed > -7 && abs(u - W * .5) < W * .5 - 30)
        {
            float pane = step(0, ed) * (style == 0 || style == 2 || ground ? step(2, wc.x) : 1) * (style == 2 ? step(2, abs(cz - lerp(z0, z1, .62))) : 1); Hole = pane; float3 day = lerp(float3(.62, .72, .80), float3(.34, .55, .86), saturate((q.z - 125) / 100)) * (.92 + .16 * f);
            c = lerp(float3(.60, .59, .56), lerp(day, float3(.03, .04, .09), night), pane); rough = .35; glow = day * pane * .35 * (1 - night);
        }
    }
}
else if (surf == 2 && Space > .5)   // plates one does not slip on
{
    float2 id = floor(P.xy / float2(120, 60)), b = min(frac(P.xy / float2(120, 60)), 1 - frac(P.xy / float2(120, 60))) * float2(120, 60);
    float2 t = abs(frac(P.xy * .09 + float2(0, .5 * fmod(abs(floor(P.x * .09)), 2))) - .5); float who = frac(sin(dot(id, float2(12.9898, 78.233))) * 43758.5453);
    c = (house == 4 ? float3(.44, .46, .48) : float3(.205, .215, .23)) * (.86 + .28 * who) * (.9 + .2 * f);
    c *= 1 + .35 * (smoothstep(.22, .14, max(t.x * .6, t.y * 1.6)) - .3) * saturate(1.2 - aa * .4);
    c *= 1 - .65 * smoothstep(1.1 + aa, .5, min(b.x, b.y)) * nearF; rough = .38;
    float2 rest = H - abs(q.xy); float edge = min(rest.x, rest.y);
    c = lerp(c, accent, step(abs(edge - 32), 3)); if (abs(edge - 7) < 1.2) glow += float3(.55, .80, 1) * 1.2;
}
else if (surf == 2)
{
    if (house < 2)
    {
        float2 b = P.yx / float2(17, 190); b.y += N_.h1(float2(floor(b.x), 3)); float2 id = floor(b), e = min(frac(b), 1 - frac(b)) * float2(17, 190);
        c = (house == 0 ? float3(.34, .22, .12) : float3(.22, .13, .075)) * (.75 + .5 * N_.h1(id)) * (.85 + .3 * N_.fbm(P.xy * float2(.02, .35) + id.x * 3));
        c *= 1 - .6 * smoothstep(.7, .25, min(e.x, e.y)) * nearF; rough = .5;
    }
    else if (house == 3) { c = float3(.32, .315, .30) * (.7 + .5 * f) * (.9 + .2 * g); rough = .7; }
    else
    {
        float2 b = P.xy / 60, id = floor(b), e = min(frac(b), 1 - frac(b)) * 60;
        c = lerp(float3(.60, .59, .56), float3(.40, .42, .44), house == 5 ? .9 : fmod(abs(id.x + id.y), 2) * .55) * (.92 + .12 * f);
        c *= 1 - .5 * smoothstep(.7, .25, min(e.x, e.y)) * nearF; rough = .3;
    }
}
else if (Space > .5)   // pipes and trays for cables between plates
{
    float at = frac(P.y / 240) * 240; float2 b = min(frac(P.xy / float2(120, 60)), 1 - frac(P.xy / float2(120, 60))) * float2(120, 60);
    c = float3(.50, .515, .535) * (1 - .45 * smoothstep(1.3 + aa, .6, min(b.x, b.y)) * nearF); rough = .6;
    if (at < 42) { c = float3(.16, .17, .185) * (.5 + .8 * abs(sin(at * .45))); c = lerp(c, float3(.55, .34, .09), step(abs(at - 21), 3)); if (frac(P.x / 120) < .05) c = .32; }
}
else { float2 e = min(frac(P.xy / 60), 1 - frac(P.xy / 60)) * 60; c = float3(.68, .67, .64) * (1 - .35 * smoothstep(1, .4, min(e.x, e.y)) * nearF); rough = .9; }
float3 warm = house == 0 ? float3(1, .88, .70) : house == 1 ? float3(1, .74, .48) : house == 2 ? float3(.95, .93, .88) : house == 3 ? float3(.92, .84, .68) : house == 4 ? float3(.90, 1, .98) : float3(.86, .94, 1.05);
float2 wall = H - abs(q.xy); float upright = step(abs(n.z), .5);
float3 sum = c * (.30 + .07 * n.z) * lerp(.72, 1, smoothstep(0, 90, min(wall.x, wall.y) + upright * 90)) * lerp(.75, 1, smoothstep(10, 110, q.z));
for (int i = 0; i < 4; ++i)
{
    float3 to = (float3((float2(i & 1, i >> 1) - .5) * H, 312) - q) * .01; float l2 = dot(to, to); float3 b = to / sqrt(l2 + 1e-4);
    sum += (c * saturate(dot(n, b)) * 1.7 + .04 * pow(saturate(dot(n, normalize(v + b))), lerp(60, 12, rough)) * 1.4) / (1.4 + l2 * .42);
}
Rough = rough; Metal = metal * .6; Glow = sum * warm * Light + glow;
return c * .7;"""


def shade():
    """The soft shadow below furniture and people indoors, where no lamp throws one: a flat box over the floor that only darkens. Custom data per instance: half size x/y (cm), corner radius, how dark."""
    b = Builder('M_Shade', blend='BLEND_TRANSLUCENT', shading='MSM_UNLIT')
    c = b.custom("""
const float soft = 30; float2 h = D.xy, p = abs(L.xy / 50 * (h + soft)) - (h - R);
float d = length(max(p, 0)) + min(max(p.x, p.y), 0) - R;
return Dark * pow(saturate(.5 - d / (2 * soft)), 1.4) * step(.5, Nv.z);""", {'L': b.node('LocalPosition'), 'D': b.node('PerInstanceCustomData3Vector', data_index=0, const_default_value=unreal.LinearColor(50, 50, 5, 1)),
        'R': b.node('PerInstanceCustomData', data_index=2, const_default_value=5), 'Dark': b.node('PerInstanceCustomData', data_index=3, const_default_value=.5), 'Nv': b.node('VertexNormalWS')}, result=1)
    b.out(b.node('Constant3Vector', constant=unreal.LinearColor(0, 0, 0, 1)), 'EMISSIVE_COLOR'); b.out(c, 'OPACITY')
    return b.done()


def interior():
    """The floors of the houses. Custom data per instance: middle of the room x/y and its floor, half size x/y, surface (0 furniture, 1 wall, 2 floor, 3 ceiling), kind of house, number of the house, floor.
    M_InteriorWall is for the walls of the upper floors: the same, but the panes of its windows are holes."""
    room('M_Interior')
    room('M_InteriorWall', 'BLEND_MASKED')


def room(name, blend='BLEND_OPAQUE'):
    b = Builder(name, blend=blend)
    zero = unreal.LinearColor(0, 0, 0, 1)
    d = [b.node('PerInstanceCustomData3Vector', data_index=i * 3, const_default_value=zero) for i in range(3)]
    v = b.node('VertexColor')
    c = b.custom(INTERIOR, {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'V': b.node('CameraVectorWS'), 'D0': d[0], 'D1': d[1], 'D2': d[2], 'C': v, 'A': (v, 'A'), 'Light': b.num('Light', .5), 'Space': b.look('Space')},
                 [('Rough', 1), ('Metal', 1), ('Glow', 3), ('Hole', 1)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'METALLIC', 'Metal'); b.out(c, 'EMISSIVE_COLOR', 'Glow')
    if blend == 'BLEND_MASKED':
        solid = b.node('OneMinus')
        b.link(c, solid, '', 'Hole')
        b.out(solid, 'OPACITY_MASK')
    return b.done()


def leaf():
    """Trees of the map, and M_Bush for hedges and tufts, which do not blossom."""
    for name in ('M_Leaf', 'M_Bush'):
        foliage(name)


def foliage(name):
    b = Builder(name, shading='MSM_TWO_SIDED_FOLIAGE', two_sided=True)
    v = b.node('VertexColor')
    tree = name == 'M_Leaf'
    c = b.custom("""
float tone = N_.fbm(P.xy * .0012 + 5);
float3 col = """ + ('lerp(C, C2, step(.5, frac(Which * 7.31)))' if tree else 'C') + """ * lerp(float3(.8, .9, .8), float3(1.3, 1.08, .8), tone) * (.5 + V.g * .8);
Sub = col * """ + ('lerp(float3(1.05, 1.1, .5), float3(1, .9, .8), saturate((C.r - C.g) * 4))' if tree else 'float3(1.05, 1.1, .5)') + """ * .8;
float s = Snow * .85 * smoothstep(.25, .75, Nv.z + (N_.fbm(P.xy * .02 + P.z * .03) - .5) * .7); Sub = lerp(Sub, float3(.30, .33, .37), s); return lerp(col, float3(.78, .81, .86), s);""",
                 {'P': b.position(), 'Nv': b.node('VertexNormalWS'), 'C': b.look('Leaf' if tree else 'Bush'), 'V': v, 'Snow': b.look('Snow'), **({'C2': b.look('Leaf2'), 'Which': b.node('PerInstanceRandom')} if tree else {})}, [('Sub', 3)])
    w = b.custom("""
float t = T * 1.3 + dot(P.xy, float2(.004, .003));
return float3(sin(t) + .5 * sin(t * 2.7 + P.z * .02), cos(t * .9) * .7, sin(t * 1.9 + P.x * .03) * .35) * Amt * saturate(P.z * .002);""",
                 {'P': b.position(), 'T': b.node('Time'), 'Amt': b.num('Wind', 3)})
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'SUBSURFACE_COLOR', 'Sub'); b.out(b.num('Roughness', .7), 'ROUGHNESS')
    b.out(b.num('Specular', .25), 'SPECULAR'); b.out(w, 'WORLD_POSITION_OFFSET')
    b.done()


# Folds in the clothes, in cm of the reference pose: where a sleeve or a leg bends, above the hems, and from the armpits down.
FOLDS = """struct Cloth_
{
    float Fold(float3 L, float arm, float along, float cuff)
    {
        TTNoise N; float ax = abs(L.x), a = N.fbm(float2(L.x * .5 + L.y * .6, L.z * .32) * .22) - .5, b = N.fbm(float2(L.x * .6 - L.y * .4, L.z * .5) * .24 + 7.3), q = a * 7, h = 0;
        if (arm > .5)
        {
            float e = (along - 24) / 7.5, s = along / 6.5;
            h = .60 * abs(sin((along + L.y * .55 + q) * .62)) * exp(-e * e) + .48 * abs(sin((along - L.y * .45 + q) * .80)) * smoothstep(cuff - 17, cuff - 5, along) + .45 * abs(sin((along - L.y * .9 + q) * .40)) * exp(-s * s);
        }
        else if (L.z > 92)
        {
            float w = (L.z - 103) / 6.5, s = (L.z - 126) / 11;
            h = .62 * abs(sin((L.z + q + L.x * .16) * .52)) * exp(-w * w) + .50 * abs(sin((L.z * .55 + ax * .85 + q) * .46)) * smoothstep(3, 14, ax) * exp(-s * s);
        }
        else
        {
            float k = (L.z - 50) / 8.5; float2 c = float2(ax, L.z - 87.5);
            h = (.62 * abs(sin((L.z + L.y * .5 + q) * .54)) * exp(-k * k) * (L.y < 0 ? 1 : .6) + .70 * abs(sin((L.z + L.y * .25 + q) * .58)) * smoothstep(27, 13, L.z) + .50 * abs(sin((atan2(c.y, c.x + 2) + a * 1.4) * 5)) * exp(-dot(c, c) * .0075)) * 1.35;
        }
        return h * 1.4 * (.35 + 1.3 * b) + .5 * a;
    }
}; Cloth_ K_;"""


def person(folder):
    """Dresses the mannequin: clothes and skin are zones of the reference pose."""
    b = Builder('M_Person', skeletal=True, blend='BLEND_MASKED', world_normal=True, two_sided=True)
    pre, vi = b.node('PreSkinnedPosition'), b.node('VertexInterpolator')
    b.link(pre, vi, '')
    tex = lambda n, st: b.node('TextureSampleParameter2D', parameter_name=n, sampler_type=getattr(unreal.MaterialSamplerType, st))
    nrm, mra = tex('Normal', 'SAMPLERTYPE_NORMAL'), tex('MRA', 'SAMPLERTYPE_MASKS')
    for node, path in ((nrm, f'{folder}/Manny/T_Manny_01_BN'), (mra, f'{folder}/Manny/T_Manny_01_MRA')):
        node.set_editor_property('texture', unreal.load_asset(path))
    c = b.custom(FOLDS + """
float ax = abs(L.x); float3 col; float r = .82; float nl = 147.5 + ax * ax * .05 + 3.6 * smoothstep(1, -3, L.y) * smoothstep(12.5, 7, ax); bool suit = Suit > .5, front = L.y > 0; Soft = .25;
float along = (ax - 18.5) * .643 - (L.z - 141) * .766;   /* from the shoulder down the arm */
float arm = smoothstep(17.5, 19, ax - max(0, L.z - 138) * .3) * step(max(70, 110 - (ax - 17.5) * 1.3), L.z);
if (nl < L.z && ax < 12.6) { bool shirt = suit && L.z < nl + 3.2 - .9 * smoothstep(4, 0, ax) * front; col = shirt ? float3(.74, .74, .72) : Skin; r = .5; }
else if (arm > .5)
{
    bool bare = along > lerp(50, 19, Sleeve); col = bare ? Skin : Shirt; r = bare ? .5 : .82; Soft = bare ? .9 : .2;
    if (suit && !bare && along > 48.2) col = float3(.72, .72, .70);
    if (!suit && !bare) col *= 1 - .4 * smoothstep(.5, .2, abs(along - lerp(48.6, 17.6, Sleeve)));
}
else if (L.z > (suit ? 86 : 96))
{
    col = Shirt;
    if (suit && front)
    {
        float v = max(0, L.z - 116) * .19; float lapel = v + 3.4 - 1.4 * step(133, L.z) * step(L.z, 134.5);
        if (L.z > 116 && ax < v)
        {
            col = float3(.74, .74, .72); r = .7; float tie = L.z > 142.5 ? 1.9 + (L.z - 142.5) * .18 : 1.35 + (142.5 - L.z) * .035;
            if (ax < tie) { col = Tie * (1 + .25 * step(.5, frac((L.x + L.z) * .35))); r = .45; } col *= .55 + .45 * smoothstep(0, .9, abs(v - ax)) * smoothstep(-.1, .35, abs(ax - tie) + .12);
        }
        else if (L.z > 110 && ax < lapel) { col = Shirt * 1.5 + .006; r = .5; col *= .5 + .5 * smoothstep(0, .35, lapel - ax); }
        else if (ax < .18) col *= .35;
        if (length(float2(L.x - 1.2, L.z - 112)) < .75 || length(float2(L.x - 1.2, L.z - 103)) < .75) { col = float3(.05, .05, .05); r = .25; }
        if (L.x > 8.2 && L.x < 11 && L.z > 130.8 && L.z < 131.8 + .3 * sin(L.x * 4)) { col = float3(.74, .74, .72); }
    }
    else if (!suit)
    {
        if (front && Open > .5) { float o = 1.6 + (L.z - 96) * .035; if (ax < o) { col = Inner; } else if (ax < o + .5) col *= .5; }
        else if (front) { col *= 1 - smoothstep(.25, .1, abs(ax - 1.2)) * .4; if (ax < .42 && abs(frac(L.z / 8.5) - .5) * 8.5 < .42) { col = lerp(col, float3(.8, .8, .78), .6); r = .35; } }
        float collar = smoothstep(2.6, 2.2, nl - L.z); col = lerp(col, col * 1.15 + .02, collar); col *= 1 - .45 * smoothstep(.35, .1, abs(nl - L.z - 2.5));
    }
}
else if (L.z > 92) { col = float3(.03, .02, .015); r = .45; if (front && ax < 2.2) { col = float3(.45, .42, .36); r = .3; } }
else if (L.z > 10.5) { col = Pants; float crease = smoothstep(.5, .1, abs(ax - 10.5 - (90 - L.z) * .035)) * (suit ? .5 : .15) * front; col *= 1 + crease; if (!suit) col *= 1 - .35 * smoothstep(.35, .1, abs(L.z - 13)); }
else { col = suit ? float3(.012, .012, .013) : L.z < 2.2 ? float3(.65, .64, .6) : Shoes; r = suit ? .2 : .6; }
Glow = 0;
if (Piping > .5)   // earned clothes: bands around chest and arms, or lines along the edges and the trousers
{
    float line_ = 0; bool cloth = r > .75;
    if (Piping < 1.5) { if (cloth && L.z > 96) line_ = arm > .5 ? smoothstep(1.1, .9, abs(along - 19)) + smoothstep(.55, .4, abs(along - 22)) : smoothstep(1.1, .9, abs(L.z - 127)) + smoothstep(.55, .4, abs(L.z - 124)); }
    else if (arm > .5) { if (cloth) line_ = smoothstep(.7, .55, abs(along - 45)); }
    else if (cloth && L.z > 86 && front)
    {
        float edge = suit ? max(0, L.z - 116) * .19 + 3.4 - 1.4 * step(133, L.z) * step(L.z, 134.5) : 1.6 + (L.z - 96) * .035 + .9;
        line_ = smoothstep(.42, .28, abs(ax - edge)) * step(suit ? 110 : 96, L.z);
    }
    if (arm < .5 && L.z > 14 && L.z < 91) line_ = smoothstep(.75, .55, abs(L.y - lerp(-2.5, 0, saturate(L.z / 90)))) * step(9 + (90 - L.z) * .02, ax);
    line_ = saturate(line_); col = lerp(col, Trim, line_); r = lerp(r, .35, line_); Glow = Trim * line_ * TrimGlow;
}
if (Gloved > .5 && arm > .5 && along > 50) { col = Gloves; r = .8; Soft = .3; }
if (OwnShoes > .5 && L.z <= 10.5 && arm < .5) { col = L.z < 2.2 ? float3(.65, .64, .6) : Shoes; r = .45; }
float weave = N_.vn(float2(L.x + L.y, L.z) * 3.1) - .5; col *= 1 + weave * .16 * step(.8, r);
bool cloth = r > .75; H = K_.Fold(L, arm, along, lerp(48.6, 17.6, Sleeve));
if (cloth)
{
    col *= .84 + .32 * H;   // less light reaches the bottom of a fold
    if (arm < .5 && L.z < 92)
    {
        bool jeans = !suit && Pants.b > Pants.r * 1.8; float rub = N_.fbm(float2(L.x * .3 + L.y * .2, L.z * .2));
        if (jeans) col = lerp(col, dot(col, float3(.3, .5, .2)) * 1.5 + col * .5, .18 + .5 * smoothstep(1, 7, abs(L.y)) * smoothstep(26, 0, abs(L.z - 66)) * rub);   // worn jeans
        float sewn = smoothstep(.28, .10, abs(L.y)) * step(12, ax); float2 q = abs(float2(ax - 8, L.z - 80 + .1 * abs(ax - 8))) - float2(4, 4.8);
        if (L.z > 70 && !suit) sewn = max(sewn, front ? smoothstep(.28, .10, abs(length(float2(ax - 15, L.z - 90)) - 7.8)) : smoothstep(.28, .10, abs(max(q.x, q.y))));
        col = lerp(col, jeans ? col * 1.6 + float3(.10, .045, .01) : col * .6, .55 * sewn);
    }
    else if (L.z > 96)
    {
        col *= 1 - .4 * smoothstep(.40, .12, abs(ax - max(0, L.z - 138) * .3 - 18.2)) * step(116, L.z);   // where the sleeve begins
        if (arm < .5) col *= 1 - .25 * smoothstep(.35, .10, abs(L.y)) * step(13, ax);
    }
}
if (Space_ > .5)   // a space suit: joints of grey bellows, rings of steel, stripes in the own colour
{
    bool limb = arm > .5; float t = limb ? along : L.z; float bell = limb ? smoothstep(5.8, 5.2, abs(along - 24)) : L.z < 90 ? smoothstep(8.2, 7.6, abs(L.z - 49)) : 0;
    col = (limb || L.z > 90 ? float3(.60, .60, .625) : float3(.52, .52, .55)) * (.84 + .32 * H) * (1 + weave * .10); r = .8;
    col = lerp(col, float3(.20, .205, .22) * (.65 + .5 * (.5 + .5 * sin(t * 3.3))), bell);
    float mark = limb ? step(abs(along - 11), 1.7) + step(abs(along - 14.6), .4) : L.z < 90 ? step(abs(L.z - 74), 1.7) + step(abs(L.z - 70.5), .4) : 0; col = lerp(col, Stripe, saturate(mark));
    if (limb && along > 47) { col = float3(.17, .175, .19); Soft = .4; }
    if (!limb && L.z < 19.5) col = L.z < 3 ? float3(.05, .05, .05) : float3(.25, .255, .27);
    if (limb ? abs(along - 46) < 1.2 : abs(L.z - 20.6) < 1.3) { col = float3(.45, .46, .49); r = .28; }
    if (!limb && L.z > 93) col *= 1 - .45 * smoothstep(.35, .15, ax) * front - .35 * smoothstep(.32, .15, abs(L.z - 136));
    if (L.z > 148 && !limb) col = .10;
    Glow = 0;
}
Rough = r; return col * lerp(1, M.b, .35);""",
                 {'Space_': b.num('SpaceSuit', 0), 'Stripe': b.vec('Stripe', (.2, .35, .6)), 'L': vi, 'M': mra, 'Shirt': b.vec('Shirt', (.2, .35, .6)), 'Pants': b.vec('Pants', (.1, .1, .14)), 'Skin': b.vec('Skin', (.6, .4, .28)),
                  'Shoes': b.vec('Shoes', (.05, .05, .055)), 'Sleeve': b.num('ShortSleeves', 0), 'Suit': b.num('Suit', 0), 'Tie': b.vec('Tie', (.02, .02, .022)),
                  'Open': b.num('OpenJacket', 0), 'Inner': b.vec('Inner', (.6, .6, .58)),
                  'Gloved': b.num('Gloved', 0), 'Gloves': b.vec('Gloves', (.1, .1, .1)), 'OwnShoes': b.num('OwnShoes', 0), 'Piping': b.num('Piping', 0), 'Trim': b.vec('Trim', (.7, .7, .7)), 'TrimGlow': b.num('TrimGlow', 0)}, [('Rough', 1), ('Soft', 1), ('Glow', 3), ('H', 1)])
    b.out(c, 'EMISSIVE_COLOR', 'Glow')
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(b.num('Specular', .35), 'SPECULAR')
    # The mannequin has muscles. Cloth hides them: below clothes the normal comes from a smooth body (ellipses and
    # cylinders in the reference pose) and is turned into the current pose with the screen derivatives of both positions.
    psn, vn2 = b.node('PreSkinnedNormal'), b.node('VertexInterpolator')
    b.link(psn, vn2, '')
    b.out(b.custom("""
float ax = abs(L.x), sx = L.x < 0 ? -1 : 1; float3 Ng = normalize(Nw);
float arm = smoothstep(15.5, 21, ax - max(0, L.z - 138) * .3) * step(max(70, 110 - (ax - 17.5) * 1.3), L.z);
float3 I, Ia; float k, ka;
{ float3 a = float3(18.5 * sx, -1.5, 141), d = normalize(float3(50 * sx, 1.5, 106) - a); float3 q = L - a; Ia = q - d * dot(q, d); ka = .8 * step(ax, lerp(48.5, 31, Sleeve)); }
if (L.z > 84) { float w = lerp(17, 14.5, saturate(abs(L.z - 112) / 30)); I = float3(L.x / (w * w), (L.y - .2) / 110., L.z > 138 ? .05 : 0); k = .85 * step(L.z, 144); }
else { float3 q = float3(L.x - sx * lerp(13.5, 9.5, saturate(L.z / 90)), L.y - lerp(-3.5, 0, saturate(L.z / 90)), 0); I = q; k = .8 * step(12, L.z) * smoothstep(84, 78, L.z); }
I = lerp(normalize(I + 1e-4), normalize(Ia + 1e-4), arm); k = lerp(k, ka, arm);
float3 n = normalize(lerp(normalize(Nl), normalize(I + 1e-4), k));
float3 lx = ddx(L), ly = ddy(L), wx = ddx(P), wy = ddy(P);
float3 tl = normalize(lx + 1e-7), nl = normalize(cross(lx, ly) + 1e-9), tw = normalize(wx + 1e-7), nw = normalize(cross(wx, wy) + 1e-9);
float3 bl = cross(nl, tl), bw = cross(nw, tw);
float3 W = tw * dot(n, tl) + bw * dot(n, bl) + nw * dot(n, nl);
bool ok = k > .01 && dot(wx, wx) > 1e-8 && dot(wy, wy) > 1e-8 && dot(W, Ng) > .35;   // never against the real surface
float3 N = ok ? normalize(W) : Ng;
// The folds: turned as if the surface had this height, whatever pose the body is in.
float3 u = cross(wy, N), v = cross(N, wx); float d = dot(wx, u);
float3 F = abs(d) * N - sign(d) * (clamp(ddx(H), -.6, .6) * u + clamp(ddy(H), -.6, .6) * v) * step(.01, k);
return dot(F, F) > 1e-12 ? normalize(F) : N;""",
                   {'H': (c, 'H'), 'L': vi, 'P': b.position(), 'Nw': b.node('VertexNormalWS'), 'Nl': vn2, 'Sleeve': b.num('ShortSleeves', 0)}), 'NORMAL')
    # Cloth has volume: sleeves, trousers and the jacket stand off the body.
    w = b.custom("""
float ax = abs(L.x); float arm = smoothstep(17.5, 21, ax - max(0, L.z - 138) * .3) * step(max(70, 110 - (ax - 17.5) * 1.3), L.z); float cuff = lerp(46.5, 29.5, Sleeve);
float legs = smoothstep(10.5, 15, L.z) * smoothstep(92, 82, L.z) * (1 - arm) * (1.0 + .9 * smoothstep(60, 20, L.z));
float body = smoothstep(86, 92, L.z) * smoothstep(147, 138, L.z) * (1 - arm) * (1.1 + Suit * 1.0);
float sleeve = arm * smoothstep(cuff + 1, cuff - 1.5, ax) * 1.0;
float hem = Suit * (1 - arm) * smoothstep(83, 88, L.z) * smoothstep(104, 90, L.z) * 1.2;
float tuck = smoothstep(148.5, 152.5, L.z) * smoothstep(24, 14, ax) * -1.0;
float seam = smoothstep(6, 12, ax) * smoothstep(36, 28, ax) * smoothstep(108, 122, L.z);   // the shoulder joint is split
// A space suit is thicker than the clothes below it, but the hands stay as they are.
float thick = Space_ * lerp(smoothstep(149, 141, L.z) * lerp(1.1, 2.4, smoothstep(4, 14, L.z)), smoothstep(52, 47, (ax - 18.5) * .643 - (L.z - 141) * .766) * 2.2, arm);
return Nv * ((legs + body + sleeve + hem + thick) * (1 - seam) + tuck * (1 - Space_));""", {'Space_': b.num('SpaceSuit', 0), 'L': pre, 'Nv': b.node('VertexNormalWS'), 'Sleeve': b.num('ShortSleeves', 0), 'Suit': b.num('Suit', 0)})
    b.out(w, 'WORLD_POSITION_OFFSET')
    # The blank head of the mannequin is cut off; heads.py provides a new one that covers the edge.
    b.out(b.custom('return L.z < 153 ? 1 : lerp(1, 0, Cut);', {'L': vi, 'Cut': b.num('CutHead', 1)}, result=1), 'OPACITY_MASK')
    return b.done()


FACE_SHAPE = """
#define SQ(v) ((v) * (v))
L.z += 165; float ax = abs(L.x), s = L.x < 0 ? -1 : 1, z = L.z, front = smoothstep(0, 5, L.y); float3 q = L;
K2.y = max(K2.y, Talk * max(0, .10 + .42 * sin(T * 13 + Phase * 40) * sin(T * 5.3 + Phase * 80)));
q.x *= 1 + C.x * .13 * smoothstep(163.2, 158, z) * smoothstep(148.8, 152.5, z);                                             // the jaw
q.y += C.y * .85 * exp(-SQ(z - 155.4) / 5.5 - ax * ax / 14) * front;                                                        // the chin
float2 k = float2(ax - 5.0, z - 162.4); float cheek = exp(-dot(k, k) / 7) * front; q.x += s * C.z * .46 * cheek; q.y += C.z * .33 * cheek;
k = float2(ax - 5.2, z - 158.8); q.x -= s * Z.x * .95 * exp(-dot(k, k) / 5.5) * front;                                      // hollow cheeks
float nose = exp(-ax * ax / 2.9) * smoothstep(168.2, 166.2, z) * smoothstep(160.2, 161.0, z) * smoothstep(7, 8.6, L.y), tip = smoothstep(167.4, 162.2, z);
q.y += B.x * 1.05 * nose * tip; q.z -= B.x * .34 * nose * tip;
q.x *= 1 + B.y * .42 * exp(-SQ(z - 161.4) / 2.6) * smoothstep(2.9, 1.4, ax) * smoothstep(7.2, 8.4, L.y);
q.x += s * A.y * .32 * exp(-SQ(z - 165.6) / 6) * smoothstep(.6, 2.2, ax) * smoothstep(6.6, 4.8, ax) * front;                // eyes further apart
q.y += (A.w * .32 - .05) * exp(-SQ(z - 167.8) / 1.2) * smoothstep(6.4, 4.4, ax) * front;                                    // the brow
q.y += B.w * .34 * exp(-SQ(z - 158.4) / 1.5 - ax * ax / 6) * front;                                                         // the lips
float m = ax / (2.55 * (1 + .15 * B.z)), lips = exp(-SQ(z - 158.4) / 2.2) * front;
q.x *= 1 + (.15 * B.z + K2.z - 1) * lips * smoothstep(5, 2.4, ax);
q.z += K2.x * .55 * (m * m - .38) * lips * smoothstep(1.7, 1.0, m);                                                         // the corners of the mouth
float falls = smoothstep(158.75, 157.6, z) * smoothstep(149.2, 152.6, z) * smoothstep(-2, 5, L.y); q.z -= K2.y * 1.7 * falls; q.y -= K2.y * .45 * falls;
k = float2(ax - 4.1, z - 161.2); float lift = max(0, K2.x) * exp(-dot(k, k) / 5) * front; q.z += lift * .32; q.y += lift * .26;
q.z -= C.w * .075 * clamp(165.9 - z, 0, 12.5) * smoothstep(149.2, 152.2, z) * smoothstep(-6, 0, L.y);                       // how long the face is
return q - L;"""

FACE_PAINT = """
#define SQ(v) ((v) * (v))
L.z += 165; float ax = abs(L.x), side = L.x < 0 ? -1 : 1, ahead = smoothstep(3.2, 6, L.y), r = .46, f = D * .001, px = 1 - smoothstep(.15, .5, f); bool front = L.y > 5; float3 col = Skin; Light = 0;
bool sleeps = dot(Glow, 1) > .001; float age = X.x, kind = X.y, mark = X.z, lady = X.w, own = Phase;
K2.y = max(K2.y, Talk * max(0, .10 + .42 * sin(T * 13 + Phase * 40) * sin(T * 5.3 + Phase * 80))); K2.w = max(K2.w, Talk * .5);
float tone = N_.fbm(float2(L.x + L.y * .6, L.z) * .9), pore = N_.vn(float2(L.x + L.y * .5, L.z) * 9);
col *= .93 + .14 * tone; col *= .97 + .06 * pore;
float blush = exp(-(SQ(ax - 4) + SQ(L.z - 161.6)) / 5) * front * (mark > 3.5 ? 1.8 : 1) + exp(-(ax * ax + SQ(L.z - 161.4)) / 1.5) * front * .7 + smoothstep(6.8, 7.6, ax) * smoothstep(160, 162, L.z) * .5;
if (sleeps) col *= 1 - .55 * exp(-(SQ(ax - 3.15) + SQ(L.z - 165.4)) / 3.2) * ahead; else col *= 1 - min(blush, 1.6) * float3(.01, .10, .11);
float3 bare = col; float3 E = float3(ax, L.yz) - float3(3.15, 6.95, 165.4);
// ---- marks ----
if (mark > .5 && mark < 1.5)
{
    float2 g = L.xz * 3.2, i = floor(g), h = frac(sin(float2(dot(i, float2(127.1, 311.7)), dot(i, float2(269.5, 183.3))) + own * 40) * 43758.5453), at = frac(g) - .3 - .4 * h;
    col *= 1 - .34 * smoothstep(.32, .12, length(at)) * step(.35, frac(h.x * 7 + h.y * 3)) * exp(-(SQ(ax - 2.8) + SQ(L.z - 162.4)) / 7.5) * px * ahead;
}
else if (mark > 1.5 && mark < 2.5) col *= 1 - .75 * smoothstep(.20 + f, .12, length(float2(L.x - (own > .5 ? 2.9 : -3.3), L.z - 160.6 + own * 1.3))) * ahead;
else if (mark > 2.5 && mark < 3.5) { float at = L.x * (own > .5 ? 1 : -1) - 4.2 + (L.z - 162.8) * .45; col = lerp(col, bare * float3(1.22, .94, .90), smoothstep(.22 + f, .06, abs(at)) * smoothstep(2.7, 1.7, abs(L.z - 162.8)) * .8 * ahead); }
// ---- lines of the years, and those that a face makes ----
float lines = 0;
for (int n = 0; n < 3; ++n) lines += smoothstep(.16 + f, .03, abs(L.z - 169.4 - n * .95 - ax * ax * .02 + .12 * sin(L.x * 1.5 + n * 2))) * smoothstep(4.8, 2.8, ax);
lines *= max(age * .75, max(0, K1.x) * .9);
lines += smoothstep(.15 + f, .03, abs(ax - .75)) * smoothstep(166.9, 167.5, L.z) * smoothstep(169.6, 168.7, L.z) * max(max(0, K1.y), age * .4);
float2 fold = float2(ax - 2.15 - (161.3 - L.z) * .40 - max(0, K2.x) * .3, L.z - 159.9);
lines += smoothstep(.22 + f, .03, abs(fold.x)) * smoothstep(2.1, 1.0, abs(fold.y)) * max(max(age * .9, max(0, K2.x) * .55), K1.w * .5);
lines += smoothstep(.12 + f, .02, abs(frac((L.z - 165.2 + (ax - 5.3) * .5) * 1.25) - .5) / 1.25) * smoothstep(5.0, 5.5, ax) * smoothstep(7.0, 6.2, ax) * smoothstep(1.9, .7, abs(L.z - 165.4)) * max(age, K1.w) * .8;
col *= 1 - .34 * min(lines, 1) * lerp(.45, 1, px) * ahead;
float bag = smoothstep(.6, .12, abs(length(E.xz * float2(1, 1.15)) - 1.95)) * step(E.z, -.5) * smoothstep(1.9, 1.1, abs(E.x)); col = lerp(col, col * float3(.72, .62, .66), bag * saturate(max(age - .25, .75 - K1.z)) * .8 * ahead);
// ---- beard: 1 a few days, 2 moustache, 3 around the mouth, 4 full ----
float lip = smoothstep(.46, .58, F.g) * front, str2 = N_.vn(float2(L.x * 5 + L.y * 3, L.z * 3));
if (kind > .5 && L.y > -2)
{
    float rag = tone - .5, edge = max(0, ax - 4.0), low = smoothstep(161.0, 158.6, L.z - edge * (.35 + edge * .22) + rag * 1.6) * smoothstep(152.6 + 5 * smoothstep(7.5, 3, L.y), 154.6 + 5 * smoothstep(7.5, 3, L.y), L.z + rag * 1.2);
    float over = smoothstep(.75, .45, abs(L.z - 159.8 + ax * .12)) * smoothstep(3.3, 2.5, ax) * step(6, L.y), ring = smoothstep(2.6, 1.8, ax) * smoothstep(157.5, 156.9, L.z) * smoothstep(153, 154.4, L.z) * step(3, L.y) + smoothstep(.6, .35, abs(ax - 3.05)) * smoothstep(160, 159.4, L.z) * smoothstep(154.6, 156, L.z) * step(4, L.y);
    float w = kind < 1.5 ? low : kind < 2.5 ? over : kind < 3.5 ? max(over, min(ring, 1)) : max(low, over); w *= 1 - lip;
    col = lerp(col, Hair * (.5 + .7 * str2) + Skin * .04, w * (kind < 1.5 ? .22 + .28 * pore : .9)); r = lerp(r, .7, w);
}
col = lerp(col, bare * lerp(float3(.80, .60, .57), float3(.86, .34, .38), lady * (mark > 3.5 || own > .6 ? .75 : .2)), lip * (sleeps ? .35 : .85)); r = lerp(r, .34, lip);
// ---- brows ----
float bz = 168.0 + .05 * min(ax - 1.2, 2.6) - .25 * pow(max(ax - 3.6, 0), 1.3) + K1.x * .70 + K1.y * .27 * (ax - 3.15) - .16 * max(0, K1.y);
float hairs = N_.vn(float2((ax * .8 - L.z) * 7, (ax + L.z * .3) * 2)), brow = smoothstep(.5 * (1 + .42 * A.w), .1, abs(L.z - bz) + (hairs - .5) * .22) * smoothstep(1.0, 1.7, ax) * smoothstep(5.5, 4.6, ax) * front; col = lerp(col, Hair * .75, brow * .9); r = lerp(r, .7, brow);
// ---- eyes ----
float size = 1 + .17 * A.x, every = 2.6 + 2.2 * Phase, since = frac(T / every + Phase * 7.3) * every, shut = saturate(1 - abs(since - .10) / .09);   // a blink takes a fifth of a second
bool gone = sleeps && Z.z * side > .5; float wide = gone ? .35 : K1.z * (1 - shut);
E.z -= E.x * A.z * .17; float sx = E.x / (1.62 * size), arch = max(0, 1 - sx * sx), e = length(E);
float up = .60 * size * arch * min(wide, 1.5) * (1 - .42 * max(0, K1.y) * smoothstep(1.2, -1.2, E.x) - .35 * max(0, -K1.y) * smoothstep(-.8, 1.4, E.x)) + .05 * E.x, lo = .42 * size * arch * min(wide * 1.4, 1.1) * (1 - .7 * K1.w) - .05 * E.x;
if (front && e < 2.1 && abs(sx) < 1.04)
{
    if (E.z < up && E.z > -lo && wide > .02)
    {
        float i = length(float2(E.x + .05, E.z - .03)), a = atan2(E.z, E.x), fib = N_.vn(float2(a * 9, i * 5)); float3 iris = Iris * (.55 + .9 * fib) * (1 - .6 * smoothstep(.44, .58, i));
        col = i < (wide > 1.2 ? .18 : .24) ? .004 : lerp(iris, float3(.66, .63, .60) * (1 - .25 * smoothstep(.9, 1.2, length(E.xz))), smoothstep(.55, .62, i)); if (gone) col = .045;
        col *= .55 + .45 * smoothstep(up + .06, up - .35, E.z); r = .07; if (sleeps && !gone) Light = Glow * (.25 + .75 * smoothstep(1.0, .4, i));
    }
    else if (e < 1.55 || (E.z < max(up, .62) + .1 && E.z > -.5)) { col = bare * (.80 + .1 * tone); r = .46; }
    col = lerp(col, .012, smoothstep(.11 + .07 * lady + f * .5, .04, abs(E.z - up)) * (.85 + .1 * lady)); col = lerp(col, bare * .35, smoothstep(.09, .03, abs(E.z + lo)) * .6);
}
// ---- mouth ----
float mx = L.x / (2.55 * (1 + .15 * B.z)), bow = max(0, 1 - mx * mx), gap = K2.y * .70 * pow(bow, .55), away = L.z - 158.44; if (K2.w > .05 && K2.y < .12) gap = max(gap, .22 * K2.w * pow(bow, .8));
if (front && L.y > 6 && gap > .02)
{
    float in_ = smoothstep(gap + .05, gap - .05, abs(away)); float3 mouth = float3(.045, .010, .010); if (away < -gap * .25 && K2.y > .25) mouth = lerp(mouth, float3(.24, .055, .055), smoothstep(.75, .35, abs(mx)));
    float teeth = (K2.y > .12 ? smoothstep(gap * .30 - .04, gap * .30 + .04, away) : 1) * K2.w * smoothstep(.98, .80, abs(mx)); teeth *= 1 - .28 * smoothstep(.05 + f, .01, abs(frac(L.x * 1.28) - .5) / 1.28) * px;
    col = lerp(col, lerp(mouth, sleeps ? float3(.34, .31, .20) : float3(.60, .57, .51), teeth), in_); r = lerp(r, .25, in_);
}
// ---- those who sleep: cracks, veins, a seam ----
if (sleeps)
{
    float crack = abs(N_.fbm(float2(L.x * .5 + own * 9, L.z * .5 + L.y * .3)) - .5), vein = abs(N_.fbm(float2(L.x * .85 - L.y * .4, L.z * .7) + own * 20) - .5);
    col = lerp(col, col * float3(.24, .22, .24), smoothstep(.022, .004, crack) * Z.y * .9); col = lerp(col, col * float3(.45, .62, .62), smoothstep(.030, .006, vein) * Veins * .8);
    if (Z.w > .05 && L.y > 0) { float at = L.x * (own > .5 ? 1 : -1) - 3.1 + .25 * (L.z - 165); col = lerp(col, col * .35, smoothstep(.20 + f, .06, abs(at)) * Z.w); col = lerp(col, .02, step(abs(frac(L.z * .9) - .5), .13) * step(abs(at), .7) * Z.w * px); }
}
// ---- hair, and the cloth of a mask ----
float str = N_.fbm(float2(atan2(L.x, -L.y - 1) * 26, L.z * .35 + L.y * .2)); float edge2 = F.r + (str - .5) * .16;
float h = smoothstep(.49, .58, edge2); col = lerp(col, Hair * (.55 + .95 * str), h); r = lerp(r, .52, h); Light *= 1 - h; col = lerp(col, Hair * .5 + Skin * .4, smoothstep(.40, .5, edge2) * (1 - h) * .6);
float m = smoothstep(.48, .52, F.b); float wv = N_.vn(float2(L.x * 12, L.z * 12)); col = lerp(col, Mask * (.85 + .3 * wv), m); r = lerp(r, .9, m);
Rough = r; return col * F.a;"""


def four(b, name, value=(0, 0, 0, 0)):
    """A parameter of four numbers."""
    return v_rgba(b, b.node('VectorParameter', parameter_name=name, default_value=unreal.LinearColor(*value)))


def face():
    """Heads from heads.py. Vertex colour: hair, lips, mask, shade; eyes, brows, mouth, beard and lines are drawn from the position.
    A face is 12 numbers of its shape, 8 of what it shows (TTFaceLogic.h): the head is pulled into shape by them, and the paint follows. As in site/play/shaders.mjs."""
    b = Builder('M_Face')
    MEL.set_material_usage(b.m, unreal.MaterialUsage.MATUSAGE_NANITE)
    b.m.set_editor_property('max_world_position_offset_displacement', 4.0)
    v = b.node('VertexColor')
    at = lambda: b.node('LocalPosition', included_offsets=unreal.PositionIncludedOffsets.EXCLUDE_OFFSETS)
    both = {'A': four(b, 'ShapeA'), 'B': four(b, 'ShapeB'), 'C': four(b, 'ShapeC'), 'K1': four(b, 'LookA', (0, 0, 1, 0)), 'K2': four(b, 'LookB', (0, 0, 1, 0)), 'Z': four(b, 'Sleeper'),
            'T': b.node('Time', ignore_pause=True), 'Phase': b.num('Phase', .3), 'Talk': b.num('Talk', 0)}
    c = b.custom(FACE_PAINT, {'L': at(), 'F': v_rgba(b, v), 'Skin': b.vec('Skin', (.6, .4, .28)), 'Hair': b.vec('Hair', (.03, .02, .015)), 'Iris': b.vec('Iris', (.13, .07, .035)), 'Mask': b.vec('Mask', (.015, .015, .017)),
                              'X': four(b, 'Traits'), 'Glow': b.vec('Glow', (0, 0, 0)), 'Veins': b.num('Veins', 0), 'D': b.node('PixelDepth'), **both}, [('Rough', 1), ('Light', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'EMISSIVE_COLOR', 'Light'); b.out(b.num('Specular', .42), 'SPECULAR')
    w = b.custom(FACE_SHAPE, {'L': at(), **both})
    turn = b.node('Transform', transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL, transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    b.link(w, turn, '')
    b.out(turn, 'WORLD_POSITION_OFFSET')
    return b.done()


def screen():
    """What a guard machine has in front (TTFace::Screen): it shows the same moods as a face, with lights. The other lights of the head just shine. As in site/play/shaders.mjs."""
    b = Builder('M_Screen')
    c = b.custom("""
float every = 2.6 + 2.2 * Phase, since = frac(T / every + Phase * 7.3) * every;                          // it blinks like we do
float2 w = L.xz * .01; float ay = abs(w.x), tilt = K1.y * .34, wide = K1.z * (1 - saturate(1 - abs(since - .10) / .09)), f = min(D * .00001, .004), lit = 0, own = Phase; int front = int(Front + .5); Rough = .3;
if (L.y < 3.5 || (ay > .0775 && front != 0) || (front == 0 && ay > .079)) { Light = C * E; return C * .5; }
float flick = K1.w > .6 ? step(.45, frac(T * 11 + own)) * .7 + .3 : 1;                                   // a hit makes the lights flutter
Rough = .1; float3 col = .01;
if (front == 0)                                                                                          // a slot: two bars, and a glimmer that goes from side to side while it looks around
{
    float h = .0125 * min(wide, 1.35), z = w.y - .010 - tilt * (ay - .038) * .9 - K1.x * .002;
    lit = smoothstep(.024 + f, .022, abs(ay - .040)) * smoothstep(h + f, h - f, abs(z - max(0, K2.x) * (.004 - (ay - .040) * (ay - .040) * 14)));
    lit += .22 * smoothstep(.004, .001, abs(w.y - .010)) + .5 * step(abs(K1.y), .2) * smoothstep(.012, .004, abs(w.x - .07 * sin(T * 1.7 + own * 9))) * smoothstep(.012, .008, abs(w.y - .010));
}
else if (front == 1)                                                                                     // two lamps with lids, and a grille that speaks
{
    float2 l = float2(ay - .037, w.y - .012); float q = length(l), upper = .024 * (min(wide, 1.3) * 1.7 - .8) + tilt * l.x * 2.2;
    if (w.y > -.020) lit = smoothstep(.0235 + f, .0225 - f, q) * smoothstep(upper + f, upper - f, l.y) * (.35 + .65 * smoothstep(.020, .006, q)) * step(-.018 + max(K1.w, max(0, K2.x) * .9) * .016 * (1 - l.x * l.x * 1500), l.y);
    else { float bar = floor((w.x + .040) / .0135), h = .004 + .016 * max(K2.y, .10 + .10 * sin(T * 3 + bar + own * 6)) * (.55 + .45 * sin(T * 17 + bar * 2.3)); lit = .55 * step(abs(frac((w.x + .040) / .0135) - .5), .30) * smoothstep(h + f, h, abs(w.y + .059)); }
}
else if (front == 2)                                                                                     // one big lens: the ring gets wide when it is startled
{
    float2 l = float2(w.x, w.y - .010); float q = length(l), ring = .011 + .013 * clamp(wide, 0, 1.35), upper = .040 * (min(wide, 1.2) * 1.8 - .9) + tilt * abs(l.x) * 1.4, blades = .5 + .5 * cos(atan2(l.y, l.x) * 7 + T * (abs(K1.y) > .5 ? 2 : .4)); Rough = .06;
    lit = (smoothstep(.0034 + f, .0016, abs(q - ring)) + smoothstep(.0062 + f, .0048, q) * 1.3 + .14 * smoothstep(ring, 0, q) + .18 * blades * smoothstep(.004, .001, abs(q - .036))) * smoothstep(upper + .004, upper - .002, l.y) * smoothstep(-.040 + max(0, K2.x) * .030, -.034 + max(0, K2.x) * .030, l.y);
}
else if (front == 3)                                                                                     // a bent slot: always a little cross
{
    float z = w.y - ay * .40 + .004 - tilt * .5 * (ay - .040), h = .0040 + .0090 * min(wide, 1.3) * smoothstep(.078, .030, ay);
    lit = smoothstep(h + f, h - f, abs(z)) * smoothstep(.006, .012, ay) * (.6 + .4 * smoothstep(.05, .02, abs(ay - .036))) + .6 * smoothstep(.0022 + f, .0010, abs(ay - .004)) * step(K2.y, .2);
}
else                                                                                                     // a screen of small dots with a whole face on it
{
    float2 d = (floor(w / .0032) + .5) * .0032; float dots = smoothstep(.75, .45, length(frac(w / .0032) - .5) * 1.35); dots = lerp(dots, .62, smoothstep(.0012, .0035, f));
    float dy = abs(d.x), eh = .0150 * min(wide, 1.35) * (1 - .3 * K1.w), top = d.y - .016 - tilt * (dy - .030), eye = step(abs(dy - .030), .0135) * step(abs(top), max(eh, .0022));
    if (K2.x > .6) eye = step(abs(dy - .030), .0160) * step(abs(d.y - .012 - .012 * (1 - (dy - .030) * (dy - .030) / .000256)), .0042);                            // glad: two arches
    else if (K1.w > .6) eye = step(abs(dy - .030), .0130) * step(abs(abs(dy - .030) - abs(d.y - .016)), .0040) * step(abs(d.y - .016), .0130);                    // hurt: two crosses
    float mw = .026 * K2.z, my = d.y + .044 - K2.x * .010 * (d.x * d.x / (mw * mw) - .4), round_ = sqrt(max(0, 1 - d.x * d.x / (mw * mw))), mouth = step(dy, mw) * (K2.y > .2 ? step(abs(my), .0040 + .0130 * K2.y * round_) * (1 - .75 * step(abs(my), .0095 * K2.y * round_)) : step(abs(my), .0036));
    lit = max(eye, mouth * .9) * dots + .02;
}
Light = C * E * lit * flick; return col;""", {'L': b.node('LocalPosition'), 'C': b.vec('Color', (.1, .7, 1)), 'E': b.num('Emissive', 7), 'Front': b.num('Front', 0), 'K1': four(b, 'LookA', (0, 0, 1, 0)), 'K2': four(b, 'LookB', (0, 0, 1, 0)),
                                            'T': b.node('Time', ignore_pause=True), 'Phase': b.num('Phase', .3), 'D': b.node('PixelDepth')}, [('Rough', 1), ('Light', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'EMISSIVE_COLOR', 'Light')
    return b.done()


def android(folder):
    """The machines that guard the vaults: ceramic plates over dark metal joints, with lines of light that pulse through the body."""
    b = Builder('M_Android', skeletal=True, blend='BLEND_MASKED')
    pre, vi = b.node('PreSkinnedPosition'), b.node('VertexInterpolator')
    b.link(pre, vi, '')
    tex = lambda n, st: b.node('TextureSampleParameter2D', parameter_name=n, sampler_type=getattr(unreal.MaterialSamplerType, st))
    nrm, mra = tex('Normal', 'SAMPLERTYPE_NORMAL'), tex('MRA', 'SAMPLERTYPE_MASKS')
    for node, path in ((nrm, f'{folder}/Manny/T_Manny_01_BN'), (mra, f'{folder}/Manny/T_Manny_01_MRA')):
        node.set_editor_property('texture', unreal.load_asset(path))
    c = b.custom("""
float ax = abs(L.x); bool front = L.y > 0; float plate = 0, line_ = 0, rib = 0, s = 1e3, flow = 0;   // s = distance to the edge of a plate
float arm = smoothstep(17.5, 19, ax - max(0, L.z - 138) * .3) * step(max(70, 110 - (ax - 17.5) * 1.3), L.z);
#define SEG(v, a, b) if (v > a && v < b) { plate = 1; s = min(s, min(v - a, b - v)); }
if (arm > .5)
{
    SEG(ax, 20.5, 30) SEG(ax, 35.5, 46.5) SEG(ax, 49.5, 54) rib = ax; flow = ax;
    line_ = step(abs(L.y - 1), .32) * step(21.5, ax) * step(ax, 45.5);
}
else if (L.z > 118)
{
    SEG(L.z, 119, 144.5) s = min(s, abs(ax - 1.1)); s = min(s, abs(L.z - 127 - (ax - 1) * .35)); rib = L.z; flow = -L.z;
    float core = length(float2(L.x, L.z - 133.5)); if (front && core < 4.6) { plate = 0; rib = 0; line_ = core < 3.0 ? 1 : 0; if (core > 3.0) { s = 9; } }
    if (front) line_ = max(line_, step(abs(ax - 8.5 - (L.z - 130) * .12), .28) * step(121, L.z) * step(L.z, 141));
    if (!front) line_ = max(line_, step(ax, .4) * step(121, L.z) * step(L.z, 142));
}
else if (L.z > 98) { rib = L.z; if (ax > 10.5) { SEG(L.z, 100, 117) } flow = -L.z; }
else if (L.z > 83) { SEG(L.z, 84.5, 97) s = min(s, abs(ax - 3.5 - (97 - L.z) * .2)); flow = -L.z; }
else { SEG(L.z, 54, 81) SEG(L.z, 14, 44) SEG(L.z, 0, 8) SEG(L.z, 46, 52.5) rib = L.z; flow = -L.z; line_ = step(abs(L.y - 0), .34) * step(10, ax) * (step(17, L.z) * step(L.z, 42) + step(57, L.z) * step(L.z, 78)); }
float gap = smoothstep(.28, .55, s);                                                              // dark joint around every plate
float wear = N_.fbm(float2(L.x + L.y, L.z) * .35), dirt = N_.fbm(float2(L.x - L.y, L.z) * .9);
float3 joint = float3(.035, .038, .045) * (.8 + .5 * dirt); float ribs = .55 + .45 * smoothstep(.1, .35, abs(frac(rib * .42) - .5)); joint *= lerp(1, ribs, step(.01, abs(rib)));
float3 shell = Plate * (.9 + .16 * wear); shell = lerp(shell, joint * 2.5, smoothstep(.70, .78, wear) * .5);   // scuffed paint
float p = plate * gap; float3 col = lerp(joint, shell, p) * lerp(1, M.b, .7);
float pulse = .45 + .55 * pow(saturate(sin(flow * .16 - T * 4.2) * .5 + .5), 4); float g = line_;
Rough = lerp(.34, .42 + .2 * dirt, p); Metal = lerp(.85, .05, p); Light = Glow * g * pulse * E;
return col * (1 - g);""",
                 {'L': vi, 'M': mra, 'Plate': b.vec('Plate', (.5, .52, .55)), 'Glow': b.vec('Glow', (.1, .7, 1)), 'E': b.num('Emissive', 9), 'T': b.node('Time')},
                 [('Rough', 1), ('Metal', 1), ('Light', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'METALLIC', 'Metal'); b.out(c, 'EMISSIVE_COLOR', 'Light')
    b.out(b.custom('return normalize(float3(N.xy * .8, N.z));', {'N': nrm}), 'NORMAL')
    b.out(b.custom('return Nv * smoothstep(148.5, 152.5, L.z) * smoothstep(24, 14, abs(L.x)) * -1.0;', {'L': pre, 'Nv': b.node('VertexNormalWS')}), 'WORLD_POSITION_OFFSET')
    b.out(b.custom('return L.z < 153 ? 1 : 0;', {'L': vi}, result=1), 'OPACITY_MASK')
    return b.done()


def signal():
    """Traffic light. The lamps follow TTLogic::SignalFor: instance data 0 = offset in seconds, 1 = axis (0 or 1)."""
    b = Builder('M_Signal')
    v = b.node('VertexColor')
    c = b.custom("""
float lamp = step(A, .25), metal = step(A, .75) * (1 - lamp); Rough = lerp(.5, .3, metal); Metal = metal * .8;
float t = frac((T + Off + Axis * 10) / 20) * 20; int on = t < 7.5 ? 2 : t < 9.5 ? 1 : 0;
int me = C.g > C.r ? 2 : C.g > C.r * .4 ? 1 : 0; Light = C * lamp * (me == on ? 14 : .02);
return lerp(C, C * .06, lamp);""", {'C': v, 'A': (v, 'A'), 'T': b.node('Time'), 'Off': b.node('PerInstanceCustomData', data_index=0, const_default_value=0.0),
                                  'Axis': b.node('PerInstanceCustomData', data_index=1, const_default_value=0.0)}, [('Rough', 1), ('Metal', 1), ('Light', 3)])
    b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'METALLIC', 'Metal'); b.out(c, 'EMISSIVE_COLOR', 'Light')
    return b.done()


def v_rgba(b, v):
    a = b.node('AppendVector')
    b.link(v, a, 'A')
    b.link(v, a, 'B', 'A')
    return a


def particles():
    """Sparks (additive) and smoke (soft balls); the opacity comes from per-instance data."""
    b = Builder('M_Spark', blend='BLEND_ADDITIVE', shading='MSM_UNLIT')
    a = b.node('PerInstanceCustomData', data_index=0, const_default_value=1.0)
    # Hot in the middle, thin at the edge and at both ends; close to the eye it fades instead of becoming a ball.
    b.out(b.custom("""float f = saturate(dot(normalize(Nv), normalize(V))); float core = pow(f, 7);
return (C * f * f * f + float3(1, .82, .5) * core * 1.6) * A * E * saturate((D - 60) / 160);""",
                   {'C': b.vec('Color', (1, .36, .07)), 'A': a, 'E': b.num('Emissive', 6), 'Nv': b.node('VertexNormalWS'), 'V': b.node('CameraVectorWS'), 'D': b.node('PixelDepth')}), 'EMISSIVE_COLOR')
    b.done()
    b = Builder('M_Smoke', blend='BLEND_TRANSLUCENT', shading='MSM_UNLIT')
    a = b.node('PerInstanceCustomData', data_index=0, const_default_value=1.0)
    tone = b.node('PerInstanceCustomData', data_index=1, const_default_value=0.0)   # 0 grey, 1 black, 2 fire
    b.out(b.custom("""float f = saturate(dot(normalize(Nv), normalize(V))), n = N_.fbm(P.xy * .02 + P.z * .017), fire = saturate(Tone - 1); float3 smoke = lerp(C, float3(.055, .05, .047) * (.6 + 1.1 * n), saturate(Tone));
return lerp(smoke, lerp(float3(.95, .13, .012), float3(4.2, 1.45, .2), saturate(fire * 1.9 - 1.0 + f * n * .8)), smoothstep(.12, .55, fire * (.55 + .9 * n)));""",
                   {'C': b.vec('Color', (.55, .52, .48)), 'Tone': tone, 'Nv': b.node('VertexNormalWS'), 'V': b.node('CameraVectorWS'), 'P': b.position()}), 'EMISSIVE_COLOR')
    b.out(b.custom("""float f = saturate(dot(normalize(Nv), normalize(V))); return f * f * A * (.6 + .4 * N_.fbm(P.xy * .05 + P.z * .04));""",
                   {'Nv': b.node('VertexNormalWS'), 'V': b.node('CameraVectorWS'), 'A': a, 'P': b.position()}, result=1), 'OPACITY')
    b.done()


def gun(weapons):
    """Weapons in a colour of the player's choice. M_Gun: over the picture of the template weapon; M_GunPlain: over vertex colours (the SMG)."""
    for name in ('M_Gun', 'M_GunPlain'):
        b = Builder(name)
        if name == 'M_Gun':
            base = b.node('TextureSampleParameter2D', parameter_name='Base', texture=unreal.load_asset(f'{weapons}/Rifle/Textures/T_Rifle_BC'))
            nrm = b.node('TextureSampleParameter2D', parameter_name='Normal', sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, texture=unreal.load_asset(f'{weapons}/Rifle/Textures/T_Rifle_N'))
            b.out(nrm, 'NORMAL', 'RGB')
            inputs, metal = {'C': (base, 'RGB')}, 'float metal = 1;'
        else:
            v = b.node('VertexColor')
            inputs, metal = {'C': v, 'A': (v, 'A')}, 'float metal = step(A, .75);'
        inputs.update({'L': b.node('LocalPosition'), 'T': b.vec('Tint', (.5, .5, .5)), 'K': b.num('Amount', 0), 'E': b.num('Emissive', 0)})
        c = b.custom(metal + """
float lum = dot(C, float3(.3, .59, .11)); float use = K * metal; float dark = saturate(lum * 2.2 + .32);
float2 q = L.yz * .22 + L.x * .13; float crack = smoothstep(.10, .02, N_.edge(q)) * step(.001, E) * use;
float3 col = lerp(C, E > .001 ? float3(.03, .028, .027) : T * dark, use); float wear = N_.fbm(L.yz * .35);
Rough = lerp(lerp(.6, .34, metal), .30, use) + (wear - .5) * .16; Metal = metal * lerp(.75, .9, use); Glow = T * crack * E;
return col;""", inputs, [('Rough', 1), ('Metal', 1), ('Glow', 3)])
        b.out(c, 'BASE_COLOR', 'return'); b.out(c, 'ROUGHNESS', 'Rough'); b.out(c, 'METALLIC', 'Metal'); b.out(c, 'EMISSIVE_COLOR', 'Glow')
        b.done()


def build_all(textures):
    for f in (look, solid, prop, detail, ruin, paint, glass, road, marking, paving, grass, sand, water, pond, lava, part, far, stone, visor, space_sky, weather, field, concrete, walls, drawn, facade, house_glass, interior, shade, leaf, face, screen, signal):
        f()
        unreal.log(f'TTART material {f.__name__}')
    particles()
    person(textures)
    android(textures)
    gun('/Game/Weapons')
