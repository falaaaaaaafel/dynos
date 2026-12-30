// The light in liquid glass. Its shape comes from Newton::paneOf (dynos/Optics.hpp), and so do the constants here.
// Used by the compositor for panels and menus, and by the apps for glass inside their windows.

const vec3  GLASS_INDEX = vec3(1.5143, 1.5187, 1.5224); // crown glass BK7 at 656, 546 and 486 nm
const float GLASS_PI    = 3.14159265;

// How deep inside a rounded box a point lies, and which way is out. The lines of equal depth are rounded boxes
// again, whose corners shrink in step with the box, so nothing has a crease. `power` 2: round corners, more: squircles.
// A corner solves |q + b·d| = r − (1−b)·d with b = 1 − r/half: for power 2 a quadratic equation, else two steps of
// Newton's method from there. Negative outside.
float glassDepth(vec2 at, vec2 halfSize, float radius, float power, out vec2 outward) {
    float small = min(halfSize.x, halfSize.y), r = clamp(radius, 0.5, small), b = 1.0 - r / small, e = 1.0 - b;
    vec2  side  = vec2(at.x < 0.0 ? -1.0 : 1.0, at.y < 0.0 ? -1.0 : 1.0), q = abs(at) - (halfSize - r);
    float flatDepth = r - max(q.x, q.y); // to the nearest straight edge
    outward = q.x > q.y ? vec2(side.x, 0.0) : vec2(0.0, side.y);

    float a2 = 2.0 * b * b - e * e, b1 = b * (q.x + q.y) + r * e, c = dot(q, q) - r * r, root = b1 * b1 - a2 * c;
    if (root < 0.0)
        return flatDepth;
    float d = -c / (b1 + sqrt(root));
    vec2  v = q + b * d;
    if (min(v.x, v.y) <= 0.0 || b1 + sqrt(root) <= 0.0)
        return flatDepth;
    if (power > 2.001) {
        for (int i = 0; i < 2; ++i) {
            v = max(q + b * d, vec2(0.0001));
            float w = max(r - e * d, 0.001);
            vec2  p = pow(v, vec2(power - 1.0));
            d -= (dot(p, v) - pow(w, power)) / (power * (b * (p.x + p.y) + e * pow(w, power - 1.0)));
        }
        v = max(q + b * d, vec2(0.0001));
        outward = normalize(pow(v, vec2(power - 1.0))) * side;
    } else
        outward = normalize(v) * side;
    return d;
}

// Looking straight down on a slope: how far inwards the light comes from, for red, green and blue (Snell, twice).
vec3 glassBend(float slope, float thick, float gap) {
    vec3 inside  = vec3(slope) - asin(sin(slope) / GLASS_INDEX);
    vec3 outside = asin(min(vec3(0.999), GLASS_INDEX * sin(inside)));
    return thick * tan(inside) + gap * tan(outside);
}

// How much light the surface throws back (Fresnel, both polarisations).
float glassMirror(float slope) {
    float c = cos(slope), s = sin(slope) / GLASS_INDEX.y, t = sqrt(1.0 - s * s);
    float a = (c - GLASS_INDEX.y * t) / (c + GLASS_INDEX.y * t), b = (GLASS_INDEX.y * c - t) / (GLASS_INDEX.y * c + t);
    return 0.5 * (a * a + b * b);
}

float glassLight(vec3 colour) {
    return dot(colour, vec3(0.2126, 0.7152, 0.0722));
}

// How much veil makes text readable over this light: the contrast is then at least `contrast`, whatever is behind.
float glassVeil(float behind, float text, float body, float contrast) {
    if (body > text) {
        float goal = contrast * (text + 0.05) - 0.05;
        return behind >= goal ? 0.0 : clamp((goal - behind) / max(body - behind, 0.0001), 0.0, 1.0);
    }
    float goal = (text + 0.05) / contrast - 0.05;
    return behind <= goal ? 0.0 : clamp((goal - behind) / min(body - behind, -0.0001), 0.0, 1.0);
}

// A round lamp of a certain width, seen in the surface. The surface leans outwards by `slope`, towards `outward`.
float glassLamp(vec2 outward, float slope, vec3 lamp, float width) {
    vec3  seen = vec3(outward * sin(2.0 * slope), cos(2.0 * slope)); // where a look from above is thrown to
    float away = acos(clamp(dot(seen, lamp), -1.0, 1.0)) / width;
    return exp(-away * away);
}

// What the glass shows. All colours in linear light, 1 is the white of the screen.
//   through    what comes through the clear part of the glass, already bent
//   soft       the same, blurred: frosted glass scatters, so what lies deep below is soft
//   around     what the steep edge mirrors from beside the pane
//   steep      1 at the edge, 0 where the pane is level
//   thickness  of the glass here, next to that of a wide pane
//   body       colour of the glass; its a: how much of it is seen in a wide pane
vec3 glassShow(vec3 through, vec3 soft, vec3 around, vec2 outward, float slope, float thickness, vec4 body, float text, float contrast, float shine) {
    // Beer and Lambert: each bit of glass takes the same share. Thin glass is clear, thick glass has colour.
    float depth  = thickness / max(cos(slope - asin(sin(slope) / GLASS_INDEX.y)), 0.2);
    float veiled = 1.0 - pow(max(1.0 - body.a, 0.001), depth);

    // The edge is polished and shows things sharply; further in it is frosted.
    float level = 1.0 - smoothstep(0.10, 0.75, slope);
    vec3  seen  = mix(through, soft, level);

    // Where text can be: as much veil as reading needs, and no more.
    veiled = max(veiled, glassVeil(glassLight(seen), text, glassLight(body.rgb), contrast) * level);
    seen   = mix(seen, body.rgb, veiled);

    // The surface: a mirror where it is steep. High up it mirrors the lamps, near the edge what is beside the pane.
    float mirrored = glassMirror(slope);
    vec3  key      = normalize(vec3(-0.50, -0.80, 0.62)), fill = normalize(vec3(0.55, 0.78, 0.50));
    float lamps    = glassLamp(outward, slope, key, 0.50) * 5.0 + glassLamp(outward, slope, fill, 0.42) * 2.6;
    vec3  room     = mix(vec3(0.55), around, smoothstep(0.55, 0.95, slope));
    seen           = seen * (1.0 - mirrored) + mirrored * (room + vec3(lamps) * shine);

    // Light that entered at the lamp's side leaves on the other: that edge glows from within.
    seen += vec3(0.16 * shine) * smoothstep(0.45, 1.15, slope) * max(dot(outward, normalize(-key.xy)), 0.0) * (0.35 + soft);
    return max(seen, vec3(0.0));
}
