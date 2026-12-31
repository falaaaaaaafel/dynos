#!/usr/bin/env python3
"""Counts: for every printer that the free world has a name for, is there a driver in this system?

  models.py OUT      writes OUT/count.json, OUT/models.tsv (every printer) and OUT/wanted.tsv (those of wanted.tsv)

The names come from four lists: foomatic (all it knows, working or not), gutenprint, HP's models.dat, and the drivers' own PPDs.
What a printer says that it speaks is taken from its device ID where foomatic has it, and otherwise from what foomatic and HP know of it.
Two names for one printer are one printer. The answer is that of the program that sets printers up, not of this file."""
import collections
import json
import re
import subprocess
import sys
import xml.etree.ElementTree as tree
from pathlib import Path

sys.path.insert(0, "/usr/lib/dynos-printing")
import printers  # noqa: E402

out = Path(sys.argv[1]); table = printers.index()
known = {}                                          # one key for each printer -> (what it says of itself, where from)


def meet(make, model, source, ident=None):
    if not make or not model or re.match(r"(?i)generic|raw|none$", make):
        return
    for name in printers.each(model):
        found = printers.keys(make, name)
        if found and not re.search(r"/(ps|pcl|postscript|pxl)?$", found[-1]):
            known.setdefault(found[-1], ({**(ident or {}), "MFG": make, "MDL": name}, source))


for path in sorted(Path("/usr/share/foomatic/db/source/printer").glob("*.xml")):
    root = tree.parse(path).getroot(); auto = {}
    for node in root.iter("ieee1284"):
        auto = printers.parse_id(node.text or ""); break
    speaks = [] if root.find("lang") is None else (["POSTSCRIPT"] if root.find("lang/postscript") is not None else []) + ["PCLXL" if (node.get("level") or "").startswith("6") else "PCL" for node in root.findall("lang/pcl")]
    meet(root.findtext("make") or "", root.findtext("model") or "", "foomatic", {"CMD": auto.get("CMD") or ",".join(speaks)})
for section, about in re.findall(r"^\[(\w+)\]\n(.*?)(?=^\[|\Z)", Path("/usr/share/hplip/data/models/models.dat").read_text(errors="replace"), re.M | re.S):
    meet("HP", re.sub(r"^hp_", "", section).replace("_", " "), "hplip", {"CMD": "POSTSCRIPT" if re.search(r"^tech-class=.*Postscript", about, re.M) else ""})
for driver in table:
    for make, model in driver.names:
        meet(make, model, driver.family)

rows, count, makers = [], collections.Counter(), collections.defaultdict(collections.Counter)
for key, (part, source) in sorted(known.items()):
    driver, how = printers.choose(part, table)
    need = [n[2:] for n in driver.needs if n.startswith("m:")] if driver else []
    answer = "none" if not driver else "maker" if need else how if how in ("relative", "language") else "free"
    count[answer] += 1; makers[key.split("/")[0]][answer] += 1
    rows.append((answer, printers.shown(part), driver.family if driver else "", driver.nick if driver else "", ",".join(need), source))
(out / "models.tsv").write_text("\n".join("\t".join(r) for r in rows) + "\n", errors="replace")
(out / "count.json").write_text(json.dumps({"printers": len(known), **count, "drivers": len(table), "makers": {m: dict(c) for m, c in sorted(makers.items(), key=lambda x: -sum(x[1].values()))}}, indent=1))

failed = 0
with open(out / "wanted.tsv", "w") as f:
    for line in (Path(__file__).parent / "wanted.tsv").read_text().splitlines():
        if line.startswith("#"):
            continue
        name, ident = line.split("\t"); part = printers.parse_id(ident); driver, how = printers.choose(part, table)
        need = [n[2:] for n in driver.needs if n.startswith("m:")] if driver else []
        size = {}
        if driver and not driver.place.startswith("later="):
            text = printers.for_this_country(printers.ppd(driver))
            size = {"a4": bool(re.search(r"^\*DefaultPageSize:\s*A4", text, re.M | re.I)), "f4": "F4 (215 x 330 mm)" in text}
            failed += not text.startswith("*PPD-Adobe")
        print(name, printers.shown(part), how, driver.family if driver else "-", driver.nick if driver else "-", ",".join(need) or "-", json.dumps(size), sep="\t", file=f)
print({k: v for k, v in count.items()}, "of", len(known), "printers;", len(table), "drivers")
sys.exit(bool(failed) or count["free"] < 3000)
