#!/usr/bin/env python3
"""dynos-stable counts what went wrong, and nothing else. A made-up journal: real crashes beside those of our tests, a service that is
only late after sleep, one that fails for good, a computer that went off by itself."""
import json, os, subprocess, sys, tempfile
from datetime import datetime, timedelta
PROGRAM = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../profile/airootfs/usr/local/bin/dynos-stable")
CRASH, FAILED, ENDS, BEGINS = "fc2e22bc6ee647b6b90729ab34a250b1", "d9b373ed55a64feb8242e02dbe79a49c", "98268866d1d54a499c4e98921d93bc40", "b07a249cd024414a82dd00cd181378ff"
failed = 0


def check(name, good, detail=""):
    global failed
    failed += not good
    print(("OK    " if good else "FAIL  ") + name + (f": {detail}" if not good else ""), flush=True)


today = datetime.now().replace(hour=0, minute=0, second=1, microsecond=0)
DAY = [today - timedelta(days=n) for n in range(5)]


def entry(day, seconds, boot="b0", own=None, **more):
    at = int((DAY[day].timestamp() + seconds) * 1e6)
    return {"__REALTIME_TIMESTAMP": str(at), "_BOOT_ID": boot, **({"_SOURCE_MONOTONIC_TIMESTAMP": str(int(own * 1e6))} if own is not None else {}), **more}


def kernel(day, seconds, own, text):
    return entry(day, seconds, own=own, SYSLOG_IDENTIFIER="kernel", MESSAGE=text)


def crash(day, seconds, exe, **more):
    return entry(day, seconds, MESSAGE_ID=CRASH, COREDUMP_EXE=exe, MESSAGE="x", **more)


def fail(day, seconds, boot="b0", **more):
    return entry(day, seconds, boot, MESSAGE_ID=FAILED, MESSAGE="x", **{"UNIT_RESULT": "exit-code", **more})


logind = {"SYSLOG_IDENTIFIER": "systemd-logind"}
EVENTS = [
    # four days ago: one real crash, one of a test, one started by the helper, and a computer that goes off by itself
    entry(4, 10, "b1", MESSAGE_ID=BEGINS, MESSAGE="x"), crash(4, 20, "/usr/bin/quickshell"), crash(4, 21, "/home/a/.cache/dynos-tools/box/hypr"), crash(4, 22, "/usr/bin/hyprlock", COREDUMP_CGROUP="/user.slice/claude-back.service"),
    # three days ago: a service that fails in use, one that fails while the computer goes off, calls of one service, somebody's own program
    entry(3, 10, "b2", MESSAGE_ID=BEGINS, MESSAGE="x"), fail(3, 50, "b2", UNIT="a@1-2.service"), fail(3, 51, "b2", UNIT="a@1-3.service"), fail(3, 52, "b2", USER_UNIT="run-p1-i2.scope"), fail(3, 53, "b2", UNIT="c.service", UNIT_RESULT="core-dump"),
    entry(3, 90, "b2", MESSAGE_ID=ENDS, MESSAGE="System is rebooting."), fail(3, 91, "b2", USER_UNIT="portal.service"),
    # two days ago: closed and opened again, and the Touch Bar starts anew while it wakes
    entry(2, 5, MESSAGE_ID=BEGINS, MESSAGE="x"),
    entry(2, 100, MESSAGE="Lid closed.", **logind), kernel(2, 100.6, 50, "PM: suspend entry (deep)"), fail(2, 4000, USER_UNIT="bar.service"), kernel(2, 4000, 52, "ACPI: PM: Waking up from system sleep state S3"),
    entry(2, 4001, SYSLOG_IDENTIFIER="dynos-sleep", MESSAGE="slept 65.0 min, battery 80.00 % -> 79.00 % (Discharging), 0.92 % an hour"), kernel(2, 4001, 53.5, "PM: suspend exit"), entry(2, 4002, MESSAGE="Lid opened.", **logind),
    # yesterday: nothing
    entry(1, 100, MESSAGE="Lid closed.", **logind), entry(1, 101, MESSAGE="Lid opened.", **logind),
]
with tempfile.TemporaryDirectory(prefix="dynos-stable-") as box:
    with open(f"{box}/all", "w") as f:
        f.writelines(json.dumps(e) + "\n" for e in EVENTS)
    # As journalctl does: what was asked for by number, or by its words.
    with open(f"{box}/journal", "w") as f:
        f.write(f"""#!/usr/bin/python3
import json, re, sys
a = sys.argv; ids = [x[11:] for x in a if x.startswith("MESSAGE_ID=")]; words = a[a.index("-g") + 1] if "-g" in a else None
for l in open({box + "/all"!r}):
    e = json.loads(l)
    if (e.get("MESSAGE_ID") in ids) if ids else re.search(words, e["MESSAGE"]): print(l, end="")
print("no json")
""")
    os.chmod(f"{box}/journal", 0o755)
    env = {"PATH": "/usr/bin", "HOME": box, "XDG_STATE_HOME": box + "/state", "DYNOS_JOURNAL": box + "/journal", "DYNOS_BOOT": "b0"}

    def run(*words):
        p = subprocess.run([sys.executable, "-IB", PROGRAM, *words], env=env, capture_output=True, text=True)
        return p.stdout if p.returncode == 0 else f"exit {p.returncode}: {p.stderr}"
    told = json.loads(run("--json"))
    days, goals = told["days"], told["goals"]
    of = [days.get(str(d.date())) for d in DAY]
    check("a program of the system that crashed counts, those of the tests do not", of[4]["crashes"] == {"quickshell": 1}, of[4])
    check("a computer that went off without being told to", of[4]["unclean"] == 1 and of[3]["unclean"] == 0 and of[2]["unclean"] == 0, of)
    check("a service that failed, its calls together, and not what fails while switching off", of[3]["failed"] == {"a@.service": 2}, of[3])
    check("who starts anew after sleep has not failed", of[2]["failed"] == {}, of[2])
    check("how long the lid takes, the waking and the battery", (of[2]["to_sleep"], of[2]["wake"], of[2]["battery"], of[2]["sleeps"]) == ([0.6], [1.5], [0.92], 1), of[2])
    check("two good days in a row, two lids", (goals["good_days"], goals["lids"], goals["no_sleep"]) == (2, 2, 0), goals)
    text = run()
    check("the table says it in words", "quickshell crashed" in text and "2 of 7" in text and "went off without being told to" in text, text)
    check("keeping says nothing", run("--keep") == "")
    open(f"{box}/all", "w").close()
    later = json.loads(run("--json"))["days"]
    check("what was kept stays when the journal has forgotten it", later == {d: v for d, v in days.items() if d != str(today.date())}, later)
    check("only for the person", os.stat(f"{box}/state/dynos").st_mode & 0o777 == 0o700)
    with open(f"{box}/state/dynos/stable.json", "w") as f:
        f.write("[broken")
    check("a damaged list is no reason to stop", "Good days" in run())
    check("anything else shows the help", "How stable" in run("--what"))
sys.exit(failed > 0)
