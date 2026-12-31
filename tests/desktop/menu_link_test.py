#!/usr/bin/env python3
"""The menus on their way from the desktop to the island: desktop/MenuServer.qml and DynoShell's AppMenuService.qml, both as they
are, joined by a stand-in for the socket. usage: menu_link_test.py DYNOSHELL (without our patch)      Needs PySide6."""
import os, re, subprocess, sys, tempfile
from pathlib import Path
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtCore import QCoreApplication, QEventLoop, QTimer, QUrl, qInstallMessageHandler
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QJSEngine, QQmlComponent, QQmlEngine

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
            { label: "Share", items: [{ label: "Mail", checked: true, run: () => world.log += "mail " }, { label: "Nearby", items: [{ label: "Phone", run: () => world.log += "phone " }] }] }, { label: "Recent", load: done => world.answer = done }] },
        { title: "View", entry: ({ path: "/view" }) }]
    property alias server: server
    property alias island: island
    MenuServer { id: server; menus: world.menus; system: () => [{ label: "Sleep", run: () => world.log += "sleep " }]; load: (menu, done) => { world.log += "ask " + menu.entry.path + " "; world.answer = done } }
    AppMenuService { id: island; onShowRequested: which => open(which); onHideRequested: close(); onArrived: world.number += 1 }
    function see() { return JSON.stringify({ titles: island.titles, which: island.which, inside: island.levels.slice(1).map(l => l.name).join("/"), open: island.levels.map(l => l.open), items: island.items.map(i => i.line ? "-" : i.label), server: server.which, owner: server.owner, log: world.log, number: world.number }) }
}
"""

def ok(what, seen, wanted):
    global failed
    failed += seen != wanted
    print("OK    " if seen == wanted else "FAILED", what, "" if seen == wanted else f"\n  {seen}\n  {wanted}")

GRID = """(() => {
    let seed = 7; const dice = n => (seed = (seed * 48271) % 2147483647) % n, faults = []
    const menu = () => { const all = [], groups = 1 + dice(6); for (let g = 0; g < groups; ++g) { if (g) all.push({ line: true }); const n = 1 + dice(dice(5) ? 7 : 30); for (let i = 0; i < n; ++i) all.push({ label: "item " + g + "." + i, more: dice(3) === 0 }) } return all }
    const PAD = 17
    for (let round = 0; round < 400; ++round) {
        const room = 520 + dice(720), wide = 90 + dice(200), levels = [{ items: menu() }], depth = dice(4)
        for (let at = 0; at < depth; ++at) { const items = levels[at].items, real = items.map((x, i) => i).filter(i => !items[i].line); levels[at].open = real[dice(real.length)]; levels.push({ items: menu() }) }
        const got = plan(levels, () => wide, room, PAD), last = levels.length - 1, columns = {}
        const bad = what => faults.push(round + " (" + room + ", " + levels.length + " levels): " + what)
        for (const cell of got.cells) (columns[cell.column] = columns[cell.column] || []).push(cell)
        const list = Object.keys(columns).sort((a, b) => a - b).map(k => columns[k])
        if (list[0][0].x !== 0) bad("the left side is empty")
        if (Math.abs(list[list.length - 1][0].x + list[list.length - 1][0].width - room) > 1) bad("the right side is empty")
        list.forEach((one, n) => { if (n && Math.abs(one[0].x - list[n - 1][0].x - list[n - 1][0].width - SPACE) > 1) bad("tracks are not side by side") })
        for (let level = 0; level <= last; ++level) { const w = list.filter(one => one[0].level === level).map(one => one[0].width); if (w.length && Math.max(...w) - Math.min(...w) > 1) bad("tracks are not as wide as each other") }
        for (const one of list) one.forEach((cell, row) => { if (cell.y !== row * ROW || cell.x !== one[0].x || cell.width !== one[0].width) bad("an item is off the grid") })
        const seen = got.cells.filter(c => c.level === last).map(c => c.index), all = levels[last].items.map((x, i) => i).filter(i => !levels[last].items[i].line)
        if (JSON.stringify(seen) !== JSON.stringify(all)) bad("not every item once, in its order")
        if (got.height !== Math.max(...list.map(one => one.length)) * ROW) bad("the height")
        for (let level = 0; level < last; ++level) { const c = got.cells.find(c => c.level === level && c.index === levels[level].open); if (list.length > levels.length - 1 && !c && level === last - 1) bad("the item that is open is not seen")
            if (c && got.cells.some(o => o.level === level && o.column > c.column)) bad("the menu goes on beside its submenu") }
        for (const line of got.lines) if (line.y % ROW || !list.some(one => one[0].x + PAD === line.x && line.width === one[0].width - 2 * PAD)) bad("a line is not under the words")
        if (!last && levels[0].items.filter(i => !i.line).length > 12) { const h = got.height / ROW, n = seen.length, k = list.length; if (k * h - n > 0.25 * k * h + k) bad("too many empty places: " + (k * h - n) + " of " + k * h) }
    }
    return faults.slice(0, 6).join("\\n")
})()"""
def grid(engine, text):
    js = QJSEngine(); done = js.evaluate(re.sub(r"^\.pragma.*$", "", text, flags=re.M)); assert not done.isError(), done.toString()
    done = js.evaluate(GRID); ok("400 menus with submenus fill the panel, on one grid", done.toString(), "")

with tempfile.TemporaryDirectory() as folder:
    work = Path(folder)
    for name, text in STUBS.items():
        (work / "stubs" / name).parent.mkdir(parents=True, exist_ok=True); (work / "stubs" / name).write_text(text)
    subprocess.run(["cp", "-r", sys.argv[1], str(work / "dynoshell")], check=True)
    for patch in sorted((ROOT / "packages/dynoshell").glob("*.patch")):
        subprocess.run(["patch", "-p1", "-E", "-s", "-i", str(patch)], cwd=work / "dynoshell", check=True)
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
    run("island.enter(0, 3)"); ok("a submenu", see("inside", "items", "open"), ("Share", ["Mail", "Nearby"], [3, None]))
    run("island.enter(1, 1)"); ok("one in that", see("inside", "items", "open"), ("Share/Nearby", ["Phone"], [3, 1, None]))
    run("island.leave(1)"); ok("and back", see("inside", "items", "open"), ("", ["New", "-", "Save", "Share", "Recent"], [None]))
    run("island.enter(0, 3)"); run("island.enter(0, 4)"); run("answer([{ label: 'Letter' }])"); ok("a submenu that the app fills", see("inside", "items"), ("Recent", ["Letter"]))
    run("menus = [{ title: 'Other', items: [] }]"); ok("the names stay while a menu is open", see("titles"), ["Notes", "File", "View"])
    run("island.open(2)"); ok("the neighbour, asked of the app", see("log", "items"), ("ask /view ", ["Letter"]))
    run("const late = answer; island.open(1); late([{ label: 'Late' }])"); ok("an answer that comes too late is dropped", see("which", "items"), (1, ["New", "-", "Save", "Share", "Recent"]))
    run("island.choose(0, 2)", 200); ok("what is off does nothing", see("log", "server"), ("ask /view ", -2))
    ok("closed: the new names", see("titles"), ["Other"])
    run("server.show(0); "); run("island.close()"); run("menus = [{ title: 'Notes', items: [{ label: 'About', run: () => { world.log = 'about' } }] }]"); run("server.show(0)")
    run("island.choose(0, 0)", 60); early = see("log"); run("", 150); ok("a command runs once the app has the keyboard again", (early, see("log")), ("ask /view ", "about"))
    run("island.open(-1)"); ok("the menu of the system", see("owner", "items"), ("bar system", ["Sleep"]))
    run("server.hide()"); ok("Option closes it", see("which", "server"), (-2, -2))
    run("server.show(7)"); ok("a menu that is not there", see("server"), -2)
    grid(engine, (work / "dynoshell/components/data/MenuColumns.js").read_text())
    bad = [line for line in said if "Error" in line or "not JSON" in line or "loop" in line]
    ok("no mistakes in the log", bad, [])
sys.exit(bool(failed))
