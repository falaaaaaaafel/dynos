#version 300 es
#define ALLOW_INCLUDES
#extension GL_ARB_shading_language_include : enable

// The level middle of a pane, a sixteenth of its pixels: all of it is frosted, so nothing in it is finer than that. The light is that of
// the rim (glassrim.frag), so there is no seam between them.
#include "glassbody.glsl"

layout(location = 0) out vec4 fragColor;

void main() {
    vec2  place = (gl_FragCoord.xy + glassFrom.xy) * 4.0;
    SHere here  = glassHere(place);
    vec3  soft  = glassSoft(place - here.outward * glassWithin(glassBend(here.slope, here.thick, glassMeasures.z), glassLook.w).g);
    fragColor   = vec4(glassEncode(glassShow(soft, soft, soft, glassWorst(place), here.outward, here.slope, here.thick / (glassMeasures.y * GLASS_WIDE), acrylicTint, glassLook.x, glassLook.y, glassLook.z, glassMeasures.w)), 1.0);
}
