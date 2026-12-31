#!/usr/bin/env python3
"""What libinput makes of fingers that land and leave one after the other: libinput_test.py BUILD_DIR, the folder in which
packages/libinput was built. It needs /dev/uinput. No compositor takes part: libinput has the trackpad for itself."""
import glob, os, random, re, subprocess, sys, tempfile, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pad
tool = sys.argv[1] + "/libinput-debug-events"
random.seed(1); p = pad.Pad("dynOS Library Test Trackpad")
dev = next("/dev/input/" + os.path.basename(e) for e in glob.glob("/sys/class/input/event*") if open(e + "/device/name").read().strip() == "dynOS Library Test Trackpad")
log = tempfile.NamedTemporaryFile("w+", prefix="dynos-libinput-")
run = subprocess.Popen(["stdbuf", "-oL", tool, "--enable-3fg-drag=3fg", "--disable-tap", "--grab", "--device", dev], stdout=log, stderr=subprocess.STDOUT)
time.sleep(0.6)
bad = 0
def said(do):
    log.flush(); at = os.path.getsize(log.name); do(); time.sleep(0.9)
    with open(log.name) as f: f.seek(at); lines = f.read().splitlines()
    out = []
    for l in lines:
        m = re.search(r"(GESTURE_SWIPE_(?:BEGIN|END)|POINTER_BUTTON|GESTURE_PINCH_BEGIN|POINTER_SCROLL\w*)\s+(.*)", l)
        if m:
            w = m[1].replace("GESTURE_", "").replace("POINTER_", ""); d = m[2]
            n = re.search(r"(?:^|\s)(\d)(?=\s|$)", d); word = w + (" pressed" if "pressed" in d else " released" if "released" in d else " " + d.split("\t")[-1].strip() if "SWIPE" in w else "")
            if not (w.startswith("SCROLL") and out and out[-1] == word): out.append(word)
    return out
def swipe(way, lates, n=4, leaves=None, far=45, seconds=0.3):
    real = random.uniform; c = [0]
    def fake(a, b):
        c[0] += 1; k = c[0]
        if k <= n - 1: return lates[k - 1] / 1000 if k <= len(lates) else 0
        if k <= 2 * n - 1: return (leaves[k - n] if leaves else 5) / 1000
        return 0
    random.uniform = fake
    try: p.swipe(way, n=n, far=far, seconds=seconds, stagger=max([5] + (leaves or [])), wander=0)
    finally: random.uniform = real
def ok(name, good, seen=""):
    global bad; bad += not good; print("OK    " if good else "FAILED", name, "" if good else seen, flush=True)
try:
    for late in (0, 30, 60, 90, 110, 140, 180, 220):
        s = said(lambda: swipe("left", [3, 6, late])); four = [x for x in s if x.startswith("SWIPE_BEGIN 4")]; ends = [x for x in s if x.startswith("SWIPE_END 4")]
        ok(f"four fingers, one lands {late} ms later: one swipe of four that is not cancelled", len(four) == 1 and len(ends) == 1 and "cancel" not in ends[0] and s[-1].startswith("SWIPE_END 4"), s)
        ok("  and no button" if late < 100 else "  and the button is let go", ("BUTTON pressed" not in s) if late < 95 else s.count("BUTTON pressed") == s.count("BUTTON released"), s)
    s = said(lambda: swipe("up", [40, 80, 120], seconds=0.35)); ok("all four one after the other", any(x.startswith("SWIPE_BEGIN 4") for x in s) and "cancel" not in s[-1], s)
    s = said(lambda: swipe("left", [3, 6, 9], leaves=[0, 60, 120, 180])); ok("they leave one after the other: no drag, no scroll", s and s[-1].startswith("SWIPE_END 4") and "cancel" not in s[-1] and not any("BUTTON" in x or "SCROLL" in x for x in s), s)
    for name, sec, far in (("slow", 0.8, 30), ("quick", 0.12, 45), ("short", 0.25, 8)):
        s = said(lambda: swipe("right", [3, 6], n=3, seconds=sec, far=far)); ok(f"three fingers drag, {name}", s.count("BUTTON pressed") == 1 and s.count("BUTTON released") == 1, s)
finally: run.terminate(); p.close()
print("All passed." if not bad else f"{bad} failed."); sys.exit(bad > 0)
