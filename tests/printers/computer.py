#!/usr/bin/env python3
"""Runs inside the virtual machine of computer.sh, as root. Each line of result.txt is one thing that is true, or not."""
import http.client
import json
import os
import pwd
import re
import subprocess
import sys
import time
import traceback
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path[:0] = [str(HERE), "/usr/lib/dynos-printing"]
import gadgets  # noqa: E402
import language  # noqa: E402
import printers  # noqa: E402

OUT = HERE / "results"; PAGE = "/tmp/page.pdf"; NOTES = Path("/run/dynos-printers/notes")
result = open(OUT / "result.txt", "w", buffering=1)


def check(what, good, detail=""):
    print("OK    " if good else "FAILED", what, f"({detail})" if detail != "" else "", file=result); print("==", "OK" if good else "FAILED", what, detail)
    return bool(good)


def tell(what):
    print("INFO  ", what, file=result); print("== INFO", what)


def sh(command, user=None, seconds=120, **more):
    if user:
        person = pwd.getpwnam(user)
        env = {"HOME": person.pw_dir, "USER": user, "LOGNAME": user, "PATH": "/usr/bin", "LANG": "C.UTF-8", "XDG_RUNTIME_DIR": f"/run/user/{person.pw_uid}",
               "DBUS_SESSION_BUS_ADDRESS": f"unix:path=/run/user/{person.pw_uid}/bus", "WAYLAND_DISPLAY": "wayland-1", "GDK_BACKEND": "wayland", "QT_QPA_PLATFORM": "wayland", "MOZ_ENABLE_WAYLAND": "1", **more.pop("env", {})}
        more |= {"user": user, "group": person.pw_gid, "extra_groups": os.getgrouplist(user, person.pw_gid), "env": env, "cwd": person.pw_dir}
    try:
        done = subprocess.run(command, shell=isinstance(command, str), capture_output=True, text=True, errors="replace", timeout=seconds, **more)
        return done.returncode, (done.stdout + done.stderr).strip()
    except subprocess.TimeoutExpired as error:
        return 124, f"longer than {seconds} s: {(error.stdout or b'')[-300:]}"


def wait(what, seconds=40):
    end = time.time() + seconds
    while time.time() < end:
        value = what()
        if value:
            return value
        time.sleep(0.25)
    return None


def queues():
    try:
        return printers.queues()
    except OSError:
        return {}


def notes():
    """What the person at the computer was shown, newest first: mako keeps it."""
    text = sh("makoctl history; makoctl list", "tester")[1]
    return re.findall(r"^Notification \d+: (.*)$", text, re.M)


def shown(text, seconds=20):
    return wait(lambda: next((n for n in notes() if text in n), None), seconds)


def picture(name):
    time.sleep(1); sh(["grim", f"/tmp/{name}.png"], "tester"); sh(["cp", f"/tmp/{name}.png", str(OUT / f"{name}.png")])


def same(got, page=PAGE, dpi=100):
    """How far what a printer printed is from the page, 0 is the same and 255 the opposite. Each printer has edges that it cannot reach, and
    the page is made that much smaller, by 4 %. So both are cut to the frame that is drawn around the page; all four sides of it have to be there."""
    from PIL import Image, ImageChops, ImageStat
    sh(["pdftoppm", "-r", str(dpi), "-png", "-singlefile", page, "/tmp/wanted"])
    both = []
    for image in (Image.open("/tmp/wanted.png").convert("RGB"), got.convert("RGB")):
        box = image.convert("L").point(lambda v: 255 if v < 150 else 0).getbbox() or (0, 0, 1, 1); both.append((image.crop(box).resize((446, 652), Image.BOX), (box[2] - box[0]) / (box[3] - box[1])))
    (wanted, shape), (image, other) = both
    return sum(ImageStat.Stat(ImageChops.difference(wanted, image)).mean) / 3 if abs(shape / other - 1) < 0.03 else 255


# ---- the parts of the test

def idle():
    """Before there is a printer."""
    time.sleep(8)
    running = sh("systemctl list-units --type=service --state=running --no-legend --plain")[1]
    check("without a printer the print service does not run", "cups.service" not in running and "ipp-usb" not in running)
    names = [line.split()[0] for line in running.splitlines() if re.search(r"cups|print|ipp|avahi|browsed", line)]
    tell("what runs for printing: " + ", ".join(names))
    pid = sh("systemctl show -P MainPID dynos-printer-finder")[1]
    status = Path(f"/proc/{pid}/status").read_text(); memory = int(re.search(r"RssAnon:\s*(\d+)", status).group(1)); ticks = sum(int(v) for v in Path(f"/proc/{pid}/stat").read_text().split()[13:15])
    check("the finder is small and asleep", memory < 2000 and ticks < 20, f"{memory} KB of its own, {ticks * 10} ms of processor time since the start")
    ports = sh("ss -Hltnup")[1]
    check("no port is open for printing", ":631 " not in ports and "cups" not in ports, "ports open: " + ", ".join(sorted(set(re.findall(r'"([\w-]+)"', ports)))))


USB = [  # model, how it says so, the driver it must get, the language that must reach it
    ("Epson L120", "gutenprint|escpr", "Epson"), ("Epson L3110", "escpr", "ESC/P-R"), ("Epson L3210", "escpr", "ESC/P-R"), ("Canon PIXMA iP2770", "gutenprint", "Canon"), ("Canon PIXMA G2010", "gutenprint", "Canon"),
    ("Canon LBP2900", "captdriver", None), ("HP LaserJet 1010", "hpcups", ""), ("HP LaserJet P1102", "foo2zjs|hpcups", "ZjStream|XQX"), ("HP DeskJet 2130", "hpcups", "PCL"),
    ("Brother HL-L2320D", "brlaser", "Brother raster"), ("Samsung ML-2160", "splix", "QPDL"), ("Kyocera FS-1040", "kpsl", "KPSL"), ("Zijiang ZJ-58 (receipts)", "zj", "ESC/POS"),
]


def usb():
    """Plugging in: a queue within seconds, with the right driver, and a page that arrives in the printer's own language."""
    ident = dict(line.split("\t") for line in (HERE / "wanted.tsv").read_text().splitlines() if not line.startswith("#"))
    rows = []
    for n, (name, family, speaks) in enumerate(USB):
        printer = gadgets.Printer(ident[name], serial=f"DYN{n:04}").plug()
        address = f"serial=DYN{n:04}"
        found = wait(lambda: next(((q, a) for q, a in queues().items() if address in a["device-uri"][0]), None))
        took = time.time() - printer.plugged
        if not check(f"{name}: plugged in, and there is a queue", found, f"{took:.1f} s" if found else sh("journalctl -t printer-setup -n 5 --no-pager -o cat")[1]):
            printer.unplug(); continue
        queue, about = found
        line = sh(f"journalctl -t printer-setup --no-pager -o cat | grep 'queue {queue},' | tail -1")[1]
        check(f"{name}: the right driver", re.search(rf"\(({family}),", line), line)
        options = sh(["lpoptions", "-p", queue, "-l"])[1]; page = next((o for o in options.splitlines() if o.startswith("PageSize")), "")
        paper = "A4" if re.search(r"\*A4", page, re.I) else page[-60:]
        if "receipts" not in name:
            check(f"{name}: A4", paper == "A4", paper)
        note = shown(about["printer-info"][0] + " is ready", 15)
        check(f"{name}: a note says so", note, note or "")
        got = ""
        if speaks is not None:
            sh(["lp", "-d", queue, PAGE], "tester"); data = printer.got(90); got = language.language(data)
            check(f"{name}: a page arrives in its language, and is not empty", got and re.search(speaks, got) and len(data) > 3000, f"{got}, {len(data)} bytes")
            if n == 1:
                picture("note-ready")
            if got.startswith("ESC/P-R") and len(data) > 3000:                  # this language can be turned back into a picture
                image = language.picture(language.escpr(data)); far = same(image); check(f"{name}: it is the page", far < 12, f"{image.width} x {image.height}, {far:.1f} of 255 away")
                if n == 1:
                    image.resize((1240, 1754)).save(OUT / "printed-l3110.png")
        else:
            tell(f"{name}: no page was sent, its driver waits for answers that only the real printer gives")
        rows.append((name, queue, line.split('driver "')[-1].split('"')[0], f"{took:.1f} s", got, "F4" if "F4" in options or "215" in page else ""))
        if n == 1:
            again(printer, queue, address)
        printer.unplug()
        sh(["cancel", "-a", queue]); sh(["lpadmin", "-x", queue])
    (OUT / "usb.tsv").write_text("\n".join("\t".join(r) for r in rows) + "\n")


def again(printer, queue, address):
    """Pulled out and plugged in again; switched off while something waits."""
    before = len(queues()); printer.unplug(); time.sleep(2)
    sh(["lp", "-d", queue, PAGE], "tester"); time.sleep(12)
    state = queues()[queue]
    check("the printer is away: the page waits and the queue does not stop", state["queued-job-count"][0] == 1 and state["printer-state"][0] != 5, f"state {state['printer-state'][0]}, {state['printer-state-reasons']}")
    note = shown("does not answer", 5); tell(f"a note while it is away: {note}")
    sh("systemctl stop cups.path cups.socket cups.service; sleep 1; systemctl start cups.socket cups.path")
    check("the computer started again: what waits wakes the print service", wait(lambda: sh("systemctl is-active cups.service")[0] == 0, 15))
    printer.plug(); data = printer.got(90)
    check("the printer is back: the page is printed by itself", len(data) > 3000, f"{language.language(data)}, {len(data)} bytes, {time.time() - printer.plugged:.0f} s after it was plugged in")
    check("and it has still one queue", len([a for a in queues().values() if address in a["device-uri"][0]]) == 1 and len(queues()) == before)
    # A queue as the first dynOS made it, without dynos-raster in front of its driver.
    ppd = Path(f"/etc/cups/ppd/{queue}.ppd"); printer.unplug(); Path("/tmp/old.ppd").write_text(re.sub(r"^\*% driver: (.*)\n(.*)dynos-raster", r"\2\1", ppd.read_text(), flags=re.M)); sh(["lpadmin", "-p", queue, "-P", "/tmp/old.ppd"]); old = "dynos-raster" not in ppd.read_text()
    printer.plug(); check("a queue of an older dynOS is renewed when its printer is plugged in", old and wait(lambda: "dynos-raster" in ppd.read_text(), 30), "" if old else "the queue could not be made old")


def unknown():
    printer = gadgets.Printer("MFG:Nobody;MDL:Mystery 9;CMD:SECRET;CLS:PRINTER;", serial="NONE").plug()
    note = shown("cannot be used yet", 40)
    check("a printer without a driver: a note, and no queue", note and not any("NONE" in q["device-uri"][0] for q in queues().values()), note or "")
    printer.unplug()
    printer = gadgets.Printer("MFG:Nobody;MDL:Laser 9;CMD:PJL,PCL,POSTSCRIPT;CLS:PRINTER;", serial="PSPS").plug()
    found = wait(lambda: next((q for q, a in queues().items() if "PSPS" in a["device-uri"][0]), None))
    if check("a printer nobody knows that speaks PostScript is set up by its language", found):
        sh(["lp", "-d", found, PAGE], "tester"); got = language.language(printer.got(60)); check("and gets PostScript", got == "PostScript", got); sh(["lpadmin", "-x", found])
    printer.unplug()


def maker():
    """Software that a maker lets nobody else pass on. Nothing of a maker is got here: a stand-in with the layout of HP's file
    lies on a server in this machine, and makers.tsv points to it. What is proven is the way, not HP's file."""
    import gzip
    import hashlib
    import tarfile
    folder = Path("/tmp/maker"); inside = folder / "in"; inside.mkdir(parents=True)
    for name in ("lj-x86_64.so", "hbpl1-x86_64.so", "bb_marvell-x86_64.so", "license.txt"):
        (inside / name).write_text("a stand-in\n")
    (inside / "hp_laserjet_1020.fw.gz").write_bytes(gzip.compress(b"STAND-IN FIRMWARE " * 400))
    with tarfile.open(folder / "in.tar.gz", "w:gz") as tar:
        tar.add(inside, ".")
    version = sh("pacman -Q hplip")[1].split()[-1].rpartition("-")[0].split(":")[-1]; name = f"hplip-{version}-plugin.run"
    (folder / name).write_bytes(f'#!/bin/sh\nlabel="HPLIP {version} Plugin Self Extracting Archive"\necho RAN > /tmp/maker/ran\nfilesizes="1"\nexit\n'.encode() + (folder / "in.tar.gz").read_bytes())
    sh("openssl req -x509 -newkey rsa:2048 -nodes -keyout key.pem -out cert.pem -days 2 -subj /CN=localhost -addext subjectAltName=DNS:localhost -addext basicConstraints=critical,CA:TRUE && trust anchor cert.pem", cwd=folder)
    server = subprocess.Popen([sys.executable, "-c", "import http.server,ssl\ns=http.server.HTTPServer(('127.0.0.1',8443),http.server.SimpleHTTPRequestHandler)\nc=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);c.load_cert_chain('cert.pem','key.pem')\ns.socket=c.wrap_socket(s.socket,server_side=True);s.serve_forever()"], cwd=folder, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    table = Path("/usr/share/dynos-printing/makers.tsv"); real = table.read_text(); checksum = hashlib.sha256((folder / name).read_bytes()).hexdigest()
    ident = dict(line.split("\t") for line in (HERE / "wanted.tsv").read_text().splitlines() if not line.startswith("#"))["HP LaserJet 1020"]
    try:
        table.write_text(f"hp\tHP\t1\t{'0' * 64}\thttps://localhost:8443/{name}\n")
        printer = gadgets.Printer(ident, serial="FW1020").plug()
        note = shown("HP LaserJet 1020 needs software from HP", 40); check("HP LaserJet 1020: a note asks for HP's part", note, note or ""); picture("note-maker")
        check("and there is no queue that would not print", not any("FW1020" in q["device-uri"][0] for q in queues().values()))
        sh("systemctl start dynos-printer-get@hp-firmware-1020.service", "stranger"); time.sleep(3)
        check("a stranger may not get it", sh("systemctl show -P ExecMainStartTimestamp dynos-printer-get@hp-firmware-1020.service")[1] == "")
        code, text = sh("systemctl start dynos-printer-get@../../evil.service; systemctl start dynos-printer-get@evil.service; systemctl start sshd.service", "tester")
        code, _ = sh("systemctl start dynos-printer-get@hp-firmware-1020.service"); check("a file that is not the expected one is not taken", code != 0 and not Path("/usr/share/hplip/prnt/plugins/lj.so").exists())
        sh("systemctl reset-failed"); table.write_text(f"hp\tHP\t1\t{checksum}\thttps://localhost:8443/{name}\n")
        # The button of the note, pressed the way the desktop presses it.
        number = next((n for n in re.findall(r"^Notification (\d+): HP LaserJet 1020 needs", sh("makoctl list", "tester")[1], re.M)), "")
        code, text = sh(["makoctl", "invoke", "-n", number, "get:hp-firmware-1020"], "tester")
        found = wait(lambda: next((q for q, a in queues().items() if "FW1020" in a["device-uri"][0]), None), 90)
        check("\"Get It\" is pressed: the part comes, and the queue is there", found, found or sh("journalctl -u 'dynos-printer-get@*' -t printer-setup -n 12 --no-pager -o cat")[1])
        check("HP's file was opened, not run", not Path("/tmp/maker/ran").exists() and Path("/usr/share/hplip/prnt/plugins/lj.so").exists())
        check("it is a package that can be removed", "dynos-maker-hp" in sh("pacman -Qo /usr/share/hplip/prnt/plugins/lj-x86_64.so")[1])
        check("the printer got its firmware", b"STAND-IN FIRMWARE" in printer.got(30), f"{len(printer.data)} bytes")
        if found:
            printer.data = b""; sh(["lp", "-d", found, PAGE], "tester"); got = language.language(printer.got(60)); check("and then a page", "ZjStream" in got, got)
            printer.unplug(); off = wait(lambda: queues()[found]["printer-state"][0] == 5, 20); check("switched off: its queue waits", off)
            sh(["lp", "-d", found, PAGE], "tester"); time.sleep(3); printer.data = b""; printer.plug(); got = printer.got(90, 25); first, page = got.find(b"STAND-IN FIRMWARE"), got.find(b"JZJZ")
            check("a page that was sent meanwhile comes after the firmware, when the printer is on again", 0 <= first < page, f"firmware at byte {first}, page at byte {page}"); sh(["lpadmin", "-x", found])
        printer.unplug()
    finally:
        table.write_text(real); server.kill()


class Office:
    """A network with printers in it: a namespace with a wire to this computer, and an Avahi of its own."""

    def __init__(self):
        for line in ("ip netns add office", "ip link add home0 type veth peer name office0", "ip link set office0 netns office", "ip addr add 192.168.77.1/24 brd + dev home0", "ip link set home0 up",
                     "ip addr add fd77::1/64 dev home0 nodad", "ip netns exec office ip addr add 192.168.77.2/24 brd + dev office0", "ip netns exec office ip addr add fd77::2/64 dev office0 nodad", "ip netns exec office ip link set office0 up", "ip netns exec office ip link set lo up", "ip netns exec office ip route add default via 192.168.77.1"):
            code, text = sh(line); assert code == 0, (line, text)
        Path("/tmp/office.hosts").write_text("127.0.0.1 localhost\n::1 localhost\n192.168.77.2 office.local office\nfd77::2 office.local office\n")      # ippeveprinter wants an address of both kinds
        self.keep = subprocess.Popen(["ip", "netns", "exec", "office", "unshare", "-m", "-u", "--propagation", "private", "sh", "-c",
                                      "mount -t tmpfs none /run && mount --bind /tmp/office.hosts /etc/hosts && echo office > /proc/sys/kernel/hostname && mkdir -p /run/dbus /run/avahi-daemon /tmp/office && chown avahi /run/avahi-daemon && dbus-daemon --system --fork && avahi-daemon --no-drop-root -D; exec sleep infinity"])
        time.sleep(3); self.running = []

    def run(self, *command, **more):
        p = subprocess.Popen(["nsenter", "-t", str(self.keep.pid), "-m", "-u", "-n", *command], stdout=more.pop("log", subprocess.DEVNULL), stderr=subprocess.STDOUT, **more); self.running.append(p); return p

    def printer(self, name, port, *options):
        spool = Path(f"/tmp/office/{port}"); spool.mkdir(parents=True, exist_ok=True)
        log = open(OUT / f"ippeveprinter-{port}.txt", "w")
        return self.run("ippeveprinter", "-p", str(port), "-n", "office.local", "-d", str(spool), "-k", *options, name, log=log, env={"HOME": "/root", "PATH": "/usr/bin", "LANG": "C.UTF-8"})


def printed(port, seconds=60):
    """The newest page that a printer of the office printed, once it is complete."""
    folder = Path(f"/tmp/office/{port}"); seen = {}

    def ready():
        for path in sorted(folder.iterdir(), key=lambda p: p.stat().st_mtime, reverse=True):
            size = path.stat().st_size
            if size and seen.get(path) == size:
                return path
            seen[path] = size
        time.sleep(0.8)
    path = wait(ready, seconds)
    return path


def clean(port):
    for path in Path(f"/tmp/office/{port}").iterdir():
        path.unlink()


def network(office):
    """AirPrint, IPP Everywhere, Mopria: they are there, without a window, a password or a driver."""
    office.printer("Kantor Warna", 8001, "-2", "-s", "20,15", "-M", "Epson", "-m", "ET-4850", "-l", "Lantai 2", "-f", "image/urf,image/pwg-raster,image/jpeg,application/pdf", "-r", "_universal")
    office.printer("Brother HL-L2375DW series", 8002, "-2", "-s", "34", "-M", "Brother", "-m", "HL-L2375DW", "-f", "image/urf,image/pwg-raster", "-r", "_universal")
    begin = time.time()
    names = wait(lambda: {"Kantor_Warna", "Brother_HL_L2375DW_series"} <= set(queues()), 60)
    check("two printers came into the network, and have queues", names, f"{time.time() - begin:.1f} s: {', '.join(queues())}" if names else sh("cat /run/dynos-printers/network/list; journalctl -t printer-setup -n 12 --no-pager -o cat")[1])
    if not names:
        return
    about = queues()["Kantor_Warna"]; check("with the name it has", about["printer-info"][0] == "Kantor Warna", about["printer-info"][0])
    options = sh(["lpoptions", "-p", "Kantor_Warna", "-l"])[1]; (OUT / "options.txt").write_text(options)
    check("colour, both sides and paper are its own", all(re.search(p, options) for p in ("ColorModel.*RGB", "Duplex.*DuplexNoTumble", r"PageSize.*\*A4")), " / ".join(l for l in options.splitlines() if re.match("PageSize|Duplex|ColorModel", l))[:300])
    options = sh(["lpoptions", "-p", "Brother_HL_L2375DW_series", "-l"])[1]; check("the other one has no colour", "RGB" not in options)
    for queue, port, extra in (("Kantor_Warna", 8001, ["-o", "sides=two-sided-long-edge"]), ("Brother_HL_L2375DW_series", 8002, [])):
        clean(port); sh(["lp", "-d", queue, *extra, PAGE], "tester"); path = printed(port)
        if check(f"{queue}: a page arrives", path):
            data = path.read_bytes(); kind = language.language(data)
            if kind == "PDF":
                sh(["pdftoppm", "-r", "100", "-png", "-singlefile", str(path), "/tmp/got"]); from PIL import Image; image = Image.open("/tmp/got.png")
            elif kind == "JPEG":
                from PIL import Image; image = Image.open(path)
            else:
                image = language.picture(language.pages(data)[0])
            image.save(OUT / f"printed-{port}.png") if image.width < 1300 else image.resize((1240, 1754)).save(OUT / f"printed-{port}.png")
            if port == 8002:
                sh(["gs", "-q", "-dBATCH", "-dNOPAUSE", "-sDEVICE=pdfwrite", "-sColorConversionStrategy=Gray", "-dProcessColorModel=/DeviceGray", "-sOutputFile=/tmp/gray.pdf", PAGE])
            far = same(image, "/tmp/gray.pdf" if port == 8002 else PAGE); check(f"{queue}: it is the page", far < 12, f"{kind}, {image.width} x {image.height}, {far:.1f} of 255 away")
    folio = "/tmp/folio.pdf"; sh([sys.executable, str(HERE / "page.py"), folio, "215", "330"])
    clean(8001); sh(["lp", "-d", "Kantor_Warna", "-o", "media=Custom.215x330mm", folio], "tester"); path = printed(8001); check("a page of 215 x 330 mm (F4) is printed", path, path.name if path else "")


def trouble(office):
    """Paper that ran out: said in words, once, and the page is not lost."""
    script = Path("/tmp/office/empty.sh"); script.write_text("#!/bin/sh\nif [ ! -e /tmp/office/told ]; then touch /tmp/office/told; echo 'STATE: +media-empty-error' >&2; sleep 14; echo 'STATE: -media-empty-error' >&2; fi\ncat \"$1\" > /tmp/office/8003/out.pwg\n"); script.chmod(0o755)
    office.printer("Gudang", 8003, "-s", "10", "-M", "Kyocera", "-m", "ECOSYS", "-f", "image/urf,image/pwg-raster", "-r", "_universal", "-c", str(script))
    if check("a third printer", wait(lambda: "Gudang" in queues(), 60)):
        shown("Gudang is", 2); sh(["lp", "-d", "Gudang", PAGE], "tester"); note = shown("Paper is empty", 40)
        check("the paper is empty: a note says so in words", note, note or sh("journalctl -u cups -n 20 --no-pager -o cat")[1]); picture("note-paper")
        check("paper is put in: the page is printed", wait(lambda: Path("/tmp/office/8003/out.pwg").exists() and Path("/tmp/office/8003/out.pwg").stat().st_size, 60))
        check("it was said once", sum("Paper is empty" in n for n in notes()) == 1)


def older(office):
    """A printer in the network without AirPrint: found, and added with one command (the button in Settings)."""
    listener = "import socket\ns=socket.create_server(('',9100))\nwhile 1:\n c,_=s.accept();f=open('/tmp/office/9100.bin','ab')\n while 1:\n  d=c.recv(65536)\n  if not d:break\n  f.write(d);f.flush()"
    office.run(sys.executable, "-c", listener)
    office.run("avahi-publish", "-s", "LaserJet gudang", "_pdl-datastream._tcp", "9100", "txtvers=1", "ty=HP LaserJet 4200", "usb_MFG=Hewlett-Packard", "usb_MDL=hp LaserJet 4200", "usb_CMD=PJL,MLC,PCL,POSTSCRIPT,PCLXL", "product=(HP LaserJet 4200)")
    found = wait(lambda: "LaserJet gudang" in Path("/run/dynos-printers/network/list").read_text(), 40); time.sleep(2)
    check("an older printer in the network is seen, and not added unasked", found and not any("9100" in q["device-uri"][0] for q in queues().values()))
    code, text = sh("dynos-printers near --json", "tester", 90); near = json.loads(text) if code == 0 and text.startswith("[") else []
    one = next((p for p in near if p["name"] == "LaserJet gudang"), None); check("it is offered with a driver", one and one["driver"], json.dumps(one) if one else text[-200:])
    if one:
        code, text = sh(["dynos-printers", "add", one["uri"]], "tester", 120); check("added by the person at the computer, without a password", code == 0, text)
        sh(["lp", "-d", "LaserJet_gudang", PAGE], "tester"); time.sleep(12); data = Path("/tmp/office/9100.bin").read_bytes() if Path("/tmp/office/9100.bin").exists() else b""
        check("and it prints", language.language(data), f"{language.language(data)}, {len(data)} bytes")
    # One that says nothing by itself and only answers when everybody is asked (SNMP), at an address of its own.
    sh("ip netns exec office ip addr add 192.168.77.3/24 dev office0"); sh(["cp", str(HERE / "jetdirect.py"), "/tmp/office/"])
    office.run(sys.executable, "/tmp/office/jetdirect.py", "192.168.77.3", "MFG:Hewlett-Packard;CMD:PJL,PCLXL,PCL,POSTSCRIPT;MDL:hp LaserJet 2300 series;CLS:PRINTER;"); time.sleep(1)
    code, text = sh("dynos-printers near --json", "tester", 90); near = json.loads(text) if code == 0 and text.startswith("[") else []
    one = next((p for p in near if "192.168.77.3" in p["uri"]), None); check("a silent one is found by asking all (SNMP)", one and one["driver"], json.dumps(one) if one else text[-300:])
    if one:
        Path("/tmp/office/9100.bin").unlink(missing_ok=True); before = set(queues()); code, text = sh(["dynos-printers", "add", one["uri"]], "tester", 120); new = set(queues()) - before
        if check("it is added the same way", code == 0 and len(new) == 1, text or str(new)):
            sh(["lp", "-d", *new, PAGE], "tester"); time.sleep(12); data = Path("/tmp/office/9100.bin").read_bytes() if Path("/tmp/office/9100.bin").exists() else b""
            check("and prints", language.language(data), f"{language.language(data)}, {len(data)} bytes")


def scanner(office):
    """The glass of the same devices: found by itself, and a page comes from it. No port is opened and nothing runs for it."""
    from PIL import Image
    sh(["pdftoppm", "-r", "300", "-jpeg", "-singlefile", PAGE, "/tmp/office/glass"])
    sh(["cp", str(HERE / "scanner.py"), "/tmp/office/"]); office.run(sys.executable, "/tmp/office/scanner.py", "8090", "/tmp/office/glass.jpg")      # it has a /run of its own
    office.run("avahi-publish", "-s", "Kantor Warna", "_uscan._tcp", "8090", "txtvers=1", "rs=eSCL", "ty=Epson ET-4850", "pdl=image/jpeg", "cs=color", "is=platen", "duplex=F", "UUID=0b6fd1a4-1111-4222-8333-944455566677")
    time.sleep(3); found = wait(lambda: next((l for l in sh("scanimage -L", "tester", 60)[1].splitlines() if "airscan" in l), None), 60)
    listed = [l for l in sh("scanimage -L", "tester", 60)[1].splitlines() if "192.168.77.2" in l or "Kantor" in l or "fe80" in l]; check("and it is listed once", len(listed) == 1, " / ".join(listed))
    if check("a scanner in the network is found by itself", found, found or sh("scanimage -L", "tester", 60)[1][-300:]):
        device = re.search(r"`([^']+)'", found).group(1)
        code, text = sh(["scanimage", "-d", device, "--format=png", "-o", "/tmp/scan.png"], "tester", 90)
        good = code == 0 and Path("/tmp/scan.png").exists()
        if check("a page comes from its glass", good, text[-200:] if not good else ""):
            image = Image.open("/tmp/scan.png"); far = same(image); check("it is the page", far < 12, f"{image.width} x {image.height}, {far:.1f} of 255 away")


def cable_ipp():
    """A modern printer on USB: ipp-usb runs while it is plugged in, one queue, no driver."""
    spool = Path("/tmp/usbipp"); spool.mkdir(exist_ok=True)
    behind = subprocess.Popen(["ippeveprinter", "-p", "8010", "-n", "localhost", "-r", "off", "-2", "-s", "20,15", "-M", "HP", "-m", "DeskJet 4155", "-f", "image/urf,image/pwg-raster,image/jpeg", "-d", str(spool), "-k", "DeskJet 4155"], stdout=open(OUT / "ippeveprinter-usb.txt", "w"), stderr=subprocess.STDOUT)
    time.sleep(2); printer = gadgets.Printer("MFG:HP;MDL:DeskJet 4155;CMD:PCL3GUI,PJL,URF,PWG,PCLM;CLS:PRINTER;", serial="IPPUSB1", ipp=8010).plug()
    check("ipp-usb starts when it is plugged in", wait(lambda: sh("systemctl is-active ipp-usb")[0] == 0, 20))
    found = wait(lambda: next(((n, q) for n, q in queues().items() if "DeskJet" in n and "4155" in n), None), 60); time.sleep(30)
    all_ = [n for n in queues() if "4155" in n]
    if check("it has one queue, by IPP", found and len(all_) == 1 and found[1]["device-uri"][0].startswith("dnssd"), f"{all_} {found and found[1]['device-uri']}" if found else sh("cat /run/dynos-printers/network/list; journalctl -u ipp-usb -t printer-setup -n 25 --no-pager -o cat; tail -30 /var/log/ipp-usb/main.log")[1][-1500:]):
        sh(["lp", "-d", found[0], PAGE], "tester"); done = wait(lambda: [p for p in spool.iterdir() if p.stat().st_size > 1000], 60); time.sleep(3)
        if check("a page goes through the cable", done):
            data = done[0].read_bytes(); kind = language.language(data); got = language.pages(data)
            if got:
                image = language.picture(got[0]); image.resize((1240, 1754)).save(OUT / "printed-usb-ipp.png"); far = same(image); check("it is the page", far < 12, f"{kind}, {far:.1f} of 255 away")
    printer.unplug(); check("ipp-usb ends when it is pulled out", wait(lambda: sh("systemctl is-active ipp-usb")[0] != 0, 30)); behind.kill()


def rights():
    """Whoever sits here may; whoever does not, may not."""
    for user, may in (("tester", True), ("guest", True), ("stranger", False)):
        code, text = sh(["lpadmin", "-p", "Kantor_Warna", "-D", "Kantor Warna"], user, 20, stdin=subprocess.DEVNULL); check(f"{user} {'may' if may else 'may not'} change a printer", (code == 0) == may, text[:120])
        sh(["cupsdisable", "Kantor_Warna"], user, 20, stdin=subprocess.DEVNULL); stopped = queues()["Kantor_Warna"]["printer-state"][0] == 5; check(f"{user} {'may' if may else 'may not'} pause it", stopped == may); sh(["cupsenable", "Kantor_Warna"])
    sh(["cupsdisable", "Kantor_Warna"]); sh(["lp", "-d", "Kantor_Warna", PAGE], "guest"); time.sleep(1); check("one cancels their own page", sh(["cancel", "-a", "Kantor_Warna"], "guest")[0] == 0 and queues()["Kantor_Warna"]["queued-job-count"][0] == 0); sh(["cupsenable", "Kantor_Warna"])

    def put(user):
        program = "import sys;sys.path.insert(0,'/usr/lib/dynos-printing');import printers;c=printers.Local();c.request('PUT','/admin/conf/cupsd.conf','x',{'Authorization':'PeerCred %s'});print(c.getresponse().status)" % user
        return sh([sys.executable, "-c", program], user)[1]
    answers = put("tester"), put("stranger"); check("nobody rewrites the service's configuration over the socket", all(a.isdigit() and int(a) >= 400 for a in answers), str(answers))
    code, _ = sh("ip netns exec office timeout 5 python3 -c \"import socket;socket.create_connection(('192.168.77.1',631),3)\""); check("from the network nothing answers", code != 0)


def desktop():
    """The session of the person at the computer, without a screen."""
    Path("/tmp/sway.conf").write_text("output HEADLESS-1 resolution 1440x900\ndefault_border none\nexec mako --default-timeout 0 --font 'Inter 12' --width 420 --max-history 200\noutput * bg #26415e solid_color\nexec dbus-update-activation-environment --systemd WAYLAND_DISPLAY XDG_CURRENT_DESKTOP\n")
    person = pwd.getpwnam("tester"); wait(lambda: Path(f"/run/user/{person.pw_uid}/bus").exists(), 60)
    env = {"HOME": person.pw_dir, "USER": "tester", "PATH": "/usr/bin", "LANG": "C.UTF-8", "XDG_RUNTIME_DIR": f"/run/user/{person.pw_uid}", "DBUS_SESSION_BUS_ADDRESS": f"unix:path=/run/user/{person.pw_uid}/bus",
           "WLR_BACKENDS": "headless", "WLR_LIBINPUT_NO_DEVICES": "1", "WLR_RENDERER": "pixman", "XDG_CURRENT_DESKTOP": "sway"}
    subprocess.Popen(["sway", "-c", "/tmp/sway.conf"], user="tester", group=person.pw_gid, extra_groups=os.getgrouplist("tester", person.pw_gid), env=env, stdout=open("/tmp/sway.log", "w"), stderr=subprocess.STDOUT, start_new_session=True)
    ready = wait(lambda: sh("makoctl list", "tester")[0] == 0, 30); check("(the test's own desktop runs)", ready, "" if ready else Path("/tmp/sway.log").read_text()[-400:])


GTK = """
import gi, sys; gi.require_version('Gtk', '%s'); from gi.repository import Gtk, GLib
names = []
def show(*_):
    o = Gtk.PrintOperation(); o.set_n_pages(1); o.connect('draw-page', lambda op, c, n: (c.get_cairo_context().rectangle(50, 50, 300, 300), c.get_cairo_context().fill()))
    o.set_job_name('from GTK')
    if sys.argv[1] == 'print':
        s = Gtk.PrintSettings(); s.set_printer('Kantor_Warna'); o.set_print_settings(s); print(o.run(Gtk.PrintOperationAction.PRINT, w)); GLib.timeout_add(4000, app.quit)
    else:
        o.run(Gtk.PrintOperationAction.PRINT_DIALOG, w)
def start(a):
    global w; w = Gtk.ApplicationWindow(application=a, title='A page'); w.set_default_size(900, 700); (w.show_all if hasattr(w, 'show_all') else w.present)(); GLib.timeout_add(700, show)
app = Gtk.Application(application_id='id.dynos.test'); app.connect('activate', start); app.run([])
"""
QT = """
import sys; from PySide6.QtWidgets import QApplication, QTextEdit; from PySide6.QtPrintSupport import QPrinter, QPrintDialog, QPrinterInfo
app = QApplication(sys.argv); t = QTextEdit('dynOS prints this from Qt'); t.resize(900, 700); t.show(); p = QPrinter()
print(QPrinterInfo.availablePrinterNames(), p.printerName(), p.pageLayout().pageSize().name())
if sys.argv[1] == 'print': p.setPrinterName('Kantor_Warna'); t.print_(p)
else: d = QPrintDialog(p, t); d.exec()
"""


def apps():
    """What a person sees: the dialogs of the toolkits and of three large apps, and pages that these apps print."""
    sh(["lpadmin", "-d", "Kantor_Warna"]); Path("/tmp/gtk.py").write_text(GTK % "3.0"); Path("/tmp/gtk4.py").write_text(GTK % "4.0"); Path("/tmp/qt.py").write_text(QT)
    Path("/tmp/a.html").write_text("<title>A page</title><body style='font:20px sans-serif'><h1>dynOS prints this page</h1><p>From a browser.</p>"); Path("/tmp/b.html").write_text(Path("/tmp/a.html").read_text() + "<script>setTimeout(print, 1500)</script>"); Path("/tmp/a.txt").write_text("dynOS prints this page\nfrom LibreOffice\n")
    for path in ("/tmp/gtk.py", "/tmp/gtk4.py", "/tmp/qt.py", "/tmp/a.html", "/tmp/b.html", "/tmp/a.txt"):
        os.chmod(path, 0o644)
    profile = Path("/home/tester/fox"); profile.mkdir(exist_ok=True); (profile / "user.js").write_text('user_pref("browser.aboutwelcome.enabled",false);user_pref("datareporting.policy.dataSubmissionEnabled",false);user_pref("browser.shell.checkDefaultBrowser",false);user_pref("termsofuse.bypassNotification",true);user_pref("browser.preonboarding.enabled",false);\n'); sh("chown -R tester: /home/tester/fox")
    chromium = "chromium --ozone-platform=wayland --no-first-run --password-store=basic --disable-gpu --user-data-dir=/home/tester/chrome%s %s file:///tmp/b.html"

    def look(name, command, key=None, seconds=6, after=6):
        p = subprocess.Popen(["runuser", "-u", "tester", "--", "env", "XDG_RUNTIME_DIR=/run/user/1000", "WAYLAND_DISPLAY=wayland-1", "DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/1000/bus", "GDK_BACKEND=wayland", "QT_QPA_PLATFORM=wayland", "MOZ_ENABLE_WAYLAND=1", "HOME=/home/tester", "sh", "-c", command], stdout=open(OUT / f"app-{name}.txt", "w"), stderr=subprocess.STDOUT, start_new_session=True)
        time.sleep(seconds)
        if key:
            sh(key, "tester"); time.sleep(after)
        picture(name); return p

    def close(p):
        try:
            os.killpg(p.pid, 9)
        except OSError:
            pass
        sh("pkill -9 -u tester 'firefox|chromium|soffice|python'"); time.sleep(1)
    sh("makoctl dismiss -a", "tester")
    control = "wtype -M ctrl -k p -m ctrl"
    for name, command, key, before, after in (("dialog-gtk3", "python -u /tmp/gtk.py dialog", None, 7, 0), ("dialog-gtk4", "GSK_RENDERER=cairo python -u /tmp/gtk4.py dialog", None, 14, 0), ("dialog-qt6", "python -u /tmp/qt.py dialog", None, 6, 0),
                                              ("dialog-firefox", "firefox --no-remote --profile /home/tester/fox file:///tmp/b.html", None, 28, 0), ("dialog-chromium", chromium % ("", ""), None, 20, 0),
                                              ("dialog-libreoffice", "soffice --norestore --nologo /tmp/a.txt", control, 22, 8), ("scatter", "simple-scan", None, 10, 0)):
        close(look(name, command, key, before, after))
    names = (OUT / "app-dialog-qt6.txt").read_text(); check("Qt 6 knows both printers, the default and A4", "Kantor_Warna" in names and "Brother_HL_L2375DW_series" in names and "A4" in names, names.splitlines()[-1] if names else "")
    for name, do in (("GTK 3", lambda: close(look("x", "python -u /tmp/gtk.py print", None, 6))), ("GTK 4", lambda: close(look("x", "GSK_RENDERER=cairo python -u /tmp/gtk4.py dialog", "wtype -k Return", 10, 6))), ("Qt 6", lambda: close(look("x", "python -u /tmp/qt.py print", None, 5))),
                     ("LibreOffice", lambda: sh("soffice --headless --norestore -p /tmp/a.txt", "tester", 90)), ("Chromium", lambda: close(look("x", chromium % ("2", "--kiosk-printing"), None, 20, 0))),
                     ("Firefox", lambda: ((profile / "user.js").open("a").write('user_pref("print.always_print_silent",true);\n'), close(look("x", "firefox --no-remote --profile /home/tester/fox file:///tmp/b.html", None, 25, 0)))),
                     ("dynos-printers print (what Vault calls), a text,", lambda: sh(["dynos-printers", "print", "/tmp/a.txt"], "tester")),
                     ("the same with a WebP picture", lambda: sh("magick -size 600x400 gradient:red-blue /tmp/a.webp; dynos-printers print /tmp/a.webp", "tester")),
                     ("the same with a page of HTML", lambda: sh(["dynos-printers", "print", "/tmp/a.html"], "tester", 90))):
        clean(8001); do(); path = printed(8001, 40); check(f"{name} prints on the printer in the network", path, f"{path.name}, {language.language(path.read_bytes())}" if path else "")
    for path in OUT.glob("x.png"):
        path.unlink()


def quiet(office):
    """A printer that left the network loses its queue, if nobody used it. A minute after the last page the print service is gone."""
    guest = office.printer("Lewat", 8004, "-s", "10", "-M", "Canon", "-m", "TS5370", "-f", "image/urf,image/pwg-raster", "-r", "_universal"); made = wait(lambda: "Lewat" in queues(), 60)
    guest.terminate(); state = Path("/var/lib/dynos-printers/network.json")
    away = wait(lambda: "away" in json.loads(state.read_text()).get("Lewat", {}), 60); check("a printer comes, and leaves again: it is noticed, and its queue is kept for ten minutes", made and away and "Lewat" in queues())
    mine = json.loads(state.read_text()); mine.setdefault("Lewat", {})["away"] = 1; state.write_text(json.dumps(mine)); sh("systemctl start dynos-printer-network")
    check("then it is removed, because nobody used it", "Lewat" not in queues() and "Kantor_Warna" in queues()); sh("systemctl stop dynos-printer-network")
    sh(["cancel", "-a"]); begin = time.time(); done = wait(lambda: sh("systemctl is-active cups.service")[0] != 0, 100)
    check("after the last page the print service ends by itself", done, f"after {time.time() - begin:.0f} s" if done else sh("systemctl status cups --no-pager | head -20")[1][-600:])
    check("and prints when it is wanted again", "Kantor_Warna" in sh("lpstat -e", "tester")[1])


def sleep():
    """Told on the serial line: the folder with the results is a device too, and does not come back after sleep. The computer sleeps: everything is halted and woken again, by the kernel's own test of sleep. Last, because a virtual machine may not wake up."""
    global result
    result = sys.stdout = open("/dev/ttyS0", "w", buffering=1); print(); test = Path("/sys/power/pm_test")
    if not test.exists():
        return tell("sleep could not be tried: this kernel has no test of it")
    ident = dict(line.split("\t") for line in (HERE / "wanted.tsv").read_text().splitlines() if not line.startswith("#"))["Epson L3110"]
    printer = gadgets.Printer(ident, serial="SLEEP1").plug(); queue = wait(lambda: next((q for q, a in queues().items() if "SLEEP1" in a["device-uri"][0]), None))
    test.write_text("devices"); code, text = sh("echo freeze > /sys/power/state", seconds=60); test.write_text("none")
    if code:
        return tell("sleep could not be tried here: " + text[-160:])
    printer.data = b""; sh(["lp", "-d", queue, PAGE], "tester"); data = printer.got(60)
    check("the computer slept and woke: the printer on USB prints", len(data) > 3000, f"{len(data)} bytes")
    clean(8001); sent = sh(["lp", "-d", "Kantor_Warna", PAGE], "tester"); path = printed(8001, 90); check("and the one in the network", path, path.name if path else str(sent) + sh("lpstat -p Kantor_Warna -o; ip -br addr; avahi-browse -rtp _ipps._tcp; journalctl -u cups -u avahi-daemon -n 25 --no-pager -o cat")[1][-2500:])


def main():
    subprocess.run([sys.executable, str(HERE / "page.py"), PAGE], check=True); os.chmod(PAGE, 0o644)
    NOTES.is_dir() or tell("no folder for notes")
    only = set(sys.argv[1:]); office = None
    for part in (idle, desktop, gadgets.ready, usb, unknown, maker, "office", network, trouble, older, scanner, cable_ipp, rights, apps, quiet):
        if only and getattr(part, "__name__", part) not in only | {"desktop", "ready"}:
            continue
        begin = time.time()
        try:
            if part == "office":
                office = Office(); Path("/tmp/office").mkdir(exist_ok=True); continue
            part(office) if part in (network, trouble, older, scanner, quiet) else part()
        except Exception:                                    # one part that breaks must not hide the others
            check(f"the part \"{getattr(part, '__name__', part)}\" of the test ran to its end", False, traceback.format_exc()[-700:].replace("\n", " | "))
        print(f"== {getattr(part, '__name__', part)}: {time.time() - begin:.0f} s", flush=True)
    sh(f"cp /run/dynos-printers/network/list {OUT}/network.txt; cp /tmp/sway.log {OUT}/; cp -r /var/log/ipp-usb {OUT}/")
    sh(f"journalctl -b --no-pager > {OUT}/journal.txt"); print("DONE", file=result)
    if not only:
        try:
            sleep()
        except Exception:
            check("the test of sleep ran to its end", False, traceback.format_exc()[-400:].replace("\n", " | "))


main()
