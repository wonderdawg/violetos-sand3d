#version 450
#include "frame.glsl"
layout(location = 0) in vec4 mineral; /* around, up, light, mist */
layout(location = 1) flat in vec4 color;
layout(location = 0) out vec4 result;
void main() {
  if (color.a > 0.5) { result = vec4(color.rgb, CRAG) / 255.0; return; }
  float u = mineral.x, w = mineral.y;
  float vein = fract((u + 0.11 * w + 0.08 * sine(w * 2.1 + u)) * 0.84), chip = fract(w * 1.2 + sine(u * 1.9) * 0.29);
  int tone = int(clamp(mineral.z * 0.117, 0.0, 15.0));
  if ((vein < 0.018 && chip < 0.67) || (chip < 0.027 && vein < 0.29)) tone += 16;
  result = vec4(misted(shale[tone].rgb, mineral.w), float(CRAG) / 255.0);
}
