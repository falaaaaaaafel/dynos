#!/usr/bin/env python3
"""Mission Control as it is seen: nothing shows before every window has its picture, nothing moves before the panel has drawn them where the
windows are, fingers that were quicker are caught up with and not leapt after, nothing goes past its place, and at the end the panel goes
as a whole: no picture ever fades by itself, or what lies below would be seen through it. Needs PySide6: python3 tests/desktop/mission_test.py"""
import json, os, pathlib, shutil, sys, tempfile
os.environ["QT_QPA_PLATFORM"] = "offscreen"; os.environ["QT_QUICK_BACKEND"] = "software"
from PySide6.QtCore import QPoint, Qt, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest

root = pathlib.Path(__file__).resolve().parents[2]; failed = 0
stage = pathlib.Path(tempfile.mkdtemp(prefix="dynos-mission-"))
shutil.copytree(root / "profile/airootfs/usr/share/dynos/shell", stage / "shell")
(stage / "Scene.qml").write_text('''
import QtQuick
import "shell/look"
import "shell/mission"
Item {
    id: scene
    width: 1200; height: 800
    property bool taken: false            // the compositor has made its pictures
    property int ended: 0                 // the window whose app is no more
    property var log: []
    property var seen: []                 // every value on the way: [covering, revealed, amount, x of the first window, how much of the least solid one is there]
    Look { id: theme }
    MissionView {
        id: view
        width: 1200; height: 800
        look: theme
        bar: 50
        app: "a"
        windows: [["a", 40, 90, 600, 400, 1], ["b", 300, 200, 700, 500, 1], ["a", 90, 100, 500, 300, 2]].map((w, i) => ({ address: "0x" + i, app: w[0], depth: -i, title: w[0], x: w[1], y: w[2], w: w[3], h: w[4], desktop: w[5], active: !i, full: false, plate: false, source: "", handle: i + 1, edge: { side: 0, top: 0, bar: 0 } }))
        desktops: [{ id: 1, name: "Desktop 1" }, { id: 2, name: "Desktop 2" }]
        picture: Item { property var handle; readonly property bool hasContent: scene.taken && handle !== scene.ended }
        onFinished: scene.log = scene.log.concat(["finished"])
        onPicked: address => scene.log = scene.log.concat(["picked " + address])
        onCarriedTo: (address, id) => scene.log = scene.log.concat(["carried " + address + " " + id])
    }
    component Framed: WindowPicture { visible: false; look: theme; wide: 600; high: 400; width: 300; height: 200 }
    Framed { id: bare; edge: ({ side: 0, top: 0, bar: 0, row: 0 }) } Framed { id: barred; edge: ({ side: 10, top: 52, bar: 52, row: 0 }) } Framed { id: rowed; edge: ({ side: 8, top: 0, bar: 0, row: 52 }) }
    function cut() { return [bare.own, barred.own, rowed.own].join() }
    FrameAnimation { running: true; onTriggered: if (view.there) scene.seen.push([view.covering, view.revealed, view.amount, where("0x0").x, least()]) }
    function least() { let l = 1; for (const c of view.children) if (c.modelData && c.modelData.address) for (const p of [c, ...c.children]) if (p === c || p.loaded !== undefined) l = Math.min(l, p.opacity); return l }
    function laid() { view.laid() }
    Portrait { id: whole; restX: 41; restY: 90.4; sized: Qt.size(1160, 827) } Portrait { id: half; width: 300; height: 200; restX: 41; sized: Qt.size(1160, 827) } Portrait { id: plain; sized: Qt.size(1000, 667) }
    component Portrait: WindowPicture { property size sized; visible: false; look: theme; wide: 600; high: 400; width: 600; height: 400; dots: 5 / 3; handle: 1; picture: Item { property var handle; readonly property bool hasContent: true; readonly property size sourceSize: parent && parent.parent ? parent.parent.sized : Qt.size(0, 0) } }
    function portraits() { return JSON.stringify([whole, half, plain].map(p => [p.whole, (p.restX + p.laid.x) * p.dots, (p.restY + p.laid.y) * p.dots, p.laid.width * p.dots, p.laid.height * p.dots])) }
    function item(address) { for (const c of view.children) if (c.modelData && c.modelData.address === address) return c; return null }
    function where(address) { const c = item(address); return c ? Qt.rect(c.x, c.y, c.width, c.height) : Qt.rect(-1, -1, 0, 0) }
    function clear(address) { const c = item(address); return !c || !c.visible ? 0 : c.opacity }
    function get(name) { return view[name] } function set(name, to) { view[name] = to } function places() { return JSON.stringify(view.places) } function heard() { return log.join(", ") }
    function said() { const l = log; log = []; return l.join(", ") }
    function way() { const s = seen; seen = []; return JSON.stringify(s) }
    function hold(a) { view.hold(a) } function begin() { view.begin() } function open(v) { view.open(v) } function close(v) { view.close(v) }
}
''')
app = QGuiApplication(sys.argv[:1]); view = QQuickView(); view.setSource(QUrl.fromLocalFile(str(stage / "Scene.qml")))
if view.errors(): print("\n".join(e.toString() for e in view.errors())); sys.exit(1)
view.show(); scene = view.rootObject()


def say(what, right, seen=""):
    global failed
    print("OK    " if right else "FAILED", what, "" if right else f": {seen!r}", flush=True); failed += not right


def until(right, ms=3000):
    while not right() and ms > 0: QTest.qWait(10); ms -= 10
    return bool(right())


def at(a): r = scene.where(a); return [round(r.x()), round(r.y()), round(r.width()), round(r.height())]
def calm(): return until(lambda: scene.get("still")) and (QTest.qWait(40) or True)


home = [40, 90, 600, 400]
say("an app that reaches into the corners is cut, and one that draws its bar on the glass too", scene.cut() == "true,false,true", scene.cut())
scene.begin(); scene.hold(0.6); QTest.qWait(120)
say("without the pictures nothing shows", not scene.get("covering") and scene.said() == "", scene.get("covering"))
scene.setProperty("taken", True)
say("with them they cover the windows", until(lambda: scene.get("covering")))
QTest.qWait(80); scene.way()
say("but nothing moves before they were drawn where the windows are", at("0x0") == home and scene.get("amount") == 0, at("0x0"))
scene.laid(); until(lambda: scene.get("amount") > 0.599)
xs = [s[3] for s in json.loads(scene.way())]; steps = [abs(b - a) for a, b in zip(xs, xs[1:])]
say("then they catch up with the fingers without a leap", len(xs) > 4 and max(steps) < 0.5 * abs(xs[-1] - 40) and xs == sorted(xs, reverse=xs[-1] < xs[0]), xs)
goal = json.loads(scene.places())["0x0"]
scene.hold(0.9); QTest.qWait(60); scene.way(); scene.open(400.0); calm()
way = json.loads(scene.way())
say("let go with any speed, nothing goes past its place", max(s[2] for s in way) <= 1.0001 and at("0x0") == [round(goal[k]) for k in "xywh"], (max(s[2] for s in way), at("0x0"), goal))

scene.set("mode", "app"); say("for the windows of one app the others fade, they do not vanish", 0 < scene.clear("0x1") <= 1 and until(lambda: scene.clear("0x1") == 0), scene.clear("0x1"))
say("and those of the app stay", scene.clear("0x0") == 1)
scene.set("mode", "all"); until(lambda: scene.clear("0x1") == 1); calm()

scene.way(); scene.said(); scene.close(0.0)
say("back in their places, they go", until(lambda: not scene.get("there")) and scene.said() == "finished", scene.heard())
way = json.loads(scene.way())
say("from where the windows are", way[-1][0] and abs(way[-1][3] - home[0]) < 0.5, way[-3:])
say("and all of each picture was there until then", min(s[4] for s in way) == 1, [s[4] for s in way if s[4] < 1])

scene.setProperty("taken", True); scene.begin(); until(lambda: scene.get("covering")); scene.laid(); scene.hold(0.01); scene.hold(0.0); QTest.qWait(200)
say("fingers that rest at the beginning keep it open", scene.get("there") and scene.get("covering"))
scene.close(0.0)
say("and it goes with them", until(lambda: not scene.get("there")))
scene.said(); scene.setProperty("taken", False); scene.begin(); QTest.qWait(500)
say("a picture that never comes is not waited for", scene.get("covering"))
scene.close(0.0); say("nor is a panel that never draws", until(lambda: not scene.get("there")))

scene.said(); scene.setProperty("taken", True); scene.open(0.0); until(lambda: scene.get("covering")); scene.laid()
say("a key opens it the same way", until(lambda: scene.get("amount") == 1)); calm()
x, y, w, h = at("0x0"); QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(x + w // 2, y + h // 2)); QTest.qWait(30)
say("a click on a window takes it and closes", "picked 0x0" in scene.said() and not scene.get("shown"))
until(lambda: not scene.get("there"))
scene.open(0.0); until(lambda: scene.get("covering")); scene.laid(); until(lambda: scene.get("amount") == 1); calm(); before = json.loads(scene.places())
scene.setProperty("ended", 2); QTest.qWait(30); after = json.loads(scene.places())
say("an app that ends leaves no empty box, and the others take its room", scene.clear("0x1") == 0 and scene.clear("0x0") == 1 and "0x1" in before and "0x1" not in after, (before, after))
scene.setProperty("ended", 0); scene.close(0.0); until(lambda: not scene.get("there")); scene.open(0.0); QTest.qWait(60)
say("and the next time nothing of that is left", scene.clear("0x1") == 1); scene.close(0.0)
seen = json.loads(scene.portraits())
say("a portrait lies on whole pixels where its window is, each of them one of the screen", seen[0][0] and all(abs(a - b) < 1e-6 for a, b in zip(seen[0][1:], [round(41 * 5 / 3) - 80, round(90.4 * 5 / 3) - 80, 1160, 827])), seen[0])
say("and gets smaller with it", seen[1][0] and abs(seen[1][3] - 580) < 1e-6, seen[1])
say("what an app draws alone is none", not seen[2][0], seen[2])
shutil.rmtree(stage, ignore_errors=True)
print("All passed." if not failed else f"{failed} failed."); sys.exit(1 if failed else 0)
