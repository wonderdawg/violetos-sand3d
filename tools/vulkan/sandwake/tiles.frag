#version 450
#include "shared.h"
layout(std430, set = 0, binding = 4) readonly buffer Words { uint word[]; };
layout(location = 0) in vec2 cell;
layout(location = 1) flat in int first;
layout(location = 0) out vec4 result;
void main() {
  ivec2 c = min(ivec2(cell), ivec2(15));
  result = first < 0 ? vec4(0) : unpackUnorm4x8(word[first + c.y * 16 + c.x]);
}
