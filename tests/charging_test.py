#!/usr/bin/env python3
"""The decisions of /usr/local/lib/dynos/charging against a model of a MacBookPro15,4: its chip stops at 76 when told 80, takes 65 s for
a percent below 80 and longer above, and says "Full" at 100. Then the program itself on files of this test: no battery is touched."""
import importlib.machinery, importlib.util, os, pathlib, signal, subprocess, sys, tempfile, time
sys.dont_write_bytecode = True
HERE = pathlib.Path(__file__).resolve().parent
l = importlib.machinery.SourceFileLoader("charging", str(HERE.parent / "profile/airootfs/usr/local/lib/dynos/charging"))
m = importlib.util.module_from_spec(importlib.util.spec_from_loader("charging", l)); l.exec_module(m)
failed = 0


def check(name, good, detail=""):
    global failed
    failed += not good
    print(("OK    " if good else "FAIL  ") + name + (f": {detail}" if not good else ""))


class Mac:
    def __init__(self, level, care=True):
        self.level, self.limit, self.care, self.t, self.writes = float(level), 80, m.Care() if care else None, 0.0, 0
        self.next = 0.0

    def taken(self):
        return self.limit == 100 and self.level < 100 or self.level < self.limit - 4

    def run(self, hours, online=True, drain=0.0):
        """Ten seconds at a time; the program is asked when its time is over or the state changed. Returns what it said, in order."""
        said, was, end = [], None, self.t + hours * 3600
        while self.t < end:
            state = (online, int(self.level), online and self.taken(), online and self.level >= 100)
            if self.care and (state != was or self.t >= self.next):
                limit, now, wait = self.care.step(self.t, *state)
                self.writes += limit != self.limit
                self.limit, self.next = limit, self.t + wait if wait else float("inf")
                if not said or said[-1] != now: said.append(now)
                was = (online, int(self.level), online and self.taken(), online and self.level >= 100)
            if online and self.taken(): self.level = min(100.0, self.level + 10 / (65 if self.level < 80 else 65 + (self.level - 80) * 12))
            self.level -= 10 / 3600 * (drain if not online or not self.taken() else 0)
            self.t += 10
        return said


fast = Mac(40, care=False); fast.limit = 100
while fast.level < 76: fast.run(0.01)
until76 = fast.t
while fast.level < 100: fast.run(0.01)
slow = Mac(40)
while slow.level < 76: slow.run(0.01)
check("up to 80 % it charges as fast as without it", abs(slow.t - until76) < 60, f"{slow.t} {until76}")
said = slow.run(0.2)
while slow.level < 100 and slow.t < 1e5: said += slow.run(0.05)
share = (fast.t - until76) / (slow.t - until76)
check("from there at half speed", 0.42 < share < 0.56, f"{share:.2f}")
check("and it gets to 100 %", slow.level == 100 and said[0] == "slow" and "fast" not in said, f"{slow.level} {set(said)}")
slow.writes = 0
check("when it is full nothing goes in any more", slow.run(24) == ["full"] and slow.limit == 80, slow.limit)
check("for three weeks on the charger the chip is not asked once", slow.run(21 * 24) == ["full"] and slow.writes <= 1, slow.writes)
slow.run(24 * 40, drain=0.006)
check("what it loses by itself is filled up again, not before 95 %", 94 <= slow.level <= 100, slow.level)
check("without the charger it stops at 80 again", slow.run(1, online=False, drain=15) == [""] and slow.limit == 80)
late = Mac(90); check("plugged in at 90 % it is slow from the beginning", late.run(0.02) == ["slow"] and late.limit == 80, late.limit)
held = Mac(60); check("and at 60 % fast", held.run(0.1) == ["fast"])

with tempfile.TemporaryDirectory() as tmp:
    bat, mains = pathlib.Path(tmp, "BAT0"), pathlib.Path(tmp, "ADP1"); bat.mkdir(); mains.mkdir()
    def put(**files): [(mains if k == "online" else bat).joinpath(k).write_text(str(v) + "\n") for k, v in files.items()]
    put(online=1, capacity=100, status="Full", charge_control_end_threshold=100)
    code = (HERE.parent / "profile/airootfs/usr/local/lib/dynos/charging").read_text().replace("/sys/class/power_supply", tmp).replace("/var/lib/dynos/charging", tmp + "/wish").replace("/run/dynos-charging", tmp + "/says")
    script = pathlib.Path(tmp, "charging"); script.write_text(code)
    limit = lambda: bat.joinpath("charge_control_end_threshold").read_text().strip()
    def started(word=None):
        if word: pathlib.Path(tmp, "wish").write_text(word + "\n")
        return subprocess.Popen([sys.executable, "-I", str(script)])
    p = started(); time.sleep(0.8)
    check("full and on the charger: it stops at 80 and waits", limit() == "80" and p.poll() is None and pathlib.Path(tmp, "says").read_text() == "full\n", limit())
    used = lambda: sum(int(n) for n in pathlib.Path(f"/proc/{p.pid}/stat").read_text().rsplit(")", 1)[1].split()[11:13])
    was = used(); time.sleep(1.5); check("and takes no time of the processor", used() == was, used() - was)
    put(charge_control_end_threshold=100); p.send_signal(signal.SIGTERM); p.wait(5)
    check("when it is told to go it leaves 80 behind", limit() == "80" and p.returncode == 0, f"{limit()} {p.returncode}")
    for word, level in (("full", "100"), ("hold", "80"), ("full", "100")):
        p = started(word); p.wait(5); check(f"{word}: {level} and nobody stays", limit() == level and p.returncode == 0, limit())
    p = started("rubbish; rm"); time.sleep(0.6); check("a word it does not know is care", p.poll() is None and limit() == "80"); p.terminate(); p.wait(5)
    bat.joinpath("charge_control_end_threshold").unlink(); p = started("care"); p.wait(5); check("a battery that cannot do it is left alone", p.returncode == 0)
print("Some tests failed." if failed else "All passed."); sys.exit(failed > 0)
