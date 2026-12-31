#!/usr/bin/env python3
"""Prints one page with every driver program there is, without a printer: filters.py OUT PAGE.pdf

Thousands of PPDs share a few hundred programs and settings of them. One PPD of each kind gets a real queue of a real cupsd,
whose printer is a listener in this program. The page is printed, and then an empty page. What comes out has to be in the language of that driver,
and the two have to differ: some drivers answer an error of Ghostscript with a perfect, empty page. A driver that fails would
let a queue be made and then print nothing: it must not be in the list."""
import collections
import itertools
import json
import os
import re
import socket
import subprocess
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path[:0] = ["/usr/lib/dynos-printing", str(Path(__file__).resolve().parent)]
import language  # noqa: E402
import printers  # noqa: E402

out, page = Path(sys.argv[1]), sys.argv[2]; (out / "samples").mkdir(parents=True, exist_ok=True); work = Path("/tmp/filters"); work.mkdir(exist_ok=True); work.chmod(0o755)
kinds = collections.defaultdict(list)
for driver in printers.index():
    if not driver.place.startswith("later="):
        needs = ",".join(n for n in driver.needs if not n.startswith("m:"))
        brand = printers.make_key(driver.names[0][0]) if driver.family in ("gutenprint", "foomatic", "ps") else ""
        kinds[driver.family, needs, driver.flags.get("speaks", ""), brand, any(n.startswith("m:") and "firmware" not in n for n in driver.needs)].append(driver)

# What must come out, by the driver's family or its program.
EXPECTED = {"brlaser": "Brother raster", "escpr": "ESC/P-R", "splix": "QPDL", "carps": "CARPS", "kpsl": "KPSL", "zj": "ESC/POS", "ptouch": "P-touch", "dymo": "DYMO", "c2esp": "Kodak",
            "foo2zjs-wrapper": "ZjStream", "foo2hp2600-wrapper": "ZjStream", "foo2xqx-wrapper": "XQX", "foo2lava-wrapper": "LAVA", "foo2hbpl2-wrapper": "HBPL", "foo2hiperc-wrapper": "HIPERC",
            "foo2qpdl-wrapper": "QPDL", "foo2slx-wrapper": "SLX", "foo2oak-wrapper": "OAKTECH", "foo2ddst-wrapper": "DDST", "rastertohp": "PCL", "rastertopclx": "PCL", "rastertoepson": "ESC/P", "hpcups": "PCL|LIDIL|Zj|HBPL"}
IS_POSTSCRIPT = re.compile(r"(?i)post ?script|\bPS\d?\b|kpdl|br-?script|_PS|PS3|PS\(P\)")


def right(driver, needs, name):
    wanted = next((v for k, v in EXPECTED.items() if k == driver.family or k in [n[2:] for n in needs.split(",")]), None)
    if name == "PostScript":                                 # out of a driver for another language it means that the driver was not asked at all
        return driver.family in ("ps", "oki") and "c:gs" not in needs or IS_POSTSCRIPT.search(driver.nick)
    return re.search(wanted, name) if wanted else name != "PDF" or re.search(r"(?i)\bpdf\b", driver.nick)


def cupsd():
    """The service with the settings of dynOS; only what it tells is more."""
    own = Path("/usr/lib/dynos-printing"); log = work / "log"; subprocess.run(["systemd-tmpfiles", "--create"], capture_output=True)
    for folder in ("/run/cups/certs", "/var/spool/cups/tmp", "/var/cache/cups"):
        Path(folder).mkdir(parents=True, exist_ok=True)
    (work / "tmp").mkdir(exist_ok=True); (work / "tmp").chmod(0o1777)
    # The machine below this container has AppArmor rules for /usr/bin/gs, which let it write to /tmp only.
    (work / "files.conf").write_text(re.sub(r"(?m)^ErrorLog.*", f"ErrorLog {log}", (own / "cups-files.conf").read_text()) + f"TempDir {work / 'tmp'}\n")
    (work / "cupsd.conf").write_text(re.sub(r"(?m)^(LogLevel|IdleExitTimeout|MaxJobs).*\n", "", (own / "cupsd.conf").read_text()) + "\nLogLevel debug\nMaxLogSize 0\nMaxJobs 0\nListen /run/cups/cups.sock\n")
    server = subprocess.Popen(["/usr/bin/cupsd", "-f", "-c", str(work / "cupsd.conf"), "-s", str(work / "files.conf")], stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
    for _ in range(60):
        try:
            printers.queues(); return server, log
        except OSError:
            time.sleep(0.5)
    raise SystemExit("cupsd does not run: " + (log.read_text()[-600:] if log.exists() else ""))


class Paper:
    """What stands for the printer: it takes what comes to a port of its own (JetDirect)."""

    def __init__(self):
        self.data = b""; self.server = socket.create_server(("127.0.0.1", 0)); self.port = self.server.getsockname()[1]; self.busy = threading.Lock(); threading.Thread(target=self.take, daemon=True).start()

    def take(self):
        while True:
            try:
                wire, _ = self.server.accept()
            except OSError:
                return
            with self.busy, wire:
                while some := wire.recv(1 << 18):
                    self.data += some


def send(queue, path, to, seconds=150):
    """Prints a file. Returns what came out, the state of the job (9 is good), and its number."""
    to.data = b""
    done = subprocess.run(["lp", "-d", queue, "-t", "page", path], capture_output=True, text=True); number = re.search(r"-(\d+) \(", done.stdout)
    if not number:
        return b"", 0, done.stderr
    end = time.time() + seconds; state = 3
    while time.time() < end and state < 6:
        time.sleep(0.3); _, groups = printers.ask(0x0009, printers.attribute(0x21, "job-id", int(number[1])), uri=f"ipp://localhost/printers/{queue}")
        state = next((g["job-state"][0] for tag, g in groups if "job-state" in g), 0) or 8
    if state < 7:
        subprocess.run(["cancel", number[1]], capture_output=True)
    with to.busy:
        return to.data, state, number[1]


def differ(a, b):
    return abs(len(a) - len(b)) > 300 or next(itertools.islice((True for x, y in zip(a, b) if x != y), 300, None), False)


def one(numbered):
    number, (kind, drivers) = numbered; driver = drivers[len(drivers) // 2]
    if kind[4]:
        return kind, driver, len(drivers), "maker", "", 0, ""
    queue, to = f"q{number}", Paper(); ppd = work / f"{queue}.ppd"; ppd.write_text(printers.whole_lines(printers.for_this_country(printers.ppd(driver))), encoding="utf-8", errors="replace")
    made = subprocess.run(["lpadmin", "-p", queue, "-v", f"socket://127.0.0.1:{to.port}/?waiteof=false&snmp=false", "-P", str(ppd), "-o", "printer-error-policy=abort-job", "-E"], capture_output=True, text=True)
    if made.returncode:
        return kind, driver, len(drivers), "FAILED", "", 0, "no queue: " + made.stderr.strip()
    data, state, job = send(queue, page, to); empty, second, _ = send(queue, str(work / "empty.pdf"), to) if data else (b"", 0, "")
    subprocess.run(["lpadmin", "-x", queue], capture_output=True); to.server.close(); ppd.unlink()
    name = language.language(data) or ("a language of its own" if data else ""); sample = out / "samples" / re.sub(r"\W+", "_", driver.nick)[:60]
    if data:
        sample.with_suffix(".bin").write_bytes(data[:3000])
    wrong = ("the job was stopped" if state in (6, 8) else "it did not end" if state < 7 else "nothing came out" if not data else "only text came out" if name == "text" else f"{name} came out" if not right(driver, kind[1], name)
             else "" if differ(data, empty) else "the page is empty")
    if not wrong:
        return kind, driver, len(drivers), "OK", name, len(data), f"an empty page is {len(empty)} bytes"
    note = subprocess.run(["grep", "-aF", f"[Job {job}]", str(log)], capture_output=True).stdout.decode(errors="replace"); sample.with_suffix(".txt").write_text(note[-30000:])
    said = " / ".join(dict.fromkeys(re.findall(r"\] (.*(?:ERROR|rror:|stopped with|crashed|Unable|unable|annot|ould not|not found|No such).*)", note)))[-400:]
    return kind, driver, len(drivers), "asks the printer" if "unable to communicate with printer" in note else "FAILED", name, len(data), f"{wrong}: {data[:40]!r} {said}"


subprocess.run(["gs", "-q", "-dBATCH", "-dNOPAUSE", "-dSAFER", "-sDEVICE=pdfwrite", "-dDEVICEWIDTHPOINTS=595.28", "-dDEVICEHEIGHTPOINTS=841.89", f"-sOutputFile={work / 'empty.pdf'}", "-c", "showpage"], check=True)
server, log = cupsd()
try:
    with ThreadPoolExecutor(os.cpu_count() or 4) as pool:
        results, begin = [], time.time(); first = one(next(iter(enumerate(kinds.items())))); print(f"the first one took {time.time() - begin:.0f} s:", first[3], first[6][:300], flush=True)
        if "did not end" in first[6]:
            print(log.read_text(errors="replace")[-6000:]); raise SystemExit("the print service of the test does not print")
        for r in pool.map(one, enumerate(kinds.items())):
            results.append(r)
            if time.time() - begin > 2400:
                print("this takes too long"); pool.shutdown(wait=False, cancel_futures=True); break
            if r[3] == "FAILED" or len(results) % 40 == 0:
                print(f"{len(results)} of {len(kinds)}, {time.time() - begin:.0f} s:", r[3], r[0][0], r[1].nick, r[4], r[6][:200], sep=" | ", flush=True)
    results.sort(key=lambda r: (r[3] == "OK", r[0]))
finally:
    server.terminate()
with open(out / "filters.tsv", "w") as f:
    for (family, needs, speaks, brand, _), driver, many, how, name, size, note in results:
        print(how, family, needs, speaks, brand, many, driver.nick, name, size, note, sep="\t", file=f)
counted = collections.Counter(); names = collections.Counter()
for r in results:
    counted[r[3]] += r[2]; names[r[3]] += 1
(out / "filters.json").write_text(json.dumps({"kinds": names, "drivers": counted}, indent=1)); print(dict(names), dict(counted))
broken = [r for r in results if r[3] == "FAILED"]
for r in broken[:200]:
    print("FAILED", r[0][0], r[1].nick, r[2], r[6][:260], sep=" | ")
sys.exit(bool(broken))
