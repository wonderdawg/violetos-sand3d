#version 450
#include "frame.glsl"
layout(push_constant) uniform Draw { int part; };
layout(set = 0, binding = 5) uniform sampler2D tones; /* distance band by tone */
layout(location = 0) in vec4 soil; /* distance band and tone in that picture; light step, bare rock */
layout(location = 1) in vec2 spot; /* on the map */
layout(location = 0) out vec4 result;
/* noise() from the random grid the frame keeps near the eye. */
layout(set = 0, binding = 14) uniform sampler2D beds;
layout(set = 0, binding = 15) uniform sampler2D chips;
float lattice(sampler2D from, vec2 at, vec2 texel) { vec2 f = fract(at); return textureLod(from, (at - f + f * f * (3.0 - 2.0 * f) + 0.5) * texel, 0.0).r; }
#define ROW(n) ((float(n) + 0.5) / float(TONES))
void main() {
  float level = soil.z, tone = clamp(soil.y, ROW(0), ROW(11)), kind = level > 0.0 ? float(DUNE) / 255.0 : float(LEE) / 255.0;
  if (soil.w > 0.0) {
    /* Stone shelves fracture along slanting beds. */
    float l = 2.06 + level * 1.72, z = soil.x * (256.0 / 1.53);
    if (z < 24.0) {
      float x = spot.x, w = spot.y;
      float bed = lattice(beds, vec2((x + 0.36 * w) * 1.66, w * 3.16), 1.0 / vec2(BEDS_W, BEDS_H)), chip = lattice(chips, vec2(x * 6.1 + w * 1.68, w * 12.4 + 1.17 * bed), 1.0 / vec2(CHIPS_W, CHIPS_H));
      float ridge = abs(bed + 0.28 * (chip - 0.5) - 0.48);
      float split = ridge < 0.045 && chip < 0.54 ? -1.42 : ridge < 0.098 && chip > 0.57 ? 1.65 : 0.0;
      l += (3.15 * (bed - 0.55) + 2.17 * (chip - 0.5) + split) * ss(24.0, 12.0, z);
    }
    tone = (12.0 + clamp(l, 0.01, 7.99)) / float(TONES);
    kind = float(FLOOR) / 255.0;
  } else if (part == PART_BANK) tone = level < -1.45 ? ROW(20) : level > 1.39 ? ROW(21) : tone;
  result = vec4(textureLod(tones, vec2(soil.x, tone), 0.0).rgb, kind);
}
