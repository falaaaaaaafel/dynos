"""macOS in a virtual machine: not native, and only for Mac apps that Darling cannot open. Reims vGPU does the work (QEMU with a
graphics card for macOS); it fetches macOS from Apple itself. dynOS brings nothing of Apple's: the person agrees to Apple's licence,
and installs macOS in the window. Nothing of it runs or lies in the memory while it is closed."""
import json
import os
import shutil
import subprocess
from pathlib import Path

import desk
from desk import Problem

PLACE = desk.OURS / "mac/vm"
CTL = PLACE / "bin/reims-ctl"
PARTS = json.loads(Path("/usr/share/dynos/mac.json").read_text()).get("vm", {}) if Path("/usr/share/dynos/mac.json").exists() else {}
MACHINE, SYSTEM = "dynos", "sequoia"              # the newest macOS for a Mac of 2019 with four cores
LICENCE = "https://www.apple.com/legal/sla/"


def ctl(*command):
    return subprocess.run([str(CTL), *command], capture_output=True, text=True)


def machine():
    """"none", "stopped", "running"."""
    if not CTL.exists():
        return "none"
    row = next((r for r in ctl("list").stdout.splitlines() if r.split()[:1] == [MACHINE]), "")
    return "none" if not row else "running" if "running" in row.lower() else "stopped"


def memory():
    """Half of the computer's, but no less than 3 GB: macOS does not get along with less, and Linux needs the rest."""
    whole = os.sysconf("SC_PAGE_SIZE") * os.sysconf("SC_PHYS_PAGES") / 2**30
    if whole < 6.5:
        raise Problem("This computer has too little memory for macOS in a virtual machine: 7 GB are needed.")
    return f"{max(3, round(whole / 2))}G"


def fetch(far):
    file = desk.fetch(PARTS["url"], desk.CACHE / Path(PARTS["url"]).name, lambda p, w=None: far((p or 0) * 0.9, w), sha256=PARTS["sha256"], length=PARTS["size"] * 4, what="Reims vGPU")
    far(None, "Unpacking")
    shutil.rmtree(PLACE, ignore_errors=True)
    PLACE.mkdir(parents=True)
    if subprocess.run(["tar", "-xzf", str(file), "-C", str(PLACE), "--strip-components=1", "--no-same-owner"], capture_output=True).returncode:
        raise Problem("The virtual machine could not be unpacked. Check that the disk has room, then try again.")
    file.unlink()


def make(far):
    if not CTL.exists():
        fetch(far)
    far(None, "Fetching macOS from Apple")
    done = ctl("create", MACHINE, "--macos", SYSTEM, "--memory", memory())
    if done.returncode:
        raise Problem("The virtual machine could not be made: " + (done.stderr.strip().splitlines() or ["no reason was given."])[-1])


def open_vm(file=None):
    """Starts the machine, or offers to make it. An app that is to be opened there goes in on a disc named Files."""
    if not PARTS or not Path("/dev/kvm").exists():
        raise Problem("A virtual machine is not possible on this computer: its processor or its settings do not allow it.")
    if machine() == "none" and not desk.window(
            "Set up macOS in a virtual machine?", f"It is slower than an app that runs on dynOS itself, and takes half of the memory while it is open. {desk.size(PARTS['size'])} from its makers and about 1 GB from Apple now, 15 GB while macOS installs, "
            f"and about 40 GB on the disk. macOS belongs to Apple: read its licence at {LICENCE} and go on only if you agree to it. You install it yourself in the window that opens.",
            "I Agree, Set It Up", make, icon="dynos-mac", app="dynos-mac"):
        return None
    if file:
        ctl("send", MACHINE, str(file))
    return [str(CTL), "start", MACHINE], desk.HOME


def status():
    return {"ready": machine() not in ("none",), "engine": "Reims vGPU, a virtual machine", "disk": desk.used(PLACE) + desk.used(desk.DATA / "reims-ctl"), "running": machine() == "running", "download": 0 if CTL.exists() else PARTS.get("size", 0)}
