#!/usr/bin/env python3
"""The bar of a window and its three lights: one law (shell/look/Corner.js, 5), and everybody who writes the numbers down again
has the same ones. Then a picture of a window of dynOS is measured: are the lights where the law puts them?
usage: bar_test.py [DYNOSHELL, changed or not]       Needs PySide6."""
import colorsys, json, math, os, re, shutil, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SHARE = ROOT / "profile/airootfs/usr/share"
failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, seen)

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine
app = QCoreApplication([]); js = QJSEngine()
bare = lambda path: re.sub(r"^\.(pragma|import).*$", "", path.read_text(), flags=re.M)
js.evaluate("var Newton = {}, Optics = { capillary: function () { return 16 } }")
assert not js.evaluate(bare(SHARE / "dynos/shell/look/Corner.js")).isError()
law = {k: js.evaluate(k).toNumber() for k in ("WINDOW", "GOLD", "BAR", "SIDE", "LIGHT", "GAP", "LIGHTS")}
print("INFO  ", law)
BAR, SIDE, LIGHT, GAP = (law[k] for k in ("BAR", "SIDE", "LIGHT", "GAP"))
gold = (1 + math.sqrt(5)) / 2
ok("the golden ratio fills the bar", abs(gold - (2 / gold + 1 / gold ** 2)) < 1e-12)
ok("each number is within a pixel of its share of the corner", all(abs(v - 32 * gold ** p) <= 1 for v, p in ((BAR, 1), (SIDE, -1), (LIGHT, -2), (GAP, -3))))
ok("a light is as far from the top as from the side", 2 * SIDE + LIGHT == BAR)
ok("three lights are as wide as the bar is high", law["LIGHTS"] == BAR)
# The corner and the first light: how much is left between its edge and the curve, along the diagonal.
curve = js.evaluate("ofWindow(1000) * (1 - Math.pow(2, -1 / POWER))").toNumber()
middle = SIDE + LIGHT / 2; near = (middle - curve) * math.sqrt(2)
room = math.ceil(curve - 0.01)
ok("the first light keeps clear of the round corner", near - LIGHT / 2 >= room, f"{near - LIGHT / 2:.1f} px, at least {room}")
ok("a control of 32 px in the bar keeps clear of the corner", (BAR - 32) / 2 >= room, f"{(BAR - 32) / 2:.0f} and {room} px")

# The same numbers elsewhere
hpp = (ROOT / "packages/hyprland/dynos/Corner.hpp").read_text()
said = dict(re.findall(r"\b(BAR|SIDE|LIGHT|GAP) == (\d+)", hpp))
ok("in the compositor (it checks them when it is built)", {k: int(v) for k, v in said.items()} == {"BAR": BAR, "SIDE": SIDE, "LIGHT": LIGHT, "GAP": GAP}, said)
patch = (ROOT / "packages/dynoshell/island.patch").read_text()
hit = re.search(r"^\+var LAW = \{ height: (\d+), side: \"left\", button: (\d+), gap: (\d+) \}", patch, re.M)
ok("in DynoShell, for GTK apps and its own window", hit and [int(v) for v in hit.groups()] == [BAR, LIGHT, GAP], hit and hit.groups())
paper = {k: int(js.evaluate(k).toNumber()) for k in ("RIM", "PLATE", "PAD")}
ok("the glass beside a sheet is the same in the compositor", re.search(r"RIM = GAP;", hpp) and paper["RIM"] == GAP, paper)
more = (ROOT / "packages/dynoshell/yield.patch").read_text()
ok("and with the margins on it in DynoShell", "+var RIM = LAW.gap " in more and "+var PLATE = LAW.button, PAD = EDGE" in more and (paper["PLATE"], paper["PAD"]) == (LIGHT, SIDE))
ok("the room of the compositor too", re.search(r"^\+var ROOM = (\d+)", patch, re.M).group(1) == str(room))
css = (SHARE / "dynos/firefox/lights.css").read_text()
pads = lambda name: int(re.search(name, css).group(1))
ok("in Firefox: the first light", pads(r"padding-inline: (\d+)px 0 !important;\s*/\* and 4 px") + 4 + room == SIDE)
ok("in Firefox: the middle of the bar", pads(r"block-size: (\d+)px !important;") / 2 + room == BAR / 2)
ok("in Firefox: its size and the gap", pads(r"\n    width: (\d+)px") == LIGHT and 2 * pads(r"padding: 0 (\d+)px !important;\s*/\* no gap") == GAP)
glass = (SHARE / "dynos/gtk/glass.css").read_text()
edge, more_edge = (float(re.search(found, glass).group(1)) for found in (r"\) headerbar > windowhandle > box \{[^}]* padding: (\d+)px;", r"windowcontrols[.start]+:not\(\.empty\) \{ margin-left: (\d+)px"))  # what is pressed begins at the first, the lights after both
ok("in GTK apps on glass: the first light and the middle of the bar", re.search(r"min-height: (\d+)px", glass).group(1) == f"{BAR:g}" and (edge, edge + more_edge) == (GAP, SIDE))
ok("and their sheet lies in the glass as those of dynOS do", set(re.findall(r"margin: 0 (\d+)px (\d+)px (\d+)px", glass + "".join(f.read_text() for f in (SHARE / "dynos/gtk/glass").glob("*.css")))) == {(f"{GAP:g}",) * 3} and re.search(r"--sheet-round: (\d+)px", glass).group(1) == f"{law['WINDOW'] - GAP:g}")
ok("each of them has the glass", all(f.read_text().startswith('@import url("file:///usr/share/dynos/gtk/glass.css");\n') for f in (SHARE / "dynos/gtk/glass").glob("*.css")))
for f in sorted((SHARE / "dynos/lights").glob("*.svg")): ok(f"in lights/{f.name}", f'r="{LIGHT / 2:g}"' in f.read_text())
ok("in the quick test", re.search(r"BAR, SIDE, LIGHT, GAP = (.*?)  ", (ROOT / "tests/bars/measure.py").read_text()).group(1) == ", ".join(f"{v:g}" for v in (BAR, SIDE, LIGHT, GAP)))
loose = [f"{p.relative_to(ROOT)}: {m}" for p in [*(ROOT / "packages/apps").rglob("*.qml"), *(SHARE / "dynos/shell").rglob("*.qml")] for m in re.findall(r"barHeight: \d+|TrafficLights \{[^}]*?\bx: \d+", p.read_text())]
ok("no app of dynOS has numbers of its own", not loose, " ".join(loose))

# Chromium draws the strip of its tabs and the lights itself, from what it reads in the styles that DynoShell writes (TitleBars.js)
wishes = json.loads((ROOT / "profile/airootfs/usr/lib/chromium/initial_preferences").read_text())
ok("Chromium has a bar of its own, in the colours of the system", wishes["browser"]["custom_chrome_frame"] is True and wishes["extensions"]["theme"]["system_theme"] == 1)
if len(sys.argv) > 1:
    with tempfile.TemporaryDirectory() as folder:
        island = Path(sys.argv[1])
        if "function gtkCss(text, version, glass)" not in (island / "components/data/TitleBars.js").read_text():
            island = Path(folder) / "dynoshell"; shutil.copytree(sys.argv[1], island, ignore=shutil.ignore_patterns(".git"))
            for change in sorted((ROOT / "packages/dynoshell").glob("*.patch")): subprocess.run(["patch", "-p1", "-E", "-s", "-i", str(change)], cwd=island, check=True)
        for name in ("WindowOptions", "WindowActions", "WindowRules", "Owned"):  # each in a room of its own, as QML has them
            text = (island / f"components/data/{name}.js").read_text(); rooms = re.findall(r'^\.import "\w+\.js" as (\w+)', text, re.M)
            names = re.findall(r"^(?:var|function) (\w+)", text, re.M)
            js.evaluate(f"var {name} = (function () {{ {re.sub(r'^[.](pragma|import).*$', '', text, flags=re.M)}\n return {{ {', '.join(f'{n}: {n}' for n in names)} }} }})()")
        said = js.evaluate(bare(island / "components/data/TitleBars.js")); ok("the styles can be made", not said.isError(), said.toString() if said.isError() else "")
        styles = {v: js.evaluate(f"gtkCss('{{\"on\":true}}', {v})").toString() for v in (3, 4)}
        # The glass of GTK apps is read in the place of an empty file, by GTK 4 alone, and not while windows are solid.
        empty = "resource://" + js.evaluate("EMPTY").toString(); shine = {v: js.evaluate(f"gtkCss('{{\"on\":true}}', {v}, true)").toString() for v in (3, 4)}
        ok("GTK apps get glass while windows are glass", shine[4] == f'@import url("{empty}");\n' + styles[4] and shine[3] == styles[3] and empty not in styles[4])
        ok("name-apps names the same file", f'EMPTY = "{js.evaluate("EMPTY").toString()}"' in (ROOT / "profile/airootfs/usr/local/lib/dynos/name-apps").read_text())
    # Where Chromium 159 puts a light that asks for no margin: measured in pictures. Two are 22 px apart; of a margin above it takes no less than 0.
    for version, x, y in ((3, 28, 25), (4, 18, 30)):
        seen = []
        for n, name in enumerate(("close", "minimize", "maximize")):
            above, right, below, left = map(float, re.search(rf"^windowcontrols button\.titlebutton(?:\.{name})+ {{[^}}]* margin: (\S+?)(?:px)? (\S+?)(?:px)? (\S+?)(?:px)? (\S+?)(?:px)?; min-width: 16px", styles[version], re.M).groups())
            x += left; seen.append((x + 22 * n, y + (max(0, above) - below) / 2)); x += right
        ok(f"in Chromium with GTK {version}", seen == [(middle + n * (LIGHT + GAP), BAR / 2) for n in range(3)], seen)
    # Its tabs have no outlines where the strip stands out from a window by 1.3 to 1 or more.
    def light(c): return sum(k * (v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4) for k, v in zip((0.2126, 0.7152, 0.0722), c))
    def read(text, name): return tuple(int(re.search(rf"(?:--|@define-color ){name}:? #(\w{{6}})", text).group(1)[i:i + 2], 16) / 255 for i in (0, 2, 4))
    four = (SHARE / "dynos/gtk/4.css").read_text(); parts = four.split("@media (prefers-color-scheme: dark)")
    grounds = {(3, "light"): (SHARE / "themes/dynOS/gtk-3.0/gtk.css").read_text(), (3, "dark"): (SHARE / "themes/dynOS-dark/gtk-3.0/gtk.css").read_text(), (4, "light"): parts[0], (4, "dark"): parts[1]}
    for (version, kind), text in grounds.items():
        asked = re.findall(r"^(headerbar\.header-bar\.titlebar, headerbar\.header-bar\.titlebar:backdrop) \{ background: shade\(mix\((.+?), (.+?), ([\d.]+)\), ([\d.]+)\); \}$", styles[version], re.M)
        if len(asked) != 1 or styles[version].count("header-bar") != 2: ok(f"the strip of tabs with GTK {version}", False, asked); continue
        _, ground, ink, much, shade = asked[0]; ground_of, ink_of = read(text, "desk"), read(text, "ink")
        h, l, s = colorsys.rgb_to_hls(*(g + (i - g) * float(much) for g, i in zip(ground_of, ink_of)))  # mix() and shade() of GTK
        strip = colorsys.hls_to_rgb(h, min(1, l * float(shade)), min(1, s * float(shade))); a, b = sorted((light(strip), light(ground_of)))
        ok(f"the strip of tabs with GTK {version}, {kind}", (b + 0.05) / (a + 0.05) >= 1.3 and (ground, ink) == (("@theme_bg_color", "@theme_fg_color") if version == 3 else ("var(--window-bg-color)", "var(--window-fg-color)")),
           f"#{''.join(f'{round(c * 255):02x}' for c in strip)}, {(b + 0.05) / (a + 0.05):.2f} to 1")

# A picture of a window
if len(sys.argv) > 1:
    from PySide6.QtGui import QImage
    qml = 'import QtQuick\nimport "shell/kit"\nimport "shell/look"\nItem { width: 640; height: 400\n property int stepIndex: 0\n signal finished(); signal clickRequested(real x, real y); signal pointerRequested(real x, real y)\n AppFrame { anchors.fill: parent; title: "Newton"; look: Look { dark: true } }\n Timer { interval: 700; running: true; onTriggered: parent.stepIndex = 1 }\n Timer { interval: 900; running: true; onTriggered: parent.finished() } }\n'
    for scale in (1, 2):  # nothing is shown; under Wayland the "offscreen" of Qt has no graphics card, and every picture would be white
        with tempfile.TemporaryDirectory() as folder:
            (Path(folder) / "shell").symlink_to(SHARE / "dynos/shell"); (Path(folder) / "Test.qml").write_text(qml)
            done = subprocess.run([sys.executable, str(ROOT / "tests/desktop/photo_runner.py"), str(Path(sys.argv[1]) / "tests/harness/stubs"), str(Path(folder) / "Test.qml"), "20"], capture_output=True, text=True,
                                  env={**os.environ, "PHOTOS": folder, "SCALE": str(scale), "QT_QPA_PLATFORM": "" if sys.platform == "darwin" else "wayland" if os.environ.get("WAYLAND_DISPLAY") else "offscreen"}, timeout=60)
            photos = sorted(Path(folder).glob("*.png"))
            if not photos: ok(f"a picture at {scale}", False, (done.stdout + done.stderr)[-600:]); continue
            image = QImage(str(photos[-1])); seen = []
            for r, g, b in ((255, 95, 87), (254, 188, 46), (40, 200, 64)):
                at = [(x, y) for y in range(60 * scale) for x in range(120 * scale) for c in [image.pixelColor(x, y)] if (c.red() - r) ** 2 + (c.green() - g) ** 2 + (c.blue() - b) ** 2 < 700]
                if not at: seen.append((0, 0, 0)); continue
                cx, cy = sum(x for x, _ in at) / len(at) + 0.5, sum(y for _, y in at) / len(at) + 0.5
                # How wide: along the row through its middle, how much of each pixel is not the bar. So its darker edge counts too.
                row = [image.pixelColor(x, int(cy)) for x in range(int(cx - 9 * scale), int(cx + 9 * scale))]; bar = row[0]
                far = lambda c: math.dist((c.red(), c.green(), c.blue()), (bar.red(), bar.green(), bar.blue()))
                full = far(image.pixelColor(int(cx), int(cy))); seen.append((cx, cy, sum(min(1, far(c) / full / 0.8) for c in row)))
            seen = [tuple(v / scale for v in s) for s in seen]
            ok(f"in a window of dynOS at {scale}", all(abs(x - middle - i * (LIGHT + GAP)) < 0.3 and abs(y - middle) < 0.3 and abs(w - LIGHT) < 0.6 for i, (x, y, w) in enumerate(seen)), " ".join(f"{x:.1f}/{y:.1f}/{w:.1f}" for x, y, w in seen))
sys.exit(failed > 0)
