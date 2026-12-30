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
uniform mat4 uShadow, uShadowFar; // near the camera, and the whole district
uniform sampler2DShadow uShadowMap, uShadowFarMap;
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

vec3 skyColor(vec3 d) {
  float h = clamp(d.z, 0.0, 1.0);
  vec3 c = mix(uHorizon, uZenith, pow(h, 0.5)) * 0.82;
  c += uHalo * pow(max(dot(d, uSun), 0.0), 6.0);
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
  for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) sum += texture(uShadowMap, vec3(q.xy + vec2(i, j) * t * 1.1, q.z - 0.00014));
  sum /= 9.0;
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
  if (room >= 0) c += roomLight(room, p, n, v, albedo * (1.0 - metal * 0.6), f0, rough) + fresnel * uRoomLights[room] * mix(0.3, 0.08, rough);
  else {
    vec3 ambient = mix(BOUNCE, SKY, n.z * 0.5 + 0.5) * open;
    c += ambient * albedo * (1.0 - metal);
    c += fresnel * mix(BOUNCE, skyColor(r), smoothstep(-0.25, 0.35, r.z)) * open * mix(1.0, 0.35, rough);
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
      c += lamps * vec3(1.0, 0.70, 0.40) * 17.0 / (2.0 + l2) * pow(max(0.0, 1.0 - l / 24.0), 1.5) * (albedo * (1.0 - metal) * (0.12 + 0.88 * max(dot(m, b), 0.0)) + f0 * pow(max(dot(m, normalize(vec3(v.xy * side, v.z) + b)), 0.0), mix(160.0, 10.0, rough)) * 3.0);
    }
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
  return (style == 0 || style == 2 ? vec3(0.44, 0.21, 0.14) : vec3(0.42, 0.41, 0.39)) * (0.40 + 0.55 * g + 0.5 * f);
}
vec3 haze(vec3 c, vec3 p) {
  vec3 d = p - uEye;
  float l = length(d);
  return mix(c, skyColor(vec3(normalize(d).xy, 0.06)) * 0.92, 1.0 - exp(-l * mix(0.0007 * uWeather.x, 0.010, uNight) - l * l * 0.0000011));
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
vec3 grass(vec2 p, inout vec3 n, out float rough) {
  float big = texture(uNoise, p * 0.011).r, mid = texture(uNoise, p * 0.09 + 0.3).r, f = texture(uNoise, vec2(p.x * 2.1, p.y * 0.9)).g, g = texture(uNoise, vec2(p.x * 0.8, p.y * 2.3) + 0.4).g, soft = clamp(1.0 - max(fwidth(p.x), fwidth(p.y)) * 6.0, 0.0, 1.0);
  vec3 c = mix(uGrassA, uGrassB, big * 0.6 + mid * 0.4);
  c = mix(c, uGrassC, smoothstep(0.58, 0.80, mid) * 0.4);
  n = normalize(n + vec3(f - 0.5, g - 0.5, 0.0) * 0.9 * soft);
  rough = 0.95;
  return c * (1.0 + (f + g - 1.0) * 1.1 * soft);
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
  float tyre = exp(-pow((abs(across - 3.5) - 0.85) / 0.55, 2.0)) * step(across, 7.0), puddle = smoothstep(0.66 - 0.20 * uWeather.z, 0.72 - 0.16 * uWeather.z, texture(uNoise, p * 0.037 + 0.31).r + mid * 0.06) * (1.0 - tyre * 0.5);
  vec3 c = mix(vec3(0.095, 0.097, 0.103), vec3(0.15, 0.15, 0.152), big * 0.7 + mid * 0.3) * (1.0 - tyre * 0.22) * (1.0 + (grain - 0.5) * 0.5 * soft);
  float crack = smoothstep(0.012, 0.0, abs(texture(uNoise, p * 0.02 + 0.7).b - 0.5)) * smoothstep(0.5, 0.62, big);
  c *= (1.0 - crack * 0.5 * soft) * (1.0 - puddle * 0.45);
  rough = mix(mix(0.86, 0.70, tyre) - 0.45 * uWeather.z, 0.07, puddle);
  c *= 1.0 - 0.45 * uWeather.z;
  if (uWeather.y > 0.0) c = snowy(c, p, (1.0 - 0.8 * tyre) * smoothstep(1.5, 6.5, across + mid * 2.0), rough);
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
    if (vKind == 13) {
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
  } else if (vKind == 10) { float f = texture(uNoise, p.xy * 0.05).r; c = mix(uSand, uSand * vec3(1.26, 1.32, 1.36), f) * (0.86 + 0.28 * texture(uNoise, p.xy * 1.7).g); rough = 0.95; }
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
  oColor = vec4(haze(lit(p, n, c, rough, metal, open) + glow, p), 1.0);
}`;

// ---- everything that moves: instances of a few meshes ------------------------------------------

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
  vec2 wc = vec2(abs(fu - bw * 0.5), abs(cz - (z0 + z1) * 0.5)), dd = vec2(hw, (z1 - z0) * 0.5) - wc;
  float d = min(dd.x, dd.y), fw = ground ? 7.0 : 5.5;
  // Close by one looks and shoots through the glass into the rooms, on the floors that are there.
  float open = fl < 1.5 && vPlace.z < 0.5 && d > fw && cz < 316.0 && abs(u - W * 0.5) < W * 0.5 - 30.0 ? smoothstep(uGlass, uGlass - 5.0, distance(vPos, uEye)) : 0.0;
`;
export const HOUSE_FS = HEAD + LIGHT + `
uniform float uGlass; // so far the windows are open
in vec3 vPos;
flat in vec3 vNormal;
flat in vec4 vPlace, vSize, vColor;
flat in float vCut;
out vec4 oColor;
float one(vec2 p) { vec3 q = fract(vec3(p.xyx) * 0.1031); q += dot(q, q.yzx + 33.33); return fract((q.x + q.y) * q.z); }
void main() {
  vec3 N = vNormal, C = vColor.rgb, v = normalize(uEye - vPos);
  int style = int(vSize.z + 0.5);
  if (vCut > 0.5) { vec3 c = torn(style, vPos, N); oColor = vec4(haze(lit(vPos, N, c, 0.95, 0.0, 0.75), vPos), 1.0); return; }
  if (style == 4 || N.z > 0.5) { // roofs and the edge around them
    float f = texture(uNoise, vPos.xy * 0.05).r;
    vec3 c = C;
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
  if (style == 0 || style == 2 || ground) mull = 1.0 - smoothstep(2.0, 2.0 + aa, abs(fu - bw * 0.5));
  if (style == 2) mull = max(mull, 1.0 - smoothstep(2.0, 2.0 + aa, abs(cz - mix(z0, z1, 0.62))));
  if (mull < 0.5 && open > 0.02 + 0.96 * fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))))) discard;
  frame = clamp(frame + mull * win, 0.0, 1.0);
  vec2 id = vec2(ci + (xf ? 7.0 : 0.0) + s * 31.0 + seed * 13.0, fl + seed * 5.0 + floor(vPlace.z));
  float r1 = one(id), r2 = one(id + 19.7), r3 = one(id + 47.1);

  // Rooms: the view ray is followed into a box behind every window.
  vec3 R = -v, ray = vec3(dot(R, U), R.z, max(0.05, -dot(R, N))), pos = vec3(fu, cz, 0.0), hi = vec3(bw, FH, ground ? 620.0 : 420.0);
  vec3 safe = mix(ray, vec3(1e-4) * (step(vec3(0.0), ray) * 2.0 - 1.0), lessThan(abs(ray), vec3(1e-4))), t3 = (hi * step(vec3(0.0), ray) - pos) / safe;
  float t = min(t3.x, min(t3.y, t3.z));
  vec3 h = pos + ray * t, wall = mix(vec3(0.55, 0.50, 0.43), vec3(0.36, 0.42, 0.48), r2);
  bool back = t == t3.z, flat_ = !back && t == t3.y;
  vec3 room = back ? wall * 0.85 : flat_ ? (ray.y > 0.0 ? vec3(0.75, 0.74, 0.70) : vec3(0.22, 0.15, 0.10)) : wall;
  if (back && one(vec2(floor(h.x / 45.0), r1 * 90.0)) > 0.35 && h.y < (ground ? 150.0 : 110.0 + r3 * 50.0)) room = mix(room, vec3(0.16, 0.12, 0.10) + r3 * 0.12, 0.8);
  if (ground && !flat_ && h.y < 236.0) { // shelves with goods
    vec2 sc = vec2((back ? h.x : h.z) / 15.0, h.y / 47.0), si = floor(sc), sf = sc - si;
    float g1 = one(si + id * 3.0 + (back ? 0.0 : 50.0)), g2 = one(si + id * 3.0 + 77.0);
    vec3 goods = mix(vec3(0.30, 0.24, 0.18), 0.26 + 0.24 * cos(6.283 * (g1 * 0.45 + r2 + vec3(0.0, 0.3, 0.6))), 0.6) * (0.25 + g2 * 0.4);
    room = mix(room * 0.55, goods, step(sf.y, 0.55 + g2 * 0.3) * step(abs(sf.x - 0.5), 0.46) * step(0.05, g1));
    room = mix(room, vec3(0.30, 0.22, 0.15), step(0.93, sf.y));
  }
  float on = step(r1, ground ? 0.85 : vColor.a), lamp = flat_ && ray.y > 0.0 ? smoothstep(70.0, 30.0, length(vec2(h.x - bw * 0.5, h.z - hi.z * 0.5))) : 0.0;
  vec3 warm = mix(vec3(1.0, 0.72, 0.42), vec3(0.85, 0.92, 1.0), step(0.7, r2)), inside = room * (1.0 - h.z / hi.z * 0.55) * mix(0.10, 1.0, on);
  float blind = ground ? 0.0 : step(0.45, r3) * step(z1 - (z1 - z0) * fract(r3 * 7.3) * 0.75, cz) * (style == 1 ? 0.6 : 1.0);
  inside = mix(inside, vec3(0.62, 0.60, 0.55) * (0.8 + 0.2 * step(0.5, fract(cz / 9.0))) * mix(0.35, 0.75, on), blind);
  inside *= smoothstep(0.0, 26.0, z1 - cz) * 0.6 + 0.4;
  inside = mix(vec3(0.10, 0.12, 0.14), inside, close * 0.85 + 0.15);

  vec3 wcol = C, glow = vec3(0.0);
  float rough = 0.82, grime = texture(uNoise, vec2(u, z) * 0.0009 + seed * 0.13).r, fine = texture(uNoise, vec2(u, z) * 0.006 + seed).b;
  if (style == 2) { // bricks
    vec2 bq = vec2(u / 24.0, z / 8.0);
    bq.x += 0.5 * mod(floor(bq.y), 2.0);
    vec2 bi = floor(bq), bf = (bq - bi) * vec2(24.0, 8.0), be = min(bf, vec2(24.0, 8.0) - bf);
    float bn = clamp(1.0 - aa / 2.2, 0.0, 1.0);
    wcol *= 1.0 + (one(bi) - 0.5) * 0.45 * bn;
    wcol = mix(wcol, vec3(0.42, 0.39, 0.35), (1.0 - smoothstep(0.3, 0.9, min(be.x, be.y))) * bn * 0.8);
    rough = 0.9;
  } else if (style == 0) wcol *= 1.0 + (fine - 0.5) * 0.14;
  else { float jd = min(min(fu, bw - fu), min(cz, FH - cz)); wcol *= 1.0 - (1.0 - smoothstep(0.8, 2.0 + aa, jd)) * 0.5 * close; wcol *= 1.0 + (fine - 0.5) * 0.12; }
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
  vec3 edge = style == 0 ? vec3(0.72, 0.71, 0.68) : style == 2 ? vec3(0.09, 0.10, 0.10) : vec3(0.05, 0.055, 0.06);
  float g = win * (1.0 - frame), rim = smoothstep(7.0, 0.0, abs(d)) * close * (1.0 - g);
  vec3 c = mix(mix(wcol, edge, frame), inside * 0.45, g);
  glow += g * (inside * on * warm * (ground ? 1.3 : 0.9) + lamp * on * warm * 4.0) * close + g * on * warm * 0.16 * (1.0 - close);
  vec3 n = N + (dd.x < dd.y ? U * sign(fu - bw * 0.5) : vec3(0.0, 0.0, sign(cz - (z0 + z1) * 0.5))) * rim * 0.5 * (style == 1 ? 0.3 : 1.0) + (U * (r2 - 0.5) + vec3(0.0, 0.0, r3 - 0.5)) * g * 0.014;
  // A window lies behind the wall: its upper and one side edge are in shadow.
  c *= 1.0 - 0.45 * g * (1.0 - smoothstep(0.0, 16.0, z1 - cz)) * close;
  oColor = vec4(haze(lit(vPos, normalize(n), c, mix(mix(rough, 0.4, frame), 0.07, g), 0.0, smoothstep(-4.0, 10.0, vPos.z) * 0.4 + 0.6) + glow, vPos), 1.0);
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
out vec4 oColor;
void main() {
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
  if (vOf == 6 || vOf == 2 || vOf == 8) {
    vec3 v = normalize(uEye - vPos), r = reflect(-v, n);
    seen += (0.05 + 0.75 * pow(1.0 - max(dot(n, v), 0.0), 4.0)) * street(r) * open;
  }
  oColor = vec4(haze(seen + glow, vPos), 1.0);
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
mat3x4 bone(uint b, int row) { int k = int(b) * 3; return mat3x4(texelFetch(uBones, ivec2(k, row), 0), texelFetch(uBones, ivec2(k + 1, row), 0), texelFetch(uBones, ivec2(k + 2, row), 0)); }
`;
export const BODY_VS = HEAD + BONES + `
out vec3 vPos, vNormal, vRest, vRestNormal;
out vec2 vMore;
flat out int vRow;
void main() {
  vRow = uFirst + gl_InstanceID;
  mat3x4 m = bone(aBones.x, vRow) * aWeights.x + bone(aBones.y, vRow) * aWeights.y;
  vPos = vec4(aPos, 1.0) * m;
  vNormal = vec4(aNormal, 0.0) * m;
  vRest = aPos; vRestNormal = aNormal; vMore = aMore;
  gl_Position = uView * vec4(vPos, 1.0);
}`;
export const SHADOW_BODY_VS = HEAD + BONES + `
void main() {
  int row = uFirst + gl_InstanceID;
  gl_Position = uView * vec4(vec4(aPos, 1.0) * (bone(aBones.x, row) * aWeights.x + bone(aBones.y, row) * aWeights.y), 1.0);
}`;
export const BODY_FS = HEAD + LIGHT + `
in vec3 vPos, vNormal, vRest, vRestNormal;
in vec2 vMore;
flat in int vRow;
uniform highp sampler2D uBones;
uniform int uKind; // 0 body of a person, 1 machine, 2 head of a person, 3 head of a machine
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
    const vec3 H = vec3(0.012, 0.0, 1.648);
    vec3 q = p - H;
    float fine = min(length(uEye - vPos) * 0.0012, 0.004); // about one dot
    if (vMore.x > 0.0) {
      c = D.rgb;
      float s = texture(uNoise, vec2(atan(p.y, q.x + 0.02) * 2.6 + q.z * 2.0, q.z * 0.9)).g;
      c *= 0.55 + 0.9 * s;
      n = normalize(n + (s - 0.5) * 0.4);
      rough = 0.42;
    } else {
      c = E.rgb; rough = 0.48;
      vec2 e = vec2(y - 0.031, q.z - 0.008);
      float spot = length(e * vec2(1.0, 1.25));
      c = mix(c, c * vec3(1.06, 0.80, 0.74), exp(-dot(vec2(y - 0.040, q.z + 0.022), vec2(y - 0.040, q.z + 0.022)) * 2600.0) * 0.6 * step(0.03, q.x));
      if (E.w > 0.5) c *= 1.0 - 0.62 * exp(-dot(e, e) * 3800.0) * step(0.03, q.x); // hollow eyes
      if (q.x > 0.05) {
        float lid = 0.0068 * (1.0 - e.x * e.x / 0.000289), f = fine;
        if (lid > 0.0 && e.y < 0.012) {
          float eye_ = smoothstep(lid + f, lid - f, e.y) * smoothstep(-lid * 0.85 - f, -lid * 0.85 + f, e.y);
          vec3 w = spot < 0.0030 ? vec3(0.01) : spot < 0.0064 ? vec3(0.07, 0.13, 0.09) : vec3(0.50, 0.46, 0.43);
          c = mix(c * 0.86, w * smoothstep(lid + 0.001, lid - 0.005, e.y), eye_);
          if (E.w > 0.5) glow = (E.w > 1.5 ? vec3(9.0, 0.35, 0.12) : vec3(5.0, 2.6, 0.5)) * eye_;
          rough = mix(rough, 0.12, eye_);
          c *= 1.0 - 0.8 * smoothstep(0.0012 + f, 0.0004, abs(e.y - lid));
        }
        float brow = smoothstep(0.0042, 0.0015, abs(q.z - 0.0295 + (y - 0.03) * (y - 0.03) * 8.0)) * smoothstep(0.009, 0.014, y) * smoothstep(0.052, 0.044, y);
        c = mix(c, D.rgb * 0.8, brow * 0.85);
        float mouth = length(vec2(q.y / 0.0215, (q.z + 0.0512) / 0.0088));
        c = mix(c, c * vec3(0.95, 0.52, 0.50), smoothstep(1.05, 0.75, mouth));
        c *= 1.0 - 0.6 * smoothstep(0.0016, 0.0004, abs(q.z + 0.0510 - q.y * q.y * 3.0)) * step(abs(q.y), 0.021);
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
      if (!plate && q.x > 0.0 && abs(q.z - 0.006) < 0.022) { glow = X.rgb * (0.55 + 0.9 * exp(-q.y * q.y * 900.0)); c = vec3(0.01); rough = 0.1; }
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
void main() {
  vec2 q = vUv * 2.0 - 1.0;
  vec3 d = normalize(uForward + uRight * q.x * uLens.x + uUp * q.y * uLens.y), c = skyColor(d);
  if (d.z > 0.0) {
    vec2 u = d.xy / (d.z + 0.12) * 0.11 + uTime * 0.0006;
    float a = texture(uNoise, u).r * 0.62 + texture(uNoise, u * 2.7 + 0.3).r * 0.26 + texture(uNoise, u * 7.0).b * 0.12;
    float cloud = smoothstep(0.50, 0.72, a) * smoothstep(0.0, 0.22, d.z), dark = smoothstep(0.60, 0.85, a);
    c = mix(c, mix(vec3(1.08, 1.02, 0.94), vec3(0.52, 0.56, 0.63), dark) * uClouds, cloud * 0.88 * (1.0 - 0.8 * uNight));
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
/** Corners and the ground under things get less light: how much of the half sphere over a point is covered nearby. */
export const AO_FS = HEAD + `
in vec2 vUv;
uniform highp sampler2D uDepth;
uniform vec3 uLens; // width and height of the picture one metre away, height of a dot
out vec4 oColor;
// The middle of a dot here lies between four dots of the depths: always take the same one of them and its own place, or the walls get stripes.
vec3 at(vec2 uv) {
  vec2 size = vec2(textureSize(uDepth, 0));
  ivec2 dot = ivec2(clamp(floor(uv * size + 0.25), vec2(0.0), size - 1.0));
  uv = (vec2(dot) + 0.5) / size;
  float d = texelFetch(uDepth, dot, 0).r * 2.0 - 1.0, z = 2.0 * 0.1 * 1700.0 / (1700.1 - d * 1699.9);
  return vec3((uv * 2.0 - 1.0) * uLens.xy * z, z);
}
void main() {
  vec3 p = at(vUv);
  if (p.z > 70.0) { oColor = vec4(1.0); return; }
  vec2 t = 1.0 / vec2(textureSize(uDepth, 0));
  vec3 r = at(vUv + vec2(t.x, 0.0)) - p, l = p - at(vUv - vec2(t.x, 0.0)), u = at(vUv + vec2(0.0, t.y)) - p, d = p - at(vUv - vec2(0.0, t.y));
  vec3 n = normalize(cross(abs(u.z) < abs(d.z) ? u : d, abs(r.z) < abs(l.z) ? r : l));
  if (dot(n, p) > 0.0) n = -n;
  // Sixteen ways to turn, the same in every square of four by four dots: the final pass averages over just such a square, so that no pattern is left.
  ivec2 o = ivec2(gl_FragCoord.xy) & 3;
  float turn = float((o.x * 5 + o.y * 7 + (o.x ^ o.y) * 2) & 15) * 0.3927, sum = 0.0;
  vec2 reach = min(vec2(0.55) / (uLens.xy * p.z) * 0.5, vec2(0.12));
  for (int k = 0; k < 10; ++k) {
    float a = turn + float(k) * 2.4, q = sqrt((float(k) + 0.5) / 10.0);
    vec3 v = at(vUv + vec2(cos(a), sin(a)) * q * reach) - p;
    float m = dot(v, v);
    sum += max(dot(v, n) - 0.012 * p.z - 0.01, 0.0) / (m + 0.02) * max(0.0, 1.0 - m / 0.5);
  }
  float open = clamp(1.0 - sum * 0.17, 0.35, 1.0);
  oColor = vec4(vec3(mix(open, 1.0, smoothstep(35.0, 70.0, p.z))), 1.0);
}`;
export const FINAL_FS = HEAD + `
in vec2 vUv;
uniform sampler2D uImage, uBloom, uShade;
uniform float uCorners;
uniform float uGlow, uHurt, uCalm, uFade, uTime;
out vec4 oColor;
vec3 film(vec3 x) { return clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
  vec2 q = vUv - 0.5;
  float r2 = dot(q, q), split = uGlow * (1.0 - uCalm) * 0.016 * r2 * 2.0;
  vec3 c = vec3(texture(uImage, vUv + q * split).r, texture(uImage, vUv).g, texture(uImage, vUv - q * split).b);
  if (uCorners > 0.0) {
    vec2 t = 1.0 / vec2(textureSize(uShade, 0));
    float open = 0.0;
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) open += texture(uShade, vUv + (vec2(i, j) - 1.5) * t).r;
    c *= mix(1.0, open / 16.0, uCorners * (1.0 - smoothstep(1.5, 4.0, max(c.r, max(c.g, c.b))))); // what shines stays bright
  }
  c += texture(uBloom, vUv).rgb * 0.11;
  float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
  c = mix(c, l * vec3(1.10, 0.74, 0.40), 0.44 * uGlow);
  c = film(c * (0.80 + 0.14 * uGlow));
  c = mix(vec3(dot(c, vec3(0.3, 0.59, 0.11))), c, 1.06);
  c = mix(c, c * c * (3.0 - 2.0 * c), 0.22 + 0.16 * uGlow);
  c *= 1.0 - r2 * mix(0.55, mix(1.25, 0.85, uCalm), uGlow);
  c = mix(c, vec3(0.62, 0.05, 0.02), uHurt * smoothstep(0.12, 0.5, r2) * 0.75);
  c = mix(c, vec3(1.0, 0.82, 0.5), uFade);
  float noise = fract(sin(dot(gl_FragCoord.xy + uTime, vec2(12.9898, 78.233))) * 43758.5453);
  oColor = vec4(pow(c, vec3(1.0 / 2.2)) + (noise - 0.5) / 200.0, 1.0);
}`;
