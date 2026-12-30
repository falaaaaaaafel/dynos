#!/usr/bin/env python3
"""Gives made-up apps the names of apps.conf in a folder of its own.   usage: name_apps_test.py"""
import re, shutil, subprocess, sys, tempfile
import xml.dom.minidom
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1] / "profile/airootfs"; failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

lines = [l.split("=", 1) for l in (ROOT / "usr/share/dynos/apps.conf").read_text().splitlines() if l.strip() and l[0] != "#"]
apps = {a.strip(): [p.strip() for p in v.split("|")] for a, v in lines}
ours = {l[5:] for f in (ROOT / "usr/share/applications").glob("dynos-*.desktop") for l in f.read_text().splitlines() if l.startswith("Icon=dynos-")}
pictures = ROOT / "usr/share/icons/hicolor/scalable/apps"
wanted = {v[2] for v in apps.values() if len(v) > 2} | ours; there = {p.stem for p in pictures.glob("dynos-*.svg")}
ok("every named app has its picture", wanted <= there, sorted(wanted - there))
ok("no picture is left over", there <= wanted, sorted(there - wanted))
ok("no two pictures are the same", len({p.read_bytes() for p in pictures.glob("*.svg")}) == len(there))
for p in pictures.glob("*.svg"): xml.dom.minidom.parse(str(p))

with tempfile.TemporaryDirectory() as d:
    box = Path(d); source, ours = box / "usr/share/applications", box / "usr/local/share/applications"
    for part in ("usr/share/dynos", "usr/share/icons"): shutil.copytree(ROOT / part, box / part, ignore=shutil.ignore_patterns("shell", "wallpapers*"))
    source.mkdir(parents=True)
    for app in apps: (source / f"{app}.desktop").write_text(f"[Desktop Entry]\nName=Old {app}\nName[de]=Alt\nIcon=old\nExec=run %U\nKeywords=one;\n[Desktop Action new]\nName=New Window\nExec=run --new\n")
    run = lambda: subprocess.run([sys.executable, str(ROOT / "usr/local/lib/dynos/name-apps"), d], check=True)
    run(); bad = []
    for app, value in apps.items():
        text = (ours / f"{app}.desktop").read_text(); main = text.split("[Desktop Action")[0]
        if value == ["hidden"]: good = "NoDisplay=true" in main
        else: good = all(re.search(f"^{k}={re.escape(v)}$", main, re.M) for k, v in zip(("Name", "GenericName", "Icon"), value)) and "Name[de]" not in main and f"Old {app}" in main and all(w in main for w in value[3:])
        if not good or "Name=New Window" not in text or "Exec=run %U" not in main: bad.append(app)
    ok("each app has its name, its picture and its old name to search for", not bad, bad)
    before = {p.name: p.read_text() for p in ours.iterdir()}; run()
    ok("a second time changes nothing", before == {p.name: p.read_text() for p in ours.iterdir()})
    (source / "mpv.desktop").unlink(); (ours / "mine.desktop").write_text("[Desktop Entry]\nName=Mine\n"); run()
    ok("an app that is gone goes, what the user made stays", not (ours / "mpv.desktop").exists() and (ours / "mine.desktop").exists())
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
