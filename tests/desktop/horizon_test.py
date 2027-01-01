#!/usr/bin/env python3
"""Horizon as it is, with a keyboard: what was typed is chosen and nothing older, the arrows go where one looks, Esc goes one step back, and
what is drawn for one word stays for the next. The engine has its own tests (packages/horizon). Needs PySide6: horizon_test.py"""
import json, os, shutil, sys, tempfile
from pathlib import Path
os.environ["QT_QPA_PLATFORM"] = "offscreen"; os.environ["QT_QUICK_BACKEND"] = "software"
from PySide6.QtCore import Qt, QUrl, qInstallMessageHandler
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest
SHELL = Path(__file__).resolve().parents[2] / "profile/airootfs/usr/share/dynos/shell"
WORLD = """import QtQuick
import "shell/horizon"
import "shell/horizon/Rows.js" as Rows
import "shell/look"
import "shell/look/glyphs.js" as Glyphs
import "shell/panels/Actions.js" as Actions
Item {
    id: world
    width: 900; height: 700
    property var said: []
    property var asks: []
    Look { id: look; dark: true; solid: true }
    HorizonView {
        id: view
        width: implicitWidth; height: implicitHeight
        look: look
        apps: Array.from({ length: 30 }, (x, i) => ({ id: "a" + i, name: "App " + i, source: "", plate: false, kind: i % 2 ? "Office" : "Game" }))
        onAsked: (words, only) => world.asks = world.asks.concat([words + "|" + only])
        onChosen: (hit, how) => world.said = world.said.concat([how + " " + hit.id])
        onStopped: world.said = world.said.concat(["stopped"])
        onCancelled: world.said = world.said.concat(["closed"])
    }
    function start() { view.open = true; view.opened() }
    function heard() { const s = said; said = []; return JSON.stringify(s) }
    function asked() { const s = asks; asks = []; return JSON.stringify(s) }
    function tell(words, only, answer, hits) { view.tell(words, only, JSON.parse(answer), JSON.parse(hits)) }
    function run(done) { view.run = { q: "sleep 9", text: "", done: done, code: 0 } }
    function only(what) { view.only = what }
    function text() { return view.search.text }
    function now() { return JSON.stringify([view.hit ? view.hit.id : "", view.atHome, view.signs, !!view.run, view.only, view.rows.length]) }
    function pieces() { const all = [], go = i => { for (const c of i.children) { if (c.near !== undefined && c.visible) all.push(c.item); go(c) } }; go(view); return all }
    property var kept: []
    function keep() { kept = pieces(); return kept.length }
    function same() { const now = pieces(); return now.filter(p => kept.includes(p)).length }
    function rows(what) { return JSON.stringify(eval(what)) }
    function glyphless() { return Actions.ALL.filter(a => !Glyphs.SHAPES[a[2]]).map(a => a[2]).join(" ") }
    function kindless() { return Rows.KINDS.slice(1).map(k => k[0]).filter(k => !Rows.NAMES[k] || !Rows.doings({ kind: k, id: "" }).length).join(" ") }
}
"""
failed, said = 0, []
qInstallMessageHandler(lambda kind, context, text: said.append(text))
def say(what, ok, seen=""):
    global failed
    failed += not ok; print("OK    " if ok else "FAILED", what, "" if ok else seen)
app = QGuiApplication([])
box = Path(tempfile.mkdtemp()); shutil.copytree(SHELL, box / "shell", ignore=shutil.ignore_patterns("dynoshell")); (box / "World.qml").write_text(WORLD)
view = QQuickView(); view.setSource(QUrl.fromLocalFile(str(box / "World.qml"))); world = view.rootObject()
if world is None: print("FAILED", [e.toString() for e in view.errors()]); sys.exit(1)
view.show(); view.requestActivate(); QTest.qWait(100); world.start(); QTest.qWait(400)
key = lambda k, m=Qt.NoModifier: (QTest.keyClick(view, k, m), QTest.qWait(10))
typed = lambda words: ([QTest.keyClick(view, c) for c in words], QTest.qWait(10))
hit = lambda id, kind="app", **more: dict(id=id, kind=kind, title=id, note="", **more)
tell = lambda words, hits, answer=None, only="": (world.tell(words, only, json.dumps(answer), json.dumps(hits)), QTest.qWait(10))
now, heard = lambda: json.loads(world.now()), lambda: json.loads(world.heard())

say("it opens with all apps, none of them chosen, and asks what is usual", now()[:2] == ["", True] and "|" in json.loads(world.asked()), now())
key(Qt.Key_Return); say("Return on nothing does nothing", heard() == [])
key(Qt.Key_Down); key(Qt.Key_Right); key(Qt.Key_Down); say("the arrows go through the grid", now()[0] == "app:a8", now()); key(Qt.Key_Return); say("and Return opens that one", heard() == ["open app:a8"])
tell("", [hit("app:a5"), hit("app:gone")]); key(Qt.Key_Escape); say("Esc closes it", heard() == ["closed"]); world.start(); QTest.qWait(20); key(Qt.Key_Down); say("what is usual comes first, and only what is there", now()[0] == "app:a5", now())

world.start(); world.asked(); typed("fi"); say("each letter is asked", json.loads(world.asked()) == ["f|", "fi|"])
tell("f", [hit("app:old")]); say("an answer to what was typed before is not taken", now()[0] == "", now())
key(Qt.Key_Return); say("Return before the answer waits for it", heard() == []); tell("fi", [hit("app:fire"), hit("file:/x/a", "file", path="/x/a", size=5, changed=0)]); say("and then opens the right one, once", heard() == ["open app:fire"])
key(Qt.Key_Down); say("down goes over the name of a kind", now()[0] == "file:/x/a", now()); key(Qt.Key_Return, Qt.MetaModifier); key(Qt.Key_C, Qt.MetaModifier); say("⌘↩ shows where it is, ⌘C copies", heard() == ["reveal file:/x/a", "copy file:/x/a"])
tell("fi", [hit("app:fire"), hit("app:new"), hit("file:/x/a", "file", path="/x/a", size=5, changed=0)]); say("when more is found the same one stays chosen", now()[0] == "file:/x/a", now())
key(Qt.Key_1, Qt.MetaModifier); say("⌘1 opens the first", heard() == ["open app:fire"])
key(Qt.Key_Up); key(Qt.Key_Up); key(Qt.Key_Up); key(Qt.Key_Return, Qt.MetaModifier); say("what it cannot do it does not do", heard() == [] and now()[0] == "app:fire", now())
had = world.keep(); typed("r"); tell("fir", [hit("app:fire"), hit("app:two")]); say("what was drawn stays, only its words change", had == 5 and world.same() == 3, [had, world.same()])
key(Qt.Key_Tab); say("Tab takes its name", world.text() == "app:fire", world.text())
key(Qt.Key_Escape); say("Esc takes the words away first", world.text() == "" and now()[1] and heard() == []); key(Qt.Key_Escape); say("then closes", heard() == ["closed"])

world.start(); typed("2+2"); tell("2+2", [hit("web:x", "web")], dict(kind="sum", title="4", note="2+2", value="4")); key(Qt.Key_Return); say("what was worked out comes first, and Return copies it", heard() == ["open answer"])
world.start(); world.only("sign"); tell("", [hit("sign:%d" % i, "sign", sign="x") for i in range(40)], only="sign"); QTest.qWait(50); first = now(); key(Qt.Key_Down); key(Qt.Key_Right); say("emoji are a grid", first[0] == "sign:0" and first[2] and now()[0] == "sign:14", now())
key(Qt.Key_Escape); say("Esc leaves the kind", now()[4] == "" and now()[1] and heard() == [], now())
typed("x"); world.run(False); key(Qt.Key_Escape); say("Esc stops a command that runs", heard() == ["stopped"] and not now()[3] and world.text() == "x"); world.run(True); key(Qt.Key_Escape); say("and only leaves one that is done", heard() == [] and not now()[3])

r = lambda what: json.loads(world.rows(what))
say("sizes as people say them", r("[0,999,1000,1530000,24000000000].map(Rows.size)") == ["0 bytes", "999 bytes", "1.0 KB", "1.5 MB", "24 GB"], r("[0,999,1000,1530000,24000000000].map(Rows.size)"))
say("nothing anywhere breaks it", r("[Rows.next([],-1,0,1), Rows.length([]), Rows.list(null,[],9).length, Rows.first([])]") == [-1, 0, 0, -1])
say("every action has its sign", world.glyphless() == "", world.glyphless()); say("every kind has a name and something to do", world.kindless() == "", world.kindless())
bad = [s for s in said if ".qml" in s or "Error" in s]; say("nothing complains", not bad, bad[:5])
del view; shutil.rmtree(box); print("All passed." if not failed else f"{failed} failed."); sys.exit(failed > 0)
