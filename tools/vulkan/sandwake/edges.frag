#version 450
/* What the last pass must work out in each square of 2 x 2 pixels. Ink lies on a pixel if one of the two next to it on
 * any side is another thing or lies farther behind, so a square looks at itself and at the one on each side. */
#include "frame.glsl"
layout(set = 0, binding = 6) uniform sampler2D scene;
layout(set = 0, binding = 7) uniform sampler2D depths;
layout(set = 0, binding = 8) uniform sampler2D shadows;
layout(location = 0) in vec4 at;
layout(location = 0) out float result;
float least(vec4 v) { return min(min(v.x, v.y), min(v.z, v.w)); }
#define SIDES(X) X(vec2(2, 0)) X(vec2(-2, 0)) X(vec2(0, 2)) X(vec2(0, -2))
void main() {
  const vec2 px = 1.0 / vec2(VIEW_W, VG_H);
  /* The filter blends a square's kinds in uneven shares, so that no row of 1 above a row of 3 passes for 2:
   * another value than ours means that not all four are of our kind. */
  const vec2 uneven = vec2(35.0 / 256.0);
  float a = textureLod(scene, at.xy + uneven * px, 0.0).a, differs = 0.0;
  result = EDGE_NONE;
  if (a < 0.1 / 255.0) return; /* sky takes no ink */
#define KIND(side) differs += abs(textureLod(scene, at.xy + (side + uneven) * px, 0.0).a - a);
  SIDES(KIND)
  if (differs > 0.05 / 255.0) { result = EDGE_INK; return; }
  vec4 d = textureGather(depths, at.xy), far = d;
  float near = -least(-d);
#define DEPTH(side) far = min(far, textureGather(depths, at.xy + side * px));
  bool sand = a < 4.5 / 255.0;
  SIDES(DEPTH) /* below sand too: a crest can stand before a hollow */
  /* A step in distance of more than `cut` metres, times near. */
  float cut = sand ? max(1.64 * near, 0.082 * NEAR) : abs(a - 7.5 / 255.0) < 1.0 / 255.0 ? 0.049 * near + 0.0034 * NEAR : 0.142 * near + 0.013 * NEAR;
  if (abs(a - 9.0 / 255.0) > 0.5 / 255.0 && least(far) * (NEAR + cut) < near * NEAR) { result = EDGE_INK; return; }
  if (sand && all(lessThan(abs(at.xy - shadowed.xy), shadowed.zw))) {
    float shade = textureLod(shadows, at.xy, 0.0).r, s = 0.0;
    if (shade < 0.01) return; /* the rim of a shadow is inked on its inside */
#define SHADE(side) s += abs(textureLod(shadows, at.xy + side * px, 0.0).r - shade);
    SIDES(SHADE)
    result = s > 0.1 ? EDGE_INK : shade > 0.5 ? EDGE_CAST : EDGE_NONE;
  }
}
