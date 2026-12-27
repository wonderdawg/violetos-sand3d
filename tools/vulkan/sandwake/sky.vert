#version 450
/* The sky in bands, over each part of the screen. Part 0 goes to the scene: from just above the shapes down to the last
 * row. Part 1 is the open sky above. The frame works out the rows between the bands. */
#include "world.glsl"
layout(location = 0) out vec3 sky; /* across the light, share of low air, darkness overhead */
void main() {
  int q = gl_VertexIndex >> 2, corner = gl_VertexIndex & 3;
  vec4 here = pane[gl_InstanceIndex], row = rec[AT_SKY + (part * PANES + gl_InstanceIndex) * SKY_ROWS + q + (corner >> 1) + int(q == SKY_STRIPS)];
  float x = ((corner + 1) >> 1 & 1) == 1 ? here.y : here.x;
  sky = vec3((x - 0.5 + disc_edge.w) / view.x - 0.60, row.yz);
  gl_Position = vec4(vec2(x, row.x) / view.xy * 2.0 - 1.0, part, 1);
}
