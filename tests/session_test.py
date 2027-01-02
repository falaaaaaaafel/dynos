#!/usr/bin/env python3
"""Logs in to a made-up dynOS in a folder: a small script is Hyprland, others are what dynos-session starts.
usage: session_test.py     The real session is tried in the virtual machine (tests/qemu/installed.sh)."""
import os, shutil, socket, subprocess, sys, tempfile, time
from pathlib import Path

SESSION = Path(__file__).resolve().parents[1] / "profile/airootfs/usr/local/bin/dynos-session"; failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

box = Path(tempfile.mkdtemp(prefix="dynos-session-")); tools, runtime, said = box / "tools", box / "run", box / "said"
tools.mkdir(); (runtime / "hypr").mkdir(parents=True)
def tool(name, text): (tools / name).write_text("#!/bin/bash\n" + text + "\n"); (tools / name).chmod(0o755)
for name in ("bash-install", "cmp", "cp", "pacman"): tool(name, "exit 0")
for name in ("hypridle", "kdeconnectd", "systemctl"): tool(name, f'echo "{name} $*" >> {box}/started')
tool("dbus-update-activation-environment", f'echo "$HYPRLAND_INSTANCE_SIGNATURE $WAYLAND_DISPLAY $(date +%s.%N)" >> {said}')
tool("hyprctl", f'[[ -e {box}/drawing && $HYPRLAND_INSTANCE_SIGNATURE == new ]] && echo "Monitor eDP-1 (ID 0):"')
tool("start-hyprland", f'"{sys.executable}" -B "{box}/compositor.py"; sleep 4')
(box / "compositor.py").write_text(f'''import pathlib, socket, time
run = pathlib.Path("{runtime}"); one = run / "hypr/new"; time.sleep(0.4); one.mkdir()
for path in (one / ".socket.sock", run / "wayland-1"): path.unlink(missing_ok=True); socket.socket(socket.AF_UNIX).bind(str(path))
(one / "hyprland.lock").write_text("42\\nwayland-1\\n"); time.sleep(0.5); pathlib.Path("{box}/drawing").touch(); pathlib.Path("{box}/since").write_text(str(time.time()))''')
def login(crashed):
    """What the background apps are told, and how long after the desktop could draw."""
    for p in (said, box / "drawing", box / "since", box / "started"): p.unlink(missing_ok=True)
    for p in (runtime / "hypr").iterdir(): shutil.rmtree(p)
    (runtime / "wayland-0").unlink(missing_ok=True)
    if crashed:                                 # Hyprland leaves its folder behind when it crashes; and another program had wayland-0
        old = runtime / "hypr/old"; old.mkdir()
        for path in (old / ".socket.sock", runtime / "wayland-0"): socket.socket(socket.AF_UNIX).bind(str(path))
    env = dict(os.environ, PATH=f"{tools}:/usr/bin", HOME=str(box / "home"), XDG_RUNTIME_DIR=str(runtime))
    for name in ("XDG_CONFIG_HOME", "XDG_STATE_HOME", "XDG_DATA_HOME", "HYPRLAND_INSTANCE_SIGNATURE", "WAYLAND_DISPLAY"): env.pop(name, None)
    (box / "home/.config/quickshell/dynoshell").mkdir(parents=True, exist_ok=True); subprocess.run(["/bin/bash", str(SESSION)], env=env, capture_output=True)
    words = said.read_text().split() if said.exists() else ["", "", "0"]
    return words[0], words[1], float(words[2]) - float((box / "since").read_text())
one = login(False); ok("the first login: the desktop starts in the new Hyprland", one[:2] == ("new", "wayland-1"), one)
ok("and as soon as it draws", 0 <= one[2] < 1, one)
def started(): return [l.strip() for l in (box / "started").read_text().splitlines()]
def phones(): return [l for l in started() if "tetherd" in l or "kdeconnect" in l]
conf = box / "home/.config"; [(conf / d).mkdir() for d in ("tether", "kdeconnect")]      # left over from an older dynOS, which had both
(conf / "tether/known_hosts.json").write_text('{\n  "1a2b": "iPhone"\n}'); (conf / "kdeconnect/trusted_devices").write_text("[f00d]\nname=Pixel\n"); login(False)
ok("nothing runs for a phone, whatever an older dynOS left behind", "hypridle" in started() and phones() == [], started())
several = [login(True)[:2] for _ in range(6)]
ok("after a crash of Hyprland: not in the one that is gone", set(several) == {("new", "wayland-1")}, several)
# A newer island: the two that were put aside last stay, and what is not an island stays whatever its age.
aside = box / "home/.local/state/dynoshell/backups"; old = [f"dynoshell-2026123{i // 3}-0{i}0000-{9 - i}" for i in range(4)]; mine = "hyprland-20200101-000000-1"
for name in (*old, mine): (aside / name / "scripts").mkdir(parents=True); os.utime(aside / name, (0, 0))
for name in ("bash", "sh"): tool(name, "exit 0")
tool("cmp", "exit 1"); login(False); left = sorted(p.name for p in aside.iterdir())
ok("of the islands from before the newest two stay, and nobody's own files go", left == sorted([*old[-2:], mine]), left)
shutil.rmtree(box); sys.exit(bool(failed))
