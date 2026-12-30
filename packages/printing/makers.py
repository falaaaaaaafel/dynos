#!/usr/bin/env python3
"""Writes makers-printers.tsv: the printers that need software which only their maker gives away.

  makers.py LIST...      each list has lines "PATH | *NickName: ... *1284DeviceID: ..." of the PPDs in a maker's archive, and is named after its piece

It is run by hand when makers.tsv changes; names of printers are all that is taken from the archives."""
import re
import sys
from pathlib import Path

LT = "LBP112/LBP113/LBP151/LBP912/LBP913/LBP6030/LBP6040/LBP6018L/LBP6230/LBP6240/LBP7100C/LBP7110C/LBP8100".split("/")


def main(lists):
    rows = {("canon-ufr2lt", "Canon", f"Canon~{m}", f"Canon {m} UFRII LT") for m in LT}
    for path in map(Path, lists):
        piece = path.stem
        for line in path.read_text(errors="replace").splitlines():
            if "x86" not in line and "ARM64" in line and "RPM" not in line:
                continue
            nick = re.search(r'\*NickName:\s*"([^"]*)"', line)
            if not nick:
                continue
            nick = nick.group(1); make = nick.split()[0]
            name = re.sub(r"\s*(UFR ?II( LT)?|PS|PXL|CUPS|v?\d+\.\d+)\s*$", "", nick[len(make):]).strip()
            ident = re.search(r"MDL:([^;\"]+)", line)
            rows.add((piece, make, "|".join(dict.fromkeys(f"{make}~{n}" for n in (name, ident and ident.group(1).strip()) if n)), nick))
    for piece, _, names, nick in sorted(rows):
        print("makers", "later=" + piece, names, nick, "m:" + piece, "a4=1", sep="\t")


main(sys.argv[1:])
