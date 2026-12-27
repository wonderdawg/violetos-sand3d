#version 450
/* Limbs, hoses and fittings. Closed tubes, so the sides facing away are never drawn. */
#include "shapes.glsl"
layout(location = 0) flat out vec4 color;
void main() { gl_Position = place(tube(gl_InstanceIndex, gl_VertexIndex, color)); }
