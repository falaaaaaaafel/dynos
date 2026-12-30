#!/usr/bin/env python3
"""Command and Option belong to the apps: DynoShell, as dynOS changes it, takes no key with them on its first start or when its
suggestions are asked for. And it writes shortcuts as a Mac does, reads them back, and nowhere says Super, Ctrl or Alt.   usage: keys_test.py DYNOSHELL (without our patch)      Needs PySide6."""
import json, os, re, shutil, subprocess, sys, tempfile
from pathlib import Path
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtCore import QCoreApplication, QUrl
from PySide6.QtQml import QQmlComponent, QQmlEngine

PATCHES = Path(__file__).resolve().parents[2] / "packages/dynoshell"
QML = '''import QtQml
import "components/data/HyprlandSetup.js" as Setup
import "components/data/Keybindings.js" as Keys
QtObject { property string first: Setup.startingShortcuts("{}").text; property string suggested: Keys.suggested()
    property string windows: Keys.applySuggested("{}", ({}), { windows: true }).text
    function shown(spec) { return Keys.shownSpec(spec) } function read(text) { return Keys.normalizeSpec(text) } }'''
SHOWN = {"SUPER+SHIFT+space": "⇧⌘Space", "SUPER+ALT+Return": "⌥⌘↩", "SUPER+CTRL+left": "⌃⌘←", "CTRL+1": "⌃1", "SUPER+ALT+Escape": "⌥⌘⎋", "SUPER+comma": "⌘,", "SUPER+minus": "⌘-", "SUPER+equal": "⌘=",
         "SUPER+Prior": "⌘Page Up", "F11": "F11", "SUPER+mouse-left": "⌘ Left button", "XF86AudioMute": "Mute key", "SUPER+number": "⌘ 1 to 0", "SUPER+SHIFT+CTRL+ALT+K": "⌃⌥⇧⌘K"}
TYPED = {"command+shift+k": "SUPER+SHIFT+K", "⌘ + K": "SUPER+K", "cmd+option+Space": "SUPER+ALT+space", "SUPER+SHIFT+left": "SUPER+SHIFT+left", "⌘": "", "K": "", "⌘⌘K": ""}
app, failed = QCoreApplication([]), 0
with tempfile.TemporaryDirectory() as folder:
    work = Path(folder) / "dynoshell"
    shutil.copytree(sys.argv[1], work, ignore=shutil.ignore_patterns(".git"))
    for patch in sorted(PATCHES.glob("*.patch")):
        subprocess.run(["patch", "-p1", "-s", "-i", str(patch)], cwd=work, check=True)
    engine = QQmlEngine()
    part = QQmlComponent(engine)
    part.setData(QML.encode(), QUrl.fromLocalFile(str(work / "Probe.qml")))
    probe = part.create()
    assert probe, part.errorString()
    for name in ("first", "suggested", "windows"):
        keys = json.loads(probe.property(name) or "{}")
        taken = {k: v for k, v in keys.items() if re.search("SUPER|CTRL|ALT", v)}
        failed += bool(taken)
        print("FAILED" if taken else "OK    ", name, taken or f"{len(keys)} keys, none with Command, Control or Option")
    wrong = [f"{spec}: {probe.shown(spec)}, read back as {probe.read(probe.shown(spec))}" for spec, want in SHOWN.items() if probe.shown(spec) != want or probe.read(want) != (spec if spec != "F11" else "")]
    wrong += [f"{text!r} read as {probe.read(text)!r}" for text, want in TYPED.items() if probe.read(text) != want]
    for path in [*work.glob("components/**/*.qml"), *work.glob("components/**/*.js")]:
        for number, line in enumerate(path.read_text().splitlines(), 1):
            for words in re.findall(r'"((?:[^"\\]|\\.)*)"', line.split(" // ")[0]):
                if re.search(r"\b(Super|Ctrl|Alt|AltGr)\b", words) and " " in words or re.search(r"\b(SUPER|CTRL|ALT)\b.* ", words) and not re.match(r"[A-Z]+( \+)? [A-Z]+|local ", words): wrong.append(f"{path.name}:{number}: {words[:90]}")
    failed += bool(wrong)
    print(*[f"FAILED {w}" for w in wrong] or [f"OK     {len(SHOWN) + len(TYPED)} shortcuts written and read as on a Mac"], sep="\n")
    failed += "media-play" not in probe.property("first")
    print("OK     the keys for sound and light stay" if "media-play" in probe.property("first") else "FAILED the media keys are gone")
sys.exit(failed > 0)
