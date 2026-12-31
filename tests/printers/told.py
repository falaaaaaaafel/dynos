#!/usr/bin/env python3
"""What goes wrong with a printer is told, and does not hold up the next one. No printer, no CUPS, no root: small scripts and a made-up desktop.
usage: told.py     Needs python-gobject and dbus-run-session."""
import hashlib, importlib.machinery, importlib.util, json, os, shutil, subprocess, sys, tempfile, time
from pathlib import Path

PARTS = Path(__file__).resolve().parents[2] / "packages/printing/root/usr/lib/dynos-printing"; failed = 0; sys.dont_write_bytecode = True
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
def load(name):
    loader = importlib.machinery.SourceFileLoader(name.replace("-", "_"), str(PARTS / name)); m = importlib.util.module_from_spec(importlib.util.spec_from_loader(loader.name, loader)); loader.exec_module(m); return m

if sys.argv[1:2] == ["desktop"]:                # inside dbus-run-session: a desktop that shows nothing, but remembers
    from gi.repository import Gio, GLib
    box, shown = Path(sys.argv[2]), []
    API = Gio.DBusNodeInfo.new_for_xml("""<node><interface name="org.freedesktop.Notifications"><method name="Notify"><arg type="s" direction="in"/><arg type="u" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="as" direction="in"/><arg type="a{sv}" direction="in"/><arg type="i" direction="in"/><arg type="u" direction="out"/></method><method name="CloseNotification"><arg type="u" direction="in"/></method></interface></node>""").interfaces[0]
    def call(bus, who, path, interface, method, values, answer):
        shown.append([method, values.unpack()[3] if method == "Notify" else values.unpack()[0], time.time()]); (box / "shown").write_text(json.dumps(shown)); answer.return_value(GLib.Variant("(u)", (len(shown),)) if method == "Notify" else None)
    bus = Gio.bus_get_sync(Gio.BusType.SESSION); bus.register_object("/org/freedesktop/Notifications", API, call, None, None); Gio.bus_own_name_on_connection(bus, "org.freedesktop.Notifications", 0, None, None)
    def start(): notes = subprocess.Popen([sys.executable, "-B", __file__, "notes", str(box)]); GLib.child_watch_add(0, notes.pid, lambda *_: loop.quit())
    loop = GLib.MainLoop(); GLib.timeout_add(300, lambda: start()); GLib.timeout_add_seconds(20, loop.quit); loop.run(); sys.exit()
if sys.argv[1:2] == ["notes"]: n = load("printer-notes"); n.NOTES, n.HOW_LONG = Path(sys.argv[2]) / "notes", 4; sys.exit(n.main())

box = Path(tempfile.mkdtemp(prefix="dynos-told-")); tools = box / "tools"; tools.mkdir(); (box / "notes").mkdir(); (box / "state").mkdir(); (box / "share").mkdir()
def tool(name, text): (tools / name).write_text("#!/bin/bash\n" + text + "\n"); (tools / name).chmod(0o755)
os.environ["PATH"] = f"{tools}:{os.environ['PATH']}"; sys.path.insert(0, str(PARTS)); import printers
printers.RUN, printers.STATE, printers.SHARE, printers.say = box, box / "state", box / "share", lambda *a: None
notes = lambda: sorted(json.loads(p.read_text())["title"] for p in (box / "notes").iterdir())
def clear(): [p.unlink() for p in (box / "notes").iterdir()]

# 1. "Get It" while dynOS is being updated: pacman is busy
g = load("printer-get"); (box / "archive").write_bytes(b"from the maker"); g.RECIPES["samsung"] = lambda file, work, root: (root / "usr").mkdir() or "1"
(box / "share/makers.tsv").write_text(f"samsung\tSamsung\t1\t{hashlib.sha256(b'from the maker').hexdigest()}\thttps://example.org/file\n")
tool("curl", f'while [[ $1 != -o ]]; do shift; done; cp "{box}/archive" "$2"'); tool("pacman", 'echo "error: failed to init transaction (unable to lock database)" >&2; exit 1')
held = os.dup(2); os.dup2(os.open(os.devnull, os.O_WRONLY), 2)
try: g.main("samsung"); done = True
except BaseException: done = False
os.dup2(held, 2); ok("the maker's software could not be installed, and that is said", not done and notes() == ["The software from Samsung could not be installed"], notes()); clear()

# 2. Two printers; CUPS does not take the first
s = load("printer-setup"); s.tell = printers.tell; s.say = printers.say; s.gone = lambda: None; s.driverless = set; made = []
s.on_usb = lambda: [("usb://A/One?serial=1", "MFG:A;MDL:One;"), ("usb://B/Two?serial=2", "MFG:B;MDL:Two;")]
printers.queues = dict; printers.index = lambda *_: []; printers.shown = lambda part: part["MDL"]; printers.choose = lambda *_: (object(), "name")
def setup(uri, title, *_):
    if title == "One": raise RuntimeError("lpadmin: Unable to copy PPD file.")
    made.append(title)
s.setup = setup
try: s.usb()
except RuntimeError: pass
ok("a printer that cannot be set up does not keep the next one from its queue", made == ["Two"], made); ok("and is named", notes() == ["One could not be set up"], notes()); clear()

# 3. A question is open when the paper runs out, and nobody answers it
def note(name, title, actions=None): (box / f"notes/.{name}").write_text(json.dumps({"title": title, "text": "", "actions": actions or {}})); (box / f"notes/.{name}").rename(box / f"notes/{name}")
note("a", "Get it?", {"get:x": "Get It", "": "Not Now"}); job = subprocess.Popen(["dbus-run-session", "--", sys.executable, "-B", __file__, "desktop", str(box)], stderr=subprocess.DEVNULL)
time.sleep(2.5); note("b", "The paper is empty"); written = time.time(); job.wait(); shown = json.loads((box / "shown").read_text())
late = next((when - written for method, what, when in shown if what == "The paper is empty"), None)
ok("a note is shown while a question is open", late is not None and late < 1.5, (late, shown)); ok("a question that nobody answered goes away with the program that waits for the answer", ["CloseNotification", 1] in [x[:2] for x in shown], shown)
shutil.rmtree(box); sys.exit(bool(failed))
