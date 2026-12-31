#!/usr/bin/env python3
"""The one clock of everything that moves (physics/Beat.js): even steps, whatever the program's own times say, and the same time for
all in one picture. Then the parts as they are (Body.qml, Beat.qml, Pulse.qml) in a window. Needs PySide6: python3 tests/desktop/beat_test.py"""
import os, sys, tempfile
from pathlib import Path
os.environ["QT_QPA_PLATFORM"] = "offscreen"
from PySide6.QtCore import QObject, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQml import QJSEngine
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest
PHYSICS = Path(__file__).resolve().parents[2] / "profile/airootfs/usr/share/dynos/shell/physics"
app = QGuiApplication([]); failed = 0
def ok(what, good, seen=""): global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
WORLD = """
var made = () => { %s; return { next: next, now: now, seconds: seconds, drawn: drawn, rate: () => 1 / period } }, r = 1
function chance() { r = r * 16807 %% 2147483647; return r / 2147483647 }
// `many` pictures of a screen of `hz`, each a little late; two things move, the second is asked later. `gone`: how many are left out
function run(B, hz, late, many, gone) {
    let a = B.now(), b = B.now(), before = 0, at = 0, steps = [], apart = 0
    for (let k = 0; k < many; k++) {
        at += chance() < gone ? 2 : 1; const t = at / hz + chance() * late
        a = B.next(a, k ? t - before : 0); const s = B.seconds(); b = B.next(b, k ? t - before + chance() * late : 0)
        apart += B.seconds() !== s || a !== b; steps.push(s * hz); before = t
    }
    return { steps: steps, apart: apart, all: steps.reduce((x, y) => x + y), at: at, rate: B.rate(), least: Math.min(...steps), most: Math.max(...steps), long: steps.filter(s => s > 1.5).length }
}
// A timer of 16 ms beside a screen that draws every 16.67 ms: how far does the thing go from one picture to the next?
function beside(tells) {
    const B = made(), way = []; let a = B.now(), x = 0, was = 0, draw = 0, tick = 0, window = 0
    for (let ms = 0; ms < 10000; ms += 0.25) {
        if (ms >= tick * 16 + chance()) { a = B.next(a, tick ? 0.016 : 0); x += B.seconds() * 60; tick++ }
        if (ms >= draw * 1000 / 60 + 3) { if (tells) window = B.drawn(window, ms); if (draw++ > 3) way.push(x - was); was = x }
    }
    return { uneven: way.filter(w => Math.abs(w - 1) > 0.01).length, of: way.length }
}
""" % (PHYSICS / "Beat.js").read_text().replace(".pragma library", "")
js = QJSEngine(); r = js.evaluate(WORLD); assert not r.isError(), r.toString()
def run(code):
    v = js.evaluate(code); assert not v.isError(), v.toString() + " in " + code
    return v.toVariant()
near = lambda a, b: abs(a - b) < 1e-6
s = run("run(made(), 60, 0.006, 600, 0)"); ok("a program that is up to 6 ms late still moves in even steps", near(s["least"], 1) and near(s["most"], 1), s["most"]); ok("and two things are at the same time in every picture", s["apart"] == 0, s["apart"])
s = run("run(made(), 60, 0.004, 2000, 0.1)"); ok("a picture that is left out now and then is no leap", s["long"] < 100 and s["all"] / s["at"] > 0.9, (s["long"], s["all"] / s["at"]))
s = run("run(made(), 30, 0.004, 300, 0)"); ok("on a computer that is too busy for all of them it is not half as slow", s["all"] / 300 > 0.9 and round(s["rate"]) == 60, (s["all"] / 300, s["rate"]))
for hz in 50, 75, 120, 144: s = run(f"run(made(), {hz}, 0.001, 400, 0)"); ok(f"a screen of {hz} Hz is found out", round(s["rate"]) == hz, s["rate"])
s = run("(() => { const B = made(); let a = B.next(B.now(), 0); a = B.next(a, 0.016); a = B.next(a, 5); return B.seconds() })()"); ok("after five seconds of standstill it goes on from where it was", s < 0.034, s)
a, b = run("beside(true)"), run("beside(false)"); ok(f"with several windows Qt ticks twice in some pictures ({b['uneven']} of {b['of']}): a window that says when it draws makes that even", b["uneven"] > 10 and a["uneven"] <= 1, a)
with tempfile.TemporaryDirectory() as box:
    (Path(box) / "Scene.qml").write_text(f"""import QtQuick
import "{PHYSICS.as_uri()}"
Item {{
    id: scene; width: 300; height: 200
    property var way: []
    property int drew: pulse.last
    Pulse {{ id: pulse }}
    Body {{ id: x_; fine: 0.001 }} Body {{ id: y_; fine: 0.001 }}
    property var held: [x_, y_]
    Rectangle {{ width: 40; height: 40; x: x_.value; y: y_.value; onYChanged: scene.way.push([x_.value, y_.value]) }}
    function go() {{ way = []; x_.goal = 200; y_.goal = 100 }}
    function off() {{ let most = 0; for (const w of way) most = Math.max(most, Math.abs(w[0] - 2 * w[1])); return [way.length, most, x_.value, y_.value] }}
}}
""")
    view = QQuickView(); view.setSource(QUrl.fromLocalFile(box + "/Scene.qml")); scene = view.rootObject()
    if scene is None: print("FAILED", [e.toString() for e in view.errors()]); sys.exit(1)
    view.show(); QTest.qWait(200); scene.go(); QTest.qWait(2500); many, most, x, y = scene.off().toVariant()
    ok("two springs of one thing go a straight way, and arrive", many > 5 and most < 0.01 and (x, y) == (200, 100), (many, most, x, y))
    ok("the window is heard", scene.property("drew") > 5, scene.property("drew"))
    ok("and at the end no clock runs", not any(o.inherits("QQuickFrameAnimation") and o.property("running") for o in scene.findChildren(QObject)))
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
