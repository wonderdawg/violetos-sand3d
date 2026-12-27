#version 450
layout(location = 0) in vec2 at;
layout(location = 1) flat in vec3 lobe;
layout(location = 2) flat in vec4 color;
layout(location = 0) out vec4 result;
void main() {
  float u = at.x, v = at.y;
  float chord = 1.0 - v * v - u * u + v * u * lobe.z - 0.127 * v * v - 0.123 * u * u + 0.14 * v * (3.0 * u * u - v * v) * (1.0 - 0.5 * u);
  if (chord <= 0.0) discard;
  gl_FragDepth = 0.08 / (lobe.x - lobe.y * sqrt(chord));
  result = color;
}
