#!/usr/bin/env python3
"""dynos-place against stand-ins for Apple's service and for beaconDB, for the Wi-Fi card and with a keyring of its own: what is sent, what is kept, and what is
refused. The real service and a real scan are not in it. Needs Linux with D-Bus, gnome-keyring, libsecret and python-gobject:
python3 tests/place_test.py"""
import http.server
import json
import os
import pathlib
import runpy
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time

# On a bus and in a home of its own: the keyring of the person here is neither read nor changed.
if not os.environ.get("DYNOS_PLACE_BUS"):
    home = tempfile.mkdtemp(prefix="dynos-place-")
    for name in ("run", "data", "config", "cache"):
        os.mkdir(f"{home}/{name}", 0o700)
    own = {key: value for key, value in os.environ.items() if key not in ("DBUS_SESSION_BUS_ADDRESS", "GNOME_KEYRING_CONTROL", "WAYLAND_DISPLAY", "DISPLAY", "http_proxy", "https_proxy", "all_proxy")}
    own.update(DYNOS_PLACE_BUS="1", HOME=home, XDG_RUNTIME_DIR=f"{home}/run", XDG_DATA_HOME=f"{home}/data", XDG_CONFIG_HOME=f"{home}/config", XDG_CACHE_HOME=f"{home}/cache")
    code = subprocess.run(["dbus-run-session", "--", sys.executable, *sys.argv], env=own).returncode
    shutil.rmtree(home, ignore_errors=True)
    sys.exit(code)

ROOT = pathlib.Path(__file__).resolve().parents[1]
PROGRAM = ROOT / "profile/airootfs/usr/local/bin/dynos-place"
HOME = pathlib.Path(os.environ["HOME"])
bad = 0


def check(what, right, seen=""):
    global bad
    print("OK    " if right else "FAILED", what, "" if right else f": {seen!r}", flush=True)
    bad += not right


class Service(http.server.BaseHTTPRequestHandler):
    asked, heads, answer, code, wait = [], [], "", 200, 0
    apple, apple_heads, knows, apple_code, raw = [], [], {}, 200, None

    def do_POST(self):
        if self.path == "/clls/wloc":
            return self.as_apple()
        Service.heads.append(dict(self.headers))
        Service.asked.append(json.loads(self.rfile.read(int(self.headers["Content-Length"]))))
        time.sleep(Service.wait)
        self.send_response(Service.code)
        if Service.code == 302:
            self.send_header("Location", "/elsewhere")
        self.end_headers()
        self.wfile.write(Service.answer.encode())

    def as_apple(self):
        """Every address that is asked for, as the real one writes it (0 for 00); -180 for what it does not know."""
        body = self.rfile.read(int(self.headers["Content-Length"]))
        Service.apple_heads.append(dict(self.headers))
        time.sleep(Service.wait)
        at, words = 2, []
        for _ in range(3):
            size = struct.unpack(">H", body[at:at + 2])[0]
            words.append(body[at + 2:at + 2 + size].decode())
            at += 2 + size
        one, size = struct.unpack(">II", body[at:at + 8])
        wanted = fields(body[at + 8:])
        points = [dict(fields(value))[1].decode() for number, value in wanted if number == 2]
        Service.apple.append({"words": words, "sound": body[:2] == b"\0\1" and one == 1 and size == len(body) - at - 8, "points": points, "rest": [pair for pair in wanted if pair[0] != 2],
                              "only": all(len(fields(value)) == 1 for number, value in wanted if number == 2)})
        out = b"\0\1\0\0\0\1\0\0\0\0"
        for address in points + ["00:99:99:99:99:99"]:
            latitude, longitude = Service.knows.get(address, (-180, -180))
            short = ":".join(f"{int(part, 16):x}" for part in address.split(":"))
            out += field(2, field(1, short.encode()) + field(2, field(1, round(latitude * 1e8) & (1 << 64) - 1) + field(2, round(longitude * 1e8) & (1 << 64) - 1) + field(3, 30)))
        self.send_response(Service.apple_code)
        self.end_headers()
        self.wfile.write(out if Service.raw is None else Service.raw)

    def do_GET(self):
        Service.asked.append("followed")
        self.send_error(404)

    def log_message(self, *_):
        pass


def answers(latitude=10.123456, longitude=20.987654, accuracy=40, code=200, **more):
    Service.code, Service.answer = code, json.dumps({"location": {"lat": latitude, "lng": longitude}, "accuracy": accuracy, **more})


here = runpy.run_path(str(PROGRAM))
field, fields, middle = here["field"], here["fields"], here["middle"]


def place(what, **env):
    done = subprocess.run([sys.executable, str(PROGRAM), what], capture_output=True, text=True, timeout=60, env=dict(os.environ, **env))
    try:
        return json.loads(done.stdout), done
    except ValueError:
        return done.stdout + done.stderr, done


def point(address, signal=-50, name="Home", ago=1, used=False):
    return f"BSS {address}(on wlan9){' -- associated' if used else ''}\n\tlast seen: $(awk '{{printf \"%.3f\", $1 - {ago}}}' /proc/uptime)s [boottime]\n\tfreq: 5180\n\tsignal: {signal:.2f} dBm\n\tlast seen: 5 ms ago\n\tSSID: {name}\n"


def air(*first, later=None):
    """What `iw` tells; `later`: after NetworkManager was asked to look again."""
    tools = HOME / "bin"
    tools.mkdir(exist_ok=True)
    (HOME / "asked").unlink(missing_ok=True)
    lines = f"#!/bin/bash\n[ \"$*\" = 'dev wlan9 scan dump' ] || exit 1\nif [ -e {HOME}/asked ]; then cat <<END\n{''.join(first if later is None else later)}END\nelse cat <<END\n{''.join(first)}END\nfi\n"
    (tools / "iw").write_text(lines)
    (tools / "nmcli").write_text(f"#!/bin/bash\n[ \"$*\" = 'dev wifi rescan' ] && (sleep 1; touch {HOME}/asked) >/dev/null 2>&1 &\nexit 1\n")
    for tool in ("iw", "nmcli"):
        (tools / tool).chmod(0o755)


def keyring(*words, password=b"of the test\n"):
    got = subprocess.run(["gnome-keyring-daemon", "--components=secrets", *words], input=password, capture_output=True)
    time.sleep(1)
    return got


server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Service)
server.handle_error = lambda *_: None        # the program hung up, as it should
threading.Thread(target=server.serve_forever, daemon=True).start()
(HOME / "cards/wlan9/wireless").mkdir(parents=True)
(HOME / "cards/eth9").mkdir()
os.environ.update(DYNOS_PLACE_TEST=f"http://127.0.0.1:{server.server_address[1]}", DYNOS_PLACE_TOWNS=str(HOME / "no-towns"), DYNOS_PLACE_CARDS=str(HOME / "cards"), PATH=f"{HOME}/bin:{os.environ['PATH']}")

# ---- what a place is called: looked up here, with nobody asked
TOWNS = ROOT / "profile/airootfs/usr/share/dynos/towns"
os.environ["DYNOS_PLACE_TOWNS"] = str(TOWNS)
ours = runpy.run_path(str(PROGRAM))["named"]
os.environ["DYNOS_PLACE_TOWNS"] = str(HOME / "no-towns")


def called(latitude, longitude):
    got = ours({"latitude": latitude, "longitude": longitude})
    return got.get("name"), got.get("region"), got.get("near")


check("the list of towns is small enough", TOWNS.stat().st_size < 3e6, TOWNS.stat().st_size)
for where_, at, name in [("a large town", (52.50, 13.40), "Berlin"), ("another one", (35.66, 139.70), "Tokyo"), ("the south", (-33.87, 151.20), "Sydney"), ("a quarter of a town", (40.76, -73.98), "New York City"), ("a small town", (-8.51, 115.26), "Ubud"),
                         ("the mountains", (-4.10, 138.95), "Wamena"), ("the far north", (78.22, 15.63), "Longyearbyen"), ("this side of a border", (48.58, 7.75), "Strasbourg"), ("the other side", (48.57, 7.81), "Kehl"), ("over the river", (42.31, -83.03), "Windsor"),
                         ("and back", (42.35, -83.06), "Detroit"), ("over the strait", (1.46, 103.76), "Johor Bahru"), ("an island of its own", (1.30, 103.85), "Singapore")]:
    got = called(*at)
    check(f"{where_}: {name}", got[0] == name and got[2] is False, got)
check("with what it lies in", called(-8.51, 115.26)[1] == "Kabupaten Gianyar, Bali", called(-8.51, 115.26))
check("far from every town: near one, and it says so", called(23.0, 10.0)[0] == "Djanet" and called(23.0, 10.0)[2] is True, called(23.0, 10.0))
check("both sides of the date line are the same", called(65.0, 180.0) == called(65.0, -180.0) != (None, None, None), (called(65.0, 180.0), called(65.0, -180.0)))
check("the poles and the sea have no name", [called(*at) for at in ((90.0, 0.0), (-90.0, 0.0), (-40.0, -130.0))] == [(None, None, None)] * 3, called(-40.0, -130.0))
slow = []
for at in ((48.57, 7.81), (51.5, -0.12), (40.76, -73.98), (35.66, 139.70), (85.0, 10.0)):
    start = time.perf_counter()
    called(*at)
    slow.append(time.perf_counter() - start)
check("found in a moment", sorted(slow)[2] < 0.05, slow)
(HOME / "no-list").write_bytes(b"towns1 and nothing more")
os.environ["DYNOS_PLACE_TOWNS"] = str(HOME / "no-list")
check("a list that is broken takes nothing away", runpy.run_path(str(PROGRAM))["named"]({"latitude": 1.0, "longitude": 2.0}) == {"latitude": 1.0, "longitude": 2.0})
os.environ["DYNOS_PLACE_TOWNS"] = str(HOME / "no-towns")

# ---- an open keyring
keyring("--unlock", "--daemonize")
got, _ = place("read")
check("nothing is kept at first", got == {}, got)

many = [point(f"00:11:22:33:44:{n:02x}", -40 - n) for n in range(6)]
air(*many, point("02:11:22:33:44:55", -20, "Phone"), point("01:11:22:33:44:55", -20), point("00:11:22:33:44:aa", -20, "Cafe_nomap"), point("00:11:22:33:44:bb", -20, "Before the sleep", ago=600),
    point("00:11:22:33:44:cc", -20, "In use", ago=600, used=True))
answers()
before = time.time() * 1000
got, _ = place("find")
check("find rounds the place and says where it is from", isinstance(got, dict) and {k: got.get(k) for k in ("latitude", "longitude", "accuracy", "from")} == {"latitude": 10.12, "longitude": 20.99, "accuracy": 40, "from": "wifi"}
      and before <= got["at"] <= time.time() * 1000 and len(got) == 5, got)
sent = Service.asked[-1]
check("sent: addresses and strengths, and nothing else", set(sent) == {"considerIp", "wifiAccessPoints"} and all(set(one) == {"macAddress", "signalStrength"} for one in sent["wifiAccessPoints"]) and sent["considerIp"] is True, sent)
check("left out: _nomap, made-up addresses, and what was seen before the sleep", [one["macAddress"][-2:] for one in sent["wifiAccessPoints"]] == ["cc", "00", "01", "02", "03", "04", "05"], sent)
check("the program says only what it is", Service.heads[-1].get("User-Agent") == "dynOS" and set(Service.heads[-1]) <= {"Accept-Encoding", "Content-Length", "Host", "User-Agent", "Content-Type", "Connection"}, Service.heads[-1])
kept, _ = place("read")
got_, _ = place("read", DYNOS_PLACE_TOWNS=str(TOWNS))
check("with the list it says how the place is called as well, and keeps only the place", got_.get("name") and {k: v for k, v in got_.items() if k not in ("name", "region", "distance", "near")} == got and len(Service.asked) == 1, got_)
check("read gives the same again, and asks nobody", kept == got and len(Service.asked) == 1, kept)
files = [at for at in HOME.rglob("*") if at.is_file() and at.parent.name != "bin" and (b"10.12" in at.read_bytes() or b"latitude" in at.read_bytes())]
check("no file holds it in clear text", not files and list(HOME.rglob("*.keyring")), files)

# ---- few access points
air(point("00:11:22:33:44:01"), later=many)
got, _ = place("find")
check("the scan is asked for, and waited for", len(Service.asked[-1].get("wifiAccessPoints", [])) == 6, Service.asked[-1])
air(point("00:11:22:33:44:01"))
answers(accuracy=12000, fallback="ipf")
start = time.monotonic()
got, _ = place("find")
check("one access point is not sent: the internet address has to do", Service.asked[-1] == {"considerIp": True} and got.get("from") == "address" and got.get("accuracy") == 12000, (Service.asked[-1], got))
check("and nobody waits long for more of them", time.monotonic() - start < 8, time.monotonic() - start)
air(*many)
got, _ = place("find")
check("an answer by the internet address says so, whatever was sent", got.get("from") == "address", got)
shutil.rmtree(HOME / "cards/wlan9")
got, _ = place("find")
check("no Wi-Fi card at all", got.get("from") == "address" and "wifiAccessPoints" not in Service.asked[-1], got)
(HOME / "cards/wlan9/wireless").mkdir(parents=True)

# ---- Apple's service first: where each access point is, and the place is worked out here
Service.asked.clear()
Service.knows = {f"00:11:22:33:44:{n:02x}": (-7.5 - n / 1e4, 110.25 + n / 1e4) for n in range(4)}
air(*many, point("02:11:22:33:44:55", -20, "Phone"), point("00:11:22:33:44:aa", -20, "Cafe_nomap"))
answers()
got, _ = place("find")
check("the place from the access points that it knows, and beaconDB hears nothing", {k: got.get(k) for k in ("latitude", "longitude", "from")} == {"latitude": -7.5, "longitude": 110.25, "from": "wifi"} and 50 <= got["accuracy"] < 200 and not Service.asked, (got, Service.asked))
sent = Service.apple[-1]
check("sent: the addresses in order and only these asked for; no strength, no name, no language of the person", sent["sound"] and sent["only"] and sent["rest"] == [(3, 0), (4, 1)] and sent["points"] == [f"00:11:22:33:44:{n:02x}" for n in range(6)]
      and sent["words"][:2] == ["en_US", "com.apple.locationd"], sent)
check("its heads say no more than that it is dynOS", Service.apple_heads[-1].get("User-Agent") == "dynOS" and set(Service.apple_heads[-1]) <= {"Accept-Encoding", "Content-Length", "Host", "User-Agent", "Content-Type", "Connection"}, Service.apple_heads[-1])
check("and it is kept", place("read")[0] == got, got)
Service.knows["00:11:22:33:44:00"] = (3.5, 98.5)
got, _ = place("find")
check("the strongest one was brought here from another town: the others count", got.get("latitude") == -7.5 and got.get("longitude") == 110.25, got)
Service.knows = {"00:11:22:33:44:00": (3.5, 98.5), "00:11:22:33:44:01": (-7.5, 110.25)}
got, _ = place("find")
check("two that do not agree: beaconDB is asked", got.get("latitude") == 10.12 and len(Service.asked) == 1, got)
Service.knows = {"00:11:22:33:44:02": (-7.5, 110.25)}
got, _ = place("find")
check("only one is known: that one, and not so sure", got.get("latitude") == -7.5 and got.get("accuracy") == 1000 and got.get("from") == "wifi", got)
Service.knows = {f"00:11:22:33:44:{n:02x}": (-17.5, 179.9999 if n % 2 else -179.9999) for n in range(6)}
got, _ = place("find")
check("on both sides of the date line", got.get("latitude") == -17.5 and abs(got.get("longitude")) == 180 and got.get("accuracy") < 200, got)
Service.knows = {}
for name, raw in {"cut off": b"\0" * 10 + b"\x12\x7f\x0a", "a number without an end": b"\0" * 10 + b"\xff" * 40, "a kind that there is not": b"\0" * 10 + b"\x17\x01", "words": b"<html>no</html>", "nothing": b"", "empty points": b"\0" * 10 + b"\x12\x00\x12\x02\x0a\x00"}.items():
    Service.raw = raw
    Service.asked.clear()
    got, done = place("find")
    check(f"Apple's service says {name}: beaconDB is asked, and nothing is said on the side", got.get("latitude") == 10.12 and len(Service.asked) == 1 and done.stderr == "", (got, done.stderr))
Service.raw = None
for code in (403, 404, 500, 302):
    Service.apple_code = code
    got, done = place("find")
    check(f"Apple's service says {code}: beaconDB is asked", got.get("latitude") == 10.12 and done.stderr == "", (got, done.stderr))
Service.apple_code = 200
Service.apple.clear()
air(point("00:11:22:33:44:01"))
place("find")
check("one access point is not sent to Apple either", not Service.apple, Service.apple)
air(*many)
place("find")

# ---- answers that are none
was, _ = place("read")
for name, set_ in {"404": lambda: answers(code=404), "500": lambda: answers(code=500), "another place to ask": lambda: answers(code=302), "no number": lambda: answers(latitude="x"), "true": lambda: answers(latitude=True),
                   "NaN": lambda: answers(latitude=float("nan")), "endless": lambda: answers(accuracy=float("inf")), "off the earth": lambda: answers(latitude=91), "0, 0": lambda: answers(0, 0), "huge": lambda: answers(accuracy=10 ** 400),
                   "a list": lambda: setattr(Service, "answer", "[]"), "not JSON": lambda: setattr(Service, "answer", "<html>"), "nothing": lambda: setattr(Service, "answer", "")}.items():
    answers()
    set_()
    got, done = place("find")
    check(f"{name}: words, nothing on the side, and what was kept stays", isinstance(got, dict) and list(got) == ["error"] and done.returncode == 1 and done.stderr == "" and place("read")[0] == was, (got, done.stderr))
check("no redirect is followed", "followed" not in Service.asked, Service.asked[-1])
got, done = place("find", DYNOS_PLACE_TEST="http://127.0.0.1:9/")
check("without a connection it says that nothing was sent", got.get("offline") is True and "10." not in done.stdout and place("read")[0] == was, got)
answers()
Service.wait = 12
start = time.monotonic()
got, _ = place("find")
check("services that do not answer are given up", got.get("offline") is True and time.monotonic() - start < 26, (got, time.monotonic() - start))
Service.wait = 0

# ---- forget
got, done = place("forget")
check("forget takes it away", got == {} and done.returncode == 0 and place("read")[0] == {}, got)
place("find")

# ---- a locked keyring, and none
subprocess.run(["gdbus", "call", "--session", "--dest", "org.freedesktop.secrets", "--object-path", "/org/freedesktop/secrets", "--method", "org.freedesktop.Secret.Service.Lock", "['/org/freedesktop/secrets/collection/login']"], capture_output=True)
start = time.monotonic()
got, done = place("read")
check("a locked keyring: nothing, at once and without a question", got == {} and done.returncode == 0 and time.monotonic() - start < 5, (got, time.monotonic() - start))
got, _ = place("find")
check("locked, find still tells the place", got.get("latitude") == 10.12, got)
got, done = place("forget")
check("locked, forget says that it could not", list(got) == ["error"] and done.returncode == 1, got)
got, _ = place("read", DBUS_SESSION_BUS_ADDRESS="unix:path=/nowhere")
check("no keyring at all", got == {}, got)

print("FAILED" if bad else "all passed", bad or "")
sys.exit(bool(bad))
