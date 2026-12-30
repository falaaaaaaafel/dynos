#!/usr/bin/env python3
"""Folds PPDs (what a driver says of one printer) into one small file, and finds one of them again quickly.

Eleven thousand PPDs are more than 800 MB of text that says nearly the same each time. Packed one by one, as they come,
they are still 100 MB; packed in groups of neighbours they are a few MB, and one of them is read in a tenth of a second.

  fold.py drivers FOOMATIC-DRIVERS GS-HELP BIN      the drivers of foomatic whose programs are here
  fold.py fold OUT FOLDER...                        OUT.bin and OUT.tsv
"""
import gzip
import lzma
import os
import re
import shutil
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

GROUP = 6 << 20                                 # text in one group: more is smaller, and slower to read
SHELL = set("if then else elif fi do done while for in case esac echo test printf cat sed perl awk sh bash read print my exit true false exec tr cut head tail grep export set eval unset length rm mktemp".split())
HEAD = re.compile(r'^\*(1284DeviceID|ModelName|NickName|ShortNickName|Product|Manufacturer|LanguageVersion|FileVersion|cupsFilter2?|cupsLanguages|hpPrinterLanguage|driverName|DefaultPageSize)\s*:\s*(.*)$', re.M)
COMMAND = re.compile(r'^\*FoomaticRIPCommandLine[^:]*:\s*"([^"]*)"', re.M)
OPTION = re.compile(r'^\*FoomaticRIPOption[^"\n]*"([^"]*\|[^"]*)"', re.M)          # an option can hold the program that comes last


def programs(line):
    """What a command line starts: programs as c:NAME, devices of Ghostscript as g:NAME."""
    line = line.replace("&amp;", "&").replace("&gt;", ">").replace("&lt;", "<").replace("&quot;", '"').replace("&apos;", "'")
    found = {"g:" + d for d in re.findall(r"-sDEVICE=([\w-]+)", line)}
    line = re.sub(r"""'[^']*'|"[^"]*\"""", " ", line)                                  # words that are printed, and what sed is told
    for name in re.findall(r"(?:^|[|;(`]|&&|\bthen\b|\belse\b)\s*(?:[A-Z_]+=\S*\s+)*([A-Za-z][\w./+-]*)(?![\w./+=-])", line):
        if name.rsplit("/", 1)[-1] not in SHELL | {""} and "=" not in name:
            found.add("c:" + name.rsplit("/", 1)[-1])
    return found


def head(text):
    """The few lines of a PPD that say which printer it is for and what it needs."""
    found = {}
    for key, value in HEAD.findall(text[:400_000]):
        value = value.strip()
        value = value[1:].split('"')[0] if value.startswith('"') else value
        found.setdefault(key, []).append(value.strip())
    names = []
    for line in found.get("1284DeviceID", []):
        part = {k.strip().upper(): v.strip() for k, _, v in (x.partition(":") for x in line.split(";")) if v}
        make, model = part.get("MFG") or part.get("MANUFACTURER") or "", part.get("MDL") or part.get("MODEL") or ""
        if model:
            names.append(f"{make}~{model}")
    make = (found.get("Manufacturer") or [""])[0]
    names += [f"{make}~{m}" for m in found.get("ModelName", [])]
    names += [f"{make}~{m.strip('() ')}" for m in found.get("Product", []) if not m.lower().startswith("(ghostscript") and "ghostscript" not in m.lower()]
    needs = set()
    for value in found.get("cupsFilter", []) + found.get("cupsFilter2", []):
        name = value.split()[-1] if value.split() else "-"
        if name != "-" and "cups-command" not in value:
            needs.add("f:" + name.rsplit("/", 1)[-1])
    if "f:foomatic-rip" in needs:
        text = re.sub(r"&&\r?\n", "", text)      # foomatic folds long lines, in the middle of words
        for line in COMMAND.findall(text):
            needs |= programs(line)
        for line in OPTION.findall(text):
            needs |= programs(line[line.index("|"):])
        needs |= {"g:" + d for d in re.findall(r"-sDEVICE=([\w-]+)", text)}      # some choose the device by an option
    flags = {"language": (found.get("LanguageVersion") or ["English"])[0].lower(), "speaks": (found.get("hpPrinterLanguage") or [""])[0]}
    sizes = [tuple(float(n) for n in m) for m in re.findall(r'^\*PaperDimension [^:]+:\s*"\s*([\d.]+)\s+([\d.]+)', text, re.M)]
    if any(abs(w - 595) < 2 and abs(h - 842) < 2 for w, h in sizes):
        flags["a4"] = "1"
    if any(abs(w - 610.5) < 3 and abs(h - 935.5) < 3 for w, h in sizes):
        flags["f4"] = "1"
    if re.search(r"^\*(VariablePaperSize:\s*True|CustomPageSize True)", text, re.M):
        flags["any"] = "1"
    return {"make": make, "names": list(dict.fromkeys(n for n in names if n.strip("~ "))), "nick": (found.get("NickName") or found.get("ShortNickName") or ["?"])[0],
            "needs": sorted(needs), "flags": flags}


def line(family, place, h):
    clean = lambda s: re.sub(r"[\t\r\n|]+", " ", s)
    return "\t".join((family, place, "|".join(clean(n) for n in h["names"]), clean(h["nick"]), ",".join(h["needs"]),
                      ";".join(f"{k}={clean(v)}" for k, v in h["flags"].items() if v)))


def read(path):
    raw = Path(path).read_bytes()
    raw = gzip.decompress(raw) if raw[:2] == b"\x1f\x8b" else raw
    try:
        return raw.decode()
    except UnicodeDecodeError:
        return raw.decode("latin-1")


def pack(texts):
    return lzma.compress("".join(texts).encode("utf-8", "surrogateescape"), preset=9 | lzma.PRESET_EXTREME)


def unpack(archive, place):
    """One PPD out of OUT.bin."""
    start, size, first, length = (int(n) for n in place.split(":"))
    with open(archive, "rb") as f:
        f.seek(start)
        return lzma.decompress(f.read(size))[first:first + length].decode("utf-8", "surrogateescape")


def fold(out, folders):
    groups, seen, count = [[]], set(), 0
    for folder in folders:
        folder = Path(folder)
        family = "ps" if folder.name == "PPD" else folder.name
        size = 0
        groups.append([])
        for path in sorted(p for p in folder.rglob("*") if p.is_file() and re.search(r"\.ppd(\.gz)?$", p.name, re.I)):
            text = read(path)
            if hash(text) in seen or "*PPD-Adobe" not in text[:2000]:
                continue
            seen.add(hash(text))
            h = head(text)
            if not h["names"]:
                print("no name:", path, file=sys.stderr)
                continue
            if size > GROUP:
                groups.append([]); size = 0
            groups[-1].append((family, h, text)); size += len(text); count += 1
    groups = [g for g in groups if g]
    with ProcessPoolExecutor(os.cpu_count()) as pool, open(out + ".bin", "wb") as binary, open(out + ".tsv", "w", encoding="utf-8", errors="replace") as table:
        for group, packed in zip(groups, pool.map(pack, [[t for _, _, t in g] for g in groups])):
            start, first = binary.tell(), 0
            binary.write(packed)
            for family, h, text in group:
                length = len(text.encode("utf-8", "surrogateescape"))
                print(line(family, f"{start}:{len(packed)}:{first}:{length}", h), file=table)
                first += length
    print(f"PPDs: {count} in {len(groups)} groups, {os.path.getsize(out + '.bin')} bytes")


def drivers(folder, help_file, more):
    devices = set(re.findall(r"^   (\S.*)$", Path(help_file).read_text(), re.M) and " ".join(re.findall(r"^   (\S.*)$", Path(help_file).read_text(), re.M)).split())
    for path in sorted(Path(folder).glob("*.xml")):
        text = path.read_text(encoding="utf-8", errors="replace")
        name = re.search(r"<name>(.*?)</name>", text)
        command = re.search(r"<prototype>(.*?)</prototype>", text, re.S)
        if not name or not command or not command.group(1).strip() or "<nonfreesoftware" in text or re.search(r"OutputFile=(&quot;)?\|", text):      # Ghostscript opens no pipes any more
            continue
        needs = programs(command.group(1))
        missing = [n for n in needs if (n[0] == "g" and n[2:] not in devices) or (n[0] == "c" and not shutil.which(n[2:]) and not (Path(more) / n[2:]).exists())]
        print(name.group(1)) if not missing else print("left out:", name.group(1), *missing, file=sys.stderr)


if __name__ == "__main__":
    {"fold": lambda a: fold(a[0], a[1:]), "drivers": lambda a: drivers(*a)}[sys.argv[1]](sys.argv[2:])
