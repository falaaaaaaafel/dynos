#!/usr/bin/env python3
"""The panels of the desktop with a stand-in for Quickshell: a closed Mission Control keeps no pictures, Force Quit ends the app that
was chosen and no other, the question before a restart keeps its tick, Return closes a sheet that only tells something, menus leave nothing behind, a window that says no
name can be taken out of the Dock again, and a file's menu lists the apps for that file, also when another was asked about just before. Needs PySide6: python3 tests/desktop/panels_test.py"""
import json, os, pathlib, re, shutil, sys, tempfile
os.environ["QT_QPA_PLATFORM"] = "offscreen"; os.environ["QT_QUICK_BACKEND"] = "software"
from PySide6.QtCore import QPoint, Qt, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest

root = pathlib.Path(__file__).resolve().parents[2]; failed = 0
stage = pathlib.Path(tempfile.mkdtemp(prefix="dynos-panels-"))
shutil.copytree(root / "profile/airootfs/usr/share/dynos/shell", stage / "shell")
shutil.copy(root / "profile/airootfs/usr/share/backgrounds/dynos/newton-prism-light.jpg", stage / "light.jpg")
for name, text in {
    "stubs/Quickshell/qmldir": "module Quickshell\nsingleton Quickshell 1.0 Quickshell.qml\nPanelWindow 1.0 PanelWindow.qml\nScope 1.0 Scope.qml\nRegion 1.0 Region.qml\nIntersection 1.0 Intersection.qml\n",
    "stubs/Quickshell/Region.qml": "import QtQuick\nQtObject { default property list<QtObject> regions; property int intersection; property Item item; property real x; property real y; property real width; property real height }\n",
    "stubs/Quickshell/Intersection.qml": "import QtQuick\nQtObject { enum Kind { Combine, Subtract } }\n",
    "stubs/Quickshell/Quickshell.qml": "pragma Singleton\nimport QtQuick\nQtObject { function execDetached(what) {} function iconPath(name, other) { return '' } function env(name) { return '/tmp' } }\n",
    "stubs/Quickshell/Scope.qml": "import QtQuick\nItem { anchors.fill: parent }\n",
    "stubs/Quickshell/PanelWindow.qml": "import QtQuick\nItem { property var screen; property color color; property var mask; readonly property bool backingWindowVisible: visible; anchors.fill: visible ? parent : null; component Edges: QtObject { property real left; property real top } readonly property Edges margins: Edges {} }\n",
    "stubs/Quickshell/Io/qmldir": "module Quickshell.Io\nProcess 1.0 Process.qml\nFileView 1.0 FileView.qml\nStdioCollector 1.0 StdioCollector.qml\nSocket 1.0 Socket.qml\nSplitParser 1.0 SplitParser.qml\n",
    "stubs/Quickshell/Io/Process.qml": "import QtQuick\nItem { property var command; property var environment; property bool running; property var stdout; property var next; signal exited(int code, int status)\n"
        "    function exec(what) { if (running) next = what; else { command = what; running = true } }\n" # as Quickshell: what runs is ended, says what it has, and then the next starts
        "    function ended(said) { running = false; stdout.text = said; stdout.streamFinished(); if (next) { command = next; next = undefined; running = true } } }\n",
    "stubs/Quickshell/Io/FileView.qml": "import QtQuick\nItem { property string path; property bool watchChanges; property bool printErrors; property bool atomicWrites; signal loaded(); signal loadFailed(); signal fileChanged(); function reload() {} function text() { return '' } function setText(t) {} }\n",
    "stubs/Quickshell/Io/StdioCollector.qml": "import QtQuick\nQtObject { property string text; signal streamFinished() }\n",
    "stubs/Quickshell/Io/SplitParser.qml": "import QtQuick\nQtObject { property string splitMarker; signal read(string data) }\n",
    "stubs/Quickshell/Io/Socket.qml": "import QtQuick\nimport Quickshell.Hyprland\nItem { id: s; property string path; property bool connected; property var parser; property string asked; signal error(); Component.onCompleted: { connected = false; Qt.callLater(() => connected = true) } function write(t) { asked = t } function flush() { Qt.callLater(() => { parser.read(asked === 'j/clients' ? Hyprland.clients : 'ok'); connected = false }) } }\n",
    "stubs/Quickshell/Hyprland/qmldir": "module Quickshell.Hyprland\nsingleton Hyprland 1.0 Hyprland.qml\n",
    "stubs/Quickshell/Hyprland/Hyprland.qml": "pragma Singleton\nimport QtQuick\nQtObject { property string clients: '[]'; property string requestSocketPath: '/s'; property var focusedWorkspace: ({ id: 1 }); property var focusedMonitor: ({ id: 0 }); signal rawEvent(var event); property var toplevels: ({ values: [] }); property var workspaces: ({ values: [] }); function refreshMonitors() {} function refreshWorkspaces() {} }\n",
}.items():
    (stage / name).parent.mkdir(parents=True, exist_ok=True); (stage / name).write_text(text)
# As they are, but for the lines that only a compositor understands.
for name in ("Menus", "Mission", "Questions", "Sheet", "Stack"):
    f = stage / f"shell/panels/{name}.qml"; text = re.sub(r"^.*(WlrLayershell|BackgroundEffect|exclusionMode|mask: Region|Quickshell\.Wayland)\b.*\n", "", f.read_text(), flags=re.M)
    f.write_text(text.replace("ScreencopyView {", "Shot {").replace("    anchors { top: true; bottom: true; left: true; right: true }\n", "").replace("        anchors { top: true; left: true }\n", ""))
(stage / "shell/panels/Beside.qml").write_text("import QtQuick\nItem { property var screen; property rect hole; signal clicked() }\n")
(stage / "shell/panels/Stage.qml").write_text("import QtQuick\nItem { property var screen; property bool open: false; property bool there: false; property bool keys; property var area: null; property size middle; property rect takes; readonly property bool up: open || there; visible: up; anchors.fill: visible ? parent : null }\n")
(stage / "shell/panels/Shot.qml").write_text("import QtQuick\nItem { property var captureSource; property bool live; Component.onCompleted: Count.now++; Component.onDestruction: Count.now-- }\n")
(stage / "shell/panels/Count.qml").write_text("pragma Singleton\nimport QtQuick\nQtObject { property int now: 0 }\n"); (stage / "shell/panels/qmldir").write_text("singleton Count 1.0 Count.qml\n")
(stage / "home/Downloads").mkdir(parents=True)
for name in "abc": (stage / f"home/Downloads/{name}.txt").write_text("")
(stage / "Scene.qml").write_text('''
import QtQuick
import Quickshell.Hyprland
import "shell/desktop"
import "shell/kit"
import "shell/look"
import "shell/panels"
Item {
    id: desk
    width: 1200; height: 800
    property var screen: ({ x: 0, y: 0, width: 1200, height: 800, name: "one" })
    property var log: []
    function heard() { const l = log; log = []; return JSON.stringify(l) }
    property alias look: theme; property alias plain: theme; property alias compositor: wm; property alias apps: apps; property alias menus: menus
    property var act: ({ sound: () => {} })
    property var reopen: ({ leave: (again, done) => desk.log = desk.log.concat(["leave " + again]) })
    property rect dockAt: Qt.rect(300, 740, 600, 50); property var lying: ({ ready: true, places: ({}) }); property var ground: ({ area: Qt.rect(0, 0, 1200, 800), files: [], ordered: false })
    property var settings: ({ wallpaper: Qt.resolvedUrl("light.jpg"), home: String(Qt.resolvedUrl("home")).slice(7), kept: order })
    Look { id: theme }
    Item { id: menus; property string owner: ""; property var screen }
    Compositor { id: wm; function kill(address) { desk.log = desk.log.concat(["kill " + address]) } }
    QtObject {
        id: apps
        property string active: "a"
        readonly property var running: { const ids = []; for (const w of wm.windows) if (w.class && !ids.includes(w.class)) ids.push(w.class); return ids }
        function windowsOf(id) { return wm.windows.filter(w => w.class === id) }
        function idOf(w) { return w.class } function nameOf(id) { return id } function iconOf(id) { return "" } function ours(id) { return false }
    }
    // [class, desktop], the one used last first
    function opened(list) {
        Hyprland.clients = JSON.stringify(list.map((w, i) => ({ address: "0x" + w[0] + "1", class: w[0], title: "Window of " + w[0], mapped: true, monitor: 0, focusHistoryID: i, fullscreen: 0, tags: [], at: [40 * i, 90], size: [600, 400], workspace: { id: w[1] === "hidden" ? -98 : 1, name: w[1] === "hidden" ? "special:hidden" : "1" } })))
        wm.refresh()
    }
    function windows() { return JSON.stringify(wm.windows.map(w => w.title)) }
    function away() { return JSON.stringify(wm.minimized) }

    Mission { id: overview; desk: desk }
    readonly property Item view: overview.children.find(c => c.places !== undefined) || overview.data[0]
    property QtObject horizon: QtObject { property bool open: false; property int times: 0; function show() { open = true; times++ } function close() { open = false; times++ } }
    function pinched(list) { const amounts = JSON.parse(list); overview.gesture("pinch", "start", 0); const seen = amounts.map(a => { overview.gesture("pinch", "update", a); return [horizon.open, view.shown || view.there] }); overview.gesture("pinch", "end", amounts[amounts.length - 1]); return JSON.stringify([seen, horizon.times]) }
    function fingers(name, list, last) { const amounts = JSON.parse(list); overview.gesture(name, "start", 0); const seen = [[horizon.open, view.shown || view.there]].concat(amounts.map(a => { overview.gesture(name, "update", a); return [horizon.open, view.shown || view.there] })); overview.gesture(name, last, amounts[amounts.length - 1]); return JSON.stringify(seen) }
    function launched(open) { horizon.open = open; horizon.times = 0; return true }
    function shows() { return JSON.stringify([view.shown, view.mode, horizon.open, horizon.times]) }
    function mission(what, amount) { if (what === "open") overview.open("all"); else if (what === "app") overview.open("app", "a"); else if (what === "close") view.close(); else overview.gesture("vertical", what, amount) }
    function kept() {
        const seen = []
        const look = o => { if (o.sourceSize !== undefined && String(o.source).endsWith("light.jpg") && o.implicitWidth > 400) seen.push(o.implicitWidth); for (const c of o.children || []) look(c) }
        look(view); return JSON.stringify([Count.now, seen.length, view.there])
    }
    function most() { return view.windows.length }

    Questions { id: questions; desk: desk }
    function ask(what) { questions[what]() }
    function question(about) { questions.ask(about) }
    function tick() { let hit = null; const look = o => { if (o.toggled && o.on !== undefined && o.visible) hit = o; for (const c of o.children || []) look(c) }; look(questions); const at = hit ? hit.mapToItem(desk, 8, hit.height / 2) : Qt.point(-1, -1); return JSON.stringify(hit ? [hit.on, Math.round(at.x), Math.round(at.y)] : null) }
    function button(word) { let hit = null; const look = o => { if (o.text === word && o.clicked && o.visible) hit = o; for (const c of o.children || []) look(c) }; look(questions); if (hit) hit.clicked(0); return !!hit }
    function choose(name) { let hit = null; const look = o => { if (o.modelData === name && o.chosen !== undefined && o.visible) hit = o; for (const c of o.children || []) look(c) }; look(questions); if (hit) hit.clicked(1); return !!hit }

    Item {
        id: board
        anchors.fill: parent
        MenuSheet { id: menu; look: theme; width: implicitWidth; height: implicitHeight; items: [{ label: "More", items: [{ label: "Still more", items: [{ label: "End" }] }] }] }
    }
    function unroll() { menu.open = true; menu.current = 0; menu.unfold(); menu.sub.current = 0; menu.sub.unfold(); return sheets() }
    function roll() { menu.open = false }
    // How a menu looks at this moment: its width, height and place, how much of what is on it is seen, and how far
    // the glass that the compositor is told of lies from it.
    GlassArea { id: glass; pane: menu.pane }
    function grows() { menu.open = true; return stands() }
    function stands() { const p = menu.pane, b = p.box(); return JSON.stringify([p.width, p.height, p.x, p.y, menu.morph.ink, Math.max(Math.abs(glass.box.x - b.x), Math.abs(glass.box.y - b.y), Math.abs(glass.box.width - b.width), Math.abs(glass.box.height - b.height))]) }
    function goes() { menu.current = 0; menu.open = false; return stands() }
    function marked() { return menu.current }
    QtObject { id: order; property string desktopSort: ""; property string downloadsSort: "name"; property string downloadsView: "grid"; property string dockEdge: "bottom"; property bool reopenWindows: true }
    Stack { id: loads; desk: desk }
    readonly property Item pile: { let hit = null; const find = o => { if (o.wanted !== undefined && o.carrying !== undefined) hit = o; for (const c of o.children || []) if (!hit) find(c) }; find(loads); return hit }
    function stack(view) { order.downloadsView = view; loads.toggle(Qt.rect(700, 700, 60, 60)) }
    function carry(on) { pile.carrying = on }
    function pictures() { let n = 0; const look = o => { if (o.of !== undefined && o.number >= 0 && o.file) ++n; for (const c of o.children || []) look(c) }; look(pile); return n }
    DesktopFiles { id: files; desk: ({ settings: { home: "/nowhere", state: "/nowhere", kept: order }, apps: { entryOf: id => ({}), nameOf: id => id } }) }
    property var shown: []
    function file(name) { const some = [{ name: name, path: "/x/" + name, url: "file:///x/" + name, folder: name === "folder" }]; files.withMenu(some, () => { const list = files.menuOf(some).find(i => i.label === "Open With"); shown = shown.concat([name + ": " + (list ? list.items[0].label : "none")]) }) }
    function answer(said) { files.data.find(o => o.ended !== undefined && o.environment !== undefined).ended(said) }
    function menusShown() { const l = shown; shown = []; return JSON.stringify(l) }
    function sheets() { return board.children.filter(c => c.unfold).length }

    // Everything that opens has to lie on its panel, which is only a part of the screen.
    Menus { id: hanging; look: theme; screen: desk.screen }
    function hang(x, y, up, words) {
        const more = n => ({ label: "More", items: [{ label: words }, { line: true }, { label: "Deeper", key: "\u2318K", items: Array.from({ length: n }, (_, i) => ({ label: words + i })) }] })
        hanging.show("test", [{ label: "Open" }, { line: true }, more(3), { label: words, key: "\u21e7\u2318S" }, more(20)], { x: x, y: y, up: up, centred: up })
        const out = []
        const first = hanging.sheet
        const look = s => { const area = hanging.leaves.find(l => l.held === s).area; if (s.x < area.x || s.y < area.y || s.x + s.width > area.x + area.width || s.y + s.height > area.y + area.height || s.x < 0 || s.x + s.width > desk.width || s.y < 0 || s.y + s.height > desk.height) out.push([s.x, s.y, s.width, s.height, area.x, area.y, area.width, area.height].map(Math.round)) }
        look(first)
        for (const i of [2, 4]) { first.current = i; first.unfold(); look(first.sub); first.sub.current = 2; first.sub.unfold(); look(first.sub.sub) }
        const share = hanging.area.width * hanging.area.height / desk.width / desk.height
        hanging.close(); return JSON.stringify([out, share])
    }
    // A pointer that rests on a row with a submenu, and trembles; then another menu where this one is still open.
    function rests() {
        hanging.show("test", [{ label: "Open" }, { label: "More", items: [{ label: "One" }, { label: "Two" }] }, { label: "Other", items: [{ label: "Three" }] }], { x: 300, y: 200 })
        const menu = hanging.sheet; menu.current = 1; menu.unfold(); const sub = menu.sub; let same = true
        for (let i = 0; i < 5; ++i) { menu.unfold(); same = same && menu.sub === sub && sub.open }
        const birth = Qt.point(sub.x + sub.from.x, sub.y + sub.from.y), panels = hanging.leaves.filter(l => l.held).map(l => [l.held.pane.plain, l.takes.width, l.held.above !== null])
        menu.current = 2; sub.entered(); const back = menu.current
        return JSON.stringify([same, Math.abs(birth.x - menu.x - menu.width), sub.from.y >= 0 && sub.from.y <= sub.height, panels, back, sub.width])
    }
    function anew() { const old = hanging.sheet, was = old.morph.value; hanging.show("test", [{ label: "New" }], { x: 600, y: 300 }); return JSON.stringify([was, old.morph.value, old.there, old.open, hanging.sheet !== old, hanging.leaves.filter(l => l.held).length]) }
    function hung() { let n = 0; const find = o => { if (o.unfold) ++n; for (const c of o.data || []) find(c) }; find(hanging); return n }
    function unhang() { hanging.close() }
    function walks() {
        const end = way => { hanging.show("test", [{ label: "First" }, { label: "Middle" }, { line: true }, { label: "Last" }], { x: 600, y: 300 }); hanging.sheet.walk(way); return hanging.sheet.items[hanging.sheet.current].label }
        const both = [end(1), end(-1)]; hanging.close(); return both.join()
    }
    function spread(view, count, x) { order.downloadsView = view; const one = pile.files[0]; pile.files = Array.from({ length: count }, () => Object.assign({}, one, { name: "A name of some length " + count })); pile.from = Qt.rect(x, 700, 60, 60); pile.open = true }
    function beyond() {
        const out = [], a = loads.area, look = o => { if (o.visible === false || o.opacity === 0) return; if (o.box) { const p = o.mapToItem(pile, 0, 0, o.width, o.height); if (p.x < Math.max(0, a.x) || p.y < Math.max(0, a.y) || p.x + p.width > a.x + a.width || p.y + p.height > a.y + a.height) out.push([p.x, p.y, p.width, p.height, a.x, a.y, a.width, a.height].map(Math.round)) } for (const c of o.children || []) look(c) }
        look(pile); return JSON.stringify([out, a.width * a.height / desk.width / desk.height, pile.view])
    }
    function lie() { pile.open = false; pile.files = Qt.binding(() => loads.files) }
}
''')
app = QGuiApplication(sys.argv[:1]); view = QQuickView(); told = []
view.engine().addImportPath(str(stage / "stubs")); view.engine().warnings.connect(lambda all: told.extend(w.toString() for w in all))
view.setSource(QUrl.fromLocalFile(str(stage / "Scene.qml"))); scene = view.rootObject()
if scene is None: print("FAILED", [e.toString() for e in view.errors()]); sys.exit(1)
view.show(); view.requestActivate(); QTest.qWait(300)
def say(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
def until(good, seconds=8):
    for _ in range(int(seconds * 25)):
        if good(): return True
        QTest.qWait(40)
    return good()
def opened(*all): scene.opened([list(w) if isinstance(w, tuple) else [w, "1"] for w in all]); QTest.qWait(150)
kept = lambda: json.loads(scene.kept())

opened("a", "b", "c")
say("Mission Control that was never open holds nothing", kept() == [0, 0, False], kept())
scene.mission("open", 0); say("open, it shows the windows, and the wallpaper stays the one behind it", until(lambda: kept() == [3, 0, True]), kept())
scene.mission("close", 0); say("closed, it holds nothing again", until(lambda: kept() == [0, 0, False]), kept())
seen = json.loads(scene.pinched("[-0.05, -0.1, -0.3, -0.02, 0.2]")); say("fingers together open Horizon at once, and only once, whatever they do then", seen == [[[False, False]] + [[True, False]] * 4, 1], seen)
seen = json.loads(scene.pinched("[0.1, 0.3]")); say("the same hand counted anew does not take it back", seen == [[[True, False]] * 2, 1], seen); QTest.qWait(320)
seen = json.loads(scene.pinched("[-0.2, -0.5]")); say("together again: it stays, and does not begin anew", seen == [[[True, False]] * 2, 1], seen); QTest.qWait(320)
seen = json.loads(scene.pinched("[0.05, 0.12, 0.4]")); say("apart they close it, and do not show the desktop with the same movement", seen[0] == [[True, False], [False, False], [False, False]], seen); QTest.qWait(320)
seen = json.loads(scene.pinched("[0.05, 0.3]")); say("apart without it: the desktop", seen[0][-1] == [False, True], seen); scene.mission("close", 0); until(lambda: not kept()[2])
for way, word in ((1, "up"), (-1, "down")):
    QTest.qWait(320); scene.launched(True); seen = json.loads(scene.fingers("vertical", json.dumps([0.03 * way, 0.2 * way, 0.6 * way]), "end")); QTest.qWait(400)
    say(f"fingers that swipe {word} over Horizon close it, and nothing opens above it", seen == [[True, False]] * 2 + [[False, False]] * 2 and json.loads(scene.shows())[0] is False and kept() == [0, 0, False], [seen, scene.shows(), kept()])
QTest.qWait(320); scene.launched(False)
scene.mission("open", 0); until(lambda: kept()[0] == 3); seen = json.loads(scene.fingers("pinch", "[-0.1, -0.3, -0.6]", "end")); say("a hand that closes over Mission Control closes that first", until(lambda: not kept()[2]) and json.loads(scene.shows())[2:] == [False, 0], scene.shows())
scene.mission("app", 0); until(lambda: json.loads(scene.shows())[:2] == [True, "app"]); scene.fingers("pinch", "[-0.1, -0.3, -0.6]", "end"); say("  and the windows of an app", until(lambda: not kept()[2]) and json.loads(scene.shows())[2] is False, scene.shows()); scene.mission("close", 0); until(lambda: not kept()[2])
scene.fingers("vertical", "[0.3, 0.7]", "cancel"); say("fingers that are interrupted open nothing", until(lambda: not kept()[2]), scene.shows())
scene.mission("open", 0); until(lambda: kept()[2]); scene.fingers("vertical", "[-0.3, -0.7]", "cancel"); QTest.qWait(700); say("  and close nothing", json.loads(scene.shows())[0] is True and kept()[2], scene.shows()); scene.mission("close", 0); until(lambda: not kept()[2])
scene.mission("start", 0); scene.mission("update", 0.4); QTest.qWait(60); scene.mission("update", 0.0); QTest.qWait(200); scene.mission("update", 0.5); QTest.qWait(60)
say("fingers that went back and on again find the windows", scene.most() == 3, scene.most())
scene.mission("update", 0.0); scene.mission("end", 0); until(lambda: not kept()[2])

scene.ask("forceQuit"); QTest.qWait(200); say("an app is chosen to be ended", scene.choose("b"))
opened("new", "a", "b", "c"); say("while it is chosen another app opens a window", scene.button("Force Quit")); seen = json.loads(scene.heard()); say("the chosen one ends and no other", seen == ["kill 0xb1"], seen)
tick = lambda: json.loads(scene.tick())
scene.question("restart"); QTest.qWait(600); at = tick(); say("the question before a restart has a tick for the windows, and it is on", at and at[0] is True, at)
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(*at[1:])); QTest.qWait(60); say("a click takes it away", tick()[0] is False, tick())
QTest.keyClick(view, Qt.Key_Escape); QTest.qWait(60); scene.question("shut down"); QTest.qWait(600); say("who cancels has changed nothing", tick() and tick()[0] is True and scene.heard() == "[]", tick())
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, QPoint(*tick()[1:])); QTest.keyClick(view, Qt.Key_Return); QTest.qWait(60); seen = json.loads(scene.heard()); say("without it the windows do not come back", seen == ["leave false"], seen)
scene.question("log out"); QTest.qWait(600); say("and it stays as it was chosen last", tick() and tick()[0] is False, tick()); scene.button("Cancel")
scene.question("empty the Trash"); QTest.qWait(200); say("emptying the Trash has nothing to do with it", tick() is None, tick()); scene.button("Cancel")
scene.ask("shortcuts"); QTest.qWait(200); QTest.keyClick(view, Qt.Key_Return); QTest.qWait(100); say("Return closes a sheet that only tells something", not told, told); told.clear()

seen = [json.loads(scene.grows())]
for _ in range(200): # as long as it takes on a busy computer
    QTest.qWait(8); seen.append(json.loads(scene.stands()))
    if seen[-1][2:5] == [0, 0, 1]: break
say("a menu comes out of where it was clicked: most of its size from the first picture on, and hardly there", 0.7 * seen[-1][0] <= seen[0][0] < 0.9 * seen[-1][0] and seen[0][2] == seen[0][3] < 0 and seen[0][4] < 0.1, seen[0])
say("it becomes a rounded rectangle: no edge turns back, and it never goes past its size", all(sorted(s[k] for s in seen) == [s[k] for s in seen] for k in range(5)) and seen[-1][2:5] == [0, 0, 1], seen)
say("its glass is where it is, in the same picture", all(s[5] == 0 for s in seen), [s[5] for s in seen])
seen = [json.loads(scene.goes())]
for _ in range(200):
    QTest.qWait(8); seen.append(json.loads(scene.stands()))
    if seen[-1][4] == 0: break
say("it goes back the same way, with what was chosen marked", all(sorted((s[k] for s in seen), reverse=True) == [s[k] for s in seen] for k in (0, 1, 4)) and seen[-1][4] == 0 and seen[-1][0] < 0.9 * seen[0][0] and scene.marked() == 0, seen); until(lambda: scene.sheets() == 1, 3)

say("a menu of a menu of a menu", scene.unroll() == 3, scene.sheets()); QTest.qWait(300); scene.roll()
seen = json.loads(scene.rests()); say("a submenu stays open while the pointer trembles on its row", seen[0] is True, seen)
say("it comes out of the edge of its menu, not from below the pointer", seen[1] < 0.5 and seen[2] is True, seen)
say("it has glass of its own, and takes only the clicks on itself", [p[2] for p in seen[3]] == [False, True] and not any(p[0] for p in seen[3]) and abs(seen[3][1][1] - seen[5]) < 0.5, seen)
say("rows that are crossed on the way to it do not close it", seen[4] == 1, seen); QTest.qWait(500)
seen = json.loads(scene.anew()); say("another menu opens while the old one closes as always, and is not gone at once", seen[0] > 0.9 and seen[1] == seen[0] and seen[2] and not seen[3] and seen[4], seen)
scene.unhang(); say("closed menus are gone from the memory", until(lambda: scene.hung() == 0, 3), scene.hung())
say("nothing of it is left when it is closed", until(lambda: scene.sheets() == 1, 3), scene.sheets())

worst = 0
for x, y, up in ((40, 60, False), (600, 790, True), (1180, 780, True), (1190, 400, False), (900, 20, False)):
    out, share = json.loads(scene.hang(x, y, up, "A name of some length")); worst = max(worst, share); QTest.qWait(60)
    say(f"the menu at {x}, {y} and all that open from it lie on its panel", out == [], out)
say("which is a part of the screen", worst < 0.75, worst)

opened("a", ("", "hidden"), ""); say("a window without a name that was put away is in the list, a menu of an old app is not", json.loads(scene.windows()) == ["Window of a", "Window of "] and json.loads(scene.away()) == ["0x1"], [scene.windows(), scene.away()])
text = "= text/plain\nDefault application for “text/plain”: writer.desktop\nRegistered applications:\n\twriter.desktop\n"
scene.file("picture"); scene.file("text"); scene.answer("= image/png\n"); scene.answer(text); seen = json.loads(scene.menusShown())
say("a file's menu lists the apps for that file, not for the one before", seen == ["text: writer (default)"], seen)
scene.file("text"); scene.file("folder"); scene.answer(text); QTest.qWait(500); seen = json.loads(scene.menusShown())
say("the menu of a folder is not taken away by the file before", seen == ["folder: none"], seen)
say("the arrow up in a menu begins with the last row, the one down with the first", scene.walks() == "First,Last", scene.walks())
# The end of a drag is told to the picture it began with. When that was gone, the Downloads could not be seen again.
loads = stage / "home/Downloads"
for view_of in ("grid", "list"):
    scene.stack(view_of); before = until(lambda: scene.pictures() == 3) and scene.pictures(); scene.carry(True); (loads / "new.txt").write_text(""); QTest.qWait(500); during = scene.pictures(); scene.carry(False)
    say(f"in the {view_of}, the pictures stay while one is dragged out, and the new file comes after it", during == before == 3 and until(lambda: scene.pictures() == 4), [before, during, scene.pictures()])
    scene.stack(view_of); (loads / "new.txt").unlink(); QTest.qWait(500); say("closed, there are none", scene.pictures() == 0, scene.pictures())
for view_of, count, x in (("fan", 3, 900), ("fan", 10, 900), ("fan", 10, 200), ("grid", 1, 600), ("grid", 60, 1100), ("list", 40, 60)):
    scene.spread(view_of, count, x); out = []; share = 0
    for _ in range(12): QTest.qWait(40); seen, share, kind = json.loads(scene.beyond()); out += seen
    say(f"{count} files in a {kind} at {x} lie on their panel, {share:.0%} of the screen", out == [] and kind == view_of, [kind, out[:3]])
    scene.lie(); QTest.qWait(320)
for line in told: print("FAILED", line); failed += 1
shutil.rmtree(stage, ignore_errors=True)
print("All passed." if not failed else f"{failed} failed."); sys.stdout.flush(); os._exit(bool(failed))
