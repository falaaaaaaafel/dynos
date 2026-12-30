#!/usr/bin/env python3
"""Prints one page with every driver program there is, without a printer: filters.py OUT PAGE.pdf

Thousands of PPDs share a few hundred programs and settings of them. One PPD of each kind is taken, the page goes through
CUPS's own chain of filters for it, and what comes out has to be in a language of printers. A chain that fails, or that
gives nothing or plain text, is a driver that would let a queue be made and then print nothing: it must not be in the list."""
import collections
import json
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path[:0] = ["/usr/lib/dynos-printing", str(Path(__file__).resolve().parent)]
import language  # noqa: E402
import printers  # noqa: E402

out, page = Path(sys.argv[1]), sys.argv[2]; (out / "samples").mkdir(parents=True, exist_ok=True)
kinds = collections.defaultdict(list)
for driver in printers.index():
    if not driver.place.startswith("later="):
        needs = ",".join(n for n in driver.needs if not n.startswith("m:"))
        brand = printers.make_key(driver.names[0][0]) if driver.family in ("gutenprint", "foomatic", "ps") else ""
        kinds[driver.family, needs, driver.flags.get("speaks", ""), brand, any(n.startswith("m:") for n in driver.needs)].append(driver)


# What must come out. PostScript that comes out of a driver for another language means that the driver was not asked at all.
EXPECTED = {"brlaser": "HBP", "escpr": "ESC/P-R", "splix": "QPDL", "captdriver": "CAPT", "carps": "CARPS", "kpsl": "KPSL", "zj": "ESC/POS", "ptouch": "P-touch", "dymo": "DYMO",
            "foo2zjs-wrapper": "ZjStream", "foo2xqx-wrapper": "XQX", "foo2lava-wrapper": "LAVA|PJL", "foo2hbpl2-wrapper": "HBPL", "foo2hiperc-wrapper": "HIPERC", "foo2qpdl-wrapper": "QPDL", "foo2slx-wrapper": "SLX"}
IS_POSTSCRIPT = re.compile(r"(?i)post ?script|\bPS\d?\b|kpdl|br-?script|_PS|PS3|PS\(P\)")


def right(driver, needs, name):
    wanted = next((v for k, v in EXPECTED.items() if k == driver.family or "c:" + k in needs.split(",")), None)
    if wanted:
        return re.search(wanted, name)
    if name == "PostScript":
        return driver.family == "ps" and "c:gs" not in needs or IS_POSTSCRIPT.search(driver.nick)
    return name != "PDF" or re.search(r"(?i)\bpdf\b", driver.nick)


def one(kind, drivers):
    driver = drivers[len(drivers) // 2]
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder, "x.ppd"); path.write_text(printers.for_this_country(printers.ppd(driver)), encoding="utf-8", errors="replace")
        try:
            done = subprocess.run(["cupsfilter", "-e", "-d", "test", "-p", str(path), "-m", "printer/test", "-i", "application/pdf", "-n", "1", "-o", "PageSize=A4", page], capture_output=True, timeout=240)
            data, note = done.stdout, done.stderr.decode(errors="replace")
        except subprocess.TimeoutExpired:
            data, note = b"", "took longer than four minutes"
    name = language.language(data)
    if name in ("", "text") or len(data) < 200 or not right(driver, kind[1], name):
        (out / "samples" / (re.sub(r"\W+", "_", driver.nick)[:60] + ".txt")).write_text(note[-20000:])
        note = (f"gave {name} ({data[:60]!r}) " if name else f"gave {data[:60]!r} " if data else "") + " / ".join(re.findall(r"(?:ERROR|CRIT|EMERG|stopped|crashed|failed|Unable|unable|cannot|not found).*", note)[-4:])[:400] or note[-300:].replace("\n", " / ")
        (out / "samples" / (re.sub(r"\W+", "_", driver.nick)[:60] + ".bin")).write_bytes(data[:4000])
        return kind, driver, len(drivers), "", len(data), note
    return kind, driver, len(drivers), name, len(data), ""


with ThreadPoolExecutor(4) as pool:
    results = list(pool.map(lambda k: one(*k), kinds.items()))
good = sum(r[2] for r in results if r[3]); bad = sum(r[2] for r in results if not r[3])
with open(out / "filters.tsv", "w") as f:
    for (family, needs, speaks, brand, maker), driver, many, name, size, note in sorted(results, key=lambda r: (bool(r[3]), r[0])):
        print("OK" if name else "maker" if maker else "FAILED", family, needs, speaks, brand, many, driver.nick, name, size, note, sep="\t", file=f)
broken = [r for r in results if not r[3] and not r[0][4]]
print(json.dumps({"kinds": len(results), "work": sum(bool(r[3]) for r in results), "PPDs of kinds that work": good, "PPDs of kinds that do not": bad, "failed": len(broken)}))
for r in broken[:200]:
    print("FAILED", r[0][0], r[1].nick, r[2], r[5][:200])
sys.exit(bool(broken))
