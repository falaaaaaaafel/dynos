"""What this computer can do, and how a render stays behind the work in front."""
import ctypes
import functools
import glob
import json
import os
import shutil
import subprocess

SLICE = "background-render.slice"                              # etc/systemd/user: idle beside the desktop, and not all of the memory


def threads():
    return max(1, len(os.sched_getaffinity(0)))


@functools.lru_cache(None)
def card():
    """The render node of an Intel graphics processor; None if there is none."""
    if os.environ.get("DYNOS_RENDER_CARD"):                     # for tests
        return os.environ["DYNOS_RENDER_CARD"]
    for node in sorted(glob.glob("/sys/class/drm/renderD*")):
        try:
            with open(node + "/device/vendor", encoding="ascii") as file:
                if file.read().strip() == "0x8086" and os.access("/dev/dri/" + os.path.basename(node), os.R_OK | os.W_OK):
                    return "/dev/dri/" + os.path.basename(node)
        except OSError:
            pass
    return None


PATIENCE = float(os.environ.get("DYNOS_RENDER_PATIENCE", 60))  # seconds without a new picture, then a graphics processor is given up


def step_back():
    """This program and all it starts give way to everything else. A program that asks for less may always do so."""
    try:
        os.sched_setscheduler(0, os.SCHED_IDLE, os.sched_param(0))
    except OSError:
        os.nice(19)
    try:                                                        # ioprio_set(this process, 0, idle)
        ctypes.CDLL(None, use_errno=True).syscall(251, 1, 0, 3 << 13)
    except (OSError, AttributeError):
        pass
    try:
        with open("/proc/self/oom_score_adj", "r+", encoding="ascii") as file:
            if int(file.read()) < 600:                          # short of memory, the system ends a render before an app
                file.seek(0)
                file.write("600")
    except (OSError, ValueError):
        pass


def go_behind(command):
    """Runs the command again in the slice for renders. Comes back if there is no such place, as in a container."""
    if os.environ.get("DYNOS_RENDER_BEHIND"):
        return step_back()
    os.environ["DYNOS_RENDER_BEHIND"] = "1"
    bus = os.path.join(os.environ.get("XDG_RUNTIME_DIR", "/nowhere"), "systemd/private")
    if shutil.which("systemd-run") and os.path.exists(bus):
        scope = ["systemd-run", "--user", "--scope", "--quiet", "--collect", "--slice=" + SLICE]
        if subprocess.run([*scope, "true"], capture_output=True, timeout=10, check=False).returncode == 0:
            os.execvp(scope[0], [*scope, "--", *command])
    return step_back()


# ---- what failed here before is not tried again ---------------------------------------------------------------------------

class Memory:
    """Which ways of encoding work on this computer, kept until ffmpeg, the driver or the kernel changes."""
    def __init__(self):
        self.path = os.path.join(os.environ.get("XDG_CACHE_HOME") or os.path.expanduser("~/.cache"), "dynos", "render.json")
        self.stand = {"kernel": os.uname().release, "card": card()}
        for name, at in (("ffmpeg", shutil.which("ffmpeg")), ("driver", "/usr/lib/dri/iHD_drv_video.so"), ("sync", "/usr/lib/libmfxhw64.so.1")):
            try:
                self.stand[name] = int(os.stat(at).st_mtime) if at else 0
            except OSError:
                self.stand[name] = 0
        try:
            with open(self.path, encoding="utf-8") as file:
                kept = json.load(file)
            self.failed = kept["failed"] if kept.get("stand") == self.stand else {}
        except (OSError, ValueError, KeyError):
            self.failed = {}

    def forget(self, way, why):
        self.failed[way] = why
        try:
            os.makedirs(os.path.dirname(self.path), exist_ok=True)
            with open(self.path + ".new", "w", encoding="utf-8") as file:
                json.dump({"stand": self.stand, "failed": self.failed}, file, indent=1)
            os.replace(self.path + ".new", self.path)
        except OSError:
            pass
