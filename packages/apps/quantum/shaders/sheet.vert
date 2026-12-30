#version 440
#extension GL_GOOGLE_include_directive : enable
layout(location = 0) in vec4 position;
layout(location = 1) in vec2 place;
layout(location = 0) out vec2 at;
#include "sheet.glsl"

void main() {
    at          = place;
    gl_Position = matrix * position;
}
