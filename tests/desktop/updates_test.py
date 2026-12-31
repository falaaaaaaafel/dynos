#!/usr/bin/env python3
"""Settings > Updates as dynOS has it: the real service and the real page with a made-up dynos-update.
usage: updates_test.py DYNOSHELL (without our patch)      Needs PySide6.      PHOTOS=folder also keeps a picture of every step"""
import json, os, re, shutil, subprocess, sys, tempfile
from pathlib import Path

SHELL, HERE = Path(sys.argv[1]).resolve(), Path(__file__).resolve().parent; ROOT = HERE.parents[1]
PHOTOS = os.environ.get("PHOTOS")
QML = r'''import QtQuick
import Quickshell.Io
import "project"
import "project/components"
import "project/components/theme"
import "project/components/services"
import "project/components/settings/pages"

Rectangle {
    id: stage
    width: 620; height: 900
    color: "#1c1c1e"
    signal finished()
    signal pointerRequested(real x, real y)
    signal clickRequested(real x, real y)
    property int stepIndex: 0
    property var answer: ({})
    property var calls: []
    QtObject { id: prefs
PREFS
    }
    ColorManager { id: palette; themeId: appSettings.paletteKey; appearanceMode: appSettings.appearanceMode }
    IslandSettings { id: appSettings; preferences: prefs; colorManager: palette; iconStyles: styles }
    IconStyleManager { id: styles; styleId: prefs.iconStyle; overridesText: prefs.iconOverridesJson }
    function handle(cmd) {
        if (cmd[0] !== "fake-update") return null
        calls = calls.concat([cmd.slice(1).join(" ")])
        if (answer.broken) return { code: 1, out: "", err: "Traceback\nOSError: no space left" }
        if (cmd[1] === "check") answer = Object.assign({}, answer, { checkedAt: Date.now() / 1000 })
        if (cmd[1] === "install") answer = Object.assign({}, answer, { busy: true, percent: 1, message: "Starting" })
        return { code: 0, out: "a line that is not JSON\n" + JSON.stringify(Object.assign({ version: "1.0 (Newton)", checkedAt: Date.now() / 1000 - 3600, result: "", count: 0, size: 0, notes: [], busy: false, percent: 0, message: "", restart: false, last: "", problem: "", copies: [] }, answer)) + "\n" }
    }
    Loader { id: holder; active: false; sourceComponent: Component { UpdateManager { preferences: prefs; program: ["fake-update"]; restartProgram: ["fake-restart"]; startDelay: 40 } } }
    readonly property var m: holder.item
    UpdatesPage { id: page; x: 24; y: 24; width: 572; settings: appSettings; preferences: prefs; updateManager: holder.item }
    function find(name, from) {
        for (const c of (from || page).children) { if (c.objectName === name) return c; const f = find(name, c); if (f) return f }
        return null
    }
    function shown(name) { const i = find(name); return i !== null && i.visible }
    function texts(from) { return Array.from((from || page).children).filter(c => c.visible).reduce((all, c) => all.concat(c.text !== undefined && c.text !== "" ? [String(c.text)] : [], texts(c)), []) }
    function fresh(what) { holder.active = false; answer = what; calls = []; FakeSystem.log = []; holder.active = true }
    function say(label, ok, detail) { console.log("RESULT " + JSON.stringify([label, !!ok, String(detail)])) }
    function ran(what) { return FakeSystem.log.filter(l => l.indexOf("exec:" + what) === 0) }
    readonly property var news: ({ count: 42, size: 412e6, notes: ["Desktop 0.57.3 (now 0.57.2)", "Firefox 147.0 (now 146.0.1)", "Linux kernel 7.1.5-arch1 (now 7.1.3-arch1)", "And 39 smaller parts"] })
    readonly property var before: [{ at: new Date(2026, 11, 30, 14, 12).getTime() / 1000 }, { at: new Date(2026, 11, 16, 9, 5).getTime() / 1000 }]
    readonly property var steps: [
        [() => fresh({ checkedAt: 0 }), () => say("never looked: the status, then the daily check once", calls.join("|") === "status --json|check --auto --json", calls.join("|"))],
        [() => fresh({}), () => { say("looked an hour ago: only the status", calls.join("|") === "status --json", calls.join("|")); say("up to date", m.headline === "dynOS is up to date." && !m.attention && !shown("updateNow") && !shown("restartNow"), m.headline) }],
        [() => { prefs.updateAutoCheck = false; fresh({ checkedAt: 0 }) }, () => { say("switched off: nothing goes to the network", calls.join("|") === "status --json", calls.join("|")); say("and it says that nobody has looked", m.headline === "Not looked for updates yet.", m.headline); prefs.updateAutoCheck = true }],
        [() => fresh({ problem: "Could not look for updates." }), () => say("looking did not work: it does not say that dynOS is up to date", m.headline === "It is not known whether there are updates." && texts().includes("Could not look for updates.") && !texts().some(t => t.includes("up to date")), m.headline)],
        [() => fresh(news), () => say("updates are offered, and nothing starts by itself", m.headline === "42 updates are available, 412 MB." && m.attention && shown("updateNow") && texts().some(t => t.includes("Firefox 147.0")) && calls.join("|") === "status --json", m.headline + calls)],
        [() => m.installNow(), () => { say("Update now starts it once", calls.filter(c => c === "install --json").length === 1 && m.status.busy, calls.join("|")); say("and it cannot be started twice", !page.free && shown("updateProgress"), page.free) }],
        [() => answer = Object.assign({}, news, { busy: true, percent: 62, message: "Installing" }), () => say("how far it is follows by itself", m.headline === "Installing…" && m.status.percent === 62, m.headline), 1500],
        [() => answer = { restart: true, last: "installed", copies: before }, () => { say("done: restart, with a notification", m.headline === "The update is installed. Restart to finish." && shown("restartNow") && !shown("updateNow") && ran("notify-send").length === 1, m.headline + ran("notify-send")); m.restart(); say("the desktop restarts it", ran("fake-restart").length === 1, FakeSystem.log.join("|")) }, 1500],
        [() => fresh({ copies: before }), () => say("the copies are listed with their day", texts().includes("As it was on 30 December 2026, 14:12") && texts().includes("As it was on 16 December 2026, 09:05"), texts().join("|"))],
        [() => { m.goBack(3); m.goBack(2) }, () => say("only a copy that is there can come back", calls.slice(1).join("|") === "back 2 --json", calls.join("|"))],
        [() => fresh({ restart: true, last: "back", problem: "The update would have broken the desktop. dynOS is as it was before.", copies: before }), () => say("it went back by itself, and says why", texts().some(t => t.startsWith("The update would have broken")) && texts().includes("dynOS went back by itself") && m.headline === "Restart to go back to the earlier system.", m.headline)],
        [() => fresh({ broken: true }), () => say("an updater that fails is shown", m.error.includes("no space left") && texts().includes("That did not work"), m.error)]]
    Timer { id: next; interval: 60; running: true; onTriggered: {
        if (stage.stepIndex >= stage.steps.length) return stage.finished()
        stage.steps[stage.stepIndex][0](); judge.interval = stage.steps[stage.stepIndex][2] || 700; judge.start() } }
    Timer { id: judge; onTriggered: { stage.steps[stage.stepIndex][1](); stage.stepIndex++; next.start() } }
    Component.onCompleted: FakeSystem.handler = cmd => stage.handle(cmd)
}
'''
with tempfile.TemporaryDirectory() as folder:
    work = Path(folder) / "project"
    shutil.copytree(SHELL, work, ignore=shutil.ignore_patterns(".git"))
    for patch in sorted((ROOT / "packages/dynoshell").glob("*.patch")):
        subprocess.run(["patch", "-p1", "-E", "-s", "-i", str(patch)], cwd=work, check=True)
    shell = (work / "shell.qml").read_text(); block = shell[shell.index("JsonAdapter {"):]
    prefs = "\n".join(f"        property {k} {n}: {v}" for k, n, v in re.findall(r"^\s*property\s+(bool|int|real|string)\s+(\w+)\s*:\s*(.+?)\s*(?://.*)?$", block, re.M))
    (Path(folder) / "Test.qml").write_text(QML.replace("PREFS", prefs))
    runner = HERE / "photo_runner.py" if PHOTOS else work / "tests/harness/qt_runner.py"
    done = subprocess.run([sys.executable, str(runner), str(work / "tests/harness/stubs"), str(Path(folder) / "Test.qml"), "40"], capture_output=True, text=True, timeout=120)
lines = (done.stdout + done.stderr).splitlines()
results = [json.loads(l.split("RESULT ", 1)[1]) for l in lines if "RESULT " in l]
for label, good, detail in results: print("OK    " if good else "FAILED", label, "" if good else detail)
wrong = [l for l in lines if l.startswith(("W|", "C|", "E|", "F|")) and "font" not in l]
print(*[f"WARNING {l[:300]}" for l in dict.fromkeys(wrong)], sep="\n", end="\n" if wrong else "")
if len(results) != 16: print(f"FAILED {len(results)} of 16 checks ran", done.stderr[-400:])
sys.exit(bool(wrong) or len(results) != 16 or not all(r[1] for r in results))
