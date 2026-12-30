#version 440

// The edge where a page goes on out of sight (EdgeBlur.qml, the numbers are in EdgeFade.js).
// Think of frosted glass that lies on the page and rises towards the edge. What touches it is sharp; the further away it is,
// the wider its light is spread: a normal distribution whose width grows with the gap. And the thicker the frost, the less of
// it comes through. Run twice, once across and once along, because the spread in two directions is one after the other.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float start;                          // how far the edge reaches in at the beginning and at the end, in pixels
    float end;
    float full;                           // how far it reaches when there is enough left to scroll
    float spread;                         // width of the distribution at the very edge
    float dim;                            // how much of the light the edge keeps back
    float frost;
    float sideways;                       // 1: the page moves to the left and right
    float last;                           // 1: the second time, which also dims
    float dots;                           // of the screen, for each pixel
    vec2 size;
    vec4 paper;                           // what the page lies on, if this is to cover it; premultiplied
};
layout(binding = 1) uniform sampler2D source;

vec2 inside(vec2 at) { return 1.0 - abs(1.0 - abs(at)); } // past the end the page is seen as in a mirror, so no light is lost

void main() {
    float at = sideways > 0.5 ? qt_TexCoord0.x * size.x : qt_TexCoord0.y * size.y, length = sideways > 0.5 ? size.x : size.y;
    float before = start > 0.0 ? clamp(1.0 - at / start, 0.0, 1.0) : 0.0, after = end > 0.0 ? clamp(1.0 - (length - at) / end, 0.0, 1.0) : 0.0;
    float deep = max(before, after) * (before > after ? start : end) / full; // the gap: an edge that has only begun rises less
    float wide = spread * deep * dots;                      // in dots of the screen
    vec4  sum = texture(source, qt_TexCoord0);
    if (wide > 0.25) {
        bool  along = (last > 0.5) == (sideways < 0.5);
        float each = max(1.0, wide * 3.0 / 16.0), all = 1.0;
        vec2  dot = (along ? vec2(0.0, 1.0 / size.y) : vec2(1.0 / size.x, 0.0)) / dots;
        for (int i = 1; i <= 16; ++i) {
            float away = float(i) * each, w = exp(-0.5 * away * away / (wide * wide));
            if (w < 0.01) break;
            sum += w * (texture(source, inside(qt_TexCoord0 + dot * away)) + texture(source, inside(qt_TexCoord0 - dot * away)));
            all += 2.0 * w;
        }
        sum /= all;
    }
    if (last > 0.5) {
        sum *= 1.0 - dim * (1.0 - exp(-frost * deep * deep)) / (1.0 - exp(-frost));
        sum += paper * (1.0 - sum.a);
    }
    fragColor = sum * qt_Opacity;
}
