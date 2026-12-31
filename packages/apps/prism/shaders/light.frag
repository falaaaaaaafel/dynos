#version 440
// The sliders of light on the picture that is on the screen: the same formulas as Develop::lit, which makes the file from the original.
// A test compares both. Baked with: qsb --glsl "100 es,120,150,300 es,330" --msl 12 -o light.frag.qsb light.frag
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 colour;
layout(std140, binding = 0) uniform Sliders {
    mat4  matrix;
    float opacity;
    vec4  red, green, blue; // the white balance
    vec4  levels;           // how many times the light, black, 1 / (white - black), 1 / middle
    vec4  curve;            // shadows, highlights, contrast, saturation as a factor
    vec4  finish;           // sepia, sharpening as a factor, 1: there are edges
};
layout(binding = 1) uniform sampler2D picture;
layout(binding = 2) uniform sampler2D edges;

vec3 linear(vec3 v) { return mix(v / 12.92, pow((max(v, 0.0) + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), v)); }
vec3 encoded(vec3 v) { return mix(v * 12.92, 1.055 * pow(max(v, 0.0), vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), v)); }

float tone(float v) {
    if (levels.x != 1.0) {
        float y = linear(vec3(v)).x * levels.x;
        if (levels.x > 1.0 && y > 0.5) { // what gets too bright is pressed together
            float u = (y - 0.5) / 0.5, white = (levels.x - 0.5) / 0.5;
            y = 0.5 + 0.5 * u * (1.0 + u / (white * white)) / (1.0 + u);
        }
        v = encoded(vec3(clamp(y, 0.0, 1.0))).x;
    }
    v = pow(clamp((v - levels.y) * levels.z, 0.0, 1.0), levels.w);
    float w = 1.0 - v;
    v += curve.x * 1.1 * v * w * w * w + curve.y * 1.1 * v * v * v * w;
    if (curve.z > 0.0) {
        float steep = 1.0 + 7.0 * curve.z, s = 1.0 / (1.0 + exp(-steep * (v - 0.5))), a = 1.0 / (1.0 + exp(steep / 2.0));
        v += (clamp((s - a) / (1.0 - 2.0 * a), 0.0, 1.0) - v) * min(1.0, curve.z * 3.0);
    } else
        v = 0.5 + (v - 0.5) * (1.0 + 0.85 * curve.z);
    return clamp(v, 0.0, 1.0);
}

void main() {
    vec4 p = texture(picture, at);
    if (p.a <= 0.0) { colour = vec4(0.0); return; }
    vec3 c = p.rgb / p.a;
    if (finish.z > 0.0) c = clamp(c + clamp((texture(edges, at).g - 128.0 / 255.0) * 0.5 * finish.y, -0.235, 0.235), 0.0, 1.0);
    vec3 l = linear(c);
    l = max(vec3(dot(red.xyz, l), dot(green.xyz, l), dot(blue.xyz, l)), 0.0);
    float y = dot(l, vec3(0.2126, 0.7152, 0.0722));
    float low = max(y, 1.0 / 16777216.0), k = linear(vec3(tone(encoded(vec3(min(low, 1.0))).x))).x / low;
    l *= k;
    y *= k;
    l = y + (l - y) * curve.w;
    l += (y * vec3(1.317, 0.960, 0.463) - l) * finish.x;
    // Too much of one part: towards grey of the same light until it fits.
    float most = max(l.r, max(l.g, l.b)), least = min(l.r, min(l.g, l.b)), keep = 1.0;
    if (most > 1.0 && most > y) keep = min(keep, max(0.0, (1.0 - y) / (most - y)));
    if (least < 0.0 && y > least) keep = min(keep, y / (y - least));
    l = y + (l - y) * keep;
    colour = vec4(clamp(encoded(clamp(l, 0.0, 1.0)), 0.0, 1.0) * p.a, p.a) * opacity;
}
