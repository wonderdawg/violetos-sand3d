#version 450
/* The ground: dune cells of the 1 m grid, wider with distance, and the breaking sand at three points a metre. */
#include "world.glsl"
layout(location = 0) out vec4 soil; /* distance band and tone in their picture; light step, bare rock */
layout(location = 1) out vec2 spot; /* on the map */
void main() {
  int k = gl_VertexIndex;
  vec3 p;
  vec2 kind;
  if (part == PART_BANK) {
    vec4 v = rec[AT_BANK + k];
    ivec2 cell = in49(k);
    p = vec3(rupture.z + float(cell.x) / 3.0, v.x, rupture.w + float(cell.y) / 3.0);
    kind = v.yz;
  } else {
    uint c = word[AT_CELLS * 4 + gl_InstanceIndex * 8192 + (k >> 2)];
    k &= 3;
    int x = int(c & 511u), z = int((c >> 9) & 2047u), before = z - int((c >> 20) & 3u) - 1;
    int type = int((c >> 22) & 3u), end = x + (1 << ((c >> 24) & 3u)), apex = int((c >> 26) & 7u);
    bool nearer = type == 2 ? k > 1 : k < 2, start = (k & 1) == (k >> 1);
    if (type == 0) x = start ? x : end;
    else if (type == 1) x = k > 1 ? x + apex : k == 0 ? x : end;
    else x = k > 1 ? x - apex : k == 0 ? end : x;
    if (nearer) z = before;
    /* The frame leaves the swell of a moving point, and its light, in a table. */
    int w = ((z - int(still.y)) * int(still.z) + x - int(still.x)) + AT_SWELL * 4, g = z * MAP_X + x;
    uint l = land[g];
    float swell = 0.0, lit = mix(float((l >> 8) & 8191u) * LIT_STEP - LIT_BASE + float(l >> 21) * DAY_STEP * light.z, 73.0, 0.091 * light.z);
    if ((c & (nearer ? 1u << 29 : 1u << 30)) != 0u) {
      vec2 moved = unpackHalf2x16(word[w]);
      swell = moved.x;
      if (swell > 0.003) lit = moved.y;
    }
    p = vec3(x - 224, elev[g] + swell, z - 96);
    kind = vec2((lit - 57.0) / 48.0, float(l & 255u) - 134.0);
  }
  gl_Position = place(p);
  /* Back from the picture as the reference does it: its sine and cosine are not quite a rotation. */
  float off = lateral(p), z = gl_Position.w;
  spot = cam.xz + vec2(lens.z * off + lens.w * z, lens.z * z - lens.w * off);
  soil = vec4(z * (1.53 / 256.0), (kind.x * 4.18 + 5.02) / float(TONES), kind);
}
