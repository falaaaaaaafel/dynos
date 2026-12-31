#version 300 es
precision highp float;

// Puts a finished part of a pane on the screen. This is all that is drawn of a pane while nothing behind it changes.
uniform sampler2D tex;
uniform vec4 glassFrom; // where on the screen the picture begins, and how much of the picture one pixel of the screen is
uniform float alpha;
uniform float noise;
uniform float brightness;

layout(location = 0) out vec4 fragColor;

void main() {
    vec4 colour = texture(tex, (gl_FragCoord.xy - glassFrom.xy) * glassFrom.zw);
    // Ten bits and a slow gradient on a screen of eight: a little noise hides the steps.
    colour.rgb = (colour.rgb + (fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5) * noise * colour.a) * brightness;
    fragColor  = colour * alpha;
}
