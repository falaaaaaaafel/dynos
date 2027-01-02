#!/usr/bin/env python3
"""Are folders one drawing everywhere, with the corner of dynOS, the light of the app icons and the colour of the user? The real
FilePicture of the desktop and FileIcon of Vault, drawn by Qt without a screen.   usage: folder_test.py [picture.png]   Needs PySide6."""
import time, math, os, sys, tempfile
from pathlib import Path
os.environ.update(QT_QPA_PLATFORM="offscreen", QT_QUICK_BACKEND="software"); os.environ.pop("QT_QPA_GENERIC_PLUGINS", None)
try:
    from PySide6.QtCore import QUrl, qInstallMessageHandler
    from PySide6.QtGui import QGuiApplication, QColor
    from PySide6.QtQuick import QQuickView
except ImportError: print("NOT TESTED: folders, there is no PySide6"); sys.exit(0)
REPO = Path(__file__).resolve().parents[2]; SHELL = REPO / "profile/airootfs/usr/share/dynos/shell"; failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

ACCENTS = ["#0a84ff", "#af52de", "#ff2d55", "#ff9500", "#ffcc00", "#34c759", "#8e8e93"]; SIDE = 128
said = []; qInstallMessageHandler(lambda kind, where, text: said.append(text)); app = QGuiApplication([]); said.clear()
with tempfile.TemporaryDirectory() as d:
    (Path(d) / "shell").symlink_to(SHELL); (Path(d) / "vault").symlink_to(REPO / "packages/apps/vault")
    scene = Path(d) / "vault-scene"; scene.mkdir(); (scene / "Scene.qml").write_text("""
import QtQuick
import "../shell/look"
import "../shell/kit"
import "../vault/qml"
Grid {
    columns: 7
    property var accents: %s
    Repeater { model: 28; Item {
        id: one
        required property int index
        readonly property int row: Math.floor(index / 7)
        width: %d; height: width
        Look { id: look; accent: one.parent.accents[one.index %% 7]; dark: one.row %% 2 === 1 }
        FilePicture { visible: one.row < 2; look: look; size: %d; file: ({ folder: true, name: one.index %% 7 %% 2 ? "Downloads" : "Plain", path: "/x", picture: "" }) }
        FileIcon { visible: one.row > 1; look: look; size: %d; entry: ({ folder: true, name: one.index %% 7 %% 2 ? "Downloads" : "Plain", path: "/x", picture: "" }) }
    } }
}""" % (ACCENTS, SIDE, SIDE, SIDE))
    view = QQuickView(); view.setColor(QColor("transparent")); view.setSource(QUrl.fromLocalFile(str(scene / "Scene.qml"))); view.show()
    ok("the scene loads", view.status() == QQuickView.Status.Ready, [e.toString() for e in view.errors()])
    # Folders and signs are pictures that load by themselves, later on a busy computer: until all signs are there and nothing changes any more.
    end = time.monotonic() + 10; before = None
    while time.monotonic() < end:
        for _ in range(20): app.processEvents()
        seen = view.grabWindow(); n = seen.width() / (7 * SIDE); dot = lambda c, r, x: seen.pixelColor(int((c * SIDE + x * SIDE / 128) * n), int((r + 80 / 128) * SIDE * n))
        if seen == before and all(dot(c, r, 24) != dot(c, r, 64) for r in range(4) for c in (1, 3, 5)): break
        before = seen; time.sleep(0.1)
    if len(sys.argv) > 1: seen.save(sys.argv[1])
ok("without a complaint", not [s for s in said if "plugin" not in s], said)
at = lambda column, row, x, y: seen.pixelColor(int((column * SIDE + x * SIDE / 128) * n), int((row * SIDE + y * SIDE / 128) * n))
hue = lambda c: c.hsvHueF() * 360; apart = lambda a, b: min(abs(a - b), 360 - abs(a - b))
fronts = [[at(c, r, 20, 90) for c in range(7)] for r in range(4)]
ok("a folder has the hue of the accent", all(apart(hue(f), hue(QColor(a))) < 9 for row in fronts for f, a in zip(row, ACCENTS[:-1])), [[f.name() for f in row] for row in fronts])
ok("grey stays grey", all(row[-1].hsvSaturationF() < 0.06 for row in fronts))
ok("it is deeper in the dark", all(b.lightnessF() < a.lightnessF() for a, b in zip(fronts[0], fronts[1])))
parts = lambda c: (c.red(), c.green(), c.blue(), c.alpha())       # the desktop draws it twice as large and makes it smaller, so an edge may differ a little
off = sorted(max(abs(a - b) for a, b in zip(parts(at(c, r, x, y)), parts(at(c, r + 2, x, y)))) for r in (0, 1) for c in range(7) for x in range(0, 128, 3) for y in range(0, 128, 3))
ok("Vault and the desktop draw the same folder", off[int(len(off) * 0.97)] <= 3 and sum(off) / len(off) < 1, (off[int(len(off) * 0.97)], sum(off) / len(off)))
light = lambda c: sum(k * ((v / 12.92) if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4) for k, v in zip((0.2126, 0.7152, 0.0722), (c.redF(), c.greenF(), c.blueF())))
against = [round((light(at(c, r, 24, 80)) + 0.05) / (light(at(c, r, 64, 80)) + 0.05), 1) for r in (0, 1) for c in (1, 3, 5)]   # beside the arrow, and on its stem
ok("the sign can be read on every colour", min(against) > 2.2, against)
# The corner at the lower left: 22 long, |x|^n + |y|^n = 22^n around (29, 86). A dot inside is full, one outside is empty.
def edge(turn, by): r = (22 + by) / (abs(math.cos(turn)) ** 3.022 + abs(math.sin(turn)) ** 3.022) ** (1 / 3.022); return at(0, 0, 29 - r * math.cos(turn), 86 + r * math.sin(turn)).alpha()
turns = [math.radians(v) for v in range(5, 90, 5)]
ok("its corner is that of all of dynOS", min(edge(t, -1.6) for t in turns) == 255 and max(edge(t, 1.6) for t in turns) == 0, ([edge(t, -1.6) for t in turns], [edge(t, 1.6) for t in turns]))
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
