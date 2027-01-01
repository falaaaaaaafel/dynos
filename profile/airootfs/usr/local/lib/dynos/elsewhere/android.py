"""Android apps, through APKLayer: Android's own libraries on this kernel, each app in a window of its own, no virtual machine and
no container. Apps that are only for ARM are translated. The Android part is fetched when the first app is opened."""
import contextlib
import json
import os
import re
import shutil
import subprocess
import tempfile
from pathlib import Path

import desk
from desk import Problem

NAME, HANDLER = "Android", "dynos-android"
PLACE = desk.DATA / "apklayer"
LOG = desk.STATE / "android.log"
PARTS = json.loads(Path("/usr/share/dynos/android.json").read_text()) if Path("/usr/share/dynos/android.json").exists() else {}


def tool(*command, far=None, **more):
    """APKLayer's own command. Gives its code and what it said."""
    LOG.parent.mkdir(parents=True, exist_ok=True)
    going = subprocess.Popen(["apklayer", *map(str, command)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, text=True, errors="replace", start_new_session=True, **more)
    said = []
    for row in going.stdout:
        said.append(row)
        if far:
            far(row)
    with LOG.open("a") as log:
        log.writelines([f"$ apklayer {' '.join(map(str, command))}\n", *said])
    return going.wait(), "".join(said)


def ready():
    return (PLACE / "dynos-ready").exists()


def set_up(far):
    files, done = [], 0
    for part in (PARTS["java"], PARTS["runtime"]):
        files.append(desk.fetch(part["url"], desk.CACHE / Path(part["url"]).name, lambda p, w=None: far((done + (p or 0) * part["size"]) / total() * 0.7, w), sha256=part["sha256"],
                                length=part["size"] + part["room"], what="The Android part"))
        done += part["size"]
    # Java is only needed here: APKLayer makes its own of it, smaller and with the classes of Android in it, and that is what apps run on.
    java = desk.CACHE / "android-java"
    shutil.rmtree(java, ignore_errors=True)
    java.mkdir(parents=True)
    subprocess.run(["tar", "-xzf", files[0], "-C", java, "--strip-components=1"], check=True)
    steps = iter(range(1, 60))
    code, said = tool("setup", "--bundle", files[1], far=lambda row: far(min(0.98, 0.7 + next(steps, 60) * 0.005), "Setting up"), env={**os.environ, "APKLAYER_NATIVE_JAVA": str(java / "bin/java")})
    for file in files:
        file.unlink(missing_ok=True)
    if not code and not next(PLACE.glob("**/native/jdk/apklayer-stamp"), None):      # it could not: then with the one that was fetched
        shutil.rmtree(PLACE / "java", ignore_errors=True)
        java = java.rename(PLACE / "java")
        tool("config", "set", "java", java / "bin/java")
    else:
        shutil.rmtree(java, ignore_errors=True)
    if code:
        raise Problem(f"Android apps could not be set up. What happened is in {LOG}.")
    tool("instance", "idle-stop", "default", "on")            # nothing stays in the memory when the last app is closed
    (PLACE / "dynos-ready").write_text(part["sha256"])
    suit()


def suit():
    """Light or dark as the desktop. The bar with Back is ours: the title bar has none, and an app needs it."""
    now = {"night": "yes" if desk.dark() else "no"}
    if desk.remember("android") != now:
        for key, value in now.items():
            tool("settings", "set", key, value)
        desk.remember("android", now)


def total(what="size"):
    return PARTS["runtime"][what] + PARTS["java"][what]


def to_download():
    return 0 if ready() or not PARTS else total()


def set_up_first(name):
    if not shutil.which("apklayer") or not PARTS:
        raise Problem("APKLayer, which runs Android apps, is not there. Update dynOS, then try again.")
    if ready():
        return True
    return desk.window(f"To open “{name}”, dynOS needs its Android part", f"Android's own libraries, free software. {desk.size(to_download())} to download, about {desk.size(total('room'))} on the disk. This happens once.",
                       "Download", set_up, icon=HANDLER, app=HANDLER)


def look_into(file):
    """What an install would add: {package, label, version, icon}."""
    with tempfile.TemporaryDirectory() as folder:
        icon = Path(folder) / "icon.png"
        out = subprocess.run(["apklayer", "inspect", str(file), str(icon)], capture_output=True, text=True, errors="replace")
        facts = dict(re.findall(r"^(\w+)[\t=](.*)$", out.stdout, re.M))
        if out.returncode or not facts.get("package"):
            raise Problem(f"“{file.name}” is not a whole Android app. Download it again.")
        return {**facts, "icon": icon.read_bytes() if icon.exists() else b""}


def icon_of(file):
    with contextlib.suppress(Problem, OSError):
        return look_into(file)["icon"] if shutil.which("apklayer") and ready() else b""
    return b""


def entry_of(package):
    return f"dynos-android-{desk.slug(package)}"


def installed():
    """{package: name} of the apps that a person installed."""
    found = {}
    for row in subprocess.run(["apklayer", "list", "--tsv"], capture_output=True, text=True).stdout.splitlines():
        cells = row.split("\t")
        if len(cells) > 6 and cells[6] not in ("true", "1", "system"):
            found[cells[0]] = cells[1]
    return found


def enter(package, name, icon=b""):
    """Our entry in the place of APKLayer's: the same for all apps from elsewhere, with a way out."""
    app = entry_of(package)
    own = desk.ENTRIES / f"apklayer-{package}.desktop"
    types = re.search(r"^MimeType=(.*)$", own.read_text(), re.M) if own.exists() else None
    if own.exists():
        own.unlink()
    picture = desk.picture(app, icon) if icon else str(desk.ICONS / f"{app}.png") if (desk.ICONS / f"{app}.png").exists() else ""
    desk.enter(app, name, "android", package, window=package, icon=picture, types=tuple(t for t in (types[1].split(";") if types else []) if t)[:40])
    return app


REASONS = (("downgrade", "A newer version of this app is installed. Remove it first to go back to this one."), ("signer", "It is signed by someone else than the one that is installed. Remove that one first, if you trust this file."),
           ("space", "There is not enough room on the disk."), ("not an installable", "The file is not a whole Android app. Download it again."))


def open_file(file, more=()):
    file = Path(file).resolve()
    if not set_up_first(file.stem):
        return None
    facts = look_into(file)
    name, package = facts.get("label") or file.stem, facts["package"]
    old = package in installed()
    app = entry_of(package)
    icon = desk.picture(app, facts["icon"]) or HANDLER

    def install(far):
        steps = iter(range(1, 90))
        far(0.05, "Installing")
        code, said = tool("install", file, far=lambda row: far(min(0.95, 0.05 + next(steps, 90) * 0.01), "Installing"))
        if code:
            raise Problem(next((words for key, words in REASONS if key in said.lower()), f"“{name}” could not be installed. What happened is in {LOG}."))
    if not desk.window(f"{'Update' if old else 'Add'} “{name}”{'' if old else ' to dynOS'}?", f"Version {facts.get('versionName') or facts.get('version', '?')}, for Android. It goes into Horizon.", "Update and Open" if old else "Add and Open",
                       install, icon=icon, app=HANDLER):
        return None
    enter(package, name, facts["icon"])
    return ["apklayer", "run", package], desk.HOME


def run(app, files):
    entry = desk.entries("android").get(app)
    if not entry:
        raise Problem("This app is not installed any more.")
    suit()
    return (["apklayer", "open", entry["file"], files[0]] if files else ["apklayer", "run", entry["file"]]), desk.HOME


def start(command, folder, name):
    os.chdir(folder)
    desk.become("android", name, command, dict(os.environ), LOG)


def after(code, seconds, begin, name):
    here = installed()
    known = {e["file"]: a for a, e in desk.entries("android").items()}
    for package, label in here.items():           # a store may have brought others, or taken some away
        if package not in known:
            enter(package, label)
            desk.notify(label, "It is in Horizon now.", HANDLER)
    for package, app in known.items():
        if here and package not in here:
            desk.leave(app)
    if int(code) and int(seconds) < 60:
        desk.tell(f"“{name}” did not open", "It asks Android for something that dynOS cannot give it yet. A newer or an older version of the app may work.", app=HANDLER)


def remove(app, far=None):
    entry = desk.entries("android").get(app)
    if entry:
        tool("uninstall", entry["file"])
        desk.leave(app)
    return "removed"


def remove_words(entry):
    return "The app and everything it keeps for itself are deleted for good."


def awake():
    return subprocess.run(["pgrep", "-u", str(os.getuid()), "-x", "apklayer-shell"], capture_output=True).returncode == 0


def status():
    return {"ready": ready(), "engine": "APKLayer " + PARTS.get("version", ""), "disk": desk.used(PLACE), "running": awake(), "download": to_download(), "apps": len(desk.entries("android"))}


def attempt():
    if not ready():
        return bool(shutil.which("apklayer")), "Not set up yet: that happens when the first Android app is opened."
    return subprocess.run(["apklayer", "setup", "--check"], capture_output=True).returncode == 0, "The Android part is complete."


def stop():
    if awake():
        tool("stop")


def clear():
    tool("remove-all", "--yes")
    for app in desk.entries("android"):
        desk.leave(app)
