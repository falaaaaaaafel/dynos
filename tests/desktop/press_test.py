#!/usr/bin/env python3
"""What an app asks comes out of the pointer that was pressed, and out of its own middle after a key (kit/Press.qml, kit/MorphPane.qml).
Whoever is pressed still gets the press. Needs PySide6."""
import os, pathlib, shutil, sys, tempfile
os.environ["QT_QPA_PLATFORM"] = "offscreen"; os.environ.pop("QT_QPA_GENERIC_PLUGINS", None)
from PySide6.QtCore import QPoint, Qt, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest

root = pathlib.Path(__file__).resolve().parents[2]; stage = pathlib.Path(tempfile.mkdtemp(prefix="dynos-hand-")); failed = 0
(stage / "shell").symlink_to(root / "profile/airootfs/usr/share/dynos/shell"); (stage / "apps").mkdir()
for app in ("prism", "quantum", "vault"): (stage / "apps" / app).symlink_to(root / f"packages/apps/{app}/qml")
(stage / "Scene.qml").write_text('''
import QtQuick
import "shell/look"
import "apps/prism" as Prism
import "apps/quantum" as Quantum
import "apps/vault" as Vault
Item {
    id: room
    width: 800; height: 600
    property int presses: 0
    property var pane: null
    property string now: ""
    readonly property var all: ({ vault: vault, prism: prism, quantum: quantum, find: find })
    function focusPane() { }
    function show(name) { all[name].open = true }
    function hide() { for (const n in all) all[n].open = false }
    // Where the circle was born, in the window
    function born(name) { const s = all[name], p = s.morph ? s : Array.from(s.children).find(c => c.morph), m = p.mapToItem(room, p.from.x, p.from.y); return [Math.round(m.x), Math.round(m.y), Math.round(p.x + p.width / 2), Math.round(p.y + p.height / 2)].join(" ") }
    Look { id: theme; dark: true; solid: true }
    MouseArea { anchors.fill: parent; onPressed: { room.presses++; if (room.now) room.show(room.now) } }
    Vault.Sheet { id: vault; look: theme; title: "One"; buttons: [{ id: "a", label: "Yes" }] }
    Prism.Sheet { id: prism; look: theme; title: "Two"; buttons: [{ id: "a", label: "Yes" }] }
    Quantum.Sheet { id: quantum; room: room; look: theme }
    Quantum.FindBar { id: find; room: room; look: theme; x: 300; y: 40 }
}''')
app = QGuiApplication(sys.argv[:1]); view = QQuickView(); wrong = []
view.engine().warnings.connect(lambda all: wrong.extend(w.toString() for w in all))
view.setSource(QUrl.fromLocalFile(str(stage / "Scene.qml"))); view.show(); scene = view.rootObject()
if scene is None: print("FAILED", [e.toString() for e in view.errors()]); sys.exit(1)

def ok(what, good, seen=""):
    global failed
    failed += not good
    print("OK    " if good else "FAILED", what, "" if good else seen)

for name in ("vault", "prism", "quantum", "find"):
    scene.setProperty("now", name); before = scene.property("presses")
    QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(90, 510)); QTest.qWait(60)
    seen = scene.born(name).split()
    ok(f"{name}: out of the pointer", seen[:2] == ["90", "510"], seen)
    ok(f"{name}: what was pressed got the press", scene.property("presses") == before + 1)
    scene.setProperty("now", ""); scene.hide(); QTest.qWait(900)
    scene.show(name); QTest.qWait(60); seen = scene.born(name).split()
    ok(f"{name}: after a key out of its middle", abs(int(seen[0]) - int(seen[2])) < 2 and abs(int(seen[1]) - int(seen[3])) < 2, seen)
    scene.hide(); QTest.qWait(500)
ok("no warnings", not wrong, wrong[:3]); shutil.rmtree(stage)
print("Some tests failed." if failed else "All passed."); sys.exit(failed > 0)
