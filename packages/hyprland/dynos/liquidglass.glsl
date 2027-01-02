// The light in liquid glass. Its shape comes from Newton::paneOf (dynos/Optics.hpp), and so do the constants here.
// Used by the compositor for panels and menus, and by the apps for glass inside their windows.

const vec3  GLASS_INDEX = vec3(1.5143, 1.5187, 1.5224); // crown glass BK7 at 656, 546 and 486 nm
const float GLASS_PI    = 3.14159265;
const float GLASS_STEEP = 1.186824; // 68 degrees: how steep the edge of a pane is where it ends
const float GLASS_WIDE  = 1.118386; // 2 sin(34 deg): a wide pane is so many capillary lengths thick
const float GLASS_ENDS  = 5.2;      // so many capillary lengths from its edge a pane is level to 0.3 degrees
const float GLASS_MOVES = 72.0;     // the farthest that light is moved, in logical pixels: at the rim of a large pane (Glass.hpp)
const float GLASS_ZONE  = 46.0;     // how far from the rim it is moved at all there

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
    float turn = smoothstep(-0.5, 0.5, (q.x - q.y) / capillary);
    vec2  far  = vec2(1.0 - turn, turn);                                           // the other edge; on the diagonal of a corner both are
    float ea   = exp(-d / capillary), eb = b * exp(-(2.0 * r - min(q.x, q.y)) / capillary);
    float keep = max(1.0 - (1.0 - ea) * (1.0 - eb), 1e-6);
    vec2  lean = (n * ea * (1.0 - eb) + far * eb * (1.0 - ea)) / keep;
    steeper = length(lean);
    outward = lean / max(steeper, 1e-5) * side;
    return -capillary * log(keep);
}

// The farthest that light is moved or mirrored in a pane of this size: as Dynos::movesOf. `most`: GLASS_MOVES in pixels.
float glassFar(vec2 halfSize, float most) {
    return min(most, min(halfSize.x, halfSize.y) * (GLASS_MOVES / GLASS_ZONE));
}

// How far inwards the light comes from that is seen at the place `at` (from the middle of the pane). At the rim it comes from deep in the
// pane, and the less the further in one looks, with the third power of what is left of the way. So what is seen first runs outwards, turns in a
// wide arc and runs in again: a straight line behind the glass ends in a round hook. The bent edge reaches to the middle of a small
// pane, so the Dock bends as a window does, in proportion to its height, up to the size of GLASS_ZONE.
// Where the corner is as round as that edge is wide, light is moved straight away from the rim. In a tighter one the direction would jump
// from side to side there and break every line. So each of its two edges moves it on its own, as far as the other is through with it: both
// are slopes of one hill, which has no crease.
//   press   how much what is behind is pressed together here, towards `outward`; below 1 it is drawn out
vec2 glassBend(vec2 at, vec2 halfSize, float radius, float depth, vec2 outward, float most, float bend, out float press) {
    const float STEEP = GLASS_MOVES / GLASS_ZONE;
    float far = glassFar(halfSize, most), zone = far / STEEP, left = 1.0 - clamp(depth / zone, 0.0, 1.0);
    press = abs(1.0 - 3.0 * bend * STEEP * left * left);
    vec2  each = 1.0 - clamp((halfSize - abs(at)) / zone, 0.0, 1.0), two = each * each;
    return bend * far * mix(two * each * (1.0 - two * two).yx * sign(at), left * left * left * outward, smoothstep(0.6, 1.0, radius / zone));
}

// How much of its light the edge shows for the setting `bend`: most of it comes at the upper end, and below the middle the glass is a calm one.
float glassStrong(float bend) {
    return bend * bend * bend;
}

// Where what is behind is pressed together, one look a pixel would miss thin lines. So five are laid over each other there, as far apart as
// it is pressed (glassApart, in pixels). Red is bent less than blue, and its looks lie further out: a fine fringe of colour, as real glass
// has one. The five of each colour add up to one, so white stays white.
const vec3  GLASS_OUTER2 = vec3(0.24, 0.09, 0.07), GLASS_OUTER = vec3(0.28, 0.23, 0.14), GLASS_HERE = vec3(0.27, 0.36, 0.27),
            GLASS_INNER  = vec3(0.14, 0.23, 0.28), GLASS_INNER2 = vec3(0.07, 0.09, 0.24);
float glassApart(float press) {
    return max(press - 1.0, 0.0) * 0.3;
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

// How light the glass has to be for text to be read on it: its contrast (WCAG 2) with what the glass shows is then at least `contrast`,
// whatever is behind. Dark glass takes light away, light glass adds some. White comes just to the goal and black to `low`; between them
// the curve is nearly straight for the eye (in the square root of light), so what is soft behind the glass stays soft. One that lets most
// light through and only bends off at the goal makes a flat disc with an edge of everything bright. And the rule looks at nothing but
// this pixel: one that asks how bright it is around here puts a dark cloud around everything bright.
float glassPress(float now, float most, float lift) {
    float s = sqrt(clamp(now, 0.0, 1.0)), top = sqrt(most), low = lift * (1.0 - top), a = sqrt(max(top - low, 0.0001));
    return low + a * a * s / (a + s * (1.0 - a));
}

float glassTone(float now, float text, float own, float contrast) {
    contrast *= 1.01; // a screen has only whole numbers of light, and the nearest may be the one above
    if (own > text) { // the same from the other end: how far from white
        float least = clamp(contrast * (text + 0.05) - 0.05, 0.0, 1.0), far = 1.0 - sqrt(clamp(now, 0.0, 1.0));
        float light = 1.0 - glassPress(far * far, (1.0 - sqrt(least)) * (1.0 - sqrt(least)), 0.0);
        return light * light;
    }
    float dark = glassPress(now, clamp((text + 0.05) / contrast - 0.05, 0.0001, 1.0), 0.2);
    return dark * dark;
}

// The same colour in another light. Mixing it with white or black would make milk or smoke of it. What sets it apart from grey is kept
// instead and grows with the light (at most 1.6 times), and bends off before it leaves the colours a screen has. `vivid`: 1 as it is,
// more: deeper.
vec3 glassLit(vec3 colour, float now, float light, float vivid) {
    vec3  away = colour - now;
    float most = max(max(away.r, away.g), max(away.b, 0.0001)), least = max(-min(min(away.r, away.g), away.b), 0.0001);
    float wish = vivid * min(light / max(now, 0.0001), 1.6), room = max(min((1.0 - light) / most, light / least), 0.0001);
    return light + away * wish * inversesqrt(1.0 + wish * wish / (room * room));
}

// The slope that is as far from the edge as `slope` is in a pane whose edge is not wider: it falls with e^(-depth/l).
float glassNear(float slope, float wide) {
    return GLASS_STEEP * pow(slope / GLASS_STEEP, 1.0 / wide);
}

const float GLASS_VIVID = 1.25; // blurring mixes colours and makes them dull: so much of them comes back
const float GLASS_LEVEL = 0.30; // what is less steep than that looks level: a small picture of it is enough

// What the glass shows. All colours in linear light, 1 is the white of the screen.
//   soft       what is behind, a little blurred, and bent by the glass
//   around     what the steep edge mirrors from beside the pane
//   slope      of the surface here, and which way it leans
//   thickness  of the glass here, next to that of a wide pane
//   body       colour of the glass; its a: how much of it is seen in a wide pane
//   edge       how much wider than usual the edge is (Newton::wideOf), and how much it bends, 0..1
vec3 glassShow(vec3 soft, vec3 around, vec2 outward, float slope, float thickness, vec4 body, float text, float contrast, float shine, vec2 edge) {
    float wide = edge.x, strong = glassStrong(edge.y);
    // Beer and Lambert: each bit of glass takes the same share. Thin glass is clear, thick glass has colour.
    float depth  = thickness / max(cos(slope - asin(sin(slope) / GLASS_INDEX.y)), 0.2);
    float veiled = 1.0 - pow(max(1.0 - body.a, 0.001), depth), own = glassLight(body.rgb);
    vec3  seen   = mix(soft, body.rgb, veiled);

    // The lamp stands at the top left. The edge that turns to it is lit, and so is the one across: there the light leaves again.
    float lamp  = dot(outward, vec2(-0.5665, -0.8240)), lit = lamp > 0.0 ? lamp * lamp : 0.55 * lamp * lamp;
    // Between edge and level the glass is a lens that sends light elsewhere: a little darker, most where no lamp is.
    seen *= 1.0 - mix(0.16, 0.22, strong) * shine * smoothstep(GLASS_LEVEL, 0.80, slope) * (1.0 - 0.6 * lit);

    // The surface: a mirror where it is steep. Further in it mirrors the room, near the edge what is beside the pane.
    float mirrored = glassMirror(slope);
    seen = seen * (1.0 - mirrored) + mirrored * mix(vec3(0.5), around, smoothstep(glassNear(0.55, wide), glassNear(0.95, wide), slope));

    // The glass is one from edge to edge: as soft and as readable everywhere. What shows its curve is the light on it, which fades inwards
    // without an end: brighter where the edge turns to the lamp, darker where it turns away, and the thin edge takes less of what is
    // behind. Where text begins, 5 pixels from the edge of a button or a menu and 16 from that of a window, none of it is left.
    float broad = (wide - 1.0) / 0.8, free = smoothstep(mix(0.70, 0.47, broad), mix(0.90, 0.82, broad), slope), clear = strong * free;
    float bent  = free * pow(min(slope / GLASS_STEEP, 1.0), 11.0 - 8.75 * (wide - 1.0)), now = glassLight(seen);
    // A strong bend is to be seen over a plain or a dark picture too. So up to there the glass is clear: what is bent comes through with its
    // own colour, and dark glass gathers its light, so that what is dark gets lighter and what is white does not glare. A little light of the
    // lamp lies on the slope in those same colours, for white would make milk.
    float through = own > text ? now : 2.4 * now / (1.0 + 3.6 * now);
    float light   = mix(mix(glassTone(now, text, own, contrast), now, 0.3 * bent * (1.0 - strong)), through, 0.9 * clear);
    light += (1.0 - light) * clear * min(shine, 1.0) * (1.0 - smoothstep(0.90, 1.10, slope)) * 0.12 * lit;
    seen = glassLit(seen, now, light, GLASS_VIVID + 0.35 * clear);
    seen = mix(seen * (1.0 - 0.45 * shine * bent * (1.0 - lit)), vec3(1.0), 0.20 * shine * bent * lit);

    // The rim itself, no wider than a line: so steep that it throws back what light there is, everywhere a little.
    float line = smoothstep(glassNear(mix(0.84, 0.94, strong), wide), glassNear(mix(1.08, 1.11, strong), wide), slope) * min(shine * (0.15 + 0.75 * lit), 1.0);
    return clamp(seen + (1.0 - seen) * line, 0.0, 1.0);
}

// The same where the pane is level, which is most of a large one: slope 0, so nothing is bent, and the surface throws back the least
// it can. The result is that of glassShow, for a fraction of the work.
vec3 glassLevel(vec3 soft, float thickness, vec4 body, float text, float contrast) {
    const float LEAST = ((1.0 - 1.5187) / (1.0 + 1.5187)) * ((1.0 - 1.5187) / (1.0 + 1.5187)); // Fresnel, straight down
    float veiled = 1.0 - pow(max(1.0 - body.a, 0.001), thickness), own = glassLight(body.rgb);
    vec3  seen   = mix(soft, body.rgb, veiled) * (1.0 - LEAST) + LEAST * 0.5;
    float now    = glassLight(seen);
    return clamp(glassLit(seen, now, glassTone(now, text, own, contrast), GLASS_VIVID), 0.0, 1.0);
}
