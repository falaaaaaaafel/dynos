#!/usr/bin/env python3
"""Every window has its own menus: also one that gets the address of a window that was closed (the compositor uses the memory
again), and one of an app that is slow to start. Needs PySide6: python3 tests/desktop/menus_of_windows_test.py"""
import json, os, pathlib, shutil, sys, tempfile, time
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtCore import QObject, QUrl, Slot
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlComponent, QQmlEngine

root = pathlib.Path(__file__).resolve().parents[2]; failed = 0
stage = pathlib.Path(tempfile.mkdtemp(prefix="dynos-menus-")); io = stage / "imports/Quickshell/Io"; io.mkdir(parents=True)
shutil.copytree(root / "profile/airootfs/usr/share/dynos/shell", stage / "shell", ignore=shutil.ignore_patterns("dynoshell"))
(io / "qmldir").write_text("module Quickshell.Io\nProcess 1.0 Process.qml\nStdioCollector 1.0 StdioCollector.qml\n")
(io / "StdioCollector.qml").write_text("import QtQuick\nQtObject { property string text }\n")
(io / "Process.qml").write_text('''import QtQuick
Item { id: p; property var command; property var stdout; property bool running; signal exited(int code)
    Timer { interval: 5; running: p.running; onTriggered: { const said = bus.answer(p.command); p.stdout.text = said; p.exited(said ? 0 : 1) } } }''')
(stage / "Scene.qml").write_text('''import QtQuick
import "shell/desktop"
Item {
    property alias menus: menus
    QtObject { id: wm; property string active; property var windows: []; signal said(string what, string about); signal gone(string address)
        function ask(what, answered) { answered(bus.known()) } }
    AppMenus { id: menus; compositor: wm }
    function now(active, windows) { wm.active = ""; wm.windows = JSON.parse(windows); wm.active = active }
    function close(address) { wm.gone(address) }
    function titles(address) { return (menus.titlesOf(address) || []).map(t => t.title).join(",") }
    function again() { menus.again() }
}''')


class Bus(QObject):
    """The menus of our own apps by the name of their service, those of others by their path."""
    menus, listed = {}, []

    @Slot("QVariant", result=str)
    def answer(self, command):
        words = command.toVariant() if hasattr(command, "toVariant") else command
        words = words[words.index("call") + 1:]; have = self.menus.get(words[0], self.menus.get(words[1]))
        if have is None: return ""
        if words[3] == "All": return json.dumps({"type": "s", "data": [json.dumps([{"label": m, "items": [{"label": "One", "id": "1"}]} for m in have])]})
        if words[3] == "AboutToShow": return json.dumps({"type": "b", "data": [False]})
        tree = [[i + 1, {"label": {"type": "s", "data": m}, "children-display": {"type": "s", "data": "submenu"}}, []] for i, m in enumerate(have)]
        return json.dumps({"type": "u(ia{sv}av)", "data": [1, [0, {}, [{"type": "(ia{sv}av)", "data": t} for t in tree]]]})

    @Slot(result=str)
    def known(self): return json.dumps(self.listed)


app = QGuiApplication(sys.argv[:1]); bus = Bus(); engine = QQmlEngine(); engine.addImportPath(str(stage / "imports")); engine.rootContext().setContextProperty("bus", bus)
engine.warnings.connect(lambda all: [print("WARNING", w.toString()) for w in all])
component = QQmlComponent(engine, QUrl.fromLocalFile(str(stage / "Scene.qml"))); item = component.create()
if item is None: print("FAILED", component.errorString()); sys.exit(1)


def wait(until, most):
    end = time.monotonic() + most
    while not until() and time.monotonic() < end: app.processEvents(); time.sleep(0.004)
    return until()
def window(address, pid, name): return {"address": address, "pid": pid, "class": name}
def ok(what, address, wanted, most=3):
    global failed; good = wait(lambda: item.titles(address) == wanted, most); failed += not good
    print("OK    " if good else "FAILED", what, "" if good else f"wanted {wanted}, seen {item.titles(address)!r}")


A, B = "0x5e0010", "0x5e0020"
bus.menus = {"org.dynos.Menus.p10": ["File", "Go"], "org.dynos.Menus.p11": ["Edit", "Angles"]}
item.now(A, json.dumps([window(A, 10, "org.dynos.Vault")])); ok("an app hands over its menus", A, "File,Go")
del bus.menus["org.dynos.Menus.p10"]
item.now(A, json.dumps([window(A, 11, "org.dynos.Sigma")])); ok("the next app at the same address has its own", A, "Edit,Angles")

bus.menus.update({"/window/1": ["File", "Slide"], "/window/2": ["File", "Table"]})
bus.listed = [{"address": B, "service": ":1.7", "path": "/window/1", "window": "", "app": "", "xid": 0}]
item.now(B, json.dumps([window(B, 20, "libreoffice")])); ok("a window of another app too", B, "File,Slide")
item.close(B); bus.listed[0]["path"] = "/window/2"
item.now(B, json.dumps([window(B, 20, "libreoffice")])); ok("and the next window of the same app", B, "File,Table")

item.now(A, json.dumps([window(A, 12, "org.dynos.Quantum")])); wait(lambda: False, 5.5); ok("an app that has none yet shows none", A, "", 0)
bus.menus["org.dynos.Menus.p12"] = ["Shell", "Tabs"]; item.again(); ok("Option asks a slow app again", A, "Shell,Tabs")
shutil.rmtree(stage); print(f"{failed} failed." if failed else "All passed."); sys.exit(failed > 0)
