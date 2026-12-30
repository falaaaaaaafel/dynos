#!/usr/bin/env python3
"""The string that shows Dynio's voice in the island (VoiceString.js in packages/dynoshell).   usage: string_test.py DYNOSHELL"""
import re, subprocess, sys, tempfile
from pathlib import Path
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

patches = sorted((Path(__file__).resolve().parents[2] / "packages/dynoshell").glob("*.patch"))
text = "".join(p.read_text(encoding="utf-8") for p in patches)
part = re.search(r"^\+\+\+ b/components/data/VoiceString\.js\n@@.*\n((?:\+.*\n)+)", text, re.M)[1]      # a new file, so the patch holds all of it
app, js, failed = QCoreApplication([]), QJSEngine(), 0
r = js.evaluate("\n".join(l[1:] for l in part.splitlines() if not l.startswith("+.pragma"))); assert not r.isError(), r.toString()
def ev(code):
    r = js.evaluate(code); assert not r.isError(), r.toString(); return r.toVariant()
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, seen)

# The exact step against the equation itself, solved in very small steps
ev("""function rough(s, level, dt, loss, parts) { var at = s.at.slice(), v = s.speed.slice(), h = dt / parts
    for (var i = 0; i < parts; ++i) for (var n = 0; n < SHAPES; ++n) { var w = (n + 1) * PITCH, f = 2 * loss * w * SHARE[n] * level * Math.cos(w * (s.time + dt / 2) + n * 2.4)
        v[n] += h * (f - 2 * loss * v[n] - w * w * at[n]); at[n] += h * v[n] } return { at: at, speed: v, time: s.time + dt } }
    var a = pluck(rest(), 0.2, 0.5), b = a; for (var i = 0; i < 40; ++i) { a = step(a, 0.6, 1 / 60, LOSS); b = rough(b, 0.6, 1 / 60, LOSS, 2000) }""")
gap = max(abs(x - y) for x, y in zip(ev("a.at"), ev("b.at"))); ok("a step is the solution of the equation", gap < 2e-3, f"{gap:.5f}")
most = ev("var s = rest(), most = 0, late = 0; for (var i = 0; i < 1800; ++i) { s = step(s, 1, 1 / 60, LOSS); var m = Math.max.apply(null, heights(s, 65).map(Math.abs)); most = Math.max(most, m); if (i > 600) late = Math.max(late, m) } most")
ok("the loudest voice stays inside", 0.55 < most <= 1.02, f"{most:.3f}")
half = ev("var s = rest(), most = 0; for (var i = 0; i < 1800; ++i) { s = step(s, 0.5, 1 / 60, LOSS); most = Math.max(most, Math.max.apply(null, heights(s, 65).map(Math.abs))) } most")
ok("half as loud is half as wide", abs(half * 2 - most) < 1e-6, f"{half:.3f}")
ends = ev("var h = heights(s, 65); [h[0], h[64]]"); ok("its ends stand still", max(map(abs, ends)) < 1e-9)
fps = ev("""function after(rate) { var s = pluck(rest(), 0.08, 0.5); for (var i = 0; i < rate; ++i) s = step(s, 0, 1 / rate, RINGING); return heights(s, 33) }
    var x = after(30), y = after(144), d = 0; for (var i = 0; i < 33; ++i) d = Math.max(d, Math.abs(x[i] - y[i])); d"""); ok("the same at 30 and at 144 pictures a second", fps < 1e-9, f"{fps:.1e}")
top = ev("Math.max.apply(null, heights(pluck(rest(), 0.25, 0.5), 65))"); ok("a pluck pulls it as high as asked", 0.42 < top < 0.55, f"{top:.3f}")
left = ev("var s = pluck(rest(), 0.08, 0.5); for (var i = 0; i < 900; ++i) s = step(s, 0, 1 / 60, LOSS); energy(s)"); ok("and it comes to rest", left < 1e-5, f"{left:.1e}")
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
