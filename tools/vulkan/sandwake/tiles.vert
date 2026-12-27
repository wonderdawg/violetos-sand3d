#version 450
/* The interface: 16 x 16 cells a tile, three pixels a cell. */
#include "world.glsl"
#include "storm.glsl"
layout(set = 0, binding = 6) uniform sampler2D scene;
layout(set = 0, binding = 7) uniform sampler2D depths;
layout(location = 0) out vec2 cell;
layout(location = 1) flat out int first; /* below 0: draw nothing */
void main() {
  int i = gl_VertexIndex >> 2, corner = gl_VertexIndex & 3;
  uint t = word[AT_LABELS * 4 + i];
  vec2 side = vec2((corner + 1) >> 1 & 1, corner >> 1) * 16.0, at = vec2(t & 255u, (t >> 8) & 255u) * 16.0 + side;
  cell = side;
  first = AT_TILES * 4 + i * 256;
  gl_Position = vec4((at * 3.0 + vec2(0, VG_SAFE_TOP)) / view.xy * 2.0 - 1.0, 0, 1);
  uint look = t >> 16;
  if (look != 0u) {
    /* The distance label comes twice. Dark letters go on a bright sky, pale ones on anything else. */
    float level = 0.0;
    for (int k = -8; k <= int(turns.w); k += 4) {
      ivec2 p = clamp(ivec2(label.xy) + ivec2(k * 3, 0), ivec2(0), ivec2(view.xy) - 1);
      vec3 c = texelFetch(scene, p, 0).rgb * 255.0;
      if (air.z > 0.0) { vec2 s = squall((vec2(p) * 0.25 + 0.5) / vec2(PLUME_W, PLUME_H), texelFetch(depths, p, 0).r); c = mix(c, squalls[int(min(s.x, 28.0))].rgb * 255.0, s.y); }
      level += c.g;
    }
    if ((level > 810.0) != (look == 1u)) first = -1;
  }
}
