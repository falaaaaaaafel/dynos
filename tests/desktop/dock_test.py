#!/usr/bin/env python3
"""The Dock under a hand: an icon that is let go of far from it comes back when its app is still open, a click while it falls does
what it says, news that changes nothing in the Dock does not wake it, and at every edge of the screen its menus, the windows that
fly into it and an icon that is carried are where the Dock is. Needs PySide6: python3 tests/desktop/dock_test.py"""
import json, os, pathlib, re, shutil, sys, tempfile
os.environ["QT_QPA_PLATFORM"] = "offscreen"; os.environ["QT_QUICK_BACKEND"] = "software"
from PySide6.QtCore import QPoint, QPointF, Qt, QUrl
from PySide6.QtGui import QGuiApplication, QWheelEvent
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest

root = pathlib.Path(__file__).resolve().parents[2]; failed = 0
stage = pathlib.Path(tempfile.mkdtemp(prefix="dynos-dock-"))
shutil.copytree(root / "profile/airootfs/usr/share/dynos/shell", stage / "shell", ignore=shutil.ignore_patterns("dynoshell"))
plate = stage / "shell/dynoshell/components/theme"; plate.mkdir(parents=True)
(plate / "SmoothRectangle.qml").write_text("import QtQuick\nRectangle { property real smoothness; property color endColor; property real glass; property var shade }\n")
# panels/Dock.qml as it is, but for what only a compositor has: panels are items here, and layers there are none.
stub = stage / "stubs/Quickshell"; stub.mkdir(parents=True)
(stub / "qmldir").write_text("module Quickshell\nsingleton Quickshell 1.0 Quickshell.qml\nsingleton ExclusionMode 1.0 ExclusionMode.qml\nPanelWindow 1.0 PanelWindow.qml\nRegion 1.0 Region.qml\nScope 1.0 Scope.qml\n")
(stub / "Quickshell.qml").write_text("pragma Singleton\nimport QtQuick\nQtObject { function execDetached(what) {} function iconPath(name, other) { return '' } function env(name) { return '/tmp' } }\n")
(stub / "ExclusionMode.qml").write_text("pragma Singleton\nimport QtQuick\nQtObject { readonly property int normal: 0 }\n")
(stub / "Scope.qml").write_text("import QtQuick\nItem { anchors.fill: parent }\n")
(stub / "Region.qml").write_text("import QtQuick\nQtObject { default property list<QtObject> parts; property var item; property real x; property real y; property real width; property real height }\n")
(stub / "Io").mkdir(); (stub / "Io/qmldir").write_text("module Quickshell.Io\nProcess 1.0 Process.qml\nStdioCollector 1.0 StdioCollector.qml\n"); (stub / "Io/StdioCollector.qml").write_text("import QtQuick\nQtObject { property string text }\n"); (stub / "Io/Process.qml").write_text("import QtQuick\nItem { property var command; property var stdout; property bool running; signal exited(int code) }\n")
(stub / "PanelWindow.qml").write_text("""import QtQuick
Item {
    property var screen; property color color; property int exclusiveZone; property int exclusionMode; property var mask
    component Edges: QtObject { property bool left; property bool right; property bool top; property bool bottom }
    readonly property Edges at: Edges {}
    width: at.left && at.right ? parent.width : implicitWidth
    height: at.top && at.bottom ? parent.height : implicitHeight
    x: at.right && !at.left ? parent.width - width : 0
    y: at.bottom && !at.top ? parent.height - height : 0
}
""")
f = stage / "shell/panels/Dock.qml"; text = f.read_text()
text = re.sub(r"^.*(WlrLayershell|BackgroundEffect|exclusionMode|Quickshell\.Wayland|ScreencopyView)\b.*\n", "", text, flags=re.M); text = re.sub(r"^        anchors \{", "        at {", text, flags=re.M)
f.write_text(re.sub(r"^    Stack \{.*$", "    Item { id: stack; property var from; property bool there: false; function toggle(tile) { from = tile } function openFolder() {} }", text, flags=re.M))
(stage / "shell/panels/Previews.qml").write_text("import QtQuick\nItem { property var desk; property bool blocked; property var iconAt; property real clear; property bool open; property bool near; signal wantedAll(string id); function point(id) {} function close() {} }\n")
(stage / "shell/panels/AppVolume.qml").write_text("import QtQuick\nItem { signal said(string id, string text); function turn(app, steps) {} }\n")
(stage / "Scene.qml").write_text('''
import QtQuick
import "shell/dock"
import "shell/look"
import "shell/panels"
Item {
    id: scene
    width: 1200; height: 700
    property var log: []
    property list<string> pinned: ["a", "b", "c"]  // as in Settings.qml
    property var running: ["b", "x"]
    property string title: "one"
    property list<string> folders: []
    function app(id) { return { id: id, kind: "app", name: id, source: "", plate: false, running: running.includes(id), windows: id === "x" ? 2 : 1, front: id === "b", starting: false, progress: -1, badge: "" } }
    readonly property var things: [...pinned].map(app).concat(running.filter(id => !pinned.includes(id)).map(app), [{ id: "line2", kind: "line" }]).concat(folders.map(id => ({ id: id, kind: "stack", own: true, name: id, source: "", plate: false, progress: -1, badge: "" })), [{ id: "trash", kind: "trash", name: "Trash", source: "", plate: false, progress: -1, badge: "" }])
    function heard() { const l = log; log = []; return JSON.stringify(l) }
    function spot(id) { const t = dock.tileOf(id); return JSON.stringify(t ? [t.x + t.width / 2, t.y + t.height / 2, t.width] : null) }
    function shows(id) { const t = dock.tileOf(id); return t && t.info.name || "" }
    function busy() { return dock.busy }
    function news(same) { fresh = same ? things.map(t => Object.assign({}, t)) : null }
    property var fresh: null
    Look { id: theme }
    DockView {
        id: dock
        width: 1200; height: 300; y: 400
        look: theme
        items: scene.fresh || scene.things
        onChosen: id => scene.log = scene.log.concat(["chosen " + id])
        onTakenOut: id => { scene.log = scene.log.concat(["out " + id]); scene.pinned = scene.pinned.filter(p => p !== id) }
        onOrdered: ids => scene.log = scene.log.concat(["ordered"].concat(scene.folders.length ? [ids.filter(id => scene.folders.includes(id)).join("")] : []))
        onFilesDropped: (id, urls) => scene.log = scene.log.concat(["dropped " + id])
        onSprung: id => scene.log = scene.log.concat(["sprung " + id])
        onTurned: (id, steps) => { scene.log = scene.log.concat(["turned " + id + " " + steps]); dock.word = { id: id, text: "55%" } }
    }
    function carry(id) { const t = dock.tileOf(id); dock.fileOver(t.x + t.width / 2) }
    function wheel(on) { dock.wheels = on }
    function label() { const l = dock.children.find(c => c.told !== undefined); return l.visible ? l.name + "|" + (l.told || "") : "" }
    function hush(on) { dock.hushed = on }
    function carryAway() { dock.fileGone() }
    function marks() { return JSON.stringify(dock.children.filter(c => c.many !== undefined && c.visible).map(c => [c.key, c.many, Math.round(c.width)])) }
    // The whole Dock, on a screen of its own.
    property string told: ""
    property var hung: null
    Item {
        id: desk
        width: 1200; height: 700; visible: false
        property var screen: ({ x: 0, y: 0, width: 1200, height: 700, name: "one" })
        property var look: theme
        property var settings: ({ home: "/home", kept: kept })
        property var compositor: Item { property var minimized: []; property var windows: [{ address: "0x7", class: "a", title: "" }]; property string active: ""; signal said(string what, string about); function measure() {} function tell(what) { scene.told = what } }
        property var apps: Item { property var dock: [scene.app("a"), { id: "downloads", kind: "stack", name: "", source: "", plate: false, progress: -1, badge: "" }]; property var running: []; function entryOf() { return null } function placeOf(id) { return id } function idOf(w) { return w.class } function windowsOf() { return [] } function nameOf(id) { return id } }
        property var menus: Item { property string owner: ""; property var screen; function show(who, what, at) { scene.hung = at } }
        property var act: ({}); property var lying: ({ files: [] }); property var mission: ({ leave: () => {} })
        Item { id: kept; property string dockEdge: "bottom"; property real dockMagnified: 1.55; property real dockSize: 52; property bool dockHides: false; property bool dockRecents: true; property bool dockDims: false; property bool dockClickMinimizes: true; property bool dockWheel: true; property bool dockPreviews: true; property string minimizeEffect: "genie"; property bool minimizeIntoApp: true; property var pinned: ["a"] }
        Dock { id: whole; desk: desk }
    }
    function lie(edge) { kept.dockEdge = edge }
    function quiet(stack, owner) { whole.stack.there = stack; desk.menus.owner = owner; return whole.view.hushed }
    // Where the tile of the Downloads really is on the screen, and where the menu, the stack and a window that flies in would go.
    function places() {
        const t = whole.view.tileOf("downloads"), real = t.mapToItem(desk, 0, 0), sky = whole.view.mapToItem(desk, whole.view.skyAt.x, whole.view.skyAt.y)
        whole.menu("downloads", Qt.rect(t.x, t.y, t.width, t.height), Qt.point(t.x + 5, t.y + 9)); whole.toggleStack(); whole.tellPlaces()
        const fly = told.replace(/^places default /, "").split(";")[0].split(" ").map(Number)
        const app = whole.view.tileOf("a"), own = app.mapToItem(desk, 0, 0), into = told.replace(/^places /, "").split(";").map(p => p.trim().split(" ")).find(p => p[0] === "0x7")
        return JSON.stringify({ app: [own.x, own.y].map(Math.round), into: into ? into.slice(1, 3).map(Number) : null, real: [real.x, real.y].map(Math.round), menu: Math.round(hung.x - t.width / 2), hand: [hung.hand.x - 5, hung.hand.y - 9].map(Math.round), stack: [whole.stack.from.x, whole.stack.from.y].map(Math.round), fly: fly.slice(0, 2), sky: [sky.x, sky.y].map(Math.round) })
    }
}
''')
app = QGuiApplication(sys.argv[:1]); view = QQuickView(); told = []
view.engine().addImportPath(str(stage / "stubs")); view.engine().warnings.connect(lambda all: told.extend(w.toString() for w in all))
view.setSource(QUrl.fromLocalFile(str(stage / "Scene.qml"))); scene = view.rootObject()
if scene is None: print("FAILED", [e.toString() for e in view.errors()]); sys.exit(1)
view.show(); QTest.qWait(900)
def say(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
def spot(id): p = json.loads(scene.spot(id)); return p and QPoint(int(p[0]), int(p[1]) + 400)
def heard(): return json.loads(scene.heard())
def out(id):                              # it has fallen from the screen
    for _ in range(200):
        QTest.qWait(30)
        if "out " + id in heard(): return True
    return False
def throw(id):
    p = spot(id); QTest.mousePress(view, Qt.LeftButton, Qt.NoModifier, p)
    for i in range(1, 9): QTest.mouseMove(view, p - QPoint(0, 40 * i)); QTest.qWait(16)
    QTest.mouseRelease(view, Qt.LeftButton, Qt.NoModifier, p - QPoint(0, 320))
def rest():
    for _ in range(200):
        QTest.qWait(30)
        if not scene.busy(): return True
    return False

say("the Dock comes to rest", rest())
scene.news(True); say("news that changes nothing does not wake it", not scene.busy()); scene.news(False); rest()
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, spot("a")); say("a click chooses", heard() == ["chosen a"])
say("marks below what is open, a longer one below what is in front", json.loads(scene.marks()) == [["b", 1, 16], ["x", 2, 11]], scene.marks())
def turn(p, notches): app.sendEvent(view, QWheelEvent(QPointF(p), QPointF(view.mapToGlobal(p)), QPoint(), QPoint(0, 120 * notches), Qt.NoButton, Qt.NoModifier, Qt.NoScrollPhase, False)); QTest.qWait(30)
p = spot("x"); QTest.mouseMove(view, p); QTest.qWait(60); turn(p, 1); say("the wheel does nothing until somebody listens", heard() == [])
scene.wheel(True); turn(p, 1); turn(p, -2); seen = heard(); say("the wheel over an open app is told, in notches", seen == ["turned x 1", "turned x -2"], seen)
say("its label says how loud", scene.label() == "x|55%", scene.label()); scene.hush(True); say("even where something else says the name", scene.label() == "x|55%", scene.label())
QTest.qWait(1600); say("and then it is quiet", scene.label() == "", scene.label()); scene.hush(False); say("or says what the app does", scene.label() == "x|", scene.label())
QTest.mouseMove(view, spot("a")); QTest.qWait(60); turn(spot("a"), 1); say("one that is not open has no volume", heard() == []); scene.wheel(False); rest()
scene.carry("x"); QTest.qWait(450); early = heard(); QTest.qWait(300); seen = heard(); say("a file that is held over an open app brings it to the front, after a moment", early == [] and seen == ["sprung x"], (early, seen))
scene.carry("a"); QTest.qWait(750); seen = heard(); say("not over one that is closed", seen == [], seen); scene.carry("x"); QTest.qWait(200); scene.carryAway(); QTest.qWait(600); seen = heard(); say("nor when it was only carried past", seen == [], seen); rest()
throw("c"); fell = out("c"); say("an app that is thrown out is gone", fell and rest() and spot("c") is None, scene.spot("c"))
throw("x"); out("x"); rest(); say("one that is still open comes back", spot("x") is not None)
throw("b"); QTest.qWait(60); QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, spot("a")); seen = heard(); say("a click while one falls chooses", seen == ["chosen a"], seen)
say("and the one that fell is out", out("b"))
p = spot("x"); QTest.mousePress(view, Qt.LeftButton, Qt.NoModifier, p)
for i in range(1, 6): QTest.mouseMove(view, p - QPoint(8 * i, 0)); QTest.qWait(16)
scene.setProperty("running", ["b"]); QTest.qWait(900); QTest.mouseMove(view, p - QPoint(30, 0)); QTest.mouseRelease(view, Qt.LeftButton, Qt.NoModifier, p - QPoint(30, 0)); heard()
say("an app may end while its icon is carried: the Dock rests", rest()); QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, spot("a")); seen = heard(); say("and hears clicks", seen == ["chosen a"], seen)
# A window that was put away comes back: its tile goes out where it stands, as it looked.
scene.setProperty("running", ["b", "y", "z"]); QTest.qWait(300); rest(); was = json.loads(scene.spot("y")); scene.setProperty("running", ["b", "z"]); way = []
for _ in range(60):
    now, after = json.loads(scene.spot("y")), json.loads(scene.spot("z"))
    if not now: break
    way.append((now[0], after[0], now[2], scene.shows("y"))); QTest.qWait(8)
say("a tile that leaves shrinks where it stands, before the next one", len(way) > 3 and all(n < z and abs(n - was[0]) < was[2] for n, z, _, _ in way), way)
say("and keeps its picture until it is gone", all(name == "y" for *_, name in way), way); rest()
scene.setProperty("folders", ["F", "G", "H"]); QTest.qWait(200); rest(); heard()
scene.carry("line2"); say("a folder over the separator can stay in the Dock", scene.label() == "Add to Dock|", scene.label()); scene.carryAway(); say("and the words go with it", not scene.label().startswith("Add"), scene.label())
def pull(id, to):
    p, q = spot(id), spot(to); QTest.mouseMove(view, p); QTest.mousePress(view, Qt.LeftButton, Qt.NoModifier, p)
    for i in range(1, 13): QTest.mouseMove(view, p + QPoint((q.x() - p.x()) * i // 12, 0)); QTest.qWait(16)
    QTest.mouseRelease(view, Qt.LeftButton, Qt.NoModifier, q); QTest.qWait(50); return heard()
seen = pull("F", "G"); say("own folders change places", seen[:1] == ["ordered"] and seen[-1] != "FGH", seen); rest()
seen = pull("G", "a"); rest(); say("but never go among the apps", seen[:1] == ["ordered"] and sorted(seen[-1]) == ["F", "G", "H"] and spot("a").x() < spot("line2").x() < min(spot(f).x() for f in "FGH"), seen); rest()
for edge in ("bottom", "left", "right"):
    scene.lie(edge); QTest.qWait(1500); p = json.loads(scene.places())
    say(f"at the {edge}: menu, stack, windows and a carried icon are where the Dock is", p["menu"] == p["real"][0] and p["hand"] == p["real"] and p["stack"] == p["real"] and p["fly"] == p["real"] and p["sky"] == [0, 0], p)
    say(f"at the {edge}: a window that is put away goes into the icon of its app", p["into"] == p["app"], p)
say("no name over what an icon has opened: its stack or its menu", [scene.quiet(False, ""), scene.quiet(True, ""), scene.quiet(False, "dock"), scene.quiet(False, "desktop")] == [False, True, True, False])
for line in told: print("FAILED", line); failed += 1
shutil.rmtree(stage, ignore_errors=True)
print("All passed." if not failed else f"{failed} failed."); sys.stdout.flush(); os._exit(bool(failed))
