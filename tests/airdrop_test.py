#!/usr/bin/env python3
"""dynos-airdrop against a stand-in for the service of t2-drop: what is asked, what is kept, and what is refused. The radio and
an iPhone are not in it. Needs Linux with D-Bus and python-gobject: python3 tests/airdrop_test.py"""
import json
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile
import time

# On a bus of its own: on the one of the desktop its questions would come up on the screen.
if not os.environ.get("DYNOS_AIRDROP_BUS"):
    os.execvpe("dbus-run-session", ["dbus-run-session", "--", sys.executable, *sys.argv], dict(os.environ, DYNOS_AIRDROP_BUS="1"))

import gi  # noqa: E402

gi.require_version("Gio", "2.0")
from gi.repository import Gio, GLib  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[1]
PROGRAM = ROOT / "profile/airootfs/usr/local/bin/dynos-airdrop"
SERVICE = """<node><interface name="org.t2drop.Receiver1">
 <method name="RegisterAgent"><arg type="o" direction="in"/><arg type="s" direction="in"/></method><method name="UnregisterAgent"/></interface>
<interface name="org.t2drop.Sender1"><method name="Browse"/><method name="StopBrowse"/><method name="Receivers"><arg type="a(ss)" direction="out"/></method>
 <method name="Send"><arg type="s" direction="in"/><arg type="as" direction="in"/><arg type="ah" direction="in"/><arg type="s" direction="in"/></method>
 <signal name="ReceiversChanged"><arg type="a(ss)"/></signal><signal name="SendProgress"><arg type="s"/><arg type="b"/><arg type="t"/><arg type="t"/></signal></interface></node>"""
NOTES = """<node><interface name="org.freedesktop.Notifications">
 <method name="Notify"><arg type="s" direction="in"/><arg type="u" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/>
  <arg type="as" direction="in"/><arg type="a{sv}" direction="in"/><arg type="i" direction="in"/><arg type="u" direction="out"/></method>
 <method name="CloseNotification"><arg type="u" direction="in"/></method>
 <signal name="ActionInvoked"><arg type="u"/><arg type="s"/></signal><signal name="NotificationClosed"><arg type="u"/><arg type="u"/></signal></interface></node>"""
bad = 0


def check(what, right, seen=""):
    global bad
    print("OK    " if right else "FAILED", what, "" if right else f": {seen!r}", flush=True)
    bad += not right


class Bus:
    def __init__(self):
        address = Gio.dbus_address_get_for_bus_sync(Gio.BusType.SESSION)
        kind = Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION
        self.service, self.notes = (Gio.DBusConnection.new_for_address_sync(address, kind) for _ in range(2))
        self.agent, self.log, self.shown, self.sent, self.refuse, self.away, self.closed = None, [], [], [], "", False, []
        self.kind, self.slow, self.left = "Failed", False, []
        self.service.signal_subscribe("org.freedesktop.DBus", "org.freedesktop.DBus", "NameOwnerChanged", None, None, Gio.DBusSignalFlags.NONE, lambda *all_: all_[5].unpack()[2] or self.left.append(all_[5].unpack()[0]))
        for face in Gio.DBusNodeInfo.new_for_xml(SERVICE).interfaces:
            self.service.register_object("/org/t2drop", face, self.called, None, None)
        self.notes.register_object("/org/freedesktop/Notifications", Gio.DBusNodeInfo.new_for_xml(NOTES).interfaces[0], self.note, None, None)
        Gio.bus_own_name_on_connection(self.service, "org.t2drop", Gio.BusNameOwnerFlags.NONE, None, None)
        Gio.bus_own_name_on_connection(self.notes, "org.freedesktop.Notifications", Gio.BusNameOwnerFlags.NONE, None, None)

    def called(self, bus, sender, path, face, method, words, call):
        self.log.append(method)
        if method == "RegisterAgent":
            self.agent = (sender, *words.unpack())
        if method == "Receivers":
            return call.return_value(GLib.Variant("(a(ss))", ([("a1", "Test iPhone")],)))
        if method == "Send":
            key, names, places, who = words.unpack()
            files = call.get_message().get_unix_fd_list()
            self.sent = [(name, os.read(files.get(place), 1 << 20)) for name, place in zip(names, places)]
            if self.refuse:
                return call.return_dbus_error("org.t2drop.Error." + self.kind, self.refuse)
            if self.slow:                 # the person over there still decides
                self.sender = sender
                return None
            bus.emit_signal(None, "/org/t2drop", "org.t2drop.Sender1", "SendProgress", GLib.Variant("(sbtt)", (key, True, 5, 10)))
        call.return_value(None)

    def note(self, bus, sender, path, face, method, words, call):
        if method == "Notify" and self.away:
            return call.return_dbus_error("org.freedesktop.DBus.Error.ServiceUnknown", "the desktop starts again")
        if method == "Notify":
            self.shown.append(words.unpack())
            return call.return_value(GLib.Variant("(u)", (len(self.shown),)))
        self.closed += words.unpack()
        call.return_value(None)

    def press(self, number, key):
        self.notes.emit_signal(None, "/org/freedesktop/Notifications", "org.freedesktop.Notifications", "ActionInvoked", GLib.Variant("(us)", (number, key)))

    def tell(self, bus, method, kind, words, files=None):
        """Calls the agent, as the service does; the answer comes into the list that is given back."""
        answer = []

        def done(source, result):
            try:
                answer.append(source.call_with_unix_fd_list_finish(result)[0].unpack())
            except GLib.Error as error:
                answer.append(error.message)
        name, path = self.agent[:2]
        bus.call_with_unix_fd_list(name, path, "org.t2drop.Agent1", method, GLib.Variant(kind, words), None, Gio.DBusCallFlags.NONE, 20000, Gio.UnixFDList.new_from_array(files) if files else None, None, done)
        return answer


def wait(until, seconds=15):
    end = time.monotonic() + seconds
    while not until() and time.monotonic() < end:
        GLib.MainContext.default().iteration(False)
        time.sleep(0.005)
    return bool(until())


def memory(text):
    file = os.memfd_create("came")
    os.write(file, text)
    return file


def deliver(bus, names, texts, key="k"):
    return bus.tell(bus.service, "Deliver", "(ssasah)", (key, "Anna", names, list(range(len(names)))), [memory(text) for text in texts])


with tempfile.TemporaryDirectory() as home:
    home, bus = pathlib.Path(home), Bus()
    down = home / "Downloads"
    env = dict(os.environ, HOME=str(home), XDG_CONFIG_HOME=str(home / ".config"), XDG_CACHE_HOME=str(home / ".cache"), DYNOS_AIRDROP_TEST="1", DYNOS_AIRDROP_WAIT="2")
    (home / ".cache").mkdir()
    program = subprocess.Popen([sys.executable, str(PROGRAM), "receive"], env=env)
    try:
        check("it registers with the service", wait(lambda: bus.agent), bus.log)
        wait(lambda: False, 0.5)

        answer = bus.tell(bus.service, "Ask", "(ssas)", ("k", "Anna", ["holiday.jpg"]))
        check("a sender is asked for", wait(lambda: bus.shown) and bus.shown[0][0] == "AirDrop" and "Anna" in bus.shown[0][3] and bus.shown[0][4] == "holiday.jpg", bus.shown)
        check("with Accept and Decline", bus.shown[0][5] == ["accept", "Accept", "decline", "Decline"], bus.shown[0][5])
        check("and nothing is taken before the answer", not answer and not down.exists(), answer)
        bus.press(1, "accept")
        check("Accept lets it in", wait(lambda: answer) and answer[0] == (True,), answer)
        answer = bus.tell(bus.service, "Ask", "(ssas)", ("k", "Anna", ["a", "b", "c"]))
        wait(lambda: len(bus.shown) == 2)
        check("several are counted", bus.shown[1][4] == "3 items", bus.shown[1])
        bus.press(2, "decline")
        check("Decline keeps it out", wait(lambda: answer) and answer[0] == (False,), answer)
        answer = bus.tell(bus.service, "Ask", "(ssas)", ("k", "Anna", ["late.jpg"]))
        check("no answer is a no", wait(lambda: answer, 6) and answer[0] == (False,), answer)
        shown = len(bus.shown)
        answer = bus.tell(bus.service, "Ask", "(ssas)", ("k", "Anna", ["../.bashrc"]))
        check("a name that leads out of the folder is refused without a question", wait(lambda: answer) and answer[0] == (False,) and len(bus.shown) == shown, answer)

        # The sender gives up while the question stands there, and one whose file never comes
        shown = len(bus.shown)
        answer = bus.tell(bus.service, "Ask", "(ssas)", ("gone", "Anna", ["gone.jpg"]))
        wait(lambda: len(bus.shown) == shown + 1)
        began = time.monotonic()
        bus.tell(bus.service, "Ended", "(ssb)", ("gone", "Anna", False))
        check("a question ends when its sender gives up", wait(lambda: answer) and answer[0] == (False,) and time.monotonic() - began < 1 and wait(lambda: shown + 1 in bus.closed), (answer, bus.closed))
        check("and it is said", wait(lambda: len(bus.shown) == shown + 2) and "Anna stopped" in bus.shown[-1][3] and bus.shown[-1][4] == "gone.jpg", bus.shown[-1])
        answer = bus.tell(bus.service, "Ask", "(ssas)", ("lost", "Anna", ["lost.jpg"]))
        wait(lambda: len(bus.shown) == shown + 3)
        bus.press(shown + 3, "accept")
        wait(lambda: answer)
        bus.tell(bus.service, "Ended", "(ssb)", ("lost", "Anna", True))
        check("a file that was accepted and never came is said", wait(lambda: len(bus.shown) == shown + 4) and "Nothing arrived from Anna" in bus.shown[-1][3], bus.shown[-1])
        answer = bus.tell(bus.notes, "Ended", "(ssb)", ("k", "Eve", True))
        check("another program cannot say so", wait(lambda: answer) and "only org.t2drop" in str(answer[0]) and len(bus.shown) == shown + 4, answer)

        # The desktop starts again just then: the question comes once it is back
        bus.away = True
        answer = bus.tell(bus.service, "Ask", "(ssas)", ("k2", "Anna", ["again.jpg"]))
        wait(lambda: False, 1.5)
        early, bus.away = list(answer), False
        check("a question waits for a desktop that starts again", not early and wait(lambda: len(bus.shown) == shown + 5, 4) and bus.shown[-1][4] == "again.jpg", (early, bus.shown[-1]))
        bus.press(shown + 5, "accept")
        check("and is answered as any other", wait(lambda: answer) and answer[0] == (True,), answer)

        answer = deliver(bus, ["holiday.jpg"], [b"one"])
        check("a file comes into Downloads", wait(lambda: answer) and (down / "holiday.jpg").read_bytes() == b"one", answer)
        answer = deliver(bus, ["holiday.jpg"], [b"two"])
        check("one of the same name stands beside it", wait(lambda: answer) and (down / "holiday 2.jpg").read_bytes() == b"two" and (down / "holiday.jpg").read_bytes() == b"one", sorted(p.name for p in down.iterdir()))
        answer = deliver(bus, ["Trip/1.txt", "Trip/deep/2.txt"], [b"1", b"2"])
        check("a folder comes with what is in it", wait(lambda: answer) and (down / "Trip/deep/2.txt").read_bytes() == b"2", answer)
        told = len(bus.shown)
        answer = deliver(bus, ["Trip/4.txt", "note.txt"], [b"4", b"n"])
        check("and the rest of it, when it comes in parts", wait(lambda: answer) and (down / "Trip/4.txt").read_bytes() == b"4" and (down / "note.txt").exists() and not (down / "Trip 2").exists(), sorted(p.name for p in down.iterdir()))
        answer = deliver(bus, ["Trip/5.txt"], [b"5"])
        check("which is told once", wait(lambda: answer) and (down / "Trip/5.txt").exists() and not wait(lambda: len(bus.shown) > told + 1, 1), bus.shown[told:])
        answer = deliver(bus, ["Trip/6.txt", "Trip/1.txt"], [b"6", b"again"])
        check("a part that fails takes nothing along that was there", wait(lambda: answer) and isinstance(answer[0], str) and not (down / "Trip/6.txt").exists() and (down / "Trip/1.txt").read_bytes() == b"1", answer)
        full = os.memfd_create("huge")
        os.ftruncate(full, shutil.disk_usage(down).free)       # holds nothing, but says that it does
        answer = bus.tell(bus.service, "Deliver", "(ssasah)", ("big", "Anna", ["huge.bin"], [0]), [full])
        check("what would fill the disk is not begun", wait(lambda: answer) and "No space" in str(answer[0]) and not (down / "huge.bin").exists(), answer)
        answer = deliver(bus, ["Trip/3.txt"], [b"3"], "other")
        check("a second one of that name does not mix with it", wait(lambda: answer) and (down / "Trip 2/3.txt").exists() and not (down / "Trip/3.txt").exists(), answer)
        for name in ("/etc/x", "../x", "a/../../x", "", "a//b"):
            before = sorted(str(p) for p in home.rglob("*"))
            answer = deliver(bus, [name], [b"bad"])
            check(f"refused: {name!r}", wait(lambda: answer) and isinstance(answer[0], str) and sorted(str(p) for p in home.rglob("*")) == before, answer)
        (down / "link").symlink_to(home / "outside")
        answer = deliver(bus, ["link"], [b"x"])
        check("a link in Downloads is not followed", wait(lambda: answer) and not (home / "outside").exists() and (down / "link 2").exists(), answer)
        answer = bus.tell(bus.notes, "Deliver", "(ssasah)", ("k", "Eve", ["eve.txt"], [0]), [memory(b"eve")])
        check("another program cannot deliver", wait(lambda: answer) and "only org.t2drop" in str(answer[0]) and not (down / "eve.txt").exists(), answer)

        # ---- sending
        one, folder = home / "one.txt", home / "box"
        one.write_text("hello")
        (folder / "in").mkdir(parents=True)
        (folder / "in/x.txt").write_text("x")
        go = subprocess.Popen([sys.executable, str(PROGRAM), "send", "a1", str(one), str(folder)], env=env, stdout=subprocess.PIPE, text=True)
        wait(lambda: go.poll() is not None)
        lines = [json.loads(line) for line in go.stdout.read().splitlines()]
        check("files go, a folder as an archive", [name for name, _ in bus.sent] == ["one.txt", "box.zip"] and bus.sent[0][1] == b"hello" and bus.sent[1][1][:2] == b"PK", bus.sent)
        check("it says how far it is and that it is done", {"accepted": True, "sent": 5, "total": 10} in lines and lines[-1] == {"done": True} and go.returncode == 0, lines)
        bus.refuse = "declined on the receiver"
        go = subprocess.Popen([sys.executable, str(PROGRAM), "send", "a1", str(one)], env=env, stdout=subprocess.PIPE, text=True)
        wait(lambda: go.poll() is not None)
        check("and that the other side declined", go.returncode == 1 and "declined" in go.stdout.read(), go.returncode)
        for bus.refuse in ("connect to [fe80::1%9]:8770: Connection refused (os error 111)", "receiver a1 is gone", "the receiver did not answer", "upload: Connection timed out (os error 110)"):
            go = subprocess.Popen([sys.executable, str(PROGRAM), "send", "a1", str(one)], env=env, stdout=subprocess.PIPE, text=True)
            wait(lambda: go.poll() is not None)
            said = go.stdout.read()
            check(f"what to do on the other side: {bus.refuse}", go.returncode == 1 and "Everyone for 10 Minutes" in said and "fe80" not in said, said)
        bus.refuse = "not browsing"
        go = subprocess.Popen([sys.executable, str(PROGRAM), "send", "a1", str(one)], env=env, stdout=subprocess.PIPE, text=True)
        wait(lambda: go.poll() is not None)
        said = go.stdout.read()
        check("an interruption in words", "interrupted" in said and "browsing" not in said, said)
        # What is off on this computer, in the words of the service: the panel offers to turn AirDrop on when it reads the first ones
        patch, panel = ((ROOT / file).read_text() for file in ("packages/t2-drop/dynos.patch", "profile/airootfs/usr/share/dynos/shell/panels/AirDrop.qml"))
        for bus.kind, start in (("AirDropOff", "AirDrop is off"), ("WifiOff", "Wi-Fi is off")):
            bus.refuse = next(line.split('"')[1] for line in patch.splitlines() if f'Error::{bus.kind}("' in line or line.startswith(f'+            Error::{bus.kind}("'))
            go = subprocess.Popen([sys.executable, str(PROGRAM), "send", "a1", str(one)], env=env, stdout=subprocess.PIPE, text=True)
            wait(lambda: go.poll() is not None)
            lines = [json.loads(line) for line in go.stdout.read().splitlines()]
            check(f"said in words: {start}", len(lines) == 1 and lines[0]["error"].endswith(bus.refuse) and bus.refuse.startswith(start), lines)
        check("the panel knows when AirDrop is off, and leaves the name of the error out", 'startsWith("AirDrop is off")' in panel and "noApple = plain(said.error)" in panel)
        bus.kind, bus.refuse = "Failed", ""

        # The panel stops a transfer: the program leaves the bus, by which the service knows, and says nothing more
        bus.slow = True
        go = subprocess.Popen([sys.executable, str(PROGRAM), "send", "a1", str(one)], env=env, stdout=subprocess.PIPE, text=True)
        wait(lambda: hasattr(bus, "sender"))
        check("nobody left yet", bus.sender not in bus.left and go.poll() is None, bus.left)
        go.terminate()
        check("stopping it leaves the bus, without a word", wait(lambda: bus.sender in bus.left, 3) and wait(lambda: go.poll() is not None) and go.stdout.read() == "", bus.left)
        bus.slow = False

        look = subprocess.Popen([sys.executable, str(PROGRAM), "browse"], env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True)
        wait(lambda: "Receivers" in bus.log)
        bus.service.emit_signal(None, "/org/t2drop", "org.t2drop.Sender1", "ReceiversChanged", GLib.Variant("(a(ss))", ([],)))
        wait(lambda: False, 0.5)
        look.stdin.close()
        check("looking ends when nobody looks any more", wait(lambda: look.poll() is not None) and wait(lambda: "StopBrowse" in bus.log), bus.log)
        lines = [json.loads(line) for line in look.stdout.read().splitlines()]
        check("who is nearby is told as it changes", lines == [{"receivers": [{"id": "a1", "name": "Test iPhone"}]}, {"receivers": []}], lines)

        program.terminate()
        check("it leaves the service when it ends", wait(lambda: program.poll() is not None) and wait(lambda: "UnregisterAgent" in bus.log), bus.log)
    finally:
        program.kill()
# The panel gets the files in one word that qs does not take apart: it reads [ to ] as a list of its own.
with tempfile.TemporaryDirectory() as place:
    fake = pathlib.Path(place, "qs"); fake.write_text('#!/bin/sh\nfor word; do last=$word; done; printf %s "$last" > "$SAID"\n'); fake.chmod(0o755)
    subprocess.run([sys.executable, str(PROGRAM), "share", "/a b", "/c"], env=dict(os.environ, PATH=f"{place}:{os.environ['PATH']}", SAID=f"{place}/said"))
    said = pathlib.Path(place, "said").read_text()
    check("the panel gets all files as one word", json.loads(said) == ["/a b", "/c"] and not said.startswith("["), said)
print("All passed." if not bad else f"{bad} failed")
sys.exit(bad > 0)
