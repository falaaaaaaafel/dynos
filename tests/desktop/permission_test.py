#!/usr/bin/env python3
"""The question for an administrator's permission in words that a person knows, whatever the parts of the system call it. With the
actions of the computer this runs on too, if it has any. Needs PySide6."""
import json, pathlib, re, sys
import xml.etree.ElementTree as ET
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

ROOT = pathlib.Path(__file__).resolve().parents[2]
app = QCoreApplication([]); js = QJSEngine(); failed = 0
code = (ROOT / "profile/airootfs/usr/share/dynos/shell/panels/Permission.js").read_text().replace(".pragma library", "")
loaded = js.evaluate(code + "\nthis.of = of; this.how = how; this.heard = heard; this.hint = hint; this.chosen = chosen; this.KNOWN = KNOWN")
if loaded.isError(): sys.exit(f"FAILED {loaded.toString()}")
def call(name, *values):
    said = js.evaluate(f"JSON.stringify({name}({', '.join('undefined' if v is None else json.dumps(v) for v in values)}))")
    if said.isError(): sys.exit(f"FAILED {name}{values}: {said.toString()}")
    return json.loads(said.toString()) if said.isString() else None
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

# --- Which app wants what
of = lambda action, message="": call("of", action, message)
disk = of("org.freedesktop.udisks2.filesystem-mount-system", "Authentication is required to mount /dev/sda1")
ok("a disk", disk["app"] == "org.gnome.DiskUtility" and disk["what"] == "open a disk", disk)
root = of("org.freedesktop.policykit.exec", "Authentication is needed to run `/usr/bin/gparted' as the super user")
ok("a program that wants all rights is named", root["app"] == "gparted" and root["program"] == "/usr/bin/gparted", root)
hers = of("com.example.case.color", "Authentication is required to change the color of the case.")
ok("a program's own sentence", hers == {"app": "", "program": "", "what": "change the color of the case"}, hers)
for bad in ("Authentication is required to reload the systemd daemon", "System policy prevents that", "", "Authentication is required to " + "x" * 120):
    ok(f"nobody has to read: {bad[:44]!r}", of("com.example.any", bad)["what"] == "make changes to this Mac", of("com.example.any", bad))

FOREIGN = re.compile(r"polkit|policykit|systemd|daemon|networkmanager|udisks|d-?bus|superuser|super user|hyprland|quickshell|\bkde\b|gnome|arch linux|pacman|packagekit|/dev/|/usr/|\$\(", re.I)
apps = {line.split("=")[0].strip() for line in (ROOT / "profile/airootfs/usr/share/dynos/apps.conf").read_text().splitlines() if "=" in line and not line.startswith("#")}
known = json.loads(js.evaluate("JSON.stringify(KNOWN.map(function (row) { return row.slice(1) }))").toString())
ok("every sentence fits behind \"… wants to\"", all(re.fullmatch(r"[a-z][^.]{5,70}", what) and not FOREIGN.search(what) for _, what in known), [what for _, what in known if FOREIGN.search(what)])
seen = strange = 0
for file in sorted(pathlib.Path("/usr/share/polkit-1/actions").glob("*.policy")):
    for action in ET.parse(file).getroot().iter("action"):
        said = of(action.get("id"), next((m.text or "" for m in action.iter("message") if not m.attrib), ""))
        seen += 1
        if FOREIGN.search(said["what"]) or not re.fullmatch(r"[a-z].{3,90}[^.\s]", said["what"]): strange += 1; print("       ", action.get("id"), said)
ok(f"{seen} actions of this computer, no word of the parts", strange == 0)

# --- What the question says while it is open. The words of the module for Touch ID are in its source.
heard = lambda text: call("heard", text)
words = dict(re.findall(r'#define (BOTH|UNKNOWN|AGAIN|OVER) "([^"]+)"', (ROOT / "packages/apps/touch/pam_dynos_touch.c").read_text()))
ok("the module's words are found", len(words) == 4, words)
ok("a finger or the password", heard(words["BOTH"]) == {"touch": True, "shake": False, "note": ""}, heard(words["BOTH"]))
ok("an unknown finger shakes", heard(words["UNKNOWN"] + "one more try")["shake"] is True and heard(words["UNKNOWN"])["touch"] is True)
ok("a finger that could not be read does not", heard(words["AGAIN"])["shake"] is False and heard(words["AGAIN"])["note"] != "")
ok("the sensor is off", heard(words["OVER"]) == {"touch": False, "shake": False, "note": ""})
ok("pam_fprintd, where it is still there", heard("Place your finger on the fingerprint reader")["touch"] is True and heard("Failed to match fingerprint")["shake"] is True and heard("Verification timed out")["touch"] is False)
locked = heard("(9 minutes left to unlock)")
ok("too many wrong passwords", "9 minutes" in locked["note"] and "touch" not in locked, locked)
ok("one minute", heard("(1 minute left to unlock)")["note"].endswith("1 minute."))
ok("what nobody foresaw is shown as it is", heard("Your token is empty")["note"] == "Your token is empty")
ok("no word, no note", heard("")["note"] == "" and heard(None)["note"] == "")

ok("both ways are offered", call("how", True, "") == "Use Touch ID or enter your password to allow this.")
ok("without a sensor only one", "Touch ID" not in call("how", False, ""))
ok("the password of somebody else", call("how", True, "Ada") == "Enter the password of Ada to allow this.")
ok("the empty field", call("hint", "Password: ") == "Password" and call("hint", "") == "Password" and call("hint", "One-time code: ") == "One-time code")

# --- Whose password
people = [{"id": 0, "isGroup": False}, {"id": 1000, "isGroup": True}, {"id": 1000, "isGroup": False}]
ok("the person who is there", call("chosen", people, 1000) == people[2])
ok("otherwise the first", call("chosen", people, 1001) == people[0])
ok("nobody", call("chosen", [], 1000) is None)
print(f"{failed} failed." if failed else "All passed."); sys.exit(failed > 0)
