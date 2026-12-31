#version 300 es
#define ALLOW_INCLUDES
#extension GL_ARB_shading_language_include : enable

// The darkest and the brightest light around each place: what the glass has to make text stand out from.
#include "glasspane.glsl"
#include "liquidglass.glsl"

uniform sampler2D tex; // blurred
uniform int glassShare;
uniform vec4 glassLook;

layout(location = 0) out vec4 fragColor;

// A wide ring and a near one.
const vec2 AROUND[8] = vec2[8](vec2(1.3, 0.0), vec2(0.4949747, 0.4949747), vec2(0.0, 1.3), vec2(-0.4949747, 0.4949747), vec2(-1.3, 0.0), vec2(-0.4949747, -0.4949747), vec2(0.0, -1.3), vec2(0.4949747, -0.4949747));

float at(vec2 place) {
    vec3 c = textureLod(tex, clamp(place, glassLimit.xy / float(glassShare) + 0.5, glassLimit.zw / float(glassShare) - 0.5) / vec2(textureSize(tex, 0)), 0.0).rgb;
    return glassLight(c * c);
}

void main() {
    vec2 worst = vec2(at(gl_FragCoord.xy));
    for (int i = 0; i < 8; ++i) {
        float light = at(gl_FragCoord.xy + AROUND[i] * glassLook.w / float(glassShare));
        worst = vec2(min(worst.x, light), max(worst.y, light));
    }
    fragColor = vec4(sqrt(worst), 0.0, 1.0);
}
