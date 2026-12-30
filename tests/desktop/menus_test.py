#!/usr/bin/env python3
"""Reads menus as busctl prints them (menus/AppMenus.js) and joins them with those of the desktop (menus/Menus.js). Needs PySide6."""
import json, os, re, sys
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

app, js, failed = QCoreApplication([]), QJSEngine(), 0
base = os.path.dirname(os.path.abspath(__file__)) + "/../../profile/airootfs/usr/share/dynos/shell/menus/"
for name in ("AppMenus.js", "Menus.js"):
    result = js.evaluate(re.sub(r"^\.pragma.*$", "", open(base + name, encoding="utf-8").read(), flags=re.M))
    assert not result.isError(), f"{name}: {result.toString()}"

def ok(what, seen, wanted):
    global failed
    good = seen == wanted
    failed += not good
    print("OK    " if good else "FAILED", what, "" if good else f"\n  {seen}\n  {wanted}")
def run(code):
    value = js.evaluate(f"JSON.stringify({code})")
    assert not value.isError(), value.toString()
    return json.loads(value.toString()) if value.isString() else None
v = lambda kind, data: {"type": kind, "data": data}
node = lambda number, properties, *children: v("(ia{sv}av)", [number, {k: v("s", x) if isinstance(x, str) else v("b", x) if isinstance(x, bool) else v("i", x) if isinstance(x, int) else v("aas", x) for k, x in properties.items()}, list(children)])

layout = {"type": "u(ia{sv}av)", "data": [7, [0, {}, [
    node(1, {"label": "_File", "children-display": "submenu"},
         node(2, {"label": "New _Tab", "shortcut": [["Control", "t"]]}), node(3, {"type": "separator"}), node(4, {"type": "separator"}),
         node(5, {"label": "Save Page _As...", "shortcut": [["Control", "Shift", "s"]], "enabled": False}), node(6, {"label": "Hidden", "visible": False}), node(9, {"type": "separator"})),
    node(7, {"label": "_View", "children-display": "submenu"}), node(8, {"label": "Snake__case", "toggle-type": "checkmark", "toggle-state": 1})]]]}
js.globalObject().setProperty("said", json.dumps(layout))
top = run("dbus(answer(said)[1])")
ok("names lose the sign of their letter", [i["label"] for i in top], ["File", "View", "Snake_case"])
ok("items, Command, dots, what is off, lines", top[0]["items"], [{"label": "New Tab", "key": "⌘T", "id": 2, "act": {"id": 2}}, {"line": True}, {"label": "Save Page As…", "key": "⇧⌘S", "off": True, "id": 5, "act": {"id": 5}}])
ok("a menu that is filled when it opens", (top[1]["menu"], "items" in top[1], "act" in top[1]), (7, False, False))
ok("a tick", top[2]["checked"], True)
ok("Command and Control of a Mac app", run("dbus(answer(said)[1], true)")[0]["items"][0]["key"], "⌃T")
ok("Command of a Mac app", run("[keys(['Super', 'Shift', 's'], true)]"), ["⇧⌘S"])
ok("a Mac app brings all of its menus", run("join([{title: 'A'}, {title: 'File'}], [{title: 'TextEdit', entry: {mac: true}}, {title: 'Edit', entry: {mac: true}}]).map(m => m.title)"), ["TextEdit", "Edit"])
ok("an app that does not answer", run("answer('')"), None)

menus = {"type": "a(uuaa{sv})", "data": [[[0, 0, [{"label": v("s", "_File"), ":submenu": v("(uu)", [0, 1])}, {"label": v("s", "_Styles"), ":submenu": v("(uu)", [3, 0])}]],
    [0, 1, [{":section": v("(uu)", [0, 2])}, {":section": v("(uu)", [0, 3])}]], [0, 2, [{"label": v("s", "_Open..."), "action": v("s", "win.open"), "accel": v("s", "<Primary>o")}]],
    [0, 3, [{"label": v("s", "Left"), "action": v("s", "win.align"), "target": v("s", "left")}, {"label": v("s", "Gone"), "action": v("s", "win.gone")}]]]]}
js.globalObject().setProperty("said", json.dumps(menus))
ok("groups that are still missing", run("gtkMissing(answer(said)[0])"), [3])
bar = run("gtk(answer(said)[0], {'win.align': [true, 's', ['left']], 'win.gone': [false, '', []]}, [0, 0])")
ok("the bar of a GTK app", [i["label"] for i in bar], ["File", "Styles"])
ok("sections, accelerators, radio, what is off", bar[0]["items"], [{"label": "Open…", "key": "⌘O", "act": {"name": "win.open"}}, {"line": True}, {"label": "Left", "checked": True, "act": {"name": "win.align", "target": "left"}}, {"label": "Gone", "off": True, "act": {"name": "win.gone"}}])
ok("keys with names", run("[accel('<Shift><Alt>Return'), accel('F5'), keys(['Super', 'Left'])]"), ["⌥⇧↩", "F5", "⌃←"])
ok("Window comes before Help, and nothing twice", run("join(['Writer','File','Edit','View','Window','Help'].map(t => ({title: t})), ['File','Styles','Help'].map(t => ({title: t, entry: 1}))).map(m => m.title)"), ["Writer", "File", "Styles", "Window", "Help"])
ours = [{"title": "Go", "items": [{"id": "up", "label": "Enclosing Folder", "key": "⌘↑", "off": True}, {"line": True}, {"label": "Places", "heading": True}, {"label": "Sort", "items": [{"id": "sort", "label": "a_b", "value": 2, "checked": True}]}]}]
js.globalObject().setProperty("said", json.dumps({"type": "s", "data": [json.dumps(ours)]}))
go = run("own(answer(said)[0])")
ok("a menu of our own apps", [go[0]["label"], go[0]["menu"], go[0]["items"][0]["act"], "act" in go[0]["items"][2]], ["Go", 0, {"id": "up"}, False])
ok("with a value, and its name as it is", go[0]["items"][3]["items"], [{"id": "sort", "label": "a_b", "value": 2, "checked": True, "act": {"id": "sort", "value": 2}}])
ok("our app does not answer", run("own('')"), [])
ok("an app without its own keeps ours", run("join([{title: 'A'}], null).length"), 1)
print("Some tests failed." if failed else "All passed.")
sys.exit(failed > 0)
