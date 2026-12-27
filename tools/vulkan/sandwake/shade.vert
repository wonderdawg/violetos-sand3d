#version 450
/* The same shapes laid on the sand along the sun, for their shadows. */
#include "shapes.glsl"
float field(float x, float z) {
  x = clamp(x + 224.0, 0.0, 446.0);
  z = clamp(z + 96.0, 0.0, 1608.0);
  int i = int(z) * MAP_X + int(x);
  float u = fract(x), w = fract(z);
  return mix(mix(elev[i], elev[i + 1], u), mix(elev[i + MAP_X], elev[i + MAP_X + 1], u), w);
}
/* The displaced sand, from the same points the broken bank is drawn with. */
float pressureAt(float x, float z) {
  vec2 p = (vec2(x, z) - rupture.zw) * 3.0;
  if (any(lessThan(p, vec2(0))) || any(greaterThanEqual(p, vec2(BANK_SIDE - 1)))) return 0.0;
  ivec2 i = ivec2(p);
  p -= vec2(i);
  int k = i.y * BANK_SIDE + i.x;
  return mix(mix(bankHeight(k), bankHeight(k + 1), p.x), mix(bankHeight(k + BANK_SIDE), bankHeight(k + BANK_SIDE + 1), p.x), p.y);
}
float broadSwell(float x, float z) {
  float h = 0.0;
  if (lure.z > 0.0 && abs(z - lure.y) < 10.0) {
    float d = distance(vec2(x, z), lure.xy);
    h += 0.11 * max(0.0, 1.0 - d * 0.11) * sine(d * 4.0 + lure.z * 22.0);
  }
  if (beast.z > 0.0 && abs(z - beast.y) < 22.0) {
    float dx = x - beast.x, dz = z - beast.y;
    float a = dx * heading.x + dz * heading.y, b = dx * heading.y - dz * heading.x;
    float d = length(vec2(a < 0.0 ? a * 0.27 : a, b));
    h += beast.z * (1.6 * ss(5.0, 0.0, d) + 0.2 * sine(d * 2.0 - clock.x * 8.0) * ss(8.0, 2.0, d)) * ss(-20.0, -5.0, a);
  }
  if (heading.z > 0.0) {
    float d = distance(vec2(x, z), strike.xy);
    float trail = beast.w - d;
    float front = ss(-1.35, 0.0, trail) * ss(5.0, 0.0, trail) * ss(strike.z + 12.0, strike.z, d);
    h += front * (0.39 + 0.24 * cs(2.5 * trail));
    float amplitude = 0.76 * ss(6.71, 3.5, d) + 0.195 * ss(14.0, 5.0, d);
    h += heading.z * amplitude * (sine(d * 2.31 - heading.w) + 1.0);
  }
  return h;
}
float swell(float x, float z) { return broadSwell(x, z) + (strike.w > 0.5 ? pressureAt(x, z) : 0.0); }
/* Follows the sun from p down to the sand. `clip` first lifts a buried point to the ground. */
vec3 onSand(vec3 p, bool clip) {
  float h = 0.0, y = 0.0;
  for (int n = clip ? -1 : 0; n < int(turns.y); n++) {
    y = field(p.x - lip.x * h, p.z - lip.y * h);
    if (n < 0) p.y = max(p.y, y);
    else if (n == 0) h = max(0.01, p.y - y);
    else if (n < 4) h = mix(h, max(0.02, p.y - y), 0.66);
  }
  vec2 a = p.xz - lip.xy * h;
  return vec3(a.x, y + swell(a.x, a.y), a.y);
}
void main() {
  int q = gl_VertexIndex >> 2, corner = gl_VertexIndex & 3, across = (corner + 1) >> 1 & 1, next = corner >> 1;
  vec4 color;
  vec3 p;
  if (part == PART_TUBES) p = tube(gl_InstanceIndex, gl_VertexIndex, color);
  else if (part == PART_FACES) p = faceCorner(gl_VertexIndex);
  else if (part == PART_CAPE_SHADE) { ivec2 cell = in12(q); p = rec[AT_CAPE + (cell.y + next) * 13 + cell.x + across].xyz; }
  else p = shellPoint(int(word[AT_LEE * 4 + gl_InstanceIndex]) - 1 + next, (q + across) * 2).xyz;
  gl_Position = place(onSand(p, part == PART_HIDE_SHADE));
}
