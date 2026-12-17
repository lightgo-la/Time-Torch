// Shaders of the browser edition (WebGL 2). All positions are in game axes: x north, y east, z up.

const HEAD = `#version 300 es
precision highp float;
precision highp int;
precision highp sampler2DShadow;
precision highp usampler2D;
`;

const LIGHT = `
uniform vec3 uEye, uSun;
uniform mat4 uShadow;
uniform sampler2DShadow uShadowMap;
uniform sampler2D uNoise;
uniform usampler2D uMaze;
uniform vec3 uMazeInfo; // cells per side, west edge, 1 = there is a maze
uniform vec4 uLamps[6]; // place and reach
uniform vec3 uLampColors[6];
uniform int uLampCount;
const float CELL = 4.2;
const vec3 SUN = vec3(1.0, 0.84, 0.62) * 2.35;
const vec3 SKY = vec3(0.46, 0.62, 0.90) * 0.62, BOUNCE = vec3(0.60, 0.45, 0.31) * 0.50;

vec3 skyColor(vec3 d) {
  float h = clamp(d.z, 0.0, 1.0);
  vec3 c = mix(vec3(0.86, 0.87, 0.86), vec3(0.13, 0.30, 0.62), pow(h, 0.5)) * 0.82;
  c += vec3(1.0, 0.72, 0.42) * 0.45 * pow(max(dot(d, uSun), 0.0), 6.0);
  return c;
}
uint wallsAt(ivec2 c) {
  int n = int(uMazeInfo.x);
  return c.x >= 0 && c.y >= 0 && c.x < n && c.y < n ? texelFetch(uMaze, ivec2(c.y, c.x), 0).r : 15u;
}
ivec2 cellAt(vec2 p) { return ivec2(floor(p.x / CELL), floor((p.y - uMazeInfo.y) / CELL)); }
bool insideMaze(vec2 p) { ivec2 c = cellAt(p); return uMazeInfo.z > 0.5 && c.x >= 0 && c.y >= 0 && c.x < int(uMazeInfo.x) && c.y < int(uMazeInfo.x); }

float shade(vec3 p, vec3 n) {
  vec4 s = uShadow * vec4(p + n * 0.05, 1.0);
  vec3 q = s.xyz * 0.5 + 0.5;
  vec2 edge = abs(s.xy);
  if (max(edge.x, edge.y) > 0.98 || q.z > 1.0) return 1.0;
  float t = 1.0 / float(textureSize(uShadowMap, 0).x), sum = 0.0;
  for (int i = -1; i <= 1; ++i) for (int j = -1; j <= 1; ++j) sum += texture(uShadowMap, vec3(q.xy + vec2(i, j) * t * 1.1, q.z - 0.0009));
  return mix(sum / 9.0, 1.0, smoothstep(0.85, 0.98, max(edge.x, edge.y)));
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
vec3 lit(vec3 p, vec3 n, vec3 albedo, float rough, float metal, float open) {
  vec3 v = normalize(uEye - p), h = normalize(v + uSun), f0 = mix(vec3(0.04), albedo, metal);
  float nl = max(dot(n, uSun), 0.0), nv = max(dot(n, v), 0.02), nh = max(dot(n, h), 0.0);
  float s = nl > 0.0 ? shade(p, n) : 0.0, a = rough * rough, a2 = a * a, d = a2 / (3.1416 * pow(nh * nh * (a2 - 1.0) + 1.0, 2.0));
  vec3 fresnel = f0 + (1.0 - f0) * pow(1.0 - nv, 5.0) * (1.0 - rough * 0.8);
  vec3 c = SUN * nl * s * (albedo * (1.0 - metal) * 0.318 * 3.1 + f0 * min(d, 12.0) * 0.25);
  vec3 ambient = mix(BOUNCE, SKY, n.z * 0.5 + 0.5) * open;
  c += ambient * albedo * (1.0 - metal);
  vec3 r = reflect(-v, n);
  c += fresnel * mix(BOUNCE, skyColor(r), smoothstep(-0.25, 0.35, r.z)) * open * mix(1.0, 0.35, rough);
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
vec3 haze(vec3 c, vec3 p) {
  vec3 d = p - uEye;
  float l = length(d);
  return mix(c, skyColor(vec3(normalize(d).xy, 0.06)) * 0.92, 1.0 - exp(-l * 0.0021 - l * l * 0.0000022));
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
uniform float uTrim;
out vec4 oColor;

float line(float at, float size, float width) { // 1 on the joints of a grid, soft at a distance
  float d = (0.5 - abs(fract(at / size) - 0.5)) * size, w = fwidth(at);
  return (1.0 - smoothstep(width, width + w * 1.2, d)) * clamp(width / max(w, 1e-4) * 1.5, 0.0, 1.0);
}
void main() {
  vec3 n = vNormal, p = vPos, c = vec3(0.5), glow = vec3(0.0);
  float rough = 0.85, metal = 0.0, open = 1.0;
  if (vKind == 0 || vKind == 7) { // concrete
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
      glow = vec3(1.0, 0.42, 0.09) * c * exp(-t * t * 9.0) * 0.95 * uTrim;
    }
    n = normalize(n + (vec3(texture(uNoise, u * 0.9).g, texture(uNoise, u * 0.9 + 0.5).g, texture(uNoise, u * 0.9 + 0.25).g) - 0.5) * 0.14);
    open = corner(p, vNormal);
  } else if (vKind == 1 || vKind == 2) { // paving
    vec2 s = vKind == 1 ? vec2(1.05, 0.7) : vec2(1.4, 1.4), u = p.xy;
    float row = floor(u.x / s.x);
    u.y += mod(row, 2.0) * s.y * 0.5;
    vec2 id = floor(u / s);
    float tone = fract(sin(dot(id, vec2(12.9898, 78.233))) * 43758.5453), big = texture(uNoise, p.xy * 0.045).r, fine = texture(uNoise, p.xy * 1.3).g;
    c = (vKind == 1 ? vec3(0.34, 0.305, 0.27) : vec3(0.45, 0.43, 0.40)) * (0.84 + 0.26 * tone) * (0.72 + 0.5 * big) * (0.9 + 0.2 * fine);
    c *= 1.0 - 0.6 * max(line(u.x, s.x, 0.011), line(u.y, s.y, 0.011));
    rough = mix(0.85, 0.42, smoothstep(0.56, 0.72, big));
    open = corner(p, vNormal);
  } else if (vKind == 3) { // grass
    float a = texture(uNoise, p.xy * 0.013).r, b = texture(uNoise, p.xy * 0.35).b, f = texture(uNoise, p.xy * 2.7).g;
    c = mix(vec3(0.17, 0.25, 0.07), vec3(0.30, 0.33, 0.11), a) * (0.7 + 0.35 * b + 0.3 * f);
    rough = 1.0;
  } else if (vKind == 4) c = vec3(0.075, 0.07, 0.066);
  else if (vKind == 5) { c = vec3(0.3, 0.18, 0.06); glow = vec3(1.0, 0.40, 0.06) * 2.5 * uTrim; }
  else if (vKind == 6) { // houses: windows on a grid, every house has its own rhythm
    c = vColor.rgb;
    if (abs(n.z) < 0.5) {
      float along = abs(n.x) > 0.5 ? p.y : p.x;
      vec2 size = vec2(1.9 + vColor.a * 2.2, 3.4), q = vec2(along, p.z - 1.0), id = floor(q / size), f = fract(q / size);
      float w = max(fwidth(q.x) / size.x, fwidth(q.y) / size.y), soft = clamp(w * 1.5, 0.01, 0.3);
      vec2 m = vColor.a > 0.6 ? vec2(0.03, 0.24) : vec2(0.2, 0.22);
      float pane = smoothstep(m.x, m.x + soft, f.x) * smoothstep(m.x, m.x + soft, 1.0 - f.x) * smoothstep(m.y, m.y + soft, f.y) * smoothstep(m.y * 0.6, m.y * 0.6 + soft, 1.0 - f.y) * step(0.0, id.y);
      float one = fract(sin(dot(id + floor(p.xy * n.yx * 0.01), vec2(41.3, 289.1))) * 9137.7);
      vec3 glass = mix(vec3(0.05, 0.07, 0.09), vec3(0.36, 0.30, 0.20), step(0.78, one) * 0.6) * (0.7 + 0.6 * one);
      c = mix(c, glass, pane * (1.0 - smoothstep(0.25, 0.8, w)) + 0.45 * smoothstep(0.25, 0.8, w));
      rough = mix(0.9, 0.12, pane);
    }
    open = smoothstep(-6.0, 14.0, p.z) * 0.5 + 0.5;
  } else { // streets and squares of the city
    c = vec3(0.21, 0.21, 0.22) * (0.8 + 0.4 * texture(uNoise, p.xy * 0.03).r);
  }
  oColor = vec4(haze(lit(p, n, c, rough, metal, open) + glow, p), 1.0);
}`;

// ---- everything that moves: instances of a few meshes ------------------------------------------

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
    c = mix(c, mix(vec3(1.08, 1.02, 0.94), vec3(0.52, 0.56, 0.63), dark), cloud * 0.88);
  }
  c += vec3(1.0, 0.85, 0.6) * 14.0 * smoothstep(0.9994, 0.9998, dot(d, uSun));
  oColor = vec4(c, 1.0);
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
export const SIGN_FS = HEAD + `
in vec2 vUv;
uniform sampler2D uImage;
out vec4 oColor;
void main() { vec4 t = texture(uImage, vec2(vUv.x, 1.0 - vUv.y)); if (t.a < 0.4) discard; oColor = vec4(t.rgb * t.rgb * 1.7, 1.0); }`;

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
export const FINAL_FS = HEAD + `
in vec2 vUv;
uniform sampler2D uImage, uBloom;
uniform float uGlow, uHurt, uCalm, uFade, uTime;
out vec4 oColor;
vec3 film(vec3 x) { return clamp(x * (2.51 * x + 0.03) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0); }
void main() {
  vec2 q = vUv - 0.5;
  float r2 = dot(q, q), split = uGlow * (1.0 - uCalm) * 0.016 * r2 * 2.0;
  vec3 c = vec3(texture(uImage, vUv + q * split).r, texture(uImage, vUv).g, texture(uImage, vUv - q * split).b) + texture(uBloom, vUv).rgb * 0.11;
  float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
  c = mix(c, l * vec3(1.12, 0.74, 0.38), 0.66 * uGlow);
  c = film(c * 0.80);
  c = mix(vec3(dot(c, vec3(0.3, 0.59, 0.11))), c, 1.08);
  c *= 1.0 - r2 * mix(0.55, mix(1.25, 0.85, uCalm), uGlow);
  c = mix(c, vec3(0.62, 0.05, 0.02), uHurt * smoothstep(0.12, 0.5, r2) * 0.75);
  c = mix(c, vec3(1.0, 0.82, 0.5), uFade);
  float noise = fract(sin(dot(gl_FragCoord.xy + uTime, vec2(12.9898, 78.233))) * 43758.5453);
  oColor = vec4(pow(c, vec3(1.0 / 2.2)) + (noise - 0.5) / 200.0, 1.0);
}`;
