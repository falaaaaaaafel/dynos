#!/usr/bin/env python3
"""Apps start also after Quickshell has read the entries again: it then puts new objects in the place of those that were there, for
an app that was upgraded and for one whose .desktop file is in two folders, and it reads them whenever anything is new in the home
folder. desktop/Apps.qml as it is, with a stand-in for Quickshell. Needs PySide6: python3 tests/desktop/apps_test.py"""
import json, os, shutil, sys, tempfile
from pathlib import Path
os.environ["QT_QPA_PLATFORM"] = "offscreen"
from PySide6.QtCore import QEventLoop, QTimer, QUrl, qInstallMessageHandler
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlComponent, QQmlEngine

SHELL = Path(__file__).resolve().parents[2] / "profile/airootfs/usr/share/dynos/shell"
said, failed = [], 0
qInstallMessageHandler(lambda kind, context, text: said.append(text))
STUBS = {
    "Quickshell/qmldir": "module Quickshell\nsingleton Quickshell 1.0 Quickshell.qml\nsingleton DesktopEntries 1.0 DesktopEntries.qml\nEntry 1.0 Entry.qml\n",
    "Quickshell/Quickshell.qml": 'pragma Singleton\nimport QtQuick\nQtObject { property var started: []; property var there: []; function env(name) { return name === "HOME" ? home : "" } property string home; function iconPath(name, other) { return other === true ? (there.includes(name) ? name : "") : name || other } function execDetached(what) { started = started.concat([what.command.slice(what.command.indexOf("--") + 1).join(" ")]) } }\n',
    "Quickshell/Io/qmldir": "module Quickshell.Io\nProcess 1.0 Process.qml\n",
    "Quickshell/Io/Process.qml": "import QtQuick\nQtObject { property var command; property bool running; signal exited(int code) }\n",
    "Quickshell/Entry.qml": "import QtQuick\nQtObject { property string id; property string name; property string icon; property bool noDisplay; property bool runInTerminal; property string workingDirectory; property list<string> command; property var actions: [] }\n",
    "Quickshell/DesktopEntries.qml": """pragma Singleton
import QtQuick
QtObject {
    id: all
    property QtObject applications: QtObject { property var values: [] }
    property Component entry: Component { Entry {} }
    function read(ids) {
        const old = applications.values
        applications.values = ids.map(id => entry.createObject(all, { id: id, name: id.toUpperCase(), icon: id, command: [id, "--run"] }))
        for (const e of old) e.destroy()
    }
    function byId(id) { return applications.values.find(e => e.id === id) || null }
    function heuristicLookup(name) { return byId(name.toLowerCase()) }
}
"""}
WORLD = """import QtQuick
import Quickshell
import "desktop"
Item {
    property string home
    onHomeChanged: Quickshell.home = home
    function picture(id) { return apps.iconOf(id) + (apps.ours(id) ? "" : " on a plate") }
    function shaping() { return apps.data.concat([...apps.resources]).find(o => o.command && o.command[0].endsWith("/shape-icon")) }
    function asked() { return shaping().running ? shaping().command.join(" ") : "" }
    function bin() { return apps.dock.find(d => d.id === "trash").source + " " + apps.dock.find(d => d.id === "downloads").source }
    function binReady() { apps.data.concat([...apps.resources]).find(o => o.command && o.command[0] === "mkdir").exited(0) }
    function done(there) { Quickshell.there = JSON.parse(there); shaping().running = false; shaping().exited(0) }
    id: world
    Item { id: wm; property var windows: []; property var window: null; property var desktop: null; property var urgent: []; property var minimized: []; property string active: ""
        property var asked: []; function raise(a) { asked.push(a); minimized = minimized.filter(m => m !== a); active = a } function tell(what) { const a = what.split(" ")[1]; asked.push(what); minimized = minimized.concat([a]); active = "" } }
    function windows(what) { wm.windows = JSON.parse(what).map(w => ({ address: w[0], class: w[1], title: w[0] })); wm.minimized = []; wm.active = ""; wm.asked = [] }
    function away(all) { wm.minimized = JSON.parse(all) }
    function click(id) { wm.asked = []; apps.open(id); return wm.asked.join(" ") }
    function marks() { return JSON.stringify(apps.dock.filter(d => d.running).map(d => [d.id, d.windows, d.front, d.urgent])) }
    function front(at) { wm.window = wm.windows[at] || null; wm.active = wm.window ? wm.window.address : "" }
    function calls(a) { wm.urgent = a ? [a] : [] }
    function hideHere(id) { wm.asked = []; wm.desktop = { id: 1 }; wm.windows = wm.windows.map((w, i) => Object.assign({ workspace: { id: 1 + i % 2 } }, w)); apps.hide(id, true); const said = wm.asked.join(" "); wm.desktop = null; return said }
    function hide(id) { wm.asked = []; apps.hide(id); return wm.asked.join(" ") }
    function grouped(groups, pinned) { prefs.kept.dockGroups = JSON.parse(groups); prefs.kept.pinned = JSON.parse(pinned) }
    function places() { return JSON.stringify(apps.dock.filter(d => d.kind === "app" && d.id !== "apps").map(d => [d.id, d.name, d.windows, (d.parts || []).length])) }
    function place(id) { return apps.placeOf(id) }
    function tiles() { return apps.dock.filter(d => d.kind === "window").map(d => d.id).join(" ") }
    function into(on) { prefs.kept.minimizeIntoApp = on }
    Item { id: prefs; property QtObject kept: QtObject { property list<string> pinned: ["notes", "maps"]; property var dockGroups: []; property bool dockRecents: true; property bool minimizeIntoApp: true } }
    Apps { id: apps; compositor: wm; settings: prefs; pictures: [home + "/packaged", home + "/renamed", home + "/own"] }
    function read(ids) { DesktopEntries.read(JSON.parse(ids)) }
    function start(id) { try { apps.launch(id) } catch (e) { return String(e) } return Quickshell.started[Quickshell.started.length - 1] || "" }
    function dock() { return JSON.stringify(apps.dock.filter(d => d.kind === "app" && d.id !== "apps").map(d => d.name)) }
}
"""
def ok(what, seen, wanted):
    global failed
    failed += seen != wanted
    print("OK    " if seen == wanted else "FAILED", what, "" if seen == wanted else f"\n  {seen}\n  {wanted}")

app = QGuiApplication([])
with tempfile.TemporaryDirectory() as box:
    box = Path(box); [shutil.copytree(SHELL / name, box / name) for name in ("desktop", "dock", "look", "physics")]
    for name in ("Quickshell/Io", "Quickshell/Hyprland"): (box / "stubs" / name).mkdir(parents=True)
    for name, text in STUBS.items(): (box / "stubs" / name).write_text(text)
    (box / "World.qml").write_text(WORLD)
    engine = QQmlEngine(); engine.addImportPath(str(box / "stubs"))
    part = QQmlComponent(engine, QUrl.fromLocalFile(str(box / "World.qml"))); world = part.create()
    if world is None: print("FAILED", part.errorString()); sys.exit(1)
    world.setProperty("home", str(box / "a home"))
    def rest(): loop = QEventLoop(); QTimer.singleShot(30, loop.quit); loop.exec()
    def read(*ids): world.read(json.dumps(ids)); rest()
    read("notes", "maps")
    ok("an app starts", world.start("notes"), "notes --run")
    read("notes", "maps")
    ok("an app starts after its entry was read again", world.start("notes"), "notes --run")
    ok("one known by another name does too", (world.start("NOTES"), read("notes", "maps"), world.start("NOTES"))[2], "notes --run")
    ok("the Dock still has their names", world.dock(), '["NOTES","MAPS"]')
    read("notes"); ok("one that was removed leaves the Dock", world.dock(), '["NOTES"]')
    read("notes", "maps"); ok("and is back when it is installed again", world.dock(), '["NOTES","MAPS"]')
    ok("and starts", world.start("maps"), "maps --run")
    # Two in one place
    world.windows('[["0x1","notes"],["0x2","notes"],["0x3","maps"]]'); world.grouped('[{"id":"group:1","apps":["notes","maps"]}]', '["group:1"]')
    ok("a group has one place, and its apps none of their own", [json.loads(world.places()), world.place("maps")], [[["group:1", "NOTES and MAPS", 3, 2]], "group:1"])
    world.grouped("[]", '["notes", "maps"]'); ok("and afterwards each has its own again", [p[0] for p in json.loads(world.places())], ["notes", "maps"])
    # Windows that are put away
    world.windows('[["0x1","notes"],["0x2","notes"],["0x3","maps"]]'); world.away('["0x1"]')
    ok("a window that was put away lies in the icon of its app, not beside it", world.tiles(), "")
    world.into(False); ok("or beside the Trash, when that is chosen", world.tiles(), "0x1"); world.into(True)
    ok("a click brings forward what is up", world.click("notes"), "0x2"); ok("and once that is in front, what was put away", world.click("notes"), "0x1")
    world.away('["0x1","0x2"]'); ok("with none up, the last used one comes back, then the next", [world.click("notes"), world.click("notes")], ["0x1", "0x2"])
    world.away("[]"); ok("a hidden app goes as a whole", world.hide("notes"), "minimize 0x1 minimize 0x2"); ok("and comes back as a whole, the last used on top", world.click("notes"), "0x2 0x1")
    world.windows('[["0x1","notes"],["0x2","notes"],["0x3","maps"]]'); world.front(0); world.calls("0x3")
    ok("the Dock knows how many windows, which app is in front and which one calls", json.loads(world.marks()), [["notes", 2, True, False], ["maps", 1, False, True]]); world.front(-1); world.calls("")
    ok("a click that puts an app away leaves its windows on other desktops alone", world.hideHere("notes"), "minimize 0x1")
    world.windows("[]")
    # Their pictures: shape-icon is asked once for what has none, and again only when an app comes or goes
    ok("apps without a picture in our shape lie on a plate, and theirs are asked for", [world.picture("maps"), world.asked()], ["maps on a plate", "/usr/local/lib/dynos/shape-icon --mine"])
    there = json.dumps(["dynos-app-maps", "dynos-app-application-x-executable", "own-window"]); world.done(there); world.done(there)
    ok("then they have it, without a plate around it", world.picture("maps"), "dynos-app-maps")
    ok("one whose picture nobody has gets the general one, not a gear on a plate", world.picture("notes"), "dynos-app-application-x-executable")
    ok("a window that belongs to no app has the picture for that, or its own on a plate", [world.picture("nothing"), world.picture("own-window")], ["dynos-app-application-x-executable", "own-window on a plate"])
    read("notes", "maps"); ok("nobody is asked again for the same ones", world.asked(), "")
    read("notes", "maps", "web app"); ok("but for a new one", world.asked(), "/usr/local/lib/dynos/shape-icon --mine")
    world.done("[]"); read("org.dynos.Vault", "dynos-settings", "org.dynos-crafts.Vector"); world.done("[]"); read("org.dynos.Vault", "dynos-settings", "org.dynos-crafts.Vector")
    ok("what was drawn for dynOS needs none of this", [world.picture(i) for i in ("org.dynos.Vault", "dynos-settings", "org.dynos-crafts.Vector")] + [world.asked()], ["org.dynos.Vault", "dynos-settings", "org.dynos-crafts.Vector", ""])
    # An app that is installed while the desktop runs: the theme was read before, so it does not know its picture
    files = box / "a home/.local/share/Trash/files"
    for folder in (files, *(box / "a home" / name for name in ("packaged", "renamed", "own"))): folder.mkdir(parents=True)
    world.setProperty("home", ""); world.setProperty("home", str(box / "a home")); world.binReady(); rest()
    read("org.dynos-crafts.Theorem", "gimp", "web"); world.done("[]"); before = [world.picture(i) for i in ("gimp", "web")]
    for file in ("packaged/org.dynos-crafts.Theorem.svg", "renamed/dynos-app-gimp.svg", "own/dynos-app-web.png"): (box / "a home" / file).write_text("x")
    [rest() for _ in range(20)]
    ok("an app that came after the start shows its own picture, not a gear", [before] + [world.picture(i) for i in ("org.dynos-crafts.Theorem", "gimp", "web")], [["gimp on a plate", "web on a plate"]] + [str(box / "a home" / f) for f in ("packaged/org.dynos-crafts.Theorem.svg", "renamed/dynos-app-gimp.svg", "own/dynos-app-web.png")])
    seen = [world.bin()]
    (files / ".old").write_text("x"); [rest() for _ in range(10)]; seen.append(world.bin()); (files / ".old").unlink(); [rest() for _ in range(10)]; seen.append(world.bin())
    ok("the Trash shows whether something lies in it", seen, ["dynos-trash dynos-downloads", "dynos-trash-full dynos-downloads", "dynos-trash dynos-downloads"])
for line in said:
    if "Error" in line: failed += 1; print("FAILED", line)
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
