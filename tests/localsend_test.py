#!/usr/bin/env python3
"""dynos-localsend as it is used: two computers with a cable between them, each with its service, its panel and somebody made up who answers
the questions. They are two networks of their own (unshare), so nothing of it can be seen from outside, and the cable can be made as bad as
a Wi-Fi. What this cannot show: a real phone, and a real Wi-Fi.
usage: localsend_test.py     DYNOS_LOCALSEND=path of the program of packages/localsend, when it is not installed
                             DYNOS_LOCALSEND_REFERENCE=localsend-cli: the command line program of LocalSend itself, for both ways
                             DYNOS_LOCALSEND_LONG=1: also 1 GB over the Wi-Fi that loses 2 %, which takes TCP about eight minutes"""
import json
import os
import pty
import re
import select
import shutil
import signal
import subprocess
import sys
import tempfile
import threading
import time
from pathlib import Path

TOOL = os.environ.get("DYNOS_LOCALSEND") or shutil.which("dynos-localsend")
REFERENCE = os.environ.get("DYNOS_LOCALSEND_REFERENCE")
LONG = "DYNOS_LOCALSEND_LONG" in os.environ
UNSHARE = ["unshare", "-Urnm", "--propagation", "private"]
if not TOOL or not all(map(shutil.which, ("unshare", "nsenter", "ip", "tc", "dbus-daemon"))) or subprocess.run([*UNSHARE, "true"], capture_output=True).returncode:
    print("NOT TESTED: dynos-localsend, or what makes networks for a test, is not here")
    sys.exit(0)
if "LOCALSEND_INSIDE" not in os.environ:
    with tempfile.TemporaryDirectory(prefix="localsend-test-", dir="/var/tmp") as home:
        keep = {"TMPDIR": home, "HOME": home, "PATH": os.environ["PATH"], "LOCALSEND_INSIDE": "1", "DYNOS_LOCALSEND": os.path.realpath(TOOL), "LANG": "C.UTF-8"}
        if LONG:
            keep["DYNOS_LOCALSEND_LONG"] = "1"
        if REFERENCE:
            keep["DYNOS_LOCALSEND_REFERENCE"] = os.path.realpath(REFERENCE)
        sys.exit(subprocess.run([*UNSHARE, sys.executable, "-B", os.path.abspath(__file__), *sys.argv[1:]], env=keep, timeout=1800).returncode)

import gi  # noqa: E402

gi.require_version("Gio", "2.0")
from gi.repository import Gio, GLib  # noqa: E402

HOME = Path(os.environ["HOME"])
failures, started = [], []
MB = 1 << 20


def check(name, good, more=""):
    print(("OK    " if good else "FAIL  ") + name + ("" if good else f": {more}"), flush=True)
    if not good:
        failures.append(name)


def until(what, seconds=15):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        if what():
            return True
        time.sleep(0.05)
    return False


def run(*command):
    return subprocess.run(command, capture_output=True, text=True)


def spawn(command, **more):
    child = subprocess.Popen(command, **more)
    started.append(child)
    return child


def clean():
    for child in reversed(started):
        if child.poll() is None:
            child.kill()
            child.wait()


other = spawn(["unshare", "-n", "sleep", "1000"])
time.sleep(0.3)
FAR = ["nsenter", "-t", str(other.pid), "-n"]

NOTES = """<node><interface name="org.freedesktop.Notifications">
  <method name="Notify"><arg type="s" direction="in"/><arg type="u" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="as" direction="in"/><arg type="a{sv}" direction="in"/><arg type="i" direction="in"/><arg type="u" direction="out"/></method>
  <method name="CloseNotification"><arg type="u" direction="in"/></method>
  <signal name="ActionInvoked"><arg type="u"/><arg type="s"/></signal><signal name="NotificationClosed"><arg type="u"/><arg type="u"/></signal></interface></node>"""
LOGIN = """<node><interface name="org.freedesktop.login1.Session"><property name="LockedHint" type="b" access="read"/></interface></node>"""


class Side:
    """One computer: its network, its home, its message bus, and the person in front of it."""

    def __init__(self, name, inside, address):
        self.name, self.inside, self.address = name, inside, address
        self.home = HOME / name
        self.down, self.run = self.home / "Downloads", self.home / "run"
        for folder in (self.down, self.run):
            folder.mkdir(parents=True)
        self.notes, self.answer, self.locked, self.last = [], "accept", False, 0
        daemon = spawn(["dbus-daemon", "--session", "--nofork", "--nopidfile", "--print-address", f"--address=unix:path={self.home}/bus"], stdout=subprocess.PIPE, text=True)
        self.bus_at = daemon.stdout.readline().strip()
        self.env = {**os.environ, "HOME": str(self.home), "XDG_RUNTIME_DIR": str(self.run), "DBUS_SESSION_BUS_ADDRESS": self.bus_at, "DBUS_SYSTEM_BUS_ADDRESS": self.bus_at}
        self.env.pop("XDG_STATE_HOME", None)
        self.bus = Gio.DBusConnection.new_for_address_sync(self.bus_at, Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION, None, None)
        self.bus.register_object("/org/freedesktop/Notifications", Gio.DBusNodeInfo.new_for_xml(NOTES).interfaces[0], self.called, None, None)
        self.bus.register_object("/org/freedesktop/login1/session/auto", Gio.DBusNodeInfo.new_for_xml(LOGIN).interfaces[0], None, lambda *_: GLib.Variant("b", self.locked), None)
        for known in ("org.freedesktop.Notifications", "org.freedesktop.login1"):
            Gio.bus_own_name_on_connection(self.bus, known, Gio.BusNameOwnerFlags.NONE, None, None)

    def called(self, bus, sender, path, interface, method, words, call):
        if method != "Notify":
            self.notes.append({"closed": words.unpack()[0]})
            return call.return_value(None)
        app, replaces, icon, title, text, actions, hints, stays = words.unpack()
        self.last += not replaces
        number = replaces or self.last
        self.notes.append({"number": number, "title": title, "text": text, "actions": actions[::2], "part": hints.get("value"), "asks": hints.get("urgency") == 2})
        call.return_value(GLib.Variant("(u)", (number,)))
        if "accept" in actions and self.answer:
            GLib.timeout_add(60, lambda: self.press(number, self.answer) and False)

    def press(self, number, action):
        self.bus.emit_signal(None, "/org/freedesktop/Notifications", "org.freedesktop.Notifications", "ActionInvoked", GLib.Variant("(us)", (number, action)))

    def said(self, word=""):
        """The last notice that is not only progress"""
        said = [n for n in self.notes if "title" in n and n["part"] is None and word in n["title"] + n["text"]]
        return said[-1] if said else {"title": "", "text": "", "actions": []}

    def serve(self):
        self.service = spawn([*self.inside, TOOL, "serve"], env=self.env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
        ready = self.service.stdout.readline().strip()
        threading.Thread(target=self.service.stdout.read, daemon=True).start()
        return ready == "ready" or print(self.service.stderr.read()[-500:])

    def stop(self):
        self.service.terminate()
        self.service.wait(10)
        return self.service.stderr.read()

    def browse(self):
        return Lines(spawn([*self.inside, TOOL, "browse"], env=self.env, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True))

    def send(self, key, *paths):
        return Lines(spawn([*self.inside, TOOL, "send", key, "Far", *map(str, paths)], env=self.env, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, text=True))

    def files(self):
        """Everything in Downloads, hidden things too"""
        return sorted(at.name for at in self.down.iterdir())


class Lines:
    """What a program says, a line of JSON for everything"""

    def __init__(self, child):
        self.child, self.all = child, []
        self.reader = threading.Thread(target=self.read, daemon=True)
        self.reader.start()

    def read(self):
        for line in self.child.stdout:
            self.all.append(json.loads(line))

    def end(self, seconds=60):
        """How it ended: the code, and the last line"""
        try:
            self.child.wait(seconds)
        except subprocess.TimeoutExpired:
            self.child.kill()
            return None, self.all[-1:]
        self.reader.join(5)
        return self.child.returncode, self.all[-1] if self.all else {}

    def sent(self):
        return max([line.get("sent", 0) for line in self.all] or [0])


def link(*words):
    """Makes the cable bad, in both directions."""
    for inside, name in (([], "wlan0"), (FAR, "wlan1")):
        run(*inside, "tc", "qdisc", "del", "dev", name, "root")
        if words:
            got = run(*inside, "tc", "qdisc", "add", "dev", name, "root", "netem", *words)
            if got.returncode:
                return print("NOT TESTED: a bad link, " + got.stderr.strip()) and False
    return True


def sparse(name, size):
    with open(HOME / name, "wb") as f:
        f.truncate(size)
    return HOME / name


def memory(pid):
    with open(f"/proc/{pid}/status") as f:
        return int(re.search(r"RssAnon:\s+(\d+)", f.read())[1]) >> 10


def wakeups(pid):
    """How often its threads have waited until now"""
    return sum(int(re.search(r"^voluntary_ctxt_switches:\s+(\d+)", (at / "status").read_text(), re.M)[1]) for at in Path(f"/proc/{pid}/task").iterdir())


try:
    for words in (("link", "set", "lo", "up"), ("link", "add", "wlan0", "type", "veth", "peer", "name", "wlan1", "netns", str(other.pid)), ("addr", "add", "192.168.77.1/24", "dev", "wlan0"), ("link", "set", "wlan0", "up")):
        run("ip", *words)
    for words in (("link", "set", "lo", "up"), ("addr", "add", "192.168.77.2/24", "dev", "wlan1"), ("link", "set", "wlan1", "up")):
        run(*FAR, "ip", *words)
    near, far = Side("near", [], "192.168.77.1"), Side("far", FAR, "192.168.77.2")
    threading.Thread(target=GLib.MainLoop().run, daemon=True).start()
    time.sleep(0.2)

    # ---- who is there
    code, last = near.browse().end(5)
    check("without the service the panel hears why", code == 1 and "Turn it on" in last.get("error", ""), last)
    check("both start, and are shut in", near.serve() and far.serve())
    begin = time.monotonic()
    looking = near.browse()
    found = until(lambda: looking.all and looking.all[-1]["receivers"])
    there = looking.all[-1]["receivers"][0] if found else {"id": "", "name": "", "kind": ""}
    check("they find each other", found and there["kind"] == "desktop" and there["id"].startswith("192.168.77.2:53317/"), looking.all)
    print(f"      found after {time.monotonic() - begin:.1f} s", flush=True)
    key = there["id"]
    far.stop()
    check("one that is gone goes from the list", until(lambda: looking.all[-1]["receivers"] == [], 45), looking.all[-1:])
    # A network that carries no calls to everybody
    drop = run(*FAR, "ip", "link", "set", "wlan1", "multicast", "off").returncode == 0 and run("ip", "link", "set", "wlan0", "multicast", "off").returncode == 0
    looking.child.stdin.close()
    looking.end(5)
    for inside, name in (([], "wlan0"), (FAR, "wlan1")):
        run(*inside, "ip", "link", "set", name, "multicast", "on")
    run("tc", "qdisc", "add", "dev", "wlan0", "clsact"); run("tc", "filter", "add", "dev", "wlan0", "egress", "protocol", "ip", "u32", "match", "ip", "dst", "224.0.0.0/4", "action", "drop")
    run("tc", "filter", "add", "dev", "wlan0", "ingress", "protocol", "ip", "u32", "match", "ip", "dst", "224.0.0.0/4", "action", "drop")
    far.serve()
    begin = time.monotonic()
    looking = near.browse()
    check("also where no calls to everybody get through", until(lambda: looking.all and looking.all[-1]["receivers"], 20), looking.all[-1:])
    print(f"      found after {time.monotonic() - begin:.1f} s", flush=True)
    looking.child.stdin.close()
    check("the panel closes, and looking ends", looking.end(5)[0] == 0)
    run("tc", "qdisc", "del", "dev", "wlan0", "clsact")

    # ---- at rest
    time.sleep(6)
    before = [wakeups(side.service.pid if not side.inside else side.service.pid) for side in (near, far)]
    time.sleep(10)
    after = [wakeups(side.service.pid) for side in (near, far)]
    check("nothing happens at rest", after == before, (before, after))
    print(f"      {memory(near.service.pid)} MB of its own at rest", flush=True)

    # ---- files
    mine = HOME / "mine"
    (mine / "Trip/day 1").mkdir(parents=True)
    photo = os.urandom(300_000)
    for at in ("photo 1.jpg", "Trip/a é.jpg", "Trip/day 1/b.jpg"):
        (mine / at).write_bytes(photo)
    (far.down / "photo 1.jpg").write_bytes(b"was here")
    code, last = near.send(key, mine / "photo 1.jpg", mine / "Trip").end()
    check("a file and a folder", code == 0 and last == {"done": True}, last)
    check("... are in Downloads beside what was there", far.files() == ["Trip", "photo 1 2.jpg", "photo 1.jpg"] and (far.down / "Trip/day 1/b.jpg").read_bytes() == photo and (far.down / "photo 1.jpg").read_bytes() == b"was here", far.files())
    question = [n for n in far.notes if n.get("asks")]
    check("the question says who, what and how much", question and question[0]["text"] == "2 items, 900 KB" and question[0]["title"].endswith("would like to share") and question[0]["actions"] == ["accept", "decline"], question)
    check("... and the notice at the end what came", until(lambda: far.said("From ")["text"] == "2 items in Downloads"), far.notes[-1:])
    for answer, name in (("decline", "a no"), (None, "a locked screen")):
        far.answer, far.locked = answer, answer is None
        code, last = near.send(key, mine / "photo 1.jpg").end()
        check(f"{name} is a no", code == 1 and last.get("why") == "declined", last)
    check("... and the person hears about it later", until(lambda: "while the screen was locked" in far.said()["text"]), far.said())
    far.answer, far.locked = "accept", False
    check("nothing has come in meanwhile", len(far.files()) == 3, far.files())

    # ---- a good and a bad link
    def large(name, size, *words, seconds=300):
        """Sends a file that is hardly there, and says how fast it went."""
        if not link(*words):
            return
        far.service.terminate(); far.service.wait(10); far.serve()      # the questions of a minute are counted anew
        file, begin = sparse("large.bin", size), time.monotonic()
        going, peak = near.send(key, file), 0
        while going.child.poll() is None and time.monotonic() - begin < seconds:
            time.sleep(0.2)
            try:
                peak = max(peak, memory(going.child.pid), memory(far.service.pid))
            except (OSError, TypeError):
                pass
        took = time.monotonic() - begin
        code, last = going.end(1)
        came = far.down / "large.bin"
        check(f"{name}", code == 0 and came.exists() and came.stat().st_size == size and peak < 100, (code, last, peak, far.files()))
        print(f"      {size // MB} MB in {took:.1f} s, {size / took / 1e6:.0f} MB/s; at most {peak} MB in memory on either side", flush=True)
        parts = [n["part"] for n in far.notes if n.get("part") is not None]
        check("... and the person saw it go on", took < 2 or (len(parts) > 1 and parts == sorted(parts)), parts)
        came.unlink(missing_ok=True)
        far.notes.clear()

    large("1 GB over a cable", 1 << 30)
    large("1 GB over a Wi-Fi that loses a few" if not LONG else "1 GB over a Wi-Fi that loses 2 %", 1 << 30, "loss", "2%" if LONG else "0.05%", "delay", "3ms", "1ms", "limit", "10000", seconds=900)
    large("60 MB over a Wi-Fi that loses 2 %", 60 * MB, "loss", "2%", "delay", "3ms", "1ms", "limit", "10000")
    large("60 MB over a slow one", 60 * MB, "rate", "40mbit", "delay", "20ms", "5ms", "limit", "2000")
    link()
    far.stop(); far.serve()
    begin = time.monotonic()
    small, rest = HOME / "small", far.files()
    small.mkdir()
    for number in range(200):
        (small / f"photo {number}.jpg").write_bytes(photo[:2000 + number])
    link("delay", "3ms", "1ms")
    code, last = near.send(key, *sorted(small.iterdir())).end()
    check("200 small files", code == 0 and len(far.files()) == len(rest) + 200, (code, last, len(far.files())))
    print(f"      in {time.monotonic() - begin:.1f} s", flush=True)
    for at in set(far.files()) - set(rest):
        (far.down / at).unlink()

    # ---- what goes wrong
    def under_way(name="large.bin"):
        """60 MB/s, so that there is time to break it"""
        link("rate", "500mbit", "limit", "20000")
        far.stop(); far.serve(); far.notes.clear()
        going = near.send(key, sparse(name, 3 << 30))
        check("... is under way", until(lambda: going.sent() > 60 * MB and any(n.get("part") for n in far.notes), 30), going.all[-1:])
        return going

    going = under_way()
    going.child.terminate()
    code, last = going.end(10)
    check("the sender stops it", code == 1 and last.get("why") == "stopped", last)
    check("... the other side hears so, and nothing is left", until(lambda: "stopped sharing" in far.said()["title"]) and far.files() == rest, (far.said(), far.files()))
    going = under_way()
    number = [n["number"] for n in far.notes if n.get("part")][-1]
    far.press(number, "stop")
    code, last = going.end(10)
    check("the one who gets it stops it", code == 1 and "error" in last, last)
    check("... and nothing is left", until(lambda: far.files() == rest), far.files())
    going = under_way()
    code, last = near.send(key, mine / "photo 1.jpg").end(10)
    check("a second one is told to wait", code == 1 and "busy" in last.get("error", ""), last)
    begin = time.monotonic()
    run("ip", "link", "set", "wlan0", "down")
    code, last = going.end(60)
    check("the link is cut: the sender hears so", code == 1 and "broke" in last.get("error", ""), last)
    print(f"      after {time.monotonic() - begin:.0f} s", flush=True)
    check("... so does the other side, and no half file is left", until(lambda: "connection broke" in far.said()["text"], 60) and far.files() == rest, (far.said(), far.files()))
    print(f"      after {time.monotonic() - begin:.0f} s", flush=True)
    run("ip", "link", "set", "wlan0", "up")
    link()
    code, last = near.send(key, mine / "photo 1.jpg").end(20)
    check("afterwards it works as before", code == 0, last)
    for at in set(far.files()) - set(rest):
        (far.down / at).unlink()
    going = under_way()
    far.service.kill(); far.service.wait()
    code, last = going.end(20)
    check("the other side crashes: the sender hears so", code == 1 and "broke" in last.get("error", ""), last)
    left = far.files()
    far.serve()
    check("... and what was left behind goes with the next start", len(left) == len(rest) + 1 and far.files() == rest, (left, far.files()))

    # ---- a disk that is full
    far.stop()
    run("mount", "-t", "tmpfs", "-o", "size=420m", "tmpfs", str(far.down))
    far.serve(); far.notes.clear()
    code, last = near.send(key, sparse("large.bin", 300 * MB)).end(20)
    check("no room: nobody is asked, both hear why", code == 1 and "room" in last.get("error", "") and until(lambda: "not enough room" in far.said()["text"]) and not any(n.get("asks") for n in far.notes), (last, far.said()))
    going = near.send(key, HOME / "mine/photo 1.jpg", sparse("z.bin", 210 * MB))
    link("rate", "400mbit", "limit", "20000")
    until(lambda: going.sent() > 20 * MB)
    subprocess.run(["dd", "if=/dev/zero", f"of={far.down}/other", "bs=1M"], capture_output=True)
    code, last = going.end(30)
    check("the disk fills up meanwhile: both hear why", code == 1 and "full" in last.get("error", "") and until(lambda: "disk is full" in far.said()["title"]), (last, far.said()))
    check("... what was whole stays, the half one goes", far.files() == ["other", "photo 1.jpg"], far.files())
    far.stop()
    run("umount", str(far.down))
    link()

    # ---- the program of LocalSend itself
    if REFERENCE:
        far.down.mkdir(exist_ok=True)
        box = HOME / "box"
        box.mkdir()
        shutil.copytree(mine, box / "mine")
        jail = [*FAR, "bwrap", "--die-with-parent", "--unshare-pid", "--ro-bind", REFERENCE, "/localsend-cli", "--dev", "/dev", "--proc", "/proc", "--tmpfs", "/tmp", "--bind", str(box), "/box", "--clearenv", "--setenv", "HOME", "/box", "--setenv", "TERM", "xterm", "--setenv", "LOCALSEND_ALIAS", "Reference", "--chdir", "/box", "/localsend-cli"]
        near.stop(); near.serve(); near.notes.clear()
        got = subprocess.run([*jail, "send", "--to", near.address, "/box/mine/photo 1.jpg", "/box/mine/Trip"], capture_output=True, text=True, timeout=60)
        check("LocalSend itself sends to us", got.returncode == 0 and (near.down / "Trip/day 1/b.jpg").exists() and (near.down / "photo 1.jpg").read_bytes() == photo, (got.returncode, got.stdout[-400:], got.stderr[-400:], near.files()))
        near.answer = "decline"
        got = subprocess.run([*jail, "send", "--to", near.address, "/box/mine/photo 1.jpg"], capture_output=True, text=True, timeout=60)
        check("... and understands a no", len(near.files()) == 2 and near.said("would like")["title"].startswith("Reference"), (got.stdout[-300:], got.stderr[-300:], near.files()))
        near.answer = "accept"
        (box / "came").mkdir(exist_ok=True)       # it makes no folder itself
        master, slave = pty.openpty()
        theirs = spawn([*jail, "--destination", "/box/came"], stdin=slave, stdout=slave, stderr=slave, start_new_session=True)
        os.close(slave)
        seen, press = bytearray(), [b"y"]

        def watch():
            asked = 0
            while True:
                try:
                    part = os.read(master, 65536)
                except OSError:
                    return
                seen.extend(part)
                count = len(re.findall(rb"Accept\?", seen))
                if count > asked:
                    asked = count
                    time.sleep(0.3)
                    os.write(master, press[0])

        threading.Thread(target=watch, daemon=True).start()
        looking = near.browse()
        found = until(lambda: looking.all and any(p["name"] == "Reference" for p in looking.all[-1]["receivers"]), 20)
        check("we find LocalSend itself", found, (looking.all[-1:], bytes(seen[-500:])))
        if found:
            key = next(p["id"] for p in looking.all[-1]["receivers"] if p["name"] == "Reference")
            code, last = near.send(key, mine / "photo 1.jpg", mine / "Trip").end(40)
            came = box / "came"
            check("... and send to it", code == 0 and sorted(f.stat().st_size for f in came.rglob("*") if f.is_file()) == [300000] * 3 and photo in [f.read_bytes() for f in came.rglob("*.jpg")], (last, [str(f) for f in came.rglob("*")], bytes(seen[-800:])))
            press[0] = b"n"
            code, last = near.send(key, mine / "photo 1.jpg").end(40)
            check("... and understand its no", code == 1 and last.get("why") == "declined", last)
        looking.child.stdin.close()
        theirs.send_signal(signal.SIGKILL)
    else:
        print("NOT TESTED: the program of LocalSend itself, it was not named")
finally:
    clean()
print(f"{len(failures)} failed" if failures else "all good")
sys.exit(1 if failures else 0)
