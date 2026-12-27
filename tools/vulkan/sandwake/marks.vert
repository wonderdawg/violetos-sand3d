#version 450
/* A pebble too small for a shape: one soft mark. */
#include "world.glsl"
layout(location = 0) flat out vec4 color;
layout(location = 1) out float across;
void main() {
  int corner = gl_VertexIndex & 3;
  vec4 v = rec[AT_MARKS + (gl_VertexIndex >> 2)];
  uint c = floatBitsToUint(v.w);
  color = vec4(rgb(c), c >> 24) / 255.0;
  across = float((corner + 1) >> 1 & 1) * 2.0;
  gl_Position = grain(v.xy, v.z, corner, vec2(2, 1));
}
