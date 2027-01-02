#!/usr/bin/env python3
"""dynos-quickshare against itself: one sends, one receives, over the loopback of a network of its own (bwrap), so that nothing of it can be
seen from outside. Somebody made up answers the questions. What this cannot show: a real phone, Bluetooth, and mDNS between two computers.
usage: quickshare_test.py     DYNOS_QUICKSHARED=path of the program of packages/quickshare, when it is not installed"""
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

TOOL = os.environ.get("DYNOS_QUICKSHARED") or shutil.which("dynos-quickshared")
SCRIPT = Path(__file__).resolve().parents[1] / "profile/airootfs/usr/local/bin/dynos-quickshare"
if not TOOL or not shutil.which("bwrap"):
    print("quickshare: skipped, dynos-quickshared or bwrap is not here")
    sys.exit(0)
if "QUICK_INSIDE" not in os.environ:
    with tempfile.TemporaryDirectory(prefix="quickshare-test-") as home:
        sys.exit(subprocess.run(["bwrap", "--unshare-net", "--unshare-pid", "--die-with-parent", "--ro-bind", "/", "/", "--dev", "/dev", "--proc", "/proc", "--tmpfs", "/run/dbus", "--tmpfs", "/tmp", "--bind", home, home,
                                 "--clearenv", "--setenv", "TMPDIR", home, "--setenv", "HOME", home, "--setenv", "PATH", os.environ["PATH"], "--setenv", "QUICK_INSIDE", "1", "--setenv", "DYNOS_QUICKSHARED", TOOL, "--setenv", "LANG", "C.UTF-8",
                                 "dbus-run-session", "--", sys.executable, __file__], timeout=120).returncode)

import gi  # noqa: E402

gi.require_version("Gio", "2.0")
from gi.repository import Gio, GLib  # noqa: E402

HOME = Path.home()
DOWN = HOME / "Downloads"
failures = []


def check(name, good, more=""):
    print(("ok   " if good else "FAILED ") + name + ("" if good else f"  {more}"), flush=True)
    if not good:
        failures.append(name)


def until(what, seconds=15):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if what():
            return True
        time.sleep(0.05)
    return False


# ---- somebody who reads notifications -------------------------------------------------------------------------------------------
notes, answers = [], ["accept"]
XML = """<node><interface name="org.freedesktop.Notifications">
  <method name="Notify"><arg type="s" direction="in"/><arg type="u" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="as" direction="in"/><arg type="a{sv}" direction="in"/><arg type="i" direction="in"/><arg type="u" direction="out"/></method>
  <method name="CloseNotification"><arg type="u" direction="in"/></method>
  <signal name="ActionInvoked"><arg type="u"/><arg type="s"/></signal><signal name="NotificationClosed"><arg type="u"/><arg type="u"/></signal></interface></node>"""


def called(bus, sender, path, interface, method, words, call):
    if method != "Notify":
        return call.return_value(None)
    title, text, actions = words.unpack()[3:6]
    notes.append((title, text))
    number = len(notes)
    call.return_value(GLib.Variant("(u)", (number,)))
    if "accept" in actions and answers[0]:
        GLib.timeout_add(150, lambda: bus.emit_signal(None, path, interface, "ActionInvoked", GLib.Variant("(us)", (number, answers[0]))) and False)


bus = Gio.bus_get_sync(Gio.BusType.SESSION)
bus.register_object("/org/freedesktop/Notifications", Gio.DBusNodeInfo.new_for_xml(XML).interfaces[0], called, None, None)
Gio.bus_own_name_on_connection(bus, "org.freedesktop.Notifications", Gio.BusNameOwnerFlags.NONE, None, None)
threading.Thread(target=GLib.MainLoop().run, daemon=True).start()
time.sleep(0.3)

# ---- the receiver ---------------------------------------------------------------------------------------------------------------
(DOWN).mkdir()
(DOWN / "photo 1.jpg").write_bytes(b"was here")
mine = HOME / "mine"
mine.mkdir()
photo, big = os.urandom(300_000), os.urandom(12_000_000)
(mine / "photo 1.jpg").write_bytes(photo)
(mine / "big é.bin").write_bytes(big)
(mine / "folder").mkdir()
(mine / "folder/a.txt").write_text("a")
env = dict(os.environ, DYNOS_QUICKSHARE_WAIT="3")
receiver = subprocess.Popen([sys.executable, SCRIPT, "receive"], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, env=env)
first = receiver.stdout.readline().split()
check("it can be reached", first[:1] == ["ready"], first)
there = f"127.0.0.1:{first[1]}"


def give(*paths, to=there):
    done = subprocess.run([sys.executable, SCRIPT, "send", to, "This one", *map(str, paths)], capture_output=True, text=True, timeout=40)
    if done.stderr:
        print(done.stderr[-600:], flush=True)
    return done.returncode, [json.loads(line) for line in done.stdout.splitlines() if line.startswith("{")]


code, steps = give(mine / "photo 1.jpg")
check("sent", code == 0 and steps[-1:] == [{"done": True}], steps[-2:])
check("it lies beside what was there", until(lambda: (DOWN / "photo 1 2.jpg").exists()) and (DOWN / "photo 1 2.jpg").read_bytes() == photo and (DOWN / "photo 1.jpg").read_bytes() == b"was here")
told = [s["code"] for s in steps if "code" in s]
check("both show the same number of four digits", len(told) == 1 and re.fullmatch(r"\d{4}", told[0]) and notes and f"Code: {told[0]}" in notes[0][1], (told, notes[:1]))
check("the question says what and how much", notes and "photo 1.jpg, 300 KB" in notes[0][1], notes[:1])

code, steps = give(mine / "big é.bin", mine / "photo 1.jpg", mine / "folder")
check("three at once, one of them a folder", code == 0 and until(lambda: (DOWN / "folder.zip").exists() and (DOWN / "photo 1 3.jpg").exists()), (code, steps[-1:], notes[-1:]))
check("the large one is whole", (DOWN / "big é.bin").read_bytes() == big)
check("there was progress", len([s for s in steps if s.get("sent")]) >= 1 and steps[-2].get("sent") == steps[-2].get("total"), steps[-3:])

answers[0] = "decline"
before = sorted(at.name for at in DOWN.iterdir())
code, steps = give(mine / "photo 1.jpg")
check("declined", code == 1 and "declined" in steps[-1].get("error", ""), steps)
answers[0] = ""
code, steps = give(mine / "photo 1.jpg")
check("nobody answers: nothing comes in", code == 1 and "error" in steps[-1], steps)
check("nothing was written then", before == sorted(at.name for at in DOWN.iterdir()), sorted(at.name for at in DOWN.iterdir()))

# A name that wants to go elsewhere. Nobody can send that with our program; the question is asked of the class itself.
import importlib.util  # noqa: E402
from importlib.machinery import SourceFileLoader  # noqa: E402

spec = importlib.util.spec_from_loader("quick", SourceFileLoader("quick", str(SCRIPT)))
quick = importlib.util.module_from_spec(spec)
sys.dont_write_bytecode = True
spec.loader.exec_module(quick)
one = quick.Receiver()
one.folder, said = HOME, []
one.tell = lambda **what: said.append(what)
for name in ("../x", "/etc/passwd", "a/b", "..", "a\\b", "", "a\0b"):
    one.ask({"ask": "1.2.3.4:5", "from": "Phone", "files": [name], "size": 3, "code": "1234"})
check("names with a way in them are refused without a question", said == [{"id": "1.2.3.4:5", "yes": False}] * 7 and not one.asked, said)
one.ask({"ask": "1.2.3.4:5", "from": "Phone", "files": ["a"], "size": 1 << 49, "code": "1234"})
check("more than the disk has room for is refused", said[-1]["yes"] is False and "not enough room" in notes[-1][1], notes[-1:])
check("signs that turn a name round are not shown", quick.plain("Ph\u202eone\n") == "Phone")
check("sizes", [quick.size(n) for n in (0, 999, 1500, 12_000_000, 2_000_000_000)] == ["0 bytes", "999 bytes", "1.5 KB", "12 MB", "2 GB"], [quick.size(n) for n in (0, 999, 1500, 12_000_000, 2_000_000_000)])

receiver.terminate()
check("it ends when it is turned off", receiver.wait(10) == 0)
check("nothing is left behind", not list(DOWN.glob(".quickshare-*")) and not subprocess.run(["pgrep", "-x", "dynos-quickshar"], capture_output=True).stdout, list(DOWN.iterdir()))
code, steps = give(mine / "photo 1.jpg")
check("nobody is there any more", code == 1 and "error" in steps[-1], steps)

print("quickshare: " + (f"{len(failures)} failed" if failures else "all passed"))
sys.exit(bool(failures))
