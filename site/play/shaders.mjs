// Shaders of the browser edition (WebGL 2). All positions are in game axes: x north, y east, z up.

const HEAD = `#version 300 es
precision highp float;
precision highp int;
precision highp sampler2DShadow;
precision highp usampler2D;
`;

const LIGHT = `
uniform vec3 uEye, uSun;
uniform float uNight; // the mode ZOMBIES: the last light after sunset, and mist
uniform vec3 uSunLight, uSkyLight, uBounce, uHorizon, uZenith, uHalo, uClouds; // the light of the map, see lightOf() in render.mjs
uniform vec4 uWeather; // how thick the haze is, snow on the ground, how wet it is, 1 = it is night on this map
uniform float uSpace; // 1 = the Moon, where there is no air at all; 2 = Mars, where there is a little; 0 = every other map
uniform mat4 uShadow, uShadowFar; // near the camera, and the whole district
uniform sampler2DShadow uShadowMap, uShadowFarMap;
uniform highp sampler2D uShadowDeep; // the sharp map again, its depths themselves
uniform float uFine; // 1 = the graphics card has time for soft shadows and reflections
uniform sampler2D uNoise;
uniform usampler2D uMaze;
uniform vec3 uMazeInfo; // cells per side, west edge, 1 = there is a maze
uniform vec4 uLamps[6]; // place and reach
uniform vec3 uLampColors[6];
uniform int uLampCount;
uniform vec4 uRooms[8]; // insides of the houses close by: middle and half size
uniform vec2 uRoomSpans[8]; // from which height to which
uniform vec3 uRoomLights[8];
uniform int uRoomCount;
const float CELL = 4.2;
#define SUN mix(uSunLight, vec3(0.34, 0.27, 0.17), uNight)
#define SKY mix(uSkyLight, vec3(0.115, 0.15, 0.145), uNight)
#define BOUNCE mix(uBounce, vec3(0.075, 0.07, 0.055), uNight)

float mirror = 0.0; // how much of what stands around a point its surface shows, set by lit(); the last pass puts it there

vec3 skyColor(vec3 d) {
  float h = clamp(d.z, 0.0, 1.0);
  float towards = max(dot(d, uSun), 0.0);
  if (uSpace > 0.5 && uSpace < 1.5) return vec3(0.0035, 0.0038, 0.0055) + uHalo * (0.05 * pow(towards, 60.0) + 0.35 * pow(towards, 900.0));
  vec3 c = mix(uHorizon, uZenith * mix(vec3(1.0), uZenith / max(max(uZenith.r, uZenith.g), uZenith.b), 0.85), pow(h, 0.40)) * mix(0.80, 0.70, h);
  c += uHalo * (pow(towards, 6.0) + 0.9 * pow(towards, 48.0));
  return mix(c, mix(vec3(0.150, 0.145, 0.105), vec3(0.020, 0.032, 0.038), pow(h, 0.45)), uNight);
}
uint wallsAt(ivec2 c) {
  int n = int(uMazeInfo.x);
  return c.x >= 0 && c.y >= 0 && c.x < n && c.y < n ? texelFetch(uMaze, ivec2(c.y, c.x), 0).r : 15u;
}
ivec2 cellAt(vec2 p) { return ivec2(floor(p.x / CELL), floor((p.y - uMazeInfo.y) / CELL)); }
bool insideMaze(vec2 p) { ivec2 c = cellAt(p); return uMazeInfo.z > 0.5 && c.x >= 0 && c.y >= 0 && c.x < int(uMazeInfo.x) && c.y < int(uMazeInfo.x); }

float shadeFar(vec3 p, vec3 n) {
  vec4 s = uShadowFar * vec4(p + n * 0.35, 1.0);
  vec3 q = s.xyz * 0.5 + 0.5;
  float edge = max(abs(s.x), abs(s.y)), t = 1.0 / float(textureSize(uShadowFarMap, 0).x), sum = 0.0;
  if (edge > 0.98) return 1.0;
  for (int i = 0; i < 4; ++i) sum += texture(uShadowFarMap, vec3(q.xy + (vec2(i & 1, i >> 1) - 0.5) * t * 1.3, q.z - 0.0004));
  return mix(sum * 0.25, 1.0, smoothstep(0.85, 0.98, edge));
}
float shade(vec3 p, vec3 n) {
  vec4 s = uShadow * vec4(p + n * (0.05 + 0.09 * (1.0 - max(dot(n, uSun), 0.0))), 1.0); // light that only touches a wall needs more room, or the wall shadows itself in stripes
  vec3 q = s.xyz * 0.5 + 0.5;
  float edge = max(abs(s.x), abs(s.y)), t = 1.0 / float(textureSize(uShadowMap, 0).x), sum = 0.0;
  if (edge > 0.98) return shadeFar(p, n);
  if (uFine > 0.5) {
    // The farther away what stands in the light, the softer its shadow: sharp at the feet, wide below a roof.
    ivec2 o = ivec2(gl_FragCoord.xy) & 3;
    float turn = float((o.x * 5 + o.y * 7 + (o.x ^ o.y) * 2) & 15) * 0.055, before = 0.0, found = 0.0;
    for (int k = 0; k < 8; ++k) {
      float a = turn + float(k) * 2.4, deep = texture(uShadowDeep, q.xy + vec2(cos(a), sin(a)) * sqrt((float(k) + 0.5) / 8.0) * t * 9.0).r;
      if (deep < q.z - 0.0006) { before += q.z - deep; found += 1.0; }
    }
    if (found < 0.5) sum = texture(uShadowMap, vec3(q.xy, q.z - 0.00014));
    else {
      float wide = clamp(before / found * 400.0 * 0.55, 1.0, 8.0); // the map is 400 m deep, a dot 3.5 cm wide
      for (int k = 0; k < 20; ++k) {
        float a = turn + float(k) * 2.4;
        sum += texture(uShadowMap, vec3(q.xy + vec2(cos(a), sin(a)) * sqrt((float(k) + 0.5) / 20.0) * t * wide, q.z - 0.00014 - 0.00003 * wide));
      }
      sum /= 20.0;
    }
  } else {
    for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) sum += texture(uShadowMap, vec3(q.xy + vec2(i, j) * t * 1.1, q.z - 0.00014));
    sum /= 9.0;
  }
  return edge > 0.85 ? mix(sum, shadeFar(p, n), smoothstep(0.85, 0.98, edge)) : sum;
}
// How much of the sky a place between the walls sees.
float corner(vec3 p, vec3 n) {
  vec2 q = p.xy + n.xy * 0.3;
  if (!insideMaze(q) || p.z > 4.25) return 1.0;
  ivec2 c = cellAt(q);
  uint open = wallsAt(c);
  vec2 f = vec2(q.x - float(c.x) * CELL, q.y - uMazeInfo.y - float(c.y) * CELL);
  float far[4] = float[4](CELL - f.x, CELL - f.y, f.x, f.y);
  vec2 way[4] = vec2[4](vec2(1, 0), vec2(0, 1), vec2(-1, 0), vec2(0, -1));
  float a = 1.0;
  for (int d = 0; d < 4; ++d)
    if ((open >> uint(d) & 1u) == 0u && dot(n.xy, way[d]) > -0.5) a *= mix(0.62, 1.0, smoothstep(0.1, 1.5, far[d] + p.z * 0.12));
  if (abs(n.z) < 0.5) a *= mix(0.66, 1.0, smoothstep(0.0, 1.1, p.z));
  return a * mix(0.62, 1.0, smoothstep(0.0, 4.2, p.z));
}
// The walls stop lamp light on its way to the next cell.
float reaches(vec3 lamp, vec3 p, vec3 n) {
  vec2 a = lamp.xy, b = p.xy + n.xy * 0.3;
  if (!insideMaze(a) || !insideMaze(b) || max(lamp.z, p.z) > 4.2) return 1.0;
  ivec2 A = cellAt(a), B = cellAt(b), d = B - A;
  if (d == ivec2(0)) return 1.0;
  if (abs(d.x) > 1 || abs(d.y) > 1) return 0.0;
  uint o = wallsAt(A);
  bool x = d.x == 0 || (o >> (d.x > 0 ? 0u : 2u) & 1u) == 1u, y = d.y == 0 || (o >> (d.y > 0 ? 1u : 3u) & 1u) == 1u;
  if (d.x == 0 || d.y == 0) return x && y ? 1.0 : 0.0;
  uint e = wallsAt(B);
  bool back = (x && (e >> (d.y > 0 ? 3u : 1u) & 1u) == 1u) || (y && (e >> (d.x > 0 ? 2u : 0u) & 1u) == 1u);
  return back ? 1.0 : 0.0;
}
// Floors are 3.4 m high, the ground floor lies 15 cm above the street.
float storeyAt(float z) { return max(0.0, floor((z - 0.14) / 3.4)); }
int roomAt(vec3 p) {
  for (int k = 0; k < uRoomCount; ++k) if (p.z > uRoomSpans[k].x && p.z < uRoomSpans[k].y) { vec2 d = abs(p.xy - uRooms[k].xy) - uRooms[k].zw; if (max(d.x, d.y) < 0.03) return k; }
  return -1;
}
// Four lamps below the ceiling, and the light the walls give back.
vec3 roomLight(int k, vec3 p, vec3 n, vec3 v, vec3 albedo, vec3 f0, float rough) {
  vec2 q = p.xy - uRooms[k].xy, wall = uRooms[k].zw - abs(q);
  p.z -= 3.4 * storeyAt(p.z);
  vec3 c = albedo * (0.30 + 0.07 * n.z) * mix(0.72, 1.0, smoothstep(0.0, 0.9, min(wall.x, wall.y) + (abs(n.z) < 0.5 ? 0.9 : 0.0))) * mix(0.75, 1.0, smoothstep(0.1, 1.1, p.z));
  for (int i = 0; i < 4; ++i) {
    vec3 to = vec3((vec2(i & 1, i >> 1) - 0.5) * uRooms[k].zw - q, 3.12 - p.z);
    float l2 = dot(to, to);
    vec3 b = to / sqrt(l2 + 1e-4);
    c += (albedo * max(dot(n, b), 0.0) * 1.7 + f0 * pow(max(dot(n, normalize(v + b)), 0.0), mix(60.0, 12.0, rough)) * 1.4) / (1.4 + l2 * 0.42);
  }
  return c * uRoomLights[k];
}
vec3 lit(vec3 p, vec3 n, vec3 albedo, float rough, float metal, float open) {
  vec3 v = normalize(uEye - p), h = normalize(v + uSun), f0 = mix(vec3(0.04), albedo, metal);
  float nl = max(dot(n, uSun), 0.0), nv = max(dot(n, v), 0.02), nh = max(dot(n, h), 0.0);
  int room = roomAt(p + n * 0.02);
  float s = nl > 0.0 && (room < 0 || p.z < 3.5) ? shade(p, n) * smoothstep(0.0, 0.14, nl) : 0.0, a = rough * rough, a2 = a * a, d = a2 / (3.1416 * pow(nh * nh * (a2 - 1.0) + 1.0, 2.0));
  vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - nv, 5.0) * (1.0 - rough * 0.8);
  vec3 c = SUN * nl * s * (albedo * (1.0 - metal) * 0.318 * 3.1 + f0 * min(d, 12.0) * 0.25);
  vec3 r = reflect(-v, n);
  mirror = fresnel.g * smoothstep(0.55, 0.12, rough);
  if (room >= 0) c += roomLight(room, p, n, v, albedo * (1.0 - metal * 0.6), f0, rough) + fresnel * uRoomLights[room] * mix(0.3, 0.08, rough);
  else {
    vec3 ambient = mix(BOUNCE, SKY, n.z * 0.5 + 0.5) * open;
    c += ambient * albedo * (1.0 - metal);
    c += fresnel * mix(BOUNCE, skyColor(r), smoothstep(-0.25, 0.35, r.z)) * open * mix(1.0, 0.35, rough);
    mirror *= -open;
  }
  float lamps = max(uWeather.w * (1.0 - uNight), uNight * 1.6); // in the mode ZOMBIES it is not as dark around them
  if (lamps > 0.1 && room < 0 && p.z < 7.4 && max(abs(p.x + 263.0), abs(p.y)) < 262.0) {
    // The street lamps at night. They stand at the same places of every block, so nobody has to count them.
    vec2 q = mod(p.xy - vec2(-263.0, 0.0) + 240.0, 60.0) - 30.0, side = vec2(q.x < 0.0 ? -1.0 : 1.0, q.y < 0.0 ? -1.0 : 1.0);
    vec3 at = vec3(q * side, p.z), m = vec3(n.xy * side, n.z);
    vec2 stands[4] = vec2[4](vec2(24.2, 12.88), vec2(12.88, 24.2), vec2(35.8, 12.88), vec2(12.88, 35.8));
    for (int k = 0; k < 4; ++k) {
      vec3 to = vec3(stands[k], 7.6) - at;
      float l2 = dot(to, to), l = sqrt(l2);
      vec3 b = to / l;
      c += lamps * vec3(1.0, 0.70, 0.40) * 30.0 / (2.0 + l2) * pow(max(0.0, 1.0 - l / 27.0), 1.5) * (albedo * (1.0 - metal) * (0.12 + 0.88 * max(dot(m, b), 0.0)) + f0 * pow(max(dot(m, normalize(vec3(v.xy * side, v.z) + b)), 0.0), mix(160.0, 10.0, rough)) * 3.0);
    }
  }
  if (lamps > 0.1 && room < 0 && p.z < 9.0 && max(abs(p.x + 263.0), abs(p.y)) < 262.0) { // the shops light the pavement in front of them
    vec2 q = mod(p.xy - vec2(-263.0, 0.0) + 240.0, 60.0) - 30.0, a = abs(q);
    float out_ = max(a.x, a.y) - 19.0;
    vec3 from = a.x > a.y ? vec3(-sign(q.x), 0.0, 0.0) : vec3(0.0, -sign(q.y), 0.0);
    if (out_ > 0.0) c += lamps * mix(vec3(1.0, 0.68, 0.36), vec3(0.62, 0.74, 1.0), smoothstep(0.35, 0.65, texture(uNoise, floor(p.xy / 7.0) * 0.137).r)) * 0.85 * exp(-out_ * 0.27) * exp(-max(p.z - 2.5, 0.0) * 0.8) * albedo * (0.35 + 0.65 * max(dot(n, normalize(from + vec3(0.0, 0.0, 0.45))), 0.0));
  }
  for (int k = 0; k < uLampCount; ++k) {
    vec3 to = uLamps[k].xyz - p;
    float l = length(to), reach = uLamps[k].w;
    if (l > reach) continue;
    float fade = pow(1.0 - l / reach, 2.0) / (0.4 + l * l * 0.35) * reaches(uLamps[k].xyz, p, n);
    vec3 b = to / l;
    c += uLampColors[k] * fade * (albedo * (0.25 + 0.75 * max(dot(n, b), 0.0)) + f0 * pow(max(dot(n, normalize(v + b)), 0.0), 24.0) * 2.0);
  }
  return c;
}
/** The inside of a wall where it is broken: bricks behind plaster, or concrete. n becomes rough. style as of the front. */
vec3 torn(int style, vec3 p, inout vec3 n) {
  float f = texture(uNoise, (p.xy + p.z * 0.7) * 0.9).g, g = texture(uNoise, vec2(p.x + p.y, p.z) * 0.4).r;
  n = normalize(n + (vec3(f, g, f * g) - 0.4) * 0.9);
  if (uSpace > 0.5) return mix(mix(vec3(0.60, 0.58, 0.50), vec3(0.62, 0.40, 0.12), step(0.55, f)), vec3(0.24, 0.25, 0.27), step(0.6, g)) * (0.45 + 0.8 * f); // foam, foil and torn metal
  return (style == 0 || style == 2 ? vec3(0.44, 0.21, 0.14) : vec3(0.42, 0.41, 0.39)) * (0.40 + 0.55 * g + 0.5 * f);
}
vec3 haze(vec3 c, vec3 p) {
  vec3 d = p - uEye;
  float l = length(d);
  return mix(c, skyColor(vec3(normalize(d).xy, 0.06)) * 0.92, 1.0 - exp(-l * mix(0.0007 * uWeather.x, 0.010, uNight) * (uSpace > 0.5 && uSpace < 1.5 ? 0.22 : 1.0) - l * l * (uSpace > 0.5 && uSpace < 1.5 ? 0.0000001 : 0.0000011)));
}
`;

// ---- maze, ground and city: one mesh, the materials are drawn from the position ----------------

export const WORLD_VS = HEAD + `
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec4 aNormal; // w: material
layout(location = 2) in vec4 aColor;
uniform mat4 uView;
out vec3 vPos;
flat out vec3 vNormal;
flat out int vKind;
flat out vec4 vColor;
void main() {
  vPos = aPos; vNormal = aNormal.xyz; vKind = int(aNormal.w + 0.5); vColor = aColor;
  gl_Position = uView * vec4(aPos, 1.0);
}`;

export const WORLD_FS = HEAD + LIGHT + `
in vec3 vPos;
flat in vec3 vNormal;
flat in int vKind;
flat in vec4 vColor;
uniform float uTrim, uTime, uPicture;
uniform vec3 uTrimColor, uTop;
uniform sampler2D uWall, uRelief;
uniform vec3 uGrassA, uGrassB, uGrassC, uPavement, uPath, uSand; // the ground of the map
uniform vec4 uHouse; // the house whose rooms are drawn: middle and size
uniform vec2 uFront; // its front (0 plaster, 1 glass, 2 brick, 3 concrete), and the first floor of the narrow part of a tower, or -1
uniform vec4 uCoast; // sea on all sides: the edges of the land in the south, north, west and east
out vec4 oColor;

float line(float at, float size, float width) { // 1 on the joints of a grid, soft at a distance
  float d = (0.5 - abs(fract(at / size) - 0.5)) * size, w = fwidth(at);
  return (1.0 - smoothstep(width, width + w * 1.2, d)) * clamp(width / max(w, 1e-4) * 1.5, 0.0, 1.0);
}
const float CX = -263.0; // middle of the city, see city.mjs
/** The craters of another world in three sizes. xy: the slope of the ground there, z: how fresh the stone of a rim is. */
vec3 craters(vec2 p) {
  vec3 all = vec3(0.0);
  float dots = max(fwidth(p.x), fwidth(p.y));
  for (int k = 0; k < 3; ++k) {
    float s = k == 0 ? 23.0 : k == 1 ? 6.1 : 1.6, seen = clamp(1.2 - dots * 9.0 / s, 0.0, 1.0);
    if (seen <= 0.0) continue;
    vec2 q = p / s + float(k) * 3.7, id = floor(q);
    vec4 h = fract(sin(vec4(dot(id, vec2(12.9898, 78.233)), dot(id, vec2(39.346, 11.135)), dot(id, vec2(73.156, 52.235)), dot(id, vec2(9.713, 27.31)))) * 43758.5453);
    float r = 0.07 + 0.24 * h.z * h.z;
    vec2 d = q - id - 0.5 - (h.xy - 0.5) * (1.0 - 3.0 * r);
    float l = length(d) / r;
    if (h.w < 0.42 || l > 1.5 || l < 0.001) continue;
    float worn = (0.35 + 0.65 * fract(h.w * 7.7)) * seen;
    all.xy += d / (l * r) * (l < 1.0 ? 0.62 * l * smoothstep(1.0, 0.86, l) : -1.5 * (1.5 - l) * smoothstep(1.0, 1.1, l)) * worn;
    all.z += smoothstep(0.35, 0.0, abs(l - 1.02)) * worn - 0.35 * smoothstep(0.9, 0.2, l) * worn;
  }
  return all;
}
vec3 grass(vec2 p, inout vec3 n, out float rough) {
  float big = texture(uNoise, p * 0.011).r, mid = texture(uNoise, p * 0.09 + 0.3).r, f = texture(uNoise, vec2(p.x * 2.1, p.y * 0.9)).g, g = texture(uNoise, vec2(p.x * 0.8, p.y * 2.3) + 0.4).g, soft = clamp(1.0 - max(fwidth(p.x), fwidth(p.y)) * 6.0, 0.0, 1.0);
  vec3 c = mix(uGrassA, uGrassB, big * 0.6 + mid * 0.4);
  c = mix(c, uGrassC, smoothstep(0.58, 0.80, mid) * 0.4);
  n = normalize(n + vec3(f - 0.5, g - 0.5, 0.0) * 0.9 * soft);
  rough = 0.95;
  if (uSpace > 0.5) {
    vec3 k = craters(p);
    n = normalize(vec3(n.xy * 0.55 - k.xy, n.z));
    return c * (0.92 + 0.26 * k.z) * (1.0 + (f + g - 1.0) * 0.5 * soft);
  }
  return mix(vec3(dot(c, vec3(0.3, 0.59, 0.11))), c, 0.84) * 0.92 * (1.0 + (f + g - 1.0) * 1.1 * soft);
}
vec3 slabs(vec2 p, vec3 tint, float size, out float rough) {
  vec2 q = p / size;
  q.x += 0.5 * mod(floor(q.y), 2.0);
  vec2 id = floor(q);
  float big = texture(uNoise, p * 0.06).r;
  rough = 0.8 - big * 0.15;
  return tint * (1.0 + (fract(sin(dot(id, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) * 0.18 + (big - 0.5) * 0.4 + (texture(uNoise, p * 1.3).g - 0.5) * 0.14) * (1.0 - 0.55 * max(line(q.x * size, size, 0.008), line(q.y * size, size, 0.008)));
}
/** Snow that lies there: not everywhere the same, and less where somebody walks or drives. */
vec3 snowy(vec3 c, vec2 p, float share, inout float rough) {
  float s = uWeather.y * share * smoothstep(0.30, 0.55, texture(uNoise, p * 0.05).r * 0.7 + texture(uNoise, p * 0.31).g * 0.4);
  rough = mix(rough, 0.95, s);
  return mix(c, vec3(0.80, 0.83, 0.88) * (0.92 + 0.12 * texture(uNoise, p * 0.9).g), s);
}
/** Calm water in ponds and canals; ice where it snows. */
vec3 water(vec2 p, inout vec3 n, out float rough) {
  if (uWeather.y > 0.5) {
    float crack = smoothstep(0.020, 0.0, abs(texture(uNoise, p * 0.045 + 0.2).b - 0.5)), white = smoothstep(0.45, 0.75, texture(uNoise, p * 0.07).r);
    rough = mix(0.12, 0.6, white);
    return mix(vec3(0.30, 0.42, 0.50), vec3(0.72, 0.78, 0.84), max(crack * 0.7, white * 0.8));
  }
  vec2 a = texture(uNoise, p * 0.11 + vec2(uTime * 0.011, uTime * 0.007)).rg, b = texture(uNoise, p * 0.27 - vec2(uTime * 0.013, -uTime * 0.017)).gr;
  n = normalize(n + vec3(a + b - 1.0, 0.0) * 0.10);
  rough = 0.05;
  return mix(vec3(0.012, 0.045, 0.045), vec3(0.03, 0.085, 0.07), a.x);
}
vec3 street(vec2 p, inout vec3 n, out float rough) {
  vec2 r = mod(p - vec2(CX, 0.0) + 240.0 + 30.0, 60.0) - 30.0, a = abs(r);
  float across = min(a.x, a.y), along = max(a.x, a.y), w = max(fwidth(p.x), fwidth(p.y)) + 0.002;
  float big = texture(uNoise, p * 0.015).r, mid = texture(uNoise, p * 0.11).r, grain = texture(uNoise, p * 1.9).g, soft = clamp(1.0 - w * 12.0, 0.0, 1.0);
  float tyre = exp(-pow((abs(across - 3.5) - 0.85) / 0.55, 2.0)) * step(across, 7.0), puddle = smoothstep(0.74 - 0.27 * uWeather.z, 0.78 - 0.20 * uWeather.z, texture(uNoise, p * 0.037 + 0.31).r + mid * 0.10 - 0.02) * (1.0 - tyre * 0.5);
  vec3 c = mix(vec3(0.095, 0.097, 0.103), vec3(0.15, 0.15, 0.152), big * 0.7 + mid * 0.3) * (1.0 - tyre * 0.22) * (1.0 + (grain - 0.5) * 0.5 * soft);
  float crack = smoothstep(0.012, 0.0, abs(texture(uNoise, p * 0.02 + 0.7).b - 0.5)) * smoothstep(0.5, 0.62, big);
  // Stones in the tar, places that were mended with seams of tar around them, spots of oil in the lanes, lids of the drains.
  float stone = texture(uNoise, p * 6.3 + 0.21).g, near = clamp(1.0 - w * 30.0, 0.0, 1.0);
  c *= 1.0 + (stone - 0.5) * 0.75 * near;
  vec2 cell = floor(p / 9.0), at = p - (cell + 0.5) * 9.0, h = fract(sin(vec2(dot(cell, vec2(127.1, 311.7)), dot(cell, vec2(269.5, 183.3)))) * 43758.5);
  if (h.x > 0.62) {
    vec2 e = abs(at - (h.yx - 0.5) * 3.0) - vec2(0.7 + 1.6 * h.y, 0.6 + 2.0 * fract(h.x * 7.0));
    float in_ = max(e.x, e.y) + (mid - 0.5) * 0.12;
    c = mix(c, c * (0.62 + 0.55 * fract(h.y * 13.0)), 1.0 - smoothstep(-w, w, in_));
    c *= 1.0 - 0.55 * (1.0 - smoothstep(0.02, 0.05 + w, abs(in_)));
  }
  c *= 1.0 - 0.55 * smoothstep(0.62, 0.80, texture(uNoise, p * 0.21 + 0.5).b) * exp(-pow((across - 3.5) / 0.6, 2.0)) * step(7.0, along);
  vec2 lid = (a.x < a.y ? vec2(r.x, mod(p.y + 9.0, 40.0) - 20.0) : vec2(r.y, mod(p.x + 9.0, 40.0) - 20.0)) - vec2(1.75, 0.0);
  float ring = length(lid);
  if (ring < 0.42 && along > 10.0) {
    float rim = smoothstep(0.012 + w, 0.0, abs(ring - 0.33)), ribs = smoothstep(0.35, 0.5, abs(fract(lid.x * 9.0) - 0.5) + abs(fract(lid.y * 9.0) - 0.5) * 0.5);
    c = mix(c * 0.7, vec3(0.085, 0.082, 0.08) * (0.7 + 0.6 * ribs * near), smoothstep(0.36, 0.34, ring)) * (1.0 - 0.7 * rim);
  }
  c *= (1.0 - crack * 0.5 * soft) * (1.0 - puddle * 0.45);
  rough = mix(mix(0.86, 0.70, tyre) - 0.45 * uWeather.z, 0.07, puddle);
  c *= 1.0 - 0.45 * uWeather.z;
  if (uWeather.y > 0.0) c = snowy(c, p, (1.0 - 0.8 * tyre) * smoothstep(1.5, 6.5, across + mid * 2.0), rough);
  if (uSpace > 0.5) { float dust = 0.75 * smoothstep(2.2, 7.4, across + (mid + grain - 1.0) * 4.0) * (1.0 - 0.6 * tyre); c = mix(c, uSand, dust); rough = mix(rough, 0.95, dust); } // nobody sweeps here
  // The paint, worn by the tyres.
  bool inside = abs(p.x - CX) < 247.0 && abs(p.y) < 247.0;
  if (inside && along > 7.0) {
    float lat = across, yellow = 1.0 - smoothstep(0.10, 0.10 + w, lat), white = 1.0 - smoothstep(0.07, 0.07 + w, abs(lat - 6.4));
    float out_ = along - 7.0, zebra = smoothstep(0.5 - w, 0.5, out_) * (1.0 - smoothstep(3.7, 3.7 + w, out_));
    bool arms = all(lessThan(abs(p - vec2(CX, 0.0)), vec2(241.0)));
    float s = fract((lat + (a.x < a.y ? r.x : r.y) * 0.0) / 1.8 + 0.5) * 1.8, bar = 1.0 - smoothstep(0.40, 0.40 + w, abs(s - 0.9));
    if (zebra > 0.0) { yellow *= 1.0 - zebra; white = mix(white, bar * step(lat, 6.0), zebra); }
    float paint = max(yellow, white) * (1.0 - 0.7 * smoothstep(0.52, 0.72, mid * 0.6 + grain * 0.4));
    c = mix(c, yellow > white ? vec3(0.78, 0.50, 0.06) : vec3(0.72, 0.72, 0.70), paint * (arms || zebra == 0.0 ? 1.0 : 0.0) * (1.0 - puddle * 0.5));
    rough = mix(rough, 0.55, paint);
  }
  n = normalize(n + vec3(grain - 0.5, texture(uNoise, p * 1.9 + 0.37).g - 0.5, 0.0) * 0.35 * soft * (1.0 - puddle) * (1.0 - 0.7 * uWeather.z));
  return c;
}
void main() {
  vec3 n = vNormal, p = vPos, c = vec3(0.5), glow = vec3(0.0);
  float rough = 0.85, metal = 0.0, open = 1.0;
  if ((vKind == 0 || vKind == 12) && uPicture > 0.0) { // the surface of the tier: 2.4 m of hedge, brick, stone, steel or obsidian
    bool side = abs(n.z) < 0.5;
    vec3 across = side && abs(n.x) > 0.5 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), up = side ? vec3(0.0, 0.0, 1.0) : vec3(0.0, 1.0, 0.0);
    vec2 u = vec2(dot(p, across), -dot(p, up)) / 2.4;
    vec3 t = texture(uWall, u).rgb, r = texture(uRelief, u).rgb * 2.0 - 1.0;
    t *= t;
    float big = texture(uNoise, vec2(p.x + p.y, p.z) * 0.045 + n.xy * 0.37).r;
    c = t * 1.25 * (0.62 + 0.75 * big);
    if (side) c *= mix(0.55, 1.0, smoothstep(0.0, 1.1, p.z));
    float shine = uPicture > 4.5 ? clamp((t.r - t.b * 1.6) * 3.0, 0.0, 1.0) : 0.0, d = p.z - 3.86;
    glow = t * shine * 1.6 + uTrimColor * (c + 0.03) * exp(-d * d * 9.0) * 0.95 * uTrim * (vKind == 0 ? 1.0 : 0.0);
    rough = uPicture > 4.5 ? 0.22 : uPicture > 3.5 ? 0.5 : 0.9;
    metal = uPicture > 3.5 && uPicture < 4.5 ? 0.35 : 0.0;
    n = normalize(n * r.z + across * r.x + up * r.y);
    open = corner(p, vNormal);
  } else if (vKind == 12) c = uTop;
  else if (vKind == 0 || vKind == 7) { // concrete
    vec2 u = abs(n.z) > 0.5 ? p.xy : vec2(abs(n.x) > 0.5 ? p.y - uMazeInfo.y : p.x, p.z);
    float big = texture(uNoise, u * 0.061 + n.xy * 0.37).r, mid = texture(uNoise, u * 0.27).b, fine = texture(uNoise, u * 1.9).g;
    c = vec3(0.50, 0.465, 0.42) * (0.70 + 0.52 * big) * (0.88 + 0.24 * mid) * (0.92 + 0.16 * fine);
    if (abs(n.z) < 0.5) {
      float stain = texture(uNoise, vec2(u.x * 0.43, u.y * 0.035)).r;
      c *= 1.0 - 0.42 * smoothstep(0.5, 0.85, stain) * smoothstep(0.4, 4.2, p.z);
      c *= mix(vec3(0.78, 0.74, 0.70), vec3(1.0), smoothstep(0.0, 0.55 + 0.5 * mid, p.z));
    }
    if (vKind == 0) {
      float j = max(line(u.x, 2.1, 0.012), line(u.y, 2.1, 0.012));
      vec2 q = fract(u / 2.1) * 2.1; q = min(q, 2.1 - q);
      float h = length(q - 0.36), w = fwidth(h);
      c *= 1.0 - 0.62 * j;
      c *= 1.0 - 0.7 * (1.0 - smoothstep(0.032, 0.032 + w + 0.004, h));
      c *= 1.0 + 0.10 * (smoothstep(0.034, 0.04 + w, h) - smoothstep(0.05, 0.06 + w, h));
      // Light of the amber line below the top.
      float t = p.z - 3.86;
      glow = uTrimColor * c * exp(-t * t * 9.0) * 0.95 * uTrim;
    }
    n = normalize(n + (vec3(texture(uNoise, u * 0.9).g, texture(uNoise, u * 0.9 + 0.5).g, texture(uNoise, u * 0.9 + 0.25).g) - 0.5) * 0.14);
    open = corner(p, vNormal);
  } else if (vKind == 1 || vKind == 2) { // paving
    vec2 s = vKind == 1 ? vec2(1.05, 0.7) : vec2(1.4, 1.4), u = p.xy;
    float row = floor(u.x / s.x);
    u.y += mod(row, 2.0) * s.y * 0.5;
    vec2 id = floor(u / s);
    float tone = fract(sin(dot(id, vec2(12.9898, 78.233))) * 43758.5453), big = texture(uNoise, p.xy * 0.045).r, fine = texture(uNoise, p.xy * 1.3).g;
    c = (vKind == 1 ? vec3(0.34, 0.305, 0.27) : vec3(0.36, 0.34, 0.31)) * (0.84 + 0.26 * tone) * (0.72 + 0.5 * big) * (0.9 + 0.2 * fine);
    c *= 1.0 - 0.6 * max(line(u.x, s.x, 0.011), line(u.y, s.y, 0.011));
    rough = mix(0.85, 0.42, smoothstep(0.56, 0.72, big));
    open = corner(p, vNormal);
  } else if (vKind == 4) c = vec3(0.075, 0.07, 0.066);
  else if (vKind == 5) { c = uTrimColor * 0.3; glow = uTrimColor * 2.5 * uTrim; }
  else if (vKind == 3 || vKind == 6) c = grass(p.xy, n, rough);
  else if (vKind == 8) c = street(p.xy, n, rough);
  else if (vKind == 9) { // pavement, kerb and parks: every block is 46 m wide, 60 m from the next
    vec2 l = mod(p.xy - vec2(CX, 0.0) + 240.0, 60.0) - 30.0, a = abs(l);
    if (n.z < 0.5 || max(a.x, a.y) > 22.72) { // kerb stones
      float along = abs(n.x) > 0.5 || (n.z > 0.5 && a.x > a.y) ? p.y : p.x;
      c = vec3(0.47, 0.46, 0.44) * (0.8 + 0.3 * texture(uNoise, p.xy * 0.4).b) * (1.0 - 0.5 * line(along, 1.0, 0.008));
    } else if (vColor.r > 0.001 && max(a.x, a.y) < 19.0) { // 1 park, 2 with a pond, 3 wood, 4 square, 5 yard
      int what = int(vColor.r * 255.0 + 0.5);
      float r = length(l);
      bool way = what == 1 ? min(a.x, a.y) < 1.3 || a.x + a.y < 5.4 : what == 2 ? (min(a.x, a.y) < 1.3 && r > 11.0) || (r > 11.3 && r < 14.2) : abs(a.x - a.y) < 1.2;
      if (what == 2 && r < 10.6) { c = water(p.xy, n, rough); }
      else if (what == 2 && r < 11.3) c = vec3(0.40, 0.385, 0.36) * (0.8 + 0.35 * texture(uNoise, p.xy * 0.7).g);
      else if (what == 4) {
        c = slabs(p.xy, mix(uPath, uPavement, step(0.80, fract(r / 3.4))), 0.45, rough);
        c *= mix(1.0, 0.62, step(18.5, max(a.x, a.y)));
      } else if (what == 5) {
        c = slabs(p.xy, vec3(0.27, 0.265, 0.255), 3.2, rough);
        c = mix(c, vec3(0.62, 0.42, 0.06), (1.0 - smoothstep(0.07, 0.09, abs(max(a.x, a.y) - 18.4))) * 0.8);
      } else if (way) c = slabs(p.xy, uPath, 0.6, rough);
      else { c = grass(p.xy, n, rough); if (what == 3) c = mix(c, uGrassC, 0.65 * smoothstep(0.35, 0.65, texture(uNoise, p.xy * 0.13).r)); }
      if (n.z > 0.5 && !(what == 2 && r < 10.6)) { c = snowy(c, p.xy, 0.8, rough); rough = mix(rough, 0.25, uWeather.z * 0.6); c *= 1.0 - 0.3 * uWeather.z; }
    } else { c = slabs(p.xy, uPavement, 0.6, rough); c = snowy(c, p.xy, 0.7, rough); rough = mix(rough, 0.16, uWeather.z * 0.75); c *= 1.0 - 0.35 * uWeather.z; }
    open = 0.94;
  } else if (vKind == 16 || vKind == 17) { // streets without cars: paving or lawn; vColor.r: 0 along x, 1 along y, 2 a crossing
    vec2 l = mod(p.xy - vec2(CX, 0.0) + 240.0 + 30.0, 60.0) - 30.0;
    int run = int(vColor.r * 255.0 + 0.5);
    float across = run == 0 ? abs(l.y) : run == 1 ? abs(l.x) : 3.0;
    if (n.z < 0.5) c = vec3(0.47, 0.46, 0.44) * (0.8 + 0.3 * texture(uNoise, p.xy * 0.4).b);
    else if (vKind == 17 && across > 1.15) c = grass(p.xy, n, rough);
    else c = slabs(p.xy, vKind == 17 ? uPath : mix(uPath, uPavement, step(5.6, across) + step(across, 0.5)), vKind == 17 ? 0.6 : 0.42, rough);
    if (n.z > 0.5) { c = snowy(c, p.xy, 0.8, rough); rough = mix(rough, 0.18, uWeather.z * 0.7); c *= 1.0 - 0.32 * uWeather.z; }
    open = 0.94;
  } else if (vKind == 20) { c = torn(int(vColor.r * 255.0 + 0.5), p, n); rough = 0.95; } // the edge of a hole
  else if (vKind == 18) c = water(p.xy, n, rough);
  else if (vKind == 19) { // black stones of a volcano around the city
    c = grass(p.xy, n, rough) * 0.8;
    glow = vec3(2.6, 0.5, 0.06) * smoothstep(0.018, 0.0, abs(texture(uNoise, p.xy * 0.006 + 0.13).b - 0.5)) * smoothstep(0.42, 0.62, texture(uNoise, p.xy * 0.0031).r); // lava
  } else if (vKind >= 13) { // insides of the houses; vColor.r: what kind of floor
    int house = int(vColor.r * 255.0 + 0.5);
    float storey = storeyAt(p.z), high = p.z - 3.4 * storey;
    bool upstairs = storey > 0.5;
    float f = texture(uNoise, p.xy * 0.31 + p.z * 0.2).r, g = texture(uNoise, vec2(p.x + p.y, p.z) * 1.3).g;
    if (uSpace > 0.5) {
      vec3 accent = house == 0 ? vec3(0.62, 0.20, 0.03) : house == 1 ? vec3(0.55, 0.33, 0.05) : house == 2 ? vec3(0.05, 0.13, 0.34) : house == 3 ? vec3(0.60, 0.42, 0.04) : house == 4 ? vec3(0.03, 0.30, 0.30) : vec3(0.05, 0.12, 0.36);
      if (vKind == 13) { // panels, a line of light and a band in the colour of the house, cables below the ceiling
        bool across = abs(n.x) > 0.5;
        float along = across ? p.y : p.x, id = floor(along / 1.2), q = (fract(along / 1.2) - 0.5) * 1.2, e = 0.6 - abs(q), up = high - 0.15, who = fract(sin(id * 12.9898 + storey * 3.1 + (across ? 5.0 : 0.0)) * 43758.5453), w = fwidth(along) + fwidth(high) + 0.0005, near = clamp(1.3 - w * 60.0, 0.0, 1.0);
        c = vec3(0.60, 0.62, 0.645) * (0.95 + 0.08 * who + 0.05 * f); rough = 0.42;
        if (up < 0.92) c = mix(vec3(0.30, 0.315, 0.335), vec3(0.24, 0.25, 0.27), step(0.7, who));
        float seam = max(1.0 - smoothstep(0.004, 0.009 + w, e), max(line(up - 0.92, 10.0, 0.005), 1.0 - smoothstep(0.004, 0.009 + w, abs(up - 1.86)))); c *= 1.0 - 0.6 * seam * near;
        vec2 bolt = vec2(e - 0.05, min(abs(up - 1.0), min(abs(up - 1.80), abs(up - 1.92)))); c = mix(c, vec3(0.30), smoothstep(0.012 + w, 0.008, length(bolt)) * near);
        if (who > 0.72 && up > 1.10 && up < 1.74 && abs(q) < 0.44) { // switches and small lamps
          vec2 g2 = vec2(q + 0.44, up - 1.10) / 0.088, cell = floor(g2), in_ = abs(fract(g2) - 0.5); float h = fract(sin(dot(cell + id, vec2(12.9898, 78.233))) * 43758.5453);
          c = vec3(0.09, 0.095, 0.105); if (max(in_.x, in_.y) < 0.33 && h > 0.35) { c = vec3(0.26, 0.27, 0.29); if (h > 0.72) glow += (h > 0.93 ? vec3(1.0, 0.16, 0.05) : h > 0.84 ? vec3(1.0, 0.62, 0.12) : vec3(0.2, 0.85, 1.0)) * 0.9 * near; }
        } else if (who > 0.58 && who < 0.66 && up > 0.12 && up < 0.80 && abs(q) < 0.46) c *= 0.35 + 0.65 * step(0.4, fract(up / 0.055)); // a grid for the air
        c = mix(c, accent, step(abs(up - 2.52), 0.05)); 
        if (up > 2.66) { c = vec3(0.20, 0.21, 0.225) * (0.55 + 0.6 * abs(sin(up * 42.0))); rough = 0.5; } // cables
        if (abs(up - 0.965) < 0.014) { c = vec3(0.7); glow += vec3(0.55, 0.80, 1.0) * 1.5; }
        if (up < 0.13) c = vec3(0.06, 0.063, 0.07);
        bool shop = !upstairs || abs(storey - uFront.y) < 0.5; // windows with round corners, see glassOf in houses.mjs
        int front = int(uFront.x + 0.5);
        float wide = across ? uHouse.w : uHouse.z, bay = wide / max(1.0, floor(wide / (shop ? 4.8 : front == 0 ? 3.4 : front == 1 ? 1.9 : front == 2 ? 2.9 : 4.2) + 0.5));
        vec2 reach = shop ? vec2(0.24, 2.58) : front == 0 ? vec2(0.90, 2.72) : front == 1 ? vec2(0.16, 3.3) : front == 2 ? vec2(0.78, 2.84) : vec2(1.18, 2.76);
        vec2 half_ = vec2(shop ? bay * 0.5 - 0.22 : front == 0 ? bay * 0.31 : front == 1 ? bay * 0.5 - 0.03 : front == 2 ? bay * 0.25 : bay * 0.5 - 0.04, (reach.y - reach.x) * 0.5);
        float at = (across ? p.y - uHouse.y : p.x - uHouse.x) + wide * 0.5, mid = (floor(at / bay) + 0.5) * bay;
        vec2 to = clamp(vec2(mid - half_.x, mid + half_.x), 0.74, wide - 0.74); mid = (to.x + to.y) * 0.5; half_.x = (to.y - to.x) * 0.5;
        float r = 0.75 * min(half_.x, half_.y);
        vec2 k = vec2(abs(at - mid), abs(up - (reach.x + reach.y) * 0.5)) - half_ + r;
        float edge = r - length(max(k, 0.0)) - min(max(k.x, k.y), 0.0);
        if (edge > -0.11 && abs(at - wide * 0.5) < wide * 0.5 - 0.3) {
          if (edge > 0.055) { /*PANE*/ }
          c = edge > -0.015 ? vec3(0.05, 0.053, 0.06) : vec3(0.36, 0.375, 0.395); rough = 0.35; glow = vec3(0.0);
        }
      } else if (vKind == 14) { // plates one does not slip on
        vec2 id = floor(p.xy / vec2(1.2, 0.6)), t = abs(fract(p.xy * 9.0 + vec2(0.0, 0.5 * mod(floor(p.x * 9.0), 2.0))) - 0.5); float w = max(fwidth(p.x), fwidth(p.y)), who = fract(sin(dot(id, vec2(12.9898, 78.233))) * 43758.5453);
        c = (house == 4 ? vec3(0.44, 0.46, 0.48) : vec3(0.205, 0.215, 0.23)) * (0.86 + 0.28 * who) * (0.9 + 0.2 * f);
        c *= 1.0 + 0.35 * (smoothstep(0.22, 0.14, max(t.x * 0.6, t.y * 1.6)) - 0.3) * clamp(1.2 - w * 40.0, 0.0, 1.0);
        c *= 1.0 - 0.65 * max(line(p.x, 1.2, 0.006), line(p.y, 0.6, 0.006)); rough = 0.38;
        vec2 rest = uHouse.zw * 0.5 - 0.30 - abs(p.xy - uHouse.xy); float wall = min(rest.x, rest.y);
        c = mix(c, accent, step(abs(wall - 0.32), 0.03)); if (abs(wall - 0.07) < 0.012) glow += vec3(0.55, 0.80, 1.0) * 1.2;
      } else { // pipes and trays for cables between plates
        float at = fract(p.y / 2.4) * 2.4;
        c = vec3(0.50, 0.515, 0.535) * (1.0 - 0.45 * max(line(p.x, 1.2, 0.008), line(p.y, 0.6, 0.008)));
        if (at < 0.42) { c = vec3(0.16, 0.17, 0.185) * (0.5 + 0.8 * abs(sin(at * 45.0))); c = mix(c, vec3(0.55, 0.34, 0.09), step(abs(at - 0.21), 0.03)); if (fract(p.x / 1.2) < 0.05) c = vec3(0.32); }
      }
    } else if (vKind == 13) {
      c = house == 0 ? vec3(0.62, 0.56, 0.45) : house == 1 ? vec3(0.50, 0.30, 0.19) : house == 2 ? vec3(0.55, 0.55, 0.56) : house == 3 ? vec3(0.42, 0.41, 0.39) : house == 4 ? vec3(0.66, 0.72, 0.68) : vec3(0.48, 0.54, 0.62);
      float low = 1.0 - smoothstep(1.08, 1.085, high);
      vec3 base = house == 1 ? vec3(0.17, 0.095, 0.05) : house == 3 ? c * 0.8 : c * vec3(0.50, 0.56, 0.58);
      if (house == 1) { vec2 q = vec2((p.x + p.y) / 0.13, 0.0); base *= 1.0 - 0.5 * line(q.x, 1.0, 0.05); }
      c = mix(c, base, low) * (0.88 + 0.16 * f + 0.08 * g);
      c *= 1.0 - 0.5 * smoothstep(0.02, 0.0, abs(high - 1.10) - 0.012) * step(0.5, abs(float(house) - 3.0));
      if (high < 0.29) c = vec3(0.10, 0.09, 0.08);
      { // windows, where the front of the house has them (glassOf in houses.mjs)
        bool across = abs(n.x) > 0.5, shop = !upstairs || abs(storey - uFront.y) < 0.5;
        int front = int(uFront.x + 0.5);
        float wide = across ? uHouse.w : uHouse.z, bay = wide / max(1.0, floor(wide / (shop ? 4.8 : front == 0 ? 3.4 : front == 1 ? 1.9 : front == 2 ? 2.9 : 4.2) + 0.5));
        float open = shop ? bay * 0.5 - 0.22 : front == 0 ? bay * 0.31 : front == 1 ? bay * 0.5 - 0.03 : front == 2 ? bay * 0.25 : bay * 0.5 - 0.04;
        vec2 reach = shop ? vec2(0.24, 2.58) : front == 0 ? vec2(0.90, 2.72) : front == 1 ? vec2(0.16, 3.3) : front == 2 ? vec2(0.78, 2.84) : vec2(1.18, 2.76);
        float at = (across ? p.y - uHouse.y : p.x - uHouse.x) + wide * 0.5, up = high - 0.15, edge = min(open - abs(at - (floor(at / bay) + 0.5) * bay), min(up - reach.x, reach.y - up));
        if (edge > -0.05 && abs(at - wide * 0.5) < wide * 0.5 - 0.3) {
          if (edge > 0.055) { /*PANE*/ }
          c = vec3(0.60, 0.59, 0.56);
          rough = 0.35;
        }
      }
    } else if (vKind == 14) {
      if (house < 2) { // planks
        vec2 q = p.yx / vec2(0.17, 1.9); q.y += fract(sin(floor(q.x) * 12.9898) * 437.5); vec2 id = floor(q);
        c = (house == 0 ? vec3(0.34, 0.22, 0.12) : vec3(0.22, 0.13, 0.075)) * (0.75 + 0.5 * fract(sin(dot(id, vec2(12.9898, 78.233))) * 43758.5453)) * (0.85 + 0.3 * texture(uNoise, p.xy * vec2(0.5, 4.0)).g);
        c *= 1.0 - 0.6 * max(line(p.y, 0.17, 0.004), line(q.y, 1.0, 0.002)); rough = 0.5;
      } else if (house == 3) { c = vec3(0.32, 0.315, 0.30) * (0.7 + 0.5 * f) * (0.9 + 0.2 * g); rough = 0.7; }
      else { vec2 id = floor(p.xy / 0.6); c = mix(vec3(0.60, 0.59, 0.56), vec3(0.40, 0.42, 0.44), house == 5 ? 0.9 : mod(id.x + id.y, 2.0) * 0.55) * (0.92 + 0.12 * f); c *= 1.0 - 0.5 * max(line(p.x, 0.6, 0.004), line(p.y, 0.6, 0.004)); rough = 0.3; }
    } else { c = vec3(0.68, 0.67, 0.64) * (1.0 - 0.35 * max(line(p.x, 0.6, 0.008), line(p.y, 0.6, 0.008))); }
  } else if (vKind == 10) { float f = texture(uNoise, p.xy * 0.05).r; c = mix(uSand, uSand * vec3(1.26, 1.32, 1.36), f) * (0.86 + 0.28 * texture(uNoise, p.xy * 1.7).g); rough = 0.95; if (uSpace > 0.5) c = grass(p.xy, n, rough); }
  else if (vKind == 11) { // the sea
    vec2 g = vec2(0.0);
    float w = max(fwidth(p.x), fwidth(p.y)), amp = 0.16, k = 0.32, a = 0.4;
    for (int i = 0; i < 6; ++i) { vec2 d = vec2(cos(a), sin(a)); float q = dot(p.xy, d) * k + uTime * sqrt(k * 9.8) * 0.55 + float(i) * 1.7; g += d * cos(q + sin(q * 0.5) * 0.8) * amp * clamp(1.0 - w * k * 0.5, 0.0, 1.0); k *= 1.73; a += 1.9; amp *= 0.86; }
    n = normalize(vec3(-g * 0.42, 1.0));
    float near = smoothstep(-575.0, -548.0, p.x);
    if (uCoast.y > uCoast.x) near = 1.0 - smoothstep(0.0, 34.0, max(max(uCoast.x - p.x, p.x - uCoast.y), max(uCoast.z - p.y, p.y - uCoast.w)));
    c = mix(vec3(0.006, 0.035, 0.05), vec3(0.03, 0.12, 0.12), near);
    rough = 0.08;
  }
  c = haze(lit(p, n, c, rough, metal, open) + glow, p);
  oColor = vec4(c, 1.0 + (vNormal.z > 0.5 ? mirror : 0.0)); // under a roof more than 1, outside less
}`;

// ---- everything that moves: instances of a few meshes ------------------------------------------

/**
 * Blades of grass around the camera, four in a tuft. Nothing of them is stored: a tuft stands in every square of a grid that goes with the camera,
 * and uTurf says where the ground is a lawn (0 no, 1 beside the streets, 2 a kerb higher).
 */
export const GRASS_VS = HEAD + `
uniform mat4 uView;
uniform vec3 uEye, uForward;
uniform float uTime;
uniform usampler2D uTurf;
uniform vec4 uTurfAt; // its south-west corner, dots per metre, height of a kerb
uniform sampler2D uNoise;
uniform vec3 uGrassA, uGrassB, uGrassC;
uniform vec2 uGrid; // squares per side, their size
out vec3 vPos, vTint, vUp;
out float vHigh;
float one(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
void main() {
  gl_Position = vec4(0.0, 0.0, 2.0, 1.0); vPos = vTint = vUp = vec3(0.0); vHigh = 0.0;
  int n = int(uGrid.x), blade = gl_VertexID / 9, k = gl_VertexID % 9;
  vec2 cell = floor(uEye.xy / uGrid.y) + vec2(gl_InstanceID % n, gl_InstanceID / n) - floor(uGrid.x * 0.5);
  vec2 at = (cell + vec2(one(cell), one(cell + 71.3))) * uGrid.y, off = at - uEye.xy;
  float d = length(off), reach = uGrid.x * uGrid.y * 0.5, size = smoothstep(reach, reach * 0.55, d);
  if (size <= 0.0 || dot(off, uForward.xy) < -1.5 || d < 0.35) return;
  ivec2 t = ivec2((at - uTurfAt.xy) * uTurfAt.z);
  if (any(lessThan(t, ivec2(0))) || any(greaterThanEqual(t, textureSize(uTurf, 0)))) return;
  uint turf = texelFetch(uTurf, t, 0).r;
  if (turf == 0u) return;
  vec2 who = cell + float(blade) * 13.7;
  float a = one(who) * 6.2832, b = one(who + 5.1), c = one(who + 9.7), big = textureLod(uNoise, at * 0.011, 0.0).r, mid = textureLod(uNoise, at * 0.09 + 0.3, 0.0).r;
  float dry = smoothstep(0.58, 0.80, mid), high = (0.055 + 0.105 * b) * (0.65 + 0.8 * mid) * (1.0 - 0.45 * dry) * size;
  // Two heights and the tip: 0 1 2, 2 1 3 and 2 3 4 of the points of a blade.
  int p = int[9](0, 1, 2, 2, 1, 3, 2, 3, 4)[k];
  float h = p < 2 ? 0.0 : p < 4 ? 0.55 : 1.0, side = p == 4 ? 0.0 : (p & 1) == 0 ? -1.0 : 1.0;
  vec2 lean = vec2(cos(a), sin(a)), across = vec2(-lean.y, lean.x), wind = vec2(0.8, 0.6) * (sin(uTime * 1.7 + at.x * 0.35 + at.y * 0.27) * 0.6 + sin(uTime * 4.3 + at.x * 1.1 - at.y * 0.8) * 0.25 + 0.25);
  vec2 q = at + lean * 0.05 * c + across * side * (0.0055 + 0.0014 * d) * (1.0 - h * 0.35) + (lean * (0.35 + 0.5 * c) + wind * 0.35) * high * h * h;
  vPos = vec3(q, (turf == 2u ? uTurfAt.w : 0.0) + high * h * (1.0 - 0.18 * h));
  vec3 tint = mix(mix(uGrassA, uGrassB, big * 0.6 + mid * 0.4), uGrassC, dry * 0.4);
  vTint = mix(vec3(dot(tint, vec3(0.3, 0.59, 0.11))), tint, 0.84) * (0.75 + 0.5 * c) * mix(0.85, 1.42, h);
  vUp = normalize(vec3(lean * 0.55 * h, 1.0)); vHigh = h;
  gl_Position = uView * vec4(vPos, 1.0);
}`;
export const GRASS_FS = HEAD + LIGHT + `
in vec3 vPos, vTint, vUp;
in float vHigh;
out vec4 oColor;
void main() {
  vec3 v = normalize(vPos - uEye);
  float through = pow(max(dot(v, uSun), 0.0), 4.0) * vHigh; // against the sun the blades glow
  oColor = vec4(haze(lit(vPos, normalize(vUp), vTint * (1.0 + 0.7 * through), 0.8, 0.0, mix(0.7, 1.0, vHigh)), vPos), 1.0);
}`;

/** The same for the rooms: their windows are holes. */
export const ROOM_FS = WORLD_FS.replace('/*PANE*/', 'discard;');

export const THING_VS = HEAD + `
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aX;  // three axes, the place in w
layout(location = 3) in vec4 aY;
layout(location = 4) in vec4 aZ;
layout(location = 5) in vec4 aColor; // w: roughness
layout(location = 6) in vec4 aGlow;  // w: metal
uniform mat4 uView;
out vec3 vPos, vNormal, vLocal;
flat out vec4 vColor, vGlow;
void main() {
  vec3 x = aX.xyz, y = aY.xyz, z = aZ.xyz;
  vPos = x * aPos.x + y * aPos.y + z * aPos.z + vec3(aX.w, aY.w, aZ.w);
  vNormal = (cross(y, z) * aNormal.x + cross(z, x) * aNormal.y + cross(x, y) * aNormal.z) * sign(dot(cross(x, y), z));
  vLocal = aPos; vColor = aColor; vGlow = aGlow;
  gl_Position = uView * vec4(vPos, 1.0);
}`;

export const THING_FS = HEAD + LIGHT + `
in vec3 vPos, vNormal, vLocal;
flat in vec4 vColor, vGlow;
out vec4 oColor;
void main() {
  vec3 n = normalize(vNormal), c = vColor.rgb;
  float rough = abs(vColor.a), metal = vGlow.a;
  if (metal < 0.0) { // cloth, hair and leaves
    float f = texture(uNoise, vLocal.xy * 1.1 + vLocal.z * 0.8 + vPos.z * 0.2).g, g = texture(uNoise, vLocal.yz * 0.35 + 0.3).r;
    c *= 0.72 + 0.34 * f + 0.26 * g;
    n = normalize(n + (vec3(f, g, f * g) - 0.45) * 0.35);
    metal = 0.0;
  }
  float open = insideMaze(vPos.xy) ? mix(0.5, 1.0, smoothstep(0.0, 3.0, vPos.z)) : 1.0;
  oColor = vec4(haze(lit(vPos, n, c, rough, metal, open) + vGlow.rgb, vPos), 1.0);
}`;

// ---- houses: boxes with windows, rooms behind the glass, shops on the ground floor --------------
// After M_Facade in Scripts/art/materials.py; centimetres in here.

export const HOUSE_VS = HEAD + `
layout(location = 0) in vec3 aPos;    // corner of a cube: x, y from -1 to 1, z from 0 to 1
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aPlace;  // middle of the foot, height
layout(location = 3) in vec4 aSize;   // x, y, style, seed
layout(location = 4) in vec4 aColor;  // w: share of lit rooms
layout(location = 5) in vec4 aLow;    // the part of the house that is drawn, as places on the cube
layout(location = 6) in vec4 aHigh;
uniform mat4 uView;
uniform vec3 uEye;
out vec3 vPos;
flat out vec3 vNormal;
flat out vec4 vPlace, vSize, vColor;
flat out float vCut;
void main() {
  vec3 part = mix(aLow.xyz, aHigh.xyz, aPos * vec3(0.5, 0.5, 1.0) + vec3(0.5, 0.5, 0.0));
  vPos = vec3(aPlace.xy + part.xy * aSize.xy * 0.5, aPlace.z + part.z * aPlace.w);
  vNormal = aNormal; vPlace = aPlace; vSize = aSize; vColor = aColor;
  // The front is only there for those outside: whoever is in the house looks out through it. (The walls are thin boxes, their inner sides look to the middle.)
  float deep = dot(abs(aNormal.xy), (1.0 - abs(part.xy)) * aSize.xy * 0.5); // so far behind the outer face
  // What is left of a broken wall shows its bricks at the edges.
  vCut = aLow.w > 0.5 && (abs(aNormal.z) > 0.5 ? part.z < 0.999 : deep > 0.02) ? 1.0 : 0.0;
  gl_Position = dot(aNormal, uEye - vPos) < 0.0 || (dot(aNormal.xy, part.xy) < 0.0 && deep < 0.3) ? vec4(2.0, 2.0, 2.0, 1.0) : uView * vec4(vPos, 1.0);
}`;
export const SHADOW_HOUSE_VS = HEAD + `
layout(location = 0) in vec3 aPos; layout(location = 2) in vec4 aPlace; layout(location = 3) in vec4 aSize;
layout(location = 5) in vec4 aLow; layout(location = 6) in vec4 aHigh;
uniform mat4 uView;
void main() { vec3 p = mix(aLow.xyz, aHigh.xyz, aPos * vec3(0.5, 0.5, 1.0) + vec3(0.5, 0.5, 0.0)); gl_Position = uView * vec4(aPlace.xy + p.xy * aSize.xy * 0.5, aPlace.z + p.z * aPlace.w, 1.0); }`;

/** Which window of which floor a place of the front belongs to, and how far it is from the edge of the glass; centimetres. */
const FRONT = `
  bool xf = abs(N.x) > 0.5;
  float s = xf ? sign(N.x) : sign(N.y), seed = vSize.w, W = (xf ? vSize.y : vSize.x) * 100.0;
  vec3 U = xf ? vec3(0.0, -s, 0.0) : vec3(s, 0.0, 0.0);
  float u = dot(vPos - vPlace.xyz, U) * 100.0 + W * 0.5, z = (vPos.z - vPlace.z) * 100.0;
  const float FH = 340.0;
  float fl = floor(z / FH), cz = z - fl * FH;
  bool ground = fl < 0.5;
  float bay = ground ? 480.0 : style == 0 ? 340.0 : style == 1 ? 190.0 : style == 2 ? 290.0 : 420.0;
  float nb = max(1.0, floor(W / bay + 0.5)), bw = W / nb, ci = floor(u / bw), fu = u - ci * bw;
  float hw = style == 0 ? bw * 0.31 : style == 1 ? bw * 0.5 - 3.0 : style == 2 ? bw * 0.25 : bw * 0.5 - 4.0;
  float z0 = style == 0 ? 90.0 : style == 1 ? 16.0 : style == 2 ? 78.0 : 118.0, z1 = style == 0 ? 272.0 : style == 1 ? 330.0 : style == 2 ? 284.0 : 276.0;
  if (ground) { hw = bw * 0.5 - 22.0; z0 = 24.0; z1 = 258.0; }
  float mid = bw * 0.5; // the middle of the window
  if (uSpace > 0.5) { // the first and the last one end where the round corner of the house begins
    vec2 to = clamp(vec2(ci * bw + mid - hw, ci * bw + mid + hw), 74.0, W - 74.0);
    mid = (to.x + to.y) * 0.5 - ci * bw; hw = (to.y - to.x) * 0.5;
  }
  vec2 wc = vec2(abs(fu - mid), abs(cz - (z0 + z1) * 0.5)), dd = vec2(hw, (z1 - z0) * 0.5) - wc;
  float d = min(dd.x, dd.y), fw = ground ? 7.0 : 5.5, ends = 30.0;
  vec2 rim2 = dd.x < dd.y ? vec2(1.0, 0.0) : vec2(0.0, 1.0); // where the nearest edge of the window is
  if (uSpace > 0.5) { // round corners
    vec2 half_ = vec2(hw, (z1 - z0) * 0.5); float r = 0.75 * min(half_.x, half_.y); vec2 q = wc - half_ + r;
    d = r - length(max(q, 0.0)) - min(max(q.x, q.y), 0.0);
    if (q.x > 0.0 && q.y > 0.0) rim2 = normalize(q);
    ends = 74.0;
  }
  // Close by one looks and shoots through the glass into the rooms, on the floors that are there.
  float open = fl < 1.5 && vPlace.z < 0.5 && d > fw && cz < 316.0 && abs(u - W * 0.5) < W * 0.5 - ends ? smoothstep(uGlass, uGlass - 5.0, distance(vPos, uEye)) : 0.0;
`;
export const HOUSE_FS = HEAD + LIGHT + `
uniform float uGlass; // so far the windows are open
in vec3 vPos;
flat in vec3 vNormal;
flat in vec4 vPlace, vSize, vColor;
flat in float vCut;
out vec4 oColor;
float one(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
/** The front of a house on the Moon or on Mars: plates of metal with rivets (0), foil of gold below the windows (2), bands between panes (1), or printed from the dust of the place (3). */
void hull(int style, float seed, bool ground, vec3 C, vec3 U, float fu, float cz, float bw, float z0, float z1, float u, float z, float fl, float d, float aa, float close, float fine, float grime,
  inout vec3 c, inout float rough, inout float metal, inout vec3 bend, inout vec3 glow) {
  int k = int(mod(seed + 0.5, 5.0));
  vec3 accent = k == 0 ? vec3(0.60, 0.20, 0.03) : k == 1 ? vec3(0.04, 0.08, 0.26) : k == 2 ? vec3(0.55, 0.33, 0.05) : k == 3 ? vec3(0.03, 0.22, 0.25) : vec3(0.42, 0.05, 0.04), dust = uSpace < 1.5 ? vec3(0.40, 0.40, 0.41) : vec3(0.50, 0.24, 0.13);
  float wide = bw / (bw > 360.0 ? 3.0 : style == 1 ? 1.0 : 2.0), high = style == 1 ? 340.0 : 170.0;
  vec2 id = vec2(floor(u / wide), floor(z / high)), q = vec2(u, z) - id * vec2(wide, high), e = min(q, vec2(wide, high) - q);
  float who = one(id + seed * 1.7), seam = 1.0 - smoothstep(0.7, 1.8 + aa, min(e.x, e.y)), near = clamp(1.4 - aa / 1.6, 0.0, 1.0);
  c = C; rough = 0.5;
  if (style == 3 && !ground) { // layers as they came out of the nozzle
    float at = z / 7.0 + (grime - 0.5) * 0.7, r = fract(at) - 0.5;
    c *= (0.90 + 0.16 * one(vec2(floor(at), seed))) * (0.86 + 0.28 * fine) * (1.0 - 0.32 * smoothstep(0.30, 0.5, abs(r)) * near); rough = 0.95;
    bend.z += r * 0.9 * near; seam = 0.0;
  } else {
    c *= 0.93 + 0.12 * who; c = mix(c, vec3(0.30, 0.315, 0.335), step(0.87, who)); // a plate that was put in later
    c *= 1.0 - 0.62 * seam * close;
    bend += (U * sign(q.x - wide * 0.5) * step(e.x, e.y) + vec3(0.0, 0.0, sign(q.y - high * 0.5)) * step(e.y, e.x)) * smoothstep(5.0, 1.0, min(e.x, e.y)) * 0.35 * close;
    vec2 r1 = vec2(e.x - 7.0, mod(q.y, 17.0) - 8.5), r2 = vec2(mod(q.x, 17.0) - 8.5, e.y - 7.0); // rivets along the seams
    float rivet = smoothstep(1.7 + aa, 1.1, min(length(r1), length(r2))) * near; c = mix(c, vec3(0.36, 0.37, 0.39), rivet * 0.8);
    if (style == 2 && !ground && cz < z0 - 14.0 && abs(fu - bw * 0.5) < bw * 0.32) { // foil that keeps the warmth in
      vec2 w = vec2(u, z) * 0.05; float a = texture(uNoise, w * 0.21).r, b = texture(uNoise, w.yx * 0.37 + 0.4).g;
      c = vec3(0.80, 0.47, 0.13) * (0.6 + 0.7 * a); rough = 0.28; metal = 0.9; bend = (U * (a - 0.5) + vec3(0.0, 0.0, b - 0.5)) * 2.2 * close;
    }
    if (who > 0.62 && who < 0.70 && e.x > 14.0 && e.y > 40.0 && d < -16.0) { c *= 0.45 + 0.5 * step(0.45, fract(q.y / 6.0)); rough = 0.6; } // a grid that lets heat out
  }
  if (ground) { // the lowest module is darker, with a line of paint
    c = mix(C * 0.55, vec3(0.16, 0.17, 0.185), 0.45) * (1.0 - 0.6 * seam * close); rough = 0.55;
    c = mix(c, vec3(0.05, 0.055, 0.065), step(272.0, cz) * step(cz, 328.0)); c = mix(c, accent, step(263.0, cz) * step(cz, 270.0));
    if (cz < 20.0) c = mix(vec3(0.015), vec3(0.62, 0.42, 0.03), smoothstep(-0.02, 0.02, abs(fract((u + z) / 26.0) - 0.5) - 0.25)) * (1.0 - 0.5 * grime);
  } else if (mod(fl, 3.0) < 0.5) glow += vec3(0.62, 0.85, 1.0) * step(abs(cz - 321.0), 1.6 + aa * 0.4) * step(z1 + 3.0, cz) * 1.6; // a line of light on every third floor
  float flange = smoothstep(-13.0 - aa, -13.0, d) * step(d, 0.0); // the ring that holds the window
  if (style != 1 || ground) { c = mix(c, vec3(0.33, 0.345, 0.365), flange); rough = mix(rough, 0.35, flange); metal = max(metal, flange * 0.6); bend += (U * sign(fu - bw * 0.5) + vec3(0.0, 0.0, sign(cz - (z0 + z1) * 0.5))) * smoothstep(-9.0, -13.0, d) * flange * 0.35 * close; }
  c = mix(c, dust, clamp(0.75 * smoothstep(260.0, 0.0, z) * (0.35 + grime) + 0.16 * grime, 0.0, 0.8)); c *= 0.90 + 0.2 * grime;
}
void main() {
  vec3 N = vNormal, C = vColor.rgb, v = normalize(uEye - vPos);
  int style = int(vSize.z + 0.5);
  if (vCut > 0.5) { vec3 c = torn(style, vPos, N); oColor = vec4(haze(lit(vPos, N, c, 0.95, 0.0, 0.75), vPos), 1.0); return; }
  if (style == 4 || N.z > 0.5) { // roofs and the edge around them
    float f = texture(uNoise, vPos.xy * 0.05).r;
    vec3 c = C;
    float rough = 0.9;
    if (uSpace > 0.5) { // plates of the deck, ways to walk on, and the dust that settles
      if (style != 4) {
        vec2 id = floor(vPos.xy / 2.4), q = abs(fract(vPos.xy / 2.4) - 0.5) * 2.4;
        float wide = max(max(fwidth(vPos.x), fwidth(vPos.y)), 0.004), seam = smoothstep(1.17 - wide, 1.185, max(q.x, q.y)) * clamp(1.2 - wide * 6.0, 0.0, 1.0);
        c = mix(vec3(0.30, 0.31, 0.33), vec3(0.42, 0.43, 0.45), one(id + vSize.w)) * (1.0 - 0.6 * seam) * (1.0 - 0.35 * step(0.86, one(id + 7.3 + vSize.w)));
        rough = 0.6;
      }
      c = mix(c, uSpace < 1.5 ? vec3(0.36, 0.36, 0.37) : vec3(0.50, 0.25, 0.14), 0.55 * smoothstep(0.45, 0.75, texture(uNoise, vPos.xy * 0.03).g) * step(0.5, N.z));
      oColor = vec4(haze(lit(vPos, N, c * (0.85 + f * 0.3), rough, 0.0, 1.0), vPos), 1.0);
      return;
    }
    if (style != 4) { // sheets of roofing felt with tar between them, and where the water stands after the rain
      float way = step(0.5, fract(vSize.w * 0.37)), across = mix(vPos.x, vPos.y, way), along = mix(vPos.y, vPos.x, way), sheet = floor(across / 1.05), wide = max(fwidth(across), 0.004);
      float seam = 1.0 - smoothstep(0.012, 0.03 + wide, min(fract(across / 1.05), 1.0 - fract(across / 1.05)) * 1.05), joint = 1.0 - smoothstep(0.012, 0.03 + wide, abs(fract((along + one(vec2(sheet, vSize.w)) * 7.0) / 7.0) - 0.5) * 7.0);
      float pool = smoothstep(0.56, 0.72, texture(uNoise, vPos.xy * 0.011 + vSize.w * 0.13).g), grit = texture(uNoise, vPos.xy * 0.4).b;
      c = mix(vec3(0.15, 0.147, 0.145), vec3(0.27, 0.25, 0.225), fract(vSize.w * 0.61)) * (0.9 + 0.2 * one(vec2(sheet, vSize.w + 3.0))) * (0.82 + 0.36 * grit);
      c = mix(c, vec3(0.045), max(seam, joint) * 0.7 * clamp(1.2 - wide * 6.0, 0.0, 1.0)) * (1.0 - 0.38 * pool);
    }
    if (N.z > 0.5) c = mix(c, vec3(0.62, 0.645, 0.68), uWeather.y * smoothstep(0.2, 0.5, f));
    oColor = vec4(haze(lit(vPos, N, c * (0.75 + f * 0.5), 0.9, 0.0, 1.0), vPos), 1.0);
    return;
  }
  ${FRONT}
  float aa = max(fwidth(u), fwidth(z)) + 0.01, close = clamp(1.15 - aa / 9.0, 0.0, 1.0), win = smoothstep(-aa * 0.5, aa * 0.5, d), frame = win * (1.0 - smoothstep(fw - aa * 0.5, fw + aa * 0.5, d)), mull = 0.0;
  bool base = uSpace > 0.5;
  if (!base && (style == 0 || style == 2 || ground)) mull = 1.0 - smoothstep(2.0, 2.0 + aa, abs(fu - bw * 0.5));
  if (!base && style == 2) mull = max(mull, 1.0 - smoothstep(2.0, 2.0 + aa, abs(cz - mix(z0, z1, 0.62))));
  if (mull < 0.5 && open > 0.02 + 0.96 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))))) discard;
  frame = clamp(frame + mull * win, 0.0, 1.0);
  vec2 id = vec2(ci + (xf ? 7.0 : 0.0) + s * 31.0 + seed * 13.0, fl + seed * 5.0 + floor(vPlace.z));
  float r1 = one(id), r2 = one(id + 19.7), r3 = one(id + 47.1);

  // Rooms: the view ray is followed into a box behind every window.
  vec3 R = -v, ray = vec3(dot(R, U), R.z, max(0.05, -dot(R, N))), pos = vec3(fu, cz, 0.0), hi = vec3(bw, FH, ground ? 620.0 : 420.0);
  vec3 safe = mix(ray, vec3(1e-4) * (step(vec3(0.0), ray) * 2.0 - 1.0), lessThan(abs(ray), vec3(1e-4))), t3 = (hi * step(vec3(0.0), ray) - pos) / safe;
  float t = min(t3.x, min(t3.y, t3.z));
  vec3 h = pos + ray * t, wall = base ? mix(vec3(0.50, 0.53, 0.56), vec3(0.36, 0.42, 0.48), r2) : mix(vec3(0.55, 0.50, 0.43), vec3(0.36, 0.42, 0.48), r2);
  bool back = t == t3.z, flat_ = !back && t == t3.y;
  vec3 room = back ? wall * 0.85 : flat_ ? (ray.y > 0.0 ? vec3(0.75, 0.74, 0.70) : base ? vec3(0.17, 0.18, 0.20) : vec3(0.22, 0.15, 0.10)) : wall;
  if (base) room *= 1.0 - 0.45 * step(0.94, fract((back ? h.x : h.z) / 118.0)) * float(!flat_) - 0.4 * step(abs(h.y - 96.0), 3.0) * float(!flat_);
  if (back && one(vec2(floor(h.x / 45.0), r1 * 90.0)) > 0.35 && h.y < (ground ? 150.0 : 110.0 + r3 * 50.0)) room = mix(room, (base ? vec3(0.30, 0.32, 0.35) : vec3(0.16, 0.12, 0.10)) + r3 * 0.12, 0.8);
  if (ground && !flat_ && h.y < 236.0) { // shelves with goods
    vec2 sc = vec2((back ? h.x : h.z) / 15.0, h.y / 47.0), si = floor(sc), sf = sc - si;
    float g1 = one(si + id * 3.0 + (back ? 0.0 : 50.0)), g2 = one(si + id * 3.0 + 77.0);
    vec3 goods = mix(vec3(0.30, 0.24, 0.18), 0.26 + 0.24 * cos(6.283 * (g1 * 0.45 + r2 + vec3(0.0, 0.3, 0.6))), 0.6) * (0.25 + g2 * 0.4);
    if (base) goods = mix(goods, vec3(0.40, 0.41, 0.43), step(0.4, g2) * 0.85);
    room = mix(room * 0.55, goods, step(sf.y, 0.55 + g2 * 0.3) * step(abs(sf.x - 0.5), 0.46) * step(0.05, g1));
    room = mix(room, base ? vec3(0.34, 0.36, 0.38) : vec3(0.30, 0.22, 0.15), step(0.93, sf.y));
  }
  float on = step(r1, ground ? 0.85 : vColor.a), lamp = flat_ && ray.y > 0.0 ? smoothstep(70.0, 30.0, length(vec2(h.x - bw * 0.5, h.z - hi.z * 0.5))) : 0.0;
  vec3 warm = mix(vec3(1.0, 0.72, 0.42), vec3(0.85, 0.92, 1.0), step(base ? 0.22 : 0.7, r2)), inside = room * (1.0 - h.z / hi.z * 0.55) * mix(0.10, 1.0, on);
  float blind = ground ? 0.0 : step(0.45, r3) * step(z1 - (z1 - z0) * fract(r3 * 7.3) * 0.75, cz) * (style == 1 ? 0.6 : 1.0);
  inside = mix(inside, vec3(0.62, 0.60, 0.55) * (0.8 + 0.2 * step(0.5, fract(cz / 9.0))) * mix(0.35, 0.75, on), blind);
  inside *= smoothstep(0.0, 26.0, z1 - cz) * 0.6 + 0.4;
  inside = mix(vec3(0.10, 0.12, 0.14), inside, close * 0.85 + 0.15);

  vec3 wcol = C, glow = vec3(0.0);
  float rough = 0.82, metal = 0.0, grime = texture(uNoise, vec2(u, z) * 0.0009 + seed * 0.13).r, fine = texture(uNoise, vec2(u, z) * 0.006 + seed).b;
  vec3 bend = vec3(0.0);
  if (base) hull(style, seed, ground, C, U, fu, cz, bw, z0, z1, u, z, fl, d, aa, close, fine, grime, wcol, rough, metal, bend, glow);
  else if (style == 2) { // bricks
    vec2 bq = vec2(u / 24.0, z / 8.0);
    bq.x += 0.5 * mod(floor(bq.y), 2.0);
    vec2 bi = floor(bq), bf = (bq - bi) * vec2(24.0, 8.0), be = min(bf, vec2(24.0, 8.0) - bf);
    float bn = clamp(1.0 - aa / 2.2, 0.0, 1.0);
    wcol *= 1.0 + (one(bi) - 0.5) * 0.45 * bn;
    wcol = mix(wcol, vec3(0.42, 0.39, 0.35), (1.0 - smoothstep(0.3, 0.9, min(be.x, be.y))) * bn * 0.8);
    rough = 0.9;
  } else if (style == 0) wcol *= 1.0 + (fine - 0.5) * 0.14;
  else { float jd = min(min(fu, bw - fu), min(cz, FH - cz)); wcol *= 1.0 - (1.0 - smoothstep(0.8, 2.0 + aa, jd)) * 0.5 * close; wcol *= 1.0 + (fine - 0.5) * 0.12; }
  if (!base) {
  if (!ground && (style == 0 || style == 2)) wcol = mix(wcol, vec3(0.62, 0.60, 0.56), step(z0 - 12.0, cz) * step(cz, z0) * step(wc.x, hw + 8.0) * 0.8);
  if (!ground && style != 1) wcol = mix(wcol, C * 1.25 + 0.03, (1.0 - smoothstep(9.0, 9.0 + aa, cz)) * 0.6);
  wcol *= (1.0 - (1.0 - smoothstep(z0 - 90.0, z0, cz)) * step(wc.x, hw) * grime * 0.35) * (vPlace.z < 0.5 ? mix(0.72, 1.0, smoothstep(0.0, 260.0, z)) : 1.0) * (0.86 + grime * 0.28);
  if (ground) { // band for the name of the shop
    float band = step(272.0, cz) * step(cz, 328.0) * step(wc.x, hw);
    vec3 hue = 0.5 + 0.5 * cos(6.283 * (one(id + 3.0) + vec3(0.0, 0.33, 0.67)));
    hue = mix(vec3(dot(hue, vec3(0.333))), hue, 0.6);
    wcol = mix(mix(C * 0.55, vec3(0.10, 0.10, 0.11), 0.55), hue * 0.16 + 0.01, band);
    glow = hue * band * 0.03;
    rough = mix(rough, 0.4, band);
  }
  }
  vec3 edge = base ? vec3(0.045, 0.048, 0.055) : style == 0 ? vec3(0.72, 0.71, 0.68) : style == 2 ? vec3(0.09, 0.10, 0.10) : vec3(0.05, 0.055, 0.06);
  float g = win * (1.0 - frame), rim = smoothstep(7.0, 0.0, abs(d)) * close * (1.0 - g);
  vec3 c = mix(mix(wcol, edge, frame), inside * 0.45, g);
  glow += g * (inside * on * warm * (ground ? 1.3 : 0.9) + lamp * on * warm * 4.0) * close + g * on * warm * 0.16 * (1.0 - close);
  vec3 n = N + bend * (1.0 - win) + (U * sign(fu - mid) * rim2.x + vec3(0.0, 0.0, sign(cz - (z0 + z1) * 0.5) * rim2.y)) * rim * 0.5 * (style == 1 ? 0.3 : 1.0) + (U * (r2 - 0.5) + vec3(0.0, 0.0, r3 - 0.5)) * g * 0.014;
  // A window lies behind the wall: its upper and one side edge are in shadow.
  c *= 1.0 - 0.45 * g * (1.0 - smoothstep(0.0, 16.0, z1 - cz)) * close;
  oColor = vec4(haze(lit(vPos, normalize(n), c, mix(mix(rough, 0.4, frame), 0.07, g), metal * (1.0 - win), smoothstep(-4.0, 10.0, vPos.z) * 0.4 + 0.6) + glow, vPos), 1.0);
}`;

/** The glass of the windows that are open to look through: the sky in it, and what is left of a broken one. */
export const GLASS_FS = HEAD + LIGHT + `
uniform float uGlass;
uniform vec4 uBroken[16]; // where a shot went through
uniform int uBrokenCount;
in vec3 vPos;
flat in vec3 vNormal;
flat in vec4 vPlace, vSize, vColor;
flat in float vCut;
out vec4 oColor;
void main() {
  vec3 N = vNormal, v = normalize(uEye - vPos), r = reflect(-v, N);
  int style = int(vSize.z + 0.5);
  if (style == 4 || N.z > 0.5 || vCut > 0.5) discard;
  ${FRONT}
  if (open < 0.02) discard;
  float a = 0.07 + 0.75 * pow(1.0 - max(dot(N, v), 0.0), 4.0), shine = 0.0;
  for (int k = 0; k < uBrokenCount; ++k) {
    vec3 q = uBroken[k].xyz - vPlace.xyz;
    float along = dot(q, U) * 100.0 + W * 0.5;
    if (abs(dot(uBroken[k].xyz - vPos, N)) > 0.6 || floor(along / bw) != ci || floor(q.z * 100.0 / FH) != fl) continue;
    float left = 34.0 * pow(texture(uNoise, vec2(u, z) * 0.0045 + seed).g, 2.2) + 14.0 * abs(fract((u + z) / 23.0) - 0.5) - (d - fw); // pieces in the frame
    if (left < 0.0) discard;
    shine = smoothstep(1.6, 0.0, left) * 0.6;
  }
  vec2 bent = fract(sin(vec2(ci * 12.99 + fl * 78.2 + seed, ci * 39.35 + fl * 11.1 + seed * 3.0)) * 43758.5) - 0.5; // no pane hangs quite straight
  r = normalize(r + (U * bent.x + vec3(0.0, 0.0, bent.y)) * 0.12);
  vec3 c = mix(BOUNCE * 0.5, skyColor(r), smoothstep(-0.2, 0.3, r.z)) + SUN * 0.12 * pow(max(dot(r, uSun), 0.0), 260.0) * shade(vPos, N);
  oColor = vec4(haze(c + shine * SKY, vPos), clamp(a + shine, 0.0, 0.92) * open);
}`;

// ---- cars, trees, lamps, weapons: instances of the meshes in shapes.mjs -------------------------

export const PROP_VS = HEAD + `
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec4 aX;  // three axes, the place in w
layout(location = 3) in vec4 aY;
layout(location = 4) in vec4 aZ;
layout(location = 5) in vec4 aTint; // w: state, see below
layout(location = 6) in vec4 aMade; // colour and kind of surface
uniform mat4 uView;
out vec3 vPos, vNormal, vLocal, vMade;
flat out vec4 vTint;
flat out int vOf;
void main() {
  vPos = aX.xyz * aPos.x + aY.xyz * aPos.y + aZ.xyz * aPos.z + vec3(aX.w, aY.w, aZ.w);
  vNormal = aX.xyz * aNormal.x / dot(aX.xyz, aX.xyz) + aY.xyz * aNormal.y / dot(aY.xyz, aY.xyz) + aZ.xyz * aNormal.z / dot(aZ.xyz, aZ.xyz); // mountains are not as wide as they are high
  vLocal = aPos; vMade = aMade.rgb; vOf = int(aMade.w + 0.5); vTint = aTint;
  gl_Position = uView * vec4(vPos, 1.0);
}`;
export const PROP_FS = HEAD + LIGHT + `
/** What polished paint and the windows of cars reflect: the road, houses around and the sky above them. */
vec3 street(vec3 r) {
  float az = atan(r.y, r.x) * 1.9, k = texture(uNoise, vec2(floor(az * 2.3) * 0.137, 0.3)).g, top = 0.10 + 0.34 * k, day = 1.0 - max(uNight, uWeather.w) * 0.8;
  vec3 wall = mix(vec3(0.21, 0.19, 0.17), vec3(0.40, 0.33, 0.26), fract(k * 7.3)) * (SKY * 0.7 + SUN * 0.16) * (0.55 + 0.45 * step(0.42, fract(r.z * 21.0)));
  vec3 high = mix(wall, skyColor(r), smoothstep(top - 0.015, top + 0.015, r.z));
  return mix(BOUNCE * 0.55, high, smoothstep(-0.03, 0.03, r.z)) * mix(0.6, 1.0, day);
}
in vec3 vPos, vNormal, vLocal, vMade;
flat in vec4 vTint; // w of a car: 1 brake, 2 and 4 the two lights of the police, 8 police paint; of a traffic light: 0 red, 1 yellow, 2 green
flat in int vOf;
uniform float uClear; // what hangs on a wall right before the camera is not in the way of the picture
out vec4 oColor;
void main() {
  if (uClear > 0.0 && distance(vPos, uEye) < uClear * (0.5 + 0.5 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))))) discard;
  vec3 n = normalize(vNormal), c = vMade, glow = vec3(0.0);
  float rough = 0.75, metal = 0.0, open = insideMaze(vPos.xy) ? mix(0.6, 1.0, smoothstep(0.0, 3.0, vPos.z)) : mix(0.72, 1.0, smoothstep(0.0, 1.2, vPos.z));
  int state = int(vTint.w + 0.5);
  if (vOf == 1) {
    rough = 0.38; metal = 0.6;
    if ((state & 8) == 8) { c = vTint.rgb * clamp(dot(vMade, vec3(1.0)) * 1.6 + 0.35, 0.0, 1.0); metal = 0.8; rough = 0.3; } // a weapon in a colour
    if ((state & 16) == 16) { float k = texture(uNoise, vec2(vLocal.x * 1.7 + vLocal.y, vLocal.z * 2.3)).r; c = vec3(0.03, 0.028, 0.027); glow = vTint.rgb * 3.2 * smoothstep(0.045, 0.012, abs(k - 0.5)); }
  }
  else if (vOf == 2) { rough = 0.05; n = normalize(n + 0.01 * (texture(uNoise, vLocal.xy).rgb - 0.5)); }
  else if (vOf == 3) glow = vMade * 1.6;
  else if (vOf == 4) { // leaves
    float f = texture(uNoise, vLocal.xy * 0.55 + vLocal.z * 0.31).g, g = texture(uNoise, vLocal.yz * 0.8 + vLocal.x * 0.37).g;
    float far = length(uEye - vPos), near = 1.0 - smoothstep(14.0, 34.0, far), leaf = 0.5, gap = 1.0;
    if (near > 0.0) { // single leaves: cells on the surface, each turned its own way, with dark gaps between them and a ragged outline
      vec3 m = abs(n);
      vec2 q = (m.z > m.x && m.z > m.y ? vPos.xy : m.x > m.y ? vPos.yz : vPos.xz) * 10.5, cell = floor(q), who = cell;
      float a = 9.0, b = 9.0;
      for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) {
        vec2 k = cell + vec2(i, j), h = fract(sin(vec2(dot(k, vec2(127.1, 311.7)), dot(k, vec2(269.5, 183.3)))) * 43758.5), d = k + 0.15 + 0.7 * h - q;
        float turn = h.x * 6.28; d = vec2(d.x * cos(turn) - d.y * sin(turn), d.x * sin(turn) + d.y * cos(turn)) * vec2(0.8, 1.35);
        float l = dot(d, d);
        if (l < a) { b = a; a = l; who = k; } else if (l < b) b = l;
      }
      vec3 h = fract(sin(vec3(dot(who, vec2(12.99, 78.23)), dot(who, vec2(39.35, 11.14)), dot(who, vec2(73.16, 52.24)))) * 43758.5);
      if (abs(dot(n, normalize(uEye - vPos))) < 0.10 + 0.34 * near * (0.35 + 0.65 * h.x) * step(0.35, sqrt(a) + 0.4 * h.y) && far > 1.2) discard;
      leaf = mix(0.5, h.z, near); gap = mix(1.0, smoothstep(0.0, 0.22, sqrt(b) - sqrt(a)), near * 0.75);
      n = normalize(n + (h - 0.5) * 1.15 * near);
    }
    c *= vTint.rgb * (0.45 + 1.15 * f * g + 0.35 * f) * (0.80 + 0.40 * leaf) * (0.55 + 0.45 * gap);
    c.r *= 0.92 + 0.22 * leaf; // some are a little yellow
    n = normalize(n + (vec3(f, g, f + g - 0.5) - 0.5) * mix(1.3, 0.6, near));
    c *= 1.0 + 0.5 * pow(max(dot(normalize(vPos - uEye), uSun), 0.0), 3.0);
    c = mix(c, vec3(0.78, 0.81, 0.86), uWeather.y * 0.85 * smoothstep(0.25, 0.75, normalize(vNormal).z + (f - 0.5) * 0.5));
    rough = 0.9;
  } else if (vOf == 5 || vOf == 15) { c *= 0.65 + 0.7 * texture(uNoise, vec2(vLocal.x * 3.0 + vLocal.y * 3.0, vLocal.z * 0.6)).g; rough = 0.8; }
  else if (vOf == 6) { // paint of a car
    c = vTint.rgb; rough = 0.24;
    float w = abs(vLocal.y), seam = 0.0;
    if (state >= 8) { // the doors of a police car are dark, with a blue line
      if (w > 0.7 && vLocal.x > -0.95 && vLocal.x < 0.72 && vLocal.z > 0.3) c = vec3(0.01, 0.03, 0.13);
      if (w > 0.7 && abs(vLocal.z - 0.80) < 0.035) c = vec3(0.02, 0.16, 0.75);
    }
    if (w > 0.75 && vLocal.z > 0.32 && vLocal.z < 0.98) seam = max(1.0 - smoothstep(0.004, 0.012, abs(vLocal.x - 0.72)), max(1.0 - smoothstep(0.004, 0.012, abs(vLocal.x + 0.16)), 1.0 - smoothstep(0.004, 0.012, abs(vLocal.x + 0.95))));
    if (w < 0.72 && vLocal.z > 0.7 && vLocal.x > 0.9) seam = 1.0 - smoothstep(0.004, 0.012, abs(w - 0.66));
    c *= 1.0 - 0.75 * seam;
    c *= 1.0 - 0.25 * smoothstep(0.62, 0.3, vLocal.z);
    c *= 0.62 + 0.5 * max(dot(n, normalize(uEye - vPos)), 0.0); // lacquer over the colour: darker at the edges
  } else if (vOf == 18) { // the paint of trucks and motorcycles
    c = vTint.rgb; rough = 0.26;
    if (state >= 8) { if (vLocal.z < 1.02) c = vec3(0.01, 0.03, 0.13); if (abs(vLocal.z - 1.10) < 0.05) c = vec3(0.02, 0.16, 0.75); } // the police where there is no air
    c *= 0.62 + 0.5 * max(dot(n, normalize(uEye - vPos)), 0.0);
  } else if (vOf == 7) c *= vTint.rgb;
  else if (vOf == 8) { // a lamp behind ribbed glass
    float rib = 0.5 + 0.5 * sin(vLocal.y * 330.0), dark = max(uNight, uWeather.w);
    c = vMade * (0.35 + 0.25 * rib); rough = 0.08; glow = vMade * mix(0.12 + 0.16 * rib, 3.2, dark);
  }
  else if (vOf == 9) { rough = 0.15; glow = (state & 1) == 1 ? vec3(5.0, 0.12, 0.05) : vec3(0.16, 0.0, 0.0); }
  else if (vOf == 10) { rough = 0.1; if ((state & 2) == 2) glow = vec3(9.0, 0.2, 0.1); }
  else if (vOf == 11) { rough = 0.1; if ((state & 4) == 4) glow = vec3(0.15, 0.6, 11.0); }
  else if (vOf >= 12 && vOf <= 14) { bool lit_ = state == vOf - 12; glow = lit_ ? vMade * 4.5 : vec3(0.0); c = vMade * 0.12; rough = 0.2; }
  else if (vOf == 16) { rough = 0.18; metal = 0.95; }
  vec3 seen = lit(vPos, n, c, rough, metal, open);
  if (vOf == 6 || vOf == 18 || vOf == 2 || vOf == 8) {
    vec3 v = normalize(uEye - vPos), r = reflect(-v, n);
    seen += (0.05 + 0.75 * pow(1.0 - max(dot(n, v), 0.0), 4.0)) * street(r) * open;
  }
  oColor = vec4(haze(seen + glow, vPos), 1.0);
  if (vOf == 17) { // the glass of a helmet, with a breath of gold: the face behind it, the sky and the sun on it
    vec3 v = normalize(uEye - vPos), r = reflect(-v, n);
    float edge = pow(1.0 - max(dot(n, v), 0.0), 3.0), sun = pow(max(dot(r, uSun), 0.0), 500.0) * shade(vPos, n);
    oColor = vec4(street(r) * 0.8 + vec3(0.30, 0.19, 0.05) * (SKY + SUN * 0.15) * 0.5 + SUN * sun * 9.0, clamp(0.12 + 0.62 * edge + sun * 2.0, 0.0, 1.0));
  }
}`;

// ---- people and machines: bodies bent by a skeleton ---------------------------------------------

const BONES = `
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aMore;
layout(location = 3) in uvec4 aBones;
layout(location = 4) in vec4 aWeights;
uniform mat4 uView;
uniform highp sampler2D uBones; // a row for each body: three texels for each bone, then the colours
uniform int uFirst;
/** A space suit is thicker than the clothes below it, but the head stays as it is. */
vec3 thick(vec3 p, vec3 n, int row) { return p + n * vec3(1.0, 1.0, step(0.05, p.z)) * texelFetch(uBones, ivec2(47, row), 0).w * smoothstep(1.52, 1.46, p.z); }
mat3x4 bone(uint b, int row) { int k = int(b) * 3; return mat3x4(texelFetch(uBones, ivec2(k, row), 0), texelFetch(uBones, ivec2(k + 1, row), 0), texelFetch(uBones, ivec2(k + 2, row), 0)); }
`;
export const BODY_VS = HEAD + BONES + `
uniform int uKind;
/** A head pulled into its own shape, and by what it shows (rows from faces.mjs). q: from the point between the eyes, x ahead, y to the side, z up. */
vec3 shaped(vec3 p, int row) {
  vec4 A = texelFetch(uBones, ivec2(51, row), 0), B = texelFetch(uBones, ivec2(52, row), 0), C = texelFetch(uBones, ivec2(53, row), 0), L = texelFetch(uBones, ivec2(55, row), 0), Z = texelFetch(uBones, ivec2(57, row), 0);
  vec3 q = p - vec3(0.012, 0.0, 1.648);
  float y = abs(q.y), s = sign(q.y), front = smoothstep(0.0, 0.05, q.x), z = q.z;
  // The jaw, the chin and the cheeks.
  q.y *= 1.0 + C.x * 0.13 * smoothstep(-0.015, -0.06, z) * smoothstep(-0.15, -0.11, z);
  float chin = exp(-(z + 0.098) * (z + 0.098) / 0.0004 - y * y / 0.0010) * front;
  q.x += C.y * 0.0075 * chin;
  vec2 k = vec2(y - 0.046, z + 0.020); float cheek = exp(-dot(k, k) / 0.00055) * front;
  q.y += s * C.z * 0.0042 * cheek; q.x += C.z * 0.0030 * cheek;
  k = vec2(y - 0.046, z + 0.052); q.y -= s * Z.x * 0.0085 * exp(-dot(k, k) / 0.00045) * front; // hollow
  // The nose.
  float nose = exp(-y * y / 0.00022) * smoothstep(0.030, 0.012, z) * smoothstep(-0.040, -0.026, z) * smoothstep(0.070, 0.090, q.x), tip = smoothstep(0.022, -0.016, z);
  q.x += B.x * 0.0095 * nose * tip; q.z -= B.x * 0.0030 * nose * tip;
  q.y *= 1.0 + B.y * 0.42 * exp(-(z + 0.020) * (z + 0.020) / 0.00020) * smoothstep(0.026, 0.012, y) * smoothstep(0.074, 0.088, p.x - 0.012);
  // Eyes further apart, a heavier brow, fuller lips.
  q.y += s * A.y * 0.0030 * exp(-(z - 0.010) * (z - 0.010) / 0.0005) * smoothstep(0.006, 0.022, y) * smoothstep(0.062, 0.045, y) * front;
  q.x += (A.w * 0.0028 - 0.001) * exp(-(z - 0.030) * (z - 0.030) / 0.0001) * smoothstep(0.060, 0.040, y) * front;
  q.x += B.w * 0.0034 * exp(-(z + 0.051) * (z + 0.051) / 0.00012 - y * y / 0.0005) * front;
  // The mouth opens, a smile lifts the cheeks.
  float falls = smoothstep(-0.047, -0.059, z) * smoothstep(-0.150, -0.112, z) * smoothstep(-0.02, 0.05, p.x - 0.012);
  q.z -= L.y * 0.0165 * falls; q.x -= L.y * 0.0045 * falls;
  k = vec2(y - 0.036, z + 0.030); q.z += max(0.0, L.x) * 0.0030 * exp(-dot(k, k) / 0.0004) * front; q.x += max(0.0, L.x) * 0.0024 * exp(-dot(k, k) / 0.0004) * front;
  // How long the face is.
  float below = clamp(0.012 - z, 0.0, 0.11);
  q.z -= C.w * 0.075 * below * smoothstep(-0.165, -0.115, z) * smoothstep(-0.05, 0.0, p.x);
  return q + vec3(0.012, 0.0, 1.648);
}
out vec3 vPos, vNormal, vRest, vRestNormal;
out vec2 vMore;
flat out int vRow;
void main() {
  vRow = uFirst + gl_InstanceID;
  mat3x4 m = bone(aBones.x, vRow) * aWeights.x + bone(aBones.y, vRow) * aWeights.y;
  vPos = vec4(uKind == 2 ? shaped(aPos, vRow) : thick(aPos, aNormal, vRow), 1.0) * m;
  vNormal = vec4(aNormal, 0.0) * m;
  vRest = aPos; vRestNormal = aNormal; vMore = aMore;
  gl_Position = uView * vec4(vPos, 1.0);
}`;
export const SHADOW_BODY_VS = HEAD + BONES + `
void main() {
  int row = uFirst + gl_InstanceID;
  gl_Position = uView * vec4(vec4(thick(aPos, aNormal, row), 1.0) * (bone(aBones.x, row) * aWeights.x + bone(aBones.y, row) * aWeights.y), 1.0);
}`;
export const BODY_FS = HEAD + LIGHT + `
in vec3 vPos, vNormal, vRest, vRestNormal;
in vec2 vMore;
flat in int vRow;
uniform highp sampler2D uBones;
uniform int uKind; // 0 body of a person, 1 machine, 2 head of a person, 3 head of a machine
uniform float uTime;
out vec4 oColor;
vec3 unpacked(float v) { v = floor(v - 0.5); vec3 c = vec3(floor(v / 65536.0), mod(floor(v / 256.0), 256.0), mod(v, 256.0)) / 255.0; return c * c; }
vec4 tone(int k) { return texelFetch(uBones, ivec2(45 + k, vRow), 0); }
float band(float v, float at, float w) { float f = fwidth(v); return 1.0 - smoothstep(w - f * 0.5, w + f, abs(v - at)); }
/** Folds in the clothes, in metres: where a sleeve or a leg bends, above the hems, and from the armpits down. past: from the wrist up the arm. */
float folds(vec3 p, float y, bool arm, float past) {
  float a = texture(uNoise, vec2(p.y * 1.7 + p.x * 2.3, p.z * 1.1)).r - 0.5, b = texture(uNoise, vec2(p.x * 1.9 - p.y * 1.3, p.z * 1.7) + 0.37).r, q = a * 0.07, h = 0.0;
  if (arm) {
    float e = past + 0.27;
    h = 0.0060 * abs(sin((past + p.x * 0.55 + q) * 62.0)) * exp(-e * e * 170.0) + 0.0048 * abs(sin((past - p.x * 0.45 + q) * 80.0)) * smoothstep(-0.17, -0.05, past);
    h += 0.0045 * abs(sin((past - p.x * 0.9 + q) * 40.0)) * exp(-(past + 0.47) * (past + 0.47) * 220.0);
  } else if (p.z > 0.918) {
    float w = (p.z - 1.03) / 0.065, s = (p.z - 1.26) / 0.11;
    h = 0.0062 * abs(sin((p.z + q + p.y * 0.16) * 52.0)) * exp(-w * w) + 0.0050 * abs(sin((p.z * 0.55 + y * 0.85 + q) * 46.0)) * smoothstep(0.03, 0.14, y) * exp(-s * s);
  } else {
    float k = (p.z - 0.50) / 0.085; vec2 c = vec2(y, p.z - 0.875);
    h = 0.0062 * abs(sin((p.z + p.x * 0.5 + q) * 54.0)) * exp(-k * k) * (p.x < 0.0 ? 1.0 : 0.6) + 0.0070 * abs(sin((p.z + p.x * 0.25 + q) * 58.0)) * smoothstep(0.27, 0.13, p.z);
    h += 0.0050 * abs(sin((atan(c.y, c.x + 0.02) + a * 1.4) * 5.0)) * exp(-dot(c, c) * 75.0);
  }
  return h * (arm || p.z > 0.918 ? 1.4 : 1.9) * (0.35 + 1.3 * b) + 0.005 * a;
}
/** Turns the normal as if the surface had this height, whatever pose the body is in. */
vec3 raised(vec3 n, float h) {
  vec3 a = dFdx(vPos), b = dFdy(vPos), u = cross(b, n), v = cross(n, a);
  float d = dot(a, u);
  vec3 w = abs(d) * n - sign(d) * clamp(dFdx(h), -0.006, 0.006) * u - sign(d) * clamp(dFdy(h), -0.006, 0.006) * v;
  return dot(w, n) > 1e-12 ? normalize(w) : n;
}
void main() {
  vec3 n = normalize(vNormal), p = vRest, r = normalize(vRestNormal), c, glow = vec3(0.0);
  float rough = 0.85, metal = 0.0, y = abs(p.y), side = sign(p.y), open = vMore.y * (insideMaze(vPos.xy) ? mix(0.55, 1.0, smoothstep(0.0, 3.0, vPos.z)) : 1.0);
  vec4 A = tone(0), B = tone(1), D = tone(2), E = tone(3);
  if (uKind == 0) {
    int wears = int(A.w + 0.5); // 1 open jacket, 2 police, 4 the player
    bool arm = p.z > 0.8 && y > 0.175 + max(0.0, 1.43 - p.z) * 0.16;
    float cloth = 1.0, up = dot(p - vec3(0.022, side * 0.532, 0.997), normalize(vec3(0.022, side * 0.167, -0.1985)));
    c = A.rgb;
    if (arm) {
      vec3 wrist = vec3(0.022, side * 0.532, 0.997), way = normalize(wrist - vec3(0.0, side * 0.365, 1.1955));
      float past = dot(p - wrist, way);
      if (past > ((wears & 8) == 8 ? -0.375 : -0.012)) { c = E.rgb; cloth = 0.0; } else if (past > ((wears & 8) == 8 ? -0.39 : -0.034)) c *= 0.72;
      if ((wears & 2) == 2 && abs(past + 0.34) < 0.03 && r.z > 0.0) c = vec3(0.75, 0.6, 0.15); // badge on the sleeve
    } else if (p.z > 1.478) { c = E.rgb; cloth = 0.0; }
    else if (p.z > 0.918) {
      float gap = 0.030 + 0.034 * smoothstep(1.0, 1.42, p.z);
      if ((wears & 1) == 1 && p.x > 0.02) { // white shirt below an open jacket
        if (y < gap) { c = vec3(0.74, 0.72, 0.68); if (p.z > 1.405 + y * 0.9) { c = E.rgb; cloth = 0.0; } else c *= 1.0 - 0.35 * band(p.y, 0.0, 0.0015); }
        else c *= 1.0 - 0.45 * band(y, gap + 0.004, 0.004) - 0.18 * band(y, gap + 0.030 - max(0.0, p.z - 1.28) * 0.1, 0.0012) * step(1.2, p.z);
      } else if ((wears & 16) == 16 && p.x > 0.02) { // a suit: lapels, shirt and tie above the button
        float v = max(0.0, p.z - 1.17) * 0.24, lapel = v + 0.030 * smoothstep(1.17, 1.24, p.z) * smoothstep(1.46, 1.40, p.z);
        if (p.z > 1.17 && y < v) { c = y < 0.013 + 0.012 * smoothstep(1.40, 1.20, p.z) ? vec3(0.10, 0.012, 0.016) : vec3(0.74, 0.72, 0.68); if (p.z > 1.435 + y * 0.5) { c = E.rgb; cloth = 0.0; } }
        else { c *= 1.0 - 0.45 * band(y, v, 0.003) - 0.4 * band(y, lapel, 0.0015) * step(1.18, p.z); if (p.z < 1.17) c *= 1.0 - 0.5 * band(p.y, 0.0, 0.0018); if (length(vec2(p.y - 0.012, p.z - 1.13)) < 0.008) c = vec3(0.02); }
      } else if (p.x > 0.02) { if (p.z > 1.435 + y * 0.5) { c = E.rgb; cloth = 0.0; } else c *= 1.0 - 0.3 * band(p.y, 0.0, 0.0018); }
      if (p.z < 0.945) c *= 0.75;
      if ((wears & 1) == 1) c *= 1.0 - 0.3 * band(p.z, 1.0, 0.0015) * step(0.02, p.x) * step(0.06, y) * step(y, 0.125); // pockets
      if ((wears & 2) == 2) {
        if (p.z < 0.975) { c = vec3(0.012); if (p.x > 0.05 && y < 0.025) { c = vec3(0.55, 0.5, 0.4); metal = 0.8; } }
        if (p.x > 0.03 && length(vec2(p.y + 0.075, p.z - 1.31)) < 0.021) { c = vec3(0.8, 0.62, 0.18); metal = 0.8; rough = 0.3; cloth = 0.0; }
      }
    } else if (p.z < 0.092 && (p.x > 0.03 || p.z < 0.08)) { c = p.z < 0.022 ? vec3(0.5, 0.48, 0.45) : (wears & 4) == 4 ? vec3(0.55, 0.53, 0.5) : vec3(0.035, 0.03, 0.028); rough = 0.55; cloth = 0.4; }
    else {
      c = B.rgb;
      if (p.z > 0.893) c = vec3(0.04, 0.024, 0.014);
      if ((wears & 4) == 4) c = mix(c, vec3(dot(c, vec3(0.3, 0.5, 0.2))) * 1.5 + c * 0.5, 0.18 + 0.5 * smoothstep(-0.02, 0.07, abs(p.x)) * smoothstep(0.26, 0.0, abs(p.z - 0.66)) * texture(uNoise, p.yz * 2.0).r); // worn jeans: paler on the thighs
      vec3 yarn = (wears & 4) == 4 ? c * 1.6 + vec3(0.10, 0.045, 0.01) : c * 0.6; // jeans are sewn with a light thread
      float sewn = band(p.x, 0.0, 0.0016) * step(0.6, abs(r.y));
      if (p.z > 0.70 && p.z < 0.893) {
        if (p.x > 0.0) sewn = max(sewn, max(band(length(vec2(y - 0.150, p.z - 0.900)), 0.078, 0.0014), band(p.y, 0.010, 0.0014) * step(0.80, p.z)));
        else { vec2 k = abs(vec2(y - 0.080, p.z - 0.800 + 0.10 * abs(y - 0.080))) - vec2(0.040, 0.048); sewn = max(sewn, band(max(k.x, k.y), 0.0, 0.0014)); }
      }
      if (p.z < 0.125) sewn = max(sewn, band(p.z, 0.112, 0.0014));
      c = mix(c, yarn, 0.55 * sewn);
    }
    if (cloth > 0.9 && p.z > 0.918) {
      float joint = y - (0.175 + max(0.0, 1.43 - p.z) * 0.16);
      c *= 1.0 - 0.4 * band(joint, 0.0, 0.0018) * step(1.16, p.z) - 0.25 * (arm ? 0.0 : band(p.x, 0.0, 0.0015) * step(0.7, abs(r.y)));
      if ((wears & 19) == 0) { // sweaters have ribs at the hem and at the cuffs
        float rib = arm ? smoothstep(-0.070, -0.066, up) : smoothstep(0.985, 0.980, p.z), t = (arm ? p.x : p.y) * 520.0;
        c *= 1.0 - rib * (0.10 + 0.22 * smoothstep(1.6, 0.8, fwidth(t)) * (0.5 + 0.5 * sin(t)));
      }
    }
    if ((wears & 4) == 4) { // own gloves and shoes
      if (B.w > 0.5 && arm && dot(p - vec3(0.022, side * 0.532, 0.997), normalize(vec3(0.022, side * 0.167, -0.1985))) > -0.012) { c = unpacked(B.w); cloth = 0.3; }
      if (tone(5).y > 0.5 && p.z < 0.092 && p.z > 0.022 && (p.x > 0.03 || p.z < 0.08)) c = unpacked(tone(5).y);
    }
    if ((wears & 32) == 32) { // a space suit: joints of grey bellows, rings of steel, stripes in the own colour
      vec4 T = tone(4);
      float bellows = arm ? smoothstep(0.058, 0.052, abs(up + 0.275)) : p.z < 0.9 ? smoothstep(0.080, 0.074, abs(p.z - 0.505)) : 0.0, ribs = 0.5 + 0.5 * sin((arm ? up : p.z) * 330.0);
      c = arm || p.z > 0.9 ? A.rgb : B.rgb; cloth = 1.0; rough = 0.8;
      c = mix(c, vec3(0.20, 0.205, 0.22) * (0.65 + 0.5 * ribs), bellows);
      float ring = arm ? band(up, -0.045, 0.011) : p.z < 0.9 ? band(p.z, 0.205, 0.012) : 0.0, stripe = arm ? band(up, -0.40, 0.016) + band(up, -0.365, 0.004) : p.z < 0.9 ? band(p.z, 0.735, 0.017) + band(p.z, 0.70, 0.004) : 0.0;
      c = mix(c, T.rgb, min(stripe, 1.0));
      if (arm && up > -0.034) { c = vec3(0.17, 0.175, 0.19); cloth = 0.5; } // gloves
      if (!arm && p.z < 0.193) { c = p.z < 0.030 ? vec3(0.05) : vec3(0.25, 0.255, 0.27); cloth = 0.5; } // boots
      if (ring > 0.5) { c = vec3(0.45, 0.46, 0.49); metal = 0.8; rough = 0.3; cloth = 0.0; }
      if (!arm && p.z > 0.93) c *= 1.0 - 0.45 * band(p.y, 0.0, 0.0025) * step(0.02, p.x) - 0.35 * band(p.z, 1.36, 0.0022);
      if (p.z > 1.478) c = vec3(0.10);
    }
    int piping = (wears & 4) == 4 ? int(tone(5).x + 0.5) : 0;
    if (piping > 0) { // earned clothes: bands around chest and arms, or lines along the edges and the trousers
      vec4 T = tone(4); float line_ = 0.0, down = arm ? dot(p - vec3(0.022, side * 0.532, 0.997), normalize(vec3(0.022, side * 0.167, -0.1985))) : 0.0;
      if (p.z < 0.88 && p.z > 0.12 && y > 0.06) line_ = band(p.x, 0.0, 0.0075) * step(0.6, abs(r.y)) * step(0.0, r.y * side);
      else if (cloth < 0.5) line_ = 0.0;
      else if (piping == 1) line_ = arm ? max(band(down, -0.375, 0.010), band(down, -0.345, 0.005)) : p.z > 0.95 ? max(band(p.z, 1.27, 0.010), band(p.z, 1.24, 0.005)) : 0.0;
      else if (arm) line_ = band(down, -0.040, 0.005);
      else if (p.x > 0.02 && p.z > 0.95) line_ = (wears & 16) == 16 ? band(y, max(0.0, p.z - 1.17) * 0.24 + 0.030 * smoothstep(1.17, 1.24, p.z) * smoothstep(1.46, 1.40, p.z) + 0.003, 0.0035) * step(1.18, p.z) : band(y, 0.036 + 0.034 * smoothstep(1.0, 1.42, p.z), 0.0045);
      c = mix(c, T.rgb, line_); glow = T.rgb * T.w * line_; if (line_ > 0.5) rough = 0.4;
    }
    // Outside of every branch, because the slope of the folds needs the dots beside this one.
    float h = folds(p, y, arm, up);
    vec3 bent = raised(n, h * (1.0 - smoothstep(9.0, 26.0, length(uEye - vPos))));
    if (cloth > 0.0) {
      float f = texture(uNoise, vec2(p.y * 3.1 + p.x * 2.0, p.z * 1.6)).r, w = texture(uNoise, p.yz * 22.0).g;
      c *= (0.80 + 0.14 * f + 0.14 * w) * mix(1.0, 0.84 + 36.0 * h, cloth); // less light reaches the bottom of a fold
      n = normalize(mix(n, bent, cloth));
      c *= 1.0 + 0.5 * pow(1.0 - clamp(dot(n, normalize(uEye - vPos)), 0.0, 1.0), 3.0); // the fluff at the edge catches light
    } else rough = 0.5;
  } else if (uKind == 2) {
    vec4 SA = tone(6), SB = tone(7), SC = tone(8), MA = tone(9), MB = tone(10), AG = tone(11), ZO = tone(12); // the shape, the look, the years and marks, a sleeper
    bool sleeps = E.w > 0.5;
    float marks = AG.y, bald = step(127.5, marks); marks -= 128.0 * bald; float lady = step(63.5, marks); marks -= 64.0 * lady; float mark = floor(marks / 8.0 + 0.01), beard = marks - 8.0 * mark, own = AG.w;
    const vec3 H = vec3(0.012, 0.0, 1.648);
    vec3 q = p - H;
    float fine = min(length(uEye - vPos) * 0.0012, 0.004); // about one dot
    if (vMore.x > 0.0) {
      c = D.rgb;
      float s = texture(uNoise, vec2(atan(p.y, q.x + 0.02) * 2.6 + q.z * 2.0, q.z * 0.9)).g;
      c *= 0.55 + 0.9 * s;
      n = normalize(n + (s - 0.5) * 0.4);
      rough = mix(0.42, 0.95, smoothstep(-0.15, -0.55, vRestNormal.z)); // no glint on the lower edge
    } else {
      c = E.rgb; rough = 0.48;
      vec3 bare = c;
      vec2 e = vec2(y - 0.031, q.z - 0.008);
      float grain = texture(uNoise, vec2(q.y * 9.0 + q.x * 4.0, q.z * 9.0) + own).r, pores = texture(uNoise, vec2(q.y * 47.0, q.z * 47.0 + q.x * 30.0)).g;
      c *= 0.94 + 0.12 * grain + 0.05 * (pores - 0.5);
      vec2 b = vec2(y - 0.040, q.z + 0.022);
      float red = exp(-dot(b, b) * 2600.0) * (mark > 3.5 ? 1.0 : 0.6) + 0.35 * exp(-(q.y * q.y + (q.z + 0.020) * (q.z + 0.020)) * 5200.0);
      // The scalp below the hair has its colour, so that the edge of the hair is soft; a shaved head only has a shadow of it.
      { float line = q.x * 0.95 - 0.056 - q.z * 0.22, low = -0.004 + q.x * 0.75 - q.z, in_ = q.x > -0.02 ? max(min(line, 0.062 - q.z), low) : -0.072 - q.z, away = q.x > 0.02 && q.z < 0.052 ? 0.058 - y : -1.0;
        c = mix(c, D.rgb * (0.7 + 0.5 * pores), smoothstep(0.0045, -0.0030, max(in_, away) + (pores - 0.5) * 0.006) * (bald > 0.5 ? 0.22 : 0.92)); }
      float ahead = smoothstep(0.012, 0.048, q.x);
      if (!sleeps) c = mix(c, c * (mark > 3.5 ? vec3(1.09, 0.76, 0.75) : vec3(1.05, 0.83, 0.78)), min(red, 1.0) * ahead);
      else c *= 1.0 - 0.62 * exp(-dot(e, e) * 3800.0) * ahead; // hollow eyes
      if (q.x > 0.03) {
        float old = AG.x, f = fine, px = 1.0 - smoothstep(0.0010, 0.0030, fine); // fine lines only close by
        // Freckles, a mole, an old scar.
        if (mark > 0.5 && mark < 1.5) {
          vec2 g = vec2(q.y, q.z) * 310.0, i = floor(g), h = fract(sin(vec2(dot(i, vec2(127.1, 311.7)), dot(i, vec2(269.5, 183.3))) + own * 40.0) * 43758.5453), at = fract(g) - 0.3 - 0.4 * h;
          c *= 1.0 - 0.34 * smoothstep(0.30, 0.12, length(at)) * step(0.35, fract(h.x * 7.0 + h.y * 3.0)) * exp(-dot(vec2(y - 0.026, q.z + 0.016), vec2(y - 0.026, q.z + 0.016)) * 1300.0) * px * ahead;
        }
        else if (mark > 1.5 && mark < 2.5) c *= 1.0 - 0.75 * smoothstep(0.0022 + f, 0.0012, length(vec2(q.y - (own > 0.5 ? 0.026 : -0.030), q.z + 0.036 - own * 0.012)));
        else if (mark > 2.5 && mark < 3.5) { float at = (q.y * (own > 0.5 ? 1.0 : -1.0) - 0.040) + (q.z + 0.012) * 0.45; c = mix(c, bare * vec3(1.22, 0.94, 0.90), smoothstep(0.0022 + f, 0.0006, abs(at)) * smoothstep(0.026, 0.016, abs(q.z + 0.012)) * 0.8); }
        // Lines of the years, and those that a face makes.
        float brow_ = max(0.0, MA.x) * 0.9, lines = 0.0;
        for (int n = 0; n < 3; ++n) lines += smoothstep(0.0016 + f, 0.0003, abs(q.z - 0.046 - float(n) * 0.0085 - q.y * q.y * 2.0 + 0.0012 * sin(q.y * 150.0 + float(n) * 2.0))) * smoothstep(0.045, 0.026, y);
        lines *= max(old * 0.75, brow_);
        lines += smoothstep(0.0015 + f, 0.0003, abs(y - 0.0065)) * smoothstep(0.019, 0.024, q.z) * smoothstep(0.043, 0.035, q.z) * max(max(0.0, MA.y), old * 0.4);
        vec2 fold = vec2(y - 0.0205 - (-0.030 - q.z) * 0.42 - max(0.0, MB.x) * 0.003, q.z + 0.041);
        lines += smoothstep(0.0022 + f, 0.0003, abs(fold.x)) * smoothstep(0.020, 0.010, abs(fold.y)) * max(max(old * 0.9, max(0.0, MB.x) * 0.55), MA.w * 0.5);
        lines += smoothstep(0.0012 + f, 0.0002, abs(fract((q.z - 0.004 + (y - 0.05) * 0.5) * 130.0) - 0.5) / 130.0) * smoothstep(0.047, 0.052, y) * smoothstep(0.066, 0.058, y) * smoothstep(0.018, 0.006, abs(q.z - 0.006)) * max(old, MA.w) * 0.8;
        c *= 1.0 - 0.34 * min(lines, 1.0) * mix(0.45, 1.0, px);
        // Bags below the eyes.
        float bag = smoothstep(0.0055, 0.0010, abs(length(vec2(e.x, (e.y + 0.001) * 1.15)) - 0.0165)) * step(e.y, -0.004) * smoothstep(0.018, 0.010, abs(e.x));
        c = mix(c, c * vec3(0.72, 0.62, 0.66), bag * clamp(max(old - 0.25, 0.75 - MA.z), 0.0, 1.0) * 0.8);
      }
      if (q.x > 0.045) {
        float f = fine, side_ = q.y < 0.0 ? -1.0 : 1.0, size = 1.0 + 0.17 * SA.x;
        // ---- eyes ----
        e.y -= e.x * SA.z * 0.17; e /= size;
        float gone = sleeps && ZO.z * side_ > 0.5 ? 1.0 : 0.0, wide = gone > 0.5 ? 0.35 : MA.z;
        float arch = 1.0 - e.x * e.x / 0.000289, up = 0.0068 * arch * min(wide, 1.45) * (1.0 - 0.42 * max(0.0, MA.y) * smoothstep(0.012, -0.012, e.x) - 0.35 * max(0.0, -MA.y) * smoothstep(-0.008, 0.014, e.x)), low = -0.0058 * arch * min(wide * 1.4, 1.1) * (1.0 - 0.7 * MA.w);
        if (arch > 0.0 && e.y < 0.016) {
          vec2 look = e * vec2(1.0, 1.0); float spot = length(look), pupil = wide > 1.2 ? 0.0021 : 0.0029;
          float eye_ = smoothstep(up + f, up - f, e.y) * smoothstep(low - f, low + f, e.y) * step(0.02, wide);
          vec3 iris = AG.z > 4.5 ? vec3(0.24, 0.13, 0.04) : AG.z > 3.5 ? vec3(0.20, 0.24, 0.27) : AG.z > 2.5 ? vec3(0.09, 0.17, 0.08) : AG.z > 1.5 ? vec3(0.10, 0.19, 0.30) : AG.z > 0.5 ? vec3(0.07, 0.04, 0.02) : vec3(0.13, 0.07, 0.035);
          iris *= 0.6 + 0.9 * texture(uNoise, vec2(atan(look.y, look.x) * 1.3, spot * 60.0)).r; iris *= 1.0 - 0.6 * smoothstep(0.0050, 0.0064, spot);
          vec3 w = spot < pupil ? vec3(0.008) : mix(iris, vec3(0.52, 0.48, 0.45) * (1.0 - 0.25 * smoothstep(0.010, 0.016, abs(e.x))), smoothstep(0.0060, 0.0067, spot));
          if (gone > 0.5) w = vec3(0.05, 0.045, 0.05);
          c = mix(c * mix(1.0, 0.80 + 0.06 * smoothstep(0.3, 0.9, wide), smoothstep(-0.017, -0.006, e.y) * smoothstep(0.0, 0.35, arch)), w * smoothstep(up + 0.001, up - 0.004, e.y), eye_);
          if (sleeps && gone < 0.5) glow = (E.w > 1.5 ? vec3(9.0, 0.35, 0.12) : vec3(5.0, 2.6, 0.5)) * eye_ * (0.25 + 0.75 * smoothstep(0.0100, 0.0040, spot));
          rough = mix(rough, 0.12, eye_);
          c *= 1.0 - (0.80 + 0.12 * lady) * smoothstep((0.0012 + 0.0007 * lady) + f, 0.0004, abs(e.y - up)); // lashes
          c *= 1.0 - 0.35 * smoothstep(0.0010 + f, 0.0002, abs(e.y - low));
        }
        // ---- brows ----
        float over = 0.0295 + MA.x * 0.0062 + MA.y * 0.27 * (y - 0.031) - 0.0016 * max(0.0, MA.y) - (y - 0.03) * (y - 0.03) * (8.0 - 5.0 * max(0.0, MA.y));
        float thick_ = 0.0040 * (1.0 + 0.42 * SA.w), hairs = texture(uNoise, vec2(y * 60.0 + q.z * 40.0, q.z * 25.0)).g;
        float brow = smoothstep(thick_ + f * 0.5, thick_ * 0.35, abs(q.z - over) + (hairs - 0.5) * 0.0014) * smoothstep(0.009, 0.014, y) * smoothstep(0.053, 0.043, y);
        c = mix(c, D.rgb * 0.8, brow * 0.88);
        // ---- nostrils ----
        c *= 1.0 - 0.7 * smoothstep(0.0036, 0.0016, length(vec2(y - 0.0072 * (1.0 + 0.4 * SB.y), (q.z + 0.0310) * 1.5)));
        // ---- mouth: rest is the line between the lips, which the corners pull up or down ----
        float half_ = 0.0215 * (1.0 + 0.15 * SB.z) * MB.z, m = q.y / half_, bow = 1.0 - m * m, line = -0.0512 + MB.x * 0.0050 * (m * m - 0.38);
        float full = 0.0078 * (1.0 + 0.32 * SB.w), away = q.z - line;
        if (bow > 0.0) {
          float gap = MB.y * 0.0062 * pow(bow, 0.55), lip = smoothstep(full * sqrt(bow) + gap + f, full * sqrt(bow) * 0.72 + gap, abs(away));
          c = mix(c, bare * mix(vec3(0.90, 0.56, 0.54), vec3(0.88, 0.33, 0.37), lady * (mark > 3.5 || own > 0.6 ? 0.75 : 0.2)), lip * (sleeps ? 0.35 : 0.9)); rough = mix(rough, 0.34, lip);
          if (MB.w > 0.05 && MB.y < 0.12) gap = max(gap, 0.0021 * MB.w * pow(bow, 0.8)); // a grin shows the teeth with the jaw shut
          float in_ = smoothstep(gap + f * 0.6, gap - f * 0.6 - 0.0004, abs(away)) * step(0.0003, gap);
          vec3 mouth = vec3(0.045, 0.010, 0.010);
          if (away < -gap * 0.25 && MB.y > 0.25) mouth = mix(mouth, vec3(0.24, 0.055, 0.055), smoothstep(0.75, 0.35, abs(m)));
          float upper = MB.y > 0.12 ? smoothstep(gap * 0.30 - f, gap * 0.30 + f, away) : 1.0;
          float teeth = upper * MB.w * smoothstep(0.98, 0.80, abs(m)); teeth *= 1.0 - 0.28 * smoothstep(0.0005 + f, 0.0001, abs(fract(q.y * 128.0) - 0.5) / 128.0) * (1.0 - smoothstep(0.0004, 0.0012, f));
          mouth = mix(mouth, sleeps ? vec3(0.34, 0.31, 0.20) : vec3(0.62, 0.59, 0.53), teeth);
          c = mix(c, mouth, in_); rough = mix(rough, 0.25, in_);
          if (gap < 0.0006) c *= 1.0 - 0.62 * smoothstep(0.0016 + f * 0.5, 0.0003, abs(away));
        }
      }
      // ---- beard ----
      if (beard > 0.5 && q.x > -0.02) {
        float rag = texture(uNoise, vec2(q.y * 21.0 + q.x * 13.0, q.z * 21.0)).r - 0.5, edge = max(0.0, y - 0.034), low = smoothstep(-0.024, -0.050, q.z - edge * (0.35 + edge * 22.0) + rag * 0.016) * smoothstep(-0.126 + 0.045 * smoothstep(0.075, 0.03, q.x), -0.106 + 0.045 * smoothstep(0.075, 0.03, q.x), q.z + rag * 0.012), lips = smoothstep(0.85, 1.15, length(vec2(q.y / 0.0235, (q.z + 0.0512) / (0.0100 + 0.006 * MB.y))));
        float over = smoothstep(0.0062, 0.0040, abs(q.z + 0.0395)) * smoothstep(0.030, 0.022, y) * step(0.05, q.x), under = smoothstep(0.024, 0.016, y) * smoothstep(-0.058, -0.064, q.z) * smoothstep(-0.120, -0.108, q.z) * step(0.03, q.x), ring = under + smoothstep(0.0050, 0.0030, abs(y - 0.0265)) * smoothstep(-0.036, -0.042, q.z) * smoothstep(-0.078, -0.066, q.z) * step(0.04, q.x);
        float where_ = beard < 1.5 ? low : beard < 2.5 ? over : beard < 3.5 ? max(over, min(ring, 1.0)) : max(low, over);
        float hair_ = texture(uNoise, vec2(q.y * 55.0 + q.x * 30.0, q.z * 30.0)).g;
        c = mix(c, D.rgb * (0.55 + 0.7 * hair_), where_ * lips * (beard < 1.5 ? 0.20 + 0.28 * hair_ : 0.90));
        rough = mix(rough, 0.7, where_ * lips);
      }
      // ---- those who sleep: cracks, veins, a seam ----
      if (sleeps) {
        float crack = abs(texture(uNoise, vec2(q.y * 5.0 + own, q.z * 5.0 + q.x * 3.0)).r - 0.5), vein = abs(texture(uNoise, vec2(q.y * 8.0 - q.x * 4.0, q.z * 6.5) + own * 2.0).g - 0.5);
        c = mix(c, c * vec3(0.24, 0.22, 0.24), smoothstep(0.022, 0.004, crack) * ZO.y * 0.9);
        c = mix(c, c * vec3(0.45, 0.62, 0.62), smoothstep(0.030, 0.006, vein) * tone(11).x * 0.8);
        c = mix(c, c * vec3(0.55, 0.50, 0.60), 0.7 * smoothstep(0.02, -0.03, q.z - 0.02 + 0.3 * y) * smoothstep(0.03, 0.06, y) * ZO.x);
        if (ZO.w > 0.05 && q.x > 0.0) { // sewn together from the brow to the chin
          float at = q.y * (own > 0.5 ? 1.0 : -1.0) - 0.030 + 0.25 * q.z, stitch = step(abs(fract(q.z * 95.0) - 0.5), 0.13) * step(abs(at), 0.0065);
          c = mix(c, c * 0.35, smoothstep(0.0020 + fine, 0.0006, abs(at)) * ZO.w); c = mix(c, vec3(0.02), stitch * ZO.w * (1.0 - smoothstep(0.0015, 0.0035, fine)));
        }
      }
    }
  } else {
    vec4 L = tone(4), X = tone(5); // light of the lines, light of the eyes; X.w: the boss
    bool boss = X.w > 0.5, plate = vMore.x > 0.0;
    vec3 gold = vec3(0.75, 0.47, 0.10);
    c = plate ? A.rgb : vec3(0.022, 0.023, 0.026);
    rough = plate ? 0.34 : 0.5; metal = plate ? 0.25 : 0.4;
    c *= 0.86 + 0.28 * texture(uNoise, p.yz * 1.7 + p.x).r;
    float on = 0.0;
    if (uKind == 1) {
      if (plate && p.z > 1.385 && y > 0.155) { c = boss ? gold : mix(A.rgb, B.rgb, 0.0); if (boss) metal = 0.9; if (!boss && r.z < 0.35) c = B.rgb; }
      if (plate && p.z > 0.87 && p.z < 0.985 && y < 0.055) { c = boss ? gold : B.rgb; if (boss) metal = 0.9; }
      if (plate && abs(p.z - 0.49) < 0.06 && y < 0.2) c = B.rgb;
      if (plate && p.z < 0.1) c = B.rgb;
      if (p.x > 0.03 && y < 0.2 && p.z > 1.1) {
        float l = length(vec2(p.y, p.z - 1.335));
        on = max(on, 1.0 - smoothstep(0.019, 0.022, l));
        if (l > 0.021 && l < 0.034) { c = vec3(0.02); }
        on = max(on, band(y, 0.102, 0.0045) * step(1.215, p.z) * step(p.z, 1.375));
      }
      if (p.x < -0.04 && y < 0.2 && p.z > 1.1) on = max(on, band(y, 0.050, 0.004) * step(1.2, p.z) * step(p.z, 1.40));
      bool arm = p.z > 0.8 && y > 0.175 + max(0.0, 1.43 - p.z) * 0.16;
      vec3 out_ = arm ? vec3(0.0, side * 0.74, 0.67) : vec3(0.0, side, 0.0);
      if (plate && dot(r, out_) > 0.82 && (arm ? p.z < 1.36 : p.z < 0.82 && p.z > 0.13)) on = max(on, band(p.x, arm ? 0.008 : 0.012, 0.0045) * (1.0 - step(0.43, p.z) * step(p.z, 0.555)));
    } else {
      vec3 q = p - vec3(0.008, 0.0, 1.655);
      // What a machine shows: the same moods as a face, with lights (faces.mjs).
      vec4 MA = tone(9), MB = tone(10), ZO = tone(12); int front_ = int(ZO.x + 0.5); float own = tone(11).w, wide = MA.z, f = min(length(uEye - vPos) * 0.0010, 0.004);
      vec2 w = vec2(q.y, q.z); float ay = abs(w.x), tilt_ = MA.y * 0.34, lit_ = 0.0;
      if (!plate && q.x > 0.0) {
        float flick = MA.w > 0.6 ? step(0.45, fract(uTime * 11.0 + own)) * 0.7 + 0.3 : 1.0;     // a hit makes the lights flutter
        if (front_ == 0 && abs(w.y - 0.006) < 0.022) {         // a slot: two bars, and a glimmer between them that goes from side to side while it looks around
          float h = 0.0125 * min(wide, 1.35), z = w.y - 0.006 - tilt_ * (ay - 0.038) * 0.9 - MA.x * 0.002;
          lit_ = smoothstep(0.024 + f, 0.022, abs(ay - 0.040)) * smoothstep(h + f, h - f, abs(z - max(0.0, MB.x) * (0.004 - (ay - 0.040) * (ay - 0.040) * 14.0)));
          lit_ += 0.22 * smoothstep(0.004, 0.001, abs(w.y - 0.006)) + 0.5 * step(abs(MA.y), 0.2) * smoothstep(0.012, 0.004, abs(w.x - 0.07 * sin(uTime * 1.7 + own * 9.0))) * smoothstep(0.012, 0.008, abs(w.y - 0.006));
          c = vec3(0.01); rough = 0.1;
        } else if (front_ == 1) {                              // two lamps with lids, and a grille that speaks
          vec2 l = vec2(ay - 0.037, w.y - 0.012); float r = length(l), upper = 0.024 * (min(wide, 1.3) * 1.7 - 0.8) + tilt_ * l.x * 2.2;
          if (r < 0.027) { c = vec3(0.012); rough = 0.12; lit_ = smoothstep(0.0215 + f, 0.0205 - f, r) * smoothstep(upper + f, upper - f, l.y) * (0.35 + 0.65 * smoothstep(0.020, 0.006, r)) * step(-0.018 + max(MA.w, max(0.0, MB.x) * 0.9) * 0.016 * (1.0 - l.x * l.x * 1500.0), l.y); }
          else if (w.y < -0.036 && w.y > -0.082 && ay < 0.040) { float bar = floor((w.x + 0.040) / 0.0135), h = 0.004 + 0.016 * max(MB.y, 0.10 + 0.10 * sin(uTime * 3.0 + bar + own * 6.0)) * (0.55 + 0.45 * sin(uTime * 17.0 + bar * 2.3)); c = vec3(0.015); lit_ = 0.55 * step(abs(fract((w.x + 0.040) / 0.0135) - 0.5), 0.30) * smoothstep(h + f, h, abs(w.y + 0.059)); }
        } else if (front_ == 2) {                              // one big lens: the ring gets narrow when it aims, wide when it is startled
          vec2 l = vec2(w.x, w.y - 0.010); float r = length(l);
          if (r < 0.044) {
            c = vec3(0.012); rough = 0.06; float ring = 0.011 + 0.013 * clamp(wide, 0.0, 1.35), upper = 0.040 * (min(wide, 1.2) * 1.8 - 0.9) + tilt_ * abs(l.x) * 1.4, blades = 0.5 + 0.5 * cos(atan(l.y, l.x) * 7.0 + uTime * (abs(MA.y) > 0.5 ? 2.0 : 0.4));
            lit_ = (smoothstep(0.0034 + f, 0.0016, abs(r - ring)) + smoothstep(0.0062 + f, 0.0048, r) * 1.3 + 0.14 * smoothstep(ring, 0.0, r) + 0.18 * blades * smoothstep(0.004, 0.001, abs(r - 0.036))) * smoothstep(upper + 0.004, upper - 0.002, l.y) * smoothstep(-0.040 + max(0.0, MB.x) * 0.030, -0.034 + max(0.0, MB.x) * 0.030, l.y);
          }
        } else if (front_ == 3 && abs(w.y - ay * 0.40 + 0.004) < 0.024) { // a bent slot: always a little cross
          float z = w.y - ay * 0.40 + 0.004 - tilt_ * 0.5 * (ay - 0.040), h = 0.0040 + 0.0090 * min(wide, 1.3) * smoothstep(0.078, 0.030, ay);
          c = vec3(0.01); rough = 0.1; lit_ = smoothstep(h + f, h - f, abs(z)) * smoothstep(0.006, 0.012, ay) * (0.6 + 0.4 * smoothstep(0.05, 0.02, abs(ay - 0.036))) + 0.6 * smoothstep(0.0022 + f, 0.0010, abs(ay - 0.004)) * step(MB.y, 0.2);
        } else if (front_ == 4 && ay < 0.066 && w.y < 0.052 && w.y > -0.078) { // a screen of small dots with a whole face on it
          c = vec3(0.008, 0.009, 0.011); rough = 0.08;
          vec2 d = (floor(w / 0.0032) + 0.5) * 0.0032; float dots = smoothstep(0.75, 0.45, length(fract(w / 0.0032) - 0.5) * 1.35); dots = mix(dots, 0.62, smoothstep(0.0012, 0.0035, f));
          float dy = abs(d.x), eh = 0.0150 * min(wide, 1.35) * (1.0 - 0.3 * MA.w), top = d.y - 0.016 - tilt_ * (dy - 0.030);
          float eye_ = step(abs(dy - 0.030), 0.0135) * step(abs(top), max(eh, 0.0022));
          if (MB.x > 0.6) eye_ = step(abs(dy - 0.030), 0.0160) * step(abs(d.y - 0.012 - 0.012 * (1.0 - pow((dy - 0.030) / 0.0160, 2.0))), 0.0042);  // glad: two arches
          else if (MA.w > 0.6) eye_ = step(abs(dy - 0.030), 0.0130) * step(min(abs(abs(dy - 0.030) - abs(d.y - 0.016)), 1.0), 0.0040) * step(abs(d.y - 0.016), 0.0130); // hurt: two crosses
          float mw = 0.026 * MB.z, my = d.y + 0.044 - MB.x * 0.010 * (d.x * d.x / (mw * mw) - 0.4), mouth = step(dy, mw) * (MB.y > 0.2 ? step(abs(my), 0.0040 + 0.0130 * MB.y * sqrt(max(0.0, 1.0 - d.x * d.x / (mw * mw)))) * (1.0 - 0.75 * step(abs(my), 0.0095 * MB.y * sqrt(max(0.0, 1.0 - d.x * d.x / (mw * mw * 0.75))))) : step(abs(my), 0.0036));
          lit_ = max(eye_, mouth * 0.9) * dots + 0.035;
        }
        glow = X.rgb * lit_ * flick;
      }
      if (plate && abs(q.z + 0.004) < 0.04 && y > 0.086) { c = boss ? gold : B.rgb; on = band(length(vec2(q.x + 0.012, q.z + 0.004)), 0.021, 0.003); }
      if (plate && q.z > 0.1) c = boss ? gold : B.rgb;
    }
    glow += L.rgb * on;
    c = mix(c, vec3(0.02), on);
    glow += vec3(0.9, 0.7, 0.4) * B.w * (plate ? 1.0 : 0.2); // hit by a bullet
  }
  oColor = vec4(haze(lit(vPos, n, c, rough, metal, open) + glow, vPos), 1.0);
}`;

// ---- names of shops and houses: rows of one picture ---------------------------------------------

export const NAME_VS = HEAD + `
layout(location = 2) in vec4 aPlace; // the middle, direction it looks to
layout(location = 3) in vec4 aSize;  // half width, half height, row, share of the row
uniform mat4 uView;
uniform float uRows;
out vec2 vUv;
void main() {
  vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0;
  vUv = vec2(0.5 + q.x * 0.5 * aSize.w, (aSize.z + 0.5 - q.y * 0.5) / uRows);
  gl_Position = uView * vec4(aPlace.xyz + vec3(sin(aPlace.w), -cos(aPlace.w), 0.0) * q.x * aSize.x + vec3(0.0, 0.0, q.y * aSize.y), 1.0);
}`;
export const NAME_FS = HEAD + `
in vec2 vUv;
uniform sampler2D uImage;
out vec4 oColor;
void main() { vec4 t = texture(uImage, vUv); if (t.a < 0.4) discard; oColor = vec4(t.rgb * t.rgb * 1.5, 1.0); }`;

/** Signs, posters and billboards: a part of a picture on a flat board. */
export const PANEL_VS = HEAD + `
layout(location = 2) in vec4 aPlace; // the middle, direction it looks to
layout(location = 3) in vec4 aSize;  // half width, half height, picture, light of its own
layout(location = 4) in vec4 aCell;  // left, top, width, height
uniform mat4 uView;
out vec3 vPos;
out vec2 vUv;
flat out vec4 vMore; // direction, picture, light
void main() {
  vec2 q = vec2(gl_VertexID & 1, gl_VertexID >> 1);
  vUv = aCell.xy + vec2(q.x, 1.0 - q.y) * aCell.zw;
  q = q * 2.0 - 1.0;
  vPos = aPlace.xyz + vec3(sin(aPlace.w), -cos(aPlace.w), 0.0) * q.x * aSize.x + vec3(0.0, 0.0, q.y * aSize.y);
  vMore = vec4(cos(aPlace.w), sin(aPlace.w), aSize.zw);
  gl_Position = uView * vec4(vPos, 1.0);
}`;
export const PANEL_FS = HEAD + LIGHT + `
in vec3 vPos;
in vec2 vUv;
flat in vec4 vMore;
uniform sampler2D uSigns, uPosters;
out vec4 oColor;
void main() {
  vec3 a = texture(uSigns, vUv).rgb, b = texture(uPosters, vUv).rgb, c = pow(vMore.z < 0.5 ? a : b, vec3(2.2));
  oColor = vec4(haze(lit(vPos, vec3(vMore.xy, 0.0), c * 0.8, 0.45, 0.0, 1.0) + c * vMore.w * (1.0 + 2.2 * uWeather.w), vPos), 1.0);
}`;

// ---- depth for the shadows ---------------------------------------------------------------------

export const SHADOW_WORLD_VS = HEAD + `layout(location = 0) in vec3 aPos; uniform mat4 uView; void main() { gl_Position = uView * vec4(aPos, 1.0); }`;
export const SHADOW_THING_VS = HEAD + `
layout(location = 0) in vec3 aPos;
layout(location = 2) in vec4 aX; layout(location = 3) in vec4 aY; layout(location = 4) in vec4 aZ;
uniform mat4 uView;
void main() { gl_Position = uView * vec4(aX.xyz * aPos.x + aY.xyz * aPos.y + aZ.xyz * aPos.z + vec3(aX.w, aY.w, aZ.w), 1.0); }`;
export const SHADOW_FS = HEAD + `void main() {}`;

// ---- sky, light beams, signs -------------------------------------------------------------------

export const FULL_VS = HEAD + `
out vec2 vUv;
void main() { vUv = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0; gl_Position = vec4(vUv * 2.0 - 1.0, 1.0, 1.0); }`;

export const SKY_FS = HEAD + LIGHT + `
in vec2 vUv;
uniform vec3 uForward, uRight, uUp;
uniform vec2 uLens;
uniform float uTime;
out vec4 oColor;
float clouds(vec2 u) {
  float a = texture(uNoise, u).r * 0.58 + texture(uNoise, u * 2.7 + 0.3 + uTime * 0.0004).r * 0.25, b = texture(uNoise, u * 6.1 + 0.1).b, c = texture(uNoise, u * 13.0 - uTime * 0.0011).b;
  return a + b * 0.11 + c * 0.06;
}
/** The stars where no air is in the way: a few bright ones among many small ones, and more of them along the band of the Milky Way. */
vec3 stars(vec3 d) {
  vec3 sum = vec3(0.0);
  float band = exp(-pow(dot(d, normalize(vec3(0.35, -0.62, 0.70))) * 3.2, 2.0));
  for (int k = 0; k < 2; ++k) {
    vec3 g = d * (k == 0 ? 62.0 : 150.0), id = floor(g), f = fract(g) - 0.5;
    vec3 h = fract(sin(vec3(dot(id, vec3(12.9898, 78.233, 37.719)), dot(id, vec3(39.346, 11.135, 83.155)), dot(id, vec3(73.156, 52.235, 9.151)))) * 43758.5453);
    float size = (k == 0 ? 0.10 : 0.17) * (0.6 + 0.6 * h.y);
    sum += mix(vec3(1.0, 0.78, 0.58), vec3(0.72, 0.84, 1.0), h.z) * smoothstep(size, size * 0.3, length(f - (h - 0.5) * 0.5)) * step(k == 0 ? 0.925 : 0.90 - 0.10 * band, h.x) * (k == 0 ? 0.35 + 2.2 * h.y * h.y * h.y : 0.30);
  }
  float cloud = texture(uNoise, d.xy * 0.9 + d.z * 0.6).r * texture(uNoise, d.yz * 2.3).r;
  return sum + vec3(0.055, 0.058, 0.080) * band * cloud * 1.3;
}
/** The Earth over the Moon: seas, land, ice and clouds, by day where the sun reaches it. */
vec3 earth(vec3 d, vec3 c) {
  const vec3 E = normalize(vec3(0.80, 0.42, 0.37));
  const float R = 0.088;
  vec3 a = normalize(cross(vec3(0.0, 0.0, 1.0), E)), b = cross(E, a);
  vec2 q = vec2(dot(d, a), dot(d, b)) / R;
  float l = length(q), w = fwidth(l);
  if (dot(d, E) < 0.9 || l > 1.6) return c;
  float z = sqrt(max(0.0, 1.0 - min(l, 1.0) * min(l, 1.0)));
  vec3 n = a * q.x + b * q.y - E * z, g = vec3(q, z);
  g.xy = mat2(0.92, 0.39, -0.39, 0.92) * g.xy;
  float day = smoothstep(-0.10, 0.45, dot(normalize(n), uSun)), lat = asin(clamp(g.y, -1.0, 1.0)), lon = atan(g.x, g.z) + uTime * 0.004;
  vec2 u = vec2(lon * 0.16, lat * 0.20);
  float land = smoothstep(0.50, 0.55, texture(uNoise, u + 0.23).r + 0.06 * texture(uNoise, u * 5.0).b), dry = texture(uNoise, u * 1.9 + 0.5).b, white = texture(uNoise, u * vec2(1.4, 2.6) + vec2(uTime * 0.0003, 0.1)).r * 0.7 + texture(uNoise, u * 6.0).b * 0.35;
  vec3 ground = mix(vec3(0.016, 0.075, 0.24), mix(vec3(0.07, 0.17, 0.045), vec3(0.42, 0.30, 0.15), smoothstep(0.40, 0.62, dry)), land);
  ground = mix(ground, vec3(0.88, 0.92, 0.97), smoothstep(1.12, 1.25, abs(lat) + 0.12 * dry));
  ground = mix(ground, vec3(0.95, 0.96, 1.0), 0.92 * smoothstep(0.52, 0.70, white));
  vec3 rim = vec3(0.16, 0.40, 1.0) * pow(1.0 - z, 2.6) * 1.1;
  vec3 seen = (ground * 1.7 + rim) * day + vec3(0.002, 0.003, 0.006);
  c += vec3(0.05, 0.13, 0.34) * exp(-max(l - 1.0, 0.0) * 13.0) * smoothstep(-0.2, 0.5, dot(normalize(n), uSun)) * step(1.0, l);
  return mix(c, seen, 1.0 - smoothstep(1.0 - w, 1.0 + w, l));
}
/** A small moon of Mars, more like a potato than like a ball. */
vec3 pebble(vec3 d, vec3 c, vec3 at, float R) {
  vec3 a = normalize(cross(vec3(0.0, 0.0, 1.0), at)), b = cross(at, a);
  vec2 q = vec2(dot(d, a), dot(d, b)) / R;
  float w = fwidth(q.x) + fwidth(q.y), l = length(q * vec2(1.0, 1.35)) * (1.0 + 0.10 * sin(atan(q.y, q.x) * 3.0 + 0.7)), z = sqrt(max(0.0, 1.0 - l * l));
  if (dot(d, at) < 0.9) return c;
  float day = max(0.0, dot(normalize(a * q.x + b * q.y - at * z), uSun));
  return mix(c, c * 0.72 + vec3(0.34, 0.27, 0.22) * day * (0.7 + 0.6 * texture(uNoise, q * 0.13).b), 1.0 - smoothstep(1.0 - w, 1.0, l));
}
void main() {
  vec2 q = vUv * 2.0 - 1.0;
  vec3 d = normalize(uForward + uRight * q.x * uLens.x + uUp * q.y * uLens.y), c = skyColor(d);
  if (uSpace > 0.5) {
    bool moon = uSpace < 1.5;
    float sun = dot(d, uSun);
    vec3 night = stars(d) * smoothstep(-0.02, 0.05, d.z);
    if (moon) c = earth(d, c + night);
    else {
      vec2 u = d.xy / (d.z + 0.16) * 0.09 + uTime * 0.0004; // thin ice, high up in the dust
      if (d.z > 0.0) c = mix(c, uClouds * vec3(1.02, 1.0, 1.04), smoothstep(0.52, 0.95, texture(uNoise, vec2(u.x * 0.8 + u.y * 0.5, u.y * 3.0 - u.x) * 0.6 + 0.6).r) * 0.20 * smoothstep(0.02, 0.3, d.z) * (1.0 - 0.8 * uNight));
      c = pebble(d, pebble(d, c, normalize(vec3(0.72, 0.52, 0.50)), 0.017), normalize(vec3(0.62, -0.46, 0.66)), 0.006) + night * uNight * 0.5;
    }
    c += (moon ? vec3(1.0, 0.98, 0.94) : vec3(0.95, 0.97, 1.0)) * uSunLight.r / 2.3 * (moon ? 60.0 : 18.0) * (1.0 - 0.9 * uNight) * smoothstep(moon ? 0.99980 : 0.99988, moon ? 0.99988 : 0.99994, sun);
    oColor = vec4(c, 1.0);
    return;
  }
  if (d.z > 0.0) {
    // High thin clouds, and below them thick ones: a step towards the sun tells how much of a cloud the light has to cross.
    vec2 u = d.xy / (d.z + 0.12) * 0.11 + uTime * 0.0006, to = uSun.xy / (uSun.z + 0.35) * 0.030;
    float day = 1.0 - 0.8 * uNight, low = smoothstep(0.0, 0.22, d.z), thin = texture(uNoise, vec2(u.x * 0.8 + u.y * 0.5, u.y * 3.4 - u.x) * 0.7 + 0.6).r;
    c = mix(c, vec3(1.10, 1.06, 1.0) * uClouds, smoothstep(0.55, 0.95, thin) * 0.30 * low * day);
    float a = clouds(u), near = clouds(u + to), far = clouds(u + to * 2.4), cloud = smoothstep(0.505, 0.62, a) * low;
    float deep = max(a - 0.47, 0.0) * 1.2 + max(near - 0.47, 0.0) * 1.5 + max(far - 0.47, 0.0) * 1.1, sunny = exp(-deep * 7.5), glow = pow(max(dot(d, uSun), 0.0), 9.0);
    vec3 lit_ = mix(vec3(0.36, 0.42, 0.53), vec3(1.42, 1.33, 1.20), sunny) + vec3(1.0, 0.86, 0.66) * glow * exp(-max(a - 0.485, 0.0) * 16.0) * 0.9;
    c = mix(c, lit_ * uClouds, cloud * (0.62 + 0.34 * smoothstep(0.5, 0.66, a)) * day);
  }
  if (uWeather.w > 0.5) { vec2 u = d.xy / (d.z + 0.3) * 140.0; c += vec3(0.8, 0.85, 1.0) * step(0.9965, fract(sin(dot(floor(u), vec2(12.9898, 78.233))) * 43758.5453)) * smoothstep(0.1, 0.5, d.z) * smoothstep(0.35, 0.1, length(fract(u) - 0.5)) * 0.6; }
  c += vec3(1.0, 0.85, 0.6) * uSunLight.r / 2.3 * 14.0 * (1.0 - uNight) * smoothstep(0.9994, 0.9998, dot(d, uSun));
  oColor = vec4(c, 1.0);
}`;

/** Snow, rain, petals, leaves, dust and ash: they fill a box around the camera, and nothing of it is counted anywhere but here. */
export const WEATHER_VS = HEAD + `
uniform mat4 uView;
uniform vec3 uEye, uAcross, uUpward;
uniform float uTime;
uniform int uKind;
uniform vec4 uRooms[8];
uniform vec2 uRoomSpans[8];
uniform int uRoomCount;
out vec2 vUv;
flat out vec4 vColor;
float one(float n) { return fract(sin(n * 12.9898 + 4.1) * 43758.5453); }
void main() {
  float i = float(gl_InstanceID), a = one(i), b = one(i + 1000.5), c = one(i + 2000.25), d = one(i + 3000.75), t = uTime, half_ = uKind == 5 ? 34.0 : uKind == 2 ? 14.0 : 19.0;
  vec3 way = uKind == 1 ? vec3(0.5, 0.35, -1.15) : uKind == 2 ? vec3(0.9, 0.5, -11.0) : uKind == 3 ? vec3(0.8, 0.5, -0.75) : uKind == 4 ? vec3(1.3, 0.7, -1.0) : uKind == 5 ? vec3(3.6, 1.6, 0.0) : vec3(0.5, -0.3, -0.62);
  vec3 p = vec3(a, b, c) * half_ * 2.0 + way * t * (0.75 + 0.5 * d);
  if (uKind != 2) p += vec3(sin(t * (0.7 + d) + i), cos(t * (0.6 + a) + i * 1.3), 0.25 * sin(t * (1.1 + b) + i)) * (uKind == 5 ? 1.5 : 0.45);
  p = mod(p - uEye, half_ * 2.0) - half_ + uEye;
  p.z = uEye.z + (p.z - uEye.z) * (uKind == 5 ? 0.12 : 0.62) + (uKind == 5 ? 0.0 : 4.0);
  vUv = vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0;
  float away = length(p - uEye), fade = smoothstep(0.6, 1.8, away) * (1.0 - smoothstep(half_ * 0.72, half_ * 0.98, away));
  vec3 x = uAcross, y = uUpward;
  float turn = i + t * (1.0 + 2.5 * d), cs = cos(turn), sn = sin(turn), size = 0.02;
  if (uKind == 1) { size = 0.014 + 0.018 * d; vColor = vec4(0.92, 0.95, 1.0, 0.9); }
  else if (uKind == 2) { size = 0.0055; vColor = vec4(0.62, 0.70, 0.82, 0.34); }
  else if (uKind == 3) { size = 0.030 + 0.016 * d; vColor = vec4(mix(vec3(0.95, 0.52, 0.64), vec3(1.0, 0.80, 0.86), a), 1.0); }
  else if (uKind == 4) { size = 0.045 + 0.03 * d; vColor = vec4(mix(vec3(0.62, 0.17, 0.03), vec3(0.75, 0.46, 0.07), a), 1.0); }
  else if (uKind == 5) { size = 2.6 + 3.0 * d; vColor = vec4(0.72, 0.52, 0.32, 0.075); fade = smoothstep(2.0, 9.0, away) * (1.0 - smoothstep(half_ * 0.7, half_, away)); }
  else { bool ember = d > 0.93; size = ember ? 0.012 : 0.016 + 0.02 * c; vColor = ember ? vec4(6.0, 1.6, 0.25, 1.0) : vec4(0.30, 0.285, 0.28, 0.85); }
  if (uKind == 2) y = normalize(way) * -(0.34 / size) ;
  else if (uKind == 3 || uKind == 4) { vec3 u = x * cs + y * sn, w = (y * cs - x * sn) * (0.35 + 0.65 * abs(sin(turn * 0.7 + i))); x = u; y = w; }
  if (uKind == 2 && gl_InstanceID % 5 == 0) { // drops that burst on the ground
    vec2 r = abs(mod(p.xy - vec2(-263.0, 0.0) + 240.0 + 30.0, 60.0) - 30.0);
    p.z = min(r.x, r.y) < 7.0 ? 0.03 : 0.18; size = 0.02 + 0.07 * fract(t * 3.1 + a); x = vec3(1.0, 0.0, 0.0); y = vec3(0.0, 1.0, 0.0); vColor.a = 0.30 * (1.0 - fract(t * 3.1 + a));
  }
  for (int k = 0; k < uRoomCount; ++k) if (p.z > uRoomSpans[k].x && p.z < uRoomSpans[k].y + 0.6) { vec2 q = abs(p.xy - uRooms[k].xy) - uRooms[k].zw; if (max(q.x, q.y) < 0.35) fade = 0.0; }
  vColor.a *= fade;
  gl_Position = fade < 0.01 ? vec4(2.0, 2.0, 2.0, 1.0) : uView * vec4(p + (x * vUv.x + y * vUv.y) * size, 1.0);
}`;
export const WEATHER_FS = HEAD + `
in vec2 vUv;
flat in vec4 vColor;
uniform vec3 uLight; // how bright the day is
uniform int uKind;
out vec4 oColor;
void main() {
  float r = length(vUv), a = uKind == 2 ? 1.0 - abs(vUv.x) : uKind == 5 ? pow(max(0.0, 1.0 - r), 1.5) : smoothstep(1.0, uKind == 1 ? 0.2 : 0.75, r);
  if (a * vColor.a < 0.004) discard;
  oColor = vec4(vColor.rgb * (vColor.r > 2.0 ? vec3(1.0) : uLight), vColor.a * a);
}`;

export const SPRITE_VS = HEAD + `
uniform mat4 uView;
uniform vec3 uAt, uAcross, uAlong;
out vec2 vUv;
void main() {
  vUv = vec2(gl_VertexID & 1, gl_VertexID >> 1);
  gl_Position = uView * vec4(uAt + uAcross * (vUv.x - 0.5) + uAlong * vUv.y, 1.0);
}`;
export const BEAM_FS = HEAD + `
in vec2 vUv;
uniform vec3 uColor;
out vec4 oColor;
void main() {
  float x = (vUv.x - 0.5) * 2.0, core = exp(-x * x * 26.0) + 0.35 * exp(-x * x * 5.0);
  oColor = vec4(uColor * core * (1.0 - vUv.y) * (1.0 - smoothstep(0.8, 1.0, abs(x))), 0.0);
}`;
/** Soft shadows on the floor below furniture, people and cars: they only darken. */
export const SHADE_VS = HEAD + `
layout(location = 2) in vec4 aPlace; // where, and how it is turned
layout(location = 3) in vec4 aSize;  // half the size, how round the corners are, how dark
uniform mat4 uView;
out vec2 vAt;
flat out vec4 vSize;
void main() {
  vec2 h = aSize.xy + 0.3, q = (vec2(gl_VertexID & 1, gl_VertexID >> 1) * 2.0 - 1.0) * h;
  float c = cos(aPlace.w), s = sin(aPlace.w);
  vAt = q; vSize = aSize;
  gl_Position = uView * vec4(aPlace.x + q.x * c - q.y * s, aPlace.y + q.x * s + q.y * c, aPlace.z, 1.0);
}`;
export const SHADE_FS = HEAD + `
in vec2 vAt;
flat in vec4 vSize;
out vec4 oColor;
void main() {
  vec2 p = abs(vAt) - (vSize.xy - vSize.z);
  float d = length(max(p, 0.0)) + min(max(p.x, p.y), 0.0) - vSize.z;
  oColor = vec4(0.0, 0.0, 0.0, vSize.w * pow(clamp(0.5 - d / 0.6, 0.0, 1.0), 1.4));
}`;
export const PUFF_FS = HEAD + `
in vec2 vUv;
uniform vec4 uColor;
out vec4 oColor;
void main() { vec2 q = vUv * 2.0 - 1.0; oColor = vec4(uColor.rgb, uColor.a * pow(max(0.0, 1.0 - dot(q, q)), 1.5)); }`;

// ---- picture: bloom, colours of the torch, film curve ------------------------------------------

export const DOWN_FS = HEAD + `
in vec2 vUv; uniform sampler2D uImage; uniform float uFirst; out vec4 oColor;
void main() {
  vec2 t = 1.0 / vec2(textureSize(uImage, 0));
  vec3 c = texture(uImage, vUv).rgb * 0.5;
  c += (texture(uImage, vUv + t).rgb + texture(uImage, vUv - t).rgb + texture(uImage, vUv + vec2(t.x, -t.y)).rgb + texture(uImage, vUv + vec2(-t.x, t.y)).rgb) * 0.125;
  if (uFirst > 0.5) { c = min(c, vec3(24.0)); float l = max(c.r, max(c.g, c.b)); c *= smoothstep(1.2, 3.2, l); }
  oColor = vec4(c, 1.0);
}`;
export const UP_FS = HEAD + `
in vec2 vUv; uniform sampler2D uImage; out vec4 oColor;
void main() {
  vec2 t = 1.0 / vec2(textureSize(uImage, 0));
  vec3 c = vec3(0.0);
  for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) c += texture(uImage, vUv + vec2(i, j) * t).rgb * float((2 - abs(i)) * (2 - abs(j)));
  oColor = vec4(c / 16.0, 1.0);
}`;
/**
 * Corners and the ground under things get less light: how much of the half sphere over a point is covered nearby (alpha of the first picture).
 * Its colour is the light that dust and mist in the air catch between the eye and the point: rays between houses, cones below the lamps.
 * The second picture holds what wet streets, water and polished floors show of the things around them.
 */
export const AO_FS = HEAD + LIGHT + `
in vec2 vUv;
uniform highp sampler2D uDepth;
uniform sampler2D uImage;
uniform vec3 uLens; // width and height of the picture one metre away, height of a dot
uniform vec3 uForward, uRight, uUp;
uniform float uTime;
layout(location = 0) out vec4 oColor;
layout(location = 1) out vec4 oMirror;
// The middle of a dot here lies between four dots of the depths: always take the same one of them and its own place, or the walls get stripes.
vec3 at(vec2 uv) {
  vec2 size = vec2(textureSize(uDepth, 0));
  ivec2 dot = ivec2(clamp(floor(uv * size + 0.25), vec2(0.0), size - 1.0));
  uv = (vec2(dot) + 0.5) / size;
  float d = texelFetch(uDepth, dot, 0).r * 2.0 - 1.0, z = 2.0 * 0.1 * 1700.0 / (1700.1 - d * 1699.9);
  return vec3((uv * 2.0 - 1.0) * uLens.xy * z, z);
}
float sunAt(vec3 w) {
  vec4 s = uShadow * vec4(w, 1.0);
  if (max(abs(s.x), abs(s.y)) < 0.97) return textureLod(uShadowMap, s.xyz * 0.5 + 0.5, 0.0);
  s = uShadowFar * vec4(w, 1.0);
  return max(abs(s.x), abs(s.y)) < 0.97 ? textureLod(uShadowFarMap, s.xyz * 0.5 + 0.5, 0.0) : 1.0;
}
vec3 air(vec3 p, float mix_) {
  float far = length(p), reach = min(far, 85.0), lamps = max(uWeather.w * (1.0 - uNight), uNight * 1.6), sun = 0.0, step_ = reach / 14.0;
  vec3 d = (uRight * p.x + uUp * p.y + uForward * p.z) / far, warm = vec3(0.0);
  for (int k = 0; k < 14; ++k) {
    float l = (float(k) + mix_) * step_;
    vec3 w = uEye + d * l;
    sun += sunAt(w) * exp(-l * 0.012);
    if (lamps > 0.1 && w.z < 7.8 && max(abs(w.x + 263.0), abs(w.y)) < 262.0) {
      vec2 q = abs(mod(w.xy - vec2(-263.0, 0.0) + 240.0, 60.0) - 30.0);
      vec3 a = vec3(vec2(24.2, 12.88) - q, 7.6 - w.z), b = vec3(vec2(12.88, 24.2) - q, 7.6 - w.z), e = vec3(vec2(35.8, 12.88) - q, 7.6 - w.z), g = vec3(vec2(12.88, 35.8) - q, 7.6 - w.z);
      vec4 l2 = vec4(dot(a, a), dot(b, b), dot(e, e), dot(g, g)), down = (7.6 - w.z) / sqrt(l2);
      warm += vec3(1.0, 0.72, 0.42) * dot(smoothstep(0.35, 0.95, down) / (1.5 + l2), vec4(1.0));
    }
  }
  float c = max(dot(d, uSun), 0.0), haze_ = uSpace > 0.5 && uSpace < 1.5 ? 0.0 : mix(uWeather.x, 1.6, uNight);
  // Only the light that something stands in the way of makes rays; the even part is what haze() is there for.
  return (SUN * sun * (0.00022 + 0.0011 * pow(c, 4.0) + 0.0042 * pow(c, 14.0)) + lamps * warm * 0.012) * step_ * haze_;
}
/** Follows the ray from a surface that lies flat until it meets something in the picture. */
vec4 seenIn(vec3 p, vec3 n, float mix_) {
  vec3 d = reflect(normalize(p), n);
  float t = 0.12 + p.z * 0.012, last = 0.0;
  t *= 0.6 + 0.8 * mix_;
  for (int k = 0; k < 30; ++k) {
    vec3 q = p + d * t;
    if (q.z < 0.2) break;
    vec2 uv = q.xy / (q.z * uLens.xy) * 0.5 + 0.5;
    if (min(uv.x, uv.y) < 0.0 || max(uv.x, uv.y) > 1.0) break;
    float behind = q.z - at(uv).z, thick = (t - last) * 1.3 + 0.25;
    if (behind > 0.0 && behind < thick) {
      float lo = last, hi = t;
      for (int i = 0; i < 5; ++i) {
        float m = (lo + hi) * 0.5;
        vec3 e = p + d * m;
        if (e.z - at(e.xy / (e.z * uLens.xy) * 0.5 + 0.5).z > 0.0) hi = m; else lo = m;
      }
      q = p + d * hi;
      uv = q.xy / (q.z * uLens.xy) * 0.5 + 0.5;
      vec2 e = smoothstep(vec2(0.0), vec2(0.12, 0.08), uv) * smoothstep(vec2(0.0), vec2(0.12, 0.05), 1.0 - uv);
      return vec4(min(textureLod(uImage, uv, 0.0).rgb, vec3(7.0)), e.x * e.y * smoothstep(120.0, 60.0, t));
    }
    last = t;
    t *= 1.22;
  }
  return vec4(0.0);
}
void main() {
  vec3 p = at(vUv);
  ivec2 o = ivec2(gl_FragCoord.xy) & 3;
  float mix_ = (float((o.x * 5 + o.y * 7 + (o.x ^ o.y) * 2) & 15) + 0.5) / 16.0;
  vec3 light = uFine > 0.5 ? air(p, mix_) : vec3(0.0);
  oMirror = vec4(0.0);
  float shows = 1.0 - textureLod(uImage, vUv, 0.0).a;
  if (uFine > 0.5 && abs(shows) > 0.012 && p.z < 120.0) {
    vec3 w = uEye + uRight * p.x + uUp * p.y + uForward * p.z, m = vec3((texture(uNoise, w.xy * 0.9 + uTime * 0.03).rg - 0.5) * 0.022 + (texture(uNoise, w.xy * 5.0).gb - 0.5) * 0.028, 1.0);
    m = normalize(m);
    vec3 v = vec3(dot(m, uRight), dot(m, uUp), dot(m, uForward));
    vec4 hit = seenIn(p, v, mix_);
    vec3 r = reflect(normalize(w - uEye), m);
    oMirror = vec4(hit.a * (hit.rgb - (shows > 0.0 ? mix(BOUNCE, skyColor(r), smoothstep(-0.25, 0.35, r.z)) : vec3(0.0))), hit.a);
  }
  if (p.z > 70.0) { oColor = vec4(light, 1.0); return; }
  vec2 t = 1.0 / vec2(textureSize(uDepth, 0));
  vec3 r = at(vUv + vec2(t.x, 0.0)) - p, l = p - at(vUv - vec2(t.x, 0.0)), u = at(vUv + vec2(0.0, t.y)) - p, d = p - at(vUv - vec2(0.0, t.y));
  vec3 n = normalize(cross(abs(u.z) < abs(d.z) ? u : d, abs(r.z) < abs(l.z) ? r : l));
  if (dot(n, p) > 0.0) n = -n;
  // Sixteen ways to turn, the same in every square of four by four dots: the final pass averages over just such a square, so that no pattern is left.
  float turn = mix_ * 6.2832, sum = 0.0;
  vec2 reach = min(vec2(0.55) / (uLens.xy * p.z) * 0.5, vec2(0.12));
  for (int k = 0; k < 10; ++k) {
    float a = turn + float(k) * 2.4, q = sqrt((float(k) + 0.5) / 10.0);
    vec3 v = at(vUv + vec2(cos(a), sin(a)) * q * reach) - p;
    float m = dot(v, v);
    sum += max(dot(v, n) - 0.012 * p.z - 0.01, 0.0) / (m + 0.02) * max(0.0, 1.0 - m / 0.5);
  }
  float open = clamp(1.0 - sum * 0.17, 0.35, 1.0);
  oColor = vec4(light, mix(open, 1.0, smoothstep(35.0, 70.0, p.z)));
}`;
/** How bright the picture is on the whole: the eye gets used to it, see uUsed in the last pass. */
export const METER_FS = HEAD + `
uniform sampler2D uImage; uniform float uTime; out vec4 oColor;
void main() {
  float sum = 0.0, all = 0.0;
  for (int i = 0; i < 8; ++i) for (int j = 0; j < 8; ++j) {
    vec2 u = (vec2(i, j) + 0.5 + 0.4 * vec2(sin(uTime * 7.0 + float(j)), cos(uTime * 9.0 + float(i)))) / 8.0, q = u - 0.5;
    float k = exp(-dot(q, q) * 5.0);
    sum += k * log2(clamp(dot(textureLod(uImage, u, 0.0).rgb, vec3(0.2126, 0.7152, 0.0722)), 0.004, 6.0)); all += k;
  }
  oColor = vec4(sum / all, 0.0, 0.0, 1.0);
}`;
export const FINAL_FS = HEAD + `
in vec2 vUv;
uniform sampler2D uImage, uBloom, uShade, uMirror, uUsed;
uniform float uCorners, uFine;
uniform vec3 uCool, uWarm; // the colours of the shade and of the light on this map
uniform float uGlow, uHurt, uCalm, uFade, uTime;
out vec4 oColor;
vec3 film(vec3 x) { return clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
  vec2 q = vUv - 0.5;
  float r2 = dot(q, q), split = uGlow * (1.0 - uCalm) * 0.016 * r2 * 2.0;
  vec3 c = vec3(texture(uImage, vUv + q * split).r, texture(uImage, vUv).g, texture(uImage, vUv - q * split).b);
  if (uCorners > 0.0) {
    vec2 t = 1.0 / vec2(textureSize(uShade, 0));
    vec4 around = vec4(0.0);
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) around += texture(uShade, vUv + (vec2(i, j) - 1.5) * t);
    around /= 16.0;
    if (uFine > 0.5) {
      // Sharper: what is brighter than the dots around it gets a little more of it.
      vec2 s = 1.0 / vec2(textureSize(uImage, 0));
      vec3 k = vec3(0.2126, 0.7152, 0.0722);
      float me = dot(texture(uImage, vUv).rgb, k), by = dot(texture(uImage, vUv + vec2(s.x, 0.0)).rgb + texture(uImage, vUv - vec2(s.x, 0.0)).rgb + texture(uImage, vUv + vec2(0.0, s.y)).rgb + texture(uImage, vUv - vec2(0.0, s.y)).rgb, k) * 0.25;
      c *= 1.0 + clamp((me / (1.0 + me) - by / (1.0 + by)) * 1.5, -0.13, 0.16);
      float shows = abs(1.0 - texture(uImage, vUv).a);
      if (shows > 0.004) {
        vec3 m = vec3(0.0);
        for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) m += texture(uMirror, vUv + (vec2(i, j) - 1.5) * t).rgb;
        c = max(c + m / 16.0 * shows, vec3(0.0));
      }
    }
    c *= mix(1.0, around.a, uCorners * (1.0 - smoothstep(1.5, 4.0, max(c.r, max(c.g, c.b))))); // what shines stays bright
    c += around.rgb;
  }
  if (uFine > 0.5) c *= clamp(exp2((-1.75 - texelFetch(uUsed, ivec2(0), 0).r) * 0.30), 0.80, 1.45);
  c += texture(uBloom, vUv).rgb * 0.11;
  float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
  c = mix(c, l * vec3(1.10, 0.74, 0.40), 0.44 * uGlow);
  c = film(c * (0.80 + 0.14 * uGlow));
  float tone = dot(c, vec3(0.3, 0.59, 0.11));
  c = mix(vec3(tone), c, 1.16) * mix(uCool, uWarm, smoothstep(0.05, 0.75, tone));
  c = mix(c, c * c * (3.0 - 2.0 * c), 0.34 + 0.10 * uGlow);
  c *= 1.0 - r2 * mix(0.55, mix(1.25, 0.85, uCalm), uGlow);
  c = mix(c, vec3(0.62, 0.05, 0.02), uHurt * smoothstep(0.12, 0.5, r2) * 0.75);
  c = mix(c, vec3(1.0, 0.82, 0.5), uFade);
  float noise = fract(sin(dot(gl_FragCoord.xy + uTime, vec2(12.9898, 78.233))) * 43758.5453);
  oColor = vec4(pow(c, vec3(1.0 / 2.2)) + (noise - 0.5) / 200.0, 1.0);
}`;
