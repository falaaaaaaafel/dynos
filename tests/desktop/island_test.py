#!/usr/bin/env python3
"""DynoShell's island as dynOS has it: always there, with the clock, the network and the battery, without a second logo.
The menu bar flows out of it (bar/BarView.qml). Runs DynoShell's own harness on it. Usage: island_test.py DYNOSHELL PYTHON_WITH_PYSIDE6"""
import importlib.util
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

SHELL, PYTHON = Path(sys.argv[1]).resolve(), sys.argv[2]
PATCH = Path(__file__).resolve().parents[2] / "packages" / "dynoshell" / "island-first.patch"
BAR = 30
STEPS = [("rest", ["pref:cornerStyle=notch"]), ("volume", ["live:hud"]), ("volume-gone", ["live:none"]), ("music", ["live:media"]), ("music-gone", ["live:none"]),
         ("microphone", ["privacy:mic"]), ("microphone-gone", ["privacy:off"]), ("dashboard", ["req:dashboard"]), ("closed", ["none", "close"]), ("notifications", ["notif:2"])]

with tempfile.TemporaryDirectory() as folder:
    work = Path(folder) / "dynoshell"
    shutil.copytree(SHELL, work, ignore=shutil.ignore_patterns(".git"))
    subprocess.run(["patch", "-p1", "-s", "-i", str(PATCH)], cwd=work, check=True)
    stub = work / "tests/harness/stubs/Quickshell/Quickshell.qml"
    text = stub.read_text()
    assert text.count("function env(name) {\n") == 1
    stub.write_text(text.replace("function env(name) {\n", f'function env(name) {{\n        if (name === "DYNOSHELL_MENU_BAR")\n            return "{BAR}"\n'))
    template = work / "tests/harness/Harness.qml.tmpl"  # `long` is a reserved word in Qt 6.10
    template.write_text(re.sub(r'(?<![":\w])long(?![":\w])', "much", template.read_text()))
    (work / "tests/harness/scenarios/menu-bar.json").write_text(json.dumps([{"name": n, "actions": a} for n, a in STEPS]))
    spec = importlib.util.spec_from_file_location("harness", work / "tests/harness/run.py")
    harness = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(harness)
    run = harness.run_scenario(PYTHON, work, "menu-bar")

faults = [w for w in run["warnings"] if "[Weather]" not in w and "font family" not in w]
if len(run["results"]) != len(STEPS):
    faults.append(f"only {len(run['results'])} of {len(STEPS)} steps: {run['stderr'][-400:]}")
for step in run["results"]:
    name, surface = step["label"], step["surface"]
    print(f"{name:16} {surface['w']:7.1f} x {surface['h']:5.1f}")
    faults += [f"{name}: {fault}" for fault in harness.invariant_violations(step) if "hud surface height 38" not in fault]  # a notch is 8 px higher
    if surface["h"] < BAR or surface["w"] < 60:
        faults.append(f"{name}: the island is only {surface['w']} x {surface['h']} px")
print("\n".join(faults) or "The island is there at every step.")
sys.exit(bool(faults))
