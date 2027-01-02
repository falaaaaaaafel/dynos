#version 300 es
#define ALLOW_INCLUDES
#extension GL_ARB_shading_language_include : enable

// The edge of a pane, pixel for pixel: a lens, a mirror, and a line of light.
#include "glassbody.glsl"

layout(location = 0) out vec4 fragColor;

float hash(vec2 p) {
    return fract(52.9829189 * fract(dot(p, vec2(0.06711056, 0.00583715))));
}

void main() {
    vec2 place = gl_FragCoord.xy + glassFrom.xy;
    if (glassFlat(place)) { // with so little blur that there is no small picture of the middle (dynos/Panes.cpp), all of it is drawn here
        fragColor = vec4(glassMiddle(place) + (hash(place) - 0.5) / 255.0, 1.0);
        return;
    }
    SHere here  = glassHere(place);
    float cover = clamp(here.depth + 0.5, 0.0, 1.0);
    if (cover <= 0.0) {
        fragColor = vec4(0.0);
        return;
    }
    float press;
    vec2  from  = place - glassBent(place, here, press);
    float apart = glassApart(press);
    vec3  soft = glassSoft(from);
    if (glassFrom.z > 0.0 && apart > 0.05) {
        vec2 next = here.outward * apart;
        soft = soft * GLASS_HERE + glassSoft(from + next) * GLASS_OUTER + glassSoft(from - next) * GLASS_INNER + glassSoft(from + 2.0 * next) * GLASS_OUTER2 + glassSoft(from - 2.0 * next) * GLASS_INNER2;
    }
    vec3 around = soft;
    if (here.slope > GLASS_LEVEL) {
        float aside = (here.thick + glassMeasures.z) * tan(max(GLASS_PI - 2.0 * here.slope, 0.0) * 0.5);
        around      = textureLod(tex, glassPlace(place + here.outward * min(aside, glassFar(acrylicExtent.zw * 0.5, glassLook.w))) / vec2(textureSize(tex, 0)), 0.0).rgb;
        around     *= around;
    }
    vec3 seen = glassEncode(glassShow(soft, around, here.outward, here.slope, glassPane[31].y / (glassMeasures.y * GLASS_WIDE), acrylicTint, glassLook.x, glassLook.y, glassLook.z, glassWide, 1.0 + 0.25 * glassMeasures.w));
    fragColor = vec4((seen + (hash(place) - 0.5) / 255.0) * cover, cover);
}
