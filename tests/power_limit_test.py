#!/usr/bin/env python3
# The decisions of /usr/local/lib/dynos/power-limit against a model of the SMC: it adds up what is too much, asks for less in steps,
# then for rest, and stops the CPU for 7 s at 60 % rest. The numbers come from a MacBookPro15,4.
import importlib.machinery, importlib.util, pathlib
l = importlib.machinery.SourceFileLoader("pl", str(pathlib.Path(__file__).resolve().parent.parent / "profile/airootfs/usr/local/lib/dynos/power-limit"))
m = importlib.util.module_from_spec(importlib.util.spec_from_loader("pl", l)); l.exec_module(m)


def sim(allowed, listens=True, want=36, seconds=300, online=True, lag=0.4, heat=47.0, breaks=False):
    """allowed: watts of the whole computer the SMC puts up with. Returns holds, watts at the end, the lowest, and the fan."""
    c, step, rest, stop, power, holds, watts, rpm, low = m.Cooling(), 0.0, 0.0, 0, 13.0, 0, 35.0, 2600.0, 99
    for second in range(seconds):
        work = 4 if breaks and second // 20 % 2 else want
        package = 5 if stop else min(work, watts if listens else 35)
        power += (package + 13 - power) * lag
        heat += (30 + package * 1.6 - (rpm - 1200) / 400 - heat) * 0.02
        much = (power - allowed) * 0.11 + max(heat - 46.5, 0) * 0.3
        if much > 0 and step >= 11: rest = min(rest + much * 15, 60)
        elif much < 0 and rest > 0: rest = max(rest - 2.5, 0)
        else: step = min(max(step + max(much, -0.5), 0), 11)
        if stop: stop -= 1
        elif rest >= 60: stop, holds = 7, holds + 1
        raw = f"{int(rest) << 24 | 15 << 8 | int(step):08x} 00"
        watts, rpm = c.step(m.asked(raw, 3, 11), stop > 0, heat, 70, online, 1.0)
        low = min(low, watts)
    return holds, round(watts, 1), round(low, 1), round(rpm)


assert sim(33, listens=False)[0] >= 5, "the model must stop a CPU that does not listen"
for allowed in (24, 28, 33, 40):
    for lag in (0.25, 0.4, 0.8):
        for breaks in (False, True):
            for online in (False, True):
                r = sim(allowed, lag=lag, breaks=breaks, online=online)
                assert r[0] == 0, ("held", allowed, lag, breaks, online, r)
print("33 W allowed:", sim(33), " 60 W allowed:", sim(60))
assert sim(33)[1] >= 15 and sim(60, heat=40)[2] >= 20
# Nothing asked: all of the power, a quiet fan. Everything asked: hardly any power, the fastest fan.
c = m.Cooling()
assert c.step(0, False, 38, 55, True, 1) == (35, 1200) and c.step(0, False, 38, 55, False, 1) == (25, 1200)
for _ in range(20): last = c.step(2, False, 40, 60, True, 1)
assert last == (7, 7200)
assert c.step(0, True, 40, 60, True, 1)[0] == 7                                   # a hold counts as everything
assert m.Cooling(turning=4000).step(0, False, 30, 40, True, 1)[1] == 3940         # it calms down slowly
assert m.Cooling().step(None, False, None, None, True, 1) == (35, 1200)           # a Mac without these sensors
assert m.asked("3c000f0b 00", 3, 11) == 2 and m.asked("00000300 00", 3, 11) == 0 and m.asked("3c000f0b 00", 0, 11) is None
# A processor and graphics that are both busy: all of the power for some seconds, then less, before the SMC asks (after 12 s at 35 W).
def run(parts, online=True, ask=0, case=42):
    """parts: (seconds, watts the work wants, watts of the graphics in it). Returns the limit at every second."""
    c, limits, limit = m.Cooling(), [], 35.0
    for seconds, want, graphics in parts:
        for _ in range(seconds):
            package = min(want, limit)
            limit = c.step(ask, False, case, 80, online, 1.0, package, graphics)[0]
            limits.append(limit)
    return limits
r = run([(240, 36, 13)])
assert all(w == 35 for w in r[:6]) and all(w == m.BOTH for w in r[10:]), r[:14]   # some seconds free, then steady to the end
assert set(run([(240, 36, 0.1)])) == {35}, "the processor alone is left to the SMC"
assert set(run([(240, 29, 24)])) == {35}, "graphics alone stay below what the SMC minds"
assert set(run([(5, 36, 20), (10, 3, 0.5)] * 8)) == {35}, "short work is never slowed"
assert run([(20, 36, 13), (2, 3, 0.5), (3, 36, 13)])[-1] == m.BOTH, "a short pause is no rest"
assert set(run([(20, 36, 13), (11, 3, 0.5), (5, 36, 13)])[-5:]) == {35}, "a rest gives all of the power back"
assert run([(20, 36, 13), (15, 36, 0.1)])[-1] == 35, "the graphics are done: the processor has all of it again"
assert run([(2, 36, 13)], ask=1 / 11)[-1] == m.BOTH, "it asks already: no need to wait"
assert run([(2, 36, 0.1)], ask=1 / 11)[-1] > 30 and run([(2, 36, 13)], ask=1)[-1] < 15, "what the SMC asks for comes first"
assert run([(60, 36, 13)], case=48)[-1] == m.WARM_BOTH < run([(60, 36, 13)], case=46.3)[-1] < m.BOTH, "a warm case: less, before the SMC asks for that too"
assert set(run([(60, 36, 0.1)], case=47)) == {35}, "but only while both are busy"
assert set(run([(60, 36, 13)], online=False)) == {25}
assert set(run([(60, 36, None)])) == {35}, "a computer that does not say what it uses"
# "performance" becomes thrifty; what a person chose otherwise stays.
assert [m.wish(v) for v in ("performance", "0", "32", "balance_performance", "balance_power", "power")] == ["32", "32", None, None, None, None]
assert [m.wish(v, False) for v in ("performance", "0", "32", "64", "balance_performance", "power")] == ["64", "64", "64", None, None, None]
assert m.wish("64", True) == "32", "plugged in again"
c = bytearray(256); assert m.link_control(c) is None; c[6] = 0x10; c[0x34] = 0x80; c[0x80] = 1; c[0x81] = 0xc0; c[0xc0] = 0x10; assert m.link_control(c) == 0xd0
# thermald would write the same limit: it stays away from a Mac with a T2 chip, and only from that.
import shlex, subprocess, tempfile
conf = (pathlib.Path(__file__).resolve().parent.parent / "profile/airootfs/etc/systemd/system/thermald.service.d/dynos.conf").read_text()
condition = shlex.split(next(line for line in conf.splitlines() if line.startswith("ExecCondition=")).partition("=")[2])
for ids, starts in ((["8086:3E34", "106B:1801"], False), (["8086:3E34", "106B:2005"], True), ([], True)):
    with tempfile.TemporaryDirectory() as d:
        for i, name in enumerate(ids):
            at = pathlib.Path(d, "bus/pci/devices", str(i)); at.mkdir(parents=True); (at / "uevent").write_text(f"DRIVER=x\nPCI_ID={name}\n")
        assert (subprocess.run([a.replace("/sys", d) for a in condition]).returncode == 0) == starts, ids
print("ok")
