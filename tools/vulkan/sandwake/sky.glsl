/* The sky's colour, 0 to 255, and `more`. The target rounds where the reference cuts: half a step less gives the same. */
layout(set = 0, binding = 5) uniform sampler2D tones;
layout(location = 0) in vec3 sky;
#define ROW(n) ((float(n) + 0.5) / float(TONES))
vec3 open_sky(float more) {
  vec3 low = textureLod(tones, vec2(sky.y, ROW(TONE_SKY)), 0.0).rgb, upper = textureLod(tones, vec2(sky.y, ROW(TONE_SKY + 1)), 0.0).rgb;
  float f = floor(sat(1.0 - 0.65 * ss(0.04, 0.78, abs(sky.x)) - sky.z) * 256.0);
  return low * (255.0 - f * (255.0 / 256.0)) + (upper * (f * (255.0 / 256.0)) + more);
}
