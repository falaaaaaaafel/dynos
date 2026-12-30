#version 440
layout(location = 0) in vec3 spot;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf { mat4 qt_Matrix; float qt_Opacity; float way; float count; float size; vec2 room; vec4 tint; };

void main() {
    // Every second strip of the mesh only joins two particles.
    if (mod(floor(spot.z), 2.0) > 0.5) discard;
    fragColor = tint * clamp((1.0 - length(spot.xy)) * size, 0.0, 1.0) * qt_Opacity;
}
