#!/usr/bin/env python3
"""Draws the icons of the seven apps: what each name means in physics, on the plate that all icons of dynOS share.

    icons/make.py            writes org.dynos-crafts.NAME.svg next to this file

Every position is computed, so a change of one number keeps the drawing in balance. No drawing comes from the original projects."""
import math
import os
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
PLATE = os.path.join(HERE, "..", "..", "apps", "icon.py")
C = 512


def dot(x, y, r, fill, more=""):
    return f'<circle cx="{x:.1f}" cy="{y:.1f}" r="{r:.1f}" fill="{fill}"{more}/>'


def line(points, stroke, width, more=""):
    path = "M" + "L".join(f"{x:.1f} {y:.1f}" for x, y in points)
    return f'<path d="{path}" fill="none" stroke="{stroke}" stroke-width="{width}" stroke-linecap="round" stroke-linejoin="round"{more}/>'


def box(x, y, w, h, r, fill, more=""):
    return f'<rect x="{x:.1f}" y="{y:.1f}" width="{w:.1f}" height="{h:.1f}" rx="{r}" fill="{fill}"{more}/>'


def theorem():
    """A proof: its lines, and the square that ends it."""
    left, width, pitch = 288, 448, 96
    lines = [line([(left, 322 + i * pitch), (left + width * part, 322 + i * pitch)], "#2b2f3a", 44) for i, part in enumerate((1, 1, .86, 1))]
    return "\n".join(lines + [line([(left, 706), (left + width * .5, 706)], "#2b2f3a", 44), box(left + width - 66, 662, 88, 88, 8, "#0a6cff")])


def tensor():
    """A tensor of rank two; its diagonal is what stays when the axes turn."""
    side, gap = 152, 32
    first = C - 1.5 * side - gap
    return "\n".join(
        box(first + col * (side + gap), first + row * (side + gap), side, side, 34, "#fff", "" if row == col else ' fill-opacity=".42"')
        for row in range(3) for col in range(3))


def parallax():
    """Three slides at three distances: the nearer one, the further it moves."""
    out = []
    for near, (width, opacity) in enumerate(((352, ".4"), (420, ".66"), (500, "1"))):
        height, middle = width * 10 / 16, (C - 96 + near * 96, C - 118 + near * 104)
        out.append(box(middle[0] - width / 2, middle[1] - height / 2, width, height, 40, "#fff", f' fill-opacity="{opacity}"'))
    return "\n".join(out)


def chroma():
    """Three lights that overlap add up to white."""
    r, away = 196, 122
    centre = [(C + away * math.cos(a), C + 20 + away * math.sin(a)) for a in (math.radians(d) for d in (-90, 30, 150))]
    names, sums = ("#ff3b30", "#30d158", "#0a84ff"), {(0, 1): "#ffd60a", (1, 2): "#64d2ff", (0, 2): "#ff6bcb"}

    def cross(one, two, inner):
        (x1, y1), (x2, y2) = centre[one], centre[two]
        half = math.hypot(x2 - x1, y2 - y1) / 2
        reach = math.sqrt(r * r - half * half)
        ux, uy = (y1 - y2) / (2 * half), (x2 - x1) / (2 * half)
        found = [((x1 + x2) / 2 + s * reach * ux, (y1 + y2) / 2 + s * reach * uy) for s in (1, -1)]
        found.sort(key=lambda p: math.hypot(p[0] - C, p[1] - C - 20))
        return found[0 if inner else 1]

    out = [dot(x, y, r, names[i]) for i, (x, y) in enumerate(centre)]
    for (one, two), colour in sums.items():
        a, b = cross(one, two, True), cross(one, two, False)
        out.append(f'<path d="M{a[0]:.1f} {a[1]:.1f}A{r} {r} 0 0 0 {b[0]:.1f} {b[1]:.1f}A{r} {r} 0 0 0 {a[0]:.1f} {a[1]:.1f}Z" fill="{colour}"/>')
    # The part that all three light: from each inner crossing to the next along the circle between them.
    a, b, c = cross(0, 1, True), cross(1, 2, True), cross(0, 2, True)
    out.append(f'<path d="M{a[0]:.1f} {a[1]:.1f}A{r} {r} 0 0 1 {b[0]:.1f} {b[1]:.1f}A{r} {r} 0 0 1 {c[0]:.1f} {c[1]:.1f}A{r} {r} 0 0 1 {a[0]:.1f} {a[1]:.1f}Z" fill="#fff"/>')
    return "\n".join(out)


def momentum():
    """Newton's cradle: what one ball brings, the last one takes away."""
    r, top, long, count, swing = 58, 322, 320, 4, math.radians(35)
    # The whole of it, from the lifted ball to the last one, stands in the middle.
    first = C + (long * math.sin(swing) - (count - 1) * 2 * r) / 2
    out = [line([(first - 40, top), (first + (count - 1) * 2 * r + 40, top)], "#fff", 34)]
    for i in range(count):
        turn = swing if i == 0 else 0
        x = first + 2 * r * i
        end = (x - long * math.sin(turn), top + long * math.cos(turn))
        out += [line([(x, top), end], "#fff", 14, ' stroke-opacity=".75"'), dot(*end, r - 2, "#fff")]
    return "\n".join(out)


def vector():
    """A curve and the vectors that steer it."""
    a, b, pull = (286, 700), (738, 700), (0, -404)
    ends = [(x + pull[0], y + pull[1]) for x, y in (a, b)]
    curve = f'<path d="M{a[0]} {a[1]}C{ends[0][0]} {ends[0][1]} {ends[1][0]} {ends[1][1]} {b[0]} {b[1]}" fill="none" stroke="#fff" stroke-width="58" stroke-linecap="round"/>'
    arms = [line([start, (end[0], end[1] + 40)], "#fff", 16, ' stroke-opacity=".7"') for start, end in zip((a, b), ends)]
    heads = [f'<path d="M{x - 40} {y + 60}L{x} {y - 14}L{x + 40} {y + 60}Z" fill="#fff"/>' for x, y in ends]
    return "\n".join(arms + [curve] + heads + [box(x - 48, y - 48, 96, 96, 18, "#fff") + box(x - 22, y - 22, 44, 44, 8, "#0b7285") for x, y in (a, b)])


def kinetic():
    """One ball, seen at equal intervals on its way: it falls, bounces and rises to nine tenths."""
    r, floor, drop, out = 66, 722, 384, []
    for t, opacity in ((0, .14), (.5, .24), (1, .38), (1.5, .58), (2, 1)):
        # It falls from the height `drop` in the time 1 and rises again to nine tenths of it.
        height = drop * (1 - t ** 2) if t <= 1 else .9 * drop * (1 - (2 - t) ** 2)
        out.append(dot(C + 244 * (t - 1), floor - r - height, r, "#2a2200", f' fill-opacity="{opacity}"'))
    return "\n".join([line([(C - 270, floor + 13), (C + 270, floor + 13)], "#2a2200", 26)] + out)


ICONS = {
    "Theorem": ("#ffffff", "#dfe3ea", theorem),
    "Tensor": ("#41c974", "#0f7a3d", tensor),
    "Parallax": ("#ff9f3d", "#d9540b", parallax),
    "Chroma": ("#3a3d45", "#141519", chroma),
    "Momentum": ("#ff6259", "#b0101f", momentum),
    "Vector": ("#2bc0c4", "#0b6576", vector),
    "Kinetic": ("#ffdc55", "#f2a60c", kinetic),
}


def main():
    for name, (top, bottom, draw) in ICONS.items():
        with tempfile.NamedTemporaryFile("w", suffix=".svg-fragment", encoding="utf-8") as drawing:
            drawing.write(draw())
            drawing.flush()
            subprocess.run([sys.executable, PLATE, top, bottom, drawing.name, os.path.join(HERE, f"org.dynos-crafts.{name}.svg")], check=True)


if __name__ == "__main__":
    main()
