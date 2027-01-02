"""What sweep.sh asks of the desktop files and of its pictures.
usage: sweep.py list | command ID | table FOLDER | sheet FOLDER PICTURE [COLUMNS]"""
import json, os, pathlib, re, sys

BAR, SIDE, LIGHT, GAP, ROOM, ROUND = 52, 20, 12, 8, 10, 32          # shell/look/Corner.js; the room is that of dynos/Room.hpp
COLOURS = (255, 95, 87), (254, 188, 46), (40, 200, 64)
PLACES = [(SIDE + LIGHT / 2 + i * (LIGHT + GAP), BAR / 2) for i in range(3)]


def shown():
    """Every desktop file that a menu of apps shows, each name once, the folder that is asked first wins."""
    folders = [os.environ.get("XDG_DATA_HOME") or os.path.expanduser("~/.local/share"), *(os.environ.get("XDG_DATA_DIRS") or "/usr/local/share:/usr/share").split(":"), "/var/lib/flatpak/exports/share"]
    found = {}
    for folder in folders:
        for file in sorted(pathlib.Path(folder, "applications").glob("*.desktop")):
            if file.stem in found: continue
            main = re.search(r"^\[Desktop Entry\]\n(.*?)(?=^\[|\Z)", file.read_text(errors="replace"), re.S | re.M)
            found[file.stem] = dict(line.split("=", 1) for line in main[1].splitlines() if "=" in line and line[0] != "#") if main else {}
    return {i: d for i, d in found.items() if d.get("Type") == "Application" and "true" not in (d.get("NoDisplay"), d.get("Hidden"), d.get("Terminal"))}


def command(name):
    """The command of a desktop file, without the places for files. An app on glass gets its file if name-apps has not written it there yet."""
    line = re.sub(r"\s*%[a-zA-Z]", "", shown()[name]["Exec"]); glass = pathlib.Path(f"/usr/share/dynos/gtk/glass/{name}.css")
    return f"env G_RESOURCE_OVERLAYS=/org/gtk/libgtk/theme/Empty/gtk.css={glass} {line}" if glass.is_file() and "G_RESOURCE_OVERLAYS" not in line else line


def there(folder, name):
    return (folder / f"{name}.png").exists() and any(c["mapped"] for c in json.loads((folder / f"{name}.json").read_text()))


def window(folder, name, plain=False):
    """The window in the picture: what the compositor says of it, and where its outer edge is, with the bar and the room that the compositor adds.
    plain: an app that could lie on glass has started without it."""
    all_ = [c for c in json.loads((folder / f"{name}.json").read_text()) if c["mapped"]]
    w = min(all_, key=lambda c: c["focusHistoryID"])
    said = next((b for b in json.loads((folder / f"{name}.bars").read_text())["windows"] if b["address"] == w["address"]), {}); bar = said.get("bar", False)
    x, y, wide, high = *w["at"], *w["size"]
    if not bar and said.get("box", [0] * 4)[2]:      # Theorem, Tensor and Parallax draw their bar themselves and have glass around their sheet
        left, top, across, _ = said["box"]; return w, bar, True, 0, (left, top, across, y + high + (x - left) - top)
    glass = not plain and (any("dynos-own-glass" in t for t in w.get("tags", [])) or w["class"].startswith("org.dynos."))
    room = 0 if glass or w["fullscreen"] == 2 else ROOM; above = BAR if bar else room
    return w, bar, glass, room, (x - room, y - above, wide + 2 * room, high + room + above)


def measure(folder, name, scale=2, plain=False):
    import numpy as np
    from PIL import Image
    w, bar, glass, room, (x, y, wide, high) = window(folder, name, plain)
    p = np.asarray(Image.open(folder / f"{name}.png").convert("RGB")).astype(int)
    top = p[max(0, round(y * scale)):round((y + BAR + 20) * scale), max(0, round(x * scale)):round((x + wide) * scale)]; places, rows = [], set()
    for colour in COLOURS:
        near = np.abs(top - colour).sum(axis=2) < 40; down, along = np.nonzero(near[:, :260 * scale])
        begin = next((x for x in sorted(set(along.tolist())) if ((along >= x) & (along < x + 3 * scale)).sum() > 8 * scale), None)      # the first of its colour from the left
        if begin is None: places.append(None); continue
        first = (along >= begin) & (along < begin + 14 * scale); first &= down < down[first].min() + 14 * scale; along, down = along[first], down[first]
        places.append(((along.min() + along.max() + 1) / 2 / scale, (down.min() + down.max() + 1) / 2 / scale))
        rows.add(round(near[:, begin:begin + 14 * scale].any(axis=1).sum() / (LIGHT * scale)))
    stain = 0
    if room:
        # The room goes on with what the app has at its edge: where that is of one colour, the room has to have it too.
        x0, y0, x1, y1 = (round(v * scale) for v in (x, y, x + wide, y + high)); r, c = room * scale, ROUND * scale
        x0, y0, x1, y1 = max(0, x0), max(0, y0), min(x1, p.shape[1]), min(y1, p.shape[0])
        for own, deeper, beside in ((p[y0 + c:y1 - c, x0 + r], p[y0 + c:y1 - c, x0 + r + 3], p[y0 + c:y1 - c, x0 + 4]), (p[y0 + c:y1 - c, x1 - r - 1], p[y0 + c:y1 - c, x1 - r - 4], p[y0 + c:y1 - c, x1 - 5]),
                                    (p[y1 - r - 1, x0 + c:x1 - c], p[y1 - r - 4, x0 + c:x1 - c], p[y1 - 5, x0 + c:x1 - c])):
            calm = np.abs(own - deeper).max(axis=1) < 10; stain += int((calm & (np.abs(own - beside).max(axis=1) > 30)).sum()) / scale
    off = max((max(abs(a[0] - b[0]), abs(a[1] - b[1])) for a, b in zip(places, PLACES) if a), default=None)
    if glass and off == ROOM: return measure(folder, name, scale, True)
    return w, bar, glass, room, places, off, rows, stain


def table(folder):
    print(f"{'app':30} {'class':30} {'x11':3} {'bar':8} {'lights':40} {'off':>5} {'room':>4} {'stain':>7}")
    for file in sorted(folder.glob("*.log")):
        name = file.stem
        if not there(folder, name): print(f"{name:30} no window, or one that went away again"); continue
        w, bar, glass, room, places, off, rows, stain = measure(folder, name)
        lights = " ".join("-" if not p else f"{p[0]:.1f}/{p[1]:.1f}" for p in places)
        print(f"{name:30} {w['class'][:30]:30} {'yes' if w['xwayland'] else '':3} {'dynOS' if bar else 'glass' if glass else 'its own':8} {lights:40} {'-' if off is None else format(off, '.1f'):>5} {room:4} {stain:5.0f}px"
              + ("  more than one row of lights" if max(rows, default=1) > 1 else ""))


def sheet(folder, to, columns=3, wide=800):
    """All windows in one picture, each with a little of what is around it."""
    from PIL import Image, ImageDraw
    pictures = []
    for file in sorted(folder.glob("*.png")):
        if not there(folder, file.stem): continue
        *_, (x, y, w, h) = window(folder, file.stem); i = Image.open(file).convert("RGB")
        i = i.crop((max(0, round(2 * x) - 40), max(0, round(2 * y) - 40), min(i.width, round(2 * (x + w)) + 40), min(i.height, round(2 * (y + h)) + 40)))
        pictures.append((file.stem, i.resize((wide, i.height * wide // i.width), Image.LANCZOS)))
    rows = [pictures[i:i + columns] for i in range(0, len(pictures), columns)]
    all_ = Image.new("RGB", (columns * (wide + 10), sum(max(p.height for _, p in r) + 34 for r in rows)), (60, 60, 60)); pen, y = ImageDraw.Draw(all_), 0
    for r in rows:
        for c, (name, p) in enumerate(r): pen.text((c * (wide + 10) + 6, y + 4), name, (255, 255, 255), font_size=18); all_.paste(p, (c * (wide + 10), y + 28))
        y += max(p.height for _, p in r) + 34
    all_.save(to)


if __name__ == "__main__":
    what, *rest = sys.argv[1:]
    if what == "list": print(*shown(), sep="\n")
    elif what == "command": print(command(rest[0]))
    elif what == "table": table(pathlib.Path(rest[0]))
    elif what == "sheet": sheet(pathlib.Path(rest[0]), rest[1], *map(int, rest[2:]))
