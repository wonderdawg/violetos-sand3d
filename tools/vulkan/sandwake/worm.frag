#version 450
#include "frame.glsl"
layout(location = 0) in vec4 mineral; /* around, along, light, mist */
layout(location = 1) flat in vec4 color;
layout(location = 0) out vec4 result;
void main() {
  if (color.a > 1.5) { result = vec4(color.rgb, HIDE) / 255.0; return; }
  float u = mineral.x, w = mineral.y, lit = mineral.z;
  int tone = lit < 24.0 ? 64 : lit < 40.0 ? 2 : 4;
  if (color.a < 0.5) {
    float s = fract(w + 0.021 * sine(u * 5.0) + 0.011 * sine(u * 8.14 + w * 3.0));
    float crack = fract(u * 0.88 + 0.18 * w + 0.042 * sine(w * 8.1 + u));
    tone = int(clamp((lit + (s < 0.10 ? -3.0 : s < 0.32 ? 12.0 : 5.0)) * 0.125, 0.0, 15.0));
    if (abs(s - 0.5065) > 0.4825) tone = 64;
    else if (abs(s - 0.504) > 0.462 || (crack < 0.033 && abs(s - 0.45) > 0.26)) tone += 16;
    else if (s < 0.094 && lit > 53.0) tone += 32;
    else if (s > 0.64 && crack > 0.97) tone += 48;
  }
  result = vec4(misted(scales[tone].rgb, mineral.w), float(HIDE) / 255.0);
}
