#!/usr/bin/env python3
"""Gives made-up files of Chromium and Thunderbird the keys of a Mac.   usage: label_keys_test.py"""
import struct, subprocess, sys, tempfile, zlib
from pathlib import Path

TOOL = Path(__file__).resolve().parents[1] / "profile/airootfs/usr/local/lib/dynos/label-keys"; failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
def pak(texts, aliases=((9, 1),), version=5, encoding=1):
    tail = b"".join(struct.pack("<HH", *a) for a in aliases); at = 12 + 6 * (len(texts) + 1) + len(tail); table = b""
    for number, text in [*texts.items(), (0, b"")]: table += struct.pack("<HI", number, at); at += len(text)
    return struct.pack("<IIHH", version, encoding, len(texts), len(aliases)) + table + tail + b"".join(texts.values())

def jar(files):
    """As Mozilla packs it: the list of the files first."""
    texts = [(n.encode(), t.encode(), zlib.compress(t.encode())[2:-4]) for n, t in files.items()]
    size = sum(46 + len(n) for n, _, _ in texts); at = 4 + size + 22; index = data = b""
    for n, t, z in texts:
        about = struct.pack("<HHHHHIIIHH", 20, 0, 8, 0, 0, zlib.crc32(t), len(z), len(t), len(n), 0)
        index += b"PK\1\2" + struct.pack("<H", 20) + about + struct.pack("<HHHII", 0, 0, 0, 0, at + len(data)) + n
        data += b"PK\3\4" + about + n + z
    return struct.pack("<I", 0) + index + b"PK\5\6" + struct.pack("<HHHHIIH", 0, 0, len(texts), len(texts), size, 4, 0) + data
ftl = """# Ctrl in a comment stays.
search = Search… { PLATFORM() ->
    [macos] <kbd>Cmd</kbd> <kbd>K</kbd>
   *[other] <kbd>Ctrl</kbd>+<kbd>K</kbd>
}
quit = { PLATFORM() ->
    [macos] Quit { -brand }
   *[other] Exit { -brand }
}
    .accesskey = { PLATFORM() ->
        [windows] x
       *[other] C
    }
tabs = Ctrl+Tab cycles, Ctrl+T opens
"""
mac = ftl.replace("<kbd>Ctrl</kbd>+<kbd>K</kbd>", "<kbd>⌘</kbd> <kbd>K</kbd>").replace("Ctrl+Tab cycles, Ctrl+T opens", "⌃Tab cycles, ⌘T opens")

old = {1: b"Ctrl", 2: b"Shift", 3: b"Alt", 4: b"", 5: b"Press Ctrl twice", 6: b"Switch tabs with Ctrl+Tab", 7: b"Control", 8: "Zoë".encode()}
new = {**old, 1: "⌘".encode(), 2: "⇧".encode(), 3: "⌥".encode(), 5: "Press ⌘ twice".encode(), 6: "Switch tabs with ⌃Tab".encode()}
with tempfile.TemporaryDirectory() as d:
    box = Path(d); browser, app, other = box / "usr/lib/chromium/locales/en-US.pak", box / "opt/Some App/locales/en-GB.pak", box / "usr/lib/old/locales/en-US.pak"
    for f, data in ((browser, pak(old)), (app, pak(old)), (other, pak(old, version=9))): f.parent.mkdir(parents=True); f.write_bytes(data)
    mail = box / "usr/lib/thunderbird/omni.ja"; mail.parent.mkdir(parents=True)
    mail.write_bytes(jar({"localization/en-US/a/keys.ftl": ftl, "localization/en-US/plain.ftl": "a = b\n", "chrome/x.ftl": "Ctrl"})); packed = mail.read_bytes()
    browser.chmod(0o640); snap = box / "snap/firefox/current/usr/lib/firefox/omni.ja"; snap.parent.mkdir(parents=True); snap.write_bytes(jar({"localization/en-US/b.ftl": "find = Find (Ctrl+F)\n"})); (box / "etc").mkdir()
    run = lambda: subprocess.run([sys.executable, "-B", str(TOOL), d], check=True, capture_output=True, text=True)
    first = run()
    ok("Chromium shows the keys of a Mac", browser.read_bytes() == pak(new)); ok("so does an app built on it", app.read_bytes() == pak(new))
    ok("a file of an unknown kind stays as it is, and is named", other.read_bytes() == pak(old, version=9) and "old" in first.stderr, first.stderr)
    ok("rights stay", browser.stat().st_mode & 0o777 == 0o640)
    texts = box / "usr/share/dynos/firefox/texts"; seen = (texts / "thunderbird/en-US/a/keys.ftl").read_text("utf-8")
    ok("Thunderbird has the texts of a Mac", seen == mac, seen); ok("only those that name keys", (texts / "thunderbird.list").read_text() == "en-US/a/keys.ftl\n" and len(list(texts.rglob("*.ftl"))) == 1)
    ok("its own file stays", mail.read_bytes() == packed)
    etc = box / "etc/firefox"; told = (etc / "dynos.cfg").read_text("utf-8")
    ok("a Firefox that nobody can change finds everything in /etc", "/etc/firefox/dynos/firefox/" in told and "/usr/share/dynos" not in told and all((etc / f).is_file() for f in ("defaults/pref/dynos.js", "dynos/firefox/chrome.manifest", "dynos/firefox/Keys.sys.mjs", "dynos/keys/keys.js", "dynos/keys/taken.json")), told)
    ok("with the texts of a snap", (etc / "dynos/firefox/texts/firefox/en-US/b.ftl").read_text("utf-8") == "find = Find (⌘F)\n" and (etc / "dynos/firefox/texts/firefox.list").read_text() == "en-US/b.ftl\n")
    ok("and no path of /usr/share is left in them", not [f for f in etc.rglob("*") if f.is_file() and "/usr/share/dynos" in f.read_text("utf-8")])
    before = {f: f.read_bytes() for f in box.rglob("*") if f.is_file()}; again = run(); ok("a second time changes nothing", before == {f: f.read_bytes() for f in box.rglob("*") if f.is_file()}, again.stdout); ok("no leftovers", not list(box.rglob("*.dynos")))
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
