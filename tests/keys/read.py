#!/usr/bin/env python3
"""Reads the pictures of apps as a person would, and looks for the word that dynOS never shows.
usage: read.py BEFORE AFTER    BEFORE has to have it in every picture (or it proves nothing), AFTER in none
In a picture *-heard a shortcut was pressed: a page is green then, and in an editor the line of text is gone."""
import json, os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
from PIL import Image, ImageOps

os.environ["OMP_THREAD_LIMIT"] = "1"    # four pictures at once are faster than one with four threads
WORD = re.compile(r"(?<![A-Za-z0-9_])[cC¢(][tT+][rR][lLiI1|!](?![A-Za-z0-9_])")      # and what an l looks like to the reader
def words(file):
    """Everything that is written in a picture: light on dark, dark on light, small and large."""
    picture = Image.open(file).convert("L"); seen = {}
    for kind, view in (("plain", picture), ("turned", ImageOps.invert(picture)), ("large", ImageOps.autocontrast(picture.resize([n * 3 // 2 for n in picture.size], Image.LANCZOS)))):
        for mode in ("11", "6") if kind == "plain" else ("11",):
            shown = subprocess.run(["tesseract", "-", "-", "--psm", mode, "--dpi", "192"], input=png(view), capture_output=True).stdout.decode()
            for line in shown.splitlines():
                if WORD.search(line): seen.setdefault(line.strip(), kind + mode)
    return seen
def heard(file):
    picture = Image.open(file).convert("RGB"); r, g, b = picture.getpixel((picture.width - 60, picture.height - 200))
    return "green" if abs(r - 0xd8) + abs(g - 0xf5) + abs(b - 0xd0) < 12 else "" if re.search("line of text", subprocess.run(["tesseract", "-", "-", "--psm", "11", "--dpi", "192"], input=png(picture.convert("L")), capture_output=True).stdout.decode()) else "gone"
def png(view):
    import io
    out = io.BytesIO(); view.save(out, "PNG", compress_level=1); return out.getvalue()

before, after = Path(sys.argv[1]), Path(sys.argv[2]); failed = 0; table = {}
names = sorted({f.stem for f in before.glob("*.png")} | {f.stem for f in after.glob("*.png")})
with ThreadPoolExecutor(4) as pool:
    read = dict(zip([(d, n) for d in (before, after) for n in names], pool.map(lambda job: words(job[0] / f"{job[1]}.png") if (job[0] / f"{job[1]}.png").exists() else None, [(d, n) for d in (before, after) for n in names])))
for name in [n for n in names if n.endswith("-heard")]:
    seen = {d.name: heard(d / f"{name}.png") for d in (before, after) if (d / f"{name}.png").exists()}; page = any(k in name.lower() for k in ("firefox", "chromium"))
    good = len(seen) == 1 + after.is_dir() and all(s == "green" if page else s for s in seen.values()); failed += not good; print("OK    " if good else "FAILED", name, seen, sep=" | ")
for name in [n for n in names if not n.endswith("-heard")]:
    old, new = read[before, name], read[after, name]
    good = bool(old) and (new == {} or not after.is_dir()); failed += not good; table[name] = {"before": old, "after": new}
    print("OK    " if good else "FAILED", f"{name}: {'no picture' if old is None else str(len(old)) + ' before'}, {'no picture' if new is None else str(len(new)) + ' after'}", *(list(new or old or [])[:4]), sep=" | ")
(after.parent / "read.json").write_text(json.dumps(table, indent=1, ensure_ascii=False)); print(f"{len(names) - failed} of {len(names)} pictures are good."); sys.exit(bool(failed))
