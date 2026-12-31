#!/usr/bin/env python3
"""When the Touch Bar goes dark, and what lights it: the whole program, with a folder in place of the panel, the finger and the keys, and
this test in place of the island.  light_test.py [PROGRAM]

What this proves: it is off when its time is over although somebody works on, the first touch only lights it, what asks for an
answer lights it and keeps it lit, and who comes back finds it lit. How light it is beside the keys is a test of the program itself."""
import json, os, shutil, signal, socket, struct, subprocess, sys, tempfile, time
from pathlib import Path

program = sys.argv[1] if len(sys.argv) > 1 else shutil.which("dynos-touchbar")
if not program:
    sys.exit("skipped: this needs dynos-touchbar")
work = Path(tempfile.mkdtemp(prefix="bar-light-", dir=os.environ.get("DYNOS_TEST_PLACE")))
LIT, SLACK = 5.0, 0.35
count = 0


def check(what, name):
    global count
    count += 1
    print("ok " if what else "NO ", name, flush=True)
    if not what:
        raise SystemExit(f"FAIL: {name}\n{(work / 'bar/log').read_text()[-1500:]}")


def lamp():
    all = [line.split()[1] for line in (work / "bar/log").read_text().splitlines() if line.startswith("lamp")]
    return int(all[-1]) if all else 0


def until(value, longest):
    began = time.monotonic()
    while lamp() != value and time.monotonic() - began < longest:
        time.sleep(0.02)
        if works:
            say(light=0.4 + 0.1 * (int(time.monotonic() * 4) % 2))     # the island goes on talking, as it does beside somebody who works
    return time.monotonic() - began if lamp() == value else 99.0


def say(**what):
    line.sendall((json.dumps(what) + "\n").encode())


def finger(*events):
    touch.write(b"".join(struct.pack("llHHi", 0, 0, *e) for e in events + ((0, 0, 0),)))


run = None
works = False
try:
    for name in ("run", "bar", "me/dynos"):
        (work / name).mkdir(parents=True, mode=0o700)
    for pipe in ("touch", "keys"):
        os.mkfifo(work / "bar" / pipe)
    (work / "me/dynos/touchbar.json").write_text(json.dumps({"lit": LIT, "lamp": "bright", "click": False}))
    door = socket.socket(socket.AF_UNIX)
    door.bind(str(work / "run/dynos-bar.sock"))
    door.listen(1)
    door.settimeout(10)
    env = {"PATH": "/usr/bin", "HOME": str(work), "XDG_RUNTIME_DIR": str(work / "run"), "XDG_CONFIG_HOME": str(work / "me"), "DYNOS_BAR_TEST": str(work / "bar"),
           "DBUS_SESSION_BUS_ADDRESS": "disabled:", "DBUS_SYSTEM_BUS_ADDRESS": "disabled:"}
    run = subprocess.Popen([program], env=env)
    line = door.accept()[0]
    line.settimeout(5)
    check(json.loads(line.makefile("r").readline()) == {"idle": 60}, "the island counts a minute until somebody is away")
    say(away=False, light=0.5, sound=0.5)
    touch = open(work / "bar/touch", "wb", buffering=0)
    check(until(2, 2) < 2, "lit at the start")
    works = True
    first = until(1, LIT + 1)
    check(abs(first - LIT * 0.8) < SLACK, f"dim for the last fifth of its time ({first:.2f} s)")
    whole = first + until(0, LIT)
    check(abs(whole - LIT) < SLACK, f"off after {LIT:.0f} s although somebody works on ({whole:.2f} s)")
    time.sleep(0.5)
    check(lamp() == 0, "and it stays off")

    finger((3, 0x2f, 0), (3, 0x39, 1), (3, 0x35, 30000))
    check(until(2, 1) < 1, "a touch lights it")
    finger((3, 0x39, -1))
    time.sleep(0.2)
    check("key" not in (work / "bar/log").read_text(), "and does nothing else")

    until(0, LIT + 1)
    say(dynio="listening")
    check(until(2, 1) < 1, "Dynio listens: lit")
    check(until(0, LIT + 1.5) == 99.0, "and lit for as long as it does")
    say(dynio="idle")
    after = until(0, 2 * LIT)
    check(after < LIT + SLACK, f"then off again ({after:.2f} s)")

    say(away=True)
    time.sleep(0.2)
    check(lamp() == 0, "nobody is there: off")
    say(away=False)
    check(until(2, 1) < 1, "who comes back finds it lit")
    print(f"the light of the Touch Bar: ok, {count} checks")
finally:
    if run:
        run.send_signal(signal.SIGTERM)
        run.wait(5)
    shutil.rmtree(work, ignore_errors=True)
