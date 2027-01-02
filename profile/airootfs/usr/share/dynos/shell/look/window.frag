#version 440
#extension GL_GOOGLE_include_directive : enable

// A window as one sees it, made from the picture that its app draws (mission/WindowPicture.qml): the round corner, the room
// around the app, where its own edge goes on outward as in the compositor (packages/hyprland/dynos/Room.cpp), the bar on top,
// the shadow, and a ring when it is chosen. Where the app lets its glass through there is its paper instead: nothing is blurred for a picture. All lengths are those of the picture, so it looks the same at every size.
layout(location = 0) in vec2 qt_TexCoord0;
layout(location = 0) out vec4 fragColor;
layout(std140, binding = 0) uniform buf {
    mat4 qt_Matrix;
    float qt_Opacity;
    float radius;
    float power;
    float air;                            // around the window, for its shadow
    vec2 size;                            // with the air
    vec4 app;                             // what the app draws, from the corner of the window: x, y, width, height
    float capillary;
    float bar;                            // how high the bar is
    vec4 paper;                           // its colour; premultiplied
    float ring;
    vec4 accent;
    float drop;                           // how far down the shadow lies
    float soft;                           // width of its edge
    float shadow;
    float itself;                         // 1: the app is shown itself, on top of this; 2: so is all of the window, and only the ring is missing
};
layout(binding = 1) uniform sampler2D source;

#include "liquidglass.glsl"

void main() {
    vec2  at = qt_TexCoord0 * size - size * 0.5, halfBox = size * 0.5 - air, place = at + halfBox, unused;
    float none, over = glassDepth(at, halfBox, radius, power, capillary, unused, none);
    float under = glassDepth(at - vec2(0.0, drop), halfBox, radius, power, capillary, unused, none);
    float cover = clamp(over + 0.5, 0.0, 1.0), rim = clamp(over + ring + 0.5, 0.0, 1.0);
    if (itself > 1.5) {
        fragColor = accent * rim * (1.0 - cover) * qt_Opacity;
        return;
    }
    vec4  body = place.y < bar ? paper : texture(source, clamp((place - app.xy) / app.zw, 0.0, 1.0)); // past the edge: the edge
    vec2  into = place - app.xy;
    // An app that does not reach into the corners is shown itself.
    if (itself > 0.5 && into.x > 0.0 && into.y > 0.0 && into.x < app.z && into.y < app.w) body = paper;
    else body += paper * (1.0 - body.a);
    vec4  lit = ring > 0.0 ? accent * rim : vec4(0.0);
    vec4  sum = vec4(0.0, 0.0, 0.0, shadow / (1.0 + exp(-under / soft)));
    sum = lit + sum * (1.0 - lit.a);
    sum = body * cover + sum * (1.0 - cover * body.a);
    fragColor = sum * qt_Opacity;
}
