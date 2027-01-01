"""Windows apps, through Wine: translated call by call, no virtual machine. They share one place (a "prefix": the drive C: and
the registry), so that they find each other as on a PC and one small server is enough for all."""
import contextlib
import fcntl
import json
import os
import re
import shutil
import socket
import subprocess
import urllib.request
from pathlib import Path

import desk
from desk import Problem
from pe import Exe, shortcut

NAME, HANDLER = "Windows", "dynos-windows"
PLACE = desk.OURS / "windows"
PARTS = Path("/usr/share/dynos/windows")          # DXVK (packages/windows)
C = PLACE / "drive_c"
LOG = desk.STATE / "windows.log"
DIRECT3D = ("d3d8", "d3d9", "d3d10core", "d3d11", "dxgi")
WINE_DLLS = Path("/usr/lib/wine/x86_64-windows")
# What a Windows app has no business with: it does not see these folders. Everything else in Home it reads and writes as you do.
SECRETS = (".ssh", ".gnupg", ".password-store", ".aws", ".kube", ".netrc", ".mozilla", ".thunderbird", ".config/chromium", ".config/google-chrome", ".config/BraveSoftware",
           ".config/mozilla", ".config/gh", ".local/share/keyrings", ".local/share/kwalletd")
# Free fonts with the same widths, and what is nearest where there are none.
FONTS = {"Arial": "Liberation Sans", "Helvetica": "Liberation Sans", "Times New Roman": "Liberation Serif", "Courier New": "Liberation Mono", "Calibri": "Carlito", "Cambria": "Caladea",
         "Segoe UI": "Selawik", "Segoe UI Semibold": "Selawik Semibold", "Segoe UI Light": "Selawik Light", "Segoe UI Symbol": "Noto Sans Symbols 2", "Segoe UI Emoji": "Noto Color Emoji",
         "Segoe UI Variable": "Selawik", "Microsoft Sans Serif": "Liberation Sans", "MS Shell Dlg": "Tahoma", "MS Shell Dlg 2": "Tahoma", "Verdana": "Noto Sans", "Georgia": "Liberation Serif",
         "Consolas": "Liberation Mono", "Lucida Console": "Liberation Mono", "Trebuchet MS": "Selawik"}
# Runtimes that belong to Microsoft: they come from its own server, and only when the person says so.
VC_FILES = re.compile(r"^(mfc|atl|vcamp|vcomp)1[4]\d", re.I)
VC = {"x64": ("https://aka.ms/vc14/vc_redist.x64.exe", 19_000_000), "x86": ("https://aka.ms/vc14/vc_redist.x86.exe", 7_000_000)}
DOTNET = "https://builds.dotnet.microsoft.com/dotnet/release-metadata/{}/releases.json"


# ---- Wine --------------------------------------------------------------------------------------------------------------------
def environment(graphics=None):
    """`graphics`: DXVK where there is a card for it; Wine's own way over OpenGL otherwise."""
    env = dict(os.environ, WINEPREFIX=str(PLACE), WINEDEBUG=os.environ.get("WINEDEBUG", "fixme-all"), DXVK_LOG_LEVEL="none", DXVK_LOG_PATH="none")
    off = ["winemenubuilder.exe=d"]              # dynOS makes the entries itself (scan)
    if not (vulkan() if graphics is None else graphics):
        off.append(",".join(DIRECT3D) + "=b")
    env["WINEDLLOVERRIDES"] = ";".join(off + [env["WINEDLLOVERRIDES"]] if env.get("WINEDLLOVERRIDES") else off)
    for name in ("LC_ALL", "LANGUAGE"):
        env.pop(name, None)
    return env


def vulkan():
    if "DYNOS_DXVK" in os.environ:
        return os.environ["DYNOS_DXVK"] == "1"
    cards = Path("/sys/class/drm").glob("renderD*/device/driver")
    return (PARTS / "dxvk").is_dir() and any(c.resolve().name in ("i915", "xe", "amdgpu", "nvidia") for c in cards)


def sheltered(command):
    """The command in a room without the secrets of the person. It is a light door, not a wall."""
    if not shutil.which("bwrap"):
        return command
    door = ["bwrap", "--dev-bind", "/", "/"]
    for name in SECRETS:
        there = desk.HOME / name
        if there.is_dir():
            door += ["--tmpfs", str(there)]
        elif there.is_file():
            door += ["--ro-bind", "/dev/null", str(there)]
    return door + command


def wine(*command, wait=True, far=None, **more):
    """Something of ours in the prefix, without a window."""
    desk.STATE.mkdir(parents=True, exist_ok=True)
    with LOG.open("ab") as log:
        return subprocess.run(sheltered(["wine", *map(str, command)]), env=environment(), stdout=log, stderr=log, stdin=subprocess.DEVNULL, check=False, **more).returncode


def awake():
    """Is a Windows app running? Then the registry belongs to Wine's server, and not to us."""
    with contextlib.suppress(OSError):
        s = PLACE.stat()
        with socket.socket(socket.AF_UNIX) as ask:
            ask.connect(f"/tmp/.wine-{os.getuid()}/server-{s.st_dev:x}-{s.st_ino:x}/socket")
            return True
    return False


# ---- the registry, as the text it is on the disk --------------------------------------------------------------------------------
def quoted(text):
    return '"' + text.replace("\\", "\\\\").replace('"', '\\"') + '"'


def write(file, wanted):
    """{key: {name: value}} into system.reg or user.reg while no app runs. A number is a DWORD, a list one text of a list, None takes the value out."""
    path = PLACE / file
    rows, where, left = path.read_text(encoding="utf-8", errors="surrogateescape").split("\n"), None, {k.lower(): dict(v) for k, v in wanted.items()}
    out = []

    def close():
        if where in left:
            at = len(out)
            while at and not out[at - 1].strip():
                at -= 1
            out[at:at] = [row(n, v) for n, v in left.pop(where).items() if v is not None]

    def row(name, value):
        return f"{quoted(name)}=" + (f"dword:{value:08x}" if isinstance(value, int) else "str(7):" + quoted(value[0])[:-1] + '\\0"' if isinstance(value, list) else quoted(value))
    for text in rows:
        if text.startswith("["):
            close()
            where = text[1:text.rindex("]")].replace("\\\\", "\\").lower()
        elif where in left and text.startswith('"'):
            name = text[1:text.index('"=')].replace("\\\\", "\\") if '"=' in text else ""
            hit = next((n for n in left[where] if n.lower() == name.lower()), None)
            if hit is not None:
                value = left[where].pop(hit)
                if value is None:
                    continue
                text = row(hit, value)
        out.append(text)
    close()
    for key, values in wanted.items():
        if key.lower() in left:
            while out and not out[-1]:
                out.pop()
            out += ["", f"[{key.replace(chr(92), chr(92) * 2)}]"] + [row(n, v) for n, v in values.items() if v is not None]
    path.write_text("\n".join(out).rstrip("\n") + "\n", encoding="utf-8", errors="surrogateescape")


def read(file, inside):
    """{key: {name: text}} of all keys that begin with `inside`."""
    found, where = {}, None
    with contextlib.suppress(OSError):
        for text in (PLACE / file).read_text(encoding="utf-8", errors="replace").split("\n"):
            if text.startswith("["):
                key = text[1:text.rindex("]")].replace("\\\\", "\\")
                where = found.setdefault(key, {}) if key.lower().startswith(inside.lower()) else None
            elif where is not None and (hit := re.match(r'(?:"((?:[^"\\]|\\.)*)"|@)=(?:str\(\d\):)?"((?:[^"\\]|\\.)*)"', text)):
                where[re.sub(r"\\(.)", r"\1", hit[1] or "")] = re.sub(r"\\(.)", r"\1", hit[2])
    return found


# ---- setting up -----------------------------------------------------------------------------------------------------------------
def version():
    out = subprocess.run(["wine", "--version"], capture_output=True, text=True).stdout.split()
    return out[0].removeprefix("wine-") if out else ""


def ready():
    return (PLACE / "user.reg").exists() and desk.remember("windows").get("set") == 1


def set_up(far):
    """Once: the drive C:, the fonts, Direct3D over Vulkan. Nothing is fetched."""
    if not shutil.which("wine"):
        raise Problem("Wine, which runs Windows apps, is not there. Update dynOS, then try again.")
    desk.OURS.mkdir(parents=True, exist_ok=True)
    far(None, "Making a drive C:")
    env = environment()
    with contextlib.suppress(FileExistsError):
        PLACE.mkdir()
    desk.STATE.mkdir(parents=True, exist_ok=True)
    with LOG.open("ab") as log:
        making = subprocess.Popen(sheltered(["wineboot", "--init"]), env=env, stdout=log, stderr=log, stdin=subprocess.DEVNULL)
        while making.poll() is None:
            far(None, "Making a drive C:")
            with contextlib.suppress(subprocess.TimeoutExpired):
                making.wait(0.2)
        subprocess.run(["wineserver", "-w"], env=env, stdout=log, stderr=log, timeout=120, check=False)
    if not (PLACE / "user.reg").exists():
        raise Problem(f"Windows apps could not be set up. What happened is in {LOG}.")
    write("user.reg", {
        "Control Panel\\Desktop": {"FontSmoothing": "2", "FontSmoothingType": 1, "FontSmoothingGamma": 1400, "FontSmoothingOrientation": 1},
        "Software\\Wine\\DllOverrides": {"winemenubuilder.exe": "", **{d: "native,builtin" for d in DIRECT3D}},
        "Software\\Wine\\Fonts\\Replacements": FONTS,
        "Software\\Wine\\Explorer": {"ShowSystray": 0},      # the island has no place for the small pictures of Windows: Wine would put them into a window of their own
    })
    # The signs of the keys in menus (packages/windows/menus.c) are in the font of dynOS. Wine looks there for what Tahoma lacks, and in
    # Tahoma for what any other font lacks.
    write("system.reg", {"Software\\Microsoft\\Windows NT\\CurrentVersion\\FontLink\\SystemLink": {"Tahoma": ["InterVariable.ttf,Inter Variable"]}})
    brought()
    desk.remember("windows", {**desk.remember("windows"), "set": 1})
    suit()


def brought(running=False):
    """What packages/windows has for C:, copied there: Direct3D 8 to 11 over Vulkan (DXVK), and the signs of the keys in menus. Again
    when dynOS brings a newer one, which `suit` sees. While an app is `running` only what is ours: it keeps the file that it has opened."""
    for bits, folder in (("x64", "system32"), ("x32", "syswow64")):
        for file in [PARTS / "dxvk" / bits / f"{name}.dll" for name in DIRECT3D if not running] + sorted((PARTS / "menus" / bits).glob("*")):
            to = C / "windows" / folder / file.name
            to.unlink(missing_ok=True)
            with contextlib.suppress(FileNotFoundError):
                shutil.copy(file, to)
    if not running:
        desk.remember("windows", {**desk.remember("windows"), "brought": stamp()})


def stamp():
    return max((int(f.stat().st_mtime) for f in PARTS.glob("*/*/*")), default=0)


def suit():
    """Sharp on this screen, light or dark as the desktop, and apps with WPF drawn by the processor where there is no card for DXVK:
    over OpenGL they stay half black. While an app runs all stays: it has read it already."""
    if desk.remember("windows").get("brought") != stamp():
        brought(running=awake())
    now, kept = {"dots": round(96 * desk.scale()), "dark": desk.dark(), "card": vulkan()}, desk.remember("windows")
    if {k: kept.get(k) for k in now} == now or awake():
        return
    light = 0 if now["dark"] else 1
    write("user.reg", {"Control Panel\\Desktop": {"LogPixels": now["dots"]}, "Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize": {"AppsUseLightTheme": light, "SystemUsesLightTheme": light},
                       "Software\\Microsoft\\Avalon.Graphics": {"DisableHWAcceleration": 0 if now["card"] else 1}})
    desk.remember("windows", {**kept, **now})


# ---- paths ----------------------------------------------------------------------------------------------------------------------
def inside(path):
    """C:\\… as Linux has it, whatever the case of its letters; None when it is not there."""
    hit = re.match(r'^"?([A-Za-z]):[\\/]*(.*?)"?$', path)
    if not hit:
        return None
    here = (PLACE / "dosdevices" / f"{hit[1].lower()}:").resolve()
    for part in filter(None, re.split(r"[\\/]+", hit[2])):
        there = here / part
        if not there.exists():
            there = next((p for p in here.iterdir() if p.name.lower() == part.lower()), None) if here.is_dir() else None
        if there is None:
            return None
        here = there
    return here


def outside(path):
    """What a Windows app calls a file of ours."""
    path = Path(path).resolve()
    with contextlib.suppress(ValueError):
        return "C:\\" + str(path.relative_to(C.resolve())).replace("/", "\\")
    return "Z:" + str(path).replace("/", "\\")


def icon_of(file):
    """For Vault: the picture of a file that is not installed."""
    if file.suffix.lower() == ".lnk":
        file = inside(shortcut(file)[0])
    return Exe(file).icon() if file else b""


# ---- the entries of what was installed ---------------------------------------------------------------------------------------------
NOT_APPS = re.compile(r"uninst|remove|\bhelp\b|website|web site|read ?me|licen[cs]e|documentation|manual|release notes|report a|\bfaq\b", re.I)


def menus():
    for top in (C / "ProgramData/Microsoft/Windows/Start Menu", *(C / "users").glob("*/AppData/Roaming/Microsoft/Windows/Start Menu")):
        yield from top.rglob("*.lnk")


def scan():
    """Every app in a Start menu gets its place in the launcher, and what is gone leaves it. Gives the names of the new ones."""
    fresh, there = [], set()
    before = desk.entries("windows")
    for file in sorted(menus()):
        try:
            target, _, _, look = shortcut(file)
        except (OSError, IndexError, ValueError):
            continue
        exe = inside(target)
        if not exe or exe.suffix.lower() != ".exe" or NOT_APPS.search(file.stem) or NOT_APPS.search(exe.stem) or exe.is_relative_to(C / "windows"):
            continue
        app = f"dynos-windows-{desk.slug(file.stem)}"
        there.add(app)
        if app in before and before[app]["file"] == str(file) and not before[app]["hidden"]:
            continue
        from_ = inside(look) if look and "%" not in look else None
        facts = Exe(exe)
        icon = from_.read_bytes() if from_ and from_.suffix.lower() == ".ico" else Exe(from_).icon() if from_ and from_ != exe and from_.suffix.lower() in (".exe", ".dll") else facts.icon()
        for other, was in before.items():        # the same app, opened from its file before it was installed
            if was["window"] == exe.name.lower() and was["file"].lower().endswith(".exe"):
                desk.leave(other)
        desk.enter(app, file.stem, "windows", file, window=exe.name.lower(), icon=desk.picture(app, icon or facts.icon()), about=facts.version.get("FileDescription", ""), types=types_of(exe), group=group_of(file, facts))
        fresh.append(file.stem)
    for app, was in before.items():
        if app not in there and not Path(was["file"]).exists():
            desk.leave(app)
    return fresh


def types_of(exe):
    """The files that an app said it can open, for "Open With"."""
    root = "software\\classes\\"
    found, known = set(), {}
    for file in ("system.reg", "user.reg"):
        for key, values in read(file, root).items():
            known[key.lower()[len(root):]] = values.get("", "")
    mine = {k.split("\\shell\\")[0] for k, v in known.items() if "\\shell\\" in k and k.endswith("\\command") and exe.name.lower() in v.lower()}
    from mimetypes import guess_type
    for key, value in known.items():
        if key.startswith(".") and "\\" not in key and value.lower() in mine and (kind := guess_type("x" + key)[0]):
            found.add(kind)
    return tuple(sorted(found - {"application/x-msdos-program", "application/x-msdownload"}))[:40]


def group_of(file, facts):
    said = f"{file.parent.name} {file.stem} {facts.version.get('FileDescription', '')}".lower()
    for words, group in ((r"office|writer|calc|word|sheet|note|text|pdf", "Office;"), (r"game|play", "Game;"), (r"paint|photo|image|draw|graphic|picture", "Graphics;"),
                         (r"music|audio|video|media|record", "AudioVideo;"), (r"browser|mail|chat|ftp|remote", "Network;"), (r"studio|develop|code|compil|debug", "Development;")):
        if re.search(words, said):
            return group
    return "Utility;"


# ---- opening ------------------------------------------------------------------------------------------------------------------------
def needed(file, exe):
    """Asks for what the app cannot do without and Wine does not have, before it starts. False: the person said no."""
    if exe.machine in ("arm64", "arm"):
        raise Problem(f"“{exe.name}” is made for Windows on ARM. This Mac has an Intel processor: get the version called x64 or x86.")
    if exe.machine == "dos":
        raise Problem(f"“{file.name}” is a program for DOS or Windows 3, which is too old to run here. DOSBox (in Apps from Flathub) opens such programs.")
    settings = file.with_name(file.stem + ".runtimeconfig.json")
    if settings.exists():
        with contextlib.suppress(OSError, ValueError, KeyError):
            wanted = json.loads(settings.read_text(encoding="utf-8-sig"))["runtimeOptions"]
            for one in wanted.get("frameworks") or [wanted.get("framework") or {}]:
                if one.get("name") in ("Microsoft.WindowsDesktop.App", "Microsoft.NETCore.App") and not dotnet(one["name"], one["version"], exe.machine).is_dir():
                    if not get_dotnet(one["name"], one["version"], exe):
                        return False
    here = {p.name.lower() for p in file.parent.iterdir()}
    lost = {n for n in exe.needs if VC_FILES.match(n) and n not in here and not (C / "windows" / ("syswow64" if exe.machine == "x86" else "system32") / n).exists() and not (WINE_DLLS / n).exists()}
    return get_vc(exe) if lost else True


def dotnet(name, version, machine):
    """Where a .NET that suits would be: the same first number, not older."""
    top = C / ("Program Files (x86)" if machine == "x86" else "Program Files") / "dotnet/shared" / name
    first, mine = version.split(".")[0], [int(n) for n in re.findall(r"\d+", version)[:3]]
    fits = [p for p in top.glob(f"{first}.*") if [int(n) for n in re.findall(r"\d+", p.name)[:3]] >= mine]
    return max(fits, default=top / "none")


def get_dotnet(name, version, exe):
    channel, bits = ".".join(version.split(".")[:2]), "x86" if exe.machine == "x86" else "x64"
    try:
        with urllib.request.urlopen(DOTNET.format(channel), timeout=30) as f:
            newest = json.load(f)["releases"][0]
        part = next(p for p in newest["windowsdesktop"]["files"] if p["rid"] == f"win-{bits}" and p["name"].endswith(".exe"))
        with urllib.request.urlopen(urllib.request.Request(part["url"], method="HEAD"), timeout=30) as f:
            length = int(f.headers["Content-Length"])
    except (OSError, ValueError, KeyError, StopIteration, IndexError) as e:
        raise Problem(f"“{exe.name}” needs .NET {channel} from Microsoft, which could not be reached. Connect to the internet, then open it again.") from e
    return desk.window(f"“{exe.name}” needs .NET {channel}", f"It comes from Microsoft: {desk.size(length)} to download, about {desk.size(length * 3.5)} on the disk, under Microsoft's licence. Other apps use it too.",
                       "Download", lambda far: install_runtime(part["url"], length, far, f".NET {channel}", ("/install", "/quiet", "/norestart"), part["hash"]), icon=HANDLER, app=HANDLER)


def get_vc(exe):
    bits = "x86" if exe.machine == "x86" else "x64"
    url, length = VC[bits]
    return desk.window(f"“{exe.name}” needs a part from Microsoft", f"The Visual C++ runtime: {desk.size(length)} to download from Microsoft, under Microsoft's licence. Other apps use it too.",
                       "Download", lambda far: install_runtime(url, length, far, "The Visual C++ runtime", ("/install", "/quiet", "/norestart")), icon=HANDLER, app=HANDLER)


def install_runtime(url, length, far, what, how, sha512=None):
    file = desk.fetch(url, desk.CACHE / Path(url).name, far, sha512=sha512, length=length, what=what)
    far(None, "Installing")
    code = wine(outside(file), *how)
    file.unlink(missing_ok=True)
    if code not in (0, 194, 3010 & 255):          # 3010: it would like a restart, which nothing here needs
        raise Problem(f"{what} could not be installed (code {code}). What happened is in {LOG}.")


def app_of(file, exe):
    """The entry of an .exe that is opened from its own folder."""
    for app, was in desk.entries("windows").items():
        if was["file"] == str(file) or (was["window"] == file.name.lower() and inside_entry(was) == file):
            return app
    app = f"dynos-windows-{desk.slug(exe.name)}"
    if (other := desk.entries("windows").get(app)) and other["file"] != str(file) and Path(other["file"]).exists():
        app += f"-{abs(hash(str(file.parent))) % 997}"
    desk.enter(app, exe.name, "windows", file, window=file.name.lower(), icon=desk.picture(app, exe.icon()), about=exe.version.get("FileDescription", ""),
               group=group_of(file, exe), hidden=exe.installs or not exe.screen or "drive_c/windows" in str(file))
    return app


def inside_entry(entry):
    with contextlib.suppress(OSError, IndexError, ValueError):
        return inside(shortcut(entry["file"])[0]) if entry["file"].lower().endswith(".lnk") else Path(entry["file"])
    return None


def set_up_first(name):
    if ready():
        return True
    return desk.window(f"Getting ready for “{name}”", "dynOS sets up a place for Windows apps. This happens once, takes about a minute and downloads nothing.", job=set_up, icon=HANDLER, app=HANDLER)


def open_file(file, more=()):
    """Opens an .exe, .msi, .bat or .lnk as a person would by a double click. Gives the command that is to run, and its folder."""
    file = Path(file).resolve()
    kind = file.suffix.lower()
    if not set_up_first(file.stem):
        return None
    if kind == ".lnk":
        target, arguments, folder, _ = shortcut(file)
        exe = inside(target)
        if target and not exe:
            raise Problem(f"“{file.stem}” points to {target}, which is not on this computer.")
        suit()
        if not exe or exe.suffix.lower() != ".exe":
            return ["wine", "start", "/wait", "/unix", str(file)], file.parent
        if not needed(exe, facts := Exe(exe)):
            return None
        app_of(exe, facts)
        import shlex
        words = [w.strip('"') for w in shlex.split(arguments, posix=False)] if arguments else []
        return [*wine_app(exe), *words, *more], inside(folder) or exe.parent
    if kind == ".msi":
        suit()
        desk.enter("dynos-windows-installer", "Installer", "windows", file, window="msiexec.exe", icon=HANDLER, hidden=True)
        return ["wine", "msiexec", "/i", outside(file)], file.parent
    if kind in (".bat", ".cmd"):
        suit()
        return ["wine", "cmd", "/c", outside(file)], file.parent
    exe = Exe(file)
    if not exe.machine:
        raise Problem(f"“{file.name}” is not a whole Windows app. Download it again.")
    if not needed(file, exe):
        return None
    suit()
    app_of(file, exe)
    return [*wine_app(file), *more], file.parent


def wine_app(exe):
    """With dynos-run (packages/windows/menus.c), which lasts as long as the app and all that it started."""
    return ["wine", *["dynos-run.exe"] * (C / "windows/system32/dynos-run.exe").exists(), outside(exe)]


def run(app, files):
    entry = desk.entries("windows").get(app)
    if not entry or not Path(entry["file"]).exists():
        desk.leave(app)
        raise Problem(f"“{entry['name'] if entry else app}” is not there any more. It was moved or deleted.")
    return open_file(entry["file"], [outside(f) for f in files])


def start(command, folder, name):
    os.chdir(folder)
    desk.become("windows", name, sheltered(command), environment(), LOG, fresh=not awake())


def new():
    """What was just installed gets its place, and is said once: an installer that opens its app at the end lasts as long as that
    app, so this runs when the Start menu changes (dynos-windows-apps.path) and again when the installer has ended."""
    desk.STATE.mkdir(parents=True, exist_ok=True)
    with open(desk.STATE / "windows.lock", "w") as alone:
        fcntl.flock(alone, fcntl.LOCK_EX)
        fresh = scan()
    if fresh:
        kept = desk.entries("windows")
        icon = next((e["icon"] for e in kept.values() if e["name"] == fresh[0]), HANDLER)
        desk.notify(fresh[0] if len(fresh) == 1 else f"{len(fresh)} new apps", "It is in Horizon now." if len(fresh) == 1 else ", ".join(fresh) + " are in Horizon now.", icon)
    return fresh


def after(code, seconds, begin, name):
    """An app has ended: what it installed gets its place, and what kept it from starting is said."""
    if new():
        return
    if int(code) == 0 or int(seconds) > 25:
        return
    said = desk.said(LOG, begin)
    lost = re.search(r"Library (\S+?) \(which is needed by .*?\) not found", said)
    if lost:
        desk.tell(f"“{name}” did not start", f"It needs {lost[1]}, which did not come with it. Look for an installer of this app: it brings all of its parts.", app=HANDLER)
    elif "Unhandled exception" in said or "unhandled page fault" in said or int(code) in (3, 5, 134, 139):
        desk.tell(f"“{name}” quit unexpectedly", "Windows apps run through Wine, which does not know this one well enough yet. A newer or an older version of the app may work.", app=HANDLER)


# ---- removing -----------------------------------------------------------------------------------------------------------------------
def remove(app, far=None):
    """An installed app leaves by its own uninstaller; one that was opened from a folder only leaves the launcher."""
    entry = desk.entries("windows").get(app)
    if not entry:
        return "gone"
    exe = inside_entry(entry)
    if not entry["file"].lower().endswith(".lnk") or not exe:
        desk.leave(app)
        return "entry"
    root = "Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall"
    folder = exe.parent
    for file, top in (("system.reg", root), ("system.reg", "Software\\Wow6432Node" + root[8:]), ("user.reg", root)):
        for values in read(file, top + "\\").values():
            command = values.get("UninstallString", "")
            hints = [values.get(k, "") for k in ("InstallLocation", "DisplayIcon", "UninstallString")]
            near = any((p := inside(h.split(",")[0].split('" ')[0])) and (p == folder or p.is_relative_to(folder) or (p.is_dir() and folder.is_relative_to(p))) for h in hints if ":" in h)
            if command and (near or values.get("DisplayName", "").lower().startswith(entry["name"].lower())):
                wine("cmd", "/c", command.replace("MsiExec.exe /I", "MsiExec.exe /X"))
                subprocess.run(["wineserver", "-w"], env=environment(), timeout=600, check=False)
                if not exe.exists():
                    Path(entry["file"]).unlink(missing_ok=True)
                    desk.leave(app)
                scan()
                return "removed" if not exe.exists() else "kept"
    desk.leave(app)
    Path(entry["file"]).unlink(missing_ok=True)
    return "entry"


def status():
    return {"ready": ready(), "engine": f"Wine {version()}", "disk": desk.used(PLACE), "running": awake(), "download": 0,
            "apps": sum(not e["hidden"] for e in desk.entries("windows").values())}


def attempt():
    """For dynos-check: does it work? Before it is set up only what runs it is tried."""
    if not ready():
        return bool(version()), "Not set up yet: that happens when the first Windows app is opened."
    out = subprocess.run(sheltered(["wine", "cmd", "/c", "ver"]), env=environment(), capture_output=True, text=True, errors="replace", timeout=120)
    return "Windows" in out.stdout, f"Wine {version()} started a program."


def stop():
    if awake():
        subprocess.run(["wineserver", "-k"], env=environment(), timeout=30, check=False)


def clear():
    stop()
    for app in desk.entries("windows"):
        desk.leave(app)
    shutil.rmtree(PLACE, ignore_errors=True)
    (desk.STATE / "windows.json").unlink(missing_ok=True)
