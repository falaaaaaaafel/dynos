#version 440
#extension GL_GOOGLE_include_directive : enable
#include "common.glsl"
// A total eclipse, with the island for the Moon. The corona falls off as measured at the Sun (van de Hulst's three powers of
// the distance), is white as sunlight is, and longer along the island than across it.
vec3 paint(vec2 at) {
    vec2  half_ = vec2(560.0, 165.0), n;
    float depth = box(at, half_, 165.0 * 0.62, n), far = max(-depth, 0.0);
    float r = 1.0 + far / 420.0;                                   // in radii of the Sun
    float corona = 0.0532 * pow(r, -2.5) + 1.425 * pow(r, -7.0) + 2.565 * pow(r, -17.0);
    float turn = atan(at.y / half_.y, at.x / half_.x);
    float rays = 1.0 + 0.10 * cos(2.0 * turn) + (0.06 * sin(9.0 * turn + 0.7) + 0.045 * sin(23.0 * turn + 2.1) + 0.03 * sin(41.0 * turn)) * smoothstep(1.02, 1.9, r);
    vec3  sky = mix(vec3(0.0032, 0.0042, 0.0066), vec3(0.0008, 0.0010, 0.0018), clamp(length(at / vec2(2100.0, 1400.0)), 0.0, 1.0));
    vec3  light = sky + vec3(1.0, 0.965, 0.915) * corona * rays * 0.21;
    float edge = clamp(depth + 0.5, 0.0, 1.0);
    vec3  moon = vec3(0.0006, 0.0007, 0.0010);
    // Bead of light where the Sun is about to come back.
    vec2  bead = at - vec2(half_.x * 0.80, -half_.y * 0.985);
    float b = length(bead);
    vec3  flash = vec3(1.0, 0.97, 0.92) * (2.2 * exp(-b * b / 260.0) + 0.16 * exp(-b / 70.0) + 0.03 * exp(-b / 330.0));
    return mix(light, moon, edge) + flash * mix(1.0, 0.08, edge);
}
