#!/usr/bin/env python3
"""Draws the ribbon icons of Theorem, Tensor and Parallax from Microsoft's Fluent UI System Icons (MIT licence).

    make.py ICONS            writes svg/ anew; ICONS is the folder package/icons of the npm package named below
    make.py ICONS --parts F  writes the parts of each used icon in colours and with their numbers to the folder F

Run by a person when a table, a recipe or the version of the icons changes; the build takes svg/ as it is.
Source: https://registry.npmjs.org/@fluentui/svg-icons/-/svg-icons-1.1.348.tgz
sha256  480f00b88a01e901091be5fe3dfa2aeece46d3ad31da68414327a7e6161b0183

The apps draw what has no class in the colour of the text, class "accent" in the accent colour and class "fixed" as it is.
A Fluent icon is one path in one colour, so it is taken apart here: a part is an outline with the holes in it. drawings.txt says
which parts take which colour, and puts icons together that Fluent does not have. own/ holds what is drawn by hand.
"""
import math
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
APPS = ("theorem", "tensor", "parallax")
# Readable on the light and on the dark ribbon alike.
COLOURS = {"red": "#D13B3B", "yellow": "#F2C811", "orange": "#E0701B", "green": "#2E9B57"}
NUMBER = re.compile(r"[-+]?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?")
COUNTS = {"M": 2, "L": 2, "H": 1, "V": 1, "C": 6, "S": 4, "Q": 4, "T": 2, "A": 7}


def steps(path):
    """The commands of a path with their numbers, one command each. The two flags of an arc may stand without a space."""
    at, end, command = 0, len(path), ""
    while True:
        while at < end and path[at] in " ,\n\t":
            at += 1
        if at >= end:
            return
        if path[at].isalpha():
            command, at = path[at], at + 1
            if command in "zZ":
                yield command, []
                continue
        values = []
        for place in range(COUNTS[command.upper()]):
            while path[at] in " ,\n\t":
                at += 1
            if command in "aA" and place in (3, 4):
                values.append(float(path[at]))
                at += 1
                continue
            found = NUMBER.match(path, at)
            values.append(float(found.group()))
            at = found.end()
        yield command, values
        command = {"m": "l", "M": "L"}.get(command, command)


def short(value):
    text = f"{value:.3f}".rstrip("0").rstrip(".")
    return "0" if text in ("-0", "") else text


def outlines(path):
    """Each closed outline of a path: its own path, and points along it that tell what lies inside what."""
    found, x, y, sx, sy, cx, cy, kind = [], 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, ""
    for command, v in steps(path):
        big, relative = command.upper(), command.islower()
        if big == "M":
            x, y = (x + v[0], y + v[1]) if relative else (v[0], v[1])
            sx, sy, kind = x, y, ""
            found.append([f"M{short(x)} {short(y)}", [(x, y)]])
            continue
        if big == "Z":
            found[-1][0] += "Z"
            x, y, kind = sx, sy, ""
            continue
        if found[-1][0].endswith("Z"):
            found.append([f"M{short(x)} {short(y)}", [(x, y)]])
        ox, oy = (x, y) if relative else (0.0, 0.0)
        line, points = found[-1][1], None
        if big == "H":
            end, text = (ox + v[0], y), f"H{short(ox + v[0])}"
        elif big == "V":
            end, text = (x, oy + v[0]), f"V{short(oy + v[0])}"
        elif big == "A":
            end = (ox + v[5], oy + v[6])
            text = f"A{short(v[0])} {short(v[1])} {short(v[2])} {int(v[3])} {int(v[4])} {short(end[0])} {short(end[1])}"
        else:
            points = [(ox + v[i], oy + v[i + 1]) for i in range(0, len(v), 2)]
            # The short forms mirror the last control point of a curve of their own kind.
            if big in "ST":
                points.insert(0, (2 * x - cx, 2 * y - cy) if kind == {"S": "C", "T": "Q"}[big] else (x, y))
            end = points[-1]
            text = {"S": "C", "T": "Q"}.get(big, big) + " ".join(f"{short(a)} {short(b)}" for a, b in points)
        found[-1][0] += text
        if big in "CS":
            (ax, ay), (bx, by) = points[0], points[1]
            for t in (0.25, 0.5, 0.75):
                u = 1 - t
                line.append((u**3 * x + 3 * u * u * t * ax + 3 * u * t * t * bx + t**3 * end[0],
                             u**3 * y + 3 * u * u * t * ay + 3 * u * t * t * by + t**3 * end[1]))
            (cx, cy), kind = points[1], "C"
        elif big in "QT":
            (cx, cy), kind = points[0], "Q"
            line.append(((x + 2 * cx + end[0]) / 4, (y + 2 * cy + end[1]) / 4))
        else:
            if big == "A":
                line.extend(arc(x, y, v, end))
            kind = ""
        x, y = end
        line.append(end)
    return found


def arc(x, y, v, end):
    """Points along an arc of a circle; an ellipse is taken for one, which is enough to tell inside from outside."""
    radius = (v[0] + v[1]) / 2
    dx, dy = end[0] - x, end[1] - y
    chord = math.hypot(dx, dy)
    if not chord or not radius:
        return []
    radius = max(radius, chord / 2)
    rise = math.sqrt(max(radius * radius - chord * chord / 4, 0))
    side = 1 if v[3] != v[4] else -1
    mx, my = (x + end[0]) / 2 - side * rise * dy / chord, (y + end[1]) / 2 + side * rise * dx / chord
    first = math.atan2(y - my, x - mx)
    turn = math.atan2(end[1] - my, end[0] - mx) - first
    if v[4] and turn < 0:
        turn += 2 * math.pi
    if not v[4] and turn > 0:
        turn -= 2 * math.pi
    return [(mx + radius * math.cos(first + turn * t), my + radius * math.sin(first + turn * t)) for t in (i / 12 for i in range(1, 12))]


def area(points):
    return sum(a[0] * b[1] - b[0] * a[1] for a, b in zip(points, points[1:] + points[:1])) / 2


def inside(point, points):
    (x, y), found = point, False
    for (ax, ay), (bx, by) in zip(points, points[1:] + points[:1]):
        if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax:
            found = not found
    return found


def parts(paths):
    """The parts of an icon, each an outline with its holes, from top to bottom and from left to right."""
    lines = [line for path in paths for line in outlines(path) if abs(area(line[1])) > 0.01]

    def within(a, b):
        points = lines[a][1]
        return a != b and abs(area(points)) < abs(area(lines[b][1])) and sum(inside(p, lines[b][1]) for p in points) * 2 > len(points)

    around = [[b for b in range(len(lines)) if within(a, b)] for a in range(len(lines))]
    found = []
    for a, outer in enumerate(around):
        if len(outer) % 2 == 0:
            holes = [b for b in range(len(lines)) if a in around[b] and len(around[b]) == len(outer) + 1]
            ys, xs = [p[1] for p in lines[a][1]], [p[0] for p in lines[a][1]]
            found.append(((round(min(ys)), min(xs)), "".join(lines[i][0] for i in [a] + holes)))
    return [path for _, path in sorted(found)]


def fluent(folder, name):
    """The paths of a Fluent icon; a name without a size means the regular one of 20 units."""
    name = name if re.search(r"_\d+_(regular|filled)$", name) else name + "_20_regular"
    with open(os.path.join(folder, name + ".svg"), encoding="utf-8") as file:
        text = file.read()
    found = re.fullmatch(r'<svg [^>]*viewBox="0 0 (\d+) \1"[^>]*>((?:<path d="[^"]+"\s*/>)+)</svg>\s*', text)
    if not found:
        raise SystemExit(f"{name}: not one drawing in one colour")
    return int(found.group(1)), re.findall(r' d="([^"]+)"', found.group(2))


def own(name):
    """What is between the svg tags of a drawing made by hand."""
    with open(os.path.join(HERE, "own", name + ".svg"), encoding="utf-8") as file:
        found = re.fullmatch(r'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 20 20">\s*(.*?)\s*</svg>\s*', file.read(), re.S)
    return re.sub(r">\s+<", "><", found.group(1))


def piece(folder, text):
    """One piece of a recipe: an icon, and words for its parts: `accent=1,3`, `red=all`, `only=2`, `without=1`, `at=X,Y,SCALE`."""
    name, *words = text.split()
    if name.startswith("own/"):
        return own(name[4:])
    size, paths = fluent(folder, name)
    found, colours, show, move = parts(paths), {}, None, (0.0, 0.0, 1.0)
    for word in words:
        key, value = word.split("=")
        if key == "at":
            move = tuple(float(number) for number in value.split(","))
            continue
        numbers = range(1, len(found) + 1) if value == "all" else [int(number) for number in value.split(",")]
        if not set(numbers) <= set(range(1, len(found) + 1)):
            raise SystemExit(f"{name}: has {len(found)} parts, not {value}")
        if key == "only":
            show = set(numbers)
        elif key == "without":
            show = set(range(1, len(found) + 1)) - set(numbers)
        else:
            colours.update({number: key for number in numbers})
    out, scale = "", move[2] * 20 / size
    turn = f' transform="translate({short(move[0])} {short(move[1])}) scale({short(scale)})"' if move != (0.0, 0.0, 1.0) or scale != 1 else ""
    for colour in ["ink", "accent"] + list(COLOURS):
        line = "".join(path for number, path in enumerate(found, 1) if colours.get(number, "ink") == colour and (show is None or number in show))
        if line:
            look = {"ink": 'fill="currentColor"', "accent": 'class="accent" fill="currentColor"'}.get(colour) or f'class="fixed" fill="{COLOURS[colour]}"'
            out += f'<path {look}{turn} d="{line}"/>'
    return out


def tables():
    """The drawings that the apps use."""
    found = set()
    for app in APPS:
        with open(os.path.join(HERE, app + ".txt"), encoding="utf-8") as file:
            found.update(line.split()[1] for line in file if line.strip() and not line.startswith("#"))
    with open(os.path.join(HERE, "catalog.txt"), encoding="utf-8") as file:
        found.update(line.split()[1] for line in file if line.strip() and not line.startswith("#"))
    return sorted(found - {"-"})


def recipes():
    with open(os.path.join(HERE, "drawings.txt"), encoding="utf-8") as file:
        return dict([part.strip() for part in line.split(" = ", 1)] for line in file if line.strip() and not line.startswith("#"))


def document(body):
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 20 20">{body}</svg>\n'


def main():
    folder, known = sys.argv[1], recipes()
    used = tables()
    if len(sys.argv) > 3:
        shades = ["#222222", "#E02020", "#0A9B30", "#1060F0", "#F08000", "#A020C0", "#00A0B0", "#906020", "#FF60B0", "#80A000"]
        for name in sorted({piece.split()[0] for line in known.values() for piece in line.split(" + ")} | {name for name in used if name not in known}):
            if name.startswith("own/"):
                continue
            size, paths = fluent(folder, name)
            body = "".join(f'<path fill="{shades[i % len(shades)]}" d="{part}"/>' for i, part in enumerate(parts(paths)))
            with open(os.path.join(sys.argv[3], name + ".svg"), "w", encoding="utf-8") as file:
                file.write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {size} {size}">{body}</svg>\n')
        return
    left = set(known) - set(used)
    if left:
        raise SystemExit("drawings.txt: nothing uses " + " ".join(sorted(left)))
    to = os.path.join(HERE, "svg")
    os.makedirs(to, exist_ok=True)
    for name in os.listdir(to):
        os.remove(os.path.join(to, name))
    for name in used:
        with open(os.path.join(to, name + ".svg"), "w", encoding="utf-8") as file:
            file.write(document("".join(piece(folder, text) for text in known.get(name, name).split(" + "))))
    print("drawings:", len(used), "- put together or coloured:", len(known))


if __name__ == "__main__":
    main()
