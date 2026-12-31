"""What the programs of dynOS for printers share: reading a printer's own description, choosing the driver, talking to CUPS.

A printer says what it is in one line, its IEEE 1284 device ID: MFG:Hewlett-Packard;MDL:HP LaserJet 1020;CMD:...;
Every driver says the same of the printers it is for. Choosing is comparing the two, first by the model, then by the
model without "series", then by the language the printer says it speaks (CMD). No answer is better than a wrong one:
a queue whose driver does not fit prints pages of nonsense.
"""
import gzip
import http.client
import json
import os
import pwd
import re
import socket
import struct
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
SHARE = Path("/usr/share/dynos-printing")
STATE = Path(os.environ.get("DYNOS_PRINTERS_STATE", "/var/lib/dynos-printers"))
RUN = Path(os.environ.get("DYNOS_PRINTERS_RUN", "/run/dynos-printers"))
SOCKET = "/run/cups/cups.sock"

# Best first. A driver made for these very printers, then what the maker gives for PostScript, then gutenprint, then foomatic.
FAMILIES = ["hpcups", "escpr", "splix", "brlaser", "captdriver", "carps", "kpsl", "c2esp", "ptouch", "dymo", "zj", "m2300w", "sag",
            "foo2zjs", "ps", "oki", "gutenprint", "foomatic", "fx", "canon-ij", "makers", "cups", "cupsfilters"]
MAKES = {"eastman kodak company": "kodak", "eastman kodak": "kodak", "hewlett packard": "hp", "hewlettpackard": "hp", "hp inc": "hp", "seiko epson": "epson", "seiko epson corp": "epson", "canon inc": "canon", "toshiba tec corp": "toshiba", "citizen systems": "citizen",
         "brother industries": "brother", "samsung electronics": "samsung", "samsung electronics co ltd": "samsung", "lexmark international": "lexmark",
         "konicaminolta": "konica minolta", "minolta qms": "konica minolta", "minolta": "konica minolta", "kyocera mita": "kyocera", "fujifilm": "fuji xerox",
         "fujifilm business innovation": "fuji xerox", "fujixerox": "fuji xerox", "fx": "fuji xerox", "oki data corp": "oki", "okidata": "oki", "oki data": "oki"}
SHOWN = {"hp": "HP", "epson": "Epson", "canon": "Canon", "brother": "Brother", "samsung": "Samsung", "xerox": "Xerox", "fuji xerox": "Fuji Xerox",
         "kyocera": "Kyocera", "lexmark": "Lexmark", "ricoh": "Ricoh", "oki": "OKI", "konica minolta": "Konica Minolta", "dymo": "DYMO", "zebra": "Zebra",
         "sharp": "Sharp", "toshiba": "Toshiba", "panasonic": "Panasonic", "dell": "Dell", "pantum": "Pantum", "kodak": "Kodak"}


def say(*words):
    print(*words, file=sys.stderr, flush=True)               # the journal


# ---- the printer's own description

def parse_id(line):
    part = {}
    for piece in line.split(";"):
        key, colon, value = piece.partition(":")
        if colon:
            part.setdefault({"MANUFACTURER": "MFG", "MODEL": "MDL", "COMMAND SET": "CMD", "CLASS": "CLS", "DESCRIPTION": "DES", "SERIALNUMBER": "SN", "SERN": "SN"}
                            .get(key.strip().upper(), key.strip().upper()), value.strip())
    return part


def words(text):
    return " ".join(re.sub(r"[^a-z0-9+]+", " ", text.lower()).split())


def make_key(make):
    key = words(re.sub(r"\b(co|inc|corp|corporation|ltd)\b\.?", " ", make, flags=re.I))
    return MAKES.get(key, key)


def each(model):
    """One driver for a few printers names them all: "LBP6030/6040/6018L" -> LBP6030, LBP6040, LBP6018L."""
    model = re.sub(r" r2c$", "", model)                       # captdriver's own mark
    word = next((w for w in model.split(" ") if "/" in w), None)
    if not word or len(word) < 5:
        return [model]
    first, *more = word.split("/"); letters = re.match(r"[A-Za-z-]*", first).group()
    return [model.replace(word, w if not w[:1].isdigit() else letters + w, 1) for w in (first, *more) if w] + [model]


def keys(make, model):
    """The model as one word, and once more without "series" and the like. "HP LaserJet 1020" of "Hewlett-Packard" -> hp/laserjet1020."""
    make, model = make_key(make), words(model)
    if not make:                                              # "Epson L3110" and no maker
        first = next((m for m in sorted(SHOWN, key=len, reverse=True) if model.startswith(m + " ")), "")
        make = first or model.split(" ")[0]
    for _ in range(3):
        for prefix in {make, *(k for k, v in MAKES.items() if v == make)}:
            if prefix and model.startswith(prefix + " "):
                model = model[len(prefix) + 1:]
    exact = model.replace(" ", "")
    loose = "".join(w for w in model.split() if w not in ("series", "printer", "mfp", "multifunction", "all", "in", "one", "aio", "pixma", "pixus", "easyshare"))
    return [f"{make}/{k}" for k in dict.fromkeys((exact, loose)) if k]


def shown(part):
    """The name for a person: "Epson L3110", not "EPSON L3110 Series"."""
    make, model = part.get("MFG", ""), part.get("MDL") or part.get("DES") or "Printer"
    key = make_key(make)
    name = SHOWN.get(key, make.strip())
    model = re.sub(r"\s+", " ", model.replace("_", " ")).strip()
    while key and make_key(model.split(" ")[0]) == key and " " in model:
        model = model.split(" ", 1)[1]
    model = re.sub(r"\s+series$", "", model, flags=re.I)
    if model.lower().startswith(("laserjet", "deskjet", "officejet", "color laserjet", "photosmart")):
        model = re.sub(r"(?i)laserjet", "LaserJet", re.sub(r"(?i)deskjet", "DeskJet", re.sub(r"(?i)officejet", "OfficeJet", model)))
        model = re.sub(r"\b(professional|color|photosmart)\b", lambda m: m.group().capitalize(), model, flags=re.I)
        model = re.sub(r"\b([pm]\d{2,4}\w*)\b", lambda m: m.group().capitalize() if m.group()[0].islower() else m.group(), model)
    return f"{name} {model}".strip()


def queue_name(text):
    """The same rule as CUPS has for printers in the network, so that one printer is not shown twice."""
    return re.sub(r"[^A-Za-z0-9]+", "_", text).strip("_")[:120] or "Printer"


# ---- the drivers

class Driver:
    __slots__ = ("family", "place", "names", "nick", "needs", "flags")

    def __init__(self, line):
        family, place, names, nick, needs, flags = line.rstrip("\n").split("\t")
        self.family, self.place, self.nick = family, place, nick
        self.names = [n.partition("~")[::2] for n in names.split("|") if n]
        self.needs = [n for n in needs.split(",") if n]
        self.flags = dict(f.split("=", 1) for f in flags.split(";") if "=" in f)

    def rank(self):
        order = FAMILIES.index(self.family) if self.family in FAMILIES else len(FAMILIES)
        nick = self.nick.lower()
        of_the_maker = max((1 if n.startswith("m:hp-firmware") else 2 for n in self.needs if n.startswith("m:")), default=0)
        return (of_the_maker, order, self.flags.get("language", "english")[:7] != "english",
                "recommended" not in nick and self.family == "foomatic", "pxl" in nick or "pcl" in nick, "a4" not in self.flags, len(self.nick), self.nick)


def index(path=None):
    with open(path or STATE / "index.tsv", encoding="utf-8", errors="replace") as f:
        return [Driver(line) for line in f if line.count("\t") == 5]


# What a printer says it speaks -> the driver for "any printer that speaks this". Only languages that are the same everywhere:
# DW-PS, DW-PCL and PCL3GUI are not, their names only look like it.
LANGUAGES = [
    (r"ESC/?POS|EPSON ?TM", "escpos"), (r"\bZPL", "zpl"), (r"\bEPL\d?\b", "epl"), (r"\bHBP\b", "hbp"), (r"\bESCPR\d?\b", "escpr"),
    (r"POST ?SCRIPT|(?<!DW-)\bPS[23]?\b|BR-?SCRIPT", "postscript"), (r"PCL ?6|PCL ?XL|\bPXL", "pclxl"), (r"(?<!DW-)\bPCL( ?[45]\w*)?\b", "pcl5"),
]
GENERIC = {"escpos": r"^Zijiang ZJ-80", "escpos58": r"^Zijiang ZJ-58", "zpl": r"^Zebra ZPL Label Printer", "epl": r"^Zebra EPL2 Label Printer", "hbp": r"^Brother HL-L2300D",
           "escpr": r"^EPSON L3110 Series", "postscript": r"^Generic PostScript Printer", "pclxl": r"^Generic PCL 6/PCL XL Printer.*(pxlmono|recommended)", "pcl5": r"^Generic PCL (5e|4/5|5) .*"}


def lookup(table):
    """Every name a driver has -> the drivers of that name. Kept, because the network may ask for ten printers in a row."""
    if lookup.kept[0] is not table:
        names = {}
        for driver in table:
            for make, several in driver.names:
                for model in each(several):
                    for key in keys(make, model):
                        names.setdefault(key, []).append(driver)
        lookup.kept = (table, names)
    return lookup.kept[1]


lookup.kept = (None, {})


def relative(wanted):
    try:
        lines = (SHARE / "relatives.tsv").read_text().splitlines()
    except OSError:
        return []
    for pattern, name in (line.split("\t") for line in lines if line and line[0] != "#"):
        if any(re.fullmatch(pattern, key) for key in wanted):
            return keys(*name.split("~"))
    return []


def choose(part, table):
    """The driver for a printer, and how it was found: by its "model", as a "relative" of a known one, by the "language" it
    says it speaks, or "none". Of all that fit, the free ones come first, then those made for this very family. A driver that
    still needs something from the maker gives way to PostScript and PCL XL: what works at once is better than a question."""
    best = None, "none"
    names, make = lookup(table), part.get("MFG", "")
    wanted = [k for field in ("MDL", "DES") for model in each(part.get(field, "")) for k in keys(make, model)]
    for how, these in (("model", wanted), ("relative", relative(wanted))):
        found = [d for k in these for d in names.get(k, ())]
        if found:
            best = min(found, key=Driver.rank), how; break
    if best[0] and not missing(best[0]):
        return best
    for pattern, name in LANGUAGES:
        if re.search(pattern, part.get("CMD", ""), re.I) and (not best[0] or name in ("postscript", "pclxl")):
            name += "58" if name == "escpos" and "58" in part.get("MDL", "") + part.get("DES", "") else ""
            fit = [d for d in table if re.search(GENERIC[name], d.nick, re.I)]
            if fit:
                return min(fit, key=Driver.rank), "language"
    return best


def ppd(driver):
    source, _, place = driver.place.partition("=")
    if source == "fold":
        sys.path.insert(0, str(HERE)) if str(HERE) not in sys.path else None
        import fold
        return fold.unpack(SHARE / "ppds.bin", place)
    if source == "file":
        raw = Path(place).read_bytes()
        return (gzip.decompress(raw) if raw[:2] == b"\x1f\x8b" else raw).decode("utf-8", "replace")
    if source == "program":                                   # gutenprint writes its PPDs when asked
        return subprocess.run([f"/usr/lib/cups/driver/{place.split(':')[0]}", "cat", place], capture_output=True, check=True, timeout=60).stdout.decode("utf-8", "replace")
    raise ValueError(driver.place)


PAPER = ("PageSize", "PageRegion", "ImageableArea", "PaperDimension")


def for_this_country(text):
    """A4 as the paper, and folio (F4, 215 x 330 mm, on every desk in Indonesia) by the name it has here."""
    sizes = {name: (float(w), float(h)) for name, w, h in re.findall(r'^\*PaperDimension ([^/:\s]+)[^:]*:\s*"\s*([\d.]+)\s+([\d.]+)', text, re.M)}
    a4 = next((n for n in ("A4", "a4") if n in sizes), None) or next((n for n, (w, h) in sizes.items() if abs(w - 595) < 2 and abs(h - 842) < 2 and "." not in n), None)
    if a4:
        text = re.sub(r"^\*Default(%s):.*$" % "|".join(PAPER), lambda m: f"*Default{m.group(1)}: {a4}", text, flags=re.M)
    folio = next((n for n, (w, h) in sizes.items() if abs(w - 610.5) < 3 and abs(h - 935.5) < 3 and "." not in n), None)
    if folio:
        text = re.sub(r"^\*(%s) %s(/[^:\n]*)?:" % ("|".join(PAPER), re.escape(folio)), lambda m: f"*{m.group(1)} {folio}/F4 (215 x 330 mm):", text, flags=re.M)
    return text


def whole_lines(text):
    """The driver that turns the picture of a page into the printer's language is started by dynos-raster: see lines.c."""
    line = re.compile(r'^(\*cupsFilter2?:\s*"application/vnd\.cups-raster\s[^"\n]*?)([\w.+-]+)"', re.M); names = {m.group(2) for m in line.finditer(text)} - {"-"}
    if len(names) != 1 or "dynos-raster" in names:
        return text
    name = names.pop()
    return line.sub(lambda m: m.group(0) if m.group(2) == "-" else f'{m.group(1)}dynos-raster"', line.sub(lambda m: f"*% driver: {name}\n{m.group(0)}", text, count=1))


# ---- CUPS, over its socket: whoever may use the socket is known by the kernel, so there is no password

class Local(http.client.HTTPConnection):
    def __init__(self):
        super().__init__("localhost", timeout=90)

    def connect(self):
        self.sock = socket.socket(socket.AF_UNIX); self.sock.settimeout(self.timeout); self.sock.connect(SOCKET)


def attribute(tag, name, *values):
    out = b""
    for value in values:
        data = struct.pack(">i", value) if isinstance(value, int) and not isinstance(value, bool) else bytes([value]) if isinstance(value, bool) else value.encode()
        out += bytes([tag]) + struct.pack(">H", len(name)) + name.encode() + struct.pack(">H", len(data)) + data
        name = ""
    return out


def ask(operation, *more, path="/", uri="ipp://localhost/", groups=b"", heads=None):
    """One question to CUPS. Returns its status and the groups of the answer: [(tag, {name: [values]})]."""
    body = struct.pack(">BBHI", 2, 0, operation, 1) + b"\x01" + attribute(0x47, "attributes-charset", "utf-8") + attribute(0x48, "attributes-natural-language", "en") \
        + attribute(0x45, "printer-uri", uri) + b"".join(more) + groups + b"\x03"
    c = Local(); c.request("POST", path, body, {"Content-Type": "application/ipp", **(heads or {})})
    ask.answer = c.getresponse().read()
    return ipp(ask.answer)


def ipp(data):
    status, at, groups, name = struct.unpack(">H", data[2:4])[0], 8, [], ""
    while at < len(data):
        tag = data[at]; at += 1
        if tag == 3:
            ipp.rest = data[at:]; break                       # a file may follow
        if tag < 0x10:
            groups.append((tag, {})); continue
        n = struct.unpack(">H", data[at:at + 2])[0]; name = data[at + 2:at + 2 + n].decode("utf-8", "replace") or name; at += 2 + n
        n = struct.unpack(">H", data[at:at + 2])[0]; value = data[at + 2:at + 2 + n]; at += 2 + n
        value = struct.unpack(">i", value)[0] if tag in (0x21, 0x23) and n == 4 else bool(value[0]) if tag == 0x22 and n else None if tag < 0x20 else value.decode("utf-8", "replace")
        if groups:
            groups[-1][1].setdefault(name, []).append(value)
    return status, groups


def queues():
    """The queues there are: name -> their description. Wakes CUPS if it sleeps."""
    status, groups = ask(0x4002, attribute(0x44, "requested-attributes", "printer-name", "printer-info", "device-uri", "printer-state", "printer-is-accepting-jobs",
                                           "printer-state-reasons", "printer-is-temporary", "queued-job-count", "printer-make-and-model"))
    return {g["printer-name"][0]: g for tag, g in groups if tag == 4 and "printer-name" in g and not g.get("printer-is-temporary", [False])[0]}


def devices(scheme, seconds):
    """What a backend of CUPS sees: [(address, device ID, name)]. CUPS starts it, because some of them run as root only."""
    status, groups = ask(0x400B, attribute(0x21, "timeout", seconds), attribute(0x42, "include-schemes", scheme), attribute(0x44, "requested-attributes", "all"),
                         heads={"Authorization": "PeerCred " + pwd.getpwuid(os.getuid()).pw_name})
    if status not in (0, 1, 2, 0x406):                       # 0x406: nothing was found
        say(f"CUPS did not look for printers ({scheme}): status {status:#x}")
    text = lambda g, name: (g.get(name) or [""])[0] or ""
    return [(text(g, "device-uri"), text(g, "device-id"), text(g, "device-info") or text(g, "device-make-and-model")) for tag, g in groups if tag == 4 and "device-uri" in g]


def queue_ppd(name):
    """The PPD that CUPS has for a queue."""
    status, _ = ask(0x400F, uri=f"ipp://localhost/printers/{name}")
    return ipp.rest.decode("utf-8", "replace") if status < 0x100 and ipp.rest.startswith(b"*PPD") else ""


# ---- what is remembered, and what is told

def missing(driver):
    """What this driver still needs from the maker, or nothing. HP's plug-in fits one version of HP's free driver only, and
    is needed again after that was updated."""
    def there(piece):
        return (STATE / "makers" / piece).exists() and (piece != "hp-plugin" or version("/var/lib/hp/hplip.state") == version("/etc/hp/hplip.conf"))
    return [n[2:] for n in driver.needs if n.startswith("m:") and not there(n[2:])]


def version(path):
    try:
        return (re.search(r"^version\s*=\s*([\d.]+)", Path(path).read_text(errors="replace"), re.M) or [0, path])[1]
    except OSError:
        return path


def load(name, otherwise):
    try:
        return json.loads((STATE / name).read_text())
    except (OSError, ValueError):
        return otherwise


def save(name, value):
    fresh = STATE / (name + ".new")
    fresh.write_text(json.dumps(value, indent=1, ensure_ascii=False)); fresh.replace(STATE / name)


def tell(title, text, key, actions=None, urgent=False):
    """Leaves a note for the person at the computer; a program of their session shows it (printer-notes)."""
    folder = RUN / "notes"
    try:
        path = folder / ("." + re.sub(r"[^A-Za-z0-9-]+", "-", key)[:80])
        path.write_text(json.dumps({"title": title, "text": text, "key": key, "actions": actions or {}, "urgent": urgent}, ensure_ascii=False))
        path.chmod(0o664); path.replace(folder / path.name[1:])
    except OSError as error:
        say("the note could not be left:", error)
