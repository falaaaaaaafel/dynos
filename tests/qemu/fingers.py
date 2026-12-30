#!/usr/bin/env python3
"""Fingers on a trackpad, as the kernel tells them: a virtual trackpad (and keys that are held) made with uinput.
usage: fingers.py [--keys meta,alt] [--rest S] [--twice] FINGERS DX DY SECONDS     millimetres; 1 finger clicks"""
import argparse, fcntl, os, struct, time

EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
SLOT, X, Y, ID = 0x2f, 0x35, 0x36, 0x39                         # ABS_MT_*
LEFT, TOUCH, TOOLS = 0x110, 0x14a, {1: 0x145, 2: 0x14d, 3: 0x14e, 4: 0x14f, 5: 0x148}
KEYS = {"meta": 125, "alt": 56, "ctrl": 29, "shift": 42}
WIDE, HIGH, DOTS = 134, 83, 40                                   # mm, mm, units per mm, about those of this Mac
RATE = 60                                                        # steps a second: a real one has 125, a virtual machine that draws without a graphics card cannot follow


class Device:
    def __init__(self, name, product, keys, axes=(), props=()):
        self.fd = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
        for kind in [EV_KEY] + [EV_ABS] * bool(axes): fcntl.ioctl(self.fd, 0x40045564, kind)
        for key in keys: fcntl.ioctl(self.fd, 0x40045565, key)
        for prop in props: fcntl.ioctl(self.fd, 0x4004556e, prop)
        for code, most, dots in axes:
            fcntl.ioctl(self.fd, 0x40045567, code)
            fcntl.ioctl(self.fd, 0x401c5504, struct.pack("Hxxiiiiii", code, 0, 0, most, 0, 0, dots))
        fcntl.ioctl(self.fd, 0x405c5503, struct.pack("HHHH80sI", 3, 0x1d05, product, 1, name.encode(), 0))
        fcntl.ioctl(self.fd, 0x5501)

    def say(self, *events):
        now = time.time()
        for kind, code, value in (*events, (EV_SYN, 0, 0)):
            os.write(self.fd, struct.pack("llHHi", int(now), int(now % 1 * 1e6), kind, code, value))


def place(i, n, dx, dy):
    """Where finger `i` of `n` is: 18 mm beside the next one, all together around the middle, half of the way before it."""
    return round((WIDE / 2 + (i - (n - 1) / 2) * 18 + dx) * DOTS), round((HIGH / 2 + dy) * DOTS)


def swipe(pad, n, dx, dy, seconds, rest):
    def fingers(share):
        out = []
        for i in range(n):
            x, y = place(i, n, dx * (share - 0.5), dy * (share - 0.5))
            out += [(EV_ABS, SLOT, i), (EV_ABS, X, x), (EV_ABS, Y, y)]
            if i == 0: out += [(EV_ABS, 0, x), (EV_ABS, 1, y)]
        return out
    down = []
    for i in range(n): down += [(EV_ABS, SLOT, i), (EV_ABS, ID, 100 + i)]
    pad.say(*down, *fingers(0), (EV_KEY, TOUCH, 1), (EV_KEY, TOOLS[n], 1)); time.sleep(0.03)
    if n == 1:
        pad.say((EV_KEY, LEFT, 1)); time.sleep(0.08); pad.say((EV_KEY, LEFT, 0)); time.sleep(0.05)
    steps = max(1, round(seconds * RATE))
    for step in range(1, steps + 1 if n > 1 else 1):
        pad.say(*fingers(step / steps)); time.sleep(seconds / steps)
    # Fingers that rest are still told, a little apart each time.
    for step in range(round(rest * RATE)):
        pad.say((EV_ABS, SLOT, 0), (EV_ABS, X, place(0, n, dx / 2, dy / 2)[0] + step % 2)); time.sleep(1 / RATE)
    up = []
    for i in range(n): up += [(EV_ABS, SLOT, i), (EV_ABS, ID, -1)]
    pad.say(*up, (EV_KEY, TOUCH, 0), (EV_KEY, TOOLS[n], 0))


if __name__ == "__main__":
    ask = argparse.ArgumentParser()
    ask.add_argument("--keys", default=""); ask.add_argument("--rest", type=float, default=0); ask.add_argument("--twice", action="store_true")
    ask.add_argument("fingers", type=int); [ask.add_argument(a, type=float) for a in ("dx", "dy", "seconds")]
    a = ask.parse_args(); held = [KEYS[k] for k in a.keys.split(",") if k]
    pad = Device("dynOS test trackpad", 1, [LEFT, TOUCH, *TOOLS.values()], [(0, WIDE * DOTS, DOTS), (1, HIGH * DOTS, DOTS), (SLOT, 4, 0), (X, WIDE * DOTS, DOTS), (Y, HIGH * DOTS, DOTS), (ID, 65535, 0)], [0, 2])
    board = Device("dynOS test keyboard", 2, range(1, 128))
    time.sleep(2)                                                # the compositor finds them
    for key in held: board.say((EV_KEY, key, 1))
    time.sleep(0.2)
    for again in range(2 if a.twice else 1):
        swipe(pad, a.fingers, a.dx, a.dy, a.seconds, a.rest); time.sleep(0.15)
    time.sleep(0.6)
    for key in reversed(held): board.say((EV_KEY, key, 0))
    time.sleep(0.4)
