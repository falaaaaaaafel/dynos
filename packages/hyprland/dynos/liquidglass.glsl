// The light in liquid glass. Its shape comes from Newton::paneOf (dynos/Optics.hpp), and so do the constants here.
// Used by the compositor for panels and menus, and by the apps for glass inside their windows.

const vec3  GLASS_INDEX = vec3(1.5143, 1.5187, 1.5224); // crown glass BK7 at 656, 546 and 486 nm
const float GLASS_PI    = 3.14159265;

// How deep inside a rounded box a point lies, and which way is out. The corner solves |q + b*d| = r - (1-b)*d with
// b = 1 - r/half: for power 2 (round corners) a quadratic equation, for more (squircles) two steps of Newton's method
// from there. Negative outside.
float glassEdge(vec2 q, float r, float b, float power, out vec2 outward) {
    float e = 1.0 - b, flatDepth = r - max(q.x, q.y); // to the nearest straight edge
    outward = q.x > q.y ? vec2(1.0, 0.0) : vec2(0.0, 1.0);

    float a2 = 2.0 * b * b - e * e, b1 = b * (q.x + q.y) + r * e, c = dot(q, q) - r * r, root = b1 * b1 - a2 * c;
    if (root < 0.0 || b1 + sqrt(root) <= 0.0)
        return flatDepth;
    float d = -c / (b1 + sqrt(root));
    vec2  v = q + b * d;
    if (min(v.x, v.y) <= 0.0)
        return flatDepth;
    if (power > 2.001) {
        for (int i = 0; i < 2; ++i) {
            v = max(q + b * d, vec2(0.0001));
            float w = max(r - e * d, 0.001);
            vec2  p = pow(v, vec2(power - 1.0));
            d -= (dot(p, v) - pow(w, power)) / (power * (b * (p.x + p.y) + e * pow(w, power - 1.0)));
        }
        v = max(q + b * d, vec2(0.0001));
        outward = normalize(pow(v, vec2(power - 1.0)));
    } else
        outward = normalize(v);
    return d;
}

// The same for a liquid, whose surface has no creases. Where two edges meet, both hold the surface down: far from them
// the height obeys h - l^2*laplace h = const, and 1 - e^(-D/l) = (1 - e^(-x/l))*(1 - e^(-y/l)) joins the two smoothly, with D = x
// where y is far away. `steeper`: how much the slope at the depth D changes by that (1 along a straight edge).
float glassDepth(vec2 at, vec2 halfSize, float radius, float power, float capillary, out vec2 outward, out float steeper) {
    float small = min(halfSize.x, halfSize.y), r = clamp(radius, 0.5, small), b = 1.0 - r / small;
    vec2  side  = vec2(at.x < 0.0 ? -1.0 : 1.0, at.y < 0.0 ? -1.0 : 1.0), q = abs(at) - (halfSize - r), n;
    float d     = glassEdge(q, r, b, power, n);
    steeper = 1.0;
    outward = n * side;
    if (d <= 0.0)
        return d;
    vec2  far  = q.x > q.y ? vec2(0.0, 1.0) : vec2(1.0, 0.0);                      // the other edge
    float ea   = exp(-d / capillary), eb = b * exp(-(2.0 * r - min(q.x, q.y)) / capillary);
    float keep = max(1.0 - (1.0 - ea) * (1.0 - eb), 1e-6);
    vec2  lean = (n * ea * (1.0 - eb) + far * eb * (1.0 - ea)) / keep;
    steeper = length(lean);
    outward = lean / max(steeper, 1e-5) * side;
    return -capillary * log(keep);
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

// Makes text readable: its contrast (WCAG 2) with what the glass shows is then at least `contrast`, whatever is behind.
// Dark glass takes light away, all colours by the same share, as smoked glass does. Light glass adds light, as milk glass
// does. `worst` is the darkest and the brightest light around here: the glass follows that, so a pattern below it is
// pressed together and not cut off. (That it should look around itself is an idea of hyprglass.) What is then still too
// bright or too dark in this very pixel is put right by itself.
vec3 glassReadable(vec3 seen, vec2 worst, float text, vec3 body, float contrast, float where) {
    float own = glassLight(body);
    if (own > text) {
        float goal = contrast * (text + 0.05) - 0.05;
        // Milk scatters light more than once: the more of it is needed, the whiter it gets on top of that.
        float milk = clamp((goal - worst.x) / max(own - worst.x, 0.0001), 0.0, 1.0);
        seen = mix(seen, body, where * milk * (1.5 - 0.5 * milk));
        float now = glassLight(seen);
        return now >= goal ? seen : mix(seen, body, where * clamp((goal - now) / max(own - now, 0.0001), 0.0, 1.0));
    }
    float goal = max((text + 0.05) / contrast - 0.05, 0.0);
    seen *= mix(1.0, min(1.0, goal / max(worst.y, 0.0001)), where);
    float now = glassLight(seen);
    return now <= goal ? seen : seen * mix(1.0, goal / now, where);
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
//   worst      the darkest and the brightest light in the blurred picture around here
//   steep      1 at the edge, 0 where the pane is level
//   thickness  of the glass here, next to that of a wide pane
//   body       colour of the glass; its a: how much of it is seen in a wide pane
vec3 glassShow(vec3 through, vec3 soft, vec3 around, vec2 worst, vec2 outward, float slope, float thickness, vec4 body, float text, float contrast, float shine) {
    // Beer and Lambert: each bit of glass takes the same share. Thin glass is clear, thick glass has colour.
    float depth  = thickness / max(cos(slope - asin(sin(slope) / GLASS_INDEX.y)), 0.2);
    float veiled = 1.0 - pow(max(1.0 - body.a, 0.001), depth);

    // The edge is polished and shows things sharply; further in it is frosted.
    float level = 1.0 - smoothstep(0.10, 0.75, slope);
    // Blurring mixes colours and makes them dull; a third of what was lost comes back.
    vec3  seen  = mix(through, max(mix(vec3(glassLight(soft)), soft, 1.35), vec3(0.0)), level);

    seen = mix(seen, body.rgb, veiled);

    // The surface: a mirror where it is steep. High up it mirrors the lamps, near the edge what is beside the pane.
    // Text begins 5 pixels from the edge, where the slope is 0.7 and less. The lamps stay out of its way.
    float where    = 1.0 - smoothstep(0.75, 0.98, slope), mirrored = glassMirror(slope);
    vec3  key      = normalize(vec3(-0.55, -0.80, 0.24)), fill = normalize(vec3(0.60, 0.78, 0.18));
    float lamps    = (glassLamp(outward, slope, key, 0.42) * 10.0 + glassLamp(outward, slope, fill, 0.34) * 6.0) * (1.0 - 0.94 * where);
    vec3  room     = mix(vec3(0.5), around, smoothstep(0.55, 0.95, slope));
    seen           = seen * (1.0 - mirrored) + mirrored * (room + vec3(lamps) * shine);

    // Light that entered at the lamp's side leaves on the other: that edge glows from within.
    seen += vec3(0.14 * shine) * smoothstep(0.6, 1.15, slope) * max(dot(outward, normalize(-key.xy)), 0.0) * (0.35 + soft);

    seen = glassReadable(seen, mix(worst, vec2(glassLight(body.rgb)), veiled), text, body.rgb, contrast, where);
    return max(seen, vec3(0.0));
}

// The same where the pane is level, which is most of a large one: slope 0, so nothing is bent, no lamp is seen (exp(-10) of one), and
// the surface throws back the least it can. The result is that of glassShow, for a fraction of the work.
vec3 glassLevel(vec3 soft, vec2 worst, float thickness, vec4 body, float text, float contrast) {
    const float LEAST = ((1.0 - 1.5187) / (1.0 + 1.5187)) * ((1.0 - 1.5187) / (1.0 + 1.5187)); // Fresnel, straight down
    float veiled = 1.0 - pow(max(1.0 - body.a, 0.001), thickness);
    vec3  seen   = mix(max(mix(vec3(glassLight(soft)), soft, 1.35), vec3(0.0)), body.rgb, veiled);
    seen = seen * (1.0 - LEAST) + LEAST * 0.5;
    return max(glassReadable(seen, mix(worst, vec2(glassLight(body.rgb)), veiled), text, body.rgb, contrast, 1.0), vec3(0.0));
}
