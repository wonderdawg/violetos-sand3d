#version 450
/* Dust hanging in the air. The frame lists what is in view; each speck checks the scene's depth at its own pixel. */
#include "world.glsl"
#include "storm.glsl"
layout(set = 0, binding = 7) uniform sampler2D depths;
layout(location = 0) flat out vec4 speck; /* centre, radius, weight; radius 0 = a flat stroke */
layout(location = 1) flat out vec4 veil;
void main() {
  if (part == PART_COVER) {
    /* Full-screen tints: 0 under the interface, 1 over it, 2 the flash of a catch. */
    speck = vec4(0);
    veil = gl_InstanceIndex == 2 ? vec4(sun.rgb, dims.z * 0.13) : vec4(17, 13, 12, gl_InstanceIndex == 1 ? dims.y : dims.x);
    gl_Position = vec4((gl_VertexIndex + 1) >> 1 == 1 ? 1 : -1, gl_VertexIndex > 1 ? 1 : -1, 0, 1);
    return;
  }
  int k = gl_VertexIndex >> 2, i = AT_GRAINS + k * 2, corner = gl_VertexIndex & 3;
  vec4 a = rec[i], b = rec[i + 1]; /* place, weight; end of a stroke, its slope and its depth */
  if (part == PART_MOTES) {
    k = AT_MOTES * 4 + k * MOTE_WORDS;
    vec2 last = unpackHalf2x16(word[k + 2]); /* weight, radius */
    a = vec4(vec2(word[k] & 0xffffu, word[k] >> 16) / 32.0, uintBitsToFloat(word[k + 1]), last.x);
    b.x = last.y;
  }
  gl_Position = NOWHERE;
  veil = speck = vec4(0);
  float behind = texelFetch(depths, ivec2(a.xy), 0).r;
  if (part == PART_GRAINS) {
    if (behind > 0.0 && NEAR / behind < b.w) return;
    veil = vec4(a.w > 0.0 ? sun.rgb : grain_dark.rgb, abs(a.w));
    gl_Position = stroke(a.xyz, vec3(b.xy, a.z), corner, view.z, unpackHalf2x16(floatBitsToUint(b.z)));
    return;
  }
  if (behind > 0.0 && NEAR / behind < a.z) return;
  speck = vec4(a.xy, b.x, a.w);
  if (air.z > 0.0) {
    vec2 s = squall((floor(a.xy) * 0.25 + 0.5) / vec2(PLUME_W, PLUME_H), behind);
    veil = vec4(squalls[int(min(s.x, 28.0))].rgb * 255.0, s.y);
  }
  vec2 side = vec2((corner + 1) >> 1 & 1, corner >> 1) * 2.0 - 1.0;
  gl_Position = vec4((floor(a.xy) + 0.5 + side * (floor(min(2.0, b.x + 0.53)) + 0.5) * view.z) / view.xy * 2.0 - 1.0, 0, 1);
}
