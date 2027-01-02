#version 300 es
#define ALLOW_INCLUDES
#extension GL_ARB_shading_language_include : enable

// The level middle of a pane, a quarter of its pixels: all of it is frosted, so nothing in it is finer than that. The light is that of
// the rim (glassrim.frag), so there is no seam between them.
#include "glassbody.glsl"

layout(location = 0) out vec4 fragColor;

void main() {
    vec2 place = (gl_FragCoord.xy + glassFrom.xy) * 2.0;
    if (glassFlat(place)) {
        fragColor = vec4(glassMiddle(place), 1.0);
        return;
    }
    SHere here  = glassHere(place);
    float press;
    vec3  soft  = glassSoft(place - glassBent(place, here, press));
    vec3  around = soft;
    if (here.slope > GLASS_LEVEL) { // only in the pane below cards, which has no other picture (divide in Panes.cpp)
        float aside = (here.thick + glassMeasures.z) * tan(max(GLASS_PI - 2.0 * here.slope, 0.0) * 0.5);
        around      = glassSoft(place + here.outward * min(aside, glassFar(acrylicExtent.zw * 0.5, glassLook.w)));
    }
    fragColor   = vec4(glassEncode(glassShow(soft, around, here.outward, here.slope, glassPane[31].y / (glassMeasures.y * GLASS_WIDE), acrylicTint, glassLook.x, glassLook.y, glassLook.z, glassWide, 1.0 + 0.25 * glassMeasures.w)), 1.0);
}
