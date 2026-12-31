"""Reads Windows files as far as dynOS needs it: what an .exe is called, its picture, what it was made for and what it wants to
find; and where an .lnk points to."""
import re
import struct
from pathlib import Path

MACHINES = {0x14C: "x86", 0x8664: "x64", 0xAA64: "arm64", 0x1C0: "arm", 0x1C4: "arm"}


class Exe:
    """Everything is read from the file as it is; what is broken in it stays empty."""

    def __init__(self, path):
        self.path = Path(path)
        self.machine, self.managed, self.screen, self.sections, self.needs, self.version, self.manifest = "", False, True, [], set(), {}, ""
        with self.path.open("rb") as f:
            self.data = f.read(400 << 20)        # an installer may be larger; what is wanted lies in front
        try:
            self._read()
        except (struct.error, IndexError, ValueError):
            pass

    def _at(self, rva):
        for name, address, length, raw, there in self.sections:
            if address <= rva < address + max(length, there):
                return raw + rva - address
        raise ValueError(rva)

    def _u(self, form, at):
        return struct.unpack_from("<" + form, self.data, at)

    def _read(self):
        d = self.data
        if d[:2] != b"MZ":
            return
        head, = self._u("I", 0x3C)
        if d[head:head + 4] != b"PE\0\0":
            self.machine = "dos"
            return
        machine, count, _, _, _, extra, _ = self._u("HHIIIHH", head + 4)
        self.machine = MACHINES.get(machine, hex(machine))
        top = head + 24
        wide = self._u("H", top)[0] == 0x20B
        self.screen = self._u("H", top + 68)[0] != 3          # 3: a program for the terminal
        folders = top + (112 if wide else 96)
        folder = lambda n: self._u("II", folders + 8 * n)
        for i in range(count):
            at = top + extra + 40 * i
            length, address, there, raw = self._u("IIII", at + 8)
            self.sections.append((d[at:at + 8].rstrip(b"\0").decode("latin-1"), address, length, raw, there))
        self.managed = folder(14)[0] != 0
        if folder(1)[0]:
            at = self._at(folder(1)[0])
            while self._u("I", at + 12)[0]:
                name = self._at(self._u("I", at + 12)[0])
                self.needs.add(d[name:d.index(b"\0", name)].decode("latin-1").lower())
                at += 20
        if folder(2)[0]:
            self._base = self._at(folder(2)[0])
            self._kinds = {kind: at for kind, at in self._list(self._base) if isinstance(kind, int)}
            if 16 in self._kinds:
                self._version(self._first(self._kinds[16]))
            if 24 in self._kinds:
                self.manifest = self._first(self._kinds[24]).decode("utf-8", "replace")

    # Resources are a tree of three levels: kind, name, language.
    def _list(self, at):
        named, numbered = self._u("HH", at + 12)
        for i in range(named + numbered):
            name, to = self._u("II", at + 16 + 8 * i)
            yield (name if name < 0x80000000 else "", self._base + (to & 0x7FFFFFFF))

    def _leaf(self, at):
        rva, length = self._u("II", at)
        start = self._at(rva)
        return self.data[start:start + length]

    def _first(self, kind):
        return self._leaf(next(self._list(next(self._list(kind))[1]))[1])

    def _version(self, block):
        text = block.decode("utf-16-le", "replace")
        for key in ("ProductName", "FileDescription", "ProductVersion", "CompanyName", "InternalName"):
            hit = re.search(key + "\0+([^\0]+)\0", text)
            if hit and hit[1].strip():
                self.version[key] = hit[1].strip()

    @property
    def name(self):
        """What a person calls it."""
        short, product = self.version.get("FileDescription", ""), self.version.get("ProductName", "")
        plain = lambda t: re.sub(r"\s*[®™©]|\s*\((?:x64|x86|64-bit|32-bit)\)", "", t).strip()
        for name in (short, product):
            if 1 < len(plain(name)) <= 32 and "Windows" not in name and not name.lower().endswith((".exe", ".dll")):
                return plain(name)
        return re.sub(r"[-_ ]*(x64|x86|win64|win32|portable)$", "", self.path.stem, flags=re.I) or self.path.stem

    @property
    def installs(self):
        """Does it put another app in place, or is it the app?"""
        said = " ".join([self.path.stem, *self.version.values()])
        return bool(re.search(r"set-?up|install(?!ed)|\bunpack", said, re.I) or any(s[0] == ".ndata" for s in self.sections)
                    or b"Inno Setup" in self.data[:4 << 20])

    def icon(self):
        """The largest picture in it, as the bytes of an .ico or .png file."""
        try:
            pictures = {name: self._leaf(next(self._list(at))[1]) for name, at in self._list(self._kinds[3])}
            group = self._first(self._kinds[14])
            count, = struct.unpack_from("<H", group, 4)
            best = max((struct.unpack_from("<BBBBHHIH", group, 6 + 14 * i) for i in range(count)), key=lambda e: ((e[0] or 256), e[5], e[6]))
        except (AttributeError, KeyError, ValueError, StopIteration, struct.error):
            return b""
        data = pictures.get(best[7], b"")
        if data[:4] == b"\x89PNG":
            return data
        return struct.pack("<HHHBBBBHHII", 0, 1, 1, *best[:6], len(data), 22) + data if data else b""


def shortcut(path):
    """(target, arguments, folder, picture) of an .lnk, as Windows paths. Empty strings where it says nothing."""
    d = Path(path).read_bytes()
    if d[:4] != b"L\0\0\0":
        return "", "", "", ""
    flags, = struct.unpack_from("<I", d, 20)
    at, target = 76, ""
    if flags & 1:                                # a list of ids, which only the shell of Windows understands
        at += 2 + struct.unpack_from("<H", d, at)[0]
    if flags & 2:
        length, head, kinds, _, base = struct.unpack_from("<IIIII", d, at)
        if kinds & 1:
            wide = struct.unpack_from("<I", d, at + 28)[0] if head >= 0x24 else 0
            if wide:
                target = d[at + wide:at + length].decode("utf-16-le", "replace").split("\0")[0]
            else:
                target = d[at + base:at + length].split(b"\0")[0].decode("cp1252", "replace")
        at += length
    said = {}
    for bit, name in ((4, "about"), (8, "relative"), (16, "folder"), (32, "arguments"), (64, "picture")):
        if flags & bit:
            count, = struct.unpack_from("<H", d, at)
            wide = 2 if flags & 128 else 1
            said[name] = d[at + 2:at + 2 + count * wide].decode("utf-16-le" if wide == 2 else "cp1252", "replace").split("\0")[0]    # Wine counts the end of the text too
            at += 2 + count * wide
    while at + 8 <= len(d):                      # the target with a variable in it, as %ProgramFiles%\…
        length, kind = struct.unpack_from("<II", d, at)
        if length < 8:
            break
        if kind == 0xA0000001 and not target:
            target = d[at + 268:at + 788].decode("utf-16-le", "replace").split("\0")[0]
        at += length
    return target, said.get("arguments", ""), said.get("folder", ""), said.get("picture", "")
