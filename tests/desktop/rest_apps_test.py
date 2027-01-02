#!/usr/bin/env python3
"""Which apps are compressed when nobody uses them (desktop/Rest.js), and when lib/dynos/rest-app leaves one alone.
Needs PySide6: python3 tests/desktop/rest_apps_test.py"""
import json, os, pathlib, subprocess, sys, tempfile, time
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtCore import QCoreApplication, QUrl
from PySide6.QtQml import QQmlComponent, QQmlEngine
root = pathlib.Path(__file__).resolve().parents[2] / "profile/airootfs/usr"; failed = 0
app = QCoreApplication([]); engine = QQmlEngine(); part = QQmlComponent(engine)
part.setData(b'''import QtQml
import "Rest.js" as Rest
QtObject {
    property var state: ({})
    function look(windows: string, active: string, now: real): string { return JSON.stringify(Rest.look(state, JSON.parse(windows), active, now, 600)) }
    function used(now: real): string { return JSON.stringify(Rest.used(state, now, 600)) }
    function wait(now: real): real { return Rest.wait(state, now, 600) }
    function busy(pid: string, now: real, after: real): real { Rest.later(state[pid], now, after); return state[pid].again - now }
}''', QUrl.fromLocalFile(str(root / "share/dynos/shell/desktop/Scene.qml")))
it = part.create(); assert it, part.errorString()
def say(what, seen, want):
    global failed; failed += seen != want; print("OK    " if seen == want else "FAILED", what, "" if seen == want else f"{seen}, not {want}")
def look(windows, active, now): return json.loads(it.look(json.dumps([{"pid": p, "address": a} for p, a in windows]), active, now))
two = [(10, "0xa"), (20, "0xb"), (20, "0xc")]
say("a new window is a used one", look(two, "0xa", 1000), [])
say("not before its time", look(two, "0xa", 1599), [])
say("the one that nobody touched, and not the one in front", look(two, "0xa", 1600), ["20"])
say("the one in front is among the used", json.loads(it.used(1600)), ["10"])
say("the next turn is the one of the next app", (it.wait(1100), it.wait(1600), it.wait(5000)), (500, 0, 0))
say("any window of an app counts for it", look(two, "0xc", 1700), [])
say("the one that was in front was used until it was left", (look(two, "0xc", 2299), it.wait(2299)), ([], 1))
say("and then it is its turn", look(two, "0xc", 2300), ["10"])
say("one that is in front for long is a used one without another look", json.loads(it.used(9000)), ["20"])
say("one that works is asked less and less often", [it.busy("10", 2300, 600000) for _ in range(6)], [60000, 120000, 240000, 480000, 600000, 600000])
say("and never counts as used for it", (look(two, "0xc", 2400), json.loads(it.used(2950))), ([], ["20"]))
say("a clock that was set back does not hold it for ever", (look(two, "0xc", 1000), look(two, "0xc", 1599), look(two, "0xc", 1600)), ([], [], ["10"]))
say("who is gone is forgotten", (look(two[1:], "0xc", 2300), json.loads(it.used(2300))), ([], ["20"]))
say("and comes back as a new one", look(two, "0xc", 9000), [])
say("no window of a process, no app, and nothing to wait for", (look([(-1, "0xd"), (0, "0xe")], "", 9999), it.wait(9999)), ([], -1))

# The real Rest.qml between a compositor and a tool that are played here.
stub = pathlib.Path(tempfile.mkdtemp(prefix="dynos-rest-apps-")) / "Quickshell/Io"; stub.mkdir(parents=True)
(stub / "qmldir").write_text("module Quickshell.Io\nProcess 1.0 Process.qml\n"); (stub / "Process.qml").write_text("import QtQml\nQtObject { property var command; property bool running; signal exited(int code) }\n")
engine.addImportPath(str(stub.parents[1])); part = QQmlComponent(engine)
part.setData(b'''import QtQuick
Item {
    id: scene
    property var compositor: QtObject { property var windows: []; property string active: "" }
    property int looks: 0
    property var turn; property var work
    Rest { id: rest; compositor: scene.compositor; after: 400; breath: 40 }
    Component.onCompleted: { turn = Array.from(rest.data).find(d => d.objectName === "turn"); work = Array.from(rest.data).find(d => d.objectName === "work") }
    Connections { target: scene.turn; ignoreUnknownSignals: true; function onTriggered() { scene.looks++ } }
    function show(windows: string, active: string) { compositor.windows = JSON.parse(windows); compositor.active = active }
    function front(active: string) { compositor.active = active }
    function end(code: int) { work.running = false; work.exited(code) }
    function seen(): string { return JSON.stringify([turn.running, work.running, work.running ? work.command.slice(3) : []]) }
}''', QUrl.fromLocalFile(str(root / "share/dynos/shell/desktop/Scene.qml")))
scene = part.create(); assert scene, part.errorString()
def after(ms):
    end = time.time() + ms / 1000
    while time.time() < end: app.processEvents(); time.sleep(.005)
    return json.loads(scene.seen())
tool = "/usr/local/lib/dynos/rest-app"; three = json.dumps([{"pid": p, "address": a} for p, a in ((10, "0xa"), (20, "0xb"), (30, "0xc"))])
say("without a window no timer runs", after(60), [False, False, []])
scene.show(three, "0xa"); say("with windows one waits", after(200), [True, False, []]); say("and looks at nothing meanwhile", scene.property("looks"), 0)
scene.front("0xb"); say("the one that nobody touched is compressed, those that are used are named", after(290), [False, True, [tool, "30", "10", "20"]])
say("by one look", scene.property("looks"), 1)
scene.end(0); say("then the timer waits for the one that was left later", after(20), [True, False, []])
say("and it is its turn", after(250), [False, True, [tool, "10", "20"]])
scene.front("0xa"); say("who comes back to it stops it at once", json.loads(scene.seen())[1], False)
scene.end(15); say("the one that was left for it waits its time", after(200), [True, False, []]); say("no longer", after(300), [False, True, [tool, "20", "10"]])
scene.end(3); say("it works: later", after(200), [True, False, []]); say("but then", after(300), [False, True, [tool, "20", "10"]])
scene.end(0); looks = scene.property("looks"); say("all that could be compressed is: no timer", after(600), [False, False, []]); say("and no look", scene.property("looks"), looks)
scene.show("[]", ""); say("nothing is left", after(60), [False, False, []])
tool = str(root / "local/lib/dynos/rest-app")
say("a process without a group of its own is left alone", subprocess.run([tool, "1"]).returncode, 1)
say("so is one that is gone", subprocess.run([tool, "999999999"]).returncode, 1)
sys.exit(failed > 0)
