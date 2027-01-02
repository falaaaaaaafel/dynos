#!/usr/bin/env python3
"""A trackpad that is not there, with the measures of that of a MacBook: fingers for tests, all the way of real ones, through
the kernel, libinput and the compositor. Whoever runs it moves the desktop in front of them. It needs /dev/uinput.
pad.py MOVE...   MOVE: up|down|left|right[:fingers[:millimetres[:seconds[:stagger ms[:wander mm]]]]]
          or   close|open[:fingers[:seconds]]   or   wait:seconds"""
import ctypes, fcntl, os, random, struct, sys, time
# value, least, most, fuzz, flat, units in a millimetre: 133 x 81 mm
ACROSS, DOWN, SIZE = (0, -6243, 6749, 0, 0, 98), (0, -7685, 170, 0, 0, 97), (0, 0, 65535, 0, 0, 0)
MEASURES = {0x00: ACROSS, 0x01: DOWN, 0x2f: (0, 0, 15, 0, 0, 0), 0x30: SIZE, 0x31: SIZE, 0x32: SIZE, 0x33: SIZE, 0x34: (0, -16384, 16384, 0, 0, 0), 0x35: ACROSS, 0x36: DOWN, 0x39: SIZE}
def ioc(d, t, n, size): return (d << 30) | (size << 16) | (ord(t) << 8) | n
class Pad:
    def __init__(self, name="Apple Inc. dynOS Test Trackpad"):
        self.range = MEASURES
        self.f = f = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
        for ev in (0, 1, 3): fcntl.ioctl(f, ioc(1, "U", 100, 4), ev)
        for key in (0x110, 0x145, 0x14a, 0x148, 0x14d, 0x14e, 0x14f): fcntl.ioctl(f, ioc(1, "U", 101, 4), key)
        for prop in (0, 2): fcntl.ioctl(f, ioc(1, "U", 110, 4), prop)
        for code, v in self.range.items():
            fcntl.ioctl(f, ioc(1, "U", 103, 4), code); fcntl.ioctl(f, ioc(1, "U", 4, 28), struct.pack("Hxx6i", code, 0, *v[1:]))
        fcntl.ioctl(f, ioc(1, "U", 3, 92), struct.pack("4H80sI", 3, 0x05ac, 0x027d, 0x0101, name.encode(), 0)); fcntl.ioctl(f, ioc(0, "U", 1, 0))
        x, y = self.range[0x35], self.range[0x36]; self.x, self.y = x, y; self.rx, self.ry = x[5] or 90, y[5] or 90; self.next = 1; time.sleep(0.8)
    def out(self, *events):
        for t, c, v in events: os.write(self.f, struct.pack("qqHHi", 0, 0, t, c, int(v)))
        os.write(self.f, struct.pack("qqHHi", 0, 0, 0, 0, 0))
    def place(self, i, n, dx, dy): # millimetres from the middle of the pad: fingers of a hand, in an arc
        across = (i - (n - 1) / 2) * 18; arc = -abs(i - (n - 1) / 2 + 0.3) * -5
        return (self.x[1] + self.x[2]) / 2 + (across + dx) * self.rx, (self.y[1] + self.y[2]) / 2 + (arc + dy) * self.ry
    def swipe(self, way, n=4, far=45, seconds=0.3, stagger=8, wander=1.0, hold=0.0, back=0.0):
        ux, uy = {"up": (0, -1), "down": (0, 1), "left": (-1, 0), "right": (1, 0)}[way]
        touch = {i: random.uniform(0, stagger / 1000) if i else 0 for i in range(n)}; lift = {i: random.uniform(0, stagger / 1000) for i in range(n)}
        down, begin = set(), time.time(); end = seconds + hold; bend = random.uniform(-wander, wander); start = (-ux * far / 2, -uy * far / 2)
        while True:
            t = time.time() - begin; events = []; u = min(1, t / seconds); s = 3 * u * u - 2 * u ** 3 if hold else 1.6 * u - 0.6 * u * u
            dx, dy = start[0] + ux * far * s + uy * bend * u * 4, start[1] + uy * far * s + ux * bend * u * 4
            for i in range(n):
                on = touch[i] <= t < end + lift[i]
                if on and i not in down: events += [(3, 0x2f, i), (3, 0x39, self.next)]; self.next += 1; down.add(i); new = True
                elif not on and i in down: events += [(3, 0x2f, i), (3, 0x39, -1)]; down.discard(i); continue
                elif not on: continue
                x, y = self.place(i, n, dx + random.gauss(0, 0.03), dy + random.gauss(0, 0.03))
                events += [(3, 0x2f, i), (3, 0x35, x), (3, 0x36, y)] + [(3, c, v) for c, v in ((0x30, 900), (0x31, 800), (0x32, 1300), (0x33, 1200), (0x3a, 60)) if c in self.range]
                if i == min(down): events += [(3, 0, x), (3, 1, y)]
            c = len(down); events += [(1, 0x14a, c > 0)] + [(1, k, c == m) for m, k in ((1, 0x145), (2, 0x14d), (3, 0x14e), (4, 0x14f), (5, 0x148))]
            self.out(*events)
            if t > end + stagger / 1000 + 0.02: break
            time.sleep(max(0, 0.008 - (time.time() - begin - t)))
    # Five (or four) fingertips of a hand around its middle, the thumb below: `close` is how much of their distance is left at the end.
    # `thumb`: how much of the way the thumb goes too. `lands`, `leaves`: ms in which the fingers do, the thumb last.
    def pinch(self, close=0.5, n=5, seconds=0.25, lands=(), leaves=(), thumb=1.0, drift=(0, 0), rest=0.0):
        tips = [(-34, -6), (-14, -24), (10, -26), (33, -12), (4, 30)][5 - n:]
        down, begin = set(), time.time(); land = [x / 1000 for x in lands] + [0] * n; go = max(land[:n]) * 0.5 + rest; end = go + seconds; lift = [x / 1000 for x in leaves] + [0] * n
        while True:
            t = time.time() - begin; events = []; u = max(0, min(1, (t - go) / seconds)); s = 1.6 * u - 0.6 * u * u
            for i, (x, y) in enumerate(tips):
                on = land[i] <= t < end + lift[i]
                if on and i not in down: events += [(3, 0x2f, i), (3, 0x39, self.next)]; self.next += 1; down.add(i)
                elif not on and i in down: events += [(3, 0x2f, i), (3, 0x39, -1)]; down.discard(i); continue
                elif not on: continue
                k = 1 - (1 - close) * s * (thumb if i == n - 1 else 1)
                px = (self.x[1] + self.x[2]) / 2 + (x * k + drift[0] * s + random.gauss(0, 0.03)) * self.rx; py = (self.y[1] + self.y[2]) / 2 + (y * k + drift[1] * s + random.gauss(0, 0.03)) * self.ry
                events += [(3, 0x2f, i), (3, 0x35, px), (3, 0x36, py)] + [(3, c, v) for c, v in ((0x30, 900), (0x31, 800), (0x32, 1300), (0x33, 1200)) if c in self.range]
                if i == min(down): events += [(3, 0, px), (3, 1, py)]
            c = len(down); self.out(*events, (1, 0x14a, c > 0), *((1, k, c == m) for m, k in ((1, 0x145), (2, 0x14d), (3, 0x14e), (4, 0x14f), (5, 0x148))))
            if t > end + max(lift[:n]) + 0.02: break
            time.sleep(max(0, 0.008 - (time.time() - begin - t)))
    def frames(self, *steps): # each: (seconds since the last one, {finger: (x, y) mm from the middle})
        down, at = set(), time.monotonic()
        for wait, there in steps:
            at += wait; time.sleep(max(0, at - time.monotonic())); events = []
            for i in sorted(down - set(there)): events += [(3, 0x2f, i), (3, 0x39, -1)]; down.discard(i)
            for i, (x, y) in there.items():
                events += [(3, 0x2f, i)] + ([] if i in down else [(3, 0x39, self.next)]); self.next += i not in down; down.add(i)
                events += [(3, 0x35, (self.x[1] + self.x[2]) / 2 + x * self.rx), (3, 0x36, (self.y[1] + self.y[2]) / 2 + y * self.ry)] + [(3, c, v) for c, v in ((0x30, 900), (0x31, 800), (0x32, 1300), (0x33, 1200)) if c in self.range]
            c = len(down); self.out(*events, (1, 0x14a, c > 0), *((1, k, c == m) for m, k in ((1, 0x145), (2, 0x14d), (3, 0x14e), (4, 0x14f), (5, 0x148))))
    def close(self): fcntl.ioctl(self.f, ioc(0, "U", 2, 0)); os.close(self.f)
if __name__ == "__main__":
    p = Pad()
    try:
        for word in sys.argv[1:]:
            what, *rest = word.split(":")
            if what == "wait": time.sleep(float(rest[0])); continue
            print(f"{time.time():.3f} {word}", flush=True)
            if what in ("close", "open"): p.pinch({"close": 0.5, "open": 1.5}[what], int((rest + [5])[0]), float((rest + [5, 0.25])[1] if len(rest) > 1 else 0.25)); continue
            n, far, sec, stag, wan = (list(map(float, rest)) + [4, 45, 0.3, 8, 1][len(rest):])
            p.swipe(what, int(n), far, sec, stag, wan)
    finally: p.close()
