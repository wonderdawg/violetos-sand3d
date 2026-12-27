/* Shapes that are both seen and laid on the sand as shadows. */
#include "world.glsl"
/* The eight corners around a limb: the reference's cosine and sine. */
const vec2 around[9] = vec2[](vec2(1.0000000, 0.0000000), vec2(0.7078125, 0.7078125), vec2(0.0000000, 1.0000000), vec2(-0.7078125, 0.7078125), vec2(-1.0000000, -0.0000000), vec2(-0.7078125, -0.7078125), vec2(-0.0000000, -1.0000000), vec2(0.7078125, -0.7078125), vec2(1.0000000, 0.0000000));
/* Eight-sided limbs, hoses and fittings: one record each. */
vec3 tube(int instance, int vertex, out vec4 color) {
  int at = AT_TUBES + instance * 2, side = vertex / 6 + 1, part = vertex % 6;
  vec4 a = rec[at], b = rec[at + 1];
  uint info = floatBitsToUint(b.w);
  vec3 p = a.xyz, q = b.xyz;
  vec2 radius = unpackUnorm2x16(floatBitsToUint(a.w));
  vec3 dir = unit(q - p), x = unit(cross(dir, abs(dir.z) > 0.88 ? vec3(0, 1, 0) : vec3(0, 0, 1))), z = cross(x, dir);
  /* part: 0 1 = start and end at the side's first edge, 2 3 = its second edge, 4 5 = the axis */
  vec2 c = around[part < 2 ? side - 1 : side];
  vec3 n = x * c.x + z * c.y;
  bool far = (part & 1) == 1;
  vec3 v = far ? q : p;
  if (part < 4) v += n * (far ? radius.y : radius.x);
  c = around[side];
  n = x * c.x + z * c.y;
  float l = dot(n, vec3(0.82, 0.47, 0.37));
  color = vec4(rec[AT_CLOTH + int(info & 15u) * 8 + int(clamp(2.66 + l * 3.88 + 1.36 * ss(-0.64, -0.04, n.z), 0.0, 7.0))].rgb, info >> 4) / 255.0;
  return v;
}
/* A point of the worm's shell, and its light: ring i, j of worm.z around. */
vec4 shellPoint(int i, int j) {
  int at = AT_SHELL * 4 + (i * 57 + j) * 2;
  uvec2 v = uvec2(word[at], word[at + 1]);
  return vec4(rec[AT_RINGS + i * 3].xyz, 0) + vec4(ivec4(v.x << 16, v.x, v.y << 16, v.y) >> 16) * (vec4(vec3(SHELL_REACH), 256) / 32767.0);
}
