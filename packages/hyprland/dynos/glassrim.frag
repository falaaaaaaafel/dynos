#version 300 es
#define ALLOW_INCLUDES
#extension GL_ARB_shading_language_include : enable

// The edge of a pane, pixel for pixel: a lens, a mirror, and a line of light.
#include "glassbody.glsl"
#include "gain.glsl"

uniform sampler2D sharpTex; // the screen below the pane
uniform float contrast;
uniform float brightness;

layout(location = 0) out vec4 fragColor;

float hash(vec2 p) {
    return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))));
}

void main() {
    vec2  place = gl_FragCoord.xy + glassFrom.xy;
    SHere here  = glassHere(place);
    float cover = clamp(here.depth + 0.5, 0.0, 1.0);
    if (cover <= 0.0) {
        fragColor = vec4(0.0);
        return;
    }
    vec3 inwards = glassWithin(glassBend(here.slope, here.thick, glassMeasures.z), glassLook.w), soft = glassSoft(place - here.outward * inwards.g), through = soft, around = soft;
    if (here.slope > GLASS_LEVEL) {
        vec2 size = vec2(textureSize(sharpTex, 0)), low = glassLimit.xy + 0.5, high = glassLimit.zw - 0.5;
        through = vec3(textureLod(sharpTex, clamp(place - here.outward * inwards.r, low, high) / size, 0.0).r, textureLod(sharpTex, clamp(place - here.outward * inwards.g, low, high) / size, 0.0).g,
                       textureLod(sharpTex, clamp(place - here.outward * inwards.b, low, high) / size, 0.0).b);
        if (contrast != 1.0 || brightness > 1.0)
            through = clamp(gain(through, contrast) * max(brightness, 1.0), 0.0, 1.0);
        through     = glassDecode(through);
        float aside = (here.thick + glassMeasures.z) * tan(max(GLASS_PI - 2.0 * here.slope, 0.0) * 0.5);
        around      = textureLod(tex, glassPlace(place + here.outward * min(aside, glassLook.w)) / vec2(textureSize(tex, 0)), 0.0).rgb;
        around     *= around;
    }
    vec3 seen = glassEncode(glassShow(through, soft, around, glassWorst(place), here.outward, here.slope, here.thick / (glassMeasures.y * GLASS_WIDE), acrylicTint, glassLook.x, glassLook.y, glassLook.z, glassMeasures.w));
    fragColor = vec4((seen + (hash(place) - 0.5) / 255.0) * cover, cover);
}
