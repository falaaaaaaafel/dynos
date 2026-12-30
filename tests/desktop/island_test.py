#!/usr/bin/env python3
"""DynoShell's island inside the menu bar of dynOS: out of sight at rest, out like a drop when there is something to
show, in again afterwards. Runs DynoShell's own harness on it. Usage: island_test.py DYNOSHELL PYTHON_WITH_PYSIDE6"""
import importlib.util
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

SHELL, PYTHON = Path(sys.argv[1]).resolve(), sys.argv[2]
PATCH = Path(__file__).resolve().parents[2] / "packages" / "dynoshell" / "menu-bar.patch"
BAR = 30
STEPS = [("rest", ["pref:cornerStyle=\"notch\""]), ("volume", ["live:hud"]), ("volume-gone", ["live:none"]), ("music", ["live:media"]), ("music-gone", ["live:none"]),
         ("microphone", ["privacy:mic"]), ("microphone-gone", ["privacy:off"]), ("dashboard", ["req:dashboard"]), ("closed", ["none", "close"]), ("notifications", ["notif:2"])]
SEEN = {"volume", "music", "microphone", "dashboard"}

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
    faults += [f"{name}: {fault}" for fault in harness.invariant_violations(step)]
    if (surface["h"] > 0) != (name in SEEN):
        faults.append(f"{name}: the island is {surface['h']} px high")
    low = min((s["sh"] for s in step.get("samples", [])), default=0)
    if low < 0:
        faults.append(f"{name}: the island was {low} px high on the way")
print("\n".join(faults) or "The island rests in the menu bar.")
sys.exit(bool(faults))
