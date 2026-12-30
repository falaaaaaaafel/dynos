// dynOS wallpapers. 7 series x 4. Coordinates p: height = 1, center = (0,0), y points down.
#include <metal_stdlib>
using namespace metal;
struct U { uint w, h, id, s, n; };
constant float PI = 3.14159265;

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
float3 lighten(float3 c, float d) { float3 L = toLab(c); L.x = clamp(L.x + d, 0.0, 1.0); return fromLab(L); }

// ---- noise
uint pcg(uint v) { uint s = v * 747796405u + 2891336453u; uint w = ((s >> ((s >> 28u) + 4u)) ^ s) * 277803737u; return (w >> 22u) ^ w; }
float h1(int2 c, uint k) { return float(pcg(uint(c.x) + pcg(uint(c.y) + pcg(k)))) / 4294967295.0; }
float gn(float2 p, uint k) {
    int2 i = int2(floor(p)); float2 f = fract(p), u = f * f * f * (f * (f * 6.0 - 15.0) + 10.0); float v[4];
    for (int j = 0; j < 4; j++) { int2 o = int2(j & 1, j >> 1); float a = h1(i + o, k) * 2.0 * PI; v[j] = dot(float2(cos(a), sin(a)), f - float2(o)); }
    return 1.414 * mix(mix(v[0], v[1], u.x), mix(v[2], v[3], u.x), u.y);
}
float fbm(float2 p, uint k, int o) { float s = 0, a = .5; for (int i = 0; i < o; i++) { s += a * gn(p, k + uint(i) * 17u); p = float2x2(.8, .6, -.6, .8) * p * 2.03; a *= .5; } return s; }
float2 rot(float2 p, float a) { float c = cos(a), s = sin(a); return float2(c * p.x - s * p.y, s * p.x + c * p.y); }

// ---- squircle
float ln(float2 m, float n) { m = abs(m); return pow(pow(m.x, n) + pow(m.y, n), 1.0 / n); }
float sq(float2 p, float2 b, float r, float n) { float2 q = abs(p) - b + r; return ln(max(q, 0.0), n) + min(max(q.x, q.y), 0.0) - r; }
float2 gsq(float2 p, float2 b, float r, float n) { float e = .0006; float2 g = float2(sq(p + float2(e, 0), b, r, n) - sq(p - float2(e, 0), b, r, n), sq(p + float2(0, e), b, r, n) - sq(p - float2(0, e), b, r, n)); return g / max(length(g), 1e-6); }

float shade(float d, float w) { return 1.0 - smoothstep(-w, 1.7 * w, d); }

// ---- color field from five points
float3 field(float2 p, float3 a, float3 b, float3 c, float3 d, float3 e, float w, uint k) {
    p += w * float2(gn(p * 1.15 + 3.1, k), gn(p * 1.15 + 9.7, k + 5));
    float2 q[5] = { float2(-.78, -.46), float2(.78, -.46), float2(-.78, .46), float2(.78, .46), float2(.04, .02) }; float3 L[5] = { toLab(a), toLab(b), toLab(c), toLab(d), toLab(e) };
    float s[5] = { .58, .58, .58, .58, .46 }; float3 S = 0; float W = 0;
    for (int i = 0; i < 5; i++) { float2 z = p - q[i]; float g = exp(-dot(z, z) / (s[i] * s[i])) + .004; S += L[i] * g; W += g; }
    return fromLab(S / W);
}

// ==== 1 MIST: giant squircle sheets inside a gradient
float3 mist(float2 p, uint v) {
    float3 c; float amp = .055;
    if (v == 0) c = field(p, hx(0x3a4a8c), hx(0x6a3f7e), hx(0x174a66), hx(0xa04f5c), hx(0x4d4386), .30, 11);
    else if (v == 1) { c = field(p, hx(0xaec6f4), hx(0xdcc6ee), hx(0xb2dfe8), hx(0xf8d3bf), hx(0xd3cdf0), .30, 11); amp = .032; }
    else if (v == 2) c = field(p, hx(0x0b1f3a), hx(0x0f5266), hx(0x14325e), hx(0x2f8f8a), hx(0x0f3b5c), .34, 23);
    else { c = field(p, hx(0xfde7c8), hx(0xf9c9b4), hx(0xf6dfe0), hx(0xf2a98f), hx(0xfbd9bd), .34, 31); amp = .034; }
    float3 L = toLab(c); float sg = v >= 2 ? -1.0 : 1.0;
    for (int i = 0; i < 4; i++) {
        float2 o = float2(sg * (-.62 + .40 * i), .50 - .17 * i); float2 q = rot(p - o, sg * (-.32 + .05 * i));
        float d = sq(q, float2(.52, .52), .40, 3.4);
        L.x += amp * (d < 0 ? .95 * exp(d / .13) - .12 : -.62 * exp(-d / .085));
        L.yz *= d < 0 ? 1.0 + .10 * exp(d / .2) : 1.0;
    }
    return fromLab(L);
}

// ==== 2 HILLS
float3 hills(float2 p, uint v) {
    float3 s0, s1, s2, su, far, near, mistc, gn0, gw; float2 sp; float sr, gl;
    if (v == 0) { s0 = hx(0x2a0b35); s1 = hx(0x8f2551); s2 = hx(0xff8f5e); su = hx(0xffdf9e); far = hx(0xb8456a); near = hx(0x160622); mistc = hx(0xd9606a); sp = float2(.20, -.035); sr = .118; gl = .55; gn0 = hx(0xffa066); gw = hx(0xf2456a); }
    else if (v == 1) { s0 = hx(0xb9d0f5); s1 = hx(0xe3d5f0); s2 = hx(0xffe3d2); su = hx(0xfffaf0); far = hx(0xcfc3e6); near = hx(0x6f78b4); mistc = hx(0xf3dfe6); sp = float2(-.26, -.07); sr = .098; gl = .17; su = hx(0xffffff); gn0 = hx(0xfff0dc); gw = hx(0xffd9d2); }
    else if (v == 2) { s0 = hx(0x050816); s1 = hx(0x0f1c40); s2 = hx(0x35538a); su = hx(0xf2f1e6); far = hx(0x2f4b80); near = hx(0x03050d); mistc = hx(0x4a6da6); sp = float2(.31, -.17); sr = .062; gl = .20; gn0 = hx(0xa9c4ff); gw = hx(0x3d68c4); }
    else { s0 = hx(0xd5ecec); s1 = hx(0xe6f3e6); s2 = hx(0xfdf6d8); su = hx(0xfffdf0); far = hx(0xb7dacf); near = hx(0x2f7a6b); mistc = hx(0xe9f5e4); sp = float2(.05, -.03); sr = .086; gl = .17; su = hx(0xffffff); gn0 = hx(0xfffbe0); gw = hx(0xf4f6cf); }
    float t = smoothstep(-.52, .17, p.y); float3 c = t < .55 ? mk(s0, s1, t / .55) : mk(s1, s2, (t - .55) / .45);
    if (v == 2) for (int k = 0; k < 2; k++) { float g = k == 0 ? 46 : 92; int2 ce = int2(floor(p * g)); float r = h1(ce, 71 + k); if (r > .86) { float2 o = float2(h1(ce, 5 + k), h1(ce, 6 + k)) * .7 + .15; float dd = length(fract(p * g) - o) / g; c += float3(.85, .92, 1) * exp(-dd * dd / 5e-7) * (r - .86) * 5.0 * smoothstep(.12, -.25, p.y); } }
    float2 q = p - sp; float d = ln(q, 2.7) - sr;
    c += gn0 * gl * .62 * exp(-max(d, 0.0) / .040) + gw * gl * .40 * exp(-max(d, 0.0) / .19);
    if (d < 0) c = v == 2 ? mk(su, hx(0xc9cbd6), .5 + 1.1 * fbm(q * 11.0, 9, 4)) : mk(su, mk(su, s2, (v & 1) ? .30 : .55), smoothstep(-.2 * sr, sr, q.y));
    for (int i = 0; i < 8; i++) {
        float k = i / 7.0, f = mix(1.15, 2.1, k), x = p.x * f + i * 13.73 + v * 5.1, A = mix(.115, .20, k);
        float n = 0, a = 1; for (int o = 0; o < 6; o++) { n += a * gn(float2(x * pow(2.05, float(o)), i * 7.1 + o * 3.3), 40 + v); a *= mix(.40, .47, k); }
        float r = mix(.085, .475, pow(k, 1.12)) - A * n * .62; if (i > 4) r -= .0035 * abs(gn(float2(x * 70.0, i), 3)) * (k - .4) * 2.0;
        if (p.y > r) {
            float dy = p.y - r; float3 b = mk(far, near, pow(k, .82));
            b = mk(b, mistc, (1.0 - k * .62) * .62 * smoothstep(0.0, .15 + .06 * k, dy));
            b += mix(gn0, gw, (v & 1) ? 0.0 : .8) * gl * .55 * exp(-dy / .010) * exp(-pow((p.x - sp.x) / .28, 2.0)) * (1.0 - k) * (v == 2 ? .8 : .6);
            c = b;
        }
    }
    return c;
}

// ==== 3 ISLAND: the Island shape holds back the light
float3 island(float2 p, uint v) {
    if (v == 0) {
        float2 q = p - float2(0, .035), b = float2(.315, .092); float d = sq(q, b, .092, 3.0);
        float3 w = field(q * float2(1.75, 2.2), hx(0x3f7bff), hx(0xff6aa8), hx(0x3a3fd0), hx(0xffa25e), hx(0x9b6bff), .22, 4);
        float3 w2 = field(q * float2(.62, .75), hx(0x3f6bff), hx(0xff5f9c), hx(0x3b3fc8), hx(0xe0568c), hx(0x8a5cf0), .10, 4); float dir = .16 + .84 * smoothstep(-.55, .9, dot(normalize(q * float2(.45, 1.0) + 1e-5), normalize(float2(.28, -1.0))));
        float3 c = hx(0x050508) + w2 * .030 * exp(-length(q * float2(.7, 1)) / .35);
        float dp = max(d, 0.0); if (d > 0) c += w * dir * (1.55 * exp(-dp / .0075) + .62 * exp(-dp / .038)) + w2 * dir * .19 * exp(-dp / .17);
        else c = hx(0x020203) + w * dir * (.50 * exp(d / .0016) + .030 * exp(d / .03));
        return c;
    }
    if (v == 1) {
        float2 q = p - float2(0, .035); float3 c = field(p, hx(0xa9c1f2), hx(0xd6c0ec), hx(0xaedce6), hx(0xf6cdb8), hx(0xd9d2f1), .24, 8);
        for (int i = 10; i >= 0; i--) {
            float g = .012 * i + .0062 * i * i; float2 b = float2(.235, .066) + g; float d = sq(q, b, .066 + g * .92, 3.0), ds = sq(q - float2(0, .011 + .0012 * i), b, .066 + g * .92, 3.0);
            float3 L = toLab(c); L.x -= (i == 0 ? .20 : .070) * exp(-max(ds, 0.0) / (i == 0 ? .026 : .017)) * step(0.0, d); c = fromLab(L);
            if (d < 0) { float3 m = field(p, hx(0xb4c9f6), hx(0xdcc8f0), hx(0xb9e2ea), hx(0xf9d5c2), hx(0xe0daf5), .24, 8); c = i == 0 ? mk(hx(0xffffff), hx(0xf1f2fa), (q.y + .07) / .14) : lighten(m, .035 * (1.0 - i / 10.0) + .020 * exp(d / .006)); }
        }
        return c;
    }
    if (v == 2) {
        float2 q = p - float2(0, .02); uint pal[10] = { 0x0c0a1c, 0x171238, 0x251a5c, 0x3f2282, 0x6a2b98, 0x9c3596, 0xd04a7e, 0xf27562, 0xffa968, 0xffe1a6 };
        float3 c = mk(hx(pal[0]), hx(0x14102c), p.y + .5);
        for (int i = 1; i < 10; i++) {
            float k = pow(.795, float(i - 1)); float2 b = float2(.70, .435) * k; float2 z = rot(q, .055 * (i - 1)); float r = min(b.x, b.y) * .86, d = sq(z, b, r, 3.2), ds = sq(rot(q - float2(.004, .016) * (.5 + k), .055 * (i - 1)), b, r, 3.2);
            if (d < 0) { float3 b0 = lighten(hx(pal[i]), .02 * (-q.y / max(b.y, .02))); c = lighten(b0, -.17 * exp(min(ds, 0.0) / (.034 * (.35 + k)))); }
            else c += hx(pal[min(i + 1, 9)]) * .30 * exp(-d / .0016) * (.35 + .65 * smoothstep(-.2, .25, z.y / b.y));
        }
        return c;
    }
    float2 q = p - float2(0, .03), b = float2(.275, .275); float d = sq(q, b, .235, 3.1), ds = sq(q - float2(.018, .050), b, .235, 3.1); float3 base = field(p, hx(0xeef1f8), hx(0xf4eef6), hx(0xe6ecf4), hx(0xf3ebea), hx(0xf1f1f8), .2, 5), c = base;
    if (d > 0) { c = lighten(c, -.135 * shade(ds, .075) - .070 * shade(sq(q - float2(.006, .014), b, .235, 3.1), .020)); return lighten(c, .030 * exp(-max(sq(q + float2(.02, .035), b, .235, 3.1), 0.0) / .05)); }
    float2 g = gsq(q, b, .235, 3.1); float w = .105, s = 1.0 - clamp(-d / w, 0.0, 1.0); s = s * s * (3 - 2 * s) * .92; float3 n = normalize(float3(g * s, sqrt(max(1.0 - s * s, .03))));
    float a = atan2(n.y, n.x); float3 ir = .5 + .5 * cos(float3(0, 2.1, 4.2) + a * 1.0 + s * 5.2 + 1.2); ir = mk(mk(hx(0x9cc4ff), hx(0xffb3c9), ir.x), hx(0xffe0a8), ir.y * .55);
    float li = dot(n, normalize(float3(-.42, -.66, .62))); c = mk(lighten(base, .035), ir, .92 * smoothstep(.02, .80, s)); c = lighten(c, .20 * (li - .62));
    return c + .55 * pow(max(dot(n, normalize(float3(-.30, -.52, .80))), 0.0), 90.0) * s;
}

// ==== 4 GLASS
float3 backdrop(float2 p, uint v) {
    if (v == 0) {
        float3 c = field(p, hx(0x0a0d20), hx(0x190f30), hx(0x071a28), hx(0x24101e), hx(0x100e26), .2, 3); float2 q = rot(p, -.62); q.x += .05 * sin(q.y * 3.1 + 1.0) + .05 * gn(q * 1.4, 5);
        float x[6] = { -.47, -.27, -.12, .06, .22, .43 }, w[6] = { .030, .052, .018, .060, .024, .040 }; uint k[6] = { 0x2f6bff, 0x5a4bff, 0x9f6bff, 0xe0509c, 0xff7a5c, 0xffb45e };
        for (int i = 0; i < 6; i++) { float d = abs(q.x - x[i]) - w[i]; c += hx(k[i]) * (.85 * smoothstep(.010, -.022, d) * (.74 + .26 * sin(q.y * 2.0 + i)) + .10 * exp(-max(d, 0.0) / .05)); }
        return c;
    }
    if (v == 1) return field(p * 1.05, hx(0xc3d8f7), hx(0xe9d6ee), hx(0xb7dfe9), hx(0xf6d2c3), hx(0xe6e6f7), .5, 14);
    if (v == 2) {
        float3 c = field(p, hx(0x060a18), hx(0x0d0a20), hx(0x08142a), hx(0x1a0d1c), hx(0x0b1026), .3, 6); uint k[5] = { 0xffa64d, 0xff5e6c, 0x5a8cff, 0xffd58a, 0x9a6bff };
        for (int i = 0; i < 46; i++) { int2 z = int2(i, 3); float2 o = float2((h1(z, 1) - .5) * 1.75, .04 + (h1(z, 2) - .35) * .46); float r = mix(.012, .058, pow(h1(z, 3), 2.0)); float d = ln(p - o, 3.0) - r; c += hx(k[int(h1(z, 4) * 4.99)]) * (.50 * smoothstep(.0045, -.0045, d) * (.62 + .38 * smoothstep(-r, 0.0, d)) + .06 * exp(-max(d, 0.0) / .04)) * mix(.35, 1.0, h1(z, 5)); }
        return c;
    }
    float3 c = field(p, hx(0xb8d2f8), hx(0xe2ccf1), hx(0xbfe6ea), hx(0xffd0b8), hx(0xf0d9ea), .35, 19); float2 q = rot(p, .5); float d = abs(fract(q.x * 7.0 + .3 * sin(q.y * 4.0)) - .5); return lighten(c, .035 * smoothstep(.30, .18, d) - .012);
}
float3 glassAt(float2 p, uint v, float3 c, float2 q, float2 b, float r, float w, float k, float dark) {
    float d = sq(q, b, r, 3.2), ds = sq(q - float2(0, .026), b, r, 3.2); if (d > 0) return lighten(c, -dark * exp(-max(ds, 0.0) / .045));
    float2 g = gsq(q, b, r, 3.2); float s = 1.0 - clamp(-d / w, 0.0, 1.0), o = k * (pow(s, 2.2) * 1.0 + .10 * s); float3 e;
    for (int i = 0; i < 3; i++) e[i] = backdrop((p - g * o * (1.0 + .10 * (i - 1))) * .985, v)[i];
    float a = dot(g, normalize(float2(-.45, -.9))); e = lighten(e, v == 3 ? .035 : .018);
    return e + (.70 * pow(max(a, 0.0), 2.0) + .30 * pow(max(-a, 0.0), 3.0)) * exp(d / .0024) + .11 * pow(s, 3.0) * (.5 + .5 * a);
}
float3 glass(float2 p, uint v) {
    if (v == 0) return glassAt(p, 0, backdrop(p, 0), rot(p - float2(0, .03), 0), float2(.42, .255), .20, .115, .20, .05);
    if (v == 3) { float3 c = backdrop(p, 3); c = glassAt(p, 3, c, p - float2(-.20, -.10), float2(.33, .074), .074, .062, .11, .06); c = glassAt(p, 3, c, p - float2(.23, .075), float2(.27, .074), .074, .062, .11, .06); return glassAt(p, 3, c, p - float2(-.10, .25), float2(.20, .074), .074, .062, .11, .06); }
    float3 c = v == 1 ? lighten(backdrop(p, 1), .012 * gn(p * 260.0, 2)) : 0;
    if (v == 2) { for (int i = 0; i < 7; i++) c += backdrop(p + .011 * float2(cos(i * .898), sin(i * .898)), 2) / 7.0; c = c * .80 + hx(0x141a30) * .22; }
    float G[4] = { 6.5, 12.0, 24.0, 52.0 }, P[4] = { .34, .46, .55, .50 };
    for (int l = 0; l < 4; l++) { int2 ce = int2(floor(p * G[l]));
        for (int j = 0; j < 9; j++) { int2 z = ce + int2(j % 3 - 1, j / 3 - 1); uint kk = 100 + l * 31 + v; if (h1(z, kk) > P[l]) continue;
            float2 o = (float2(z) + .5 + .55 * (float2(h1(z, kk + 1), h1(z, kk + 2)) - .5)) / G[l]; float r = mix(.13, .36, pow(h1(z, kk + 3), 1.7)) / G[l]; float2 q = (p - o) * float2(1.0, mix(.80, .96, h1(z, kk + 4))); q += r * .10 * float2(gn(q / r * 1.1 + float2(z), 7), gn(q / r * 1.1 - float2(z), 8));
            float d = length(q) / r; if (d < 1.0) { float2 n = q / r; float3 e = backdrop(o - n * (.085 + r * 2.2) * float2(1.25, 1.0) * (.35 + .65 * d), v); float rim = smoothstep(.62, 1.0, d);
                e = v == 1 ? lighten(e, .035 - .20 * rim * (.55 - .45 * n.y) + .10 * smoothstep(.35, .95, n.y) * (1.0 - rim)) : e * (1.25 - .85 * rim) + hx(0x7f97d6) * .10 * smoothstep(.2, .95, n.y) * (1.0 - rim * .6);
                float2 hl = n - float2(-.34, -.42); return e + (v == 1 ? .75 : .55) * exp(-dot(hl, hl) / .014); }
            float sh = length(q - float2(0, r * .22)) / r; if (sh < 1.35) c = lighten(c, -(v == 1 ? .055 : .02) * smoothstep(1.35, .85, sh)); } }
    return c;
}

// ==== 5 FOLDS: cloth
float pleat(float2 p) {   // silk: sharp ridges, gentle valleys
    float2 q = rot(p, 1.02); q += .26 * float2(gn(q * .80 + 1.3, 62), gn(q * .80 + 8.1, 66));
    float a = q.x * 6.2 + 1.5 * gn(q * float2(1.0, .5), 72), b = q.x * 14.5 + 2.6 * gn(q * float2(1.3, .6) + 5.0, 73);
    float r1 = 1.0 - sqrt(pow(sin(a), 2.0) + .0012), r2 = 1.0 - sqrt(pow(sin(b), 2.0) + .004);
    return pow(r1, 1.5) + .30 * pow(r2, 1.4) * smoothstep(-.45, .55, gn(q * 1.3 + 2.0, 74)) + .10 * sin(a * 2.0 + 1.0);
}
float edgeL(float x, int i, uint v) { return -.60 + .152 * i + .150 * sin(x * 1.75 + i * .36 + (v == 0 ? .4 : 2.2)) + .060 * sin(x * 3.3 - i * .52 + 1.1) + .10 * gn(float2(x * .9, i * .23), 210 + v); }
float3 sheets(float2 p, uint v) {
    uint DK[9] = { 0x070820, 0x0e1348, 0x1c2a8c, 0x3a3fd0, 0x6a48e2, 0xa04bd8, 0xd955b4, 0xf9738c, 0xffa27c }, LT[9] = { 0xdde8fd, 0xd6e0fb, 0xd8d6f8, 0xe3d2f4, 0xf0d0ea, 0xf8d2dc, 0xfddcd0, 0xffe8d6, 0xfff3e6 };
    float2 q = rot(p, v == 0 ? -.42 : .40); bool lit = v == 1; int k = 0; for (int i = 1; i < 9; i++) if (q.y > edgeL(q.x, i, v)) k = i;
    float e = .001, y0 = edgeL(q.x, k, v), s0 = (edgeL(q.x + e, k, v) - y0) / e, d = (q.y - y0) / sqrt(1 + s0 * s0), dn = 1.0;
    for (int i = k + 1; i < 9; i++) { float y1 = edgeL(q.x, i, v), s1 = (edgeL(q.x + e, i, v) - y1) / e; dn = min(dn, (y1 - q.y) / sqrt(1 + s1 * s1)); }
    float3 b = lit ? hx(LT[k]) : hx(DK[k]), n = lit ? hx(LT[min(k + 1, 8)]) : hx(DK[min(k + 1, 8)]), c = mk(n, b, smoothstep(-.02, .20, d) * .85 + .10 * gn(q * float2(1.2, 2.0), 215)); if (k == 0) d = 1;
    float3 L = toLab(c); L.x += (lit ? .030 : .075) * exp(-d / .055) + (lit ? .035 : .10) * exp(-d / .0016) - (lit ? .085 : .150) * exp(-max(dn, 0.0) / .060) - (lit ? .035 : .06) * exp(-max(dn, 0.0) / .010) + (lit ? .012 : .03) * sin(q.x * 2.2 + k);
    L.yz *= 1.0 + (lit ? .9 : .10) * exp(-max(dn, 0.0) / .060); L.x = clamp(L.x, 0.0, 1.0); return fromLab(L);
}
float3 sand(float2 p) {
    float3 c = mk(hx(0xf3e6da), hx(0xfbd9bf), smoothstep(-.5, .05, p.y)); float X[6] = { .42, -.38, .55, -.10, -.80, .38 }, Y[6] = { -.055, -.030, .055, .085, .235, .330 }, A[6] = { .075, .110, .120, .190, .190, .200 }, W[6] = { .42, .50, .55, .66, .62, .85 };
    for (int i = 0; i < 6; i++) {
        float k = i / 5.0, u = (p.x - X[i]) / W[i], h = u < 0 ? exp(-pow(-u, 1.55) * 1.25) : exp(-pow(u, 1.25) * 1.9), r = Y[i] + A[i] * (1.0 - h) - .012 * gn(float2(p.x * 2.2, i * 3.1), 230);
        if (p.y < r) continue;
        float dy = p.y - r, y = p.y - (Y[i] - .004), xc = X[i] + y * mix(.35, .75, k) + .085 * sin(y * mix(16.0, 7.0, k) + i) * smoothstep(0.0, .10, y), sd = p.x - xc;
        float shadow = smoothstep(-.0012 - .05 * y, .0012 + .015 * y, sd), farB = exp(-max(sd, 0.0) / mix(.34, .62, k));
        float3 li = mk(hx(0xf7d3b0), hx(0xf2b583), k), dk = mk(hx(0xc98f78), hx(0x8a4f4a), k); float t = shadow * farB; li = lighten(li, .035 * exp(-dy / .03) - .05 * smoothstep(0.0, .35, dy));
        float per = mix(300.0, 95.0, smoothstep(0.0, .32, dy)) * mix(1.3, 1.0, k), phase = dy * per + 5.0 * gn(p * float2(4.0, 7.0) + i, 240) + p.x * 26.0, rp = sin(phase) * .7 + .3 * sin(phase * 2.0 + .8);
        float3 b = mk(li, dk, t); b = lighten(b, rp * mix(.0035, .021, k) * smoothstep(.01, .10, dy) * (1.0 - .65 * t)); b = mk(b, hx(0xfbdcc6), (1.0 - k) * .42); c = b;
    }
    return c;
}
float3 silk(float2 p) {
    float e = .0007; float h = pleat(p); float2 g = float2(pleat(p + float2(e, 0)) - pleat(p - float2(e, 0)), pleat(p + float2(0, e)) - pleat(p - float2(0, e))) / (2 * e) * .105;
    float3 n = normalize(float3(-g, 1)), l = normalize(float3(-.50, -.62, .60)); uint K[6] = { 0x140303, 0x4d0d08, 0xa52a10, 0xe85a1a, 0xff9850, 0xffd9a8 };
    float t = clamp(.50 + 1.05 * (dot(n, l) - .60) + .13 * (h - .6) + .16 * (p.x * .55 + p.y * .75) + .05 * gn(p * 1.4, 77), 0.0, 1.0) * 4.6; int i = int(min(floor(t), 4.0));
    float3 c = mk(hx(K[i]), hx(K[i + 1]), smoothstep(0.0, 1.0, t - i) * .5 + (t - i) * .5);
    return c + hx(0xffc890) * .22 * pow(max(dot(n, normalize(l + float3(0, 0, 1))), 0.0), 60.0) + hx(0xff3a4a) * .06 * pow(max(dot(n, normalize(float3(.7, .35, .4))), 0.0), 3.0);
}
float3 folds(float2 p, uint v) { return v < 2 ? sheets(p, v) : v == 3 ? sand(p) : silk(p); }

// ==== 6 LINES
float fc(float2 p, uint v) { return v == 0 ? fbm(p * 1.35 + float2(2.7, .4), 120, 3) * 1.15 + .10 * p.y : p.y * .95 + .30 * gn(p * float2(1.0, 1.5) + 4.0, 131) + .11 * gn(p * float2(2.2, 3.0), 133); }
float3 lines(float2 p, uint v) {
    float lw = 1.05 / 1600.0, e = .0008;
    if (v == 0 || v == 3) {
        float f = fc(p, v); float2 g = float2(fc(p + float2(e, 0), v) - f, fc(p + float2(0, e), v) - f) / e; float N = v == 0 ? 44.0 : 62.0, z = f * N, k = floor(z + .5), d = abs(z - k) / (N * max(length(g), .02));
        if (v == 0) { float t = clamp(f * 1.35 + .5, 0.0, 1.0); float3 w = t < .5 ? mk(hx(0x2b5cff), hx(0xa45cf0), t * 2) : mk(hx(0xa45cf0), hx(0xff9a62), t * 2 - 1), b = mk(hx(0x05060d), hx(0x15132c), t); bool major = fmod(abs(k), 5.0) < .5; float L = lw * (major ? 1.5 : .72);
            return mix(b, w, smoothstep(L + .0003, L - .0003, d) * (major ? .95 : .42)) + w * .035 * exp(-d / .006); }
        float3 w = field(p, hx(0x3c62d8), hx(0x8a55cc), hx(0x1d8fa8), hx(0xe2705a), hx(0x6a58d0), .3, 140), b = field(p, hx(0xeef2fc), hx(0xf6effa), hx(0xebf6f8), hx(0xfdf0ea), hx(0xf5f3fb), .3, 141); float th = .5 + .5 * gn(p * float2(1.4, 4.0) + k * .13, 137), L = lw * mix(.45, 2.6, pow(th, 1.6));
        return mix(b, w, smoothstep(L + .0003, L - .0003, d) * mix(.35, .92, th));
    }
    if (v == 1) {
        float3 b = mk(hx(0xf3f1fb), hx(0xfdeee8), p.y + .5); float x = p.x;
        for (int j = 63; j >= 0; j--) { float k = j / 63.0, y0 = mix(-.17, .40, k), en = exp(-pow((x - .05 * sin(j * .21)) / mix(.30, .40, k), 2.0)); float h[2];
            for (int i = 0; i < 2; i++) { float X = x + i * .001; float n = .55 * abs(gn(float2(X * 4.2 + j * .045, j * .115), 150)) + .32 * abs(gn(float2(X * 10.0, j * .19), 151)) + .06 * abs(gn(float2(X * 30.0, j * .5), 152)); h[i] = y0 - en * n * .36; }
            float s = (h[1] - h[0]) / .001, d = (p.y - h[0]) / sqrt(1 + s * s); if (d > -lw * .9) { if (d < lw * .9) { float fd = smoothstep(.80, .30, abs(x)); return mix(b, mk(mk(hx(0x3f63e0), hx(0xa24fc4), k * 1.7), hx(0xf0705c), k * 1.8 - .75), (.25 + .75 * en) * fd); } return b; } }
        return b;
    }
    float3 c = field(p, hx(0x070b1a), hx(0x120a22), hx(0x06141d), hx(0x1a0b14), hx(0x0b0a1a), .2, 160);
    for (int i = 0; i < 2; i++) { float2 o = i == 0 ? float2(-.30, .07) : float2(.30, .03), q = p - o; float r = ln(q, 3.2), z = r * 58.0, k = floor(z + .5), d = abs(z - k) / 58.0, fd = exp(-r / .42) * smoothstep(.5, 2.0, k); float3 w = i == 0 ? mk(hx(0x4a86ff), hx(0x7a5cff), r * 2.0) : mk(hx(0xff9a5c), hx(0xe5509a), r * 2.0); float L = lw * 1.15; c += w * (smoothstep(L + .0003, L - .0003, d) * .95 * fd + .10 * exp(-r / .10)); if (k < .5 && r < .5 / 58.0) c += w * .9; }
    return c;
}

// ==== 7 TILES
float3 tiles(float2 p, uint v) {
    if (v < 2) {
        float s = .1; float2 z = p / s + float2(0, .5); int2 ce = int2(floor(z + .5)); float2 q = (z - float2(ce)) * s, o = float2(ce) * s - float2(0, .5 * s); float2 b = s * .455; float r = s * .30, d = sq(q, b, r, 3.4), a = h1(ce, 180);
        if (v == 0) {
            float3 w = field(p, hx(0x2f62ff), hx(0x9a4dff), hx(0x1aa0c8), hx(0xff7a4a), hx(0xd04a9a), .3, 170); float sw = exp(-pow((dot(p, normalize(float2(.62, .78))) - .13 + .05 * gn(p * 2.0, 172)) / .20, 2.0));
            float3 c = d > 0 ? w * (.03 + 1.35 * sw) : hx(0x08080c); if (d < 0) { float2 g = gsq(q, b, r, 3.4); c = lighten(c, .030 * a + .035 * (.5 - q.y / s) * .6); c += w * sw * .42 * exp(d / .0040) + .055 * exp(d / .0018) * max(-g.y, 0.0); } return c;
        }
        float3 bg = field(p, hx(0xe4e9f6), hx(0xeee6f4), hx(0xe0edf2), hx(0xf5e8e2), hx(0xeae9f5), .3, 174); float ds = sq(q - float2(.003, .008), b, r, 3.4); if (d > 0) return lighten(bg, -.045 - .11 * exp(-max(ds, 0.0) / .008));
        uint k[4] = { 0x5a86f5, 0x9a78e6, 0xf08a72, 0xf3bd62 }; bool ac = (ce.x == -5 && ce.y == 3) || (ce.x == 4 && ce.y == 2) || (ce.x == 6 && ce.y == 4) || (ce.x == -2 && ce.y == 4); float3 c = ac ? hx(k[ce.x == -5 ? 3 : ce.x == -2 ? 2 : ce.x == 4 ? 0 : 1]) : lighten(bg, .028 + .018 * (a - .5)); float2 g = gsq(q, b, r, 3.4);
        float lt = dot(g, normalize(float2(-.45, -.9))); return lighten(c, .028 * (.5 - q.y / s) + (.055 * max(lt, 0.0) - .060 * max(-lt, 0.0)) * exp(d / .0055));
    }
    float s = v == 2 ? .0125 : .0165; int2 ce = int2(floor(p / s)); float2 o = (float2(ce) + .5) * s, q = p - o; float t;
    if (v == 2) {
        float2 z = o - float2(0, .06); float R = .335, r = ln(z, 2.7) / R; float3 n = float3(z / R, sqrt(max(1.0 - r * r, 0.0))); float li = r < 1 ? pow(max(dot(n, normalize(float3(.34, -.46, .82))), 0.0), 1.05) : 0; float rim = smoothstep(1.0, .90, r); t = mix(.040 + .035 * gn(o * 3.0, 190), .16 + .84 * li, rim);
        float3 w = field(z * 1.9, hx(0x4a7cff), hx(0xffc27a), hx(0x3a2f9e), hx(0xf0568a), hx(0xb06bff), .1, 191); float d = sq(q, float2(s * .47 * sqrt(t)), s * .30 * sqrt(t), 3.0); return d < 0 ? w * (.26 + 1.02 * t) : hx(0x06060c);
    }
    float y = o.y - .10 - .16 * sin(o.x * 3.2 + .6) - .06 * gn(o * 2.2, 195); t = smoothstep(-.20, .42, y) * .92 + .10 * gn(o * 2.6, 196); t = clamp(t, .012, .94); float3 b = field(p, hx(0xf4f6fd), hx(0xf9f2fb), hx(0xf0f7fa), hx(0xfdf3ee), hx(0xf7f5fc), .2, 197), w = field(o, hx(0x7aa2f7), hx(0xb48cf0), hx(0x4fb3c8), hx(0xf58d70), hx(0xc58ae0), .3, 198);
    float d = sq(q, float2(s * .48 * sqrt(t)), s * .32 * sqrt(t), 3.0); return d < 0 ? w : b;
}

kernel void draw(device float4 *o [[buffer(0)]], constant U &u [[buffer(1)]], uint2 g [[thread_position_in_grid]]) {
    uint i = g.y * u.w + g.x; float2 j = fract(float2(.7548776662, .5698402910) * float(u.s + 1) + float2(h1(int2(g), 1), h1(int2(g), 2)));
    float2 p = (float2(g) + j - .5 * float2(u.w, u.h)) / float(u.h); uint s = u.id / 4, v = u.id % 4; float3 c;
    switch (s) { case 0: c = mist(p, v); break; case 1: c = hills(p, v); break; case 2: c = island(p, v); break; case 3: c = glass(p, v); break; case 4: c = folds(p, v); break; case 5: c = lines(p, v); break; default: c = tiles(p, v); }
    c = min(max(c, 0.0), 4.0); o[i] = u.s == 0 ? float4(c, 1) : o[i] + float4(c, 1);
}
// Finish: roll off highlights softly, convert to sRGB, add grain so that gradients show no bands.
kernel void finish(device const float4 *a [[buffer(0)]], device uchar4 *o [[buffer(1)]], constant U &u [[buffer(2)]], uint2 g [[thread_position_in_grid]]) {
    uint i = g.y * u.w + g.x; float3 c = a[i].rgb / a[i].w; c = select(c, .8 + .2 * (1.0 - exp(-(c - .8) / .2)), c > .8); c = select(1.055 * pow(c, 1.0 / 2.4) - .055, c * 12.92, c <= .0031308);
    float n = h1(int2(g), 901) + h1(int2(g), 902) - 1.0; c += n * 1.5 / 255.0; o[i] = uchar4(uchar3(clamp(c * 255.0 + .5, 0.0, 255.0)), 255);
}
