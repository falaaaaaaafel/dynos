#version 440
layout(location = 0) in vec4 place;
layout(location = 1) in vec2 corner;
layout(location = 0) out vec2 at;
layout(std140, binding = 0) uniform buf { mat4 qt_Matrix; };
void main() { at = corner; gl_Position = qt_Matrix * place; }
