#!/usr/bin/env python3
"""The cross-sections of liquid glass as a table, for shell/physics/Panes.js: python3 build/make-panes.py > that file

A pane is a drop on a level surface (packages/hyprland/dynos/Optics.hpp). To find one, thirty drops are let fall, which JavaScript needs 30 ms
for, and a menu that grows asks for two in every picture. But all drops are of one family: measured in capillary lengths l, only how wide the
pane is makes them differ, and beyond 8 l they are the same. So the family is worked out here, and Optics.js goes between its members."""
import math

ANGLE, N, MOST, MEMBERS = math.radians(68), 32, 8.0, 64


def member(reach):
    """{slope, rise / reach} at the depths reach·(i/31)², for l = 1"""
    step = min(1.0, reach) / 60

    def following(p, k, h):
        f = lambda z, a: (math.cos(a), math.sin(a), k + z)
        A = f(p[1], p[2]); B = f(p[1] + A[1] * h / 2, p[2] + A[2] * h / 2); C = f(p[1] + B[1] * h / 2, p[2] + B[2] * h / 2); D = f(p[1] + C[1] * h, p[2] + C[2] * h)
        return tuple(p[i] + (A[i] + 2 * B[i] + 2 * C[i] + D[i]) * h / 6 for i in range(3))

    def fall(k, every=None):
        p = (0.0, 0.0, 0.0)
        while True:
            if every is not None: every.append(p)
            q = following(p, k, step)
            if q[2] >= ANGLE:
                low, high = 0.0, step
                for _ in range(40):
                    middle = (low + high) / 2
                    if following(p, k, middle)[2] < ANGLE: low = middle
                    else: high = middle
                q = following(p, k, high)
                if every is not None: every.append(q)
                return q
            p = q
            if p[0] > 2 * reach: return p

    low, high = math.log(1e-9), math.log(4 / reach + 4)
    for _ in range(48):
        middle = (low + high) / 2
        if fall(math.exp(middle))[0] > reach: low = middle
        else: high = middle
    points = []
    edge = fall(math.exp(high), points)
    slope, rise, j = [0.0] * N, [0.0] * N, 1
    for i in range(N - 1, -1, -1):
        x = edge[0] - reach * (i / (N - 1)) ** 2
        while j < len(points) - 1 and points[j][0] < x: j += 1
        a, b = points[j - 1], points[j]
        t = max(0.0, min(1.0, (x - a[0]) / max(1e-9, b[0] - a[0])))
        slope[i] = a[2] + (b[2] - a[2]) * t
        rise[i] = (edge[1] - a[1] - (b[1] - a[1]) * t) / reach
    return slope, rise


if __name__ == "__main__":
    print(".pragma library\n\n// Made by build/make-panes.py: the cross-sections of liquid glass. Member k of the family is MOST·(k/%d)² capillary lengths wide; each has\n"
          "// 32 slopes in radians, then how high the glass stands there next to its width, from the edge inwards." % MEMBERS)
    print(f"var MEMBERS = {MEMBERS}, MOST = {MOST:g}\nvar ALL = [")
    for k in range(MEMBERS + 1):
        slope, rise = member(max(0.002, MOST * (k / MEMBERS) ** 2))
        print("    [" + ",".join(f"{v:.5f}".rstrip("0").rstrip(".").replace("0.", ".", 1) if 0 < v < 1 else f"{v:.5f}".rstrip("0").rstrip(".") for v in slope + rise) + "],")
    print("]")
