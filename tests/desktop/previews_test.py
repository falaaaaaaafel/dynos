#!/usr/bin/env python3
"""The windows of an app over its icon in the Dock (dock/PreviewView.qml): pointer and wheel choose one, a click takes it, its button closes it.
Needs PySide6: python3 tests/desktop/previews_test.py"""
import json, os, pathlib, sys
os.environ["QT_QPA_PLATFORM"] = "offscreen"; os.environ["QT_QUICK_BACKEND"] = "software"
from PySide6.QtCore import QPoint, QPointF, Qt, QUrl
from PySide6.QtGui import QGuiApplication, QWheelEvent
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest

SHELL = pathlib.Path(__file__).resolve().parents[2] / "profile/airootfs/usr/share/dynos/shell"
app = QGuiApplication(sys.argv[:1]); view = QQuickView(); told = []; failed = 0
view.engine().warnings.connect(lambda all: told.extend(w.toString() for w in all))
scene = f'''
import QtQuick
import "{SHELL.as_uri()}/dock"
import "{SHELL.as_uri()}/look"
Item {{
    id: scene
    width: 1280; height: 800
    property var log: []
    property int alive: 0
    Look {{ id: theme }}
    function window(i) {{ return {{ address: "0x" + i, title: "Window " + i, w: 1200, h: 800, edge: {{ side: 0, top: 0, bar: 0 }}, active: i === 0, full: false, handle: {{ n: i }}, put: i === 2, source: "", plate: false }} }}
    function show(n) {{ const all = []; for (let i = 0; i < n; ++i) all.push(window(i)); view.windows = all; view.open = true }}
    function hide() {{ view.open = false }}
    function heard() {{ const l = log; log = []; return JSON.stringify(l) }}
    function now() {{ return JSON.stringify({{ at: view.at, x: view.x, y: view.y, w: view.width, h: view.height, cards: view.laid.cards, rest: view.laid.rest, there: view.there, lively: view.lively ? view.lively.n : -1, alive: alive }}) }}
    PreviewView {{
        id: view
        x: 40; y: 300
        look: theme
        most: 1240
        from: Qt.rect(300, 740, 52, 52)
        picture: Rectangle {{ property var handle: null; color: "teal"; Component.onCompleted: scene.alive++; Component.onDestruction: scene.alive-- }}
        onPicked: address => scene.log = scene.log.concat(["picked " + address])
        onClosed: address => scene.log = scene.log.concat(["closed " + address])
        onWantedAll: scene.log = scene.log.concat(["all"])
    }}
}}'''
from PySide6.QtQml import QQmlComponent
made = QQmlComponent(view.engine()); made.setData(scene.encode(), QUrl.fromLocalFile(str(SHELL / "Scene.qml"))); root = made.create()
if root is None: print("FAILED", made.errorString()); sys.exit(1)
view.setContent(QUrl(), made, root); view.show(); QTest.qWait(200)
def say(what, good, seen=""):
    global failed; failed += not good; print("ok     " if good else "FAILED ", what, "" if good else seen)
state = lambda: json.loads(root.now()); heard = lambda: json.loads(root.heard())
def card(i, dx=0, dy=0): s = state(); c = s["cards"][i]; return QPoint(int(s["x"] + c["x"] + c["width"] / 2 + dx), int(s["y"] + s["h"] / 2 + dy))
def go(p): QTest.mouseMove(view, p); QTest.qWait(60)
def turn(p, n, parts=1):
    for _ in range(parts): app.sendEvent(view, QWheelEvent(QPointF(p), QPointF(view.mapToGlobal(p)), QPoint(), QPoint(0, 120 * n // parts), Qt.NoButton, Qt.NoModifier, Qt.NoScrollPhase, False))
    QTest.qWait(40)

say("nothing is made while it is closed", state()["alive"] == 0 and not state()["there"], state())
root.show(3); QTest.qWait(700); s = state(); say("one picture for each window, and none chosen", s["alive"] == 3 and s["at"] == -1 and s["lively"] == -1, s)
go(card(1)); s = state(); say("the one below the pointer is chosen, and only that one moves", s["at"] == 1 and s["lively"] == 1, s)
turn(card(1), -1); s = state(); say("the wheel goes on", s["at"] == 2, s); turn(card(1), -1); s = state(); say("and begins again", s["at"] == 0, s); turn(card(1), 1); say("and back", state()["at"] == 2, state())
turn(card(1), 1, 8); say("many small parts of a trackpad are one step", state()["at"] == 1, state()); turn(card(1), 1); s = state()
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, card(1)); seen = heard(); say("a click takes the one the wheel has chosen", seen == ["picked 0x0"], (seen, s))
go(card(2)); c = state()["cards"][2]; shut = QPoint(int(40 + c["x"] + c["width"] - 14), 300 + 12 + 13); go(shut)
QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, shut); seen = heard(); say("its button closes it, and does nothing else", seen == ["closed 0x2"], seen)
root.show(1); QTest.qWait(100); root.hide(); QTest.qWait(900); root.show(1); QTest.qWait(600); s = state(); say("the only one is chosen from the start", s["at"] == 0, s)
root.hide(); QTest.qWait(900); root.show(30); QTest.qWait(700); s = state(); say("too many: the rest is counted", s["rest"] and s["rest"]["count"] + len(s["cards"]) == 30 and s["w"] <= 1240, s)
p = QPoint(int(40 + s["rest"]["x"] + 30), 300 + int(s["h"] / 2)); go(p); QTest.mouseClick(view, Qt.LeftButton, Qt.NoModifier, p); seen = heard(); say("and leads to all of them", seen == ["all"], seen)
for line in told: print("FAILED", line); failed += 1
print("All passed." if not failed else f"{failed} failed."); sys.stdout.flush(); os._exit(bool(failed))
