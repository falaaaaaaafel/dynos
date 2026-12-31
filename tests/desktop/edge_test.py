#!/usr/bin/env python3
"""Whatever goes on out of sight blurs at its edge, by one component and one law.   usage: edge_test.py [DYNOSHELL_CHECKOUT PYTHON]
Without the two only the files are read; with them (PYTHON has PySide6) the edge is drawn and measured too."""
import os, re, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]; SHELL = ROOT / "profile/airootfs/usr/share/dynos/shell"; bad = []
VIEW = re.compile(r"^[ \t]*(?:component \w+: |delegate: |contentItem: |sourceComponent: )?(Flickable|ListView|GridView|PathView|TableView|TreeView)\s*\{(.*?)(?=\n[ \t]*(?:\w+: )?[A-Z]\w*\s*\{|\Z)", re.M | re.S)
def views(name, text):
    """Each view that scrolls and has no edge."""
    seen = set(re.findall(r"(?:Scroller|ScrollEdgeMask)\s*\{(?:[^{}]|\{[^{}]*\})*?\bview: (\w+)", text))
    for v in VIEW.finditer(text):
        me = re.search(r"\bid: (\w+)", v[2])
        if not me or me[1] not in seen: yield f"{name}:{text[:v.start(1)].count(chr(10)) + 1}: this {v[1]} has no edge (Scroller or ScrollEdgeMask)"
    for w in re.finditer(r"\b(fadeSize|maskStops|OpacityMask)\s*[:{]", text):
        if not name.endswith("ScrollEdgeMask.qml"): yield f"{name}:{text[:w.start()].count(chr(10)) + 1}: {w[1]}: an edge does not choose its own look"

ours = [f for f in [*SHELL.rglob("*.qml"), *ROOT.glob("packages/apps/*/qml/**/*.qml")] if "dynoshell" not in f.relative_to(ROOT).parts[5:7]]
for f in ours: bad += views(str(f.relative_to(ROOT)), f.read_text())
print(f"{len(ours)} files of ours read")

if len(sys.argv) > 2:
    with tempfile.TemporaryDirectory(prefix="dynos-edge-") as tmp:
        work = Path(tmp) / "dynoshell"; work.mkdir()
        subprocess.run(f'git -C "{sys.argv[1]}" archive HEAD | tar -xf - -C "{work}"', shell=True, check=True)
        for p in sorted((ROOT / "packages/dynoshell").glob("*.patch")): subprocess.run(["patch", "-E", "-s", "-p1", "-i", str(p)], cwd=work, check=True)
        theirs = [f for f in work.rglob("*.qml") if "tests" not in f.parts]
        for f in theirs: bad += views("DynoShell " + str(f.relative_to(work)), f.read_text())
        print(f"{len(theirs)} files of DynoShell read")
        for scale in ("1", "2"):
            run = subprocess.run([sys.argv[2], str(ROOT / "tests/desktop/show.py"), str(ROOT / "tests/desktop/scenes/EdgeProof.qml"), f"{tmp}/edge{scale}", "0.6"], env=os.environ | {"DYNOSHELL": sys.argv[1], "SCALE": scale}, capture_output=True, text=True)
            if run.returncode: bad.append(f"EdgeProof at scale {scale}: {run.stdout[-600:]}{run.stderr[-300:]}"); continue
            read = "import sys; from PySide6.QtGui import QImage; i = QImage(sys.argv[1]); k = int(sys.argv[2])\nfor y in range(300):\n  r = []\n  for c in range(5):\n    v = [i.pixelColor((c * 100 + 20) * k + x, y * k + k // 2).red() for x in range(40 * k)]; r += [max(v) - min(v), sum(v) / len(v)]\n  print(*r)"
            rows = [[float(n) for n in l.split()] for l in subprocess.run([sys.argv[2], "-c", read, f"{tmp}/edge{scale}-0.60.png", scale], capture_output=True, text=True, check=True).stdout.splitlines()]
            def say(ok, what):
                print(("OK     " if ok else "FAILED ") + f"scale {scale}: {what}"); ok or bad.append(what)
            sharp = [[r[2 * c] for r in rows] for c in range(5)]; light = [[r[2 * c + 1] for r in rows] for c in range(5)]
            calm = lambda v: all(b <= a + 2 for a, b in zip(v, v[1:]))     # never up again on the way to the edge; 2 of 255 is rounding
            say(all(s > 250 for s in sharp[0][38:262]), "the page itself is untouched")
            say(calm(sharp[0][:40][::-1]) and calm(sharp[0][260:]), "sharpness falls steadily towards both edges")
            say(calm(light[0][:40][::-1]) and calm(light[0][260:]), "and so does the light")
            say(sharp[0][0] < 3 and sharp[0][299] < 3 and light[0][0] < 0.08 * 128, f"nothing sharp is left at the edge, and {light[0][0] / 1.275:.0f} % of the light")
            say(all(abs(a - b) <= 3 for a, b in zip(light[0][:40], light[0][:259:-1])), "both edges are the same")
            say(all(s > 250 for s in sharp[1][:262]) and sharp[1][299] < 3, "at its beginning only the far edge blurs")
            say(light[2][0] > 0.75 * 128 and calm(light[2][:12][::-1]) and all(s > 250 for s in sharp[2][12:262]), "just after it, the edge has only begun")
            say(all(s > 250 for s in sharp[3]), "what fits in has no edge")
            say(all(abs(a - b) <= 4 for a, b in zip(light[4], light[0])) or all(abs(a - b) <= 4 for a, b in zip(light[4][::-1], light[0])), "sideways is the same law")
print(*[f"FAILED {b}" for b in dict.fromkeys(bad)] or ["OK     every edge blurs by the one law"], sep="\n"); sys.exit(bool(bad))
