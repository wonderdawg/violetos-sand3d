#version 450
/* Storm density on a 4-pixel grid, seen at two distances along each ray. */
#include "frame.glsl"
layout(set = 0, binding = 11) uniform sampler2D sheets;
layout(location = 0) out vec2 result;
/* noise() from the random grid the frame keeps for sheet i. */
#define SHEET(i, grain, bend) billow(((vec2(cam.x - curtain[i].y, cam.y) + ray * curtain[i].x) * grain + vec2(0, bend)) + curtain[i].wz)
float billow(vec2 at) { vec2 f = fract(at); return textureLod(sheets, (at - f + f * f * (3.0 - 2.0 * f) + 0.5) / vec2(SHEETS_W, SHEETS_H), 0.0).r; }
void main() {
  vec2 at = floor(gl_FragCoord.xy) * 4.0, ray = vec2((at.x - lens.x) * lens.z / cam.w + lens.w, (lens.y - at.y) / cam.w);
  /* The far sheet bends the near one, and that one the small billows. */
  float far = SHEET(0, vec2(0.076, 0.162), 0.04 * cam.z), near = SHEET(1, vec2(0.34, 1.03), far + 0.11 * cam.z);
  float sum = 0.57 * far + 0.29 * near + 0.14 * SHEET(2, vec2(0.61, 4.26), 1.47 * near);
  /* The band is cut at 28 by the picture of the colours. */
  result = vec2(28.0 * (0.064 + 0.87 * sum + 0.23 * ss(0.0, (VG_H - VG_SAFE_TOP) * 0.55, at.y - VG_SAFE_TOP)), sum);
}
