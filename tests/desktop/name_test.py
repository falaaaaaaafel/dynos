#!/usr/bin/env python3
"""No text of the shell says "DynoShell" to the person in front of it, and none is spelled the British way. usage: name_test.py DYNOSHELL_CHECKOUT"""
import pathlib
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
bad = 0
with tempfile.TemporaryDirectory() as box:
    made = subprocess.run(["bash", str(ROOT / "build/desktop-parts.sh"), sys.argv[1], box], capture_output=True, text=True)
    left = subprocess.run([sys.executable, str(ROOT / "build/name-shell.py"), "--check", f"{box}/dynoshell"], capture_output=True, text=True)
    spelled = subprocess.run([sys.executable, f"{box}/dynoshell/scripts/american.py", f"{box}/dynoshell", str(ROOT / "profile/airootfs/usr/share/dynos/shell")], capture_output=True, text=True)
for what, run in (("every word of the table finds its place", made), ("no text says the name of the shell", left), ("every text is American English", spelled)):
    print("OK    " if run.returncode == 0 else "FAILED", what)
    if run.returncode:
        print(run.stdout + run.stderr)
        bad = 1
sys.exit(bad)
