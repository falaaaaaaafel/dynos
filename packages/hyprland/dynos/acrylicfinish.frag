#version 300 es
#define ALLOW_INCLUDES
#extension GL_ARB_shading_language_include : enable

// Liquid glass for panels, menus and windows. Takes the place of Hyprland's "acrylic" (decoration:blur:variant = 8).
// The light is in liquidglass.glsl, the shape comes from Newton::paneOf, the numbers from Dynos::bindGlass.
precision highp float;

in vec2 v_texcoord;
uniform sampler2D tex;      // what is behind, blurred
uniform sampler2D sharpTex; // the same, sharp

uniform int acrylicEnabled;
uniform vec4 acrylicExtent;        // of the pane, in pixels of the screen; y grows downwards
uniform float acrylicRadius;
uniform float acrylicRoundingPower;
uniform vec4 acrylicTint;          // the body of the glass, linear light, and how much of it a wide pane shows
uniform float acrylicStrength;
uniform int acrylicTransferFunction;
uniform float acrylicLuminanceScale;
uniform vec2 glassPane[32];        // {slope, thickness} from the edge inwards, at reach * (i / 31)^2
uniform vec4 glassMeasures;        // reach, capillary length, gap below the pane, slope from which it is quite clear
uniform vec4 glassLook;            // light of the text, contrast, shine, how far beside the pane the edge mirrors
uniform float noise;
uniform float brightness;

#include "defines.h"
#if USE_CM
uniform int sourceTF;
uniform int targetTF;
#include "CM.glsl"
#endif

#include "cm_helpers.glsl"
#include "blurFinish.glsl"
#include "liquidglass.glsl"

layout(location = 0) out vec4 fragColor;

vec3 lightOf(vec4 colour) {
    return toLinearRGB(colour.rgb / max(colour.a, 0.001), acrylicTransferFunction) / max(acrylicLuminanceScale, 0.001);
}

// How light it is there. Eight of these are asked for at every pixel, only to know what text has to stand out from: a polynomial
// (at most 0.003 beside the power of 2.4) is as good and takes a fraction of the time.
float lightThere(vec2 at) {
    vec4 colour = texture(tex, clamp(at, vec2(0.0), vec2(1.0)));
    if (acrylicTransferFunction != CM_TRANSFER_FUNCTION_SRGB && acrylicTransferFunction != CM_TRANSFER_FUNCTION_GAMMA22)
        return glassLight(lightOf(colour));
    vec3 c = colour.rgb / max(colour.a, 0.001);
    return glassLight(c * (c * (c * 0.305306011 + 0.682171111) + 0.012522878)) / max(acrylicLuminanceScale, 0.001);
}

// The eight places around, a wide one and a near one in turns.
const vec2 AROUND[8] = vec2[8](vec2(1.3, 0.0), vec2(0.4949747, 0.4949747), vec2(0.0, 1.3), vec2(-0.4949747, 0.4949747), vec2(-1.3, 0.0), vec2(-0.4949747, -0.4949747), vec2(0.0, -1.3), vec2(0.4949747, -0.4949747));

void main() {
    vec4 colour = texture(tex, v_texcoord);
    vec2 right = dFdx(v_texcoord), down = dFdy(v_texcoord); // one pixel of the screen

    if (acrylicEnabled != 0) {
        vec2  halfPane = acrylicExtent.zw * 0.5, at = gl_FragCoord.xy - acrylicExtent.xy - halfPane, outward;
        // Further from every straight edge than the slope reaches, and than a corner can come in (1 - 1/sqrt(2) of its radius).
        vec2  edge  = halfPane - abs(at);
        bool  level = min(edge.x, edge.y) > glassMeasures.x + 0.3 * acrylicRadius && glassPane[31].x < 0.01;
        float steeper = 1.0, depth = level ? min(edge.x, edge.y) : glassDepth(at, halfPane, acrylicRadius, acrylicRoundingPower, glassMeasures.y, outward, steeper);
        float cover = clamp(depth + 0.5, 0.0, 1.0) * clamp(acrylicStrength, 0.0, 1.0);

        // Beside the pane nothing changes, so the region it is cut out of may be larger than the pane.
        vec4 beside = texture(sharpTex, v_texcoord);
        if (cover <= 0.0)
            colour = beside;
        else {
            float t = sqrt(clamp(depth / glassMeasures.x, 0.0, 1.0)) * 31.0;
            int   i = int(min(t, 30.999));
            vec2  here = mix(glassPane[i], glassPane[i + 1], min(t, 30.999) - float(i));
            float slope = atan(tan(here.x) * steeper);

            vec3 soft = lightOf(colour), through = soft, around = soft;
            if (slope > 0.01) {
                vec2 px = 0.5 / vec2(textureSize(tex, 0)), way = outward.x * right + outward.y * down;
                vec3 inwards = glassWithin(glassBend(slope, here.y, glassMeasures.z), glassLook.w);
                vec2 r = clamp(v_texcoord - way * inwards.r, px, 1.0 - px), g = clamp(v_texcoord - way * inwards.g, px, 1.0 - px), b = clamp(v_texcoord - way * inwards.b, px, 1.0 - px);
                through = lightOf(vec4(texture(sharpTex, r).r, texture(sharpTex, g).g, texture(sharpTex, b).b, 1.0));
                soft    = lightOf(texture(tex, g));
                float aside = (here.y + glassMeasures.z) * tan(max(GLASS_PI - 2.0 * slope, 0.0) * 0.5);
                around  = lightOf(texture(tex, clamp(v_texcoord + way * min(aside, glassLook.w), px, 1.0 - px)));
            }
            vec2 worst = vec2(glassLight(soft));
            for (int k = 0; k < 8; ++k) {
                float l = lightThere(v_texcoord + glassLook.w * (AROUND[k].x * right + AROUND[k].y * down));
                worst   = vec2(min(worst.x, l), max(worst.y, l));
            }
            vec3 seen = level ? glassLevel(soft, worst, here.y / (glassMeasures.y * GLASS_WIDE), acrylicTint, glassLook.x, glassLook.y)
                              : glassShow(through, soft, around, worst, outward, slope, here.y / (glassMeasures.y * GLASS_WIDE), acrylicTint, glassLook.x, glassLook.y, glassLook.z, glassMeasures.w);
            seen      = min(seen, vec3(1.0)) * acrylicLuminanceScale;
            colour    = mix(beside, vec4(fromLinearRGB(seen, acrylicTransferFunction) * colour.a, colour.a), cover);
        }
    }

    fragColor = blurFinish(colour, v_texcoord, noise, brightness
#if USE_CM
                           ,
                           sourceTF, targetTF, convertMatrix, srcTFRange, dstTFRange
#endif
    );
}
