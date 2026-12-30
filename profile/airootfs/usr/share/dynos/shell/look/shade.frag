#version 440
#extension GL_GOOGLE_include_directive : enable

// The shadow around a pane whose glass the compositor draws (Pane.qml), and nothing where the pane is.
// A lamp has a width, so the edge of a shadow is soft: a blurred step is a logistic curve, as near as one can see.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float power;
    float room;
    vec2 size;
    float capillary;
    float drop;                           // how far down the shadow lies
    float soft;                           // width of its edge
    float shadow;
};

#include "liquidglass.glsl"

void main() {
    vec2  at = qt_TexCoord0 * size - size * 0.5, halfPane = size * 0.5 - room, unused;
    float none, over = glassDepth(at, halfPane, radius, power, capillary, unused, none);
    float under = glassDepth(at - vec2(0.0, drop), halfPane, radius, power, capillary, unused, none);
    float dark = shadow / (1.0 + exp(-under / soft)) * (1.0 - clamp(over + 0.5, 0.0, 1.0));
    fragColor = vec4(0.0, 0.0, 0.0, dark * qt_Opacity);
}
