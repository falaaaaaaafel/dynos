"""Mac apps. Darling runs them as Wine runs Windows apps: it loads their code as it is and answers their calls itself, on this
kernel and without a virtual machine. Where it cannot, Scion may; both are fetched when the first Mac app is opened."""
import contextlib
import json
import os
import plistlib
import re
import shutil
import struct
import subprocess
import urllib.error
import urllib.parse
import urllib.request
from pathlib import Path

import desk
from desk import Problem

NAME, HANDLER = "Mac", "dynos-mac"
PLACE = desk.OURS / "mac"
DARLING, PREFIX = PLACE / "darling", PLACE / "prefix"
MORE = Path("/usr/share/dynos/mac")               # packages/mac: what Darling does not have yet
APPS = desk.HOME / "Applications"                 # where macOS keeps the apps of one person, too
LOG = desk.STATE / "mac.log"
PARTS = json.loads((Path("/usr/share/dynos/mac.json")).read_text()) if Path("/usr/share/dynos/mac.json").exists() else {}


# ---- what an app says about itself --------------------------------------------------------------------------------------------------
class Bundle:
    def __init__(self, path):
        self.path = Path(path)
        try:
            self.facts = plistlib.loads((self.path / "Contents/Info.plist").read_bytes())
        except (OSError, ValueError, plistlib.InvalidFileException) as e:
            raise Problem(f"“{self.path.name}” is not a whole Mac app. Download it again.") from e

    @property
    def name(self):
        return str(self.facts.get("CFBundleDisplayName") or self.facts.get("CFBundleName") or self.path.stem)

    @property
    def id(self):
        return str(self.facts.get("CFBundleIdentifier") or desk.slug(self.path.stem))

    @property
    def program(self):
        folder, name = self.path / "Contents/MacOS", str(self.facts.get("CFBundleExecutable") or self.path.stem)
        return folder / name if (folder / name).exists() else next(iter(sorted(folder.glob("*"))), None)

    @property
    def processors(self):
        return processors(self.program) if self.program else []

    def icon(self):
        resources, name = self.path / "Contents/Resources", str(self.facts.get("CFBundleIconFile") or "")
        for file in [resources / (name if name.endswith(".icns") else name + ".icns")] * bool(name) + sorted(resources.glob("*.icns")):
            with contextlib.suppress(OSError):
                if data := picture_in(file.read_bytes()):
                    return data
        return b""


def picture_in(icns):
    """The best PNG in an .icns file: 256 px or more, but not the largest without need."""
    found, at = {}, 8
    while icns[:4] == b"icns" and at + 8 <= len(icns):
        length = max(8, struct.unpack(">I", icns[at + 4:at + 8])[0])
        data = icns[at + 8:at + length]
        if data[:8] == b"\x89PNG\r\n\x1a\n":
            found[struct.unpack(">I", data[16:20])[0]] = data
        at += length
    return found[min(found, key=lambda w: (w < 256, w if w >= 256 else -w))] if found else b""


def processors(program):
    """["x86_64", "arm64"]: for which ones a Mach-O file has code."""
    names = {0x01000007: "x86_64", 0x0100000C: "arm64", 7: "i386", 18: "ppc"}
    with contextlib.suppress(OSError, struct.error), Path(program).open("rb") as f:
        head = f.read(4096)
        if head[:4] == b"\xca\xfe\xba\xbe":
            count = struct.unpack(">I", head[4:8])[0]
            return [names.get(struct.unpack(">I", head[8 + 20 * i:12 + 20 * i])[0], "?") for i in range(min(count, 8))]
        if head[:4] in (b"\xcf\xfa\xed\xfe", b"\xce\xfa\xed\xfe"):
            return [names.get(struct.unpack("<I", head[4:8])[0], "?")]
    return []


# ---- Darling ---------------------------------------------------------------------------------------------------------------------------
def environment():
    env = dict(os.environ, DARLING_ROOTLESS="1", DPREFIX=str(PREFIX), PATH=f"{DARLING}/bin:{os.environ.get('PATH', '/usr/bin')}")
    libraries = PLACE / "libraries"
    if libraries.is_dir():
        env["LD_LIBRARY_PATH"] = str(libraries)
    for name in ("QT_QPA_PLATFORM", "QT_QUICK_BACKEND", "LD_PRELOAD"):       # those of Linux say nothing to an app of macOS
        env.pop(name, None)
    return env


def darling(*command, **more):
    LOG.parent.mkdir(parents=True, exist_ok=True)
    with LOG.open("ab") as log:
        return subprocess.run([str(DARLING / "bin/darling"), *map(str, command)], env=environment(), stdout=more.pop("stdout", log), stderr=log, stdin=subprocess.DEVNULL, check=False, **more)


def ready():
    return (DARLING / "bin/darling").exists() and (PREFIX / "private").exists()


def to_download():
    return 0 if ready() else sum(p["size"] for p in PARTS.get("darling", []))


def newest():
    """Darling's makers keep a build of each day for a week. When the one that dynOS names is gone, the last one takes its place;
    what it has to be is said by the list of sums beside it."""
    try:
        with urllib.request.urlopen(PARTS["nightly"] + "?prefix=nightly/&fields=name,size", timeout=30) as f:
            sizes = {o["name"]: o["size"] for o in json.load(f)["objects"]}
        last = max(n for n in sizes if n.endswith("-SHA256SUMS"))
        address = PARTS["nightly"] + "/" + urllib.parse.quote(last, safe="")
        with urllib.request.urlopen(address, timeout=30) as f:
            sums = {name.lstrip("*"): sum_ for sum_, name in (row.split() for row in f.read().decode().splitlines() if row.strip())}
        base = last.removesuffix("SHA256SUMS")
        return [{**was, "url": address.removesuffix("SHA256SUMS") + end, "sha256": sums[base.rpartition("/")[2] + end], "size": sizes[base + end]} for was, end in zip(PARTS["darling"], ("macho.tar.xz", "host-x86_64.tar.xz"))] + PARTS["darling"][2:]
    except (OSError, ValueError, KeyError) as e:
        raise Problem("Darling, which runs Mac apps, could not be reached. Connect to the internet, then try again.") from e


def there(part):
    try:
        with urllib.request.urlopen(urllib.request.Request(part["url"], method="HEAD"), timeout=30):
            return True
    except urllib.error.HTTPError as e:
        return e.code not in (404, 410)
    except OSError:
        return True                               # no connection: desk.fetch says so


def set_up(far):
    parts = PARTS["darling"]
    if not all(there(p) for p in parts):
        parts = newest()
    whole, done = sum(p["size"] for p in parts), 0
    files = []
    for part in parts:                            # Darling itself, and what Arch has only in a newer version: LLVM 21, without which there is no Metal
        name = Path(part["url"]).name
        files.append((desk.fetch(part["url"], desk.CACHE / urllib.request.url2pathname(name).replace("/", "-"), lambda p, w=None, d=done, s=part["size"]: far((d + (p or 0) * s) / whole * 0.8, f"{desk.size(d + (p or 0) * s)} of {desk.size(whole)}"),
                                 sha256=part["sha256"], length=part["size"], what="Darling"), part))
        done += part["size"]
    fresh = PLACE / "darling.new"
    shutil.rmtree(fresh, ignore_errors=True)
    for file, part in files:
        far(None, "Unpacking")
        to = fresh / part.get("to", "")
        to.mkdir(parents=True, exist_ok=True)
        command = ["tar", "-xf", str(file), "-C", str(to), "--no-same-owner", f"--strip-components={part.get('strip', 0)}", *part.get("only", [])]
        if subprocess.run(command, capture_output=True).returncode:
            raise Problem("Darling could not be unpacked. Check that the disk has room, then try again.")
        file.unlink()
    shutil.rmtree(DARLING, ignore_errors=True)
    fresh.rename(DARLING)
    if (DARLING / "libraries").is_dir():
        shutil.rmtree(PLACE / "libraries", ignore_errors=True)
        (DARLING / "libraries").rename(PLACE / "libraries")
    far(None, "Making a place for Mac apps")
    if darling("prefix", "create", str(PREFIX)).returncode or darling("shell", "true").returncode:
        raise Problem(f"Mac apps could not be set up. What happened is in {LOG}.")
    # Files are chosen in the window that every app of dynOS has for it, and an app without a window is over. Light and dark, the
    # clipboard and the menus, which go to the island, follow the desktop by themselves.
    for key in ("DesktopFileChooser", "TerminateAfterLastWindowClosed"):
        darling("shell", "defaults", "write", "org.darlinghq.AppKit", key, "-bool", "YES")


def set_up_first(name):
    if ready():
        return True
    if not PARTS.get("darling"):
        raise Problem("This dynOS does not know where to get Darling, which runs Mac apps. Update dynOS, then try again.")
    return desk.window(f"To open “{name}”, dynOS needs Darling", f"It runs Mac apps on Linux and is free software, not from Apple. {desk.size(to_download())} to download, about {desk.size(PARTS['room'])} on the disk. This happens once.",
                       "Download", set_up, icon=HANDLER, app=HANDLER)


# ---- the files they come in ------------------------------------------------------------------------------------------------------------
def list_image(file):
    """The names in a disk image, without mounting it."""
    out = subprocess.run(["7z", "l", "-ba", "-slt", str(file)], capture_output=True, text=True, errors="replace")
    names = re.findall(r"^Path = (.*)$", out.stdout, re.M)
    if not names:
        raise Problem(f"“{file.name}” cannot be read. It may be broken or protected with a password: download it again.")
    return names


def open_image(file):
    names = list_image(file)
    apps = sorted({m[1] for n in names if (m := re.match(r"((?:[^/]+/)*?[^/]+\.app)/Contents/Info\.plist$", n)) and m[1].count(".app/") == 0})
    packs = [n for n in names if re.match(r"(?:[^/]+/)?[^/]+\.m?pkg$", n)]
    apps = [a for a in apps if a.count("/") <= 1] or apps[:1]
    if not apps and not packs:
        raise Problem(f"There is no Mac app in “{file.name}”.")
    with_ = desk.CACHE / f"image-{os.getpid()}"
    shutil.rmtree(with_, ignore_errors=True)
    with_.mkdir(parents=True)
    try:
        subprocess.run(["7z", "x", "-y", "-bd", f"-o{with_}", str(file), *([f"{a}/*" for a in apps] or packs)], capture_output=True)
        if not apps:
            return open_package(with_ / packs[0])
        put = []
        for app in apps:
            bundle = Bundle(with_ / app)
            put.append(place(bundle))
        return put[0] if put and put[0] else None
    finally:
        shutil.rmtree(with_, ignore_errors=True)


def place(bundle):
    """Asks, then puts an app into Applications. Gives where it is now."""
    to = APPS / bundle.path.name
    icon = desk.picture(entry_of(bundle.id), bundle.icon()) or HANDLER
    words = "It replaces the one that is there." if to.exists() else "It goes into Applications in your home folder, and into Horizon."
    if not desk.window(f"Add “{bundle.name}” to dynOS?", words, "Add and Open", lambda far: (far(None, "Copying"), move(bundle.path, to)), icon=icon, app=HANDLER):
        return None
    return to


def move(from_, to):
    APPS.mkdir(exist_ok=True)
    shutil.rmtree(to, ignore_errors=True)
    shutil.move(str(from_), str(to))
    program = Bundle(to).program                  # an image keeps who may run what, an archive not always
    if program and not os.access(program, os.X_OK):
        program.chmod(0o755)


def open_package(file):
    """A .pkg: Darling's own installer puts it where it wants to be in the place of the Mac apps."""
    if not set_up_first(file.stem):
        return None
    before = set(installed())

    def install(far):
        far(None, "Installing")
        if darling("shell", "installer", "-pkg", f"/Volumes/SystemRoot{file}", "-target", "/").returncode:
            raise Problem(f"“{file.name}” could not be installed. What happened is in {LOG}.")
    if not desk.window(f"Install “{file.stem}”?", "It goes into the place of the Mac apps, not into Linux.", "Install", install, icon=HANDLER, app=HANDLER):
        return None
    fresh = [a for a in installed() if a not in before]
    for app in fresh:
        enter(Bundle(app))
    if not fresh:
        desk.notify(file.stem, "It is installed. It has no window of its own: type mac and its name in Quantum.", HANDLER)
    return fresh[0] if fresh else None


def installed():
    return sorted(p for p in (PREFIX / "Applications").glob("**/*.app") if (p / "Contents/Info.plist").exists() and ".app/" not in str(p.parent) + "/")


# ---- entries ------------------------------------------------------------------------------------------------------------------------------
def entry_of(id_):
    return f"dynos-mac-{desk.slug(id_)}"


GROUPS = {"business": "Office;", "productivity": "Office;", "developer-tools": "Development;", "games": "Game;", "graphics-design": "Graphics;", "photography": "Graphics;", "music": "AudioVideo;", "video": "AudioVideo;", "entertainment": "AudioVideo;",
          "social-networking": "Network;", "education": "Education;"}


def enter(bundle):
    app = entry_of(bundle.id)
    kinds = sorted({t for d in bundle.facts.get("CFBundleDocumentTypes") or [] if isinstance(d, dict) for t in d.get("CFBundleTypeMIMETypes") or []})
    group = str(bundle.facts.get("LSApplicationCategoryType") or "").rpartition(".")[2]
    desk.enter(app, bundle.name, "mac", bundle.path, window=bundle.program.name if bundle.program else bundle.name, icon=desk.picture(app, bundle.icon()), types=tuple(kinds)[:40], group=next((g for k, g in GROUPS.items() if k in group), "Utility;"))
    return app


def icon_of(file):
    return Bundle(file).icon() if file.is_dir() else b""


# ---- opening -------------------------------------------------------------------------------------------------------------------------------
def open_file(file, more=()):
    file = Path(file).resolve()
    kind = file.suffix.lower()
    if kind == ".dmg":
        app = open_image(file)
    elif kind in (".pkg", ".mpkg"):
        app = open_package(file)
    elif file.is_dir():
        app = file
    else:                                         # a program for the terminal
        if not set_up_first(file.name):
            return None
        return ["xdg-terminal-exec", "env", *(f"{k}={environment()[k]}" for k in ("DARLING_ROOTLESS", "DPREFIX")), str(DARLING / "bin/darling"), str(file), *more], file.parent
    if not app:
        return None
    bundle = Bundle(app)
    code = bundle.processors
    if code and not {"x86_64", "i386"} & set(code):
        raise Problem(f"“{bundle.name}” is only for Macs with an Apple processor, and this Mac has one from Intel. Look for a version called Intel, x86_64 or Universal.")
    if not set_up_first(bundle.name):
        return None
    os.environ.update(DYNOS_FILE=str(bundle.path), DYNOS_PROGRAM=str(bundle.program))   # for `after` and `late`, should it not open
    enter(bundle)
    return launch(bundle, more), desk.HOME


def more_for(bundle):
    """What Darling lacks and dynOS has (packages/mac), for an app of 64 bits. Darling hands only some variables of Linux to an app,
    so its own `env` sets them."""
    if not (MORE / "more.dylib").exists() or "x86_64" not in bundle.processors:
        return []
    there = f"/Volumes/SystemRoot{MORE}"
    return ["/usr/bin/env", f"DYLD_INSERT_LIBRARIES={there}/more.dylib", f"DYLD_FALLBACK_FRAMEWORK_PATH=/Library/Frameworks:/System/Library/Frameworks:{there}/Frameworks"]


def launch(bundle, files):
    """The command that lasts as long as the app. With files it goes through macOS's own open, which hands them over and is gone at
    once: then somebody has to look now and then whether the app still runs."""
    if not files:
        return [str(DARLING / "bin/darling"), "exec", *more_for(bundle), str(bundle.program)]
    look = '"$1" open -a "$2" "${@:4}"; for i in 1 2 3 4 5 6 7 8 9 10; do sleep 1; pgrep -u $UID -f "$3" >/dev/null && break; done; while pgrep -u $UID -f "$3" >/dev/null; do sleep 2; done'
    return ["bash", "-c", look, "sh", str(DARLING / "bin/darling"), str(bundle.path), r"^(\S*mldr\S* )?(/Volumes/SystemRoot)?" + re.escape(str(bundle.program)), *map(str, files)]


def run(app, files):
    entry = desk.entries("mac").get(app)
    if not entry or not Path(entry["file"]).exists():
        desk.leave(app)
        raise Problem(f"“{entry['name'] if entry else app}” is not there any more. It was moved or deleted.")
    return open_file(entry["file"], files)


# An app that runs without ever showing a window would leave the person before nothing. So a small shell looks every two seconds, for a
# minute, whether one of the windows is of this app, and is gone when there is one or when the app ended.
WATCH = """i=0; while [ $i -lt 30 ]; do sleep 2; i=$((i + 1)); [ -d "/proc/$1" ] || exit 0
for p in $(hyprctl -j clients | jq '.[].pid'); do tr '\\0' ' ' < "/proc/$p/cmdline" | grep -qF "$2" && exit 0; done; done; exec dynos-app late mac "$1" "$2" "$3"
"""


def late(waits, program, name):
    """The minute is over. Stopping the app leads to `after`, which says what else can open it."""
    if desk.window(f"“{name}” shows no window yet", "It has been running for a minute. Darling, which runs Mac apps, may not know it well enough.", "Stop It", no="Keep Waiting", icon=HANDLER, app=HANDLER) and Path(f"/proc/{waits}").exists():
        subprocess.run(["pkill", "-KILL", "-u", str(os.getuid()), "-f", re.escape(program)], check=False)


def start(command, folder, name):
    os.chdir(folder)
    if program := os.environ.pop("DYNOS_PROGRAM", ""):
        subprocess.Popen(["sh", "-c", WATCH, "dynos-watch", str(os.getpid()), program, name], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    desk.become("mac", name, command, environment(), LOG, fresh=not awake())


def after(code, seconds, begin, name):
    if not others():
        darling("shutdown")                       # nothing of it stays in the memory
    if int(seconds) > 12 and int(code) == 0:
        return
    said = desk.said(LOG, begin)
    lost = re.search(r"Library not loaded: (\S+)", said)
    if lost or "Abort trap" in said or "Segmentation fault" in said or "terminated by signal" in said or int(code):
        why = f"It needs {Path(lost[1]).stem}, which Darling does not have yet." if lost else "Darling, which runs Mac apps, does not know this one well enough yet."
        elsewhere(f"“{name}” did not open", why, os.environ.get("DYNOS_FILE", ""))


def elsewhere(title, why, file):
    """What cannot run on dynOS itself can on macOS: on the one that is on this disk, or on one in a virtual machine."""
    if not file or not Path(file).exists():
        return desk.tell(title, why, app=HANDLER)
    import restart
    import vm
    disk, machine = restart.shared(), vm.possible()
    if not disk and not machine:
        return desk.tell(title, why + " A newer or an older version of the app may work.", app=HANDLER)
    way = desk.window(title, why + (" macOS, which is still on this disk, can open it: the Mac restarts for that." if disk else " macOS can open it, in a virtual machine: that is slower and needs much memory."),
                      "Open in macOS…" if disk else "Virtual Machine…", icon=desk.entries("mac").get(entry_of(Bundle(file).id), {}).get("icon") or HANDLER, app=HANDLER, other="Use a virtual machine instead…" if disk and machine else None)
    if way:
        os.execvp("dynos-app", ["dynos-app", "in-macos" if way is True and disk else "in-vm", file])


def others():
    """Are other Mac apps still open? Each has a shell that waits for it (desk.become)."""
    return subprocess.run(["pgrep", "-u", str(os.getuid()), "-f", r"^sh -c t=.* dynos-mac "], capture_output=True).returncode == 0


def awake():
    return subprocess.run(["pgrep", "-u", str(os.getuid()), "-x", "darlingserver"], capture_output=True).returncode == 0


def remove(app, far=None):
    entry = desk.entries("mac").get(app)
    if entry and Path(entry["file"]).is_relative_to(PREFIX):
        shutil.rmtree(entry["file"], ignore_errors=True)
    elif entry and Path(entry["file"]).exists():
        subprocess.run(["gio", "trash", entry["file"]], capture_output=True)
    desk.leave(app)
    return "removed"


def remove_words(entry):
    return "It leaves dynOS for good." if Path(entry["file"]).is_relative_to(PREFIX) else "The app goes into the Trash. Your own files stay."


def status():
    return {"ready": ready(), "engine": "Darling " + PARTS.get("version", ""), "disk": desk.used(PLACE), "running": awake(), "download": to_download(), "apps": len(desk.entries("mac"))}


def attempt():
    if not ready():                               # Darling makes a room of its own without root: the kernel has to allow that
        return bool(PARTS.get("darling")) and subprocess.run(["unshare", "-Urm", "true"], capture_output=True).returncode == 0, "Not set up yet: that happens when the first Mac app is opened."
    good = "ProductVersion" in darling("shell", "sw_vers", stdout=subprocess.PIPE).stdout.decode(errors="replace")
    if not others():
        darling("shutdown")
    return good, "Darling started a program."


def stop():
    if awake():
        darling("shutdown")


def clear():
    stop()
    for app, entry in desk.entries("mac").items():
        remove(app)
    subprocess.run([str(DARLING / "bin/darling"), "prefix", "delete", "--force", str(PREFIX)], env=environment(), capture_output=True) if DARLING.exists() else None
    shutil.rmtree(PLACE, ignore_errors=True)
