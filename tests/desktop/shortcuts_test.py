#!/usr/bin/env python3
"""Help > Keyboard Shortcuts names shortcuts that exist, and leaves none out.   usage: shortcuts_test.py"""
import json, re, sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2] / "profile/airootfs/usr/share/dynos"
listed = (ROOT / "shell/menus/Shortcuts.js").read_text(); lua = (ROOT / "hyprland.lua").read_text(); keys = (ROOT / "keys.conf").read_text()
wanted = [json.loads(f'"{w}"') for w in re.findall(r'\["(?:[^"\\]|\\.)*", "(?:[^"\\]|\\.)*", "((?:[^"\\]|\\.)*)"\]', listed)]
bound = {b for b in re.findall(r'^\s*(?:for .* do )?bind\("([^"]+)"[,)]', lua, re.M) if not b.startswith("switch:")} | {m + k for m, table in re.findall(r'bind\("([^"]+ \+ )" \.\. key, ask\("place-" \.\. place\)\)', lua) and
         [(p, None) for p in re.findall(r'bind\("([^"]+ \+ )" \.\. key', lua)] for k in ("left", "right", "up", "down")} | {f"CTRL + {n}" for n in range(1, 10) if '"CTRL + " .. i' in lua}
taken = {"SUPER + CTRL + F": "⌘F finds, ⌥⌘F replaces", "SUPER + CTRL + space": "⌘Space searches, ⌥⌘Space opens the files", "SUPER + CTRL + arrow": "⌘ and ⌥⌘ with an arrow belong to text and tabs",
         "SUPER + CTRL + SHIFT + arrow": "the same", "CTRL + down": "the same", "CTRL + left": "the same", "CTRL + right": "the same", "CTRL + number": "⌘ and a number belong to tabs",
         "SUPER + CTRL + I": "⌥⌘I opens the tools for developers", "SUPER + CTRL + SHIFT + I": "the same",
         "SUPER + CTRL + number": "⌘ and a number belong to tabs, ⌥⌘ and a number to the headings of a text"}
bad = [f"has Control without need: {b}" for b in sorted(bound) if "CTRL" in b and re.sub(r"(?<=SUPER \+ CTRL \+ )(SHIFT \+ )?(left|right|up|down)$", r"\1arrow", re.sub(r"\d$", "number", b)) not in taken]
for w in filter(None, wanted):
    there = w in bound or (("fingers" in w or "3fg" in w or "(" in w) and w in lua) or re.search(rf"^{re.escape(w)}\s*=", keys, re.M)
    if not there: bad.append(f"listed, but not there: {w}")
# Said in one row together with another one.
same = {"F4", "SUPER + SHIFT + Tab", "SUPER + SHIFT + grave", "CTRL + right", "SUPER + SHIFT + ALT + 4", "SUPER + ALT + minus"} | {f"CTRL + {n}" for n in range(2, 10)} | {f"SUPER + CTRL + {n}" for n in (2, 3, 5)} | {f"SUPER + CTRL{s} + {k}" for s in ("", " + SHIFT") for k in ("right", "up", "down")}
bad += [f"there, but not listed: {b}" for b in sorted(bound - set(wanted) - same)]
print(*[f"FAILED {b}" for b in bad] or [f"OK     {len(list(filter(None, wanted)))} shortcuts, all there, none left out"], sep="\n"); sys.exit(bool(bad) or len(wanted) < 40)
