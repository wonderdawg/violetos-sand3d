/* The setting sun behind the haze: colour, 0 to 255, and cover. */
vec4 sun_disc() {
  float w = disc.z - distance(gl_FragCoord.xy, disc.xy);
  return vec4(tint(disc_edge.rgb, disc_heart.rgb, w + 0.05), sat(w + 0.5) * disc.w);
}
