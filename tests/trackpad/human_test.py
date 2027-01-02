#!/usr/bin/env python3
"""Gestures of fingers that are not perfect: human_test.py [LIBINPUT.SO] [--many N] [--only WORDS]
They land and leave one after the other, are on their way when they touch the pad, and are neither as quick as each other nor quite
parallel; a fingertip that lands is small at first and rolls. libinput is set as dynOS does it (packages/hyprland/dynos.patch): taps,
and no drag of its own. Every kind of gesture is done many times, each time a little different, on several trackpads at once.
It needs /dev/uinput, and libinput has those trackpads for itself: nothing moves on the desktop."""
import ctypes as C, fcntl, glob, math, multiprocessing, os, random, select, statistics, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pad
os.environ.setdefault("LIBINPUT_QUIRKS_DIR", "/usr/share/libinput") # a library that is not installed does not find them, and takes the pad for another one
UNITS = 0.9 * 0.2968 * 1000 / 25.4 # of libinput, for a millimetre
KINDS = {800: "swipe", 801: "swipe", 802: "swipe", 803: "pinch", 804: "pinch", 805: "pinch", 806: "hold", 807: "hold", 400: "pointer", 402: "button", 405: "scroll"}

class Library:
    def __init__(self, so, dev):
        self.l = l = C.CDLL(so); P = C.c_void_p
        OPEN, CLOSE = C.CFUNCTYPE(C.c_int, C.c_char_p, C.c_int, P), C.CFUNCTYPE(None, C.c_int, P)
        def opens(path, flags, _):
            f = os.open(path, flags); fcntl.ioctl(f, 0x40044590, 1); return f
        self.keep = (OPEN(opens), CLOSE(lambda f, _: os.close(f)))
        class Interface(C.Structure): _fields_ = [("o", OPEN), ("c", CLOSE)]
        self.i = Interface(*self.keep)
        for name, res, args in (("path_create_context", P, [P, P]), ("path_add_device", P, [P, C.c_char_p]), ("get_fd", C.c_int, [P]), ("dispatch", C.c_int, [P]), ("get_event", P, [P]), ("event_get_type", C.c_int, [P]),
                ("event_destroy", None, [P]), ("event_get_gesture_event", P, [P]), ("event_gesture_get_time_usec", C.c_uint64, [P]), ("event_gesture_get_finger_count", C.c_int, [P]), ("event_gesture_get_cancelled", C.c_int, [P]),
                ("event_gesture_get_dx_unaccelerated", C.c_double, [P]), ("event_gesture_get_dy_unaccelerated", C.c_double, [P]), ("event_gesture_get_dx", C.c_double, [P]), ("event_gesture_get_dy", C.c_double, [P]), ("event_gesture_get_scale", C.c_double, [P]),
                ("device_config_tap_set_enabled", C.c_int, [P, C.c_int]), ("device_config_3fg_drag_set_enabled", C.c_int, [P, C.c_int]), ("device_config_accel_set_speed", C.c_int, [P, C.c_double])):
            f = getattr(l, "libinput_" + name); f.restype, f.argtypes = res, args; setattr(self, name.replace("event_gesture_get_", "g_"), f)
        self.c = self.path_create_context(C.byref(self.i), None); d = self.path_add_device(self.c, dev.encode()); assert d, "libinput does not take " + dev
        self.device_config_tap_set_enabled(d, 1); self.device_config_3fg_drag_set_enabled(d, 0); self.device_config_accel_set_speed(d, 0.5)
        self.fd = self.get_fd(self.c); self.read()
    def read(self):
        self.dispatch(self.c); out = []
        while e := self.get_event(self.c):
            t = self.event_get_type(e); kind = KINDS.get(t)
            if kind in ("swipe", "pinch", "hold"):
                g = self.event_get_gesture_event(e); phase = {800: 0, 801: 1, 802: 2, 803: 0, 804: 1, 805: 2, 806: 0, 807: 2}[t]
                out.append(dict(kind=kind, phase=phase, time=self.g_time_usec(g) / 1e6, n=self.g_finger_count(g), cancelled=phase == 2 and bool(self.g_cancelled(g)),
                    x=self.g_dx_unaccelerated(g) if phase == 1 else 0, y=self.g_dy_unaccelerated(g) if phase == 1 else 0, ax=self.g_dx(g) if phase == 1 else 0, ay=self.g_dy(g) if phase == 1 else 0, scale=self.g_scale(g) if kind == "pinch" else 1))
            elif kind: out.append(dict(kind=kind, phase=1, time=time.monotonic(), n=0))
            self.event_destroy(e)
        return out

# Where fingertips of a right hand lie (mm from the middle of the pad): index, middle, ring, little finger, thumb
TIPS = [(-27, 1), (-8, -7), (11, -5), (29, 7), (-38, 32)]

class Human:
    def __init__(self, so, seed):
        self.r = random.Random(seed); name = f"dynOS Human Trackpad {os.getpid()}"; self.p = pad.Pad(name); self.step = 0.008
        dev = next("/dev/input/" + os.path.basename(e) for e in glob.glob("/sys/class/input/event*") if open(e + "/device/name").read().strip() == name)
        self.l = Library(so, dev)
    def play(self, n, where, land, lift, end):
        """`where(i, t)`: mm from the middle, or None while it is one contact with another. Returns what libinput said, and for each step (time, way of each finger that is there)."""
        p, r, said, truth, down = self.p, self.r, [], [], set(); begin = time.monotonic(); k = 0
        while True:
            t = k * self.step; events = []; now = time.monotonic(); there = {}
            for i in range(n):
                on = land[i] <= t < lift[i] and where(i, t) is not None
                if on and i not in down: events += [(3, 0x2f, i), (3, 0x39, p.next)]; p.next += 1; down.add(i)
                elif not on and i in down: events += [(3, 0x2f, i), (3, 0x39, -1)]; down.discard(i); continue
                elif not on: continue
                a, b = t - land[i], lift[i] - t; grown = min(1, 0.25 + a / 0.02, 0.2 + b / 0.016); roll = 0.5 * math.exp(-a / 0.02)
                x, y = where(i, t); there[i] = (x, y)
                px = (p.x[1] + p.x[2]) / 2 + (x + r.gauss(0, 0.03)) * p.rx; py = (p.y[1] + p.y[2]) / 2 + (y + roll + r.gauss(0, 0.03)) * p.ry
                size = (1000 if i < 4 else 1250) * grown
                events += [(3, 0x2f, i), (3, 0x35, px), (3, 0x36, py)] + [(3, c, v) for c, v in ((0x30, size), (0x31, size * 0.85), (0x32, size * 1.4), (0x33, size * 1.3)) if c in p.range]
                if i == min(down): events += [(3, 0, px), (3, 1, py)]
            c = len(down); p.out(*events, (1, 0x14a, c > 0), *((1, key, c == m) for m, key in ((1, 0x145), (2, 0x14d), (3, 0x14e), (4, 0x14f), (5, 0x148))))
            truth.append((now, there)); k += 1
            until = begin + k * self.step
            while (left := until - time.monotonic()) > 0:
                select.select([self.l.fd], [], [], left); said += self.l.read()
            if t > end + 0.02 and not down: break
        until = time.monotonic() + 0.42
        while (left := until - time.monotonic()) > 0: select.select([self.l.fd], [], [], left); said += self.l.read()
        return said, truth
    def swipe(self, n=4, way=None, far=40, seconds=0.28, spread=0.04, moving=0.5, flick=True, thumb=False, late=None, closes=None, gathers=0, touches=None):
        """`spread`: s from the first finger that lands to the last; `moving`: the part of it after which they are on their way.
        `closes`: mm that each comes closer to the others meanwhile (one hand in four opens), `gathers`: or by this part of the way; `touches`: s after which the thumb does."""
        r = self.r; ux, uy = {"left": (-1, 0), "right": (1, 0), "up": (0, -1), "down": (0, 1)}[way or r.choice(["left", "right", "up", "down"])]
        order = list(range(n)); r.shuffle(order); land = [0] * n
        for k, i in enumerate(order): land[i] = 0 if not k else spread if k == n - 1 else r.uniform(0, spread)
        if late is not None: land = [r.uniform(0, 0.012) for _ in range(n)]; land[r.choice([0, n - 1])] = late
        go = max(land) * moving; gain = [r.gauss(1, 0.1) for _ in range(n)]; turn = [math.radians(r.gauss(0, 7)) for _ in range(n)]; lean = math.radians(r.gauss(0, 8)); bend = r.gauss(0, 0.06)
        stop = go + seconds * (r.uniform(0.72, 0.9) if flick else 1) + (0 if flick else 0.06); lift = [max(stop + r.uniform(0, spread * 0.8), land[i] + 0.05) for i in range(n)]
        def gone(t):
            u = max(0, min(1, (t - go) / seconds)); return far * (10 * u ** 3 - 15 * u ** 4 + 6 * u ** 5)
        tips = [(a + r.gauss(0, 2), b + r.gauss(0, 2)) for a, b in TIPS]; rest = (4, 36)
        shut = [r.uniform(*closes) * (1 if r.random() < 0.75 else -1)] * n if closes else [0] * n; mx, my = (sum(c) / n for c in zip(*tips[:n])); shut = [v * r.uniform(0.7, 1.3) for v in shut] if closes else shut
        def where(i, t):
            if i == n: return rest
            s = gone(t) * gain[i]; a = lean + turn[i] + bend * s / 20; x, y = tips[i]; near = (shut[i] * max(0, min(1, (t - go) / seconds)) ** 0.8 + gathers * gone(t)) / max(1, math.hypot(x - mx, y - my)); x -= (x - mx) * near; y -= (y - my) * near
            return x - ux * far * 0.4 + s * (ux * math.cos(a) - uy * math.sin(a)), y - uy * far * 0.3 + s * (uy * math.cos(a) + ux * math.sin(a))
        m = n + thumb; said, truth = self.play(m, where, land + [r.uniform(*touches) if touches else 0] * thumb, lift + [max(lift) + 0.03] * thumb, max(lift))
        return dict(said=said, truth=truth, n=min(n, 4), land=max(land), go=go, axis=(ux, uy), fingers=range(min(n, 4)), flick=flick and n > 3)
    def pinch(self, n=5, close=0.5, seconds=0.25, spread=0.06, thumb=None, late=None, merge=None, tight=1, moves=5):
        """`late`: s after which the thumb lands; `merge`: "stay" or "blink", two fingertips that come close are one contact from then on, or
        for a moment; `tight`: how close together they are at first."""
        r = self.r; ids = [0, 4] if n == 2 else list(range(5))[5 - n:]; order = ids[:]; r.shuffle(order); land = [0] * 5
        for k, i in enumerate(order): land[i] = 0 if not k else spread if k == n - 1 else r.uniform(0, spread)
        if late: land = [r.uniform(0, 0.03) for _ in range(4)] + [r.uniform(*late)]
        go = max(land) * r.uniform(0.3 if late or tight < 1 else 0.5, 1); part = [r.gauss(1, 0.12) for _ in range(5)]; part[4] = r.uniform(0.3, 1) if thumb is None else thumb; drift = (r.gauss(0, moves), r.gauss(0, moves))
        tips = [(a + r.gauss(0, 2), b + r.gauss(0, 2)) for a, b in [(-30, -8), (-10, -24), (14, -24), (34, -8), (-12, 30)]]; tips = [(x * tight, y * tight) for x, y in tips]
        pair, at, until = None, 9, 9
        if merge: pair = r.choice([(0, 1), (1, 2), (2, 3)]); at = max(go + seconds * r.uniform(0.3, 0.7), max(land) + 0.04); until = at + (r.uniform(0.016, 0.09) if merge == "blink" else 9)
        mid = tuple(sum(tips[i][c] for i in ids) / 2 for c in (0, 1)) if n == 2 else (0, 0)      # two go to each other, a hand to its palm
        stop = go + seconds * r.uniform(0.85, 1); lift = [max(stop + r.uniform(0, spread), land[i] + 0.05) for i in range(5)]
        if pair: lift[pair[1]] = lift[pair[0]]
        def where(j, t):
            i = ids[j]
            if not pair or i not in pair or not at <= t < until or not all(land[k] <= t < lift[k] for k in pair): return alone(i, t)
            return None if i == pair[1] else tuple((a + b) / 2 for a, b in zip(alone(pair[0], t), alone(pair[1], t)))
        def alone(i, t):
            u = max(0, min(1, (t - go) / seconds)); s = 10 * u ** 3 - 15 * u ** 4 + 6 * u ** 5; k = 1 - (1 - close) * s * part[i]; x, y = tips[i]
            return mid[0] + (x - mid[0]) * k + drift[0] * s, mid[1] + (y - mid[1]) * k + drift[1] * s
        said, truth = self.play(n, where, [land[i] for i in ids], [lift[i] for i in ids], max(lift)); return dict(said=said, truth=truth, n=n, land=max(land), go=go)

    def tap(self, n=4, seconds=0.09, spread=0.03, far=0.0):
        """They touch and leave; `far`: mm that they slip."""
        r = self.r; land = [r.uniform(0, spread) for _ in range(n)]; lift = [max(land) + seconds + r.uniform(0, spread) for _ in range(n)]; slips = [(r.gauss(0, 0.2), r.gauss(0, 0.2)) for _ in range(n)]
        def where(i, t): u = min(1, t / (seconds + spread)); return TIPS[i][0] + slips[i][0] * u, TIPS[i][1] + (slips[i][1] + far) * u
        said, truth = self.play(n, where, land, lift, max(lift)); return dict(said=said, truth=truth, n=n)

def judge(what, d):
    """What became of one gesture: did it work, how late was it, how much of the way was lost (mm)."""
    said, n = d["said"], d["n"]
    if what == "no pinch": return dict(good=all(e["kind"] != "pinch" for e in said), why="pinch", late=None, lost=None, flicked=None)
    if what in ("scroll", "nothing"):
        wrong = sorted({e["kind"] for e in said if e["kind"] in ("swipe", "pinch")} | ({"scroll"} if what == "nothing" and any(e["kind"] == "scroll" for e in said) else set())); first = next((e["time"] for e in said if e["kind"] == "scroll"), None); late = None
        if what == "scroll" and first:
            start = None
            for t, f in d["truth"]:
                if len(f) < n: continue
                start = start or f
                if sum(math.hypot(f[i][0] - start[i][0], f[i][1] - start[i][1]) for i in range(2)) / 2 >= 0.3: late = (first - t) * 1000; break
        return dict(good=not wrong and (what == "nothing" or first is not None), why="+".join(wrong) or "never", late=late, lost=None, flicked=None)
    mine = [e for e in said if e["kind"] == what and e["n"] == n]; updates = [e for e in mine if e["phase"] == 1]; begins = [e for e in mine if e["phase"] == 0]; ends = [e for e in mine if e["phase"] == 2]
    good = len(begins) == 1 and len(ends) == 1 and not ends[0]["cancelled"] and bool(updates); why = "" if good else "never" if not begins else "twice" if len(begins) > 1 else "cancelled" if ends and ends[0]["cancelled"] else "no step"
    if why == "never" and any(e["kind"] in ("swipe", "pinch") and e["phase"] == 1 for e in said): why = "taken for " + "+".join(sorted({f"{e['kind']} {e['n']}" for e in said if e["kind"] in ("swipe", "pinch") and e["phase"] == 1}))
    # Three fingers that go on for longer than the compositor waits for a fourth hold what is below them (Fingers.hpp: SETTLE, QUICK, LATE).
    held, b, gone = False, None, [0, 0]
    for e in said if n > 3 else []:
        if e["kind"] not in ("swipe", "pinch") or e["n"] != 3: continue
        if e["phase"] == 0: b, gone = e["time"], [0, 0]
        elif e["phase"] == 1:
            gone = [gone[0] + e["ax"], gone[1] + e["ay"]]; took = e["time"] - b; held |= took >= 0.1 or took >= 0.05 and math.hypot(*gone) < 1500 * took
        else: held |= not e["cancelled"] and gone != [0, 0]
    # Does a flick take the next desktop? (Spaces.hpp: WATCHED, RESTED, COASTS, half of 500 units)
    flicked = None
    if d.get("flick"):
        way, path = 0, []
        for e in mine:
            if e["phase"] == 1: way += e["ax"] * d["axis"][0] + e["ay"] * d["axis"][1]; way = max(-500, min(500, way)); path.append((e["time"], way)); path = [q for q in path if e["time"] - q[0] <= 0.06 or q in path[-2:]]
        flicked = bool(path) and bool(ends) and way + ((path[-1][1] - path[0][1]) / max(path[-1][0] - path[0][0], 1e-3) if len(path) > 1 and ends[-1]["time"] - path[-1][0] <= 0.05 else 0) * 0.25 >= 250
    # Nor is it something else first, which the desktop would begin and take back.
    taken = sorted({f"{e['kind']} {e['n']}" for e in said if n > 3 and e["phase"] == 1 and e["n"] > 3 and e["kind"] in ("swipe", "pinch") and (e["kind"], e["n"]) != (what, n)})
    if good and taken: good, why = False, "first " + "+".join(taken)
    # The first finger alone may push the pointer a little. Nothing may once the gesture has begun.
    other = sorted({e["kind"] for e in said if e["kind"] in ("button", "scroll", "pointer") and begins and e["time"] > begins[0]["time"] + 0.002}); late = lost = None
    if updates and what == "swipe":
        # From when all are there and they move: the mean of the fingers that are there, along the way.
        ux, uy = d["axis"]; base = gone = None; t0 = None; upto = updates[-1]["time"] + 0.004; total = 0; prev = None; moved = None
        for t, there in d["truth"]:
            f = {i: there[i] for i in there if i in d["fingers"]}
            if prev:
                both = [i for i in f if i in prev]
                if both: total += sum((f[i][0] - prev[i][0]) * ux + (f[i][1] - prev[i][1]) * uy for i in both) / len(both)
            if len(f) == n and t0 is None: t0, base = t, total
            if t0 and moved is None and total - base >= 0.3: moved = t
            if t <= upto: gone = total
            prev = f
        if moved is not None:
            late = (updates[0]["time"] - moved) * 1000; lost = gone - base - sum(e["x"] * ux + e["y"] * uy for e in updates) / UNITS
    elif updates: late = (updates[0]["time"] - d["truth"][0][0] - max(d["land"], d["go"])) * 1000
    return dict(good=good and not held and not other, why=why or ("dragged" if held else "+".join(other)), late=late, lost=lost, flicked=flicked)

GESTURES = {
    "4 fingers, a flick, they land within 20 ms": ("swipe", dict(spread=0.02)),
    "4 fingers, a flick, within 60 ms": ("swipe", dict(spread=0.06)),
    "4 fingers, a flick, within 100 ms": ("swipe", dict(spread=0.1)),
    "4 fingers, a flick, within 160 ms": ("swipe", dict(spread=0.16)),
    "4 fingers, one much later than the others": ("swipe", dict(late=0.13, moving=0.1, seconds=0.35)),
    "4 fingers, very quick and short": ("swipe", dict(far=22, seconds=0.16, spread=0.03)),
    "4 fingers, slowly": ("swipe", dict(far=45, seconds=0.9, spread=0.08, flick=False)),
    "4 fingers, a few millimetres": ("swipe", dict(far=9, seconds=0.3, spread=0.04, flick=False)),
    "4 fingers, the thumb rests": ("swipe", dict(thumb=True, spread=0.05)),
    "3 fingers drag, slowly": ("swipe", dict(n=3, far=30, seconds=0.8, spread=0.05, flick=False)),
    "3 fingers drag, quickly": ("swipe", dict(n=3, far=40, seconds=0.2, spread=0.04)),
    "2 fingers scroll, within 20 ms": ("scroll", dict(n=2, far=25, seconds=0.35, spread=0.02, flick=False)),
    "2 fingers scroll, within 90 ms": ("scroll", dict(n=2, far=25, seconds=0.35, spread=0.09, flick=False, moving=0.9)),
    "2 fingers close": ("pinch", dict(n=2, thumb=0.9, close=0.45)),
    "2 fingers close, the thumb is slow": ("pinch", dict(n=2, thumb=0.5, close=0.45)),
    "2 fingers open": ("pinch", dict(n=2, thumb=0.9, close=1.7)),
    "2 fingers scroll, slowly": ("scroll", dict(n=2, far=30, seconds=0.9, spread=0.05, flick=False)),
    "4 fingers tap: nothing": ("nothing", dict(n=4)),
    "3 fingers tap: nothing": ("nothing", dict(n=3)),
    "4 fingers rest: nothing": ("nothing", dict(n=4, seconds=0.6)),
    "5 fingers close": ("pinch", dict()),
    "5 fingers close, landing within 150 ms": ("pinch", dict(spread=0.15)),
    "5 fingers open": ("pinch", dict(close=1.45)),
    "5 fingers close, the thumb 50 to 250 ms late": ("pinch", dict(late=(0.05, 0.25), seconds=0.35)),
    "5 fingers close, two become one": ("pinch", dict(merge="stay", close=0.4)),
    "5 fingers close, two are one for a moment": ("pinch", dict(merge="blink", close=0.4, seconds=0.35)),
    "5 fingers open, from close together": ("pinch", dict(tight=0.45, close=2, spread=0.15, seconds=0.3)),
    "5 fingers open, two are one for a moment": ("pinch", dict(tight=0.5, close=1.9, merge="blink", seconds=0.3)),
    "4 fingers, a flick, and they close 2 to 6 mm": ("swipe", dict(spread=0.04, closes=(2, 6))),
    "4 fingers, short, and they close 2 to 6 mm": ("swipe", dict(far=22, seconds=0.2, spread=0.03, closes=(2, 6), flick=False)),
    "4 fingers, slowly, and they close 2 to 6 mm": ("swipe", dict(far=45, seconds=0.9, spread=0.08, closes=(2, 6), flick=False)),
    "4 fingers, short, and they come together by half of the way": ("swipe", dict(far=16, seconds=0.2, spread=0.02, gathers=0.47, flick=False)),
    "5 fingers swipe, and come together by half of the way": ("swipe", dict(n=5, far=30, spread=0.03, gathers=0.4)),
    "4 fingers, the thumb touches on the way": ("swipe", dict(thumb=True, touches=(0.06, 0.24), spread=0.03)),
    "5 fingers swipe: four do": ("swipe", dict(n=5, spread=0.05)),
    "4 fingers close: nothing": ("nothing", dict(n=4, moves=3)),
    "4 fingers open: nothing": ("nothing", dict(n=4, close=1.45, moves=3)),
    "3 fingers close: no pinch": ("no pinch", dict(n=3)),
}
def does(name, what):
    """Which movement of a hand this is."""
    return "pinch" if what in ("nothing", "no pinch") and ("close" in name or "open" in name) else {"scroll": "swipe", "nothing": "tap"}.get(what, what)
def work(job):
    so, seed, each, names = job; h = Human(so, seed); out = []
    try:
        for name in names:
            what, how = GESTURES[name]
            for _ in range(each): out.append((name, judge(what, getattr(h, does(name, what))(**how))))
    finally: h.p.close()
    return out
def measure(so, many=40, pads=6, names=None):
    names = names or list(GESTURES)
    each = math.ceil(many / pads)
    with multiprocessing.Pool(pads) as pool: found = [x for part in pool.map(work, [(so, 7 + k, each, names) for k in range(pads)]) for x in part]
    table = {}
    for name in names:
        of = [j for n, j in found if n == name]; late = sorted(j["late"] for j in of if j["late"] is not None); lost = sorted(j["lost"] for j in of if j["lost"] is not None); whys = {}
        for j in of:
            if not j["good"]: whys[j["why"]] = whys.get(j["why"], 0) + 1
        table[name] = dict(good=100 * sum(j["good"] for j in of) / len(of), late=statistics.median(late) if late else None, worst=late[int(len(late) * 0.9)] if late else None, lost=statistics.median(lost) if lost else None, whys=whys, flicked=100 * sum(bool(j["flicked"]) for j in of) / len(of) if of[0]["flicked"] is not None else None)
    return table
if __name__ == "__main__":
    args = sys.argv[1:]
    names = [k for k in GESTURES if "--only" not in args or args[args.index("--only") + 1] in k]
    many = int(args[args.index("--many") + 1]) if "--many" in args else 40; so = args[0] if args and not args[0].startswith("--") else "/usr/lib/libinput.so.10"; bad = 0
    for name, t in measure(so, many, names=names).items():
        number = lambda v: "   -" if v is None else f"{v:4.0f}"
        good = t["good"] >= 95 and (t["flicked"] is None or t["flicked"] >= 95); bad += not good
        print(f"{'OK    ' if good else 'FAILED'} {name:59} {t['good']:5.0f} %   begins after {number(t['late'])} ms (one in ten {number(t['worst'])})   lost {'  - ' if t['lost'] is None else format(t['lost'], '4.1f')} mm   {'' if t['flicked'] is None else format(t['flicked'], '.0f') + ' % change the desktop'} {t['whys'] or ''}")
    print("All passed." if not bad else f"{bad} failed."); sys.exit(bad > 0)
