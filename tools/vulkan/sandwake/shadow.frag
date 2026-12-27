#version 450
/* Marks the ground pixels that a laid-down shadow triangle touches. */
#include "frame.glsl"
layout(set = 0, binding = 7) uniform sampler2D depths;
layout(location = 0) out float result;
void main() {
  float z = NEAR / max(texelFetch(depths, ivec2(gl_FragCoord.xy), 0).r, 0.00001);
  result = abs(z - 1.0 / gl_FragCoord.w) < 0.93 ? 1.0 : 0.0;
}
