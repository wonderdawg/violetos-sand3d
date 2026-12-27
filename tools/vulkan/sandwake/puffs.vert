#version 450
/* Lobed sand clouds. The quad sits at the cloud's nearest point, so hidden clouds never shade. */
#include "world.glsl"
layout(location = 0) out vec2 at;
layout(location = 1) flat out vec3 lobe; /* distance, radius, tilt */
layout(location = 2) flat out vec4 color;
void main() {
  int i = AT_PUFFS + (gl_VertexIndex >> 2) * 2, corner = gl_VertexIndex & 3;
  vec4 a = rec[i], b = rec[i + 1];
  at = vec2((corner + 1) >> 1 & 1, corner >> 1) * 2.0 - 1.0;
  lobe = vec3(a.z, b.y, b.z);
  color = vec4(rgb(floatBitsToUint(b.w)), DUST) / 255.0;
  gl_Position = screen(a.xy + at * vec2(a.w, b.x), a.z - b.y);
}
