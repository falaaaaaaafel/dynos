#version 440
#extension GL_GOOGLE_include_directive : enable
#include "common.glsl"
// A thick slab of glass on folded paper. Light goes through it by Snell's law, once for red, green and blue each (BK7), so the
// folds jump at its edge and nowhere else; the paper is lit from the left, the slab throws its shadow and mirrors the sky.
vec3 paper(vec2 p) {
    float along = dot(p, normalize(vec2(1.0, 0.42))), w = 330.0, t = along / w, k = floor(t), f = t - k;
    float rise = f < 0.5 ? 1.0 : -1.0, crease = min(abs(f - 0.5), min(f, 1.0 - f)) * w;
    float light = rise > 0.0 ? 0.80 : 0.60;
    light *= 0.93 + 0.07 * smoothstep(0.0, 70.0, crease);
    light *= 1.04 - 0.16 * length((p - vec2(-500.0, -500.0)) / 2600.0);
    vec3 warm = toLight(vec3(0.925, 0.870, 0.795)), cool = toLight(vec3(0.860, 0.862, 0.858));
    return mix(cool, warm, clamp(0.5 + 0.5 * rise + 0.1 * sin(k * 1.7), 0.0, 1.0)) * light * 1.18;
}
vec3 paint(vec2 at) {
    vec2  half_ = vec2(930.0, 560.0), n, u;
    float radius = 230.0, depth = box(at, half_, radius, n);
    float under = box(at - vec2(46.0, 74.0), half_, radius, u);
    float shadow = 0.50 / (1.0 + exp(-under / 46.0));
    vec3  open = paper(at) * (1.0 - shadow);
    if (depth <= -0.5) return open;
    float R = 120.0, x = clamp(depth / R, 0.0, 1.0);
    float rise = sqrt(1.0 - (1.0 - x) * (1.0 - x)) * R + 90.0;           // its rim is a quarter of a circle, below it lies the slab
    float tilt = asin(clamp(1.0 - x, 0.0, 0.985));
    vec3  seen;
    for (int c = 0; c < 3; ++c) {
        float index = c == 0 ? 1.5131 : c == 1 ? 1.5187 : 1.5265, bent = tilt - asin(sin(tilt) / index);
        seen[c] = paper(at - n * rise * tan(bent))[c];
    }
    float cosine = cos(tilt), back = 0.043 + 0.957 * pow(1.0 - cosine, 5.0);
    float sky = 0.55 + 0.45 * sin(tilt) * dot(n, normalize(vec2(-0.6, -0.8)));
    vec3  slab = seen * vec3(0.93, 0.955, 0.945) * (1.0 - back) + vec3(1.0, 0.99, 0.97) * back * sky * 1.2;
    slab += vec3(0.05) * smoothstep(0.35, 1.0, dot(normalize(vec3(n * sin(tilt), cosine)), normalize(vec3(-0.45, -0.60, 0.66)))) * (1.0 - x);
    return mix(open, slab, clamp(depth + 0.5, 0.0, 1.0));
}
