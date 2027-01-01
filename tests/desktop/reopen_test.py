#!/usr/bin/env python3
"""What is open is written down so that it is back after a restart: what counts, what is left out, and where each window goes.
Needs PySide6, and Lua 5.4 or newer for what the compositor does: LUA=lua python3 tests/desktop/reopen_test.py"""
import json, os, pathlib, shutil, subprocess, sys, tempfile
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtCore import QCoreApplication, QUrl
from PySide6.QtQml import QQmlComponent, QQmlEngine

here = pathlib.Path(__file__).resolve().parent; system = here.parents[1] / "profile/airootfs/usr/share/dynos"; failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

app = QCoreApplication([]); engine = QQmlEngine(); part = QQmlComponent(engine)
part.setData(f'''import QtQml
import "{(system / "shell/desktop").as_uri()}/Reopen.js" as Reopen
QtObject {{ function run(text) {{ return JSON.stringify(eval(text)) }} }}'''.encode(), QUrl.fromLocalFile("/tmp/x.qml"))
js = part.create(); assert js, part.errorString()
def run(text, **given):
    said = js.run("(() => { " + "".join(f"const {k} = {json.dumps(v)}; " for k, v in given.items()) + "return " + text + " })()")
    assert said is not None, text
    return json.loads(said) if said else None

# ---- the files of a command
files = lambda *words, own=(): run("Reopen.filesOf(words, own)", words=words, own=own)
ok("a file that was opened with an app", files("/usr/bin/writer", "/home/a/Letter.odt") == ["/home/a/Letter.odt"])
ok("as an address, with a space", files("writer", "file:///home/a/My%20Letter.odt") == ["/home/a/My Letter.odt"])
ok("a broken address is no file", files("writer", "file:///home/%zz") == [])
ok("an option's path is not opened", files("app", "--profile", "/home/a/.p", "-c", "/home/a/x") == [] and files("app", "--log=/home/a/x") == [])
ok("but it is after an option that the app always has", files("soffice.bin", "--writer", "/home/a/x.odt", own=["libreoffice", "--writer"]) == ["/home/a/x.odt"])
ok("the parts of the program are not", files("electron", "/usr/lib/app/app.asar", "/opt/x/main.js", "/home/a/b.txt") == ["/home/a/b.txt"])

# ---- what is open
def window(name, number, **more):
    return {**{"address": f"0x{number:x}", "class": name, "title": name, "pid": number, "mapped": True, "stableId": f"{number:x}", "monitor": 0, "at": [100, 50], "size": [800, 600],
               "workspace": {"id": 1, "name": "1"}, "fullscreen": 0, "pinned": False, "floating": True, "focusHistoryID": 0}, **more}
ABOUT = '''({ idOf: w => w.class === "nobody" ? "" : w.class, filesOf: (id, pid) => ["/f" + pid], stateOf: (id, pid) => id === "org.dynos.Vault" ? "/s" + pid : "",
    screens: [{ id: 0, name: "eDP-1", x: 0, y: 0 }, { id: 1, name: "HDMI-A-1", x: 1440, y: 0 }], was: { "0x5": [7, 8, 300, 200] } })'''
apps = lambda *clients: run(f"Reopen.apps(clients, {ABOUT})", clients=clients)
two = apps(window("b", 9, pid=4, focusHistoryID=1), window("a", 3), window("b", 2, pid=4, focusHistoryID=2))
ok("one app with its windows in the order they were opened", [(a["id"], [w["z"] for w in a["windows"]]) for a in two] == [("b", [2, 0]), ("a", [1])], two)
ok("a place", two[1]["windows"][0] == {"class": "a", "x": 100, "y": 50, "w": 800, "h": 600, "screen": "eDP-1", "desk": "1", "z": 1, "last": 0}, two[1])
ok("an app that runs twice is there twice", len(apps(window("q", 1), window("q", 2))) == 2)
ok("one program that is two apps opens its files once", [a["files"] for a in apps(window("w", 1), window("c", 2, pid=1))] == [["/f1"], []])
ok("on the second screen, counted from its corner", (lambda w: (w["x"], w["screen"]))(apps(window("a", 1, monitor=1, at=[1500, 50]))[0]["windows"][0]) == (60, "HDMI-A-1"))
full = apps(window("a", 5, fullscreen=2, at=[0, 0], size=[1440, 900]))[0]["windows"][0]
ok("full screen, and the box it had before", full["full"] and [full[k] for k in "xywh"] == [7, 8, 300, 200], full)
ok("in the Dock", apps(window("a", 1, workspace={"id": -98, "name": "special:hidden"}))[0]["windows"][0]["away"])
ok("nobody can start it", apps(window("nobody", 1), window("", 2)) == [])
ok("no private page, no film out of a page, no drop-down terminal", apps(window("firefox", 1, title="X — Mozilla Firefox Private Browsing"), window("firefox", 2, title="Picture-in-Picture"), window("org.dynos.Quantum", 3, title="Drop-down Quantum")) == [])
ok("titles are written nowhere", "title" not in json.dumps(two))

# ---- what of it comes back
place = lambda last=0, **more: {"class": "x", "x": 1, "y": 2, "w": 300, "h": 200, "screen": "eDP-1", "desk": "1", "z": 0, "last": last, **more}
kept = lambda tries={}, **some: {"session": "1", "desktop": 3, "tries": tries, "apps": [{"id": k, "files": [], "state": "", "windows": v} for k, v in some.items()]}
plan = lambda what: run("Reopen.plan(kept)", kept=what)
p = plan(kept(a=[place(4)], b=[place(2), place(0)], c=[place(1)]))
ok("the app with the keyboard first, then as they were used", [a["id"] for a in p["apps"]] == ["b", "c", "a"] and p["desktop"] == 1, p)
ok("one window is in front", [w.get("front", False) for a in p["apps"] for w in a["windows"]] == [False, True, False, False])
ok("nothing is in front of the desktop when it was in the Dock", not any("front" in w for a in plan(kept(a=[place(0, away=True)]))["apps"] for w in a["windows"]))
# Desktops without a window are gone after a restart. Who had the only window on the second one would otherwise start there for ever.
desks = lambda p: {a["id"]: [w["desk"] for w in a["windows"]] for a in p["apps"]}
p = plan({**kept(a=[place(0, desk="2")], b=[place(1, desk="special:hidden", away=True)]), "desktop": 2})
ok("the only desktop with windows is the first", desks(p) == {"a": ["1"], "b": ["special:hidden"]} and p["desktop"] == 1, p)
ok("an empty desktop is not where it starts", plan({**kept(a=[place(0, desk="2")]), "desktop": 3})["desktop"] == 1)
p = plan({**kept(a=[place(0, desk="4"), place(3, desk="2")], b=[place(1, desk="10")], c=[place(2, desk="web")]), "desktop": 4})
ok("the others keep their order, without a gap", desks(p) == {"a": ["2", "1"], "b": ["3"], "c": ["web"]} and p["desktop"] == 2, p)
p = plan(kept({"a": 2, "b": 1, "gone": 1}, a=[place()], b=[place(1)]))
ok("twice in a row it ended right away: not again", [a["id"] for a in p["apps"]] == ["b"] and p["skipped"] == ["a"] and p["tries"] == {"b": 1}, p)
ok("and the time after that it may", plan(kept({}, a=[place()]))["skipped"] == [])
ok("half a file or nothing", plan({})["apps"] == [] and plan({"apps": [None, {"id": "a"}, {"id": "a", "windows": []}, {"id": "b", "windows": [{"class": "b"}]}]})["apps"] == [])
whole = run('Reopen.whole([{ id: "a", windows: [] }], [{ id: "a" }, { id: "b" }])')
ok("one that has yet to come stays written down", [(a["id"], a.get("waits", False)) for a in whole] == [("a", False), ("b", True)], whole)
a = run("Reopen.ahead(app)", app={"id": "a", "windows": [place(3), place(1), place(0, away=True)]})
ok("asked for in the Dock before it is there: above the others", [w["front"] for w in a["windows"]] == [False, True, False] and a["windows"][0]["z"] > 1000, a)

# ---- the screens of today
SCREENS = [{"name": "eDP-1", "width": 1440, "height": 900}]
placed = lambda screens=SCREENS, **more: run("Reopen.placed(place, screens)", place=place(**more), screens=screens)
ok("as it was", {k: placed()[k] for k in ("x", "y", "w", "h", "desk")} == {"x": 1, "y": 2, "w": 300, "h": 200, "desk": "1"} and "screen" not in placed())
ok("the big screen is gone: smaller, and within reach", (lambda p: p["w"] == 1440 and p["h"] == 900 and p["x"] <= 1360 and p["y"] <= 820)(placed(screen="HDMI-A-1", x=3000, y=1500, w=2000, h=1200)))
ok("far to the left is still within reach", placed(x=-900)["x"] == -220)
ok("two screens: which one", placed(SCREENS + [{"name": "HDMI-A-1", "width": 1920, "height": 1080}], screen="HDMI-A-1")["screen"] == "HDMI-A-1")
ok("a desktop with a name", placed(desk="web")["desk"] == "name:web" and placed(desk="special:hidden")["desk"] == "special:hidden")
ok("as Lua, and nothing gets out of the text", run("Reopen.lua(value)", value=[{"class": 'a"]] \\ os.exit()\n', "x": 1.6, "full": True}]) == '{ { class = "a\\"]] \\\\ os.exit() ", x = 2, full = true } }', run("Reopen.lua(value)", value=[{"class": 'a"]] \\ os.exit()\n', "x": 1.6, "full": True}]))

# ---- the compositor
lua = os.environ.get("LUA") or shutil.which("lua")
if not lua: print("no Lua here: what the compositor does was not tried"); sys.exit(bool(failed))
SCRIPT = r'''
local function at(x, z, more) local p = { class = "a", x = x, y = 1, w = 300, h = 200, desk = "1", z = z } for k, v in pairs(more or {}) do p[k] = v end return p end
DYNOS_REOPEN.expect("a", { at(10, 3, { front = true }) })
local a = come("a")
ok("the one in front comes to its place and has the keyboard", a.move[1] == 10 and a.size[1] == 300 and a.float and a.workspace == "1" and active == a, a.workspace)
DYNOS_REOPEN.expect("b.c", { at(20, 5), at(30, 1, { desk = "2" }), at(40, 0, { full = true }) })
local b = come("b.c")
ok("one that lay above is above, and has not the keyboard", line() == "a1 b.c2" and active == a, line())
local c = come("b.c")
ok("the second window has its own place, below", c.move[1] == 30 and c.workspace == "2 silent" and line() == "b.c3 a1 b.c2", line())
local d = come("b.c")
ok("full screen is allowed to have the keyboard, and gives it back", d.fullscreen and d.no_initial_focus == false and active == a, active and active.class)
local e = come("b.c")
ok("a fourth has no place: it opens as always, in front", e.move == nil and active == e and line():match("b.c5$"), line())
ok("a dot in a name is a dot", #matching("bxc") == 1, #matching("bxc"))
DYNOS_REOPEN.expect("d", { at(50, 4) })
local f = come("d")
ok("one that somebody opened meanwhile stays above, and keeps the keyboard", active == e and line() == "b.c4 b.c3 a1 d6 b.c2 b.c5", line())
ok("nothing calls for the keyboard meanwhile", f.focus_on_activate == false)
DYNOS_REOPEN.expect("e", { at(60, 100004, { front = true }) })
local g = come("e")
ok("somebody works already: the keyboard stays with them", active == e and g.no_initial_focus, active.class)
DYNOS_REOPEN.expect("a", { at(1, 1) }); DYNOS_REOPEN.expect("a", {})
ok("a row can be taken back", come("a").move == nil)
DYNOS_REOPEN.expect("a", { at(1, 1) })
later()
ok("after a while everything is as before", DYNOS_REOPEN == nil and rest() == 0 and come("a").move == nil, rest())
'''
CLICK = r'''
local p = { class = "a", x = 1, y = 1, w = 300, h = 200, desk = "1", z = 1 }
DYNOS_REOPEN.expect("a", { p, p })
local a = come("a"); local b = come("a")
focus(b, (1 << 1) | (1 << 4))
DYNOS_REOPEN.expect("c", { { class = "c", x = 1, y = 1, w = 300, h = 200, desk = "1", z = 9, front = true } })
come("c")
ok("after a click the one that was in front no longer takes the keyboard", active == b, active.class)
go(b)
DYNOS_REOPEN.expect("a", { p })
come("a")
ok("one that is gone meanwhile disturbs nobody", line() == "a1 a4 c3" or line() == "a4 a1 c3", line())
DYNOS_REOPEN.finish()
ok("over", DYNOS_REOPEN == nil and rest() == 0)
'''
for script in SCRIPT, CLICK:
    with tempfile.NamedTemporaryFile("w", suffix=".lua") as f:
        f.write(script); f.flush()
        done = subprocess.run([lua, here / "reopen.lua", system / "reopen.lua", f.name], capture_output=True, text=True)
    print(done.stdout, end=""); failed += done.stdout.count("FAILED") + bool(done.returncode)
    if done.returncode: print("FAILED", done.stderr[-800:])
sys.exit(bool(failed))
