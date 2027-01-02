#version 440
#extension GL_GOOGLE_include_directive : enable

// Liquid glass inside a window (LiquidGlass.qml). The panels and menus of the desktop get theirs from the compositor.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float power;
    float reach;
    mat4 slopeA; mat4 slopeB; mat4 riseA; mat4 riseB;
    vec4 body;                            // straight, not premultiplied
    vec4 part;                            // where this pane is in the pictures below: x, y, width, height, 0..1
    vec2 size;                            // of the pane, with `room` around it
    float room;
    float gap;
    float wide;                           // thickness of a wide pane
    float inkLight;                       // light of the text on it
    float contrast;
    float shine;
    float shadow;
    float broad;                          // how much wider than usual the bent edge is
    float bend;                           // and how much it bends, 0..1
    float vivid;                          // how deep its colours are: blurring makes them dull
};
layout(binding = 1) uniform sampler2D soft; // what is behind, blurred

#include "liquidglass.glsl"

vec3 toLight(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(0.04045, c)); }
vec3 toScreen(vec3 c) { c = clamp(c, 0.0, 1.0); return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c)); }
float entry(mat4 a, mat4 b, int i) { return i < 16 ? a[i / 4][i % 4] : b[(i - 16) / 4][i % 4]; }

// Where the window itself is see-through, only the compositor knows what is behind: there the glass shows its own colour.
vec3 filled(vec4 c) { return c.rgb + body.rgb * (1.0 - c.a); }

void main() {
    vec2  at = qt_TexCoord0 * size - size * 0.5, halfPane = size * 0.5 - room, outward;
    float capillary = wide * 0.89415, steeper; // 1 / (2 sin 34°)
    float depth = glassDepth(at, halfPane, radius, power, capillary, outward, steeper), cover = clamp(depth + 0.5, 0.0, 1.0);

    // Its shadow: the light of a wide lamp that the pane keeps away, as a soft edge (its integral is a logistic curve).
    vec2  unused;
    float unusedToo, under = glassDepth(at - vec2(0.0, 5.0), halfPane, radius, power, capillary, unused, unusedToo);
    float dark = shadow * (1.0 / (1.0 + exp(-under / 5.5)));

    vec4 colour = vec4(0.0);
    if (cover > 0.0) {
        float t = sqrt(clamp(depth / reach, 0.0, 1.0)) * 31.0, f = fract(min(t, 30.999));
        int   i = int(min(t, 30.999));
        float slope = mix(entry(slopeA, slopeB, i), entry(slopeA, slopeB, i + 1), f), thick = mix(entry(riseA, riseB, i), entry(riseA, riseB, i + 1), f);
        slope = atan(tan(slope) * steeper);
        float press;
        vec2  inwards = glassBend(at, halfPane, radius, depth, outward, GLASS_MOVES, bend, press);
        vec2  px = part.zw / size, here = part.xy + qt_TexCoord0 * part.zw;
        float aside = (thick + gap) * tan(max(3.14159265 - 2.0 * slope, 0.0) * 0.5); // where the edge mirrors from
        vec3  around = toLight(filled(texture(soft, clamp(here + outward * min(aside, glassFar(halfPane, GLASS_MOVES)) * px, 0.0, 1.0))));
        vec2  from = here - inwards * px;
        vec3  behind = filled(texture(soft, from));
        float apart = glassApart(press);
        if (apart > 0.05) { // as in glassrim.frag
            vec2 next = outward * apart * px;
            behind = behind * GLASS_HERE + filled(texture(soft, from + next)) * GLASS_OUTER + filled(texture(soft, from - next)) * GLASS_INNER
                   + filled(texture(soft, from + 2.0 * next)) * GLASS_OUTER2 + filled(texture(soft, from - 2.0 * next)) * GLASS_INNER2;
        }
        vec3  below = toLight(behind);
        vec3  seen = glassShow(below, around, outward, slope, entry(riseA, riseB, 31) / wide, vec4(toLight(body.rgb), body.a), inkLight, contrast, shine, vec2(broad, bend), vivid);
        colour = vec4(toScreen(seen), 1.0) * cover;
    }
    colour += vec4(0.0, 0.0, 0.0, dark) * (1.0 - cover);
    fragColor = colour * qt_Opacity;
}
