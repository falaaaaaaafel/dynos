#version 440
// How much is taken away: all outside of the curve |x|^n + |y|^n = 1, nothing inside (look/Corner.js).
layout(location = 0) in vec2 at;
layout(location = 0) out vec4 fragColor;
void main() {
    float far = pow(pow(max(at.x, 0.0), 3.022) + pow(max(at.y, 0.0), 3.022), 1.0 / 3.022);
    fragColor = vec4(0.0, 0.0, 0.0, clamp((far - 1.0) / max(fwidth(far), 1e-5), 0.0, 1.0));
}
