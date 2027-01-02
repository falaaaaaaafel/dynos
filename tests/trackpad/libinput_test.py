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
    def hand(name, count=1, way=-1, **how):
        log.flush(); at = os.path.getsize(log.name); began = time.time(); p.pinch(**how); time.sleep(0.7)
        with open(log.name) as f: f.seek(at); lines = f.read().splitlines()
        begins = [l for l in lines if re.search(r"GESTURE_PINCH_BEGIN\s.*\s5(\s|$)", l)]; sizes = [float(m[1]) for m in (re.search(r"GESTURE_PINCH_UPDATE.*?\s5\s.*?(\d+\.\d+) @", l) for l in lines) if m]
        others = [l for l in lines if re.search("SWIPE_UPDATE|POINTER_BUTTON|SCROLL|POINTER_MOTION", l)]
        last = sizes[-1] if sizes else 1; steps = [abs(b - a) for a, b in zip(sizes, sizes[1:])]
        ok(name, len(begins) == count and (not count or (last < 0.75 if way < 0 else last > 1.25) and max(steps, default=0) < 0.15), (len(begins), round(last, 2), round(max(steps, default=0), 2), lines[-6:]))
        return others
    hand("a hand closes"); hand("a hand opens", close=1.5, way=1)
    for late in (20, 60, 110, 160, 220):
        o = hand(f"its thumb lands {late} ms later", lands=(0, 5, 9, 14, late)); ok("  and nothing is scrolled", not any("SCROLL" in l for l in o), o[-3:])
    hand("all five one after the other", lands=(0, 30, 60, 90, 120), seconds=0.3); hand("the thumb first", lands=(60, 50, 70, 80, 0))
    hand("the thumb rests", thumb=0.0); hand("slowly", seconds=0.9); hand("quickly", seconds=0.1); hand("while the hand moves", drift=(12, -10))
    hand("after it has rested", rest=0.6)
    o = hand("they leave one after the other", leaves=(0, 50, 90, 130, 170)); ok("  and do nothing else", not o, o[-3:])
    hand("five fingers that only move are nothing", count=0, close=1.0, drift=(40, 0)); hand("nor are five that rest", count=0, close=0.99)
    # Every frame as it is written down here: what a hand cannot be told to do at the right moment
    def frames(*steps):
        log.flush(); at = os.path.getsize(log.name); p.frames(*steps); time.sleep(0.7)
        with open(log.name) as f: f.seek(at); lines = f.read().splitlines()
        return lines, {k: sum(k in l for l in lines) for k in ("PINCH_BEGIN", "PINCH_END", "SWIPE_BEGIN", "POINTER_MOTION", "ump detected", "cancelled")}
    F = 0.008; TIPS = [(-30, -8), (-10, -24), (14, -24), (34, -8), (-8, 30)]
    def closing(n, k, gone=()): return {i: (x * k, y * k) for i, (x, y) in enumerate(TIPS[:n]) if i not in gone}
    def one(n, k): h = closing(n, k); (a, b), (c, d) = h.pop(1), h.pop(2); h[1] = ((a + c) / 2, (b + d) / 2); return h
    l, c = frames(*[(F, {0: (-20, 0), 1: (20, 0)})] * 4, (F, {0: (-17.8, 0), 1: (17.8, 0)}), (F, {}), (0.1, {0: (0, 0)}), *[(F, {0: (i * 0.6, 0)}) for i in range(1, 25)], (F, {}))
    ok("two fingers leave just when they begin to zoom: the next one moves the pointer, and zooms nothing", c["PINCH_BEGIN"] <= 1 and c["PINCH_BEGIN"] == c["PINCH_END"] and c["POINTER_MOTION"] > 10 and not any(re.search(r"PINCH_\w+\s.*\s1(\s|$)", x) for x in l), (c, l[-4:]))
    steps = [(F, {i: (x + k * 0.9, y) for i, (x, y) in enumerate(TIPS[:4])}) for k in range(22)]; steps[10] = (0.015, steps[10][1]); steps[11] = (0.001, steps[11][1])
    l, c = frames(*steps, (F, {})); ok("a frame that comes late and the next one right after it are no jump", c["ump detected"] == 0 and c["SWIPE_BEGIN"] == 1, c)
    for n in (4, 3): l, c = frames(*[(F, closing(n, 1 - 0.5 * k / 25)) for k in range(26)], (F, {})); ok(f"{n} fingers that close are no pinch", c["PINCH_BEGIN"] == 0, c)
    K = [1 - 0.55 * k / 40 for k in range(41)]
    for name, a, b in (("for a moment", 18, 24), ("until they leave", 18, 99), ("before it is clear what they do", 3, 9)):
        l, c = frames(*[(F, closing(5, 1))] * 3, *[(F, one(5, k) if a <= i < b else closing(5, k)) for i, k in enumerate(K)], (F, {})); last = [float(m[1]) for m in (re.search(r"PINCH_UPDATE.*?(\d+\.\d+) @", x) for x in l) if m]
        ok(f"a hand closes and two fingertips are one contact {name}: one pinch", (c["PINCH_BEGIN"], c["PINCH_END"], c["SWIPE_BEGIN"], c["cancelled"]) == (1, 1, 0, 0) and last and last[-1] < 0.62 and max(abs(y - x) for x, y in zip(last, last[1:])) < 0.08, (c, last[-3:]))
    l, c = frames(*[(F, closing(5, 1))] * 3, *[(F, closing(5, k)) for k in K[:30]], *[(F, closing(5, K[29], (2,)))] * 12, *[(F, closing(5, K[29]))] * 8, (F, {})); ok("one finger leaves and comes back: still one pinch", (c["PINCH_BEGIN"], c["PINCH_END"], c["SWIPE_BEGIN"]) == (1, 1, 0), c)
    l, c = frames(*[(F, {i: (x + k * 0.8, y) for i, (x, y) in enumerate(TIPS[:4])}) for k in range(12)], *[(F, {**{i: (x + k * 0.8, y) for i, (x, y) in enumerate(TIPS[:4])}, 4: (-8, 30)}) for k in range(12, 36)], (F, {})); ok("the thumb touches the trackpad while four swipe: one swipe", (c["SWIPE_BEGIN"], c["PINCH_BEGIN"], c["cancelled"]) == (1, 0, 0), c)
finally: run.terminate(); p.close()
print("All passed." if not bad else f"{bad} failed."); sys.exit(bad > 0)
