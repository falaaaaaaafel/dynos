#!/usr/bin/env python3
# Puts a drawing on the plate that all icons of dynOS share: 824 of 1024 pixels, corners |x|^n + |y|^n = r^n with n = 3.022
# (look/Corner.js) and r = 0.419 / 2 of the side times the reach of that curve, light from above.
# Usage: icon.py TOP_COLOUR BOTTOM_COLOUR DRAWING.svg-fragment OUT.svg     The drawing uses 0..1024 in both directions.
import math, sys
top, bottom, drawing, out = sys.argv[1:]
N, HALF, R, C, STEPS = 3.022, 412, 230, 512, 24
corner = [(R * math.cos(t) ** (2 / N), R * math.sin(t) ** (2 / N)) for t in (math.pi / 2 * i / STEPS for i in range(STEPS + 1))]
points = []
for sx, sy, turn in ((1, 1, False), (-1, 1, True), (-1, -1, False), (1, -1, True)):
    for x, y in (reversed(corner) if turn else corner):
        points.append(f"{C + sx * (HALF - R + x):.1f} {C + sy * (HALF - R + y):.1f}")
path = "M" + "L".join(points) + "Z"
open(out, "w", encoding="utf-8").write(f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024">
<defs><linearGradient id="plate" x1="0" y1="100" x2="0" y2="924" gradientUnits="userSpaceOnUse"><stop offset="0" stop-color="{top}"/><stop offset="1" stop-color="{bottom}"/></linearGradient>
<linearGradient id="rim" x1="0" y1="100" x2="0" y2="924" gradientUnits="userSpaceOnUse"><stop offset="0" stop-color="#fff" stop-opacity=".55"/><stop offset=".4" stop-color="#fff" stop-opacity=".08"/><stop offset="1" stop-color="#fff" stop-opacity=".22"/></linearGradient>
<clipPath id="cut"><path d="{path}"/></clipPath></defs>
<g clip-path="url(#cut)"><path d="{path}" fill="url(#plate)"/>
{open(drawing, encoding="utf-8").read().strip()}
<path d="{path}" fill="none" stroke="url(#rim)" stroke-width="12"/></g></svg>
''')
