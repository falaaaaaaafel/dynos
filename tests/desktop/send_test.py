#!/usr/bin/env python3
"""Send to Device: the panel with stand-ins for the two programs that find and send. Who is in the list and as what, every state of a
sending, that a second click stops it, and what it says when nobody can be found. Needs PySide6."""
import json, os, pathlib, shutil, sys, tempfile
os.environ["QT_QPA_PLATFORM"] = "offscreen"; os.environ["QT_QUICK_BACKEND"] = "software"
from PySide6.QtCore import QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest

shell = pathlib.Path(__file__).resolve().parents[2] / "profile/airootfs/usr/share/dynos/shell"; failed = 0; J = json.dumps
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

box = tempfile.TemporaryDirectory(prefix="send-test-"); stage = pathlib.Path(box.name)
for part in ("kit", "look", "physics"): shutil.copytree(shell / part, stage / part)
(stage / "panels").mkdir(); shutil.copy(shell / "panels/SendTo.qml", stage / "panels")
for name, text in {
    "stubs/Quickshell/qmldir": "module Quickshell\nsingleton Quickshell 1.0 Quickshell.qml\n",
    "stubs/Quickshell/Quickshell.qml": "pragma Singleton\nimport QtQuick\nQtObject { function iconPath(name, other) { return '' } function env(name) { return '' } }\n",
    "stubs/Quickshell/Io/qmldir": "module Quickshell.Io\nProcess 1.0 Process.qml\nSplitParser 1.0 SplitParser.qml\nFileView 1.0 FileView.qml\nsingleton Running 1.0 Running.qml\n",
    "stubs/Quickshell/Io/Running.qml": "pragma Singleton\nimport QtQuick\nQtObject { property var list: [] }\n",
    "stubs/Quickshell/Io/FileView.qml": "import QtQuick\nItem { property string path }\n",
    "stubs/Quickshell/Io/SplitParser.qml": "import QtQuick\nQtObject { signal read(string data) }\n",
    # It says what the test says, and ends when it is told to.
    "stubs/Quickshell/Io/Process.qml": """import QtQuick
import Quickshell.Io
Item { id: p; property var command; property bool running; property bool stdinEnabled; property var stdout; signal exited(int code, int status)
    property bool was: false
    function look() { if (running && !was) { was = true; Running.list = Running.list.concat([p]) } else if (!running && was) { was = false; Running.list = Running.list.filter(o => o !== p); exited(15, 0) } }
    onRunningChanged: look(); Component.onCompleted: look()
    function end(code) { was = false; Running.list = Running.list.filter(o => o !== p); exited(code, 0) } }
""",
    "panels/Sheet.qml": "import QtQuick\nItem { property bool open: false; property var desk; property var buttons: []; function show() { open = true } function close() { open = false } }\n",
    "panels/Stage.qml": """import QtQuick
import Quickshell.Io
import "../look"
Rectangle { width: 460; height: 330; color: "white"
    Look { id: paint; dark: false; solid: true }
    SendTo { id: panel; anchors.fill: parent; desk: ({ look: paint }) }
    function plain(p) { return p.command[0] === "sh" ? ["dynos-localsend", "browse"] : p.command }
    function named(words) { return Running.list.find(p => plain(p).join(" ").startsWith(words)) }
    function line(words, said) { named(words).stdout.read(said) }
    function done(words, code) { named(words).end(code) }
    function running() { return JSON.stringify(Running.list.map(plain)) }
    function open(paths) { panel.send(JSON.parse(paths)) }
    function shut() { panel.close() }
    function people() { return JSON.stringify(panel.people) }
    function stateOf(id) { const s = panel.steps[id]; return s ? s.state + " " + s.text + " " + Math.round(s.part * 100) : "" }
    function give(id) { panel.give(id) }
    function words() { const out = []; (function look(o) { if (!o.visible) return; if (o.text !== undefined && o.text !== "" && o.textFormat !== undefined) { out.push(o.text); if (o.textFormat !== Text.PlainText) out.push("NOT PLAIN: " + o.text) } for (const c of o.children || []) look(c) })(panel); return JSON.stringify(out) }
    function buttons() { return JSON.stringify(panel.buttons.map(b => b.text)) }
    function press(n) { panel.buttons[n].run() }
    function later() { panel.alone = true }
    function wrong() { return panel.wrong }
}
"""}.items():
    (stage / name).parent.mkdir(parents=True, exist_ok=True); (stage / name).write_text(text)

app = QGuiApplication(sys.argv[:1]); view = QQuickView(); told = []
view.engine().addImportPath(str(stage / "stubs")); view.engine().warnings.connect(lambda all_: told.extend(w.toString() for w in all_))
view.setSource(QUrl.fromLocalFile(str(stage / "panels/Stage.qml"))); s = view.rootObject()
if not s: sys.exit("FAILED it does not load: " + "; ".join(e.toString() for e in view.errors()))
view.show()
def read(what): QTest.qWait(30); return json.loads(what)

ok("nothing runs while it is closed", read(s.running()) == [])
s.open(J(["/a/holiday.jpg", "/a/b c"]))
ok("open, both look", sorted(read(s.running())) == [["dynos-localsend", "browse"], ["dynos-quickshare", "browse"]], s.running())
ok("... and it says so", "Looking for devices nearby…" in read(s.words()) and "2 items" in read(s.words()), s.words())
s.later(); ok("after a while it says what to do on the other side", any("Open LocalSend on the other device, with both on the same Wi-Fi" in w for w in read(s.words())), s.words())
key = "192.168.1.7:53317/" + "AB" * 32
s.line("dynos-localsend browse", J({"receivers": [{"id": key, "name": "<b>Fresh</b> Mango", "kind": "mobile", "model": "iPhone"}, {"id": "2", "name": "Studio", "kind": "desktop", "model": ""}]}))
s.line("dynos-quickshare browse", J({"receivers": [{"id": "10.0.0.4:1", "name": "Pixel"}]}))
ok("one list of both", [(p["name"], p["kind"]) for p in read(s.people())] == [("<b>Fresh</b> Mango", "Phone"), ("Studio", "Computer"), ("Pixel", "Quick Share")], s.people())
words = read(s.words()); ok("names are only text, and say what each is", {"<b>Fresh</b> Mango", "Phone", "Computer", "Quick Share"} <= set(words) and not any("NOT PLAIN" in w for w in words), words)

s.give(key); ok("it sends the files, with who and where", ["dynos-localsend", "send", key, "<b>Fresh</b> Mango", "/a/holiday.jpg", "/a/b c"] in read(s.running()), s.running())
ok("... and waits", s.stateOf(key) == "waits Waiting… 0", s.stateOf(key))
s.line("dynos-localsend send", J({"waiting": True})); s.line("dynos-localsend send", J({"accepted": True, "sent": 30, "total": 120})); ok("progress", s.stateOf(key) == "goes Sending… 25", s.stateOf(key))
s.give(key); ok("a double click does not stop it", s.stateOf(key) == "goes Sending… 25")
s.line("dynos-localsend send", J({"done": True})); s.done("dynos-localsend send", 0); ok("sent", s.stateOf(key) == "done Sent 100", s.stateOf(key))
s.give(key); ok("... and not a second time", len(read(s.running())) == 2, s.running())
for said, want, wrong in (({"error": "Studio declined.", "why": "declined"}, "no Declined 0", ""), ({"error": "Studio stopped it.", "why": "stopped"}, "no Stopped there 0", ""), ({"error": "Studio does not answer."}, "no Not sent 0", "Studio does not answer.")):
    s.give("2"); s.line("dynos-localsend send", J(said)); s.done("dynos-localsend send", 1); ok(want[3:-2], s.stateOf("2") == want and s.wrong() == wrong, (s.stateOf("2"), s.wrong()))
s.give("2"); ok("once more: what went wrong is forgotten", s.wrong() == "" and s.stateOf("2") == "waits Waiting… 0"); QTest.qWait(950)
s.give("2"); ok("a second click stops it", s.stateOf("2") == "no Canceled 0" and len(read(s.running())) == 2, (s.stateOf("2"), s.running()))
s.give("quick:10.0.0.4:1"); ok("an Android phone gets it with Quick Share", ["dynos-quickshare", "send", "10.0.0.4:1", "Pixel", "/a/holiday.jpg", "/a/b c"] in read(s.running()), s.running())
s.line("dynos-quickshare send", J({"code": "1234"})); ok("... both show the code", s.stateOf("quick:10.0.0.4:1") == "waits Code 1234 0", s.stateOf("quick:10.0.0.4:1"))
s.line("dynos-quickshare send", J({"done": True})); s.done("dynos-quickshare send", 0)

s.shut(); ok("closed, nobody looks any more", read(s.running()) == [], s.running())
s.open(J(["/a/holiday.jpg"])); ok("open again: nobody from before, and the name of the file", read(s.people()) == [] and "holiday.jpg" in read(s.words()), s.words())
s.line("dynos-localsend browse", J({"error": "LocalSend is off."})); s.done("dynos-localsend browse", 1)
ok("off: it says so, and can be turned on here", "LocalSend is off." in read(s.words()) and read(s.buttons()) == ["Turn On LocalSend", "Done"], (s.words(), s.buttons()))
s.press(0); ok("... it is turned on", ["dynos-localsend", "on"] in read(s.running()) and "Turning LocalSend on…" in read(s.words()), (s.running(), s.words()))
s.done("dynos-localsend on", 0); QTest.qWait(3100); ok("... and looks again", ["dynos-localsend", "browse"] in read(s.running()) and read(s.buttons()) == ["Done"] and "Looking for devices nearby…" in read(s.words()), (s.running(), s.words()))
s.shut(); s.open(J(["/a/holiday.jpg"])); s.line("dynos-localsend browse", J({"error": "LocalSend is not installed."})); s.done("dynos-localsend browse", 0); s.later(); QTest.qWait(3100); words = read(s.words())
ok("without LocalSend: only Quick Share, and no word of an error", read(s.running()) == [["dynos-quickshare", "browse"]] and read(s.buttons()) == ["Done"] and any("Open Quick Share on the Android phone" in w for w in words) and not any("LocalSend" in w for w in words), (s.running(), words))
s.line("dynos-quickshare browse", J({"receivers": [{"id": "10.0.0.4:1", "name": "Pixel"}]})); ok("... and a phone is found", "Pixel" in read(s.words()), s.words())
ok("no warning", not told, told[:4])
print(f"{failed} failed." if failed else "All passed."); sys.stdout.flush(); os._exit(failed > 0)
