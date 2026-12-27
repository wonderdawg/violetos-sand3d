#version 450
/* A small pebble tints the sand under it and keeps the sand's kind. */
layout(location = 0) flat in vec4 color;
layout(location = 1) in float across;
layout(location = 0) out vec4 result;
void main() { result = vec4(color.rgb, across < 1.0 ? color.a : color.a > 0.9035 ? 0.62 * color.a : 0.0); }
