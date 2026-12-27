#version 450
#include "frame.glsl"
layout(location = 0) flat in vec4 speck;
layout(location = 1) flat in vec4 veil;
layout(location = 0) out vec4 result;
void main() {
  if (speck.z <= 0.0) { result = vec4(veil.rgb / 255.0, veil.a); return; }
  float r = speck.z, d = distance(gl_FragCoord.xy, speck.xy) / view.z;
  vec3 tone = tint(pen.rgb, sun.rgb, ss(0.62, 0.0, d / r) * ss(0.45, 1.26, r));
  result = vec4(tint(tone, veil.rgb, veil.a) / 255.0, sat(r + 0.52 - d) * speck.w);
}
