// A pane of glass over the blurred pictures of what is behind it, for glasslevel.frag and glassrim.frag.
#include "glasspane.glsl"
#include "liquidglass.glsl"

uniform sampler2D tex;             // blurred
uniform int glassShare;            // how much smaller that is than the screen
uniform vec4 glassFrom;            // which place on the screen the first pixel of this picture shows; for the edge, whether there is hardly any blur
uniform vec4 acrylicExtent;        // of the pane
uniform float acrylicRadius;
uniform float acrylicRoundingPower;
uniform vec4 acrylicTint;          // the body of the glass, linear light, and how much of it a wide pane shows
uniform vec2 glassPane[32];        // {slope, thickness} from the edge inwards, at reach * (i / 31)^2
uniform vec4 glassMeasures;        // reach, capillary length, gap below the pane, how much of the picture behind is blurred (acrylicfinish.frag)
uniform vec2 glassWide;            // how much wider than usual the bent edge is, and how much it bends, 0..1
uniform vec4 glassLook;            // light of the text, contrast, shine, GLASS_MOVES in pixels

struct SHere {
    float depth, slope, thick;
    vec2  outward;
};

// Further from every straight edge than the slope can be seen and than light is moved, and than a corner can come in (1 - 1/sqrt(2) of its radius): nothing is bent
// there and the edge has no part in it, so glassLevel gives the same light for a fraction of the work. That is most of a window.
bool glassFlat(vec2 place) {
    vec2 edge = acrylicExtent.zw * 0.5 - abs(place - acrylicExtent.xy - acrylicExtent.zw * 0.5);
    return min(edge.x, edge.y) > max(min(glassMeasures.x, GLASS_ENDS * glassMeasures.y), GLASS_ZONE / GLASS_MOVES * glassLook.w) + 0.3 * acrylicRadius && glassPane[31].x < 0.01;
}

SHere glassHere(vec2 place) {
    vec2  halfPane = acrylicExtent.zw * 0.5;
    SHere here;
    float steeper;
    here.depth = glassDepth(place - acrylicExtent.xy - halfPane, halfPane, acrylicRadius, acrylicRoundingPower, glassMeasures.y, here.outward, steeper);
    float t = min(sqrt(clamp(here.depth / glassMeasures.x, 0.0, 1.0)) * 31.0, 30.999);
    int   i = int(t);
    vec2  at = mix(glassPane[i], glassPane[i + 1], t - float(i));
    here.slope = atan(tan(at.x) * steeper);
    here.thick = at.y;
    if (glassMeasures.z <= 0.0) { // a part of a window: level up to its end, as what is solid beside it
        here.slope = 0.0;
        here.thick = glassPane[31].y;
    }
    return here;
}

vec2 glassBent(vec2 place, SHere here, out float press) { // how far inwards its light comes from
    vec2 halfPane = acrylicExtent.zw * 0.5;
    return glassBend(place - acrylicExtent.xy - halfPane, halfPane, acrylicRadius, here.depth, here.outward, glassLook.w, glassWide.y, press);
}

vec2 glassPlace(vec2 place) { // on the screen -> in the blurred pictures
    return clamp(place, glassLimit.xy + 0.5 * float(glassShare), glassLimit.zw - 0.5 * float(glassShare)) / float(glassShare);
}

// A small picture made large again without its pixels showing: a cubic B-spline, sixteen of them in four looks.
vec3 glassSoft(vec2 place) {
    if (glassShare == 1) { // not smaller: nothing is to be made smooth
        vec3 c = textureLod(tex, glassPlace(place) / vec2(textureSize(tex, 0)), 0.0).rgb;
        return c * c;
    }
    vec2 size = vec2(textureSize(tex, 0)), at = glassPlace(place) - 0.5, whole = floor(at), f = at - whole, g = 1.0 - f;
    vec2 w0 = g * g * g / 6.0, w1 = 2.0 / 3.0 - 0.5 * f * f * (2.0 - f), w3 = f * f * f / 6.0, w2 = 1.0 - w0 - w1 - w3;
    vec2 a = w0 + w1, b = w2 + w3, from = (whole - 0.5 + w1 / a) / size, to = (whole + 1.5 + w3 / b) / size;
    vec3 c = textureLod(tex, from, 0.0).rgb, d = textureLod(tex, vec2(to.x, from.y), 0.0).rgb, e = textureLod(tex, vec2(from.x, to.y), 0.0).rgb, h = textureLod(tex, to, 0.0).rgb;
    if (glassFrom.z > 0.0) // hardly blurred: a thin line would be too faint if it were not light that is put together
        return (c * c * a.x + d * d * b.x) * a.y + (e * e * a.x + h * h * b.x) * b.y;
    c = (c * a.x + d * b.x) * a.y + (e * a.x + h * b.x) * b.y;
    return c * c;
}

vec3 glassMiddle(vec2 place) { // the light where it is flat
    return glassEncode(glassLevel(glassSoft(place), glassPane[31].y / (glassMeasures.y * GLASS_WIDE), acrylicTint, glassLook.x, glassLook.y, 1.0 + 0.25 * glassMeasures.w));
}
