#!/usr/bin/env python3
"""Help > Keyboard Shortcuts names shortcuts that exist, and leaves none out.   usage: shortcuts_test.py"""
import json, re, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2] / "profile/airootfs/usr/share/dynos"
listed = (ROOT / "shell/menus/Shortcuts.js").read_text(); lua = (ROOT / "hyprland.lua").read_text(); keys = (ROOT / "keys.conf").read_text()
wanted = [json.loads(f'"{w}"') for w in re.findall(r'\["(?:[^"\\]|\\.)*", "(?:[^"\\]|\\.)*", "((?:[^"\\]|\\.)*)"\]', listed)]
bound = set(re.findall(r'^\s*(?:for .* do )?bind\("([^"]+)"[,)]', lua, re.M)) | {m + k for m, table in re.findall(r'bind\("([^"]+ \+ )" \.\. key, ask\("place-" \.\. place\)\)', lua) and
         [(p, None) for p in re.findall(r'bind\("([^"]+ \+ )" \.\. key', lua)] for k in ("left", "right", "up", "down")} | {f"CTRL + {n}" for n in range(1, 10) if '"CTRL + " .. i' in lua}
bad = []
for w in filter(None, wanted):
    there = w in bound or (("fingers" in w or "3fg" in w or "(" in w) and w in lua) or re.search(rf"^{re.escape(w)}\s*=", keys, re.M)
    if not there: bad.append(f"listed, but not there: {w}")
# Said in one row together with another one.
same = {"SUPER + SHIFT + Tab", "SUPER + SHIFT + grave", "F3", "CTRL + right", "SUPER + SHIFT + CTRL + 4"} | {f"CTRL + {n}" for n in range(2, 10)} | {f"SUPER + CTRL{s} + {k}" for s in ("", " + SHIFT") for k in ("right", "up", "down")}
bad += [f"there, but not listed: {b}" for b in sorted(bound - set(wanted) - same)]
print(*[f"FAILED {b}" for b in bad] or [f"OK     {len(list(filter(None, wanted)))} shortcuts, all there, none left out"], sep="\n"); sys.exit(bool(bad) or len(wanted) < 40)
