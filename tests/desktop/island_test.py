#!/usr/bin/env python3
"""DynoShell's island as dynOS has it: at rest exactly what DynoShell shows, and in its pill bar the menus of the app in front
(packages/dynoshell/island.patch). Runs DynoShell's own harness on it.
usage: island_test.py DYNOSHELL PYTHON_WITH_PYSIDE6      PHOTOS=folder also keeps a picture of every step"""
import importlib.util, json, os, re, shutil, subprocess, sys, tempfile
from pathlib import Path

SHELL, PYTHON, HERE = Path(sys.argv[1]).resolve(), sys.argv[2], Path(__file__).resolve().parent
PHOTOS = os.environ.get("PHOTOS")
line = {"line": True}
item = lambda label, key="", **more: dict({"label": label}, **({"key": key} if key else {}), **more)
FILE = [item("New Tab", "⌘T"), item("New Window", "⌘N"), item("New Private Window", "⇧⌘P"), line, item("Open File…", "⌘O"), item("Save Page As…", "⌘S"), item("Email Link…"), line, item("Print…", "⌘P"), item("Import From Another Browser…"), item("Work Offline")]
VIEW = [item("Toolbars", more=True), item("Sidebar", more=True), line, item("Zoom", more=True), item("Page Style", more=True), item("Repair Text Encoding", off=True), line, item("Enter Full Screen", "⌃⌘F"), item("Page Source", "⌘U")]
BARS = [item("Menu Bar", checked=False), item("Bookmarks Toolbar", "⇧⌘B", checked=True), line, item("Customize Toolbar…")]
MARKS = [item("Bookmark Current Page…", "⌘D"), item("Search Bookmarks"), item("Manage Bookmarks", "⇧⌘O"), line] + [item(f"Saved page number {n}") for n in range(1, 91)]
ZOOM = [item("Zoom In", "⌘+"), item("Zoom Out", "⌘−"), item("Actual Size", "⌘0"), line, item("Zoom Text Only", more=True), item("Reset All")]
VAULT = [item("New Window", "⌘N"), item("New Tab", "⌘T"), item("New Folder", "⇧⌘N"), item("New Folder with Selection", off=True), item("New File", more=True), line, item("Open", "⌘O", off=True), item("Open in New Tab", "⇧⌘T", off=True), item("Quick Look", "⌘Y", off=True), item("Get Info", "⌘I"), line,
         item("Rename", off=True), item("Duplicate", "⌘D", off=True), item("Make Link", "⌘L", off=True), item("Convert…", "⇧⌘K", off=True), item("Compress", more=True, off=True), item("Extract", off=True), item("Tags", more=True, off=True), line, item("Save Search…", "⌘S", off=True), line, item("Move to Trash", "⌘⌫", off=True)]
FIREFOX = ["Firefox", "File", "Edit", "View", "History", "Bookmarks", "Tools", "Window", "Help"]
OFFICE = ["LibreOffice Writer", "File", "Edit", "View", "Insert", "Format", "Styles", "Table", "Form", "Tools", "Window", "Help"]
MENUS = {"file": (FIREFOX, 1, FILE), "view": (FIREFOX, 3, VIEW), "vault": (["Vault", "File", "Edit", "View", "Go", "Window", "Help"], 1, VAULT), "toolbars": (FIREFOX, 3, VIEW, 0, BARS), "zoom": (FIREFOX, 3, VIEW, 3, ZOOM), "deep": (FIREFOX, 3, VIEW, 3, ZOOM, 4, BARS), "bookmarks": (FIREFOX, 5, MARKS), "help": (FIREFOX, 8, [item("Get Help"), item("About Firefox")]), "office": (OFFICE, 1, FILE)}
DYNIO = {"listens": {"state": "listening", "level": 0.8, "heard": "Do I need a coat in Leeds on"},
         "answers": {"state": "idle", "heard": "Do I need a coat in Leeds on Friday?", "answer": "Yes. Open-Meteo expects light rain in Leeds on Friday, and at most 6 degrees.", "sources": ["Open-Meteo"]},
         "asks": {"state": "thinking", "heard": "Throw away the old installers in Downloads", "question": {"id": 1, "title": "Run this command?", "detail": "gio trash ~/Downloads/installer-1.pkg ~/Downloads/installer-2.pkg"}}}
POPUPS = ["dashboard", "calendar-clock", "weather", "power-management", "input-keyboard", "control-centre", "notifications"]
STEPS = [("rest", []), ("volume", ["live:hud"]), ("volume-gone", ["live:none"]), ("music", ["live:media"]), ("music-gone", ["live:none"]), ("no-app", ["open"]), ("bar", ["menus:none"]), ("file", ["menus:file"]), ("down-right", ["press:down", "press:down", "press:right"]),
         ("view", ["menus:view"]), ("toolbars", ["menus:toolbars"]), ("view-back", ["menus:view"]), ("zoom", ["menus:zoom"]), ("deep", ["menus:deep"]), ("vault", ["menus:vault"]), ("bookmarks", ["menus:bookmarks"]), ("help", ["menus:help"]), ("office", ["menus:office"]), ("listens", ["dynio:listens"]), ("answers", ["dynio:answers"]), ("asks", ["dynio:asks"]), ] + [(p, [f"req:{p}"]) for p in POPUPS] + [("popup-gone", ["none"]), ("bar-again", ["open"]), ("closed", ["close"])]

def replaced(path, *pairs):
    text = path.read_text()
    for old, new in pairs:
        assert text.count(old) == 1, (path.name, old, text.count(old))
        text = text.replace(old, new)
    path.write_text(text)

def run(patched, steps):
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder) / "dynoshell"
        shutil.copytree(SHELL, work, ignore=shutil.ignore_patterns(".git"))
        template = work / "tests/harness/Harness.qml.tmpl"  # `long` is a reserved word in Qt 6.10
        template.write_text(re.sub(r'(?<![":\w])long(?![":\w])', "much", template.read_text()))
        if patched:
            for patch in sorted((HERE.parents[1] / "packages/dynoshell").glob("*.patch")):
                subprocess.run(["patch", "-p1", "-E", "-s", "-i", str(patch)], cwd=work, check=True)
            for part in ("EdgeBlur.qml", "EdgeFade.js", "edge.frag.qsb"):    # as desktop-parts.sh does
                shutil.copy(HERE.parents[1] / "profile/airootfs/usr/share/dynos/shell/look" / part, work / "components/layout")
            for part in ("Body.qml", "Beat.qml", "Beat.js", "Pulse.qml", "Newton.js", "Morph.js", "Morph.qml"):
                shutil.copy(HERE.parents[1] / "profile/airootfs/usr/share/dynos/shell/physics" / part, work / "components/layout")
            replaced(template, ("        activePopup: stage.activePopup\n", "        activePopup: stage.activePopup\n        appMenus: menusM\n        dynio: dynioM\n        onMenuRequested: which => menusM.asked = which\n"),
                     ("    PowerManagerMock { id: powerM }\n", """    signal keyWanted(int key, string text)
    readonly property var allMenus: (""" + json.dumps(MENUS) + """)
    readonly property var allDynio: (""" + json.dumps(DYNIO) + """)
    QtObject {
        id: dynioM
        property string state: "idle"
        property real level: 0
        property string heard: ""
        property string doing: ""
        property string answer: ""
        property string fault: ""
        property var sources: []
        property var question: null
        property real fetched: -1
        function ask(text) {}
        function decide(yes) {}
    }
    QtObject {
        id: menusM
        readonly property int system: -1
        readonly property int none: -2
        property int which: none
        property int asked: none
        property int chosen: -1
        property var titles: []
        property var levels: []
        readonly property var items: levels.length ? levels[levels.length - 1].items : []
        function enter(level, index) { chosen = index }
        function leave(stay) {}
        function choose(level, index) { chosen = index }
    }
    PowerManagerMock { id: powerM }
"""), ('        else if (a.indexOf("req:") === 0) request(a.substring(4))\n', """        else if (a.indexOf("req:") === 0) { menusM.which = menusM.none; request(a.substring(4)) }
        else if (a.indexOf("dynio:") === 0) {
            const d = Object.assign({ level: 0, heard: "", answer: "", sources: [], question: null }, allDynio[a.substring(6)])
            for (const name in d) dynioM[name] = d[name]
            menusM.which = menusM.none
            activePopup = "dynio"
        }
        else if (a === "menus:none") menusM.titles = allMenus.file[0]
        else if (a.indexOf("menus:") === 0) {
            const m = allMenus[a.substring(6)]
            const levels = []
            for (let at = 2; at < m.length; at += 2) levels.push({ name: "", items: m[at], open: m[at + 1] })
            menusM.titles = m[0]; menusM.which = m[1]; menusM.levels = levels
            activePopup = "menus"
        }
        else if (a.indexOf("press:") === 0) keyWanted({ down: Qt.Key_Down, right: Qt.Key_Right }[a.substring(6)], "")
"""), ('"notifications"])\n            if (viewport.popup', '"notifications", "menus", "dynio"])\n            if (viewport.popup'))
            if PHOTOS:
                shutil.copy(HERE / "photo_runner.py", work / "tests/harness/qt_runner.py")
                replaced(template, ("    Island {\n        id: island\n", f"""    Image {{ width: 1600; height: 1000; fillMode: Image.PreserveAspectCrop; asynchronous: false; source: "file://{HERE.parents[1]}/profile/airootfs/usr/share/backgrounds/dynos/newton-prism-dark.jpg" }}
    Island {{
        id: island
"""), ("    width: 1600\n    height: 900\n", "    width: 1280\n    height: 800\n"),
                    ("connectivityService: connM }", 'connectivityService: connM; quickToggleLocalSendEnabled: true; function toggleNote(id) { return "" } }'))
        (work / "tests/harness/scenarios/dynos.json").write_text(json.dumps([{"name": n, "actions": a} for n, a in steps]))
        spec = importlib.util.spec_from_file_location("harness", work / "tests/harness/run.py")
        harness = importlib.util.module_from_spec(spec); spec.loader.exec_module(harness)
        out = harness.run_scenario(PYTHON, work, "dynos")
        out["faults"] = {s["label"]: [f for f in harness.invariant_violations(s) if "popup viewports found" not in f] for s in out["results"]}
        return out

got = run(True, STEPS)
faults = [w for w in got["warnings"] if "[Weather]" not in w and "font family" not in w]
if len(got["results"]) != len(STEPS):
    faults.append(f"only {len(got['results'])} of {len(STEPS)} steps: {got['stderr'][-600:]}")
size = {}
if PHOTOS:
    for at, (name, _) in enumerate(STEPS):
        if (Path(PHOTOS) / f"{at:02d}.png").exists(): (Path(PHOTOS) / f"{at:02d}.png").rename(Path(PHOTOS) / f"{at:02d}-{name}.png")
for step in got["results"]:
    size[step["label"]] = (step["surface"]["w"], step["surface"]["h"])
    print("{:14}{:7.1f} x {:5.1f}".format(step["label"], *size[step["label"]]))
    faults += [f"{step['label']}: {fault}" for fault in got["faults"][step["label"]]]
TALLER = {"calendar-clock": 30}  # the Hijri month below the name of the month
if not PHOTOS:  # nothing of DynoShell's own looks different
    for step in run(False, [s for s in STEPS if s[0] in ("rest", "volume", "volume-gone", "music", "music-gone", "no-app", *POPUPS)])["results"]:
        if size.get(step["label"]) != (step["surface"]["w"], step["surface"]["h"] + TALLER.get(step["label"], 0)):
            faults.append(f"{step['label']}: {size.get(step['label'])}, but {step['surface']['w']} x {step['surface']['h']} in DynoShell itself")
if abs(size.get("bar-again", (0,))[0] + 28 - size.get("office", (0,))[0]) > 1:    # the popup has 14 px at each side
    faults.append(f"bar-again: {size.get('bar-again')}: the menus did not come back after a popup")
for wide in ("bar", "file", "office"):
    if size.get(wide, (9999,))[0] > 1280 - 24:
        faults.append(f"{wide}: too wide for this screen")
print("\n".join(dict.fromkeys(faults)) or "All passed.")
sys.exit(bool(faults))
