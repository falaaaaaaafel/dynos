#!/usr/bin/env python3
"""The firewall (usr/share/dynos/firewall.nft) with real packets: this computer and a stranger, each in a network of its own that
ends with the test. Nothing of the computer's own network is touched, and no root is needed (user namespaces)."""
import os, re, shutil, socket, subprocess, sys, tempfile, threading, time

HERE = os.path.dirname(os.path.abspath(__file__))
RULES = os.path.join(HERE, "../profile/airootfs/usr/share/dynos/firewall.nft")
MINE, THEIRS = ("10.42.0.1", "fd00::1"), ("10.42.0.2", "fd00::2")
failed = 0


def check(name, good, detail=""):
    global failed
    failed += not good
    print(("OK    " if good else "FAIL  ") + name + (f": {detail}" if not good else ""), flush=True)


def run(*command, **more):
    return subprocess.run(command, capture_output=True, text=True, **more)


if "--inside" not in sys.argv:
    if not shutil.which("nft") or run("unshare", "-Urn", "true").returncode:
        print("NOT TESTED: the firewall, there is no nft or no user namespace here")
        sys.exit(0)
    sys.exit(subprocess.run(["unshare", "-Urn", sys.executable, "-B", os.path.abspath(__file__), "--inside"]).returncode)

# ---- the stranger: a second network namespace, in which python runs what the test asks for
other = subprocess.Popen(["unshare", "-n", "sleep", "600"])
mine = os.readlink("/proc/self/ns/net")
for _ in range(100):
    if os.readlink(f"/proc/{other.pid}/ns/net") != mine:
        break
    time.sleep(0.02)


def there(*command, **more):
    return run("nsenter", "-t", str(other.pid), "-n", *command, **more)


def link(name, far, addresses=()):
    """A cable from this computer (NAME) to the stranger (FAR)."""
    run("ip", "link", "add", name, "type", "veth", "peer", "name", far, "netns", str(other.pid))
    for inside, ask, here in ((name, run, 0), (far, there, 1)):
        for pair in addresses:
            ask("ip", "addr", "add", pair[here] + ("/64" if ":" in pair[0] else "/24"), "dev", inside, *(["nodad"] if ":" in pair[0] else []))
        ask("ip", "link", "set", inside, "up")


run("ip", "link", "set", "lo", "up"); there("ip", "link", "set", "lo", "up")
link("wlan0", "far0", [(MINE[0], THEIRS[0]), (MINE[1], THEIRS[1]), ("203.0.113.1", "203.0.113.2")])   # the last: as somebody on the internet
link("waydroid0", "far2", [("192.168.240.1", "192.168.240.2")])
link("docker0", "far3", [("172.17.0.1", "172.17.0.2")])
run("ip", "route", "add", "multicast", "224.0.0.0/4", "dev", "wlan0")
there("ip", "route", "add", "multicast", "224.0.0.0/4", "dev", "far0")

CALL = """import socket, sys
s = socket.socket(socket.AF_INET6 if ":" in sys.argv[1] else socket.AF_INET); s.settimeout(float(sys.argv[3]))
try: s.connect((sys.argv[1], int(sys.argv[2]))); print("in")
except TimeoutError: print("nothing")
except OSError as e: print(type(e).__name__)"""


def call(host, port, wait=0.5):
    """What a stranger hears who connects: in, ConnectionRefusedError (let through, nobody there) or nothing (the firewall)."""
    return there(sys.executable, "-c", CALL, host, str(port), str(wait)).stdout.strip()


SAY = """import socket, sys
s = socket.socket(socket.AF_INET6 if ":" in sys.argv[1] else socket.AF_INET, socket.SOCK_DGRAM)
if int(sys.argv[3]): s.bind(("", int(sys.argv[3])))
s.sendto(b"hello", (sys.argv[1], int(sys.argv[2])))"""


def heard(port, host=MINE[0], source=0, before=None, family=socket.AF_INET):
    """Whether a program of this computer at this UDP port hears what a stranger sends from the port SOURCE."""
    with socket.socket(family, socket.SOCK_DGRAM) as s:
        s.bind(("", port)); s.settimeout(0.5)
        if before:
            before(s)
        there(sys.executable, "-c", SAY, host, str(s.getsockname()[1]), str(source))
        try:
            return s.recv(100) == b"hello"
        except TimeoutError:
            return False


def listen(port, family=socket.AF_INET):
    s = socket.socket(family); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); s.bind(("", port)); s.listen(20)
    return s


work = tempfile.mkdtemp(prefix="dynos-firewall-")
file = os.path.join(work, "firewall.nft")
with open(RULES, encoding="utf-8") as f:
    text = f.read()
check("openings of a person are read from a folder of root", 'include "/var/lib/dynos/firewall*.nft"' in text)
with open(file, "w", encoding="utf-8") as f:
    f.write(text.replace("/var/lib/dynos/", work + "/open/"))

doors = [listen(p) for p in (3000, 5173, 8772, 53317, 7000, 8778)] + [listen(3001, socket.AF_INET6), listen(53318, socket.AF_INET6)]
check("without it a stranger reaches every program", call(MINE[0], 3000) == "in" and heard(4000))

got = run("nft", "-f", file)
check("the rules load", got.returncode == 0, got.stderr)
check("... and again over themselves", run("nft", "-f", file).returncode == 0 and run("nft", "list", "ruleset").stdout.count("table inet") == 1)

# ---- what stays out
check("a program that listens is not seen from outside", call(MINE[0], 3000) == "nothing", call(MINE[0], 3000))
check("... nor over IPv6", call(MINE[1], 3001) == "nothing")
check("nor does a stranger learn that nobody listens", call(MINE[0], 3999) == "nothing")
check("a packet to a program that asked nobody", not heard(4000))
check("... nor over IPv6", not heard(4001, MINE[1], family=socket.AF_INET6))
check("nobody from outside of the network reaches LocalSend", call("203.0.113.1", 53317) == "nothing" and not heard(53317, "203.0.113.1"))

# ---- what works as before
with socket.create_connection(("127.0.0.1", 3000), 1):
    check("programs of this computer reach each other", True)
SERVE = """import socket
s = socket.socket(); s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1); s.bind(("", 6100)); s.listen(); print("ready", flush=True)
c, _ = s.accept(); c.sendall(b"x" * 3000000); c.close()"""
server = subprocess.Popen(["nsenter", "-t", str(other.pid), "-n", sys.executable, "-c", SERVE], stdout=subprocess.PIPE, text=True)
server.stdout.readline()
with socket.create_connection((THEIRS[0], 6100), 2) as s:
    size = 0
    while part := s.recv(1 << 16):
        size += len(part)
check("what this computer asks for arrives whole", size == 3000000, size)
server.wait()
check("an answer to a question over UDP", heard(0, source=5000, before=lambda s: s.sendto(b"?", (THEIRS[0], 5000))))
check("... from nobody else", not heard(0, source=5001, before=lambda s: s.sendto(b"?", (THEIRS[0], 5000))))


def everybody(s):
    s.sendto(b"?", ("239.255.255.250", 3702))


check("printers and scanners answer a question to everybody", heard(0, source=3702, before=everybody))
check("... also from another port than the one asked", heard(0, source=3333, before=everybody))


def broadcast(s):
    s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1); s.sendto(b"?", ("10.42.0.255", 161))


check("... and to a broadcast", heard(0, source=161, before=broadcast))
with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as asker:
    everybody(asker)
    check("who did not ask hears nothing meanwhile", not heard(4000))
check("Bonjour", heard(5353, source=5353))
check("an address from the router", heard(68, source=67) and not heard(68, source=66))
check("ping", there("ping", "-c1", "-W1", MINE[0]).returncode == 0 and there("ping", "-c1", "-W1", MINE[1]).returncode == 0)
run("ip", "-6", "neigh", "flush", "all"); there("ip", "-6", "neigh", "flush", "all")
check("IPv6 finds its neighbours", there("ping", "-c1", "-W2", MINE[1]).returncode == 0 and run("ping", "-c1", "-W2", THEIRS[1]).returncode == 0)


def member(s):
    s.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, socket.inet_aton("224.0.0.167") + socket.inet_aton(MINE[0]))


check("LocalSend", call(MINE[0], 53317) == "in" and heard(53317) and heard(53317, "224.0.0.167", before=member))
check("... and not the port beside it", call(MINE[1], 53318) == "nothing" and not heard(53318))
with open(os.path.join(HERE, "../packages/localsend/src/wire.rs"), encoding="utf-8") as f:
    check("... has the number that is open", re.search(r"^pub const PORT: u16 = (\d+);", f.read(), re.M)[1] == "53317")
check("Quick Share", call(MINE[0], 8772) == "in")
with open(os.path.join(HERE, "../packages/quickshare/main.rs"), encoding="utf-8") as f:
    check("... has the number that is open", re.search(r"^const PORT: u16 = (\d+);", f.read(), re.M)[1] == "8772")
check("the screen of the iPhone", call(MINE[0], 7000) == "in" and call(MINE[0], 8778) == "in" and heard(7011) and heard(6000))
check("a hotspot gives addresses and names", heard(67, source=68) and heard(53) and call(MINE[0], 53) == "ConnectionRefusedError")
check("Android apps get names and nothing else", heard(53, "192.168.240.1") and call("192.168.240.1", 3000) == "nothing")
check("containers reach this computer", call("172.17.0.1", 3000) == "in")

# ---- an opening, and off
os.mkdir(work + "/open")
with open(work + "/open/firewall.nft", "w") as f:
    f.write("add element inet dynos open { 5173, 1714-1764 }\n")
got = run("nft", "-f", file)
check("a person opens a port", got.returncode == 0 and call(MINE[0], 5173) == "in" and call(MINE[0], 1750) == "ConnectionRefusedError" and heard(1720) and call(MINE[0], 3000) == "nothing", got.stderr)
os.remove(work + "/open/firewall.nft")
run("nft", "-f", file)
check("... and closes it", call(MINE[0], 5173) == "nothing")

# ---- the unit says the same
with open(os.path.join(HERE, "../profile/airootfs/usr/lib/systemd/system/dynos-firewall.service")) as f:
    unit = f.read()
stop = re.search(r"^ExecStop=/usr/bin/(.*)$", unit, re.M)[1].split()
check("the service loads this file", "ExecStart=/usr/bin/nft -f /usr/share/dynos/firewall.nft\n" in unit)
check("turned off, all is as without it", run(*stop).returncode == 0 and call(MINE[0], 3000) == "in" and run("nft", "list", "ruleset").stdout == "")

other.kill()
shutil.rmtree(work)
sys.exit(1 if failed else 0)
