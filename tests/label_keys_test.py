#!/usr/bin/env python3
"""Gives made-up files of Chromium and LibreOffice the keys of a Mac.   usage: label_keys_test.py"""
import struct, subprocess, sys, tempfile
from pathlib import Path

TOOL = Path(__file__).resolve().parents[1] / "profile/airootfs/usr/local/lib/dynos/label-keys"; failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
def pak(texts, aliases=((9, 1),), version=5, encoding=1):
    tail = b"".join(struct.pack("<HH", *a) for a in aliases); at = 12 + 6 * (len(texts) + 1) + len(tail); table = b""
    for number, text in [*texts.items(), (0, b"")]: table += struct.pack("<HI", number, at); at += len(text)
    return struct.pack("<IIHH", version, encoding, len(texts), len(aliases)) + table + tail + b"".join(texts.values())

old = {1: b"Ctrl", 2: b"Shift", 3: b"Alt", 4: b"", 5: b"Press Ctrl twice", 6: b"Switch tabs with Ctrl+Tab", 7: b"Control", 8: "Zoë".encode()}
new = {**old, 1: "⌘".encode(), 2: "⇧".encode(), 3: "⌥".encode(), 5: "Press ⌘ twice".encode()}
with tempfile.TemporaryDirectory() as d:
    box = Path(d); browser, app, other = box / "usr/lib/chromium/locales/en-US.pak", box / "opt/Some App/locales/en-GB.pak", box / "usr/lib/old/locales/en-US.pak"
    office = box / "usr/lib/libreoffice/program/libvclplug_genlo.so"
    for f, data in ((browser, pak(old)), (app, pak(old)), (other, pak(old, version=9)), (office, b"\x7fELF\0a\0Ctrl\0Sag\0MyCtrl\0")): f.parent.mkdir(parents=True); f.write_bytes(data)
    browser.chmod(0o644); office.chmod(0o755)
    run = lambda: subprocess.run([sys.executable, "-B", str(TOOL), d], check=True, capture_output=True, text=True)
    first = run()
    ok("Chromium shows the keys of a Mac", browser.read_bytes() == pak(new)); ok("so does an app built on it", app.read_bytes() == pak(new))
    ok("a file of an unknown kind stays as it is, and is named", other.read_bytes() == pak(old, version=9) and "old" in first.stderr, first.stderr)
    ok("LibreOffice too, and nothing moves", office.read_bytes() == b"\x7fELF\0a\0" + "⌘".encode() + b"\0\0Sag\0MyCtrl\0"); ok("rights stay", (office.stat().st_mode & 0o777, browser.stat().st_mode & 0o777) == (0o755, 0o644))
    ok("a second time changes nothing", run().stdout == ""); ok("no leftovers", not list(box.rglob("*.dynos")))
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
