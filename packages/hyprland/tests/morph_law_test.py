#!/usr/bin/env python3
"""Do the menus of all apps (dynos/Morph.hpp) open by the same law as those of the desktop (physics/Morph.js, Morph.qml, Newton.js)? Needs g++ and PySide6."""
import os, re, subprocess, sys, tempfile
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

here = os.path.dirname(os.path.abspath(__file__)); shell = here + "/../../../profile/airootfs/usr/share/dynos/shell/"; own = here + "/../dynos/"
app, js, failed = QCoreApplication([]), QJSEngine(), 0
def text(p): return open(p, encoding="utf-8").read()
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, seen)
def load(p, names): r = js.evaluate("var %s=(function(){%s; return {%s}})()" % (p[0], re.sub(r"^\.(pragma|import).*$", "", text(shell + p[1]), flags=re.M), ", ".join(f"{n}: {n}" for n in names.split()))); assert not r.isError(), r.toString()
load(("Newton", "physics/Newton.js"), "GEL springOf"); load(("Optics", "physics/Optics.js"), "capillary"); load(("Corner", "look/Corner.js"), "powerOf POWER"); load(("Law", "physics/Morph.js"), "at ink glass fits part BORN SEED")
v = lambda e: js.evaluate(e).toNumber()

with tempfile.TemporaryDirectory() as d:
    subprocess.run(["g++", "-std=c++26", "-O1", "-I" + own, here + "/morph-test.cpp", "-o", d + "/morph"], check=True)
    lines = [list(map(float, l.split())) for l in subprocess.run([d + "/morph", "say"], capture_output=True, text=True, check=True).stdout.splitlines()]
    open(d + "/p.cpp", "w").write('#include "Corner.hpp"\n#include "Morph.hpp"\n#include <cstdio>\nint main(){ for (int s = 10; s <= 400; s += 10) for (int r = 0; r <= s / 2; ++r) std::printf("%d %d %.12g\\n", s, r, Dynos::cornerPower(r, s)); const auto A = Dynos::Morph::opening({}, 224, 300).spring, B = Dynos::Morph::closing({}, 224, 300, {}).spring; std::printf("0 0 %.12g\\n0 0 %.12g\\n", A.omega, B.omega); }')
    subprocess.run(["g++", "-std=c++26", "-O1", "-I" + own, d + "/p.cpp", "-o", d + "/p"], check=True)
    corners = [list(map(float, l.split())) for l in subprocess.run([d + "/p"], capture_output=True, text=True, check=True).stdout.splitlines()]
menus = ((224, 176, 12, 0, 0), (200, 116, 12, 100, 116), (224, 400, 12, 230, 250), (150, 82, 12, 12, 12), (90, 28, 12, 40, -14), (560, 420, 12, 300, 470)); worst = 0
for n, row in enumerate(lines):
    w, h, c, x, y = menus[n // 1001]; p = row[0] / 1000
    s = js.evaluate(f"(function(){{ var s = Law.at({p!r}, {{ width: {w}, height: {h} }}, {c}, {{ x: {x}, y: {y}, size: Law.SEED }}); return [s.x, s.y, s.width, s.height, s.radius, Law.ink({p!r}), Law.part(s, {{ width: {w}, height: {h} }}, {c}), Law.glass({p!r})] }})()")
    worst = max(worst, max(abs(s.property(i).toNumber() - row[1 + i]) for i in range(8)))
ok("the same shape at 1001 moments of six menus", len(lines) == 6 * 1001 and worst < 1e-6, f"{worst:.2g} px")
worst = max(abs(v(f"Corner.powerOf({r}, {s})") - p) for s, r, p in corners[:-2]); ok("the same corner at every size", worst < 1e-9, f"{worst:.2g}")
qml = text(shell + "physics/Morph.qml"); sizes = re.search(r"Math\.max\((\d+), Math\.min\((\d+), Math\.max\(morph\.width, morph\.height\)\)\); material: Newton\.(\w+); fine: ([\d.]+)", qml); hpp = text(own + "Morph.hpp")
there = re.search(r"SMALLEST = (\d+), LARGEST = (\d+), FINE = ([\d.]+)", hpp)
ok("the same sizes and the same end", bool(sizes and there) and sizes[1] == there[1] and sizes[2] == there[2] and float(sizes[4]) == float(there[3]), sizes and sizes[0][:40])
for k, way in ((-2, "there"), (-1, "back")): material = sizes[3]; ok(f"the same spring {way}, {material}", abs(v(f"Newton.springOf(300, Newton.{material}).omega") - corners[k][2]) < 1e-9, f"{corners[k][2]:.2f}/s")
print("Some tests failed." if failed else "All passed."); sys.exit(failed > 0)
