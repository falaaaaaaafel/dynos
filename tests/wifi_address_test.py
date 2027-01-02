#!/usr/bin/env python3
"""Another address for each Wi-Fi network (usr/share/dynos/iwd/main.conf): does iwd read that file? The real iwd is asked, with nowhere to
keep its state, so that it ends after reading its settings and before it looks for a Wi-Fi chip. Whether the chip takes the address is
only seen on the Mac."""
import os, re, shutil, subprocess, sys, tempfile
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../profile/airootfs/usr")
IWD, failed = "/usr/lib/iwd/iwd", 0


def check(name, good, detail=""):
    global failed
    failed += not good
    print(("OK    " if good else "FAIL  ") + name + (f": {detail}" if not good else ""), flush=True)


with open(os.path.join(ROOT, "lib/systemd/system/iwd.service.d/dynos.conf")) as f:
    folders = re.search(r"^Environment=CONFIGURATION_DIRECTORY=(\S+)$", f.read(), re.M)
check("the folder of this computer comes before ours", folders and folders[1] == "/etc/iwd:/usr/share/dynos/iwd", folders)
with open(os.path.join(ROOT, "share/dynos/iwd/main.conf")) as f:
    words = [line.strip() for line in f if line.strip() and not line.startswith("#")]
check("our file says one thing", words == ["[General]", "AddressRandomization=network"], words)
if os.path.exists(IWD):
    with open(IWD, "rb") as f:
        program = f.read()
    check("iwd knows the word", b"\0AddressRandomization\0" in program)
    with tempfile.TemporaryDirectory(prefix="dynos-iwd-") as work:
        def asks():
            at = folders[1].replace("/etc/iwd", work).replace("/usr/share", os.path.realpath(os.path.join(ROOT, "share")))
            done = subprocess.run([IWD], env={**os.environ, "CONFIGURATION_DIRECTORY": at, "STATE_DIRECTORY": "/dev/null/none"}, capture_output=True, text=True, timeout=20)
            return re.findall(r"Loaded configuration from (\S+)", done.stderr), done.stderr
        found, said = asks()
        if "support" in said and not found:
            print("NOT TESTED: iwd itself: the kernel gives its crypto to root only")
        else:
            check("iwd reads our file", len(found) == 1 and found[0].endswith("/dynos/iwd/main.conf"), said)
            with open(work + "/main.conf", "w") as f:
                f.write("[General]\nAddressRandomization=disabled\n")
            found, said = asks()
            check("... and that of this computer where there is one", found == [work + "/main.conf"], said)
else:
    print("NOT TESTED: iwd itself, it is not here")
# systemd sets the same word for ConfigurationDirectory=iwd of iwd.service; the one of the unit has to win.
if shutil.which("systemd-run") and subprocess.run(["systemctl", "--user", "is-system-running"], capture_output=True, text=True).stdout.strip() in ("running", "degraded"):
    with tempfile.TemporaryDirectory(prefix="dynos-iwd-", dir=os.path.expanduser("~/.config")) as work:
        done = subprocess.run(["systemd-run", "--user", "--pipe", "--wait", "--quiet", "-p", "ConfigurationDirectory=" + os.path.basename(work), "-p", "Environment=CONFIGURATION_DIRECTORY=" + folders[1],
                               "sh", "-c", 'echo "$CONFIGURATION_DIRECTORY"'], capture_output=True, text=True)
    check("systemd gives it our folders", done.stdout.strip() == folders[1], done.stdout + done.stderr)
else:
    print("NOT TESTED: what systemd gives it, there is no systemd of a person here")
sys.exit(1 if failed else 0)
