#!/usr/bin/env python3
"""The files on the desktop under a hand: clicks, a frame around several, double clicks, menus, new names and keys do what
they do on a Mac. Needs PySide6: python3 tests/desktop/ground_hand_test.py"""
import json, os, pathlib, shutil, sys, tempfile
os.environ["QT_QPA_PLATFORM"] = "offscreen"; os.environ["QT_QUICK_BACKEND"] = "software"
from PySide6.QtCore import QObject, QPoint, Qt, QTimer, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest

root = pathlib.Path(__file__).resolve().parents[2]; failed = 0
stage = pathlib.Path(tempfile.mkdtemp(prefix="dynos-ground-"))
shutil.copytree(root / "profile/airootfs/usr/share/dynos/shell", stage / "shell", ignore=shutil.ignore_patterns("dynoshell"))
shutil.copy(root / "profile/airootfs/usr/share/backgrounds/dynos/newton-prism-light.jpg", stage / "light.jpg")
(stage / "Scene.qml").write_text('''
import QtQuick
import "shell/dock/Stack.js" as Stack
import "shell/ground"
import "shell/ground/Ground.js" as Ground
import "shell/look"
Item {
    id: scene
    width: 1000; height: 700
    property var kept: ({})
    property var log: []
    property var names: ["a.txt", "b.txt", "c.txt", "Folder"]
    function say(what, more) { log = log.concat([what + " " + more]) }
    function heard() { const l = log; log = []; return JSON.stringify(l) }
    function seen() { return JSON.stringify({ chosen: view.chosen, naming: view.naming, at: view.at, kept: kept, focus: view.activeFocus }) }
    function spot(name) { const p = Ground.at(view.grid, view.places[name]); return JSON.stringify([p.x, p.y]) }
    function carry(name, dx, dy, urls) { view.carriedFrom = Qt.point(0, 0); const p = Ground.at(view.grid, view.places[name]); view.carriedFrom = Qt.point(p.x + 50, p.y + 40); view.carrying = !urls; view.drop(p.x + 50 + dx, p.y + 40 + dy, urls || []); view.carrying = false }
    function rename(name) { view.rename(name) }
    property int times: 0
    Connections { target: view; function onCarryingChanged() { if (view.carrying) times++ } }
    function hold(on) { view.carrying = on }
    function lie() { return view.children.filter(c => c.cell !== undefined && c.file !== undefined).map(c => c.name).sort().join() }
    function carriedTimes() { return times }
    function dark(x, y) { return view.dark(x, y, 80, 28) }
    function bodies() { let n = 0; const look = o => { if (o.moving === true && o.goal !== undefined) ++n; for (const c of o.data || []) look(c) }; look(view); return n }
    Look { id: theme; dark: false }
    GroundView {
        id: view
        anchors.fill: parent
        look: theme; ready: true; focus: true
        wallpaper: Qt.resolvedUrl("light.jpg")
        area: Qt.rect(12, 60, 976, 560)
        files: Stack.sorted(scene.names.map((n, i) => Stack.fileOf(n, "file:///d/" + n, "/d/" + n, !n.includes("."), 1000 - i)), "name")
        kept: scene.kept
        onPlaced: now => scene.kept = now
        onCarried: now => { scene.kept = now; scene.say("carried", "") }
        onOpened: some => scene.say("open", some.map(f => f.name).join())
        onMenuWanted: some => scene.say("menu", some.map(f => f.name).join())
        onWanted: (what, some) => scene.say(what, some.map(f => f.name).join())
        onRenamed: (file, name) => scene.say("rename", file.name + ">" + name)
        onDropped: (urls, into) => scene.say("drop", urls.join() + ">" + into)
        onEmptied: scene.say("beside", "")
    }
}
''')
app = QGuiApplication(sys.argv[:1]); view = QQuickView(); told = []
view.engine().warnings.connect(lambda all: told.extend(w.toString() for w in all)); view.setSource(QUrl.fromLocalFile(str(stage / "Scene.qml"))); scene = view.rootObject()
if scene is None: print("FAILED", [e.toString() for e in view.errors()]); sys.exit(1)
view.show(); view.requestActivate(); QTest.qWait(700)
state = lambda: json.loads(scene.seen())
def heard(): return json.loads(scene.heard())
def at(name, x=52, y=40): p = json.loads(scene.spot(name)); return QPoint(int(p[0] + x), int(p[1] + y))
def say(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
L, R, NO, CMD, SHIFT = Qt.LeftButton, Qt.RightButton, Qt.NoModifier, Qt.ControlModifier, Qt.ShiftModifier
def click(p, button=L, mods=NO): QTest.mouseClick(view, button, mods, p); QTest.qWait(20)
def key(k, mods=NO): QTest.keyClick(view, k, mods); QTest.qWait(20)
def write(text):
    for c in text: QTest.keyClick(view, c)
pause = lambda: QTest.qWait(app.styleHints().mouseDoubleClickInterval() + 250)

say("every file has a place, and it is written down", len(state()["kept"]) == 4, state())
for _ in range(200):                      # the wallpaper is large, and this computer may be busy
    if scene.dark(300, 300): break
    QTest.qWait(50)
say("on a light wallpaper the names are dark", scene.dark(300, 300) is True)
click(at("a.txt")); say("a click chooses one, and the keyboard is here", state()["chosen"] == ["a.txt"] and state()["focus"], state())
click(at("b.txt"), mods=CMD); click(at("c.txt"), mods=SHIFT); say("with Command or Shift another one", state()["chosen"] == ["a.txt", "b.txt", "c.txt"], state())
click(at("b.txt"), mods=CMD); say("and Command takes it out again", state()["chosen"] == ["a.txt", "c.txt"], state())
click(at("c.txt")); say("a click on one of several leaves only that", state()["chosen"] == ["c.txt"], state())
heard(); click(QPoint(300, 400)); say("a click beside them chooses nothing", state()["chosen"] == [] and heard() == ["beside "], state()); pause()

p, q = at("a.txt", -20, -10), at("b.txt", 60, 60)
QTest.mousePress(view, L, NO, p)
for i in range(1, 11): QTest.mouseMove(view, p + (q - p) * i / 10); QTest.qWait(8)
say("a frame chooses what it touches, while it grows", sorted(state()["chosen"]) == ["a.txt", "b.txt"], state()); QTest.mouseRelease(view, L, NO, q); QTest.qWait(20)
say("and lets go of it where it ends", sorted(state()["chosen"]) == ["a.txt", "b.txt"] and heard() == [], state()); pause()

click(at("b.txt"), R); say("the other button on one of them: the menu is for all", heard() == ["menu a.txt,b.txt"], state())
click(at("Folder"), R); say("on another: only for that one", heard() == ["menu Folder"] and state()["chosen"] == ["Folder"], state())
click(QPoint(300, 400), R); say("beside them: the desktop's own", heard() == ["menu "] and state()["chosen"] == [], state()); pause()
QTest.mouseClick(view, L, NO, at("a.txt")); QTest.mouseDClick(view, L, NO, at("a.txt")); QTest.qWait(30); say("a double click opens", heard() == ["open a.txt"], ""); pause()
say("and is not taken for a new name", state()["naming"] == "", state())

click(QPoint(300, 400)); pause(); click(at("a.txt", y=84)); pause(); say("one click on a name only chooses", state()["naming"] == "", state())
click(at("a.txt", y=84)); pause(); say("a second one, later, changes it", state()["naming"] == "a.txt", state())
write("letter"); key(Qt.Key_Return); say("all but the ending is typed over", heard()[-1:] == ["rename a.txt>letter.txt"] and state()["naming"] == "" and state()["focus"], state())
click(at("b.txt")); key(Qt.Key_Return); say("Return changes a name too", state()["naming"] == "b.txt", state())
write("x"); key(Qt.Key_Escape); say("Escape leaves it as it was", state()["naming"] == "" and not [h for h in heard() if h.startswith("rename")], state())
scene.rename("c.txt"); QTest.qWait(30); write("one two"); key(Qt.Key_Backspace, Qt.AltModifier); write("x"); key(Qt.Key_Return); h = heard()[-1:]; say("Option and Backspace take a word", h == ["rename c.txt>one x.txt"], h)
scene.rename("c.txt"); QTest.qWait(30); write("one two"); key(Qt.Key_Backspace, CMD); write("y"); key(Qt.Key_Return); h = heard()[-1:]; say("Command and Backspace the line", h == ["rename c.txt>y.txt"], h)
scene.rename("c.txt"); QTest.qWait(30); write("a/b"); key(Qt.Key_Return); say("a name that cannot be is not given", not [h for h in heard() if h.startswith("rename")], "")
scene.rename("c.txt"); QTest.qWait(30); write("new"); click(QPoint(300, 400)); say("a click beside it means yes", [h for h in heard() if h.startswith("rename")] == ["rename c.txt>new.txt"], "")

click(at("a.txt")); heard()
for k, mods, what in ((Qt.Key_O, CMD, "open a.txt"), (Qt.Key_Down, CMD, "open a.txt"), (Qt.Key_C, CMD, "copy a.txt"), (Qt.Key_V, CMD, "paste "), (Qt.Key_Z, CMD, "undo "), (Qt.Key_Z, CMD | SHIFT, "redo "), (Qt.Key_D, CMD, "duplicate a.txt"), (Qt.Key_I, CMD, "info a.txt"), (Qt.Key_N, CMD | SHIFT, "folder "), (Qt.Key_Backspace, CMD, "trash a.txt"), (Qt.Key_Space, NO, "look a.txt")):
    key(k, mods); h = heard(); say(f"key: {what}", h == [what], h)
key(Qt.Key_Backspace); key(Qt.Key_Delete); say("a key alone throws nothing away", heard() == [], "")
key(Qt.Key_Down); say("the arrows go on to the next", state()["chosen"] == ["b.txt"], state()); key(Qt.Key_Down, SHIFT); say("and with Shift take it in", state()["chosen"] == ["b.txt", "c.txt"], state())
key(Qt.Key_A, CMD); say("Command A chooses all", len(state()["chosen"]) == 4, state()); key(Qt.Key_Escape); say("Escape none", state()["chosen"] == [], state())
write("fo"); say("typing goes to a name", state()["chosen"] == ["Folder"], state())

was = state()["kept"]; click(at("a.txt")); scene.carry("a.txt", -420, 115, 0); now = state()["kept"]
say("carried: it lies there, and the others where they were", now["a.txt"] == {"c": was["a.txt"]["c"] + 4, "r": was["a.txt"]["r"] + 1} and all(now[n] == was[n] for n in ("b.txt", "c.txt", "Folder")), str(now)); heard()
b, f = json.loads(scene.spot("b.txt")), json.loads(scene.spot("Folder")); scene.carry("b.txt", f[0] - b[0], f[1] - b[1], ["file:///x/y.pdf"]); say("dropped on a folder: into it", heard() == ["drop file:///x/y.pdf>/d/Folder"], "")
scene.carry("b.txt", -500, 200, ["file:///x/y.pdf"]); say("dropped beside: onto the desktop", heard() == ["drop file:///x/y.pdf>"], "")
# The end of a drag is told to the file it began with: without it the next file from another window would not be copied.
scene.hold(True); scene.setProperty("names", ["a.txt", "b.txt", "Folder"]); QTest.qWait(60); stays = scene.lie(); scene.hold(False); QTest.qWait(60)
say("a file that goes while it is carried stays until it is let go", "c.txt" in stays and "c.txt" not in scene.lie(), [stays, scene.lie()])
scene.setProperty("names", ["a.txt", "b.txt", "c.txt", "Folder"]); QTest.qWait(400); heard()
# A real drag begins after a few pixels. The screen of this test ends it at once, so where it lands is for the virtual machine.
click(QPoint(300, 400)); pause(); p = at("c.txt"); steps = [p + QPoint(-20 * i, 6 * i) for i in range(1, 8)]
def on():
    if steps: QTest.mouseMove(view, steps.pop(0)); QTimer.singleShot(20, on)
    else: QTest.mouseRelease(view, L, NO, p + QPoint(-140, 42))
QTest.mousePress(view, L, NO, p); QTimer.singleShot(20, on); QTest.qWait(900)
say("held and moved: it is carried", scene.carriedTimes() > 0)
QTest.qWait(1500); say("then nothing moves any more", sum(o.metaObject().className().startswith("QQuickFrameAnimation") and o.property("running") for o in scene.findChildren(QObject)) == 0)
say("nothing was complained about", not told, told[:3])
shutil.rmtree(stage); print(f"{failed} failed." if failed else "All passed."); sys.stdout.flush(); os._exit(failed > 0)
