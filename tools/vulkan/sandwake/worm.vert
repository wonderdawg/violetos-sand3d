#version 450
/* The worm. The frame gives its rings; the broken spines along them grow here. */
#include "shapes.glsl"
layout(location = 0) out vec4 mineral; /* around, along, light, mist */
layout(location = 1) flat out vec4 color; /* alpha: 0 = plates, 1 = throat, 2 = this colour */
void main() {
  int q = gl_VertexIndex >> 2, corner = gl_VertexIndex & 3;
  int next = corner >> 1, i = 0, j = q + ((corner + 1) >> 1 & 1);
  float row = 0.0;
  color = vec4(0);
  gl_Position = NOWHERE;
  mineral = vec4(0);
  if (part == PART_MOUTH) i = gl_InstanceIndex + next;
  else {
    i = int(word[AT_HIDE * 4 + gl_InstanceIndex]);
    if (part == PART_SPINES) {
      /* This ring's point, which gives the colour, the tip, then the point before. */
      j = q + 1;
      if ((i & 3) != 1 || randi(j + i * 533) <= 0.43) return;
      if (corner > 1) j--;
    } else i += next - 1;
  }
  /* The mouth's outermost ring is the shell's own first one. */
  vec4 p = shellPoint(i, j);
  row = float(i) * 0.25;
  if (part == PART_MOUTH) {
    if (i > 0) { p = rec[AT_MOUTH + (i - 1) * 57 + j]; row = float(i) * 0.21; }
    if (gl_InstanceIndex > 1) color.a = 1.0;
  } else if (part == PART_SPINES) {
    vec3 f = rec[AT_RINGS + i * 3 + 2].xyz, x = rec[AT_RINGS + i * 3 + 1].xyz;
    color = vec4(haze(scales[int(clamp((p.w + 9.0) * 0.125, 1.0, 15.0))].rgb, depthOf(rec[AT_RINGS + i * 3].xyz)), 2);
    float a = float(j) * TAU / worm.z;
    if (corner == 1) p.xyz += (x * cs(a) + unit(cross(x, f)) * sine(a)) * (worm.x * 0.056) - f * (worm.x * 0.16);
  }
  gl_Position = place(p.xyz);
  mineral = vec4(float(j == int(worm.z) ? 0 : j) * TAU / worm.z * worm.x, row, p.w, mist(gl_Position.w));
}
