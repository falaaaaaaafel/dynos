#version 440
// A picture with the sliders of light on it: only where it lies.
layout(location = 0) in vec4 corner;
layout(location = 1) in vec2 place;
layout(location = 0) out vec2 at;
layout(std140, binding = 0) uniform Sliders { mat4 matrix; float opacity; vec4 red; vec4 green; vec4 blue; vec4 levels; vec4 curve; vec4 finish; };
void main() {
    at = place;
    gl_Position = matrix * corner;
}
