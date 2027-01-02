#!/usr/bin/env python3
"""The menus of our apps follow the pointer, where they stay inside the window (kit/MenuLayer.qml, MenuSheet.qml, Place.js): they open at it at every edge and never
over it, a pointer that has not moved lights nothing, a submenu lies beside its row and stays while the pointer goes there. As windows of their own
(kit/MenuPop.qml) they need a compositor. Needs PySide6: python3 tests/desktop/menu_pointer_test.py"""
import json, os, pathlib, sys, tempfile
os.environ["QT_QPA_PLATFORM"] = "offscreen"; os.environ["QT_QUICK_BACKEND"] = "software"
from PySide6.QtCore import QPoint, Qt, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest

root = pathlib.Path(__file__).resolve().parents[2]; failed = 0
shell = pathlib.Path(os.environ.get("DYNOS_SHELL") or root / "profile/airootfs/usr/share/dynos/shell")
stage = pathlib.Path(tempfile.mkdtemp(prefix="dynos-menu-")); (stage / "shell").symlink_to(shell)
(stage / "Scene.qml").write_text('''
import QtQuick
import "shell/kit"
import "shell/look"
Item {
    id: scene
    width: 920; height: 560
    Look { id: theme; ground: null; inlaid: true }
    property string did: ""
    readonly property var some: [{ label: "One", id: "1" }, { label: "More", items: [{ label: "First", id: "m1" }, { label: "Second", id: "m2" }, { label: "Third", id: "m3" }, { label: "Fourth", id: "m4" }] }, { label: "Three", id: "3" },
        { label: "Other", items: [{ label: "Else", id: "o" }] }].concat(Array.from({ length: 12 }, (x, i) => ({ label: "Row " + i, id: "r" + i })))
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.RightButton; onClicked: m => layer.show(scene.some, m.x, m.y, id => scene.did = id) }
    MenuLayer { id: layer; anchors.fill: parent; look: theme }
    function sheets() {                   // every menu that is open, the first one first
        const all = []
        const look = o => { if (o.unrolled !== undefined && o.open) all.push(o); for (const c of o.children || []) look(c) }
        look(layer)
        return all.sort((a, b) => (a.above ? 1 : 0) - (b.above ? 1 : 0))
    }
    function seen() { return JSON.stringify(sheets().map(s => ({ x: s.x, y: s.y, w: s.width, h: s.height, lit: s.current, sub: s.unrolled }))) }
}
''')
app = QGuiApplication(sys.argv[:1]); view = QQuickView(); told = []
view.engine().warnings.connect(lambda all: told.extend(w.toString() for w in all)); view.setSource(QUrl.fromLocalFile(str(stage / "Scene.qml"))); scene = view.rootObject()
if scene is None: print("FAILED", [e.toString() for e in view.errors()]); sys.exit(1)
view.show(); view.requestActivate(); QTest.qWait(300)
def say(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
seen = lambda: json.loads(scene.seen())
def move(x, y, wait=0): QTest.mouseMove(view, QPoint(round(x), round(y))); QTest.qWait(wait)
def right(x, y): move(x, y); QTest.mouseClick(view, Qt.RightButton, Qt.NoModifier, QPoint(x, y)); QTest.qWait(700)
def away(): QTest.keyClick(view, Qt.Key_Escape); QTest.qWait(600)

for name, x, y in [("the middle", 300, 60), ("low", 300, 500), ("the right edge", 880, 60), ("the lower right corner", 905, 545), ("the left edge", 14, 300), ("the upper left corner", 12, 12)]:
    right(x, y); all_ = seen(); m = all_[0] if all_ else None
    say(f"{name}: one menu opens", len(all_) == 1, all_)
    if not m: continue
    side = min(abs(m["x"] - x), abs(m["x"] + m["w"] - x)) <= 1
    say(f"{name}: one of its sides is at the pointer", side, (x, m)); say(f"{name}: and so is its upper edge, or there is no room", abs(m["y"] - y) <= 1 or abs(m["y"] + m["h"] - 552) <= 1, (y, m))
    say(f"{name}: nothing is lit, and no submenu opens by itself", m["lit"] == -1, m)
    first = json.dumps(m); QTest.qWait(300); say(f"{name}: it does not jump", json.dumps(seen()[0]) == first, seen()); away()

right(300, 40); m = seen()[0]; row = lambda i: m["y"] + 5 + 24 * i + 12
move(m["x"] + 60, row(0), 30); move(m["x"] + 60, row(1), 500); all_ = seen()
say("a row under the pointer opens its submenu", len(all_) == 2 and all_[0]["lit"] == 1, all_)
if len(all_) == 2:
    s = all_[1]; say("its first row lies beside that row", abs(s["y"] - (m["y"] + 24)) <= 1 and abs(s["x"] - (m["x"] + m["w"] - 6)) <= 1, (m, s))
    a, b = (m["x"] + 60, row(1) + 6), (s["x"] + 20, s["y"] + s["h"] - 10)
    crossed = set()
    for i in range(1, 25): move(a[0] + (b[0] - a[0]) * i / 24, a[1] + (b[1] - a[1]) * i / 24, 15); crossed.add(len(seen()))
    QTest.qWait(200); all_ = seen(); say("on the slanting way to it, over other rows, it stays", crossed == {2} and len(all_) == 2 and all_[0]["lit"] == 1 and all_[1]["lit"] == 3, (crossed, all_))
    move(m["x"] + 60, row(1), 150); move(m["x"] + 60, row(2), 300); all_ = seen(); say("straight down to the next row it closes", len(all_) == 1 and all_[0]["lit"] == 2, all_)
    move(m["x"] + 60, row(1), 400); move(m["x"] + 75, row(1) + 11); move(m["x"] + 90, row(2) + 3, 700); all_ = seen(); say("who stops on the way has chosen the row that is there", len(all_) == 1 and all_[0]["lit"] == 2, all_)
away(); right(880, 60); m = seen()[0]; move(m["x"] + 60, row(0), 30); move(m["x"] + 60, row(1), 500); all_ = seen()
say("no room at the right: the submenu lies at the left", len(all_) == 2 and abs(all_[1]["x"] + all_[1]["w"] - 6 - m["x"]) <= 1, all_); away()
right(300, 40); QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(700, 300)); QTest.qWait(50); say("a click beside it closes it", seen() == [], seen()); QTest.qWait(500)
right(300, 40); right(600, 90); all_ = seen(); say("the other button beside it opens the menu there", len(all_) == 1 and all_[0]["x"] == 600, all_); m = all_[0] if all_ else m
move(m["x"] + 60, row(0), 60); QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(round(m["x"] + 60), round(row(0)))); QTest.qWait(600); say("a click on a row does it", scene.property("did") == "1" and seen() == [], (scene.property("did"), seen()))
for i in range(50): QTest.mouseClick(view, Qt.RightButton, Qt.NoModifier, QPoint(200 + i * 5, 40 + i * 3)); QTest.qWait(5)
QTest.qWait(300); n = len(seen()); away(); say("fifty quick openings leave one, and Escape none", n == 1 and seen() == [], (n, seen()))
say("nothing wrong is said", not told, told[:3])
print("Some tests failed." if failed else "All passed."); sys.exit(failed > 0)
