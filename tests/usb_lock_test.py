#!/usr/bin/env python3
"""USB devices that are plugged in while the screen is locked (usr/local/lib/dynos/usb-lock). On a made-up /sys, with a small stand-in
for what the kernel does in it, and with a stand-in for logind on a message bus of its own: no device and no service of this computer
is touched."""
import importlib.machinery, importlib.util, os, pathlib, shutil, signal, socket, subprocess, sys, tempfile, threading, time
sys.dont_write_bytecode = True
HERE = pathlib.Path(__file__).resolve().parent
PROGRAM = HERE.parent / "profile/airootfs/usr/local/lib/dynos/usb-lock"
LOGIN = "org.freedesktop.login1"
failed = 0


def check(name, good, detail=""):
    global failed
    failed += not good
    print(("OK    " if good else "FAIL  ") + name + (f": {detail}" if not good else ""), flush=True)


def load():
    loader = importlib.machinery.SourceFileLoader("usb_lock", str(PROGRAM))
    module = importlib.util.module_from_spec(importlib.util.spec_from_loader("usb_lock", loader))
    loader.exec_module(module)
    return module


if sys.argv[1:2] == ["--program"]:  # the program itself, with other places and shorter times
    m, work = load(), sys.argv[2]
    m.DEVICES, m.INPUTS, m.HELD, m.GONE, m.LATE = work + "/sys/bus/usb/devices", work + "/sys/class/input", work + "/held", 1.0, 2.0

    def uevents():
        kernel = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM | socket.SOCK_NONBLOCK)
        kernel.bind(work + "/uevents")
        os.rename(work + "/uevents", work + "/kernel")
        return kernel
    m.uevents = uevents
    m.release() if sys.argv[3:] == ["release"] else m.serve()
    sys.exit(0)

try:
    import gi
    gi.require_version("Gio", "2.0")
    from gi.repository import Gio, GLib
except (ImportError, ValueError):
    gi = None
if not gi or not shutil.which("dbus-run-session"):
    print("NOT TESTED: USB while the screen is locked, there is no dbus-run-session or no python-gobject here")
    sys.exit(0)
if "USB_LOCK_INSIDE" not in os.environ:
    sys.exit(subprocess.run(["dbus-run-session", "--", sys.executable, "-B", os.path.abspath(__file__)], env={**os.environ, "USB_LOCK_INSIDE": "1"}).returncode)

LETTERS = "10000 0 0 fffffffffffffffe"
KEYBOARD, STICK, HUB = (bytes([18, 1, 0, 2, kind, 0, 0, 64]) + bytes(10) + bytes([9, 2, 34, 0, 1, 1, 0, 160, 50, 9, 4, 0, 0, 1, *face, 0])
                        for kind, face in ((0, (3, 1, 1)), (0, (8, 6, 80)), (9, (9, 0, 0))))
PCI, T2 = "devices/pci0000:00/0000:00:14.0", "devices/pci0000:00/0000:00:1d.0/0000:02:00.1/apple_t2_bridge.vhci.0"


class Kernel:
    """What the kernel does in /sys: a device gets the rule of its controller when it is found, and what hangs on a hub is found when the
    hub is let in."""

    def __init__(self, work, t2=True, lid=True):
        self.work, self.sys, self.plugged, self.done = work, pathlib.Path(work, "sys"), {}, False
        self.lock = threading.RLock()
        for folder in ("bus/usb/devices", "bus/pci/drivers/xhci_hcd", "bus/auxiliary/drivers/apple_t2_vhci_hcd.vhci", "bus/usb/drivers/usb", "class/input"):
            (self.sys / folder).mkdir(parents=True)
        self.controller(PCI, "pci", "xhci_hcd", {"usb1": "0002", "usb2": "0003"})
        if lid:
            self.input("devices/platform/PNP0C0D:00/input/input0", "0", "1")
        if t2:
            self.controller(T2, "auxiliary", "apple_t2_vhci_hcd.vhci", {"usb5": "0002"})
            self.wake_t2()
        threading.Thread(target=self.watch, daemon=True).start()

    def put(self, at, **files):
        at.mkdir(parents=True, exist_ok=True)
        for name, text in files.items():
            (at / name).write_bytes(text if isinstance(text, bytes) else (text + "\n").encode())

    def controller(self, at, kind, driver, hubs):
        host = self.sys / at
        host.mkdir(parents=True, exist_ok=True)
        (host / "subsystem").symlink_to(self.sys / "bus" / kind)
        (host / "driver").symlink_to(self.sys / "bus" / kind / "drivers" / driver)
        for hub, product in hubs.items():
            self.put(host / hub, authorized="1", authorized_default="1", idVendor="1d6b", idProduct=product)
            (host / hub / "driver").symlink_to(self.sys / "bus/usb/drivers/usb")
            (self.sys / "bus/usb/devices" / hub).symlink_to(host / hub)
            for port in range(1, 9):
                self.put(host / hub / f"{hub[3:]}-0:1.0" / f"{hub}-port{port}", connect_type="hardwired" if (hub, port) == ("usb1", 7) else "hotplug")
            self.tell("add", "usb", "usb_device")

    def input(self, at, keys, switches="0", bus="0003"):
        place = self.sys / at
        self.put(place / "capabilities", key=keys, sw=switches)
        self.put(place / "id", bustype=bus)
        (self.sys / "class/input" / place.name).symlink_to(place)
        self.tell("add", "input")

    def wake_t2(self):
        for port in range(1, 8):
            self.plug(f"5-{port}", "05ac", f"80{port:02}", "T2")
        self.input(f"{T2}/usb5/5-5/5-5:1.1/0003:05AC:027D.0004/input/input13", LETTERS)

    def t2_sleeps(self):
        (self.sys / "class/input/input13").unlink()
        for port in range(1, 8):
            self.pull(f"5-{port}")

    def at(self, name):
        hub, dot, _ = name.rpartition(".")
        return (self.at(hub) if dot else (self.sys / "bus/usb/devices" / ("usb" + name.split("-")[0])).resolve()) / name

    def plug(self, name, vendor, product, serial="", said=STICK, slow=0.0):
        """`slow`: seconds between the finding, when the rule is asked, and the moment it is in /sys."""
        with self.lock:
            self.plugged[name] = (vendor, product, serial, said)
            hub, dot, port = name.rpartition(".")
            if dot and self.now(hub) != "1":
                return
            root = self.sys / "bus/usb/devices" / ("usb" + name.split("-")[0])
            rule = (root / "authorized_default").read_text().strip()
            wired = not dot and (root / f"{name.split('-')[0]}-0:1.0" / f"{root.name}-port{name.split('-')[1]}" / "connect_type").read_text().strip() == "hardwired"
        time.sleep(slow)
        with self.lock:
            at = self.at(name)
            if at.exists():  # its hub was let in meanwhile
                return
            self.put(at, idVendor=vendor, idProduct=product, serial=serial, descriptors=said, authorized="1" if rule == "1" or rule == "2" and wired else "0")
            (self.sys / "bus/usb/devices" / name).symlink_to(at)
            self.tell("add", "usb", "usb_device")
            (at / "driver").symlink_to(self.sys / "bus/usb/drivers/usb")
            self.tell("bind", "usb", "usb_device")
            self.grow(name)

    def grow(self, name):
        """What is behind a hub that was let in, and the keys of a keyboard that was."""
        if self.now(name) != "1":
            return
        vendor, product, serial, said = self.plugged[name]
        if said == KEYBOARD and not (self.sys / "class/input" / ("input" + name.replace("-", "").replace(".", ""))).is_symlink():
            self.input(f"{self.at(name).relative_to(self.sys)}/{name}:1.0/0003:0001:0001.0001/input/input{name.replace('-', '').replace('.', '')}", LETTERS)
        for other, what in list(self.plugged.items()):
            if other.rpartition(".")[0] == name and self.now(other) is None:
                self.plug(other, *what)

    def pull(self, name):
        with self.lock:
            for other in [name] + [other for other in self.plugged if other.startswith(name + ".")]:
                self.plugged.pop(other, None)
                for link in (self.sys / "bus/usb/devices" / other, self.sys / "class/input" / ("input" + other.replace("-", "").replace(".", ""))):
                    link.unlink(missing_ok=True)
            shutil.rmtree(self.at(name), ignore_errors=True)
            self.tell("remove", "usb", "usb_device")

    def now(self, name):
        try:
            return (self.sys / "bus/usb/devices" / name / "authorized").read_text().strip()
        except OSError:
            return None

    def rule(self, hub):
        return (self.sys / "bus/usb/devices" / hub / "authorized_default").read_text().strip()

    def watch(self):
        while not self.done:
            with self.lock:
                for name in list(self.plugged):
                    self.grow(name)
            time.sleep(0.01)

    def tell(self, action, subsystem, kind=""):
        said = f"{action}@/devices/x\0ACTION={action}\0DEVPATH=/devices/x\0SUBSYSTEM={subsystem}\0" + (f"DEVTYPE={kind}\0" if kind else "") + "SEQNUM=1\0"
        try:
            with socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM | socket.SOCK_NONBLOCK) as s:
                s.sendto(said.encode(), self.work + "/kernel")
        except OSError:  # nobody listens
            pass


# ---- logind: sessions by name, each with its seat, class, and whether it is in front and locked ----
sessions = {}
bus = Gio.bus_get_sync(Gio.BusType.SESSION)


def signal_(path, interface, name, kinds, *values):
    bus.emit_signal(None, path, interface, name, GLib.Variant(kinds, values))


def session(name, **now):
    """A new one, or one that changed."""
    path = "/org/freedesktop/login1/session/" + name
    if name not in sessions:
        sessions[name] = {"seat": "seat0", "Class": "user", "Active": True, "LockedHint": False, **now}
        sessions[name]["id"] = bus.register_object(path, SESSION, None, lambda _b, _w, at, _i, key: value(sessions[at.rsplit("/", 1)[1]][key]), None)
        return signal_("/org/freedesktop/login1", LOGIN + ".Manager", "SessionNew", "(so)", name, path)
    sessions[name].update(now)
    signal_(path, "org.freedesktop.DBus.Properties", "PropertiesChanged", "(sa{sv}as)", LOGIN + ".Session", {key: value(one) for key, one in now.items()}, [])


def value(one):
    return GLib.Variant("b" if isinstance(one, bool) else "s", one)


def ends(name):
    bus.unregister_object(sessions.pop(name)["id"])
    signal_("/org/freedesktop/login1", LOGIN + ".Manager", "SessionRemoved", "(so)", name, "/org/freedesktop/login1/session/" + name)


def listed(_bus, _who, _path, _interface, _method, _words, call, *_):
    call.return_value(GLib.Variant("(a(susso))", ([(name, 1000, "someone", one["seat"], "/org/freedesktop/login1/session/" + name) for name, one in sessions.items()],)))


SESSION = Gio.DBusNodeInfo.new_for_xml(f'<node><interface name="{LOGIN}.Session"><property name="Class" type="s" access="read"/><property name="Active" type="b" access="read"/><property name="LockedHint" type="b" access="read"/></interface></node>').interfaces[0]
MANAGER = Gio.DBusNodeInfo.new_for_xml(f'<node><interface name="{LOGIN}.Manager"><method name="ListSessions"><arg type="a(susso)" direction="out"/></method></interface></node>').interfaces[0]
bus.register_object("/org/freedesktop/login1", MANAGER, listed, None, None)


def own(name, method="RequestName"):
    bus.call_sync("org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", method, GLib.Variant("(su)", (name, 0)) if method == "RequestName" else GLib.Variant("(s)", (name,)), None, Gio.DBusCallFlags.NONE, 2000, None)


own(LOGIN)
loop = GLib.MainLoop()
threading.Thread(target=loop.run, daemon=True).start()


def until(what, seconds=4.0):
    end = time.monotonic() + seconds
    while not what():
        if time.monotonic() > end:
            return False
        time.sleep(0.01)
    return True


def stays(what, seconds=0.4):
    return not until(lambda: not what(), seconds)


class Stage:
    """The program on a computer of its own."""

    def __init__(self, **computer):
        self.work = tempfile.mkdtemp(prefix="dynos-usb-lock-")
        for name in list(sessions):
            ends(name)
        self.kernel = Kernel(self.work, **computer)
        self.start()

    def run(self, *words):
        return subprocess.Popen([sys.executable, "-I", "-B", os.path.abspath(__file__), "--program", self.work, *words],
                                env={**os.environ, "DBUS_SYSTEM_BUS_ADDRESS": os.environ["DBUS_SESSION_BUS_ADDRESS"]}, stderr=subprocess.PIPE, text=True)

    def start(self):
        self.program = self.run()
        time.sleep(0.5)

    def lock(self, name="2"):
        session(name, LockedHint=True)
        return until(lambda: self.kernel.rule("usb1") != "1")

    def unlock(self, name="2"):
        session(name, LockedHint=False)
        return until(lambda: self.kernel.rule("usb1") == "1")

    def used(self):
        return sum(int(n) for n in pathlib.Path(f"/proc/{self.program.pid}/stat").read_text().rsplit(")", 1)[1].split()[11:13])

    def over(self):
        self.program.kill()
        said = self.program.communicate()[1]
        self.kernel.done = True
        time.sleep(0.03)
        shutil.rmtree(self.work)
        return said


# ---- a Mac with a T2 ----
s = Stage(); k = s.kernel
k.plug("1-1", "aaaa", "0001", "S1")
check("before anybody has logged in everything gets in", stays(lambda: k.now("1-1") == "1") and k.rule("usb1") == "1")
session("c1", Class="greeter"); k.plug("1-2", "aaaa", "0002")
check("... also with the login screen in front", stays(lambda: k.now("1-2") == "1"))
ends("c1"); session("2"); session("3", Class="manager", seat="", Active=False); k.pull("1-2")
k.plug("1-2", "aaaa", "0002", "S2", HUB); k.plug("1-2.3", "aaaa", "0003", "S3", KEYBOARD); k.plug("2-2", "aaaa", "0004", "", HUB)
check("and while the screen is open", stays(lambda: [k.now(n) for n in ("1-1", "1-2", "1-2.3", "2-2")] == ["1"] * 4))
was = s.used(); time.sleep(1.5); check("meanwhile it takes no time of the processor", s.used() == was, s.used() - was)
apple = [p for p in (k.sys / T2 / "usb5").rglob("authorized*")]
stamps = {p: p.stat().st_mtime_ns for p in apple}
s.lock()
check("the screen is locked: what is there stays", stays(lambda: [k.now(n) for n in ("1-1", "1-2", "1-2.3", "2-2")] == ["1"] * 4))
k.plug("1-4", "bbbb", "0001", "X"); k.plug("1-5", "bbbb", "0002", "X", KEYBOARD); k.plug("1-6", "bbbb", "0003", "X", HUB); k.plug("1-6.1", "bbbb", "0004")
check("a new stick, keyboard or hub does not get in", stays(lambda: [k.now(n) for n in ("1-4", "1-5", "1-6", "1-6.1")] == ["0", "0", "0", None], 1.6), [k.now(n) for n in ("1-4", "1-5", "1-6", "1-6.1")])
k.plug("1-2.4", "bbbb", "0005")
check("nor what is plugged into a hub that was there", stays(lambda: k.now("1-2.4") == "0"), k.now("1-2.4"))
k.plug("1-7", "cccc", "0001")
check("what the firmware calls built in does, from the first moment", stays(lambda: k.now("1-7") == "1"))
was = s.used(); time.sleep(1.5); check("with devices that wait it takes no time of the processor either", s.used() == was, s.used() - was)
check("no device of the T2 was touched", all(p.stat().st_mtime_ns == at for p, at in stamps.items()) and len(stamps) == 9, len(stamps))

# ---- it sleeps and wakes up: the same devices as new ones ----
for name in ("1-1", "1-2", "2-2"):
    k.pull(name)
k.t2_sleeps()
k.plug("1-1", "aaaa", "0001", "S1"); k.plug("1-2", "aaaa", "0002", "S2", HUB)
for name, what in (("1-2.3", ("aaaa", "0003", "S3", KEYBOARD)), ("1-2.4", ("bbbb", "0005"))):
    k.plug(name, *what)
k.wake_t2()
fresh = [k.now(f"5-{n}") for n in range(1, 8)]
stamps = {p: p.stat().st_mtime_ns for p in (k.sys / T2 / "usb5").rglob("authorized*")}
check("after sleep the devices of the T2 are in at once", fresh == ["1"] * 7, fresh)
check("the dock and the keyboard behind it come back", until(lambda: [k.now(n) for n in ("1-1", "1-2", "1-2.3")] == ["1"] * 3), [k.now(n) for n in ("1-1", "1-2", "1-2.3")])
check("... what was refused there does not", stays(lambda: k.now("1-2.4") == "0"), k.now("1-2.4"))
k.pull("1-1"); k.plug("1-1", "aaaa", "0001", "other")
check("another serial number in the same socket does not get in", stays(lambda: k.now("1-1") == "0"))
k.plug("1-8", "aaaa", "0001", "S1"); k.plug("2-1", "aaaa", "0001", "S1")
check("nor the known one in another socket", stays(lambda: [k.now("1-8"), k.now("2-1")] == ["0", "0"]), [k.now("1-8"), k.now("2-1")])
check("a keyboard of its own that was away for a moment opens nothing", stays(lambda: k.now("1-5") == "0", 1.4))
k.controller("devices/pci0000:00/0000:00:1c.4/0000:06:00.0", "pci", "xhci_hcd", {"usb3": "0002"}); k.plug("3-1", "bbbb", "0006")
check("a controller that is plugged in itself is held too", until(lambda: k.rule("usb3") == "2") and until(lambda: k.now("3-1") == "0"), (k.rule("usb3"), k.now("3-1")))

# ---- unlocking ----
slow = threading.Thread(target=k.plug, args=("1-3", "bbbb", "0007", "", STICK, 0.6)); slow.start(); time.sleep(0.1)
s.unlock()
names = ("1-1", "1-2.4", "1-4", "1-5", "1-6", "1-6.1", "1-8", "2-1", "3-1")
check("unlocked: everything that waited gets in, also behind a hub", until(lambda: all(k.now(n) == "1" for n in names)), [k.now(n) for n in names])
slow.join()
check("... and one that the kernel had met before and shows now", until(lambda: k.now("1-3") == "1", 1.5), k.now("1-3"))
check("... and the controllers are free", [k.rule(h) for h in ("usb1", "usb2", "usb3", "usb5")] == ["1"] * 4)
check("afterwards it forgets them", until(lambda: not os.path.exists(s.work + "/held"), 4))
check("no device of the T2 was touched", all(p.stat().st_mtime_ns == at for p, at in stamps.items()) and len(stamps) == 9, len(stamps))
k.pull("1-4"); s.lock(); k.plug("1-4", "bbbb", "0001", "X", KEYBOARD)
check("locked again: what was pulled out before is new", stays(lambda: k.now("1-4") == "0"))

# ---- who is in front ----
session("2", Active=False)
check("locked, and a text console in front: nothing gets in", stays(lambda: k.now("1-4") == "0"))
session("9", Class="greeter")
check("... nor with the login screen in front of somebody who is logged in", stays(lambda: k.now("1-4") == "0"))
ends("9"); session("7", LockedHint=False, seat="", Active=True)
check("... nor because somebody is logged in over the network", stays(lambda: k.now("1-4") == "0"))
session("8", LockedHint=False)
check("another person logs in: everything gets in", until(lambda: k.now("1-4") == "1"))
ends("8"); session("2", Active=True); k.pull("1-4"); until(lambda: k.rule("usb1") == "2"); k.plug("1-4", "bbbb", "0001", "X")
check("back to the locked screen", stays(lambda: k.now("1-4") == "0"))
ends("2")
check("the session ends: everything gets in", until(lambda: k.now("1-4") == "1"))

# ---- a keyboard that is really gone ----
session("2"); s.lock(); k.pull("1-5"); k.plug("1-5", "bbbb", "0009", "", KEYBOARD); k.pull("1-4"); k.plug("1-4", "bbbb", "0001", "Y")
held = stays(lambda: k.now("1-5") == "0")
k.t2_sleeps(); gone = time.monotonic()
check("its own keyboard is gone for good: a new one gets in", until(lambda: k.now("1-5") == "1") and held and time.monotonic() - gone > 0.8, (held, time.monotonic() - gone))
check("... a stick does not", stays(lambda: k.now("1-4") == "0"))
k.wake_t2()
check("... and it stays when the own one is back", stays(lambda: k.now("1-5") == "1"))

# ---- the end of the program ----
s.program.send_signal(signal.SIGKILL); s.program.wait()
check("killed: the stick still waits, and the note is there", k.now("1-4") == "0" and "usb1" in open(s.work + "/held").read())
done = s.run("release"); said = done.communicate()[1]
check("what systemd runs then lets everything in", k.now("1-4") == "1" and [k.rule(h) for h in ("usb1", "usb2", "usb3")] == ["1"] * 3 and not os.path.exists(s.work + "/held") and done.returncode == 0, said)
was = time.monotonic(); done = s.run("release"); done.wait(); check("... and with nothing to do is done at once", done.returncode == 0 and time.monotonic() - was < 1)
s.start()
check("started while the screen is locked: what is there stays", until(lambda: k.rule("usb1") == "2") and stays(lambda: k.now("1-4") == "1"))
k.pull("1-4"); k.plug("1-4", "bbbb", "0001", "Z")
check("... and a new one waits", stays(lambda: k.now("1-4") == "0"))
session("2", LockedHint=False); own(LOGIN, "ReleaseName"); own(LOGIN)
check("logind starts anew and has forgotten the lock: everything gets in", until(lambda: k.now("1-4") == "1"))
s.unlock(); (k.sys / PCI / "usb1/authorized_default").write_text("0\n"); session("2", LockedHint=True); until(lambda: k.rule("usb2") == "2")
check("a rule that somebody else has set stays", stays(lambda: k.rule("usb1") == "0") and session("2", LockedHint=False) is None and until(lambda: k.rule("usb2") == "1") and k.rule("usb1") == "0")
said = s.over()
check("it says which device waits, and no serial number", "1-4 (bbbb:0001) waits until the screen is unlocked" in said and "S1" not in said and "Traceback" not in said, said[-600:])

# ---- a desktop, and a computer without sockets ----
s = Stage(t2=False, lid=False); k = s.kernel
k.plug("1-1", "aaaa", "0001", "", KEYBOARD); session("2"); s.lock()
k.pull("1-1"); k.plug("1-2", "aaaa", "0009", "", KEYBOARD)
check("a computer without a keyboard of its own: another one gets in at once", until(lambda: k.now("1-2") == "1", 0.6))
k.plug("1-3", "bbbb", "0001"); k.plug("1-4", "aaaa", "000a", "", HUB); k.plug("1-4.1", "aaaa", "000b", "", KEYBOARD)
check("... also behind a new hub, and a stick does not", until(lambda: k.now("1-4.1") == "1") and stays(lambda: k.now("1-3") == "0"), (k.now("1-4.1"), k.now("1-3")))
said = s.over()
s = Stage(); shutil.rmtree(s.kernel.sys / "bus/usb"); session("2"); session("2", LockedHint=True); time.sleep(0.3); session("2", LockedHint=False); time.sleep(2.5)
check("a computer without USB: it waits and does not fall", s.program.poll() is None)
s.over()

# ---- this computer, only read ----
m = load()
m.uevents().close()
hubs = [name for name in m.names(m.DEVICES) if name.startswith("usb")]
inside = [name for name in hubs if "apple_t2" in os.path.realpath(os.path.join(m.DEVICES, name))]
if inside:
    check("on this Mac the controller of the T2 is not one that it holds", not any(m.controller(name) for name in inside) and any(m.controller(name) for name in hubs))
    check("... and it finds the lid and the keyboard", m.own_keyboard() == (True, True), m.own_keyboard())
else:
    print("NOT TESTED: a real Mac with a T2, this is none")
loop.quit()
sys.exit(1 if failed else 0)
