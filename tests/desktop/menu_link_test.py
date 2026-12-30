#!/usr/bin/env python3
"""The menus on their way from the desktop to the island: desktop/MenuServer.qml and DynoShell's AppMenuService.qml, both as they
are, joined by a stand-in for the socket. usage: menu_link_test.py DYNOSHELL (without our patch)      Needs PySide6."""
import os, re, subprocess, sys, tempfile
from pathlib import Path
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtCore import QCoreApplication, QEventLoop, QTimer, QUrl, qInstallMessageHandler
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlComponent, QQmlEngine

ROOT, failed, said = Path(__file__).resolve().parents[2], 0, []
qInstallMessageHandler(lambda kind, context, text: said.append(text))
STUBS = {
    "Quickshell/qmldir": "module Quickshell\nsingleton Quickshell 1.0 Quickshell.qml\n",
    "Quickshell/Quickshell.qml": 'pragma Singleton\nimport QtQuick\nQtObject { function env(name) { return name === "DYNOS_MENUS" ? "/run/dynos-menus.sock" : "/run" } }\n',
    "Quickshell/Io/qmldir": "module Quickshell.Io\nsingleton Wire 1.0 Wire.qml\nSocket 1.0 Socket.qml\nSocketServer 1.0 SocketServer.qml\nSplitParser 1.0 SplitParser.qml\n",
    "Quickshell/Io/Wire.qml": "pragma Singleton\nimport QtQuick\nQtObject { property var servers: ({}) }\n",
    "Quickshell/Io/SplitParser.qml": 'import QtQuick\nQtObject { property string splitMarker: "\\n"; signal read(string data) }\n',
    "Quickshell/Io/SocketServer.qml": "import QtQuick\nItem { id: s; property bool active; property string path; property Component handler\n Component.onCompleted: if (active) Wire.servers[path] = s\n"
        " function accept(client) { const end = handler.createObject(s); end.peer = client; client.peer = end; end.connected = true } }\n",
    "Quickshell/Io/Socket.qml": """import QtQuick
Item {
    id: socket
    property string path: ""
    property bool connected: false
    property var parser: null
    property var peer: null
    property string buffer: ""
    function write(text) { buffer += text }
    function flush() { const lines = buffer.split("\\n"); buffer = lines.pop(); const to = peer; for (const line of lines) if (to && to.parser) Qt.callLater(() => to.parser.read(line)) }
    Component.onCompleted: call()
    onConnectedChanged: if (connected) call(); else if (peer) { const other = peer; peer = null; other.peer = null; other.connected = false }
    function call() { if (path === "" || peer || !connected) return; const server = Wire.servers[path]; if (server) server.accept(socket); else Qt.callLater(() => connected = false) }
}
"""}
WORLD = """import QtQuick
import "desk"
import "island"
Item {
    id: world
    property string log: ""
    property var answer: null
    property int number: 0
    property var menus: [{ title: "Notes", items: [{ label: "About Notes", run: () => world.log += "about " }] },
        { title: "File", items: [{ label: "New", key: "⌘N", run: () => world.log += "new " }, { line: true }, { label: "Save", off: true, run: () => world.log += "save " },
            { label: "Share", items: [{ label: "Mail", checked: true, run: () => world.log += "mail " }] }, { label: "Recent", load: done => world.answer = done }] },
        { title: "View", entry: ({ path: "/view" }) }]
    property alias server: server
    property alias island: island
    MenuServer { id: server; menus: world.menus; system: () => [{ label: "Sleep", run: () => world.log += "sleep " }]; load: (menu, done) => { world.log += "ask " + menu.entry.path + " "; world.answer = done } }
    AppMenuService { id: island; onShowRequested: which => open(which); onHideRequested: close(); onArrived: world.number += 1 }
    function see() { return JSON.stringify({ titles: island.titles, which: island.which, inside: island.inside, items: island.items.map(i => i.line ? "-" : i.label), server: server.which, owner: server.owner, log: world.log, number: world.number }) }
}
"""

def ok(what, seen, wanted):
    global failed
    failed += seen != wanted
    print("OK    " if seen == wanted else "FAILED", what, "" if seen == wanted else f"\n  {seen}\n  {wanted}")

with tempfile.TemporaryDirectory() as folder:
    work = Path(folder)
    for name, text in STUBS.items():
        (work / "stubs" / name).parent.mkdir(parents=True, exist_ok=True); (work / "stubs" / name).write_text(text)
    subprocess.run(["cp", "-r", sys.argv[1], str(work / "dynoshell")], check=True)
    for patch in sorted((ROOT / "packages/dynoshell").glob("*.patch")):
        subprocess.run(["patch", "-p1", "-s", "-i", str(patch)], cwd=work / "dynoshell", check=True)
    (work / "desk").mkdir(); (work / "island").mkdir()
    (work / "desk/MenuServer.qml").write_text((ROOT / "profile/airootfs/usr/share/dynos/shell/desktop/MenuServer.qml").read_text())
    (work / "island/AppMenuService.qml").write_text((work / "dynoshell/components/services/AppMenuService.qml").read_text())
    (work / "World.qml").write_text(WORLD)
    app = QGuiApplication([]); engine = QQmlEngine(); engine.addImportPath(str(work / "stubs"))
    component = QQmlComponent(engine, QUrl.fromLocalFile(str(work / "World.qml"))); world = component.create()
    assert world, component.errorString()
    def run(code, wait=30):
        value = engine.newQObject(world); engine.globalObject().setProperty("world", value)
        result = engine.evaluate("with (world) { " + code + " }"); assert not result.isError(), result.toString()
        loop = QEventLoop(); QTimer.singleShot(wait, loop.quit); loop.exec()
    def see(*names):
        import json
        value = engine.newQObject(world); engine.globalObject().setProperty("world", value)
        all = json.loads(engine.evaluate("world.see()").toString()); return all[names[0]] if len(names) == 1 else tuple(all[n] for n in names)
    run("", 1200)
    ok("the names arrive", see("titles"), ["Notes", "File", "View"])
    run("server.show(1)"); ok("Option opens File", see("which", "server", "owner", "items"), (1, 1, "bar File", ["New", "-", "Save", "Share", "Recent"]))
    run("island.enter(3)"); ok("a submenu", see("inside", "items"), ("Share", ["Mail"]))
    run("island.leave()"); ok("and back", see("inside", "items"), ("", ["New", "-", "Save", "Share", "Recent"]))
    run("island.enter(4)"); run("answer([{ label: 'Letter' }])"); ok("a submenu that the app fills", see("inside", "items"), ("Recent", ["Letter"]))
    run("menus = [{ title: 'Other', items: [] }]"); ok("the names stay while a menu is open", see("titles"), ["Notes", "File", "View"])
    run("island.open(2)"); ok("the neighbour, asked of the app", see("log", "items"), ("ask /view ", ["Letter"]))
    run("const late = answer; island.open(1); late([{ label: 'Late' }])"); ok("an answer that comes too late is dropped", see("which", "items"), (1, ["New", "-", "Save", "Share", "Recent"]))
    run("island.choose(2)", 200); ok("what is off does nothing", see("log", "server"), ("ask /view ", -2))
    ok("closed: the new names", see("titles"), ["Other"])
    run("server.show(0); "); run("island.close()"); run("menus = [{ title: 'Notes', items: [{ label: 'About', run: () => { world.log = 'about' } }] }]"); run("server.show(0)")
    run("island.choose(0)", 60); early = see("log"); run("", 150); ok("a command runs once the app has the keyboard again", (early, see("log")), ("ask /view ", "about"))
    run("island.open(-1)"); ok("the menu of the system", see("owner", "items"), ("bar system", ["Sleep"]))
    run("server.hide()"); ok("Option closes it", see("which", "server"), (-2, -2))
    run("server.show(7)"); ok("a menu that is not there", see("server"), -2)
    bad = [line for line in said if "Error" in line or "not JSON" in line or "loop" in line]
    ok("no mistakes in the log", bad, [])
sys.exit(bool(failed))
