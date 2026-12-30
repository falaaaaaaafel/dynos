#version 440
#extension GL_GOOGLE_include_directive : enable

// A page of letters in one go. `cells` says what is in each cell, four values: the picture and its marks, the colour of
// the letter, the ground, the colour of the lines. The two sheets hold the pictures.
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 fragColor;
#include "sheet.glsl"
layout(binding = 1) uniform sampler2D cells;
layout(binding = 2) uniform sampler2D masks;
layout(binding = 3) uniform sampler2D colours;

int  whole(float v) { return int(v * 255.0 + 0.5); }

// How much of the pixel a line covers that runs along y = middle.
float band(float y, float middle, float thick) { return clamp(thick * 0.5 + 0.5 - abs(y - middle), 0.0, 1.0); }

float under(int kind, vec2 p, vec2 size, float x) {
    float y = cell.z, t = cell.w;
    if (kind == 1) return band(p.y, y, t);
    if (kind == 2) return max(band(p.y, y - t, t), band(p.y, y + t, t));
    if (kind == 3) {                      // a wave of one period per cell, measured across and not down
        float turn = 6.2831853 / size.x, high = min(t * 1.4, size.y - y - t);
        float off = p.y - y - high * sin(x * turn), slope = high * turn * cos(x * turn);
        return clamp(t * 0.5 + 0.5 - abs(off) / sqrt(1.0 + slope * slope), 0.0, 1.0);
    }
    if (kind == 4) return band(p.y, y, t) * step(fract(x / (2.0 * t)), 0.5);
    if (kind == 5) return band(p.y, y, t) * step(abs(fract(x / size.x * 2.0) - 0.5), 0.3);
    return 0.0;
}

// The cursor is a drop: what it gains along its way it loses across. Gives how much of the pixel it covers.
float drop(out float inner) {
    vec2  d = at - cursor.xy, along = pull.xy, half_ = cursor.zw;
    float s = max(pull.z, 1.0), a = dot(d, along);
    vec2  rest = d - along * a;
    d = along * (a / s) + rest * s;       // back to the shape it has at rest
    vec2  q = abs(d) - half_ + pull.w;
    float far = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - pull.w;
    inner = clamp(0.5 - far - 2.0 * max(1.0, cell.w * 0.5), 0.0, 1.0);
    return clamp(0.5 - far, 0.0, 1.0);
}

void main() {
    ivec2 size = ivec2(cell.xy), pixel = ivec2(floor(at)), where = ivec2(floor(at / cell.xy));
    if (where.x < 0 || where.y < 0 || where.x >= int(grid.x) || where.y >= int(grid.y)) {
        fragColor = vec4(0.0);
        return;
    }
    ivec2 inside = pixel - where * size;
    vec4  what = texelFetch(cells, ivec2(where.x * 4, where.y), 0), letter = texelFetch(cells, ivec2(where.x * 4 + 1, where.y), 0);
    vec4  ground = texelFetch(cells, ivec2(where.x * 4 + 2, where.y), 0), lines = texelFetch(cells, ivec2(where.x * 4 + 3, where.y), 0);
    int   tile = whole(what.r) + 256 * whole(what.g), marks = whole(what.b), perRow = int(grid.z);
    ivec2 from = ivec2(tile % perRow, tile / perRow) * size + inside;
    vec2  p = vec2(inside) + 0.5;

    float inner, cover = drop(inner) * body.a;
    if (ink.a > 0.5) cover = max(0.0, cover - inner); // no keyboard here: only its edge
    float shown = (marks & 64) != 0 ? 1.0 - grid.w : 1.0;
    vec4  text = vec4(ink.a > 0.5 ? letter.rgb : mix(letter.rgb, ink.rgb, cover), 1.0);
    vec4  colour = vec4(mix(ground.rgb * ground.a, body.rgb, cover), mix(ground.a, 1.0, cover));

    if ((marks & 1) != 0) {
        vec4 own = texelFetch(colours, from, 0) * shown * letter.a;
        colour = own + colour * (1.0 - own.a);
    } else
        colour = mix(colour, text, texelFetch(masks, from, 0).r * shown * letter.a);
    float line = under(marks >> 1 & 7, p, cell.xy, at.x);
    if ((marks & 32) != 0) line = max(line, band(p.y, cell.w * 0.5, cell.w));
    colour = mix(colour, vec4(mix(lines.rgb, text.rgb, cover), 1.0), line * shown);
    if ((marks & 16) != 0) colour = mix(colour, text, band(p.y, floor(cell.z * 0.66) + fract(cell.w * 0.5), cell.w) * shown);
    fragColor = colour * opacity;
}
