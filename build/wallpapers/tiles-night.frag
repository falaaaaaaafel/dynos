#version 440
#extension GL_GOOGLE_include_directive : enable
#include "common.glsl"
// The tiles of tiles-day, after dark: matte graphite under one lamp up on the left. Each is a low pillow; it is lit by
// Lambert's law and a little by its sheen. In four of them someone is still up.
vec3 colourOf(vec2 id) {
    if (id == vec2(-5.0, 2.0)) return vec3(0.93, 0.62, 0.22);
    if (id == vec2(-2.0, 3.0)) return vec3(0.86, 0.38, 0.26);
    if (id == vec2(4.0, 1.0))  return vec3(0.24, 0.42, 0.80);
    if (id == vec2(6.0, 3.0))  return vec3(0.95, 0.86, 0.68);
    return vec3(0.0);
}
vec3 paint(vec2 at) {
    const float CELL = 240.0;
    vec2  shifted = at + vec2(0.0, 40.0), id = floor(shifted / CELL + 0.5), in_ = shifted - id * CELL, n;
    float depth = box(in_, vec2(109.0), 40.0, n);
    vec3  lamp = normalize(vec3(vec2(-1500.0, -1150.0) - at, 900.0));
    float reach = 1.0 / (1.0 + dot(at - vec2(-1500.0, -1150.0), at - vec2(-1500.0, -1150.0)) / 3.6e6);
    vec3  ground = vec3(0.0016, 0.0018, 0.0023);
    vec3  glow = vec3(0.0);                                          // light that lit tiles throw on what is around them
    for (int y = -2; y <= 2; ++y) for (int x = -2; x <= 2; ++x) {
        vec3 c = colourOf(id + vec2(x, y)); if (c.r + c.g + c.b == 0.0) continue;
        vec2 u; float away = max(-box(in_ - vec2(x, y) * CELL, vec2(109.0), 40.0, u), 0.0);
        glow += toLight(c) * 0.05 / (1.0 + away * away / 5200.0) * smoothstep(420.0, 60.0, away);
    }
    float slope = 0.95 * pow(clamp(1.0 - depth / 26.0, 0.0, 1.0), 2.0); // of its shoulder
    vec3  normal = normalize(vec3(n * slope, 1.0));
    float lit = max(dot(normal, lamp), 0.0), sheen = pow(max(dot(normal, normalize(lamp + vec3(0.0, 0.0, 1.0))), 0.0), 38.0);
    vec3  stone = vec3(0.0205, 0.0215, 0.0245) * (0.93 + 0.14 * hash(id)) * (0.16 + 1.75 * lit * reach) + vec3(0.050) * sheen * reach;
    vec3  own = toLight(colourOf(id));
    if (own.r + own.g + own.b > 0.0) stone = own * (0.50 + 0.22 * smoothstep(-110.0, 110.0, -in_.y)) + vec3(0.06) * sheen;
    float shade = 0.55 + 0.45 * smoothstep(0.0, 20.0, -depth);         // the gap is darkest at the foot of a tile
    return mix(ground * shade + glow, stone + glow * 0.45 * max(1.0 - depth / 60.0, 0.0), clamp(depth + 0.5, 0.0, 1.0));
}
