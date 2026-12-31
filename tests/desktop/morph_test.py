#!/usr/bin/env python3
"""A circle that becomes a rounded rectangle (physics/Morph.js), at a thousand moments for menus, folders and sheets. Needs PySide6."""
import math, os, re, sys
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

app, js, failed = QCoreApplication([]), QJSEngine(), 0
shell = os.path.dirname(os.path.abspath(__file__)) + "/../../profile/airootfs/usr/share/dynos/shell/"
result = js.evaluate(re.sub(r"^\.pragma.*$", "", open(shell + "physics/Morph.js", encoding="utf-8").read(), flags=re.M))
assert not result.isError(), result.toString()

def ok(what, good, seen=""):
    global failed
    failed += not good
    print("OK    " if good else "FAILED", what, "" if good else seen)

EDGE = 1e-9
for name, w, h, corner, x, y, size in (("a menu", 224, 176, 16, 0, 0, 32), ("a menu above the Dock", 200, 116, 16, 100, 116, 32), ("a menu at the edge of the screen", 224, 400, 16, 224, 250, 32),
                                       ("a submenu", 150, 82, 16, 12, 12, 24), ("a folder of the Dock", 560, 420, 32, 300, 470, 56), ("a question", 340, 160, 24, 170, 80, 48)):
    def at(p):
        s = js.evaluate(f"at({p!r}, {{ width: {w}, height: {h} }}, {corner}, {{ x: {x}, y: {y}, size: {size} }})")
        return {k: s.property(k).toNumber() for k in ("x", "y", "width", "height", "radius")}
    all = [at(i / 1000) for i in range(1001)]
    born, last = at(js.evaluate("BORN").toNumber()), all[-1]
    ok(f"{name}: born as a circle about its point", abs(born["width"] - size) < EDGE and abs(born["height"] - size) < EDGE and abs(born["radius"] - size / 2) < EDGE and abs(born["x"] + size / 2 - x) < EDGE and abs(born["y"] + size / 2 - y) < EDGE, born)
    ok(f"{name}: a circle all the way out of nothing", all[0]["width"] == 0 and max(abs(s["width"] - s["height"]) + abs(2 * s["radius"] - s["width"]) for s in all[:80]) < EDGE)
    ok(f"{name}: at last exactly where it belongs", last == {"x": 0, "y": 0, "width": w, "height": h, "radius": corner}, last)
    edges = [[s["x"], s["y"], -s["x"] - s["width"], -s["y"] - s["height"]] for s in all[80:]]
    ways = [{(b[k] > a[k] + EDGE) - (b[k] < a[k] - EDGE) for a, b in zip(edges, edges[1:])} - {0} for k in range(4)]
    ok(f"{name}: no edge turns back", max(map(len, ways)) <= 1, ways)
    ok(f"{name}: the corners always fit", min(min(s["width"], s["height"]) / 2 - s["radius"] for s in all) > -EDGE)
    inks = [js.evaluate(f"ink({i / 1000})").toNumber() for i in range(1001)]
    parts = [js.evaluate(f"part({{ width: {s['width']!r}, height: {s['height']!r}, radius: {s['radius']!r} }}, {{ width: {w}, height: {h} }}, {corner})").toNumber() for s in all]
    def out(s, part): # how far its own round corner reaches over that of the shape
        cut = corner * part * (1 - 2 ** -0.5); return math.hypot(max(0, s["radius"] - (s["width"] - w * part) / 2 - cut), max(0, s["radius"] - (s["height"] - h * part) / 2 - cut)) - s["radius"]
    ok(f"{name}: what is on it comes after the shape, and fits, corners and all", inks[500] == 0 and inks[950] == 1 and inks == sorted(inks)
       and max(out(s, part) for s, part in zip(all, parts)) < 1e-6 and parts[-1] == 1, max(out(s, part) for s, part in zip(all, parts)))
print("Some tests failed." if failed else "All passed.")
sys.exit(failed > 0)
