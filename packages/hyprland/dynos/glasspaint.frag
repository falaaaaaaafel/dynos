#version 300 es
precision highp float;

// Puts a finished part of a pane on the screen. This is all that is drawn of a pane while nothing behind it changes.
uniform sampler2D tex;
uniform vec4 glassFrom; // where on the screen the picture begins, and how much of the picture one pixel of the screen is
uniform float alpha;
uniform float noise;
uniform float brightness;
uniform sampler2D glassOver; // the surface that lies on the pane, and which place in it a pixel of the screen is: origin and step. No step: there is none
uniform vec4 glassOverAt;
uniform vec4 glassLimit;     // the first and the last place in it
uniform vec4 acrylicTint;    // w > 0: a plate of this colour, frosted: it has a grain, which moves with the pane. Less than 1: the rest is the soft picture
uniform vec2 glassStep;      // how far before the pane that picture begins

layout(location = 0) out vec4 fragColor;

void main() {
    float there = alpha;
    if (glassOverAt.z > 0.0) { // only below what lies on it and lets light through: a card. At its edge it comes evenly
        there *= smoothstep(0.015, 0.055, texture(glassOver, clamp(glassOverAt.xy + gl_FragCoord.xy * glassOverAt.zw, glassLimit.xy, glassLimit.zw)).a);
        if (there <= 0.0)
            discard;
    }
    if (acrylicTint.w > 0.0) {
        vec2 at = floor(gl_FragCoord.xy - glassFrom.xy + 0.25);
        vec3 plate = acrylicTint.rgb + (fract(sin(dot(at, vec2(12.9898, 78.233))) * 43758.5453) - 0.5) * 0.014;
        if (acrylicTint.w < 1.0) // it holds the roots of light: a gamma of 2, and the screen has one of 2.2
            plate = mix(pow(texture(tex, (gl_FragCoord.xy - glassFrom.xy + glassStep) * glassFrom.zw).rgb, vec3(0.91)), plate, acrylicTint.w);
        fragColor = vec4(plate, 1.0) * there;
        return;
    }
    vec4 colour = texture(tex, (gl_FragCoord.xy - glassFrom.xy) * glassFrom.zw);
    // Ten bits and a slow gradient on a screen of eight: a little noise hides the steps.
    colour.rgb = (colour.rgb + (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5) * noise * colour.a) * brightness;
    fragColor  = colour * there;
}
