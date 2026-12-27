#version 450
#include "frame.glsl"
layout(location = 0) in vec3 weave;
layout(location = 0) out vec4 result;
void main() {
  float u = weave.x, w = weave.y;
  /* Two inked valleys taper towards the hem. The lit plane changes tone as the cloth twists. */
  float a = u - (4.02 - 0.73 * w + 0.28 * w * w), b = u - (7.91 + 0.91 * w - 0.62 * w * w);
  float low = min(abs(a) * 1.37, abs(b));
  float key = weave.z - 11.0 * ss(0.91, 0.0, low) + 5.0 * ss(0.05, 0.46, w);
  vec3 c = shroud[key < 24.0 ? 1 : key < 40.0 ? 3 : key < 57.0 ? 5 : key < 73.0 ? 7 : key < 88.0 ? 9 : 11].rgb;
  if ((a < 0.08 && a > -0.235 + 0.31 * w && w < 0.88) || (b > -0.09 && b < 0.16 - 0.34 * w && w < 0.64) ||
      (w > 0.73 && abs(b - 0.36 * (1.0 - w)) < 0.29 * (w - 0.73))) c = tint(c, pen.rgb, 0.74);
  if (u < 0.107 || u > 11.873) c = tint(c, cloth_low.rgb, 0.58);
  if (w > 0.944) c = tint(c, cloth_low.rgb, 0.52);
  if (w > 0.938 && w < 0.951) c = tint(c, pen.rgb, 0.81);
  result = vec4(c, SHAWL) / 255.0;
}
