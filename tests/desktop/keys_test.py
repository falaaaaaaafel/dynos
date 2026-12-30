#!/usr/bin/env python3
"""Command and Option belong to the apps: DynoShell, as dynOS changes it, takes no key with them on its first start or when its
suggestions are asked for.   usage: keys_test.py DYNOSHELL (without our patch)      Needs PySide6."""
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
    property string windows: Keys.applySuggested("{}", ({}), { windows: true }).text }'''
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
    failed += "media-play" not in probe.property("first")
    print("OK     the keys for sound and light stay" if "media-play" in probe.property("first") else "FAILED the media keys are gone")
sys.exit(failed > 0)
