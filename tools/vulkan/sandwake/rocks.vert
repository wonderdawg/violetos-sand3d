#version 450
/* Weathered columns and scree. Their corners are finished once per rock; only the light and the haze change. */
#include "world.glsl"
layout(std430, set = 0, binding = 10) readonly buffer Rocks { vec4 corners[]; }; /* from the foot; light, + 1000 on a low side */
layout(location = 0) out vec4 mineral; /* around, up, light, mist */
layout(location = 1) flat out vec4 color; /* alpha: 0 = basalt, 1 = this colour */
void main() {
  int at = AT_ROCKS + gl_InstanceIndex * 2, corner = gl_VertexIndex & 3;
  vec4 a = rec[at], b = rec[at + 1], p = corners[floatBitsToInt(b.x) + gl_VertexIndex];
  uint shape = floatBitsToUint(b.z);
  bool tip = part == PART_FLAT ? corner == 2 : gl_VertexIndex >= 576;
  int n = int(shape & 31u), top = n * int(shape >> 5), k = gl_VertexIndex >= 576 ? gl_VertexIndex - 576 : gl_VertexIndex & 31;
  color = vec4(0);
  if (part == PART_FLAT) {
    bool low = p.w >= 1000.0;
    k = (gl_VertexIndex >> 2) - top;
    if (k < 0) {
      color = vec4(haze(rock(int(low ? p.w - 1000.0 : p.w)), depthOf(a.xyz)), 1);
      if (low) color.rgb = tint(color.rgb, rock(8), 0.11);
    }
    k += min(corner, 1);
  }
  p.xyz += a.xyz;
  gl_Position = place(p.xyz);
  mineral = vec4(6.28 * a.w * float(k) / float(n) + b.y - (tip ? 0.44 : 0.0), p.y + b.w, p.w, mist(gl_Position.w));
}
