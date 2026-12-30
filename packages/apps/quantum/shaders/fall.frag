#version 440
// The rows of a page let go one after another, the lowest first, and fall: s = g·t²/2.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf { mat4 qt_Matrix; float qt_Opacity; float time; float gravity; float row; float above; float count; float wait; float high; };
layout(binding = 1) uniform sampler2D source;

float begins(float i) {                                   // the upper edge of row i now
    float t = max(0.0, time - (count - 1.0 - i) * wait);
    return above + i * row + 0.5 * gravity * t * t;
}

void main() {
    float y = qt_TexCoord0.y * high, low = 0.0, far = count;
    for (int k = 0; k < 9; ++k) {                         // a lower row is always further down: the last that begins above y
        float half_ = floor((low + far) * 0.5);
        if (begins(half_) <= y) low = half_; else far = half_;
    }
    float inside = y - begins(low);
    fragColor = inside < 0.0 || inside >= row ? vec4(0.0) : texture(source, vec2(qt_TexCoord0.x, (above + low * row + inside) / high)) * qt_Opacity;
}
