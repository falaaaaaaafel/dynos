#!/usr/bin/env python3
"""What the services may do. systemd reads the units and says how much they could reach; and the tests of LocalSend's service run inside
the very settings of its unit.
usage: sandbox_test.py [TESTS]     TESTS: the program that `cargo test --no-run` makes of packages/localsend"""
import os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
UNITS = os.path.join(HERE, "../profile/airootfs/usr/lib/systemd/system")
LOCALSEND = os.path.join(HERE, "../packages/localsend/dynos-localsend.service")
failed = 0


def check(name, good, detail=""):
    global failed
    failed += not good
    print(("OK    " if good else "FAIL  ") + name + (f": {detail}" if not good else ""), flush=True)


def service(path):
    with open(path, encoding="utf-8") as f:
        text = f.read()
    return [line for line in text.split("[Service]", 1)[1].split("\n[", 1)[0].splitlines() if re.match(r"[A-Z]\w+=", line)]


if not shutil.which("systemd-analyze"):
    print("NOT TESTED: the units, there is no systemd here")
    sys.exit(0)
with tempfile.TemporaryDirectory(prefix="dynos-sandbox-") as work:
    for name, most in (("dynos-firewall", 4.5), ("dynos-charging", 7.0), ("dynos-usb-lock", 1.5), ("dynos-touchbar-parts", 2.0)):
        unit = os.path.join(work, name + ".service")
        at = os.path.join(HERE, "../packages/touchbar/dynos-touchbar-parts@.service") if name == "dynos-touchbar-parts" else os.path.join(UNITS, name + ".service")
        with open(at, encoding="utf-8") as f:
            text = re.sub(r"^(Exec\w+=)\S+.*$", r"\1/usr/bin/true", f.read(), flags=re.M)
        with open(unit, "w", encoding="utf-8") as f:
            f.write(text)
        if os.path.isdir(os.path.join(UNITS, name + ".service.d")):
            shutil.copytree(os.path.join(UNITS, name + ".service.d"), unit + ".d")
        path = {**os.environ, "SYSTEMD_UNIT_PATH": work + ":", "LC_ALL": "C"}
        said = subprocess.run(["systemd-analyze", "verify", "--recursive-errors=no", unit], capture_output=True, text=True, env=path).stderr
        check(f"{name}: systemd knows every word", name not in said, said)
        said = subprocess.run(["systemd-analyze", "security", "--offline=true", "--no-pager", unit], capture_output=True, text=True, env=path).stdout
        level = re.search(r"exposure level for \S+ ([\d.]+)", said)
        check(f"{name}: reaches little", level and float(level[1]) <= most, level and level[1])

with tempfile.TemporaryDirectory(prefix="dynos-sandbox-") as work:
    unit = os.path.join(work, "dynos-localsend.service")
    with open(LOCALSEND, encoding="utf-8") as f, open(unit, "w", encoding="utf-8") as out:
        out.write(re.sub(r"^ExecStart=.*$", "ExecStart=/usr/bin/true", f.read(), flags=re.M))
    said = subprocess.run(["systemd-analyze", "--user", "verify", "--recursive-errors=no", unit], capture_output=True, text=True, env={**os.environ, "SYSTEMD_UNIT_PATH": work + ":", "LC_ALL": "C"}).stderr
    check("LocalSend: systemd knows every word", "dynos-localsend" not in said, said)
settings = service(LOCALSEND)
check("... and it may not become more than it is", {"NoNewPrivileges=yes", "MemoryDenyWriteExecute=yes", "RestrictNamespaces=yes", "SystemCallFilter=~@privileged @resources"} <= set(settings), settings)
if len(sys.argv) > 1:
    program = os.path.realpath(sys.argv[1])
    ours = [word for line in settings if not line.startswith(("Exec", "Restart", "StateDirectory", "RuntimeDirectory")) for word in ("-p", line)]
    done = subprocess.run(["systemd-run", "--user", "--pipe", "--wait", "--quiet", *ours, program, "--test-threads=1"], capture_output=True, text=True)
    last = re.search(r"test result: .*", done.stdout)
    check("LocalSend sends and receives in there: " + (last[0] if last else ""), done.returncode == 0, done.stdout[-1500:] + done.stderr[-500:])
else:
    print("NOT TESTED: LocalSend inside its settings, no tests of it were named")
sys.exit(1 if failed else 0)
