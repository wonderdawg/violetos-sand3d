#version 450
/* The sky around the shapes, and three far sheets of dunes, one height a column, with the setting sun behind them. */
#include "frame.glsl"
#include "sky.glsl"
#include "disc.glsl"
layout(set = 0, binding = 13) uniform usampler2D crests;
layout(location = 0) out vec4 result;
/* The row of a crest shares its pixel with what is behind; the next row is the sheet's edge. */
vec3 sheet(int i, float below, float f) { return mix(ridge[i].rgb, ridge_edge[i].rgb, below > 1.5 ? 0.0 : f) - 0.498; }
vec3 rim(int i, vec3 c, float f) { return mix(ridge_edge[i].rgb - 0.498, c, f); }
void main() {
  vec3 c = open_sky(-0.498);
  if (disc.w > 0.0) { vec4 d = sun_disc(); c = mix(c, d.rgb - 0.498, d.a); }
  result = vec4(c / 255.0, 0);
  if (gl_FragCoord.y < lip.z || gl_FragCoord.y > lip.w) return;
  uvec2 packed_ = texelFetch(crests, ivec2(gl_FragCoord.x, 0), 0).rg;
  vec3 crest = vec3(packed_.x & 0xfffffu, (packed_.x >> 20) | (packed_.y & 255u) << 12, packed_.y >> 8) / 256.0, below = floor(gl_FragCoord.y) - floor(crest), f = fract(crest);
  if (below.z > 0.5) c = sheet(2, below.z, f.z);
  else {
    if (below.y > 0.5) c = sheet(1, below.y, f.y);
    else {
      if (below.x > 0.5) c = sheet(0, below.x, f.x);
      else {
        if (below.x > -0.5) c = rim(0, c, f.x);
      }
      if (below.y > -0.5) c = rim(1, c, f.y);
    }
    if (below.z > -0.5) c = rim(2, c, f.z);
  }
  result = vec4(c / 255.0, 0);
}
