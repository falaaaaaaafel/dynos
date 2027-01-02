#!/usr/bin/env python3
"""A disk that is plugged in while the screen is locked waits for the unlocking (drives.c). On a message bus of its own, with stand-ins
for UDisks2, logind and the compositor: no disk, no screen and no service of this computer is touched.
usage: drives_test.py PROGRAM     the built drives"""
import json, os, shutil, socket, subprocess, sys, tempfile, threading, time

try:
    import gi
    gi.require_version("Gio", "2.0")
    from gi.repository import Gio, GLib
except (ImportError, ValueError):
    gi = None
if not gi or not shutil.which("dbus-run-session"):
    print("NOT TESTED: disks while the screen is locked, there is no dbus-run-session or no python-gobject here")
    sys.exit(0)
PROGRAM = os.path.abspath(sys.argv[1])
if "DRIVES_INSIDE" not in os.environ:
    sys.exit(subprocess.run(["dbus-run-session", "--", sys.executable, "-B", os.path.abspath(__file__), PROGRAM], env={**os.environ, "DRIVES_INSIDE": "1"}).returncode)

work = tempfile.mkdtemp(prefix="dynos-drives-")
bus = Gio.bus_get_sync(Gio.BusType.SESSION)
ROOT, LOGIN = "/org/freedesktop/UDisks2", "org.freedesktop.login1"
hint, covered, asked, mounts, notes, disks, failed = False, "false", 0, [], [], {}, 0
GLib.Variant.new_bytes = lambda text: GLib.Variant("aay", [text.encode() + b"\0"] if text else [])


def check(name, good, detail=""):
    global failed
    failed += not good
    print(("OK    " if good else "FAIL  ") + name + (f": {detail}" if not good else ""), flush=True)


def parts(name):
    return {"org.freedesktop.UDisks2.Block": {"IdLabel": GLib.Variant("s", name), "IdUsage": GLib.Variant("s", "filesystem"), "HintAuto": GLib.Variant("b", True)},
            "org.freedesktop.UDisks2.Filesystem": {"MountPoints": GLib.Variant.new_bytes(disks.get(name))}}


def signal(path, interface, name, kinds, *values):
    bus.emit_signal(None, path, interface, name, GLib.Variant(kinds, values))


def plug(name, mount=""):
    disks[name] = mount
    signal(ROOT, "org.freedesktop.DBus.ObjectManager", "InterfacesAdded", "(oa{sa{sv}})", f"{ROOT}/block_devices/{name}", parts(name))


def pull(name):
    del disks[name]
    signal(ROOT, "org.freedesktop.DBus.ObjectManager", "InterfacesRemoved", "(oas)", f"{ROOT}/block_devices/{name}", ["org.freedesktop.UDisks2.Block"])


def moved(name, mount):
    disks[name] = mount
    signal(f"{ROOT}/block_devices/{name}", "org.freedesktop.DBus.Properties", "PropertiesChanged", "(sa{sv}as)", "org.freedesktop.UDisks2.Filesystem", {"MountPoints": GLib.Variant.new_bytes(mount)}, [])


def logind(locked):
    global hint
    hint = locked
    signal("/org/freedesktop/login1/session/_32", "org.freedesktop.DBus.Properties", "PropertiesChanged", "(sa{sv}as)", LOGIN + ".Session", {"LockedHint": GLib.Variant("b", locked)}, [])


def called(bus_, who, path, interface, method, words, call, *_):
    if method == "GetManagedObjects":
        return call.return_value(GLib.Variant("(a{oa{sa{sv}}})", ({f"{ROOT}/block_devices/{name}": parts(name) for name in list(disks)},)))
    if method == "Notify":
        notes.append(words.unpack()[4])
        return call.return_value(GLib.Variant("(u)", (1,)))
    name = path.rsplit("/", 1)[1]
    mounts.append(name)
    call.return_value(GLib.Variant("(s)", ("/run/media/" + name,)))
    moved(name, "/run/media/" + name)


MANAGER = Gio.DBusNodeInfo.new_for_xml('<node><interface name="org.freedesktop.DBus.ObjectManager"><method name="GetManagedObjects"><arg type="a{oa{sa{sv}}}" direction="out"/></method></interface></node>').interfaces[0]
FILES = Gio.DBusNodeInfo.new_for_xml('<node><interface name="org.freedesktop.UDisks2.Filesystem"><method name="Mount"><arg type="a{sv}" direction="in"/><arg type="s" direction="out"/></method></interface></node>').interfaces[0]
SESSION = Gio.DBusNodeInfo.new_for_xml(f'<node><interface name="{LOGIN}.Session"><property name="LockedHint" type="b" access="read"/></interface></node>').interfaces[0]
NOTES = Gio.DBusNodeInfo.new_for_xml('<node><interface name="org.freedesktop.Notifications"><method name="Notify">' + "".join(f'<arg type="{kind}" direction="in"/>' for kind in ("s", "u", "s", "s", "s", "as", "a{sv}", "i")) + '<arg type="u" direction="out"/></method></interface></node>').interfaces[0]
NAMES = ("stick", "card", "late", "gone", "before", "left")
bus.register_object(ROOT, MANAGER, called, None, None)
bus.register_object("/org/freedesktop/Notifications", NOTES, called, None, None)
for name in NAMES:
    bus.register_object(f"{ROOT}/block_devices/{name}", FILES, called, None, None)
bus.register_object("/org/freedesktop/login1/session/auto", SESSION, None, lambda *_: GLib.Variant("b", hint), None)
for name in ("org.freedesktop.UDisks2", "org.freedesktop.Notifications", LOGIN):
    bus.call_sync("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "RequestName", GLib.Variant("(su)", (name, 0)), None, Gio.DBusCallFlags.NONE, 2000, None)

# The compositor: "locked" -> true or false; None: it hears the question and does not answer.
os.makedirs(work + "/hypr/test")
door = socket.socket(socket.AF_UNIX); door.bind(work + "/hypr/test/.socket.sock"); door.listen(8)
silent = []


def compositor():
    global asked
    while True:
        one, _ = door.accept()
        if one.recv(100) == b"locked":
            asked += 1
        if covered is None:
            silent.append(one)
            continue
        one.sendall(covered.encode()); one.close()


threading.Thread(target=compositor, daemon=True).start()
loop = GLib.MainLoop()
threading.Thread(target=loop.run, daemon=True).start()


def until(good, seconds=3.0):
    end = time.monotonic() + seconds
    while not good() and time.monotonic() < end:
        time.sleep(0.02)
    return good()


def shown():
    with open(work + "/dynos-drives.json") as f:
        return {one["name"] for one in json.load(f)}


plug("before", "/run/media/before")
program = subprocess.Popen([PROGRAM], env={**os.environ, "DBUS_SYSTEM_BUS_ADDRESS": os.environ["DBUS_SESSION_BUS_ADDRESS"], "XDG_RUNTIME_DIR": work, "HYPRLAND_INSTANCE_SIGNATURE": "test"})
until(lambda: os.path.exists(work + "/dynos-drives.json"))
check("what is mounted already is left alone", shown() == {"before"} and not mounts and not asked)
plug("stick")
check("a disk is there at once", until(lambda: "stick" in shown(), 0.9) and mounts == ["stick"], mounts)
plug("left"); until(lambda: "left" in shown()); moved("left", "")
check("one that a person unmounted", until(lambda: "left" not in shown()))
mounts.clear()

# ---- locked, and logind says it
logind(True)
plug("card"); plug("gone")
time.sleep(1.3)
check("locked: nothing is mounted", not mounts, mounts)
check("... and what was there stays", shown() == {"before", "stick"}, shown())
pull("gone")
time.sleep(0.2)
logind(False)
check("unlocked: it is there at once", until(lambda: "card" in shown(), 0.8), mounts)
time.sleep(0.3)
check("... only what waited: not what is gone, nor what a person unmounted", mounts == ["card"] and not notes, (mounts, notes))
pull("card")
check("one that is pulled out while it is in use gets its word", until(lambda: len(notes) == 1), notes)
mounts.clear()

# ---- locked, and only the compositor knows
covered = "true"
plug("late")
time.sleep(1.3)
check("a lock that logind does not hear of", not mounts, mounts)
covered = None
time.sleep(1.5)
check("... nor does silence of the compositor unlock", not mounts, mounts)
covered = "false"
check("... it is there a moment after the unlocking", until(lambda: mounts == ["late"] and "late" in shown(), 2.5), mounts)
before = asked
time.sleep(1.5)
check("nobody is asked while nothing waits", asked == before, asked - before)
pull("late"); time.sleep(0.2); door.close(); os.remove(work + "/hypr/test/.socket.sock"); plug("late")
check("without a compositor there is nothing to lock", until(lambda: mounts == ["late", "late"]), mounts)
check("it still runs", program.poll() is None)

program.terminate(); program.wait()
shutil.rmtree(work)
os._exit(1 if failed else 0)
