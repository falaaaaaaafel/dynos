#!/usr/bin/env python3
"""What the services of the system may do. systemd reads the units and says how much they could reach; and the AirDrop service's own
tests run inside the very settings of its unit, as far as a person who is not root can have them.
usage: sandbox_test.py [TESTS]     TESTS: the program that `cargo test --no-run` makes of packages/t2-drop"""
import os, re, shutil, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
UNITS = os.path.join(HERE, "../profile/airootfs/usr/lib/systemd/system")
AIRDROP = "[Unit]\nDescription=AirDrop\n[Service]\nType=dbus\nBusName=org.t2drop\nExecStart=/usr/bin/true\nStateDirectory=t2-drop\nLimitNOFILE=65536\n"   # as KaiT2en has it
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
    for name, most in (("t2-drop", 3.0), ("dynos-firewall", 4.5), ("dynos-charging", 7.0), ("dynos-touchbar-parts", 2.0)):
        unit = os.path.join(work, name + ".service")
        at = os.path.join(HERE, "../packages/touchbar/dynos-touchbar-parts@.service") if name == "dynos-touchbar-parts" else os.path.join(UNITS, name + ".service")
        if os.path.exists(at):
            with open(at, encoding="utf-8") as f:
                text = re.sub(r"^(Exec\w+=)\S+.*$", r"\1/usr/bin/true", f.read(), flags=re.M)
        else:
            text = AIRDROP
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

settings = service(os.path.join(UNITS, "t2-drop.service.d/dynos.conf"))
check("AirDrop keeps its radios and the message bus", {"CapabilityBoundingSet=CAP_NET_ADMIN CAP_NET_RAW", "RestrictAddressFamilies=AF_UNIX AF_NETLINK AF_INET AF_INET6 AF_BLUETOOTH"} <= set(settings), settings)
check("... and may set the addresses of its link, and note what Bluetooth was told", not any(line.startswith(("ProtectKernelTunables", "ProtectSystem=strict", "PrivateNetwork", "PrivateUsers")) for line in settings))
if len(sys.argv) > 1:
    program = os.path.realpath(sys.argv[1])
    # A person's systemd gives no rights, and the program lies in a home folder.
    ours = [word for line in settings if not line.startswith(("CapabilityBoundingSet", "InaccessiblePaths", "ProtectHome")) for word in ("-p", line)]
    done = subprocess.run(["systemd-run", "--user", "--pipe", "--wait", "--quiet", *ours, "-p", "ProtectHome=tmpfs", "-p", f"BindReadOnlyPaths={program}",
                           "-p", "LimitNOFILE=65536", program, "--include-ignored", "--skip", "a_long_video"], capture_output=True, text=True)
    last = re.search(r"test result: .*", done.stdout)
    check("AirDrop sends and receives in there: " + (last[0] if last else ""), done.returncode == 0, done.stdout[-1500:] + done.stderr[-500:])
else:
    print("NOT TESTED: AirDrop inside its settings, no tests of it were named")
sys.exit(1 if failed else 0)
