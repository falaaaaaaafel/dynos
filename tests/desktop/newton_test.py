#!/usr/bin/env python3
# Newton.js of the desktop against a plain step-by-step simulation, against textbook results, and against Newton.hpp
# (same constants). Needs PySide6 for its JavaScript engine: python3 tests/desktop/newton_test.py
import math, pathlib, re, sys
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

root = pathlib.Path(__file__).resolve().parents[2]
source = (root / "profile/airootfs/usr/share/dynos/shell/physics/Newton.js").read_text()
app = QCoreApplication([]); js = QJSEngine(); failed = 0
r = js.evaluate(source.replace(".pragma library", ""), "Newton.js"); assert not r.isError(), r.toString()
def run(code):
    v = js.evaluate(code); assert not v.isError(), v.toString() + " in " + code
    return v.toVariant()
def check(what, good):
    global failed; print(("OK     " if good else "FAILED ") + what); failed += not good
def simulate(x, v, t, pull, h=2e-5):
    for _ in range(round(t / h)):
        k1 = pull(x, v); k2 = pull(x + v*h/2, v + k1*h/2); k3 = pull(x + (v + k1*h/2)*h/2, v + k2*h/2); k4 = pull(x + (v + k2*h/2)*h, v + k3*h)
        x += v*h + (k1 + k2 + k3)*h*h/6; v += (k1 + 2*k2 + 2*k3 + k4)*h/6
    return x, v
g = run("g()")

good = True
for z in (0.3, 0.66, 1.0, 1.5):
    for t in (0.05, 0.3):
        a = run(f"springAt({{omega:17,zeta:{z}}},-120,800,{t})"); b = simulate(-120, 800, t, lambda x, v: -289*x - 34*z*v)
        good &= abs(a["x"] - b[0]) < 1e-3 and abs(a["v"] - b[1]) < 1e-1
check("springs match the simulation", good)
a = run("slideAt(slideOf(1500),0.2)"); b = simulate(0, 1500, 0.2, lambda x, v: -0.35*g - v/0.16)
check("sliding matches the simulation", abs(a["x"] - b[0]) < 1e-2)

L, A = 90, math.radians(50)
good = all(abs(run(f"pendulumAt({L},{A},{t})") - simulate(A, 0, t, lambda x, v: -g/L*math.sin(x))[0]) < 1e-6 for t in (0.1, 0.33, 0.8))
check("a pendulum at 50 degrees matches the simulation", good)
T = run(f"pendulumPeriod({L},{A})")
check("its period is longer than a clock's by the textbook series", abs(T / (2*math.pi*math.sqrt(L/g)) - (1 + A**2/16 + 11*A**4/3072 + 173*A**6/737280)) < 1e-5)

one = run("bounceAt(jumpTo(60),0.5,1e-9+2*jumpTo(60)/g()+jumpTo(60)*0.5/g())")
check("a bounce with half the speed goes a quarter as high", abs(one["y"] - 15) < 1e-3 and one["hits"] == 1)
v = run("collide(2,30,5,-10,1)")
check("impact keeps momentum and energy", abs(2*v[0] + 5*v[1] - 10) < 1e-9 and abs(2*v[0]**2 + 5*v[1]**2 - 2300) < 1e-6)
v = run("collide(1,30,1,0,1)"); check("equal balls swap their speeds", abs(v[0]) < 1e-9 and abs(v[1] - 30) < 1e-9)
c = [run(f"cradleAt({L},0.6,{T6*k},1)") for T6 in [run(f"pendulumPeriod({L},0.6)")] for k in (0, 0.25, 0.5, 0.75, 1)]
check("the cradle hands its swing over and back", abs(c[0][0] + 0.6) < 1e-6 and abs(c[2][1] - 0.6) < 1e-6 and abs(c[4][0] + 0.6) < 1e-6 and c[2][0] == 0)
s = run(f"(function(){{var s={{angle:0.4,speed:0}};for(var i=0;i<30;++i)s=swing(s,{L},0,0,0,1/60);return s}})()")
check("a hanging icon swings as the exact pendulum", abs(s["angle"] - run(f"pendulumAt({L},0.4,0.5)")) < 1e-4)

hpp = (root / "packages/hyprland/dynos/Newton.hpp").read_text()
same = True
for name in ("gravity", "friction", "film", "restitution"):
    same &= float(re.search(rf"double {name}\s*=\s*([\d.]+)", hpp).group(1)) == run(f"world.{name}")
same &= float(re.search(r"METRE = (\d+)", hpp).group(1)) == run("METRE")
for name in ("GLASS", "GEL", "RUBBER"):
    p = re.search(name + r" = \{([\d.]+), ([\d.]+)\}", hpp).groups(); same &= (float(p[0]), float(p[1])) == (run(name + ".softness"), run(name + ".damping"))
check("the compositor uses the same constants", same)
print("Some tests failed." if failed else "All passed."); sys.exit(failed > 0)
