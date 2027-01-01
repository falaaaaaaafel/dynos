#!/usr/bin/env python3
# Is the corner of dynOS (look/Corner.js) the smoothest one, and do its rules hold? Only Python is needed for the first
# part; the second runs the real file in Qt's JavaScript engine (PySide6).
#
# Among the curves |x|^n + |y|^n = 1 we look for the one whose curvature k changes the least on its way: least integral of
# (dk/ds)^2. All are scaled so that they cut the same piece off the corner. Exact curvature:
#   k = (n-1) (xy)^(n-2) / (x^(2n-2) + y^(2n-2))^(3/2)
import math, os, re, sys
failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, seen)

def unrest(n, steps=4000):
    k = lambda x, y: (n - 1) * (x * y) ** (n - 2) / (x ** (2 * n - 2) + y ** (2 * n - 2)) ** 1.5
    half, total = 2 ** (-1 / n), 0.0            # from the straight side to the diagonal; the other half is the same
    def at(u): x = half * u ** 5; return x, (1 - x ** n) ** (1 / n)
    x0, y0 = at(1e-9); k0 = k(x0, y0)
    for i in range(1, steps + 1):
        x1, y1 = at(i / steps); k1 = k(x1, y1); s = math.hypot(x1 - x0, y1 - y0); total += (k1 - k0) ** 2 / s; x0, y0, k0 = x1, y1, k1
    cut = math.sqrt(2) * (1 - half)             # how much is cut off along the diagonal
    return 2 * total * cut ** 3                 # the integral goes with 1 / size^3
def least(f, a, b):
    g = (math.sqrt(5) - 1) / 2
    while b - a > 1e-5:
        c, d = b - g * (b - a), a + g * (b - a)
        if f(c) < f(d): b = d
        else: a = c
    return (a + b) / 2
n = least(unrest, 2.6, 6); fine = least(lambda v: unrest(v, 12000), n - 0.05, n + 0.05)
ok("the smoothest corner has the power 3.022", abs(fine - 3.022) < 0.003, f"{fine:.4f}")
ok("finer steps do not change that", abs(n - fine) < 0.002, f"{n:.4f}")
ok("a rounder and a squarer one are worse", unrest(2.7) > unrest(n) < unrest(4), f"{unrest(2.7) / unrest(n):.2f} and {unrest(4) / unrest(n):.2f} times")

try: from PySide6.QtQml import QJSEngine
except ImportError: QJSEngine = None
if QJSEngine:
    from PySide6.QtCore import QCoreApplication
    app = QCoreApplication([]); base = os.path.dirname(os.path.abspath(__file__)) + "/../../profile/airootfs/usr/share/dynos/shell/"
    read = lambda p: re.sub(r"^\.(pragma|import).*$", "", open(base + p, encoding="utf-8").read(), flags=re.M)
    js = QJSEngine()
    r = js.evaluate("var Newton=(function(){%s; return {world: world}})();\nvar Panes=(function(){%s; return {MEMBERS: MEMBERS, MOST: MOST, ALL: ALL}})();\nvar Optics=(function(){%s; return {capillary: capillary, paneOf: paneOf}})();\n%s" % (read("physics/Newton.js"), read("physics/Panes.js"), read("physics/Optics.js"), read("look/Corner.js")))
    assert not r.isError(), r.toString()
    v = lambda e: js.evaluate(e).toNumber()
    ok("the file has the same power", abs(v("POWER") - fine) < 0.003 and abs(2 + 2.5 * v("SMOOTHNESS") ** 1.75 - v("POWER")) < 0.002)
    ok("an app icon is as round as on a Mac, 22 % of its side", abs(v("free(56)") / 56 - 0.224) < 0.003, f"{v('free(56)') / 56:.4f}")
    sizes = [8, 16, 24, 32, 56, 100, 200, 400, 800, 1600]; free = [v(f"free({s})") for s in sizes]
    ok("a larger thing has a larger corner", all(a < b for a, b in zip(free, free[1:])), " ".join(f"{f:.1f}" for f in free))
    ok("but never more than two capillary lengths", free[-1] < v("2 * Optics.capillary()"), f"{v('2 * Optics.capillary()'):.1f}")
    ok("never rounder than half its height", all(f <= s / 2 for f, s in zip(free, sizes)))
    ok("one inside another keeps the same distance all around", v("around(inside(20, 6), 6)") == 20 and v("inside(4, 6)") == 0)
    deep = v("Math.SQRT2 * ofWindow(800) * (1 - Math.pow(2, -1 / POWER))")
    ok("a window's corner is as deep as a circle of 32 px", abs(deep - 32 * (math.sqrt(2) - 1)) < 1e-9, f"{deep:.3f}, its length {v('ofWindow(800)'):.2f}")
    ok("a small window is as round as an app icon", abs(v("ofWindow(100) / reach(POWER)") - 22.4) < 1e-9 and v("ofWindow(100)") < 50)
    ok("the corner comes in by nothing at its end and by all of it at the top", v("inset(45, 45)") == 0 and v("inset(45, 0)") == 45)
    earth = v("free(200)"); js.evaluate("Newton.world.gravity = 1.62"); ok("on the Moon everything is rounder", v("free(200)") > earth, f"{earth:.1f} and {v('free(200)'):.1f}")
print("Some tests failed." if failed else "All passed."); sys.exit(failed > 0)
