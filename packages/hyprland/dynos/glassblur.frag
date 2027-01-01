#version 300 es
#define ALLOW_INCLUDES
#extension GL_ARB_shading_language_include : enable

// One direction of a Gaussian: seventeen pixels, two at a time. With little blur the outer ones have no part in it and are not looked at.
#include "glasspane.glsl"

uniform sampler2D tex;
uniform int glassShare;
uniform vec2 glassStep;      // (1, 0) or (0, 1)
uniform vec2 glassKernel[5]; // {how far, how much}

layout(location = 0) out vec4 fragColor;

vec3 at(vec2 place) {
    vec3 c = textureLod(tex, clamp(place, glassLimit.xy / float(glassShare) + 0.5, glassLimit.zw / float(glassShare) - 0.5) / vec2(textureSize(tex, 0)), 0.0).rgb;
    return c * c;
}

void main() {
    vec3 sum = at(gl_FragCoord.xy) * glassKernel[0].y;
    for (int i = 1; i < 5 && glassKernel[i].y > 0.0002; ++i) {
        vec2 far = glassStep * glassKernel[i].x;
        sum += (at(gl_FragCoord.xy + far) + at(gl_FragCoord.xy - far)) * glassKernel[i].y;
    }
    fragColor = vec4(sqrt(sum), 1.0);
}
