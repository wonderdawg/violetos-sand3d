/* Vertex shaders: the ground's height and movement, and the camera. */
#include "frame.glsl"
layout(std430, set = 0, binding = 1) readonly buffer Height { float elev[]; };
layout(std430, set = 0, binding = 2) readonly buffer Land { uint land[]; }; /* bare rock 8 bits, light 13 bits, what a pale day adds to it 11 bits */
layout(std430, set = 0, binding = 3) readonly buffer Records { vec4 rec[]; };
layout(std430, set = 0, binding = 4) readonly buffer Words { uint word[]; };
layout(push_constant) uniform Draw { int part; };
vec3 sand(int i) { return rec[AT_SANDS + min(11, (i + 2) / 11)].rgb; }
float depthOf(vec3 p) { return (p.z - cam.z) * lens.z + (p.x - cam.x) * lens.w; }
float lateral(vec3 p) { return (p.x - cam.x) * lens.z - (p.z - cam.z) * lens.w; }
vec3 project(vec3 p) {
  float z = depthOf(p), s = cam.w / max(0.08, z);
  return vec3(lens.x + lateral(p) * s, lens.y + (cam.y - p.y) * s, z);
}
/* Clip space with a reversed depth of NEAR / z: even precision to the horizon. */
vec4 place(vec3 p) {
  float z = depthOf(p);
  return vec4((lens.x * z + lateral(p) * cam.w) * 2.0 / view.x - z, (lens.y * z + (cam.y - p.y) * cam.w) * 2.0 / view.y - z, NEAR, z);
}
vec4 screen(vec2 at, float z) { return vec4((at / view.xy * 2.0 - 1.0) * z, NEAR, z); }
/* Column and row of the k-th in rows of 12 or 49: the program has no room for the compiler's own divisions. */
ivec2 in12(int k) { int row = k * 171 >> 11; return ivec2(k - row * 12, row); }
ivec2 in49(int k) { int row = k * 1338 >> 16; return ivec2(k - row * 49, row); }
/* One corner of a flat face. */
vec3 faceCorner(int vertex) {
  int at = AT_FACES * 4 + (vertex >> 2) * FACE_WORDS, corner = vertex & 3;
  uint low = word[at], high = word[at + 1];
  ivec3 p = ivec3(low & 0x1fffffu, (low >> 21) | (high & 0x3ffu) << 11, (high >> 10) & 0x1fffffu) - 1048576;
  uint far = word[at + 1 + corner], z = far >> 26 | word[at + 5] >> (corner * 7 - 7) << 6;
  if (corner > 0) p += ivec3(uvec3(far << 19, far << 6, z << 19)) >> 19 << int(word[at + 6] >> 28);
  return cam.xyz + vec3(p) / FACE_STEP;
}
const vec4 NOWHERE = vec4(0, 0, 0, 1);
float bankHeight(int i) { return rec[AT_BANK + i].w; }
/* A stroke with square ends, stepped along its longer axis. `half_` is half its length beyond an end: 0.5 along that axis. */
vec4 stroke(vec3 a, vec3 b, int corner, float width, vec2 half_) {
  float end = float((corner + 1) >> 1 & 1), across = float(corner >> 1) - 0.5;
  vec3 at = mix(a, b, end);
  return screen(at.xy + (half_ * (end * 2.0 - 1.0) + (abs(half_.x) >= 0.5 ? vec2(0, across) : vec2(across, 0))) * width, at.z);
}
/* A mark of `size` browser pixels. The frame has put it on the browser's own pixel grid. */
vec4 grain(vec2 at, float z, int corner, vec2 size) { return screen(at + vec2((corner + 1) >> 1 & 1, corner >> 1) * size * view.z, z); }
