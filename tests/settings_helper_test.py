#!/usr/bin/env python3
"""The two small programs behind Touch ID and Keyboard Light in Constants: usr/local/lib/dynos/settings (as root, through
pkexec) and usr/local/lib/dynos/keylight. Everything happens in a folder of this test: no file of the computer, no service and no
lamp is touched."""
import contextlib, importlib.machinery, importlib.util, io, os, re, shutil, stat, subprocess, sys, tempfile, xml.etree.ElementTree as xml

HERE = os.path.dirname(os.path.abspath(__file__))
AIROOTFS = os.path.join(HERE, "../profile/airootfs")
HELPER, KEYLIGHT = (os.path.join(AIROOTFS, "usr/local/lib/dynos", name) for name in ("settings", "keylight"))
sys.dont_write_bytecode = True

loader = importlib.machinery.SourceFileLoader("settings", HELPER)
settings = importlib.util.module_from_spec(importlib.util.spec_from_loader("settings", loader))
loader.exec_module(settings)

failed = 0


def check(name, good, detail=""):
    global failed
    failed += not good
    print(("OK    " if good else "FAIL  ") + name + (f": {detail}" if not good else ""))


work = tempfile.TemporaryDirectory()
root = work.name
settings.ROOT = root
ran = []
settings.run = lambda *command: ran.append(" ".join(command))


def write(path, text, mode=0o644):
    path = os.path.join(root, path.lstrip("/"))
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "w") as f:
        f.write(text)
    os.chmod(path, mode)


def read(path):
    with open(os.path.join(root, path.lstrip("/"))) as f:
        return f.read()


def ask(*words):
    """What the program does with these words: 0, 2 for words it does not know, or why it refused."""
    ran.clear()
    with contextlib.redirect_stderr(io.StringIO()):
        try:
            return settings.main(list(words))
        except (settings.Refused, OSError) as error:
            return str(error)


# ---- only its own words ----
before = sorted(os.listdir(root))
for words in ([], ["touch-id"], ["touch-id", "use", "login", "on"], ["touch-id", "use", "sudo", "maybe"], ["touch-id", "use", "../sudo", "on"],
              ["touch-id", "remove", "any"], ["touch-id", "remove", "right-thumb; reboot"], ["keyboard-light", "off-after", "7"],
              ["keyboard-light", "off-after", "-1"], ["keyboard-light", "off-after", "5", "more"], ["touch-id", "use", "sudo", "on", "/etc/shadow"],
              ["charging"], ["charging", "50"], ["charging", "care", "now"]):
    check("unknown words do nothing: " + " ".join(words), ask(*words) == 2 and not ran and sorted(os.listdir(root)) == before)

# ---- when the keys go dark ----
LIGHT = "# Notes that stay.\nenabled = true\n# 5000 to 3600000 ms.\nidle_timeout_ms = 30000\n"
write("/etc/kait2en/kbd-backlight.toml", LIGHT, 0o640)
check("after a minute", ask("keyboard-light", "off-after", "60") == 0 and read("/etc/kait2en/kbd-backlight.toml") == LIGHT.replace("30000", "60000"), read("/etc/kait2en/kbd-backlight.toml"))
check("... and the program starts anew", ran == ["systemctl reset-failed t2-kbd-backlight.service", "systemctl restart t2-kbd-backlight.service"], ran)
check("... with the rights it had", stat.S_IMODE(os.stat(root + "/etc/kait2en/kbd-backlight.toml").st_mode) == 0o640)
check("how the battery charges", ask("charging", "hold") == 0 and read("/var/lib/dynos/charging") == "hold\n" and ran[-1] == "systemctl restart dynos-charging.service", ran)
ask("keyboard-light", "off-after", "never")
check("never", "enabled = false" in read("/etc/kait2en/kbd-backlight.toml") and "60000" in read("/etc/kait2en/kbd-backlight.toml"))
ask("keyboard-light", "off-after", "5")
check("... and again after five seconds", "enabled = true" in read("/etc/kait2en/kbd-backlight.toml") and "idle_timeout_ms = 5000" in read("/etc/kait2en/kbd-backlight.toml"))
write("/etc/kait2en/kbd-backlight.toml", "")
ask("keyboard-light", "off-after", "10")
check("an empty file gets both words", read("/etc/kait2en/kbd-backlight.toml") == "enabled = true\nidle_timeout_ms = 10000\n", read("/etc/kait2en/kbd-backlight.toml"))

# ---- what the firewall lets in ----
OPEN = "/var/lib/dynos/firewall.nft"
for words in (["firewall"], ["firewall", "open"], ["firewall", "open", "0"], ["firewall", "open", "65536"], ["firewall", "open", "70-60"], ["firewall", "open", "22 }"],
              ["firewall", "open", "22\n"], ["firewall", "open", "\u0665"], ["firewall", "open", "1-2-3"], ["firewall", "open", "22", "23"], ["firewall", "maybe"]):
    check("no opening: " + repr(words[1:]), ask(*words) == 2 and not ran and not os.path.exists(root + OPEN))
check("a port is opened", ask("firewall", "open", "5173") == 0 and read(OPEN) == "add element inet dynos open { 5173 }\n" and ran == ["systemctl try-reload-or-restart dynos-firewall.service"], ran)
check("... and some more", ask("firewall", "open", "1714-1764") == 0 and ask("firewall", "open", "5173") == 0 and read(OPEN) == "add element inet dynos open { 1714-1764, 5173 }\n", read(OPEN))
check("one that is open in part", "already" in str(ask("firewall", "open", "1700-1720")) and not ran and "1700" not in read(OPEN))
check("a port is closed", ask("firewall", "close", "1714-1764") == 0 and read(OPEN) == "add element inet dynos open { 5173 }\n")
check("... only one that was opened", "not opened" in str(ask("firewall", "close", "80")))
check("none is left", ask("firewall", "close", "5173") == 0 and read(OPEN) == "")
with open(os.path.join(AIROOTFS, "usr/lib/systemd/system/dynos-firewall.service")) as f:
    unit = f.read()


def starts():
    """Whether the next start of the computer turns the firewall on: systemd's own answer to the condition of the unit."""
    said = re.search(r"^(ConditionPathExists=!)(/.*)$", unit, re.M)
    return subprocess.run(["systemd-analyze", "condition", said[1] + root + said[2]], capture_output=True).returncode == 0


analyze = shutil.which("systemd-analyze")
wanted = os.path.join(AIROOTFS, "usr/lib/systemd/system/multi-user.target.wants/dynos-firewall.service")
check("the firewall starts with the computer", os.path.islink(wanted) and os.path.exists(wanted) and (not analyze or starts()))
check("off", ask("firewall", "off") == 0 and os.path.exists(root + "/var/lib/dynos/firewall-off") and ran == ["systemctl stop dynos-firewall.service"])
check("... also after a restart", not analyze or not starts())
check("... and on again", ask("firewall", "on") == 0 and not os.path.exists(root + "/var/lib/dynos/firewall-off") and ran == ["systemctl start dynos-firewall.service"])
check("... also after a restart, with what was opened", not analyze or starts() and "firewall*.nft" in open(os.path.join(AIROOTFS, "usr/share/dynos/firewall.nft")).read())
check("the service knows the same files", "ConditionPathExists=!/var/lib/dynos/firewall-off\n" in unit and settings.OPENINGS.startswith("/var/lib/dynos/firewall"))

# ---- USB devices while the screen is locked: the same switch ----
with open(os.path.join(AIROOTFS, "usr/lib/systemd/system/dynos-usb-lock.service")) as f:
    unit = f.read()
wanted = os.path.join(AIROOTFS, "usr/lib/systemd/system/multi-user.target.wants/dynos-usb-lock.service")
check("USB: it starts with the computer", os.path.islink(wanted) and os.path.exists(wanted) and (not analyze or starts()))
check("USB: off", ask("usb-lock", "off") == 0 and ran == ["systemctl stop dynos-usb-lock.service"] and (not analyze or not starts()), ran)
check("USB: and on again", ask("usb-lock", "on") == 0 and ran == ["systemctl start dynos-usb-lock.service"] and (not analyze or starts()), ran)
for words in (["usb-lock"], ["usb-lock", "open", "1"], ["usb-lock", "on", "off"], ["usb-lock", "release"]):
    check(f"refused: {words}", ask(*words) == 2 and not ran)

# ---- where a finger is as good as the password ----
SUDO = "#%PAM-1.0\nauth\t\tinclude\t\tsystem-auth\naccount\t\tinclude\t\tsystem-auth\n"
WITH = SUDO.replace("auth\t\tinclude", settings.ASK + "\nauth\t\tinclude", 1)
GUARD = "auth       [success=ignore default=1] pam_succeed_if.so quiet tty =~ /dev/*\n"
GUARDED = WITH.replace(settings.ASK, GUARD + settings.ASK)
write("/etc/pam.d/sudo", SUDO)
check("without the module it is not turned on", "not on this Mac" in str(ask("touch-id", "use", "sudo", "on")) and read("/etc/pam.d/sudo") == SUDO)
write("/usr/lib/security/pam_fprintd.so", "")
check("sudo on: before the password", ask("touch-id", "use", "sudo", "on") == 0 and read("/etc/pam.d/sudo") == WITH, read("/etc/pam.d/sudo"))
check("... twice changes nothing", ask("touch-id", "use", "sudo", "on") == 0 and read("/etc/pam.d/sudo") == WITH)
ask("touch-id", "use", "sudo", "off")
off = read("/etc/pam.d/sudo")
active = [line for line in off.splitlines() if line.startswith("auth")]
check("sudo off: only the password", active == ["auth\t\tinclude\t\tsystem-auth"], off)
check("... the driver's update still finds its name", "pam_fprintd.so" in off)
check("... off twice changes nothing", ask("touch-id", "use", "sudo", "off") == 0 and read("/etc/pam.d/sudo") == off)
check("... and on again as it was", ask("touch-id", "use", "sudo", "on") == 0 and read("/etc/pam.d/sudo") == WITH, read("/etc/pam.d/sudo"))

# "Leave out the next rule when there is no terminal": left alone it would leave out the password.
write("/etc/pam.d/sudo", GUARDED)
ask("touch-id", "use", "sudo", "off")
active = [line for line in read("/etc/pam.d/sudo").splitlines() if line.startswith("auth")]
check("a rule that skips the finger goes with it", active == ["auth\t\tinclude\t\tsystem-auth"], read("/etc/pam.d/sudo"))
ask("touch-id", "use", "sudo", "on")
check("... and comes back with it", read("/etc/pam.d/sudo") == GUARDED, read("/etc/pam.d/sudo"))
FAR = GUARDED.replace("default=1", "default=2")
write("/etc/pam.d/sudo", FAR)
check("a rule that skips further is not touched", "by hand" in str(ask("touch-id", "use", "sudo", "off")) and read("/etc/pam.d/sudo") == FAR)
ALONE = "#%PAM-1.0\n" + settings.ASK + "\naccount required pam_permit.so\n"
write("/etc/pam.d/sudo", ALONE)
check("the last question is never taken out", "nothing would ask" in str(ask("touch-id", "use", "sudo", "off")) and read("/etc/pam.d/sudo") == ALONE)
NONE = "#%PAM-1.0\naccount required pam_permit.so\n"
write("/etc/pam.d/sudo", NONE)
check("rules without a password get no finger", "no password" in str(ask("touch-id", "use", "sudo", "on")) and read("/etc/pam.d/sudo") == NONE)

write("/usr/lib/pam.d/polkit-1", SUDO)
check("dialogs: from the rules of the package", ask("touch-id", "use", "dialogs", "on") == 0 and read("/etc/pam.d/polkit-1") == WITH and read("/usr/lib/pam.d/polkit-1") == SUDO)
BOTH = SUDO.replace("auth\t\tinclude", "-auth sufficient pam_dynos_touch.so\nauth\t\tinclude", 1)
write("/etc/pam.d/polkit-1", BOTH)
ask("touch-id", "use", "dialogs", "off")
check("the module that takes both at once goes too", not re.search(r"(?m)^-?auth.*pam_dynos_touch", read("/etc/pam.d/polkit-1")), read("/etc/pam.d/polkit-1"))
ask("touch-id", "use", "dialogs", "on")
check("... and comes back", read("/etc/pam.d/polkit-1") == BOTH, read("/etc/pam.d/polkit-1"))
check("no half-written file is left", not [f for f in os.listdir(root + "/etc/pam.d") if f.startswith(".")], os.listdir(root + "/etc/pam.d"))

# ---- a finger goes ----
CONF = "# Notes\nT2_TOUCHID_UID=auto\nT2_TOUCHID_BIND_USER=someone\nT2_TOUCHID_SOCKET=/run/x\n"
write("/etc/kait2en/t2-touchid.conf", CONF)
for who in (None, "0", "999", "x", "1000; reboot"):
    os.environ.pop("PKEXEC_UID", None)
    if who is not None:
        os.environ["PKEXEC_UID"] = who
    check(f"not for the account {who}", "person" in str(ask("touch-id", "remove", "right-thumb")) and not ran and read("/etc/kait2en/t2-touchid.conf") == CONF)
os.environ["PKEXEC_UID"] = "1234"
settings.pwd = type("P", (), {"getpwuid": staticmethod(lambda n: type("E", (), {"pw_name": f"person{n}"}))})
check("a finger of the one who asks", ask("touch-id", "remove", "left-thumb") == 0 and ran == ["fprintd-delete person1234 -f left-thumb"], ran)
check("... and it does not come back at the next start", read("/etc/kait2en/t2-touchid.conf") == CONF.replace("=someone", "=none"), read("/etc/kait2en/t2-touchid.conf"))

# ---- who may ----
policy = xml.parse(os.path.join(AIROOTFS, "usr/share/polkit-1/actions/id.dynos.settings.policy")).getroot()
rights = {}
for action in policy.iter("action"):
    notes = {n.get("key").rsplit(".", 1)[1]: n.text for n in action.iter("annotate")}
    check(action.get("id") + ": belongs to one word of this program", notes["path"] == "/usr/local/lib/dynos/settings" and action.get("id").endswith("." + notes["argv1"]), notes)
    rights[notes["argv1"]] = action.find("defaults/allow_active").text
check("the light is free, the fingers are for administrators", rights == {"keyboard-light": "yes", "charging": "yes", "firewall": "auth_admin", "usb-lock": "auth_admin", "touch-id": "auth_admin_keep"}, rights)
check("the program is one that root may run", os.access(HELPER, os.X_OK) and open(HELPER).readline() == "#!/usr/bin/python3 -I\n")

# ==== keylight: the lamp and the sensor are files, UPower and the session are small stand-ins ====
MOST = 512


def power(step):  # CIE 1976, as in the script and in KeyLight.js
    lightness = step * 100 / 16
    return ((lightness + 16) / 116) ** 3 if lightness > 8 else lightness / 903.3


LEVELS = [0] + [max(1, int(MOST * power(s) + 0.5)) for s in range(1, 17)]
lab = os.path.join(root, "light")
for name in ("lamp", "sensors/iio:device0", "bin", "run", "home"):
    os.makedirs(os.path.join(lab, name))
for name, text in {"lamp/max_brightness": f"{MOST}\n", "lamp/brightness": f"{MOST}\n", "sensors/iio:device0/in_illuminance_raw": "10\n", "sensors/iio:device0/in_illuminance_scale": "1.000000000\n"}.items():
    write("light/" + name, text)
write("light/bin/busctl", f'#!/bin/bash\necho "${{@: -1}}" > "{lab}/lamp/brightness"\necho "${{@: -1}}" >> "{lab}/sets"\n', 0o755)
write("light/bin/systemctl", f'#!/bin/bash\necho "$*" >> "{lab}/session"\n', 0o755)
env = dict(os.environ, PATH=f"{lab}/bin:/usr/bin", KEYLIGHT_LAMP=f"{lab}/lamp", KEYLIGHT_SENSORS=f"{lab}/sensors", KEYLIGHT_PAUSE="0.01",
           HOME=f"{lab}/home", XDG_RUNTIME_DIR=f"{lab}/run", LC_ALL="C")
env.pop("XDG_STATE_HOME", None)


def light(*words):
    return subprocess.run([KEYLIGHT, *words], env=env, capture_output=True, text=True).returncode


def lamp(value=None):
    if value is not None:
        write("light/lamp/brightness", f"{value}\n")
    return int(read("light/lamp/brightness"))


def sun(lux):
    write("light/sensors/iio:device0/in_illuminance_raw", f"{lux}\n")


walk = [lamp()]
while light("down") == 0 and lamp() != walk[-1]:
    walk.append(lamp())
check("down: sixteen steps to the dark", walk == LEVELS[::-1], walk)
walk = [lamp()]
while light("up") == 0 and lamp() != walk[-1]:
    walk.append(lamp())
check("up: the same steps to full light", walk == LEVELS, walk)
check("a value of the slider", light("set", "200") == 0 and lamp() == 200)
check("... nothing else", light("set", "9999") != 0 and light("set", "1;2") != 0 and light("set") == 2 and light("sideways") == 2 and lamp() == 200)

# The room.
lamp(MOST); sun(10)
check("on in a dark room: as bright as before", light("room", "on") == 0 and lamp() == MOST and "enable --now --quiet dynos-keylight.path" in read("light/session"))
lamp(0); light("room")
sun(5000); lamp(MOST); light("room")
check("it lights up in the sun: hardly any", lamp() == LEVELS[1], lamp())
light("room")
check("... its own change is not a wish", lamp() == LEVELS[1] and read("light/home/.local/state/dynos/keylight") == f"{MOST}\n")
lamp(0); light("room"); sun(173); lamp(LEVELS[1]); light("room")
check("a lit room, half way between the powers of ten: half the steps", lamp() == LEVELS[8], lamp())
lamp(0); light("room"); sun(10); lamp(LEVELS[8]); light("room")
check("the evening: all of what was chosen", lamp() == MOST, lamp())
lamp(LEVELS[6]); light("room")
check("a new brightness while it is lit is a wish", lamp() == LEVELS[6] and read("light/home/.local/state/dynos/keylight") == f"{LEVELS[6]}\n")
lamp(0); light("room"); light("up")
check("up from the dark is a wish as well", lamp() == LEVELS[1] and light("room") == 0 and lamp() == LEVELS[1], lamp())
light("set", str(LEVELS[10])); lamp(0); light("room"); sun(5000); lamp(LEVELS[10]); light("room")
check("off gives back what was chosen", lamp() == LEVELS[1] and light("room", "off") == 0 and lamp() == LEVELS[10] and "disable --now --quiet dynos-keylight.path" in read("light/session"), lamp())
light("up")
check("... and the keys leave no trace then", not os.path.exists(f"{lab}/home/.local/state/dynos/keylight"))

unit = open(os.path.join(AIROOTFS, "etc/systemd/user/dynos-keylight.path")).read()
check("the watcher looks at the lamp and stays for the session only", "PathModified=/sys/class/leds/:white:kbd_backlight/brightness" in unit and "WantedBy=dynos-session.target" in unit)

work.cleanup()
print("table of levels:", LEVELS)
sys.exit(1 if failed else 0)
