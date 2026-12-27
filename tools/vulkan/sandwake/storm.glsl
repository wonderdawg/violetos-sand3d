/* The storm's colour and cover in front of a surface. `grid` is a place in the density picture. */
layout(set = 0, binding = 9) uniform sampler2D plumes; /* band of the storm's colour, density */
/* `shown` is depth, NEAR / distance. Returns the band, 0 to 28, and the cover, 0 to 1. */
vec2 squalled(vec2 plume, float shown) {
  float far = NEAR / shown, inside = ease(far * gale.x + gale.y) * (0.075 + 0.24 * plume.y);
  return vec2(plume.x, sat((gale.z + gale.w * plume.y) * (inside + clamp(far * 0.078 + (0.7 - air.w) * 0.078, 0.0, 4.0))));
}
vec2 squall(vec2 grid, float shown) { return squalled(textureLod(plumes, grid, 0.0).rg, shown); }
/* A colour of 0 to 1 behind the storm. The target rounds to the nearest step where the reference cuts,
 * so half a step less gives the same colour. */
vec3 storm_hue(vec2 s) { return squalls[int(min(s.x, 28.0))].rgb; }
vec3 stormed(vec3 c, vec2 plume, float shown) {
  vec2 s = squalled(plume, shown);
  float cover = floor(s.y * 256.0) * (1.0 / 256.0);
  return c * (1.0 - cover) + (storm_hue(s) * cover - 0.498 / 255.0);
}
