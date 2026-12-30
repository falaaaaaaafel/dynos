// Shared by the wallpapers that make.py draws. `at` is in pixels of 3840 x 2400 from the middle, y down.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf { mat4 qt_Matrix; float qt_Opacity; vec2 size; };

float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
// Depth inside a box whose corners are squarish as those of dynOS (power 3.022), positive inside; `out_` points outwards.
float box(vec2 at, vec2 halfSize, float radius, out vec2 out_) {
    const float P = 3.022;
    vec2 q = abs(at) - halfSize + radius, s = vec2(at.x < 0.0 ? -1.0 : 1.0, at.y < 0.0 ? -1.0 : 1.0);
    if (q.x <= 0.0 || q.y <= 0.0) { bool side = q.x > q.y; out_ = side ? vec2(s.x, 0.0) : vec2(0.0, s.y); return radius - max(q.x, q.y); }
    float n = pow(pow(q.x, P) + pow(q.y, P), 1.0 / P);
    vec2  slope = pow(q / n, vec2(P - 1.0));
    out_ = s * normalize(slope);
    return (radius - n) / length(slope);
}
vec3 toLight(vec3 c) { return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(0.04045, c)); }
vec3 toScreen(vec3 c) { c = clamp(c, 0.0, 1.0); return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(0.0031308, c)); }
vec3 paint(vec2 at);                      // light, not screen values
void main() {
    vec3 sum = vec3(0.0);
    for (int i = 0; i < 9; ++i) sum += paint(qt_TexCoord0 * size - size * 0.5 + (vec2(i % 3, i / 3) - 1.0) / 3.0);
    vec3 grain = (vec3(hash(gl_FragCoord.xy), hash(gl_FragCoord.xy + 17.3), hash(gl_FragCoord.xy + 41.9)) - 0.5) / 255.0; // no bands
    fragColor = vec4(toScreen(sum / 9.0) + grain, 1.0);
}
