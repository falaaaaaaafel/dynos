#version 440
// A gas in a box, seen from the front. Each particle has the speed that Maxwell and Boltzmann give it: both parts of it
// are normally distributed, and all grow with the root of the temperature. So one number moves all of them, the way
// that a particle of speed 1 has gone: the integral of that root over time.
layout(location = 0) in vec4 qt_Vertex;
layout(location = 1) in vec2 qt_MultiTexCoord0;
layout(location = 0) out vec3 spot;                       // where in the particle, and which strip of the mesh
layout(std140, binding = 0) uniform buf { mat4 qt_Matrix; float qt_Opacity; float way; float count; float size; vec2 room; vec4 tint; };

float chance(float n) { return fract(sin(n * 91.3458 + 17.7) * 47453.5453); }

void main() {
    float column = floor(qt_MultiTexCoord0.x * (2.0 * count - 1.0) + 0.5), one = floor(column * 0.5), right = column - 2.0 * one;
    float wide = sqrt(-2.0 * log(max(chance(one + 0.31), 1e-4))), turn = 6.2831853 * chance(one + 0.77);
    vec2  begun = vec2(chance(one), chance(one + 0.53)) * room, at = begun + way * wide * vec2(cos(turn), sin(turn));
    at = room - abs(mod(at, 2.0 * room) - room);          // the walls send it back
    spot = vec3(right * 2.0 - 1.0, qt_MultiTexCoord0.y * 2.0 - 1.0, column);
    gl_Position = qt_Matrix * vec4(at + spot.xy * size, 0.0, 1.0);
}
