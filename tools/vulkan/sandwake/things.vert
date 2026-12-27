#version 450
/* Everything drawn in one flat colour a face: faces, strokes, grains and pebbles. */
#include "world.glsl"
layout(location = 0) flat out vec4 color;
void main() {
  int i = gl_VertexIndex >> 2, corner = gl_VertexIndex & 3;
  if (part == PART_FACES || part == PART_PEBBLES) {
    /* A pebble is a shard of shale on the sand: the tip, then five corners. The second face is the dark one. */
    int at = AT_PEBBLES * 4 + gl_InstanceIndex * PEBBLE_WORDS, turn = corner == 1 || corner == 2 ? i + corner > 5 ? 1 : i + corner : 0;
    bool face = part == PART_FACES;
    uint c = word[face ? AT_FACES * 4 + i * FACE_WORDS + 6 : at + 3];
    color = vec4(face || i != 1 ? rgb(c) : sand_lee.rgb, face ? (c >> 24) & 15u : uint(CHIP)) / 255.0;
    gl_Position = place(face ? faceCorner(gl_VertexIndex) : uintBitsToFloat(uvec3(word[at], word[at + 1], word[at + 2])) + (turn > 0 ? vec3(ivec3(uvec3(word[at + 3 + turn]) << uvec3(22, 12, 2)) >> 22) / PEBBLE_STEP : vec3(0)));
    return;
  }
  vec4 a = rec[part == PART_LINES ? AT_LINES + i * 2 : AT_DOTS + i];
  uint c = floatBitsToUint(a.w);
  color = vec4(rgb(c), (c >> 24) & 15u) / 255.0;
  float size = float(c >> 28);
  gl_Position = part == PART_DOTS ? grain(a.xy, a.z, corner, vec2(size)) :
      stroke(a.xyz, rec[AT_LINES + i * 2 + 1].xyz, corner, size * view.z, unpackHalf2x16(word[(AT_LINES + i * 2) * 4 + 7]));
}
