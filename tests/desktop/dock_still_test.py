#!/usr/bin/env python3
"""The Dock stands still. While the pointer goes along it, its two ends stay where they are and what is under the pointer stays there;
when it comes and leaves, nothing swings past its place; an app that starts or a window that lands moves only its own icon.
Needs PySide6: python3 tests/desktop/dock_still_test.py"""
import json, os, pathlib, shutil, sys, tempfile
os.environ["QT_QPA_PLATFORM"] = "offscreen"; os.environ["QT_QUICK_BACKEND"] = "software"
from PySide6.QtCore import QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView
root = pathlib.Path(__file__).resolve().parents[2]; stage = pathlib.Path(tempfile.mkdtemp(prefix="dynos-still-")); failed = 0
shutil.copytree(root / "profile/airootfs/usr/share/dynos/shell", stage / "shell", ignore=shutil.ignore_patterns("dynoshell"))
plate = stage / "shell/dynoshell/components/theme"; plate.mkdir(parents=True)
(plate / "SmoothRectangle.qml").write_text("import QtQuick\nRectangle { property real smoothness; property color endColor; property real glass; property var shade }\n")
(stage / "Still.qml").write_text("""import QtQuick
import "shell/dock"
import "shell/look"
Item {
    width: 1536; height: 300
    Rectangle { id: desk; anchors.fill: parent }
    GlassGround { id: ground; of: desk }
    Look { id: look; ground: ground }
    property var list: [0,1,2,3,4,5,6,7,8].map(i => ({ id: "a" + i, kind: "app", name: "A", source: "", progress: -1, starting: false })).concat([{ id: "line", kind: "line" }, { id: "downloads", kind: "stack", progress: -1 }, { id: "trash", kind: "trash", progress: -1 }])
    DockView { id: dock; anchors.fill: parent; look: look; items: parent.list }
    // One frame of 1/60 s, with the pointer at `at`: the ends, the icons (place, size, height), and whether it still moves.
    function frame(at) {
        dock.pointer = at; const alive = dock.step(1 / 60), out = []
        for (const one of list) { const t = dock.tileOf(one.id); out.push([t.x, t.width, t.y + t.height]) }
        return JSON.stringify({ a: dock.glass.x, b: dock.glass.x + dock.glass.width, y: dock.glass.y, alive: alive, icons: out })
    }
    function start(id, on) { list = list.map(o => o.id === id ? Object.assign({}, o, { starting: on }) : o) }
    function land(id) { dock.land(id) }
    function dots(base, magnified) { dock.base = base; dock.magnified = magnified; return dock.sharp }
}
""")
app = QGuiApplication(sys.argv); view = QQuickView(); view.setSource(QUrl.fromLocalFile(str(stage / "Still.qml"))); scene = view.rootObject()
assert scene, view.errors()
def say(what, good, why=""):
    global failed; failed += not good; print(("ok      " if good else "FAILED  ") + what, "" if good else why)
def frame(at=-1): return json.loads(scene.frame(float(at)))
def still(limit=240):
    for n in range(limit):
        f = frame()
        if not f["alive"]: return n, f
    return limit, f
_, rest = still(); mid = 768
# It comes, stays, and leaves: only longer, then only shorter.
come = [frame(mid) for _ in range(90)]; wide = [f["b"] - f["a"] for f in come]
say("it grows without swinging over", all(y >= x - 1e-6 for x, y in zip(wide, wide[1:])) and wide[-1] - wide[0] > 40, wide)
say("it has grown within 0.2 s", wide[12] - (rest["b"] - rest["a"]) > 0.95 * (wide[-1] - (rest["b"] - rest["a"])), wide[:14])
biggest = max(w for _, w, _ in come[-1]["icons"]); say("the icon under the pointer is as large as chosen", abs(biggest - 52 * 1.55) < 1.5, biggest)
# Along it, at any speed: the ends stand still, and the thing below the pointer stays below it.
sweep = []; low, high = rest["icons"][3][0], rest["icons"][6][0]
for speed in (2, 7, 19):
    at = low
    while at < high: sweep.append(frame(at)); at += speed
    while at > low: sweep.append(frame(at)); at -= speed
ends = [f["a"] for f in sweep], [f["b"] for f in sweep]
say("its ends stand still while the pointer goes along it", all(max(e) - min(e) < 0.01 for e in ends), [max(e) - min(e) for e in ends])
for at in (low + 30, mid, high):
    for _ in range(60): f = frame(at)
    was = next(i for i, (x, w, _) in enumerate(rest["icons"]) if x - 4 <= at <= x + w + 4); x, w, _ = f["icons"][was]
    say(f"what is at {at:.0f} stays under the pointer", x - 4 <= at <= x + w + 4, (at, x, w))
leave = [frame() for _ in range(90)]; wide = [f["b"] - f["a"] for f in leave]
say("it shrinks without swinging under", all(y <= x + 1e-6 for x, y in zip(wide, wide[1:])) and abs(wide[-1] - (rest["b"] - rest["a"])) < 0.01, wide)
n, f = still(); say("and rests at once", n < 5 and f["icons"] == rest["icons"], n)
# An app starts, a window lands: one icon moves, the Dock does not.
scene.start("a4", True); up = [frame() for _ in range(150)]
say("an app that starts jumps and moves nothing else", max(abs(f["y"] - rest["y"]) for f in up) == 0 and min(f["icons"][4][2] for f in up) < rest["icons"][4][2] - 30 and all(f["icons"][i] == rest["icons"][i] for f in up for i in range(12) if i != 4))
scene.start("a4", False); down = [frame()["icons"][4][2] for _ in range(60)]; steps = [abs(y - x) for x, y in zip(down, down[1:])]
fall = (2 * 9.80665 * 140 * 52 * 0.85) ** 0.5 / 60 + 1
say("it ends its jump in the air it is in", down[-1] == rest["icons"][4][2] and max(steps) <= fall, (max(steps), fall))
scene.land("downloads"); hit = [frame() for _ in range(60)]; say("a window that lands does not move the Dock", all(f["y"] == rest["y"] and f["a"] == rest["a"] for f in hit) and not hit[-1]["alive"])
# While its size is chosen, the pictures are not read again for each step, and they have all the dots that they need.
sizes = [28 + k / 4 for k in range(273)]; dots = [scene.dots(s, 1.5) for s in sizes]
say("the pictures of the icons change in few steps", len(set(dots)) <= 5 and all(d >= 2 * s * 1.5 for d, s in zip(dots, sizes)), sorted(set(dots)))
tile = (root / "profile/airootfs/usr/share/dynos/shell/look/AppIcon.qml").read_text(); say("and the old one stays until the new one is there", "retainWhileLoading: true" in tile)
shutil.rmtree(stage, ignore_errors=True); print("All passed." if not failed else f"{failed} failed."); sys.stdout.flush(); os._exit(bool(failed))
