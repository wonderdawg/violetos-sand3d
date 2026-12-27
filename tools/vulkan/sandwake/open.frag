#version 450
/* The open sky with the storm in front, straight to the target. */
#include "frame.glsl"
#include "sky.glsl"
#include "storm.glsl"
layout(location = 0) out vec4 result;
void main() {
  if (dims.w == 0.0) { result = vec4(floor(open_sky(0.002)) * (1.0 / 255.0) - 0.498 / 255.0, 1); return; }
  vec2 plume = textureLod(plumes, ((gl_FragCoord.xy - 0.5) * 0.25 + 0.5) / vec2(PLUME_W, PLUME_H), 0.0).rg;
  /* The storm in front of what has no end. */
  float cover = floor(sat((gale.z + gale.w * plume.y) * (4.075 + 0.24 * plume.y)) * 256.0);
  result = vec4(floor(open_sky(0.002)) * (1.0 / 255.0 - cover * (1.0 / 255.0 / 256.0)) + (storm_hue(plume) * (cover * (1.0 / 256.0)) - 0.498 / 255.0), 1);
}
