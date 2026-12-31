#!/usr/bin/env python3
"""Does every app get an icon of the same outline, size and rim? Made-up pictures of each kind, drawn by shape-icon and measured dot by
dot against an icon that dynOS drew itself.   usage: shape_icon_test.py [folder for the pictures]   Needs rsvg-convert and ImageMagick."""
import functools, importlib.machinery, importlib.util, os, re, shutil, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]; LIB = ROOT / "profile/airootfs/usr/local/lib/dynos"; OWN = ROOT / "profile/airootfs/usr/share/icons/hicolor/scalable/apps"
sys.dont_write_bytecode = True
if not (shutil.which("rsvg-convert") and shutil.which("magick")): print("NOT TESTED: icons, there is no rsvg-convert or no ImageMagick"); sys.exit(0)
shape = importlib.util.module_from_spec(importlib.util.spec_from_loader("shape", importlib.machinery.SourceFileLoader("shape", str(LIB / "shape-icon")))); shape.__spec__.loader.exec_module(shape)
out = Path(sys.argv[1]) if len(sys.argv) > 1 else None; failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

@functools.cache
def dots(png):
    """The dots of a picture, four numbers each, and its side."""
    side = int.from_bytes(png[16:20], "big"); return subprocess.run(["magick", "png:-", "-depth", "8", "rgba:-"], input=png, capture_output=True, check=True).stdout, side
def art(inner, size=100, box="0 0 100 100"): return f'<svg xmlns="http://www.w3.org/2000/svg" width="{size}" height="{size}" viewBox="{box}">{inner}</svg>'.encode()
def png(svg, side): return shape.drawn(svg.decode(), side)
star = "M50 5L61 38H95L67 59L78 92L50 72L22 92L33 59L5 38H39Z"
fade = '<linearGradient id="g" x2="0" y2="1"><stop stop-color="#0a1a30"/><stop offset="1" stop-color="#1374a6"/></linearGradient>'
KINDS = {                                 # name: (kind, picture)
    "round box": ("tile", art('<rect x="6" y="6" width="88" height="88" rx="16" fill="#175ddc"/><path d="M30 25H70V50Q70 70 50 80Q30 70 30 50Z" fill="#fff"/>')),
    "sharp box": ("tile", art('<rect width="100" height="100" fill="#333"/><path d="M30 30L60 50L30 70" fill="none" stroke="#fff" stroke-width="8"/>')),
    "very round box": ("tile", art('<path d="M50 0C88 0 100 12 100 50S88 100 50 100 0 88 0 50 12 0 50 0Z" fill="#0b5cff"/><rect x="25" y="42" width="50" height="16" fill="#fff"/>')),
    "box with a shadow": ("tile", art('<rect x="8" y="14" width="84" height="84" rx="14" fill="#000" opacity=".3"/><rect x="8" y="6" width="84" height="84" rx="14" fill="#c02020"/><circle cx="50" cy="48" r="20" fill="#fff"/>')),
    "page": ("page", art('<path d="M9 8Q9 0 17 0H66L91 25V92Q91 100 83 100H17Q9 100 9 92Z" fill="#18a303"/><path d="M25 48H75M25 60H75M25 72H60" stroke="#fff" stroke-width="6"/>')),
    "disc": ("field", art('<circle cx="50" cy="50" r="48" fill="#5865f2"/><circle cx="50" cy="50" r="20" fill="#fff"/>')),
    "disc with a ring": ("field", art('<circle cx="50" cy="50" r="48" fill="#fff"/><circle cx="50" cy="50" r="45" fill="#302e31"/><path d="M30 50H70" stroke="#fff" stroke-width="8"/>')),
    "disc with an arm to its edge": ("field", art(fade + '<circle cx="50" cy="50" r="50" fill="url(#g)"/><path d="M0 52L40 62" stroke="#fff" stroke-width="12"/><circle cx="62" cy="40" r="16" fill="#fff"/>')),
    "disc of many colours": ("mark", art('<circle cx="50" cy="50" r="48" fill="#e33"/><path d="M50 50L98 50A48 48 0 0 1 20 88Z" fill="#fc2"/><path d="M50 50L20 88A48 48 0 0 1 8 26Z" fill="#2a4"/>')),
    "plain disc": ("mark", art('<circle cx="50" cy="50" r="40" fill="#d22"/>')),
    "star": ("mark", art(f'<path d="{star}" fill="#f80"/>')),
    "small star with room around it": ("mark", art(f'<g transform="translate(30 30) scale(.4)"><path d="{star}" fill="#f80"/></g>')),
    "white star": ("mark", art(f'<path d="{star}" fill="#fff"/>')),
    "ribbon": ("mark", art('<path d="M2 40H98V60H2Z" fill="#06c"/><path d="M10 46H60" stroke="#fff" stroke-width="4"/><path d="M80 40L98 60V40Z" fill="#fff"/>')),
}
made = {}
for name, (kind, data) in KINDS.items():
    svg, said = shape.shaped(data); made[name] = shape.drawn(svg, 512); ok(f"{name}: a {kind}", said == kind, said)
    if out: out.mkdir(parents=True, exist_ok=True); (out / f"{name}.png").write_bytes(made[name])

own = dots(shape.drawn((OWN / "dynos-nova.svg").read_text(), 512))[0]
worst = {name: max(abs(a - b) for a, b in zip(dots(p)[0][3::4], own[3::4])) for name, p in made.items()}
ok("every one has the outline of our own icons, in every dot", max(worst.values()) <= 1, worst)
corner = (ROOT / "profile/airootfs/usr/share/dynos/shell/look/Corner.js").read_text()
ok("that outline has the corner of all of dynOS", float(re.search(r"^var POWER = ([\d.]+)", corner, re.M)[1]) == shape.POWER)
plate = (ROOT / "profile/airootfs/usr/share/dynos/shell/look/plate.svg").read_text()
ok("the rim lies within the shape without being cut, because Qt cuts nothing", f'd="{shape.outline(shape.RIM / 2)}" fill="none" stroke="url(#rim)" stroke-width="{shape.RIM}"' in plate)
ok("the plate of the desktop is the same", plate == shape.tile(shape.PAPER, ""))
rims = {re.search(r'<linearGradient id="rim".*?</linearGradient>', t, re.S)[0] + re.search(r'stroke="url\(#rim\)" stroke-width="\d+"', t)[0] for t in [plate, (OWN / "dynos-nova.svg").read_text(), *(shape.shaped(d)[0] for _, d in KINDS.values())]}
ok("and all have one rim", len(rims) == 1, rims)

at = lambda p, x, y: (lambda raw, n: raw[4 * (int(y * n) * n + int(x * n)):][:3])(*dots(p))
near = lambda c, want, by=26: all(abs(a - b) <= by for a, b in zip(c, bytes.fromhex(want)))
side = [(0.12, 0.5), (0.5, 0.12), (0.88, 0.5), (0.5, 0.88), (0.17, 0.17), (0.83, 0.83)]   # just within the shape, all around
for name, want in (("round box", "175ddc"), ("sharp box", "333333"), ("very round box", "0b5cff"), ("box with a shadow", "c02020"), ("disc", "5865f2"), ("disc with a ring", "302e31")):
    seen = [at(made[name], x, y) for x, y in side]; ok(f"{name}: its own colour goes to the edge, no second frame", all(near(c, want, 40) for c in seen), [c.hex() for c in seen])
ok("what runs over the edge of a disc runs over ours", near(at(made["disc with an arm to its edge"], 0.115, 0.52), "ffffff", 40), at(made["disc with an arm to its edge"], 0.115, 0.52).hex())
ok("white stands on a dark plate, the rest on a light one", sum(at(made["white star"], .5, .15)) < 300 < 600 < sum(at(made["star"], .5, .12)))

def mark(p):
    """Where a mark stands on its plate: its hull, as parts of the body."""
    raw, n = dots(p); inside = [(x, y) for y in range(60, n - 60) for x in range(60, n - 60) for c in [raw[4 * (y * n + x):4 * (y * n + x) + 4]] if c[3] > 250 and max(c[:3]) - min(c[:3]) > 60]    # where nearly nothing is, a colour says nothing
    line, area, centre = shape.hull(inside); body = n * shape.BODY / 1024
    return area ** .5 / body, max(max(p[i] for p in line) - min(p[i] for p in line) for i in (0, 1)) / body, [(c - n / 2) / body for c in centre]
one, two, disc = (mark(made[n]) for n in ("star", "small star with room around it", "plain disc"))
ok("one mark is as large as the other to the eye, whatever room it brings along", abs(one[0] - two[0]) < .012 and abs(one[0] - disc[0]) < .03 and abs(disc[0] - shape.SPAN) < .02, (one, two, disc))
ok("and none is wider than the limit", mark(made["ribbon"])[1] < shape.MOST + .02, mark(made["ribbon"]))
ok("they stand in the middle", all(abs(c) < .025 for m in (one, two, disc) for c in m[2]), (one, two, disc))

raw, n = dots(made["very round box"]); row = [raw[4 * (n // 2 * n + x)] for x in range(n)]; steps = [abs(a - b) for a, b in zip(row, row[1:])]
ok("a drawing is as sharp as its last dot", max(steps) > 110, max(steps))
small = shape.shaped(png(KINDS["star"][1], 128)); ok("a picture of dots goes the same way", small[1] == "mark" and b"PNG" == shape.drawn(small[0], 512)[1:4])
ico = subprocess.run(["magick", "png:-", "-define", "icon:auto-resize=64,16", "ico:-"], input=png(KINDS["disc"][1], 64), capture_output=True, check=True).stdout; ok("so does one of Windows, by its largest", shape.shaped(ico)[1] == "field")
for bad in (b"", b"nothing", art("")):
    try: shape.shaped(bad); ok("what is no picture is refused", False, bad)
    except (OSError, ValueError, LookupError, ArithmeticError, subprocess.SubprocessError): ok("what is no picture is refused", True)

# The apps that only this user has
with tempfile.TemporaryDirectory() as d:
    home = Path(d); apps, icons = home / "applications", home / "icons/hicolor"; made_ = icons / "512x512/apps"
    def app(name, icon, more="", at=apps): (at / name).parent.mkdir(parents=True, exist_ok=True); (at / name).write_text(f"[Desktop Entry]\nName=X\nIcon={icon}\nExec=x\n{more}")
    for side, folder in ((32, "32x32"), (256, "256x256")): (icons / folder / "apps").mkdir(parents=True); (icons / folder / "apps/web-1.png").write_bytes(png(KINDS["disc"][1], side))
    flat = home / "flatpak/exports/share"; (flat / "icons/hicolor/scalable/apps").mkdir(parents=True); (flat / "icons/hicolor/scalable/apps/org.example.Star.svg").write_bytes(KINDS["star"][1])
    app("web-1.desktop", "web-1"); app("org.example.Star.desktop", "org.example.Star", at=flat / "applications"); app("dynos-win.desktop", str(made_ / "dynos-win.png")); app("hidden.desktop", "web-1", "NoDisplay=true\n"); app("sub/Name with room.desktop", str(icons / "256x256/apps/web-1.png")); app("none.desktop", "no-such-picture")
    run = lambda: subprocess.run([sys.executable, str(LIB / "shape-icon"), "--mine"], env={**os.environ, "XDG_DATA_HOME": d}, check=True)
    seen = lambda: {p.name: p.stat().st_mtime_ns for p in made_.iterdir()}
    run(); first = seen(); ok("apps of one user get theirs too, from Flathub and from the web", {"dynos-app-web-1.png", "dynos-app-org.example.Star.png", "dynos-app-sub-Name_with_room.png"} <= set(first) and not {"dynos-app-hidden.png", "dynos-app-dynos-win.png", "dynos-app-none.png"} & set(first), sorted(first))
    ok("from the largest picture", b"256x256/apps/web-1.png|" in (made_ / "dynos-app-web-1.png").read_bytes())
    run(); ok("a second time nothing is written", seen() == first)
    (icons / "256x256/apps/web-1.png").write_bytes(png(KINDS["star"][1], 256)); (flat / "applications/org.example.Star.desktop").unlink(); (made_ / "mine.png").write_bytes(b"x"); run(); last = seen()
    ok("a new picture is taken over", last["dynos-app-web-1.png"] != first["dynos-app-web-1.png"]); ok("what is gone goes, and nothing else", "dynos-app-org.example.Star.png" not in last and "mine.png" in last, sorted(last))
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
