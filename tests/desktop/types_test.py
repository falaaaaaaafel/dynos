#!/usr/bin/env python3
"""Every type that a QML file names can be found from where the file stands: in its own folder or in one that it imports.
One that cannot keeps the whole shell from starting, which only shows on a real desktop. usage: types_test.py DYNOSHELL"""
import re, shutil, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent; REPO = HERE.parents[1]
SHELL = REPO / "profile/airootfs/usr/share/dynos/shell"

def check(root):
    files = [f for f in root.rglob("*.qml") if not {"tests", ".git"} & set(f.relative_to(root).parts)]
    homes = {}
    for f in files: homes.setdefault(f.stem, set()).add(f.parent)
    faults = []
    for f in files:
        text = re.sub(r'/\*.*?\*/|//[^\n]*|"(?:\\.|[^"\\\n])*"(?=.*[{:])', lambda m: m[0] if m[0][0] == '"' else re.sub(r"[^\n]", "", m[0]), f.read_text(), flags=re.S)
        near, named = {f.parent}, {}
        for way, name in re.findall(r'^\s*import\s+"([^"]+)"(?:\s+as\s+(\w+))?', text, re.M):
            place = (f.parent / way).resolve()
            if place.is_dir():
                if name: named[name] = place
                else: near.add(place)
            elif not place.exists(): faults.append(f"{f.relative_to(root)}: imports {way}, which is not there")
        inline = set(re.findall(r"^\s*component\s+(\w+)\s*:", text, re.M))
        for hit in re.finditer(r"(?:^|[\s:;{(\[])((?:[A-Z]\w*\.)?)([A-Z]\w*)\s*(?:on\s+\w+(?:\.\w+)*\s*)?\{", text):
            space, name = hit[1][:-1], hit[2]
            if name not in homes or name in inline: continue
            if (named.get(space) in homes[name]) if space else (near & homes[name]): continue
            if space and space not in named: continue                   # a module of Qt, with a type of the same name
            faults.append(f"{f.relative_to(root)}:{text[:hit.start(2)].count(chr(10)) + 1}: {name} is not found from here")
    return len(files), faults

bad = 0
with tempfile.TemporaryDirectory() as box:
    dyno = Path(box) / "dynoshell"
    shutil.copytree(sys.argv[1], dyno, ignore=shutil.ignore_patterns(".git"), symlinks=True)
    for patch in sorted((REPO / "packages/dynoshell").glob("*.patch")):
        subprocess.run(["patch", "-p1", "-E", "-s", "-i", str(patch)], cwd=dyno, check=True)
    shutil.copy(SHELL / "look/EdgeBlur.qml", dyno / "components/layout")     # as desktop-parts.sh does
    for part in "Body.qml", "Beat.qml", "Beat.js", "Pulse.qml", "Newton.js", "Morph.js", "Morph.qml": shutil.copy(SHELL / "physics" / part, dyno / "components/layout")
    ours = Path(box) / "shell"; shutil.copytree(SHELL, ours); shutil.copytree(dyno / "components", ours / "dynoshell/components")
    for name, root in ("dynOS", ours.resolve()), ("DynoShell", dyno.resolve()):
        count, faults = check(root); bad += len(faults)
        for fault in faults: print("FAILED", fault)
        if not faults: print(f"OK     {name}: every type in {count} files is found")
sys.exit(bad > 0)
