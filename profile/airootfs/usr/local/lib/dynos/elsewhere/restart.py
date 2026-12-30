"""The way that always works for a Mac app: macOS itself, which is still on this disk. The app goes onto the exFAT partition that
both systems read, with a note beside it, and the Mac starts macOS as it does whenever ⌥ is not held. There mac/open-from-dynos.command
has set up what reads the note and opens the app."""
import contextlib
import json
import os
import shutil
import subprocess
import tempfile
import time
from pathlib import Path

import desk
from desk import Problem

FOLDER = "dynOS/Open in macOS"


def shared():
    """Where the exFAT partition of the inner disk is mounted, mounting it if need be; None without one."""
    out = subprocess.run(["lsblk", "-Jpo", "PATH,FSTYPE,MOUNTPOINT,RM,SIZE,FSAVAIL", "-b"], capture_output=True, text=True).stdout

    def rows(all_):
        for row in all_:
            yield row
            yield from rows(row.get("children") or [])
    for row in rows(json.loads(out or '{"blockdevices": []}')["blockdevices"]):
        if row.get("fstype") == "exfat" and not row.get("rm"):
            if row.get("mountpoint"):
                return Path(row["mountpoint"])
            subprocess.run(["udisksctl", "mount", "-b", row["path"], "--no-user-interaction"], capture_output=True)
            there = subprocess.run(["findmnt", "-no", "TARGET", row["path"]], capture_output=True, text=True).stdout.strip()
            return Path(there) if there else None
    return None


@contextlib.contextmanager
def packed(file):
    """The app as one file: an .app is a folder with links in it, which neither exFAT nor a disc knows, so it becomes a .zip."""
    if not file.is_dir():
        yield file
        return
    with tempfile.TemporaryDirectory(dir=desk.HOME) as box:
        one = Path(box) / (file.name + ".zip")
        if subprocess.run(["bsdtar", "--format", "zip", "-cf", str(one), "-C", str(file.parent), file.name], capture_output=True).returncode:
            raise Problem(f"“{file.name}” could not be packed for macOS.")
        yield one


def hand_over(file, to):
    """Copies the app and writes the note."""
    folder = to / FOLDER
    folder.mkdir(parents=True, exist_ok=True)
    for old in folder.iterdir():                  # what was handed over before has been opened, or never will be
        shutil.rmtree(old) if old.is_dir() else old.unlink()
    room = desk.used(file) * 1.05 + 50e6
    if shutil.disk_usage(to).free < room:
        raise Problem(f"The partition that macOS reads too has no room for it: {desk.size(room)} are needed.")
    with packed(file) as one:
        name = one.name
        shutil.copyfile(one, folder / name)
    note = folder / "open.json.new"
    note.write_text(json.dumps({"open": name, "from": "dynOS", "time": int(time.time())}))
    note.replace(folder / "open.json")
    os.sync()
    return folder / name


def open_in_macos(file, why=""):
    file = Path(file).absolute()
    to = shared()
    if not to:
        raise Problem("There is no partition that both dynOS and macOS can read. Make one with Disk Utility in macOS (ExFAT, 8 GB or more), then try again.")
    if desk.window(f"Open “{file.stem}” in macOS?", (why + " " if why else "") + "The Mac restarts into macOS and opens it there. Save your work first. To come back, restart and hold ⌥ until the disks appear, then choose dynOS.",
                   "Restart into macOS", lambda far: (far(None, "Copying"), hand_over(file, to)), icon="dynos-mac", app="dynos-mac"):
        subprocess.run(["systemctl", "reboot"], check=False)
