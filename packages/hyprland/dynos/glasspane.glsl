// What the shaders of a pane share (glassgather, glassblur, glassaround, glasslevel, glassrim; dynos/Panes.cpp draws with them).
// Every place is given in pixels of the screen, y downwards. The blurred pictures are smaller by a power of two and hold the square
// root of light: in ten bits that has no steps, and to undo it costs one multiplication.
precision highp float;

uniform vec4 glassLimit; // nothing beyond this part of the screen is looked at: x, y of its first and of its last corner

vec3 glassDecode(vec3 c) { // the curve of sRGB as a polynomial, at most 0.003 beside it
    return c * (c * (c * 0.305306011 + 0.682171111) + 0.012522878);
}

vec3 glassEncode(vec3 c) {
    c = clamp(c, 0.0, 1.0);
    return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c));
}
