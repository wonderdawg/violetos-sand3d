#version 450
/* The finished scene where nothing has an edge: as it is or in shadow, then the storm in front. Its depth is 0 where
 * the ink has to look closer. */
#include "frame.glsl"
#include "storm.glsl"
layout(set = 0, binding = 6) uniform sampler2D scene;
layout(set = 0, binding = 7) uniform sampler2D depths;
layout(set = 0, binding = 12) uniform sampler2D edges;
layout(location = 0) in vec4 at; /* in the picture, in the storm's grid */
layout(location = 0) out vec4 result;
void main() {
  float edge = texture(edges, at.xy).r, tint_ = edge > 0.9 ? 92.0 / 256.0 : 0.0;
  gl_FragDepth = edge;
  /* The scene in whole numbers, darkened in shadow, then the storm. */
  vec3 c = floor(texture(scene, at.xy).rgb * (255.0 - 255.0 * tint_) + (pen.rgb * tint_ + 0.002));
  if (dims.w == 0.0) { result = vec4(c * (1.0 / 255.0) - 0.498 / 255.0, 1); return; }
  vec2 s = squalled(texture(plumes, at.zw).rg, texture(depths, at.xy).r);
  s.y = floor(s.y * 256.0);
  result = vec4(c * (1.0 / 255.0 - s.y * (1.0 / 255.0 / 256.0)) + (storm_hue(s) * (s.y * (1.0 / 256.0)) - 0.498 / 255.0), 1);
}
