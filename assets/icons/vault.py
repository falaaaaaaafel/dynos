#!/usr/bin/env python3
"""Draws the icon of Vault: a face of blue and white glass with sunglasses and a crooked smile.

Usage: vault.py OUT.svg

The arrangement (blue plate, a pane of glass whose edge is a nose, and a dark smile) follows the file manager
icon of the MacTahoe icon theme by Vince Liuice. Every line here is calculated anew and nothing of that file is used.
No filters and no clip paths, because QtSvg does not know them: soft edges are a few strokes on top of each other.
"""
import math
import sys
from pathlib import Path

POWER = 3.022                                   # the corner of all of dynOS, see look/Corner.js
BEND = (2 ** (-1 / POWER) - 0.5) / 0.375        # handles of the one Bezier curve that runs through the middle of it
EYES, APART, TILT = 404, 178, -6                 # height of the sunglasses, half the way between the lenses, degrees
LENS = ((-146, -92), (112, -78), (84, 88), (-96, 98))   # one lens from its middle: wide above, narrow below
ROUND = (58, 54, 78, 84)                         # how far from each of these corners the curve starts
FRAME = 30
SMILE = "M322 704C400 800 620 832 730 652"       # higher on one side, with a fold in the cheek
CHEEK = "M706 634C730 634 750 645 762 664"


def n(*values):
    return " ".join(f"{v:.1f}".rstrip("0").rstrip(".") for v in values)


def corner(x0, y0, x1, y1, first):
    """From one straight side to the next; `first` is the way it goes at the start."""
    k = BEND
    if first == "x":
        return f"C{n(x0 + (x1 - x0) * k, y0, x1, y1 - (y1 - y0) * k, x1, y1)}"
    return f"C{n(x0, y0 + (y1 - y0) * k, x1 - (x1 - x0) * k, y1, x1, y1)}"


def pane(x, y, w, h, r):
    """A rounded rectangle around (x, y) with half sides w and h."""
    l, t, e, b = x - w, y - h, x + w, y + h
    return (f"M{n(l + r, t)}H{n(e - r)}{corner(e - r, t, e, t + r, 'x')}V{n(b - r)}{corner(e, b - r, e - r, b, 'y')}"
            f"H{n(l + r)}{corner(l + r, b, l, b - r, 'x')}V{n(t + r)}{corner(l, t + r, l + r, t, 'y')}Z")


def face(i=0.0):
    """The half that is nearer to us, `i` further in than its edge. The bridge of the nose is hollow: the sunglasses sit there."""
    t, e, b, r, mid = 160 + i, 864 - i, 864 - i, 196 - i, 512 + i
    foot, tip, s = 596 - i, 408 + i * 1.05, 78 - i
    return (f"M{n(640, t)}H{n(e - r)}{corner(e - r, t, e, t + r, 'x')}V{n(b - r)}{corner(e, b - r, e - r, b, 'y')}"
            f"H{n(mid + s)}{corner(mid + s, b, mid, b - s, 'x')}V{n(foot)}H{n(tip + 44)}"
            f"C{n(tip + 6, foot, tip - 9, foot - 26, tip + 3, foot - 60)}"
            f"C{n(tip + 34, foot - 150, 496 + i, 420, 520 + i, 262)}C{n(531 + i, 190, 566 + i * .5, t, 640, t)}Z")


def turn(x, y):
    """The sunglasses sit a little crooked."""
    a = math.radians(TILT)
    x, y = x - 512, y - EYES
    return 512 + x * math.cos(a) - y * math.sin(a), EYES + x * math.sin(a) + y * math.cos(a)


def soft(points, reach):
    """A shape with straight sides whose corners follow the same law as those of the windows."""
    out = []
    for i, p in enumerate(points):
        ends, handles = [], []
        for q in (points[i - 1], points[(i + 1) % len(points)]):
            part = reach[i] / math.dist(p, q)
            ends.append([p[k] + (q[k] - p[k]) * part for k in (0, 1)])
            handles.append([ends[-1][k] + (p[k] - ends[-1][k]) * BEND for k in (0, 1)])
        out.append(("L" if i else "M") + n(*ends[0]) + "C" + n(*handles[0], *handles[1], *ends[1]))
    return "".join(out) + "Z"


def strip(lens, a, b):
    """The window that a lens mirrors: a slanting strip between the shares `a` and `b` of its width."""
    def at(across, down):
        (x0, y0), (x1, y1), (x2, y2), (x3, y3) = lens
        top, low = (x0 + (x1 - x0) * across, y0 + (y1 - y0) * across), (x3 + (x2 - x3) * across, y3 + (y2 - y3) * across)
        return top[0] + (low[0] - top[0]) * down, top[1] + (low[1] - top[1]) * down
    return f"M{n(*at(a + .3, .04))}L{n(*at(b + .3, .04))}L{n(*at(b, .96))}L{n(*at(a, .96))}Z"


def arm(x, y, edge, width=40):
    """From the frame to the edge of the plate, where it is cut upright."""
    (x0, y0), (x1, y1), h = turn(x, y), turn(edge + (edge - 512) * .1, y - 8), width / 2
    y1 = y0 + (y1 - y0) * (edge - x0) / (x1 - x0)
    return f"M{n(x0, y0 - h)}L{n(edge, y1 - h)}V{n(y1 + h)}L{n(x0, y0 + h)}Z"


def fade(name, *stops, x=(0, 0), y=(100, 924)):
    inner = "".join(f'<stop offset="{at}" stop-color="{c}"' + (f' stop-opacity="{o}"' if o < 1 else "") + "/>" for at, c, o in stops)
    return f'<linearGradient id="{name}" x1="{x[0]}" y1="{y[0]}" x2="{x[1]}" y2="{y[1]}" gradientUnits="userSpaceOnUse">{inner}</linearGradient>'


def fill(d, paint, opacity=1.0):
    return f'<path d="{d}" fill="{paint}"' + (f' fill-opacity="{opacity}"' if opacity < 1 else "") + "/>"


def line(d, paint, width, opacity=1.0, down=0):
    return (f'<path d="{d}" fill="none" stroke="{paint}" stroke-width="{n(width)}" stroke-linecap="round" stroke-linejoin="round"'
            + (f' stroke-opacity="{opacity}"' if opacity < 1 else "") + (f' transform="translate(0 {down})"' if down else "") + "/>")


def shadow(d, width, reach, down, strength):
    return "".join(line(d, "#031a5e", width + reach * 2 * k / 5, round(strength / 5, 3), down) for k in range(1, 6))


def glow(outline, paint, reach, strength, steps=7):
    """Light in the edge of a pane that fades inwards; `outline(i)` is its line, i further in."""
    return "".join(line(outline(i), paint, 2 * i, round(strength / steps * 1.6, 3))
                   for i in (reach * (k / steps) ** 1.15 for k in range(1, steps + 1)))


def rod(d, width):
    """A round bar of black glass: the light of the window runs along its upper side."""
    return line(d, "url(#ink)", width) + "".join(
        line(d, "#a9c8f5", width * (.62 - .11 * k), .075, round(-width * (.05 + .035 * k), 1)) for k in range(5))


def sunglasses():
    left = [turn(512 - APART + x, EYES + y) for x, y in LENS]
    right = [turn(512 + APART - x, EYES + y) for x, y in LENS]
    lenses = soft(left, ROUND) + soft(right, ROUND)
    inner, y = 512 - APART + 104, EYES - 40
    bridge = f"M{n(*turn(inner, y))}C{n(*turn(490, y - 28), *turn(534, y - 28), *turn(1024 - inner, y))}"
    outer, up = 512 - APART - 120, EYES - 92
    light = (f"M{n(*turn(outer, up))}L{n(*turn(outer + 190, up + 9))}"
             f"M{n(*turn(1024 - outer - 190, up + 9))}L{n(*turn(1024 - outer, up))}")
    frame = lenses + bridge
    out = shadow(frame, FRAME, 20, 18, .42)
    out += fill(arm(outer, EYES - 58, 100) + arm(1024 - outer, EYES - 58, 924), "url(#ink)")
    out += line(frame, "url(#ink)", FRAME * 1.35) + fill(lenses, "url(#dark)")
    for lens in (left, [right[1], right[0], right[3], right[2]]):
        out += fill(strip(lens, .12, .36), "url(#glare)") + fill(strip(lens, .42, .49), "url(#glare)", .7)
    out += line(frame, "url(#ink)", FRAME)
    out += "".join(line(frame, "#cfe0ff", FRAME * (.5 - .13 * k), .12, round(-FRAME * (.1 + .05 * k), 1)) for k in range(3))
    return out + line(light, "#fff", 7, .75)


def icon():
    plate = pane(512, 512, 412, 412, 230)
    defs = (fade("blue", (0, "#19c3ff", 1), (.5, "#2196fb", 1), (1, "#2b62f3", 1))
            + fade("ice", (0, "#ffffff", 1), (.5, "#dcedff", 1), (1, "#a3c2ff", 1), y=(160, 864))
            + fade("lit", (0, "#fff", .85), (.3, "#fff", .12), (.7, "#fff", .08), (1, "#fff", .6))
            + fade("edge", (0, "#fff", 1), (.45, "#fff", .9), (1, "#fff", .75), x=(408, 864), y=(500, 560))
            + fade("ink", (0, "#1b2333", 1), (1, "#04060c", 1), y=(280, 800))
            + fade("dark", (0, "#02040a", 1), (.5, "#081a3a", 1), (1, "#2173d6", 1), y=(310, 520))
            + fade("glare", (0, "#e6f3ff", .95), (.5, "#bfe0ff", .5), (1, "#9fd0ff", .12), y=(296, 500)))
    body = fill(plate, "url(#blue)") + glow(lambda i: pane(512, 512, 412 - i, 412 - i, 230 - i), "url(#lit)", 13, .8)
    body += shadow(face(), 0, 22, 7, .3) + fill(face(), "url(#ice)") + glow(face, "url(#edge)", 16, 1.1)
    body += shadow(SMILE, 42, 8, 7, .12) + rod(SMILE, 44) + rod(CHEEK, 28) + sunglasses()
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024"><defs>{defs}</defs>{body}</svg>\n'


if __name__ == "__main__":
    Path(sys.argv[1]).write_text(icon())
