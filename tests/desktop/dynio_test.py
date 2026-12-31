#!/usr/bin/env python3
"""Dynio and the island: DynoShell's DynioService.qml as it is, and what shell.qml does when a popup gives way, with a stand-in for
the socket. usage: dynio_test.py DYNOSHELL (without our patches)      Needs PySide6."""
import json, os, shutil, subprocess, sys, tempfile
from pathlib import Path
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtCore import Property, QEventLoop, QObject, QTimer, QUrl, Signal, Slot
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QQmlComponent, QQmlEngine, QQmlExpression, qmlRegisterType

ROOT, failed = Path(__file__).resolve().parents[2], 0
STUBS = {
    "Quickshell/qmldir": "module Quickshell\nsingleton Quickshell 1.0 Quickshell.qml\n",
    "Quickshell/Quickshell.qml": 'pragma Singleton\nimport QtQuick\nQtObject { function env(name) { return "/run/dynio.sock" } }\n',
    "Quickshell/Hyprland/qmldir": "module Quickshell.Hyprland\nsingleton Hyprland 1.0 Hyprland.qml\n",
    "Quickshell/Hyprland/Hyprland.qml": "pragma Singleton\nimport QtQuick\nQtObject { signal rawEvent(var event) }\n",
}

# As Quickshell's: `connected` says how it is, not what was asked for, and nothing changes when nobody answers.
class Wire: on, calls, told, sockets, files = False, 0, "", [], []
class SplitParser(QObject): read = Signal(str)
class FileView(QObject):
    fileChanged = Signal(); changed = Signal()
    def __init__(self, parent=None): super().__init__(parent); self.kept = {}; Wire.files.append(self)
    path = Property(str, lambda s: s.kept.get("path", ""), lambda s, v: s.kept.update(path=v), notify=changed)
    preload = Property(bool, lambda s: s.kept.get("preload", True), lambda s, v: s.kept.update(preload=v), notify=changed)
    printErrors = Property(bool, lambda s: s.kept.get("printErrors", True), lambda s, v: s.kept.update(printErrors=v), notify=changed)
    watchChanges = Property(bool, lambda s: s.kept.get("watchChanges", False), lambda s, v: s.kept.update(watchChanges=v), notify=changed)
class Socket(QObject):
    connectedChanged = Signal(); changed = Signal()
    def __init__(self, parent=None): super().__init__(parent); self.up, self.where, self.reader = False, "", None; Wire.sockets.append(self)
    def call(self, on):
        Wire.calls += on
        if self.up != (on and Wire.on): self.up = not self.up; self.connectedChanged.emit()
    def read(self, reader): self.reader = reader
    path = Property(str, lambda s: s.where, lambda s, v: setattr(s, "where", v), notify=changed)
    connected = Property(bool, lambda s: s.up, call, notify=connectedChanged)
    parser = Property(QObject, lambda s: s.reader, read, notify=changed)
    @Slot(str)
    def write(self, text): what = json.loads(text); Wire.told += what["do"] + {None: "", True: " yes", False: " no"}[what.get("yes")] + ","
    @Slot()
    def flush(self): pass
for kind in (SplitParser, FileView, Socket): qmlRegisterType(kind, "Quickshell.Io", 1, 0, kind.__name__)

WORLD = """import QtQuick
Item {
    id: panel
    property string activePopup: ""
    property alias dynio: dynioBackend
    QtObject { id: island; property bool moduleOpen: false; function openModules() { moduleOpen = true } function closeModules() { moduleOpen = false } function requestSpotlightFocus() {} }
    QtObject { id: appMenuBackend; function close() {} }
    DynioService { id: dynioBackend; onShowRequested: panel.activePopup = "dynio" }
    %s
}
"""

def ok(what, seen, wanted):
    global failed
    failed += seen != wanted
    print("OK    " if seen == wanted else "FAILED", what, "" if seen == wanted else f"\n  {seen!r}\n  {wanted!r}")

def block(text, start):    # from there to the bracket that closes it
    at = text.index(start); end = text.index("{", at); deep = 0
    while True:
        deep += {"{": 1, "}": -1}.get(text[end], 0); end += 1
        if not deep: return text[at:end]

app = QGuiApplication(sys.argv)
with tempfile.TemporaryDirectory() as folder:
    work = Path(folder) / "shell"
    shutil.copytree(sys.argv[1], work, ignore=shutil.ignore_patterns(".git", "docs", "assets"))
    for patch in sorted((ROOT / "packages/dynoshell").glob("*.patch")):
        subprocess.run(["patch", "-p1", "-E", "-s", "-f", "-i", str(patch)], cwd=work, stdout=subprocess.DEVNULL)    # assets are left out
    for name, text in STUBS.items():
        (Path(folder) / "qml" / name).parent.mkdir(parents=True, exist_ok=True); (Path(folder) / "qml" / name).write_text(text)
    world = Path(folder) / "world"; world.mkdir()
    (world / "DynioService.qml").write_text((work / "components/services/DynioService.qml").read_text().replace("interval: 3000", "interval: 5"))
    entry = (work / "shell.qml").read_text()
    (world / "World.qml").write_text(WORLD % "\n".join(block(entry, start) for start in ("function togglePopup(id) {", "function closePopup() {", "onActivePopupChanged: {")))
    engine = QQmlEngine(); engine.addImportPath(str(Path(folder) / "qml"))
    made = QQmlComponent(engine, QUrl.fromLocalFile(str(world / "World.qml"))); top = made.create()
    if top is None: sys.exit(made.errorString())
    def do(code):
        run = QQmlExpression(engine.contextForObject(top), top, code); value = run.evaluate()[0]
        assert not run.hasError(), run.error().toString()
        return value
    def wait(ms):
        loop = QEventLoop(); QTimer.singleShot(ms, loop.quit); loop.exec()
    def hear(**what): Wire.told = ""; Wire.sockets[0].reader.read.emit(json.dumps(what))
    wait(600); first = Wire.calls; wait(300)
    ok("switched off, it is asked for a minute (20 times) and then left alone", (first, Wire.calls), (21, 21))
    Wire.on = True; [file.fileChanged.emit() for file in Wire.files if file.kept.get("watchChanges")]; wait(100)
    ok("it is there as soon as it starts", do("dynio.there"), True)
    hear(event="state", state="listening")
    ok("it shows itself when it listens", do("activePopup"), "dynio")
    do('togglePopup("spotlight")')
    ok("another popup ends the listening", Wire.told, "cancel,")
    hear(event="state", state="idle"); hear(event="confirm", id=1, title="Run it?"); do('togglePopup("spotlight")')
    ok("and answers its question with no", Wire.told, "confirm no,")
    hear(event="state", state="speaking"); do("closePopup()")
    ok("a click elsewhere ends it once", Wire.told, "cancel,")
print("All passed." if not failed else f"{failed} failed")
sys.exit(bool(failed))
