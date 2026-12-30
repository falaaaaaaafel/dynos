#!/usr/bin/env python3
"""Draws the icon of Vault: a face of blue and white glass behind one dark lens that mirrors Newton's spectrum.

Usage: vault.py OUT.svg

The arrangement (blue plate, a pane of glass whose edge is a nose, and a smile) follows the file manager
icon of the MacTahoe icon theme by Vince Liuice. Every line here is calculated anew and nothing of that file is used.
No filters and no clip paths, because QtSvg does not know them: soft edges are a few strokes on top of each other.
"""
import sys
from pathlib import Path

POWER = 3.022                                   # the corner of all of dynOS, see look/Corner.js
BEND = (2 ** (-1 / POWER) - 0.5) / 0.375        # handles of the one Bezier curve that runs through the middle of it
SMILE = "M356 706C440 792 610 800 706 672"       # higher on one side
# One lens for both eyes, without a frame: from its left upper corner round, each curve as two handles and an end.
LENS = ((214, 330), (300, 300, 420, 292, 512, 292), (604, 292, 724, 300, 810, 330), (838, 340, 846, 362, 842, 396),
        (834, 470, 778, 520, 690, 520), (612, 520, 566, 494, 540, 456), (526, 436, 498, 436, 484, 456),
        (458, 494, 412, 520, 334, 520), (246, 520, 190, 470, 182, 396), (178, 362, 186, 340, 214, 330))
MIDDLE = 415                                     # height at which a beam is measured
SLANT = 120 / 230                                # how far a beam in the lens leans, for each step down
SPECTRUM = ((0, "#ff4d4d", 0), (.12, "#ff5a4a", 1), (.3, "#ffb02e", 1), (.45, "#ffe94d", 1), (.6, "#3ee08a", 1),
            (.75, "#35b6ff", 1), (.9, "#6a6bff", 1), (1, "#6a6bff", 0))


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
    """The half that is nearer to us, `i` further in than its edge. The bridge of the nose is hollow: the lens sits there."""
    t, e, b, r, mid = 160 + i, 864 - i, 864 - i, 196 - i, 512 + i
    foot, tip, s = 596 - i, 408 + i * 1.05, 78 - i
    return (f"M{n(640, t)}H{n(e - r)}{corner(e - r, t, e, t + r, 'x')}V{n(b - r)}{corner(e, b - r, e - r, b, 'y')}"
            f"H{n(mid + s)}{corner(mid + s, b, mid, b - s, 'x')}V{n(foot)}H{n(tip + 44)}"
            f"C{n(tip + 6, foot, tip - 9, foot - 26, tip + 3, foot - 60)}"
            f"C{n(tip + 34, foot - 150, 496 + i, 420, 520 + i, 262)}C{n(531 + i, 190, 566 + i * .5, t, 640, t)}Z")


def fade(name, *stops, x=(0, 0), y=(100, 924)):
    inner = "".join(f'<stop offset="{at}" stop-color="{c}"' + (f' stop-opacity="{o}"' if o < 1 else "") + "/>" for at, c, o in stops)
    return f'<linearGradient id="{name}" x1="{x[0]}" y1="{y[0]}" x2="{x[1]}" y2="{y[1]}" gradientUnits="userSpaceOnUse">{inner}</linearGradient>'


def fill(d, paint, opacity=1.0):
    return f'<path d="{d}" fill="{paint}"' + (f' fill-opacity="{opacity}"' if opacity < 1 else "") + "/>"


def line(d, paint, width, opacity=1.0, down=0):
    return (f'<path d="{d}" fill="none" stroke="{paint}" stroke-width="{n(width)}" stroke-linecap="round" stroke-linejoin="round"'
            + (f' stroke-opacity="{opacity}"' if opacity < 1 else "") + (f' transform="translate(0 {down})"' if down else "") + "/>")


def shadow(d, width, reach, down, strength, steps=11):
    return "".join(line(d, "#031a5e", width + reach * 2 * (k / steps) ** 1.25, round(strength / steps * (1.5 - k / steps), 4), down)
                   for k in range(1, steps + 1))


def glow(outline, paint, reach, strength, steps=7):
    """Light in the edge of a pane that fades inwards; `outline(i)` is its line, i further in."""
    return "".join(line(outline(i), paint, 2 * i, round(strength / steps * 1.6, 3))
                   for i in (reach * (k / steps) ** 1.15 for k in range(1, steps + 1)))


def curve(points):
    return f"M{n(*points[0])}" + "".join("C" + n(*p) for p in points[1:]) + "Z"


def walk(points, steps=40):
    """The same line as many short straight ones."""
    out, (x, y) = [], points[0]
    for x1, y1, x2, y2, x3, y3 in points[1:]:
        for t in (k / steps for k in range(steps)):
            u = 1 - t
            out.append(tuple(u ** 3 * a + 3 * u * u * t * b + 3 * u * t * t * c + t ** 3 * d for a, b, c, d in ((x, x1, x2, x3), (y, y1, y2, y3))))
        x, y = x3, y3
    return out


def cut(shape, inside):
    """What of a polygon lies where `inside` is not negative (Sutherland and Hodgman)."""
    out = []
    for p, q in zip(shape, shape[1:] + shape[:1]):
        a, b = inside(*p), inside(*q)
        if a >= 0:
            out.append(p)
        if a * b < 0:
            out.append(tuple(i + (j - i) * a / (a - b) for i, j in zip(p, q)))
    return out


def beam(x, width):
    """A slanting beam in the lens; x is where its left edge meets the middle of the lens."""
    side = lambda px, py: px + (py - MIDDLE) * SLANT - x
    return "M" + "L".join(n(*p) for p in cut(cut(walk(LENS), side), lambda px, py: width - side(px, py))) + "Z"


def across(name, x, width):
    """The colours across such a beam: at right angles to its edges."""
    part = width / (1 + SLANT ** 2)
    return fade(name, *SPECTRUM, x=(x, round(x + part, 1)), y=(MIDDLE, round(MIDDLE + part * SLANT, 1)))


def sky():
    """The bright sky in the upper edge of the lens. It ends on an arch that is flatter than the lens."""
    arch = lambda x: 318 + 34 * abs((x - 512) / 362) ** 2
    top = [p for p in walk(LENS) if p[1] < arch(p[0])]
    top.sort()
    return "M" + "L".join(n(*p) for p in top + [(x, arch(x)) for x, _ in reversed(top[::4])]) + "Z"


def lens():
    shape = curve(LENS)
    out = shadow(shape, 2, 30, 15, .52) + fill(shape, "url(#glass)") + fill(shape, "url(#low)")
    out += fill(beam(620, 92), "url(#spectrum)", .9) + fill(beam(360, 58), "#fff", .16) + fill(beam(436, 16), "#fff", .12)
    return out + fill(sky(), "url(#sky)", .55) + "".join(line(shape, "#d5e6ff", w, o) for w, o in ((9, .1), (5, .18), (2.4, .45)))


def icon():
    plate = pane(512, 512, 412, 412, 230)
    defs = (fade("blue", (0, "#3fc6ff", 1), (.45, "#1e8dfa", 1), (1, "#1f55ea", 1))
            + fade("ice", (0, "#ffffff", 1), (.55, "#e6f2ff", 1), (1, "#b4d0ff", 1), y=(160, 864))
            + fade("lit", (0, "#fff", .9), (.25, "#fff", .1), (.75, "#fff", .04), (1, "#fff", .35))
            + fade("edge", (0, "#fff", 1), (1, "#fff", .7), y=(160, 864))
            + fade("smile", (0, "#fff", 1), (.5, "#fff", 1), (.5, "#0f4ed4", 1), (1, "#1868ec", 1), x=(312, 712), y=(700, 700))
            + fade("glass", (0, "#1a2436", 1), (.35, "#070b14", 1), (1, "#0d1a33", 1), y=(300, 520))
            + fade("sky", (0, "#dcecff", .72), (1, "#dcecff", 0), y=(300, 408))
            + fade("low", (0, "#4aa3ff", 0), (1, "#4aa3ff", .55), y=(420, 520)) + across("spectrum", 620, 92))
    body = fill(plate, "url(#blue)") + glow(lambda i: pane(512, 512, 412 - i, 412 - i, 230 - i), "url(#lit)", 6, .62)
    body += shadow(face(), 0, 26, 8, .26) + fill(face(), "url(#ice)") + glow(face, "url(#edge)", 9, 1.0)
    body += line(SMILE, "url(#smile)", 34) + lens()        # white on blue and blue on white: the edge of the face is at 512
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024"><defs>{defs}</defs>{body}</svg>\n'


if __name__ == "__main__":
    Path(sys.argv[1]).write_text(icon())
