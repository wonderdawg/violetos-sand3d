#version 450
/* The mantle: a 13 x 13 sheet with its own weave coordinates. */
#include "world.glsl"
layout(location = 0) out vec3 weave;
void main() {
  int corner = gl_VertexIndex & 3;
  ivec2 cell = in12(gl_VertexIndex >> 2);
  int j = cell.x + ((corner + 1) >> 1 & 1), i = cell.y + (corner >> 1);
  vec4 v = rec[AT_CAPE + i * 13 + j];
  weave = vec3(j, float(i) / 12.0, v.w);
  gl_Position = place(v.xyz);
}
