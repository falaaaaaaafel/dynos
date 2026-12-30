// dynOS Newton wallpapers: 5 scenes x light and dark. The physics is computed; newton.md lists the formulas and constants.
// Coordinates p: height = 1, center = (0,0), y points down.
#include <metal_stdlib>
using namespace metal;
struct U { uint w, h, id, s, n; };
constant float PI = 3.14159265;
constant uint RAYS = 1 << 17, PIECES = 16;   // same numbers as in render.swift

// ---- color: calculate in linear light, mix in OKLab
float3 hx(uint h) { float3 c = float3((h >> 16) & 255, (h >> 8) & 255, h & 255) / 255.0; return select(pow((c + 0.055) / 1.055, 2.4), c / 12.92, c <= 0.04045); }
float3 toLab(float3 c) {
    float3 l = float3(dot(c, float3(.4122214708, .5363325363, .0514459929)), dot(c, float3(.2119034982, .6806995451, .1073969566)), dot(c, float3(.0883024619, .2817188376, .6299787005)));
    l = pow(max(l, 0.0), 1.0 / 3.0);
    return float3(dot(l, float3(.2104542553, .7936177850, -.0040720468)), dot(l, float3(1.9779984951, -2.4285922050, .4505937099)), dot(l, float3(.0259040371, .7827717662, -.8086757660)));
}
float3 fromLab(float3 L) {
    float3 l = float3(L.x + .3963377774 * L.y + .2158037573 * L.z, L.x - .1055613458 * L.y - .0638541728 * L.z, L.x - .0894841775 * L.y - 1.2914855480 * L.z); l = l * l * l;
    return max(float3(dot(l, float3(4.0767416621, -3.3077115913, .2309699292)), dot(l, float3(-1.2684380046, 2.6097574011, -.3413193965)), dot(l, float3(-.0041960863, -.7034186147, 1.7076147010))), 0.0);
}
float3 mk(float3 a, float3 b, float t) { return fromLab(mix(toLab(a), toLab(b), clamp(t, 0.0, 1.0))); }

// ---- random numbers
uint pcg(uint v) { uint s = v * 747796405u + 2891336453u; uint w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u; return (w >> 22u) ^ w; }
float h1(uint2 c, uint k) { return float(pcg(c.x + pcg(c.y + pcg(k)))) / 4294967295.0; }

// ---- spectrum: CIE 1931 color matching functions, fit by Wyman, Sloan and Shirley (2013). l in nm.
float lobe(float l, float m, float a, float b) { float t = (l - m) / (l < m ? a : b); return exp(-.5 * t * t); }
float3 cie(float l) {
    return float3(1.056 * lobe(l, 599.8, 37.9, 31.0) + .362 * lobe(l, 442.0, 16.0, 26.7) - .065 * lobe(l, 501.1, 20.4, 26.2),
                  .821 * lobe(l, 568.8, 46.9, 40.5) + .286 * lobe(l, 530.9, 16.3, 31.1), 1.217 * lobe(l, 437.0, 11.8, 36.0) + .681 * lobe(l, 459.0, 26.0, 13.8));
}
float3 xyz2rgb(float3 c) { return float3(dot(c, float3(3.2404542, -1.5371385, -.4985314)), dot(c, float3(-.9692660, 1.8760108, .0415560)), dot(c, float3(.0556434, -.2040259, 1.0572252))); }
constant float L0 = 380, L1 = 730;
// Linear sRGB of one wavelength, scaled so that the mean over 380..730 nm is (1,1,1): the source is the white of the picture.
float3 spectral(float l) { return xyz2rgb(cie(l)) / float3(.36675, .29010, .27733); }

// ---- glass: Schott N-SF11, Sellmeier equation, l in nm
float glassN(float l) { float x = l * l * 1e-6; return sqrt(1.0 + 1.73759695 * x / (x - .013188707) + .313747346 * x / (x - .0623068142) + 1.89878101 * x / (x - 155.23629)); }
float fresnel(float c, float n) {   // reflectance; c = cosine on the way in, n = n(in) / n(out). The beam is polarized in the plane of the table (p).
    float k = 1.0 - n * n * (1.0 - c * c); if (k <= 0) return 1.0; float t = sqrt(k), b = (c - n * t) / (c + n * t); return b * b;
}

// ---- the dynOS square: the superellipse of the logo, |x|^4.6 + |y|^4.6 = 1
constant float SE = 4.6;
float seN(float2 p) { p = abs(p); return pow(pow(p.x, SE) + pow(p.y, SE), 1.0 / SE); }
float2 seG(float2 p) { float2 a = pow(abs(p) / max(seN(p), 1e-5), SE - 1.0); return a * sign(p); }   // gradient of seN
float2 rot(float2 p, float a) { float c = cos(a), s = sin(a); return float2(c * p.x - s * p.y, s * p.x + c * p.y); }

// ---- light tracing
// A piece runs from a to b; c = color, half width in pixels. A negative width marks light that leaves the glass: it is drawn as a
// thin cone (CONE = half angle in radians), so that the many separate rays join into one smooth fan.
struct Piece { float4 ab, c; };
constant float CONE = .004;
struct V { float4 pos [[position]]; float3 c [[flat]]; float d, along, w [[flat]], k [[flat]]; };
vertex V lineV(uint i [[vertex_id]], device const Piece *s [[buffer(0)]], constant U &u [[buffer(1)]]) {
    Piece q = s[i / 6]; uint k = i % 6; V o; o.pos = float4(0, 0, 0, 1); o.c = q.c.rgb; o.w = abs(q.c.a); o.k = q.c.a < 0 ? CONE : 0; o.d = o.along = 0; if (q.c.a == 0) return o;
    float2 R = float2(u.w, u.h), a = q.ab.xy * R.y, b = q.ab.zw * R.y, t = b - a; float l = length(t); if (l < 1e-6) return o; t /= l;
    float e = (k == 0 || k == 2 || k == 3) ? 0.0 : 1.0, sd = ((k == 0 || k == 1 || k == 4) ? -1.0 : 1.0) * (o.w + o.k * l); float2 p = mix(a, b, e) + float2(-t.y, t.x) * sd;
    o.pos = float4(p.x / (.5 * R.x), -p.y / (.5 * R.y), 0, 1); o.d = sd; o.along = e * l; return o;
}
fragment float4 lineF(V v [[stage_in]]) { float w = v.w + v.k * v.along, k = max(1.0 - abs(v.d) / w, 0.0) * v.w / w; return float4(v.c * k, k); }

// ==== 1 PRISM. Block: center, half size, turn. Beam: enters the right face at height BV with angle BA (degrees, block frame), width BW.
struct Block { float2 c; float a, r; };
constant Block PB = { float2(.36, -.03), .36, -.17 };
constant float BV = .085, BA = 242, BW = .0015;
constant float INNER = .16;   // clear glass scatters little: the light inside it is drawn at this share
float2 toBlock(float2 p, Block b) { return rot(p - b.c, -b.r) / b.a; }
float2 fromBlock(float2 p) { return rot(p * PB.a, PB.r) + PB.c; }
void streams(device Piece *q, uint i, constant U &u);
kernel void trace(device Piece *s [[buffer(0)]], constant U &u [[buffer(1)]], uint i [[thread_position_in_grid]]) {
    device Piece *q = s + i * PIECES; for (uint k = 0; k < PIECES; k++) q[k].c = 0;
    if (u.id / 2 == 4) streams(q, i, u); if (u.id / 2 != 0) return;
    float a = fract(.5 + i * .7548776662), b = fract(.5 + i * .5698402910), l = mix(L0, L1, a), n = glassN(l);
    float off = b < .5 ? sqrt(2.0 * b) - 1.0 : 1.0 - sqrt(2.0 - 2.0 * b);   // soft beam profile
    float px = 1.0 / u.h, w = 2.0; float3 E = spectral(l) * BW / (float(RAYS) * w * px);
    float2 d = rot(float2(cos(BA * PI / 180), sin(BA * PI / 180)), PB.r), o = fromBlock(float2(pow(1.0 - pow(abs(BV), SE), 1.0 / SE), BV)) + float2(-d.y, d.x) * off * BW - d * 3.0;
    float2 D = rot(d, -PB.r), O = toBlock(o, PB); uint k = 0;
    // first hit from outside: step, then halve
    float t = 0, dt = .01; bool hit = false; for (int j = 0; j < 1600; j++) { if (seN(O + D * (t + dt)) < 1.0) { hit = true; break; } t += dt; }
    if (!hit) { q[k++] = { float4(o, o + d * 8.0), float4(E, w) }; return; }
    for (int j = 0; j < 20; j++) { dt *= .5; if (seN(O + D * (t + dt)) > 1.0) t += dt; }
    float2 P = O + D * t, N = normalize(seG(P)); float c = -dot(D, N), R = fresnel(c, 1.0 / n);
    q[k++] = { float4(o, fromBlock(P)), float4(E, w) };
    q[k++] = { float4(fromBlock(P), fromBlock(P + reflect(D, N) * 8.0)), float4(E * R, w) };
    D = refract(D, N, 1.0 / n); E *= 1.0 - R;
    for (int m = 0; m < 2; m++) {   // the faces other than the exit are matt black, as in a real spectroscope: nothing goes on from there
        float lo = 1e-4, hi = 3; for (int j = 0; j < 26; j++) { float h = .5 * (lo + hi); if (seN(P + D * h) < 1.0) lo = h; else hi = h; }
        float2 Q = P + D * lo; N = -normalize(seG(Q)); c = -dot(D, N); R = fresnel(c, n); if (m == 0 && R < 1.0) R *= .04;   // the exit corner is coated against reflections
        q[k++] = { float4(fromBlock(P), fromBlock(Q)), float4(E * INNER, w) };
        if (m == 0 && R < 1.0) q[k++] = { float4(fromBlock(Q), fromBlock(Q + refract(D, N, n) * 3.6)), float4(E * (1.0 - R), -w) };
        P = Q; D = reflect(D, N); E *= R; if (max3(abs(E.x), abs(E.y), abs(E.z)) * float(RAYS) < 1e-4) break;
    }
}
constant sampler LS(filter::linear, mip_filter::linear, address::clamp_to_edge);
struct Rnd { uint2 g; uint s, k; float next() { k++; return fract(h1(g, k) + float(s + 1) * (k % 3 == 0 ? .7548776662 : k % 3 == 1 ? .5698402910 : .6180339887)); } float2 two() { float a = next(), b = next(); return float2(a, b); } };
float2 disk(float2 r) { float a = 2 * PI * r.x; return sqrt(r.y) * float2(cos(a), sin(a)); }
float2 gauss(float2 r) { return sqrt(-2.0 * log(max(r.x, 1e-6))) * float2(cos(2 * PI * r.y), sin(2 * PI * r.y)); }
// Smooth (B-spline) reading of a mip level.
float3 soft(texture2d<float> T, float2 v, float lv) {
    float2 R = float2(T.get_width(uint(lv)), T.get_height(uint(lv))), x = v * R - .5, i = floor(x), f = x - i, g = 1.0 - f;
    float2 w0 = g * g * g / 6.0, w1 = (4.0 - 6.0 * f * f + 3.0 * f * f * f) / 6.0, w3 = f * f * f / 6.0, w2 = 1.0 - w0 - w1 - w3, a = w0 + w1, b = w2 + w3, p = (i - .5 + w1 / a) / R, q = (i + 1.5 + w3 / b) / R;
    #define S(X, Y) T.sample(LS, float2(X, Y), level(lv)).rgb
    return a.y * (a.x * S(p.x, p.y) + b.x * S(q.x, p.y)) + b.y * (a.x * S(p.x, q.y) + b.x * S(q.x, q.y));
    #undef S
}
// Light on the table at p: the traced light, plus the glow that a camera lens adds around strong light.
float3 lit(float2 p, texture2d<float> T, constant U &u, float glow, float lod) {
    float2 v = p * float2(u.h) / float2(u.w, u.h) + .5; float3 c = lod > 0 ? soft(T, v, lod) : T.sample(LS, v, level(0)).rgb; float top = log2(float(u.h) / 1600.0);
    float w[7] = { .040, .040, .034, .026, .020, .016, .012 }; for (int i = 0; i < 7; i++) c += glow * w[i] * soft(T, v, clamp(float(int(top + i + 2.5)), 1.0, 9.0));
    if (lod > 0) { float2 e = min(v, 1.0 - v); c *= smoothstep(.0, .03, min(e.x, e.y)); }   // reflections: nothing was traced outside the picture
    return c;
}
float3 studio(float3 d, bool dark) {   // what the glass reflects: a dim room with one soft lamp above and a weak one opposite
    float z = clamp(d.z, 0.0, 1.0), k = smoothstep(.915, .998, dot(d, normalize(float3(.30, -.82, .50)))), m = smoothstep(.80, .99, dot(d, normalize(float3(-.80, .45, .40))));
    return dark ? mk(hx(0x05070e), hx(0x1d2540), z) + k * float3(2.0, 2.3, 3.0) + m * float3(.30, .24, .42) : mk(hx(0x7f8eab), hx(0xf4f7fd), smoothstep(.0, .75, z)) + k * 1.6 + m * .5;
}
constant float RIM = .090, HI = .080;   // the rounded rim: width and height of the block
float3 table(float2 p, Block B, bool dark, texture2d<float> T, constant U &u, float lod) {
    float2 b = toBlock(p, B); float d = (seN(b) - 1.0) / length(seG(b)) * B.a, ds = max((seN(toBlock(p - float2(-.010, .018), B)) - 1.0) * B.a, 0.0), t = clamp(.5 + .60 * p.y - .30 * p.x, 0.0, 1.0);
    float3 c = dark ? mk(hx(0x0a1428), hx(0x1e1533), t) : mk(hx(0xdfe7f5), hx(0xf1ebee), t);
    float sh = d > 0 ? .26 * exp(-d / .012) + .30 * exp(-ds / .055) : 0.0; c *= 1.0 - sh * (dark ? 1.0 : .50);
    return c + lit(p, T, u, dark ? 1.8 : 1.0, lod) * (dark ? 17.0 : 12.0);
}
// Rim profile z(x) = HI (1 - (1-x)^2.6)^(1/2.6), x = 0 at the edge and 1 at the flat top. Returns the height and the slope.
float2 rim(float x) { float e = 2.6, m = 1.0 - clamp(x, 0.0, 1.0), i = max(1.0 - pow(m, e), 1e-4); return float2(HI * pow(i, 1.0 / e), HI / RIM * pow(i, 1.0 / e - 1.0) * pow(m, e - 1.0)); }
// How far Snell's law shifts a vertical ray sideways until it reaches the table.
float shift(float x, float n) { float2 z = rim(x); float a = atan(z.y), b = asin(sin(a) / n); return z.x * tan(a - b); }
float3 slab(float2 p, Block B, bool dark, texture2d<float> T, constant U &u) {   // the table with the glass block on it, seen from above
    float2 b = toBlock(p, B), g = seG(b); float d = (seN(b) - 1.0) / length(g) * B.a; if (d >= 0) return table(p, B, dark, T, u, 0);
    float x = -d / RIM; float2 o = rot(normalize(g), B.r); float3 N = normalize(float3(o * (x < 1 ? rim(x).y : 0.0), 1)), V = float3(0, 0, -1), c = 0; float l[3] = { 610, 545, 465 };
    float z = x < 1 ? rim(x).x : HI, F = .0793 + .9207 * pow(1.0 - N.z, 5.0);
    for (int i = 0; i < 3; i++) {
        float n = glassN(l[i]), s = x < 1 ? shift(x, n) : 0.0, e = .004, k = x < 1 ? 1.0 / clamp(1.0 + (shift(x + e, n) - s) / (e * RIM), .25, 4.0) : 1.0;   // k: the lamp light is focused or spread by the same bend
        c[i] = table(p - o * s, B, dark, T, u, 0)[i] * mix(1.0, k, .45);
    }
    float3 f = reflect(V, N), s = f.z > 0 ? studio(f, dark) : table(p + f.xy * min(z / max(-f.z, .01), .2), B, dark, T, u, 3);
    return c * (1.0 - F) * (dark ? float3(1.18, 1.24, 1.36) : float3(.975, .985, 1.0)) + s * F;
}

// ==== 2 RINGS. A lens with the outline of the dynOS square lies on flat glass. Gap: t = r^2 / 2R. Both faces reflect r0 of the light; the gap passes
// T = 1 / (1 + F sin^2(2 pi t / l)), F = 4 r0 / (1 - r0)^2, and reflects 1 - T. Dark: seen in reflected light. Light: seen in the light from below.
constant Block RB = { float2(-.51, -.02), .385, .17 }; constant float RLAM = .040;   // RLAM: r^2 of the first dark ring at 1000 nm, = l R
float3 rings(float2 p, bool dark, texture2d<float> X, constant U &u, thread Rnd &r) {
    float3 c = slab(p, RB, dark, X, u); float2 b = toBlock(p, RB); float n = seN(b); if (n >= 1) return c;
    float rr = mix(dot(b, b), n * n, smoothstep(.0, .85, n)) * RB.a * RB.a, t = rr / (2 * RLAM) * 1000, r0 = dark ? .20 : .16, F = 4 * r0 / ((1 - r0) * (1 - r0)), j = r.next(); float3 Tr = 0;   // the lens is a sphere at the center and turns square toward its rim
    for (int i = 0; i < 12; i++) { float l = mix(L0, L1, (i + j) / 12), a = sin(2 * PI * t / l); Tr += spectral(l) / (1.0 + F * a * a) / 12; }
    if (!dark) return c * (Tr + .30 * (1.0 - Tr)) * 1.18;
    float2 z = p - float2(-.30, -.20); float g = exp(-dot(z, z) / .075) * smoothstep(1.0, .80, n); return c * mix(float3(1), Tr, .6) + (1.0 - Tr) * g * float3(.72, .86, 1.22) * 1.25;
}

// ==== 3 ORBITS. Shots from a mountain top at r0, level, at speed v: the conic r = r0 q / (1 + (q - 1) cos a), q = (v / vc)^2, a = angle from the mountain.
constant float2 OC = float2(.02, 1.44); constant float OR = 1.30, OH = .070, OA = -.27;   // planet: center, radius; mountain: height, angle
float launch(float2 z) { float r = length(z), c = z.y / r, k = (OR + OH) / r - c; return k <= 0 ? 1e3 : (1.0 - c) / k; }   // the one q that reaches the point z: solved from the conic
float3 warm(float t) { t = clamp(t, 0.0, 1.0) * 3; return t < 1 ? mk(hx(0xffa45c), hx(0xff5f7e), t) : t < 2 ? mk(hx(0xff5f7e), hx(0x9a6bff), t - 1) : mk(hx(0x9a6bff), hx(0x58a6ff), t - 2); }
float3 orbits(float2 p, bool dark, thread Rnd &r) {
    float2 z = p - OC, m = rot(z, -OA); m.y = -m.y; float R = length(z), H = .006, r0 = OR + OH; float3 S = normalize(dark ? float3(.10, -.42, -1.35) : float3(-.30, -.52, .80));
    float t0 = clamp(p.y + .5, 0.0, 1.0); float3 c = dark ? mk(hx(0x060914), hx(0x14163a), t0) : mk(hx(0xd6e4f8), hx(0xf8efee), t0);
    float arc = abs(atan2(m.x, m.y)) * OR, mt = OH * pow(max(1.0 - arc / .13, 0.0), 2.4), top = OR + 8 * H; bool land = R < OR + mt;
    // air: single Rayleigh scattering along the line of sight, density exp(-h / H)
    float3 B = float3(5.8, 13.5, 33.1) * .30, A = 0, Tv = 1;
    if (land) {
        float2 o = z / R; float3 N = R < OR ? float3(z, sqrt(OR * OR - R * R)) / OR : normalize(float3(o + float2(-o.y, o.x) * tanh(m.x / .016) * 2.4 * OH / .13 * pow(max(1.0 - arc / .13, 0.0), 1.4), .7));   // the mountain stands on the horizon
        float l = max(dot(N, S), 0.0); c = dark ? hx(0x05081a) + hx(0x3c5296) * l * .9 : mk(hx(0x8ea4d0), hx(0xf1f5fc), pow(l, .8));
    }
    if (R < top) {
        float ze = sqrt(top * top - R * R), zs = R < OR ? sqrt(OR * OR - R * R) : land ? 0.0 : -ze; int n = 14; float dz = (ze - zs) / n;
        for (int i = 0; i < n; i++) {
            float3 q = float3(z, ze - (i + r.next()) * dz); float h = length(q) - OR, dn = exp(-max(h, 0.0) / H); Tv *= exp(-B * dn * dz);
            float b = dot(q, S), D = length(q - S * b); if (b < 0 && D < OR) continue; float od = 0, sl = sqrt(max(top * top - D * D, 0.0)) - b; for (int k = 0; k < 5; k++) od += exp(-max(length(q + S * sl * (k + .5) / 5) - OR, 0.0) / H) * sl / 5;
            A += Tv * exp(-B * od) * B * dn * dz;
        }
        c = c * mix(float3(1), Tv, dark ? 1.0 : .25) + A * (dark ? .15 + 2.95 * exp(-pow((p.x - .03) / .43, 2.0)) : .9) * .75 * (1.0 + S.z * S.z);
    }
    // the lines: one for every step of 0.1 in q, that is in launch energy. q = 1 is the circle, q = 2 the escape. Brightness follows the time spent, 1 / speed.
    float q = launch(m), e = 2e-4; bool ok = !land && q < 40 && R > r0 * .2; if (ok && m.x < 0) ok = q < 2.0 && r0 * q / (2.0 - q) > OR;
    if (ok) {
        float g = length(float2(launch(m + float2(e, 0)) - launch(m - float2(e, 0)), launch(m + float2(0, e)) - launch(m - float2(0, e)))) / (2 * e), k = max(round(q / .1), 1.0), d = abs(q - k * .1) / max(g, 1e-3), v = sqrt(q), sp = sqrt(max(q - 2.0 * (1.0 - r0 / R), .05));
        bool mark = k == 10 || k == 20; float w = mark ? .00115 : .00072, x = exp(-d * d / (w * w)) * (mark ? 1.6 : .70), f = min(1.0 / sp, 1.6) * smoothstep(2.4, 1.2, v), h = (mark ? .12 : .03) * exp(-d / .006); float3 L = warm((v - .35) / 1.35);
        c = dark ? c + L * (x + h) * f : c * mix(float3(1), L * .75, clamp((x + h) * f * .85, 0.0, .92));
    }
    float dm = length(m - float2(0, r0)); return c + (dark ? 1.0 : .25) * hx(0xffd2a0) * (exp(-dm * dm / 6e-6) * 2.0 + .25 * exp(-dm / .010));   // the muzzle
}

// ==== 4 CRADLE. Steel balls, ray traced. Ball radius = 1.
struct Hit { float t; int i; };
constant float CL = 10, CT = .42; constant float3 CD = float3(-.80, 0, -.60);   // string length, angle of the lifted ball, direction of the row
float3 ball(int i) { float3 c = CD * (2.0 * i); return i == 4 ? c + CD * (CL * sin(CT)) + float3(0, CL * (1 - cos(CT)), 0) : c; }
Hit cast(float3 o, float3 d, int skip) { Hit h = { 1e9, -1 }; for (int i = 0; i < 5; i++) { if (i == skip) continue; float3 q = o - ball(i); float b = dot(q, d), D = b * b - dot(q, q) + 1; if (D < 0 || b > 0) continue; float t = -b - sqrt(D); if (t < h.t) { h.t = max(t, 0.0); h.i = i; } } return h; }
float3 room(float3 d, bool dark) {   // one large lamp in the shape of the dynOS square, a warm wall at the right, a dark floor
    float3 l = normalize(float3(-.30, .86, .42)), a = normalize(cross(l, float3(.17, 0, 1))), b = cross(a, l); float k = dot(d, l), s = k > 0 ? 1.0 - smoothstep(.84, 1.10, seN(float2(dot(d, a), dot(d, b)) / k / .62)) : 0;
    float y = d.y * .5 + .5; float3 c = dark ? mk(mk(hx(0x03050b), hx(0x101a3a), smoothstep(.10, .52, y)), hx(0x33457c), smoothstep(.45, 1.0, y)) : mk(mk(hx(0x8d9cba), hx(0xcfd8ea), smoothstep(.05, .50, y)), hx(0xf7f9fd), smoothstep(.42, .85, y));
    float g = pow(max(dot(d, normalize(float3(.95, .10, -.05))), 0.0), 3.0), h = pow(max(dot(d, normalize(float3(-.85, -.25, .1))), 0.0), 3.0);
    c = mix(c, dark ? hx(0xb8665e) : hx(0xffd8c6), g * (dark ? .55 : .75)); c = mix(c, dark ? hx(0x3a3f98) : hx(0xcdd3fb), h * .6); return c + s * (dark ? float3(1.5, 1.7, 2.15) : float3(.55));
}
float3 cradle(float2 p, bool dark, thread Rnd &r) {
    float3 ro = float3(-1.45, .62, 4.3), ta = float3(-2.17, .20, 0), f = normalize(ta - ro), rt = normalize(cross(f, float3(0, 1, 0))), up = cross(rt, f), d = normalize(f * 1.30 + rt * p.x - up * p.y);
    float2 q = disk(r.two()) * .045; float fd = 3.9; float3 fp = ro + d * fd / dot(d, f), o = ro + rt * q.x + up * q.y; d = normalize(fp - o); float3 c = 0, w = 1; int last = -1; float y = clamp(p.y + .5, 0.0, 1.0);
    float3 bg = dark ? mk(hx(0x0a1122), hx(0x171430), y) : mk(hx(0xdde6f4), hx(0xf4eef0), y);
    for (int k = 0; k < 12; k++) {
        Hit h = cast(o, d, last);
        if (k == 0) {   // strings: two from the top of every ball to the rails
            float best = h.t; float3 sc = 0; for (int i = 0; i < 5; i++) for (int e = -1; e < 2; e += 2) {
                float3 A = ball(i) + float3(0, 1, 0), Bp = CD * (2.0 * i) + float3(0, CL, 0) + float3(CD.z, 0, -CD.x) * (2.6 * e), ab = normalize(Bp - A), n = cross(d, ab); float nn = dot(n, n), dist = abs(dot(A - o, n)) / sqrt(nn); if (dist > .011) continue;
                float3 ao = A - o; float t = dot(cross(ao, ab), n) / nn, u1 = dot(cross(ao, d), n) / nn; if (u1 < 0 || t < 0 || t > best) continue; best = t; float m = dist / .011; sc = dark ? mk(hx(0x8fa4e0), hx(0x1a2140), m) * .55 : mk(hx(0xffffff), hx(0x9fb0cc), m); }
            if (best < h.t) return mix(bg, sc, smoothstep(-.475, -.30, p.y));   // the strings fade out below the menu bar
        }
        if (h.i < 0) { c += w * (k == 0 ? bg : room(d, dark)); break; }
        o += d * h.t; float3 N = normalize(o - ball(h.i)), F0 = float3(.74, .75, .77); d = reflect(d, N); w *= F0 + (1 - F0) * pow(1.0 - max(dot(d, N), 0.0), 5.0); last = h.i;
    }
    return c;
}

// ==== 5 WELLS. Newton's first Query: do bodies act upon light at a distance? Streams of light fall past three masses: a = - sum G M d / (d^2 + s^2)^(3/2).
constant float3 WM[3] = { float3(-.26, .00, .022), float3(.34, -.15, .011), float3(.14, .16, .0035) };   // x, y, G M; the streams start with speed 1
constant int STREAMS = 120, CHUNKS = 64;
float wellR(int i) { return .42 * sqrt(WM[i].z); }
float2 pull(float2 p) { float2 a = 0; for (int i = 0; i < 3; i++) { float2 d = p - WM[i].xy; float q = dot(d, d) + 1e-4; a -= WM[i].z * d / (q * sqrt(q)); } return a; }
void streams(device Piece *q, uint i, constant U &u) {
    int n = i / CHUNKS, k = i % CHUNKS; if (n >= STREAMS) return; float y = (n + .5) / STREAMS - .5, W = .5 * u.w / u.h + .1, h = 2.2 * W / (CHUNKS * PIECES * 4); float2 p = float2(-W, y), v = float2(1, 0); float env = smoothstep(.47, .36, abs(y));
    v += .5 * h * pull(p);
    for (int a = 0; a <= k; a++) for (uint b = 0; b < PIECES; b++) {
        float2 o = p; for (int c = 0; c < 4; c++) { p += h * v; v += h * pull(p); for (int m = 0; m < 3; m++) if (length(p - WM[m].xy) < wellR(m)) return; }   // leapfrog; a stream that hits a body ends
        if (a == k) q[b] = { float4(o, p), float4(warm(1.0 - clamp((length(v) - 1.0) * 3.2, 0.0, 1.0)) * env, 1.1 * u.h / 1600.0 + .35) };
    }
}
float3 wells(float2 p, bool dark, texture2d<float> T, constant U &u) {
    float2 v = p * float2(u.h) / float2(u.w, u.h) + .5; float4 L = T.sample(LS, v, level(0)) * smoothstep(.435, .30, p.y) * smoothstep(-.475, -.38, p.y); float y = clamp(p.y + .5, 0.0, 1.0); float3 c = dark ? mk(hx(0x070b18), hx(0x14122a), y) : mk(hx(0xe6ecf7), hx(0xf5eff0), y);
    if (dark) c += L.rgb * .62 + soft(T, v, 4) * .45 * smoothstep(.435, .30, p.y); else { float m = max3(L.r, L.g, L.b); c = mix(c, L.rgb / max(m, 1e-4) * .85, min(m * .80, .85)); }
    for (int i = 0; i < 3; i++) { float R = wellR(i), d = length(p - WM[i].xy) - R; float2 n = (p - WM[i].xy) / R; float h = sqrt(max(1.0 - dot(n, n), 0.0)), l = max(dot(float3(n, h), normalize(float3(-.4, -.7, .6))), 0.0); float3 b = dark ? mk(hx(0x05060c), hx(0x4a5a90), l) : mk(hx(0xb9c4da), hx(0xffffff), l); c = mix(c, b, smoothstep(.0008, -.0008, d)); }
    return c;
}

kernel void draw(device float4 *o [[buffer(0)]], constant U &u [[buffer(1)]], texture2d<float> T [[texture(0)]], uint2 g [[thread_position_in_grid]]) {
    uint i = g.y * u.w + g.x; Rnd r = { g, u.s, 0 }; float2 p = (float2(g) + r.two() - .5 * float2(u.w, u.h)) / float(u.h); bool dark = u.id & 1; float3 c = 0;
    switch (u.id / 2) { case 0: c = slab(p, PB, dark, T, u); break; case 1: c = rings(p, dark, T, u, r); break; case 2: c = orbits(p, dark, r); break; case 3: c = cradle(p, dark, r); break; default: c = wells(p, dark, T, u); }
    o[i] = u.s == 0 ? float4(c, 1) : o[i] + float4(c, 1);
}
// Finish: bring colors outside sRGB back by mixing in gray, keep the hue where light is stronger than the screen, then sRGB and grain against bands.
kernel void finish(device const float4 *a [[buffer(0)]], device uchar4 *o [[buffer(1)]], constant U &u [[buffer(2)]], uint2 g [[thread_position_in_grid]]) {
    uint i = g.y * u.w + g.x; float3 c = a[i].rgb / a[i].w;
    float y = max(dot(c, float3(.2126, .7152, .0722)), 0.0), m = min3(c.r, c.g, c.b); if (m < 0) c = mix(c, float3(y), m / (m - y - 1e-6)); c = max(c, 0.0);
    float x = max3(c.r, c.g, c.b); if (x > .7) { float z = .7 + .3 * (1.0 - exp(-(x - .7) / .3)); c *= z / x; c = mix(c, float3(z), 1.0 - exp(-max(x - 1.0, 0.0) * .12)); }
    c = select(1.055 * pow(c, 1.0 / 2.4) - .055, c * 12.92, c <= .0031308);
    // Gray grain per pixel, color grain in cells of 4 pixels: JPEG drops finer color grain, and then the hue would change in steps.
    uint2 q = g / 4; float3 n = h1(g, 901) + h1(g, 902) - 1.0 + 1.3 * (float3(h1(q, 903), h1(q, 904), h1(q, 905)) + float3(h1(q, 906), h1(q, 907), h1(q, 908)) - 1.0); c += n / 255.0;
    o[i] = uchar4(uchar3(clamp(c * 255.0 + .5, 0.0, 255.0)), 255);
}
