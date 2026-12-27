#version 450
/* The parts of the picture with an edge or the rim of a shadow in them: cast shadows, pen lines, then the storm in front. */
#include "frame.glsl"
#include "storm.glsl"
layout(set = 0, binding = 6) uniform sampler2D scene;
layout(set = 0, binding = 7) uniform sampler2D depths;
layout(set = 0, binding = 8) uniform sampler2D shadows;
layout(location = 0) in vec4 at; /* in the picture, in the storm's grid */
layout(location = 0) out vec4 result;
/* Kinds stay as the texture gives them. */
#define KIND(k) (float(k) / 255.0)
#define UPTO(k) ((float(k) + 0.5) / 255.0)
float least(vec4 v) { return min(min(v.x, v.y), min(v.z, v.w)); }
float shaded(float k, float s) { return s > 0.5 && abs(k - KIND(LEE)) < KIND(1.5) ? KIND(CAST) : k; }
/* How strongly the pen marks a pixel of kind a at distance z, against four neighbours of kinds k.
 * d is depth, NEAR / distance: a neighbour is more than x behind if its d is below NEAR / (z + x). */
float separation(float a, float z, vec4 k, vec4 d) {
  float behind = NEAR / (z + 0.035), lowest = least(k);
  vec4 same = mix(vec4(1), d, equal(k, vec4(a)));
  if (a < UPTO(CAST)) {
    vec4 thing = mix(vec4(1), d, greaterThan(abs(k - KIND(DUST)), vec4(KIND(0.5))));
    thing = mix(vec4(1), thing, greaterThan(k, vec4(UPTO(CAST))));
    if (least(thing) < behind) return 1.0;
    if (lowest < UPTO(AIR)) return 0.86;
    if (least(same) < NEAR / (z + max(1.64, 0.082 * z))) return 0.73;
    return lowest < a - KIND(0.5) ? a > UPTO(FLOOR) ? 0.44 : 0.68 : 0.0;
  }
  if (abs(a - KIND(DUST)) < KIND(0.5)) {
    /* Dust in front of cloth, or level with it, has the full line. */
    if (least(mix(vec4(1), d, lessThan(abs(k - KIND(7.5)), vec4(KIND(1.0))))) < NEAR / (z - 0.0350001)) return 1.0;
    return lowest < UPTO(HIDE) || -least(-k) > UPTO(DUST) ? 0.55 : 0.0;
  }
  /* Another kind: behind this pixel, or level with it and of a lower number. */
  vec4 other = d - mix(vec4(behind), vec4(NEAR / (z - 0.0350001)), lessThan(k, vec4(a)));
  other = mix(other, vec4(1), lessThan(abs(k - KIND(DUST)), vec4(KIND(0.5))));
  float cut = abs(a - KIND(7.5)) < KIND(1.0) ? 0.049 + 0.0034 * z : 0.142 + 0.013 * z, gap = least(same);
  float step_ = gap < NEAR / (z + cut) ? gap < NEAR / (z + 4.0 * cut) ? 0.93 : 0.56 : 0.0;
  return least(mix(other, vec4(1), equal(k, vec4(a)))) < 0.0 ? a > UPTO(DUST) ? max(step_, 0.58) : 1.0 : step_;
}
vec3 inked(vec3 c, float a, float z, float strength, float above, float sunward) {
  bool cloth = abs(a - KIND(7.5)) < KIND(1.0);
  if (cloth) strength = ss(0.1, 1.0, strength) * 0.96;
  else if (abs(a - KIND(5.5)) < KIND(1.0)) strength *= 0.92;
  /* The same dust softens the pen and the faces it encloses. */
  float veil = 0.64 * ss(7.0, 121.0, z) + 0.32 * ss(9.0, 67.0, z);
  if (a < UPTO(CRAG)) veil += light.y * 0.27 * ss(10.0, 56.0, z);
  strength *= 1.0 - min(0.95, veil);
  vec3 line = pen.rgb;
  if (cloth) {
    float open = ss(0.33, 1.1, NEAR / max(sunward, 0.00008) - z) * abs(0.84 * lens.z - 0.54 * lens.w), top = ss(0.45, 1.42, NEAR / max(above, 0.00008) - z);
    line = tint(line, highlight.rgb, sat(0.85 * open + 0.49 * top) * (0.96 - 0.53 * light.y));
  }
  return tint(c, line, strength);
}
void main() {
  /* Left, right, up, down: each gather holds the neighbours one and two pixels out. */
  vec2 px = 1.0 / vec2(VIEW_W, VG_H), l = at.xy + px * vec2(-1.5, 0.5), r = at.xy + px * vec2(1.5, -0.5), u = at.xy + px * vec2(-0.5, -1.5), b = at.xy + px * vec2(0.5, 1.5);
  vec4 texel = texture(scene, at.xy);
  float a = texel.a, d = texture(depths, at.xy).r, z = NEAR / max(d, 0.00008);
  vec4 kl = textureGather(scene, l, 3), kr = textureGather(scene, r, 3), ku = textureGather(scene, u, 3), kb = textureGather(scene, b, 3);
  vec4 k1 = vec4(kl.z, kr.x, ku.y, kb.w), k2 = vec4(kl.w, kr.y, ku.z, kb.x);
  if (all(lessThan(abs(at.xy - shadowed.xy), shadowed.zw)) && least(min(vec4(a), min(k1, k2))) < UPTO(FLOOR) && -least(-max(vec4(a), max(k1, k2))) > UPTO(AIR)) {
    vec4 sl = textureGather(shadows, l), sr = textureGather(shadows, r), su = textureGather(shadows, u), sb = textureGather(shadows, b);
    a = shaded(a, textureLod(shadows, at.xy, 0.0).r);
    k1 = vec4(shaded(k1.x, sl.z), shaded(k1.y, sr.x), shaded(k1.z, su.y), shaded(k1.w, sb.w));
    k2 = vec4(shaded(k2.x, sl.w), shaded(k2.y, sr.y), shaded(k2.z, su.z), shaded(k2.w, sb.x));
  }
  vec3 c = floor(texel.rgb * 255.0 + 0.5);
  if (abs(a - KIND(CAST)) < KIND(0.5)) c = tint(c, pen.rgb, 0.36);
  if (a > UPTO(AIR) && all(lessThan(abs(at.xy - 0.5), 0.5 - px))) {
    vec4 dl = textureGather(depths, l), dr = textureGather(depths, r), du = textureGather(depths, u), db = textureGather(depths, b);
    vec4 d1 = vec4(dl.z, dr.x, du.y, db.w), d2 = vec4(dl.w, dr.y, du.z, db.x);
    float strength = 0.0, above = 0.0, sunward = 0.0;
    /* The browser's pen is one of its own pixels wide: the far side is the part beyond the first pixel here. */
    for (int i = 0; i < int(turns.x) - 1 && strength <= 0.0; i++) {
      vec4 k = i == 0 ? k1 : k2, d = i == 0 ? d1 : d2;
      strength = (i == 0 ? 1.0 : view.w) * separation(a, z, k, d);
      above = d.z;
      sunward = 0.84 * lens.z - 0.54 * lens.w > 0.0 ? d.y : d.x;
    }
    if (strength > 0.0) c = inked(c, a, z, strength, above, sunward);
  }
  c *= 1.0 / 255.0;
  result = vec4(dims.w == 0.0 ? c - 0.498 / 255.0 : stormed(c, texture(plumes, at.zw).rg, d), 1);
}
