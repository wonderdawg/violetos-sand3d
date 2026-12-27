#version 450
/* The target, and the picture of edges, in a few parts side by side, each from the row above which there is only sky. */
#include "frame.glsl"
layout(location = 0) out vec4 at; /* in the picture, in the storm's grid */
void main() {
  vec4 here = pane[gl_InstanceIndex];
  vec2 p = vec2(((gl_VertexIndex + 1) >> 1 & 1) == 1 ? here.y : here.x, gl_VertexIndex > 1 ? view.y : here.z);
  at = vec4(p / view.xy, ((p - 0.5) * 0.25 + 0.5) / vec2(PLUME_W, PLUME_H));
  gl_Position = vec4(p / view.xy * 2.0 - 1.0, 0.5, 1);
}
