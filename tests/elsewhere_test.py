#!/usr/bin/env python3
"""Apps from elsewhere, as far as they can be tried without them: made-up files of Windows, entries, downloads.   usage: elsewhere_test.py"""
import hashlib, http.server, json, os, plistlib, shutil, struct, subprocess, sys, tempfile, threading, zipfile
from pathlib import Path

box = tempfile.TemporaryDirectory(); home = Path(box.name)
os.environ.update(HOME=str(home), XDG_DATA_HOME=str(home / "data"), XDG_STATE_HOME=str(home / "state"), XDG_CACHE_HOME=str(home / "cache"))
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "profile/airootfs/usr/local/lib/dynos/elsewhere")); sys.dont_write_bytecode = True
import android, desk, mac, pe, restart, windows
failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)


def exe(version, needs=("KERNEL32.dll",), machine=0x8664, managed=False, screen=2, picture=b"\x89PNGface"):
    """A Windows app with nothing in it but what is read: one part of the file, at the address 0x1000."""
    at, body = 0x1000, bytearray(20 * (len(needs) + 1))
    for i, n in enumerate(needs):
        struct.pack_into("<IIIII", body, 20 * i, 1, 0, 0, at + len(body), 1); body += n.encode() + b"\0"
    body += b"\0" * (-len(body) % 4); base = len(body)
    text = "".join(f"\1{k}\0\0{v}\0" for k, v in version.items()).encode("utf-16-le")
    leaves = [(3, picture), (14, struct.pack("<HHHBBBBHHIH", 0, 1, 1, 0, 0, 0, 0, 1, 32, len(picture), 1)), (16, text)]
    tree = bytearray(struct.pack("<IIHHHH", 0, 0, 0, 0, 0, len(leaves))); start = 16 + 8 * len(leaves); data = start + 64 * len(leaves); blob = b""
    for i, (kind, value) in enumerate(leaves): tree += struct.pack("<II", kind, 0x80000000 | (start + 64 * i))
    for i, (kind, value) in enumerate(leaves):
        here = start + 64 * i; one = struct.pack("<IIHHHH", 0, 0, 0, 0, 0, 1)
        tree += one + struct.pack("<II", 1, 0x80000000 | (here + 24)) + one + struct.pack("<II", 1033, here + 48) + struct.pack("<IIII", at + base + data + len(blob), len(value), 0, 0)
        blob += value + b"\0" * (-len(value) % 4)
    body += tree + blob
    folders = [(0, 0)] * 16; folders[1] = (at, 20); folders[2] = (at + base, len(tree) + len(blob)); folders[14] = (at, 72) if managed else (0, 0)
    top = bytearray(112); struct.pack_into("<H", top, 0, 0x20B); struct.pack_into("<H", top, 68, screen); top += b"".join(struct.pack("<II", *f) for f in folders)
    head = b"MZ" + b"\0" * 58 + struct.pack("<I", 64) + b"PE\0\0" + struct.pack("<HHIIIHH", machine, 1, 0, 0, 0, len(top), 0) + top + b".text\0\0\0" + struct.pack("<IIII", len(body), at, len(body), 512) + b"\0" * 16
    return head + b"\0" * (512 - len(head)) + body


def lnk(target, arguments="", end=""):
    info = target.encode() + b"\0"; info = struct.pack("<IIIIIII", 28 + len(info), 28, 1, 0, 28, 0, 0) + info
    return b"L\0\0\0" + b"\0" * 16 + struct.pack("<I", 2 | 32 | 128) + b"\0" * 52 + info + struct.pack("<H", len(arguments + end)) + (arguments + end).encode("utf-16-le") + b"\0" * 4


def file(name, data):
    p = home / name; p.parent.mkdir(parents=True, exist_ok=True); p.write_bytes(data); return p


# Windows files
e = pe.Exe(file("a/Calc64.exe", exe({"FileDescription": "Great Calculator (x64)", "ProductName": "Great", "ProductVersion": "1.2"}, ("KERNEL32.dll", "MFC140u.dll"))))
ok("an app says its name, its processor and what it needs", (e.name, e.machine, e.needs, e.installs, e.managed, e.screen) == ("Great Calculator", "x64", {"kernel32.dll", "mfc140u.dll"}, False, False, True), vars(e))
ok("its picture is found", e.icon() == b"\x89PNGface", e.icon())
e = pe.Exe(file("a/small.exe", exe({}, managed=True, machine=0x14C, screen=3, picture=b"bitmap")))
ok("without a name the file gives it", (e.name, e.machine, e.managed, e.screen) == ("small", "x86", True, False), vars(e)); ok("an old picture becomes a file of its own", e.icon()[:6] == struct.pack("<HHH", 0, 1, 1) and e.icon()[22:] == b"bitmap", e.icon())
ok("an installer is one", pe.Exe(file("a/x.exe", exe({"FileDescription": "Great Setup"}))).installs)
for n, data in (("text", b"hello"), ("cut", exe({"ProductName": "x"})[:700]), ("empty", b""), ("dos", b"MZ" + b"\0" * 90)): pe.Exe(file(f"a/{n}.exe", data)).icon()
ok("broken files do no harm", pe.Exe(home / "a/text.exe").machine == "" and pe.Exe(home / "a/dos.exe").machine == "dos")
ok("a shortcut says where it leads", pe.shortcut(file("a/b.lnk", lnk("C:\\Program Files\\Great\\calc.exe", "-n 1")))[:2] == ("C:\\Program Files\\Great\\calc.exe", "-n 1"), pe.shortcut(home / "a/b.lnk"))
ok("the end that Wine counts as a letter is none", pe.shortcut(file("a/c.lnk", lnk("C:\\calc.exe", "", "\0")))[1] == "" and pe.shortcut(file("a/c.lnk", lnk("C:\\calc.exe", "-n 1", "\0")))[1] == "-n 1", pe.shortcut(home / "a/c.lnk"))

# The place of the Windows apps
c = windows.C; (windows.PLACE / "dosdevices").mkdir(parents=True); c.mkdir(); (windows.PLACE / "dosdevices/c:").symlink_to("../drive_c"); (windows.PLACE / "dosdevices/z:").symlink_to("/")
app = file("data/dynos/windows/drive_c/Program Files/Great/Calc.exe", exe({"FileDescription": "Great Calculator"}))
ok("a path of Windows is found, whatever its case", os.path.samefile(windows.inside("c:\\PROGRAM files\\great\\calc.EXE"), app) and windows.inside("C:\\nothing") is None and windows.inside("notes") is None)
ok("and the way back", windows.outside(app) == "C:\\Program Files\\Great\\Calc.exe" and windows.outside(home / "a/b.lnk").startswith("Z:\\"), windows.outside(app))
reg = windows.PLACE / "user.reg"; reg.write_text('WINE REGISTRY Version 2\n\n[Control Panel\\\\Desktop] 1700000000\n#time=1d\n"FontSmoothing"="0"\n"Old"="x"\n\n[Software\\\\Wine] 17\n"Path"="C:\\\\a"\n')
windows.write("user.reg", {"Control Panel\\Desktop": {"FontSmoothing": "2", "LogPixels": 192, "Old": None}, "Software\\New\\Key": {"A \"b\"": "C:\\x"}}); text = reg.read_text()
ok("the registry takes what is new and keeps the rest", '"FontSmoothing"="2"\n"LogPixels"=dword:000000c0\n\n[Software\\\\Wine] 17\n"Path"="C:\\\\a"\n\n[Software\\\\New\\\\Key]\n"A \\"b\\""="C:\\\\x"\n' in text and '"Old"' not in text, text)
windows.write("user.reg", {"Control Panel\\Desktop": {"FontSmoothing": "2", "LogPixels": 192}}); ok("a second time changes nothing", reg.read_text() == text, reg.read_text())
ok("and is read back", windows.read("user.reg", "software\\new") == {"Software\\New\\Key": {'A "b"': "C:\\x"}}, windows.read("user.reg", "software"))
menu = "data/dynos/windows/drive_c/ProgramData/Microsoft/Windows/Start Menu/Programs/Great/"
file(menu + "Great Calculator.lnk", lnk("C:\\Program Files\\Great\\Calc.exe")); file(menu + "Uninstall Great.lnk", lnk("C:\\Program Files\\Great\\Calc.exe")); file(menu + "Manual.lnk", lnk("C:\\gone.exe"))
ok("what an installer put into the Start menu is in Horizon, and only the app", windows.scan() == ["Great Calculator"] and list(desk.entries()) == ["dynos-windows-great-calculator"], desk.entries())
text = (desk.ENTRIES / "dynos-windows-great-calculator.desktop").read_text()
ok("with its window, and a way out", "StartupWMClass=calc.exe\n" in text and "Exec=dynos-app run dynos-windows-great-calculator %F\n" in text and "Exec=dynos-app remove dynos-windows-great-calculator\n" in text, text)
parts, asleep = windows.PARTS, windows.awake; windows.PARTS = home / "parts"; (c / "windows/system32").mkdir(parents=True); (c / "windows/syswow64").mkdir()
file("parts/menus/x64/dynos-run.exe", b"new"); file("parts/dxvk/x64/d3d11.dll", b"new"); ours, theirs = (file(f"data/dynos/windows/drive_c/windows/system32/{n}", b"old") for n in ("dynos-run.exe", "d3d11.dll")); held = ours.open("rb")
windows.awake = lambda: True; windows.suit(); ok("our newer parts come while an app runs, and it keeps those it has open", (ours.read_bytes(), theirs.read_bytes(), held.read()) == (b"new", b"old", b"old"), (ours.read_bytes(), theirs.read_bytes()))
windows.awake = lambda: False; windows.suit(); ok("the rest comes when none runs", theirs.read_bytes() == b"new"); windows.PARTS, windows.awake = parts, asleep
desk.remember("windows", {**desk.remember("windows"), "set": 1}); command = windows.open_file(file(menu + "Great Calculator.lnk", lnk("C:\\Program Files\\Great\\Calc.exe", "", "\0")))[0]
ok("a shortcut made by Wine opens its app", command[-1] == "C:\\Program Files\\Great\\Calc.exe" and not any("\0" in word for word in command), command)
said, notify = [], desk.notify; desk.notify = lambda title, *_: said.append(title); desk.leave("dynos-windows-great-calculator"); windows.new(); windows.new(); desk.notify = notify
ok("a new app is said once, though the Start menu and the end of its installer both ask", said == ["Great Calculator"], said)
ok("a second look finds nothing new", windows.scan() == []); app.unlink(); (home / menu / "Great Calculator.lnk").unlink(); windows.scan(); ok("what is gone leaves", not desk.entries(), desk.entries())

# Mac apps
def bundle(name, program=b"\xcf\xfa\xed\xfe" + struct.pack("<I", 0x01000007), **facts):
    file(f"{name}/Contents/Info.plist", plistlib.dumps({"CFBundleExecutable": "run", **facts})); file(f"{name}/Contents/MacOS/run", program); return home / name
def png(w, words=b""): return b"\x89PNG\r\n\x1a\n" + struct.pack(">I4sII", 13, b"IHDR", w, w) + words
def part(kind, data): return kind + struct.pack(">I", len(data) + 8) + data
one = bundle("m/Great.app", CFBundleName="Great", CFBundleIdentifier="org.example.great", CFBundleIconFile="face", LSApplicationCategoryType="public.app-category.graphics-design")
file("m/Great.app/Contents/Resources/face.icns", b"icns\0\0\0\0" + part(b"ic07", png(128)) + part(b"ic10", png(1024)) + part(b"ic08", png(256, b"this")) + part(b"it32", b"old"))
b = mac.Bundle(one); ok("a Mac app says its name and its processor", (b.name, b.id, b.processors) == ("Great", "org.example.great", ["x86_64"]), (b.name, b.id, b.processors))
ok("its picture is the one of 256 dots", b.icon() == png(256, b"this"), b.icon()[:30])
two = b"\xca\xfe\xba\xbe" + struct.pack(">I", 2) + b"".join(struct.pack(">IIIII", k, 0, 0, 0, 0) for k in (0x01000007, 0x0100000C))
ok("an app for both processors, and one for Apple's only", mac.Bundle(bundle("m/Both.app", two)).processors == ["x86_64", "arm64"] and mac.Bundle(bundle("m/Arm.app", b"\xcf\xfa\xed\xfe" + struct.pack("<I", 0x0100000C))).processors == ["arm64"])
try: mac.open_file(home / "m/Arm.app"); ok("an app for Apple's processors only is refused in a sentence", False)
except desk.Problem as e: ok("an app for Apple's processors only is refused in a sentence", "Intel" in str(e), e)
mac.enter(b); text = (desk.ENTRIES / "dynos-mac-org-example-great.desktop").read_text(); ok("it has its place, with its window", "StartupWMClass=run\n" in text and "Categories=Graphics;\n" in text and f"X-dynOS-File={one}\n" in text, text); desk.leave("dynos-mac-org-example-great")
tools = home / "bin"; tools.mkdir(); os.environ["PATH"] = f"{tools}:{os.environ['PATH']}"
def tool(name, text): (tools / name).write_text("#!/bin/sh\n" + text); (tools / name).chmod(0o755)
tool("update-desktop-database", "")
bundle("image/Great 2.0/Great.app", CFBundleName="Great"); bundle("image/Great 2.0/Great.app/Contents/Helper.app"); file("image/Great 2.0/Read me.txt", b"x"); picture = file("m/great.dmg", b"")
tool("7z", f'cd "{home}/image"; case $1 in l) find . -type f | sed "s|^./|Path = |";; x) cp -R "Great 2.0" "${{4#-o}}/";; esac')
mac.MORE = home / "more"; ok("an app starts by itself where packages/mac is not", mac.launch(b, []) == [str(mac.DARLING / "bin/darling"), "exec", str(b.program)])
mac.MORE.mkdir(); (mac.MORE / "more.dylib").touch(); started = mac.launch(b, []); ok("with it, the app gets what Darling lacks", started[2] == "/usr/bin/env" and started[3] == f"DYLD_INSERT_LIBRARIES=/Volumes/SystemRoot{mac.MORE}/more.dylib" and started[-1] == str(b.program), started)
if not (shutil.which("rsvg-convert") and shutil.which("magick")): print("NOT TESTED: icons, there is no rsvg-convert or no ImageMagick")
else:
    face = subprocess.run(["magick", "-size", "64x64", "xc:none", "-fill", "#2060d0", "-draw", "circle 32,32 32,4", "-fill", "white", "-draw", "rectangle 24,24 40,40", "ico:-"], capture_output=True).stdout; seen = desk.picture("dynos-windows-face", face)
    ok("its icon gets the shape of all others", seen.endswith("/512x512/apps/dynos-windows-face.png") and Path(seen).read_bytes()[16:24] == struct.pack(">II", 512, 512), seen); ok("what is no picture gives none", desk.picture("dynos-windows-none", b"no picture") == "" and desk.picture("dynos-windows-none", b"") == "")
    desk.leave("dynos-windows-face"); ok("and goes with the app", not Path(seen).exists())
desk.SAY_YES = True; at = mac.open_image(picture); ok("an app comes out of its image, without the help inside it", at == home / "Applications/Great.app" and at.exists() and os.access(at / "Contents/MacOS/run", os.X_OK) and not list(desk.CACHE.glob("image-*")), at)

# Android apps
tool("apklayer", r'case $1 in list) printf "org.a\tNotes\t1.0\t/d\t10001\tfalse\tfalse\ttrue\tfalse\norg.b\tClock\t1\t/d\t10002\tfalse\ttrue\ttrue\tfalse\n";; esac')
ok("only what a person installed is in the list", android.installed() == {"org.a": "Notes"}, android.installed())
file("data/applications/apklayer-org.a.desktop", b"[Desktop Entry]\nMimeType=text/plain;\n"); android.enter("org.a", "Notes"); text = (desk.ENTRIES / "dynos-android-org-a.desktop").read_text()
ok("an Android app has one entry, ours", "StartupWMClass=org.a\n" in text and "MimeType=text/plain;\n" in text and not (desk.ENTRIES / "apklayer-org.a.desktop").exists(), text); desk.leave("dynos-android-org-a")

# To the macOS on this disk
if shutil.which("bsdtar"):
    at = restart.hand_over(one, home / "exfat"); note = json.loads((home / "exfat" / restart.FOLDER / "open.json").read_text())
    ok("an app goes to macOS as one file, with a note", at.name == "Great.app.zip" and note["open"] == at.name and zipfile.is_zipfile(at), note)
    restart.hand_over(picture, home / "exfat"); ok("and what was there before goes", sorted(p.name for p in at.parent.iterdir()) == ["great.dmg", "open.json"], list(at.parent.iterdir()))

# Downloads
data = os.urandom(3_000_000); right = hashlib.sha256(data).hexdigest(); asked = []
class Site(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a): pass
    def do_GET(self):
        begin = int((self.headers.get("Range") or "bytes=0-")[6:-1]); asked.append(begin)
        if self.path == "/none": return self.send_error(404)
        self.send_response(206 if begin else 200); self.send_header("Content-Length", str(len(data) - begin)); self.end_headers(); self.wfile.write(data[begin:begin + 1_200_000 if self.path == "/breaks" else None])
site = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Site); threading.Thread(target=site.serve_forever, daemon=True).start(); url = f"http://127.0.0.1:{site.server_port}/"
steps = []; to = home / "d/file"; to.parent.mkdir(); (home / "d/file.part").write_bytes(data[:1_000_000])
desk.fetch(url + "x", to, lambda p, w=None: steps.append(p), sha256=right); ok("a download goes on where it stopped", to.read_bytes() == data and asked == [1_000_000] and steps[-1] == 1, (asked, steps[-1:]))
asked.clear(); (home / "d/long.part").unlink(missing_ok=True)
for name, sha in (("a connection that ends too early: the rest is fetched", right), ("  also when nobody knows the sum of the file", None)):
    asked.clear()
    try: desk.fetch(url + "breaks", home / "d/long", sha256=sha); ok(name, (home / "d/long").read_bytes() == data and asked == [0, 1_200_000, 2_400_000], ((home / "d/long").stat().st_size, asked))
    except desk.Problem as e: ok(name, False, e)
for name, where, sha in (("a wrong file is not used", "x", "00"), ("a lost address is said", "none", right)):
    try: desk.fetch(url + where, home / "d/other", sha256=sha); ok(name, False)
    except desk.Problem as e: ok(name, not (home / "d/other").exists() and str(e).endswith("."), e)
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
