#!/usr/bin/env python3
"""The desktop finds the menus of an app, also when the compositor says which window is in front before it says that there is
such a window, as it does whenever an app opens.   usage: app_menus_test.py DYNOSHELL (for its stand-ins)      Needs PySide6."""
import json, subprocess, sys, tempfile
from pathlib import Path

SHELL, ROOT = Path(sys.argv[1]).resolve(), Path(__file__).resolve().parents[2]
QML = r'''import QtQuick
import Quickshell.Io
import "shell/desktop"

Item {
    id: stage
    width: 10; height: 10
    signal finished()
    signal clickRequested(real x, real y)
    signal pointerRequested(real x, real y)
    QtObject {
        id: desk
        property var windows: []
        property string active: ""
        property var arrived: windows.map(w => w.address)
        signal said(string what, string about)
        property var office: null
        function ask(request, answered) { Qt.callLater(() => answered(JSON.stringify([{ address: "0xf", service: ":1.9", path: "/com/canonical/menu/0", window: "", app: "", xid: 0 }].concat(office ? [office] : [])))) }
    }
    AppMenus { id: menus; compositor: desk }
    readonly property var bar: ({ type: "av", data: [] })
    function handle(cmd) {
        const line = cmd.join(" ")
        calls = calls.concat([line])
        if (line.includes("org.dynos.Menus.p42") && line.endsWith(" All")) return { code: 0, out: JSON.stringify({ type: "s", data: [JSON.stringify([{ title: "File", items: [{ id: "a", label: "New" }] }, { title: "Go", items: [{ id: "b", label: "Home" }] }])] }) }
        if (line.includes("AboutToShow")) return { code: 0, out: JSON.stringify({ type: "b", data: [false] }) }
        if (line.includes("GetLayout")) return { code: 0, out: JSON.stringify({ type: "u(ia{sv}av)", data: [1, [0, {}, [{ type: "(ia{sv}av)", data: [1, { label: { type: "s", data: "_Bookmarks" }, "children-display": { type: "s", data: "submenu" } }, []] }]]] }) }
        if (line.includes("org.gtk.Menus Start")) return { code: 0, out: JSON.stringify({ type: "a(uuaa{sv})", data: [[[0, 0, [{ label: { type: "s", data: "_Styles" }, ":submenu": { type: "(uu)", data: [1, 0] } }]], [1, 0, [{ label: { type: "s", data: "Heading" }, action: { type: "s", data: "win.h" } }, { label: { type: "s", data: "Quit" }, action: { type: "s", data: "app.q" } }]]]] }) }
        if (line.includes("DescribeAll")) return { code: 0, out: JSON.stringify({ type: "a{s(bgav)}", data: [line.includes("/window/7") ? { h: [true, "", []] } : { q: [false, "", []] }] }) }
        return { code: 1, out: "" }
    }
    property var calls: []
    property var got: []
    function names(address) { return (menus.titlesOf(address) || []).map(t => t.title).join(",") }
    function say(label, ok, detail) { console.log("RESULT " + JSON.stringify([label, !!ok, String(detail)])) }
    function opens(address, name, process) { desk.active = address; late.window = { address: address, class: name, pid: process }; late.start() }
    Timer { id: late; property var window; interval: 40; onTriggered: desk.windows = [window].concat(desk.windows) }
    readonly property var steps: [
        [() => opens("0xa", "org.dynos.Vault", 42), () => say("an app of ours that has just opened", names("0xa") === "File,Go", names("0xa"))],
        [() => opens("0xb", "libreoffice-writer", 43), () => say("LibreOffice, before it says where its menus are", names("0xb") === "", names("0xb"))],
        [() => { desk.office = { address: "0xb", service: ":1.7", path: "/org/libreoffice/window/7/menus/menubar", window: "/org/libreoffice/window/7", app: "/org/libreoffice", xid: 0 }; desk.said("menus", "0xb") }, () => say("and after", names("0xb") === "Styles", names("0xb"))],
        [() => { calls = []; menus.items(menus.found["0xb"], menus.titlesOf("0xb")[0], all => { got = all; all[0].run(); all[1].run() }) },
            () => say("its actions, those of the window and those of the app", got.map(i => i.label + (i.off ? " off" : "")).join() === "Heading,Quit off" && calls.some(c => c.includes(" /org/libreoffice/window/7 org.gtk.Actions Activate sava{sv} h ")) && calls.some(c => c.includes(" /org/libreoffice org.gtk.Actions Activate sava{sv} q ")), calls.join(" | "))],
        [() => opens("0xf", "firefox", 44), () => say("Firefox", names("0xf") === "Bookmarks", names("0xf"))],
        [() => { calls = []; opens("0xc", "chromium", 45) }, () => say("an app without menus has none", names("0xc") === "", names("0xc"))],
        [() => { calls = []; for (let i = 0; i < 20; ++i) desk.windows = desk.windows.slice() }, () => say("and is not asked again and again", calls.length === 0, calls.length)],
        [() => desk.active = "0xa", () => say("back to the first", names("0xa") === "File,Go", names("0xa"))]]
    property int step: 0
    Timer { id: go; interval: 30; running: true; onTriggered: { if (stage.step >= stage.steps.length) return stage.finished(); stage.steps[stage.step][0](); judge.start() } }
    Timer { id: judge; interval: 400; onTriggered: { stage.steps[stage.step][1](); stage.step++; go.start() } }
    Component.onCompleted: FakeSystem.handler = cmd => stage.handle(cmd)
}
'''
with tempfile.TemporaryDirectory() as folder:
    (Path(folder) / "shell").symlink_to(ROOT / "profile/airootfs/usr/share/dynos/shell")
    (Path(folder) / "Test.qml").write_text(QML)
    done = subprocess.run([sys.executable, str(SHELL / "tests/harness/qt_runner.py"), str(SHELL / "tests/harness/stubs"), str(Path(folder) / "Test.qml"), "30"], capture_output=True, text=True, timeout=60)
lines = (done.stdout + done.stderr).splitlines()
results = [json.loads(l.split("RESULT ", 1)[1]) for l in lines if "RESULT " in l]
for label, good, detail in results: print("OK    " if good else "FAILED", label, "" if good else f"({detail})")
if len(results) != 8: print(f"FAILED {len(results)} of 8 checks ran", *lines[-6:], sep="\n")
sys.exit(len(results) != 8 or not all(r[1] for r in results))
