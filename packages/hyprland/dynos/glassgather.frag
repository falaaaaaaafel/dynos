#version 300 es
#define ALLOW_INCLUDES
#extension GL_ARB_shading_language_include : enable

// The first picture of what is behind a pane: so many pixels of the screen become one. Each is read once, four at a time.
#include "glasspane.glsl"
#include "gain.glsl"

uniform sampler2D tex;
uniform int glassShare; // how many pixels wide such a square is: 1, 2, 4, 8, 16
uniform vec4 glassFrom; // how far before the picture the first square begins; z > 0: squares of two pixels, and hardly any blur
uniform float contrast;
uniform float brightness;

layout(location = 0) out vec4 fragColor;

void main() {
    vec2 px = 1.0 / vec2(textureSize(tex, 0)), from = floor(gl_FragCoord.xy) * float(glassShare) + min(0.5 * float(glassShare), 1.0) - glassFrom.xy;
    int  n = max(glassShare / 2, 1);
    vec3 sum = vec3(0.0);
    for (int y = 0; y < n; ++y)
        for (int x = 0; x < n; ++x)
            sum += glassDecode(textureLod(tex, clamp(from + 2.0 * vec2(x, y), glassLimit.xy + 0.5, glassLimit.zw - 0.5) * px, 0.0).rgb);
    vec3 light = sum / float(n * n);
    if (glassFrom.z > 0.0) { // each pixel for itself, for the sake of thin lines
        ivec2 at = ivec2(gl_FragCoord.xy) * 2, low = ivec2(glassLimit.xy), high = ivec2(glassLimit.zw) - 1;
        light = vec3(0.0);
        for (int i = 0; i < 4; ++i)
            light += 0.25 * glassDecode(texelFetch(tex, clamp(at + ivec2(i & 1, i >> 1), low, high), 0).rgb);
    }
    if (contrast != 1.0 || brightness > 1.0)
        light = glassDecode(clamp(gain(glassEncode(light), contrast) * max(brightness, 1.0), 0.0, 1.0));
    fragColor = vec4(sqrt(light), 1.0);
}
