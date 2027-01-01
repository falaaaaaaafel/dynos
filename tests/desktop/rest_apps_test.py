#!/usr/bin/env python3
"""Which apps are compressed when nobody uses them (desktop/Rest.js), and when lib/dynos/rest-app leaves one alone.
Needs PySide6: python3 tests/desktop/rest_apps_test.py"""
import json, os, pathlib, subprocess, sys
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
say("any window of an app counts for it", look(two, "0xc", 1700), [])
say("the one that was left waits from then on", look(two, "0xc", 2199), [])
say("and then it is its turn", look(two, "0xc", 2200), ["10"])
say("who is gone is forgotten", (look(two[1:], "0xc", 2300), json.loads(it.used(2300))), ([], ["20"]))
say("and comes back as a new one", look(two, "0xc", 9000), [])
say("no window of a process, no app", look([(-1, "0xd"), (0, "0xe")], "", 9999), [])
tool = str(root / "local/lib/dynos/rest-app")
say("a process without a group of its own is left alone", subprocess.run([tool, "1"]).returncode, 1)
say("so is one that is gone", subprocess.run([tool, "999999999"]).returncode, 1)
sys.exit(failed > 0)
