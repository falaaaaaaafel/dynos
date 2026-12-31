#!/usr/bin/env python3
"""The scales that Constants offers and applies: only those a display can have (Displays.js in packages/dynoshell), and the
island's own test of that file, run without node.   usage: scale_test.py DYNOSHELL"""
import json, re, subprocess, sys, tempfile
from pathlib import Path
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

app, js, failed, place = QCoreApplication([]), QJSEngine(), 0, tempfile.TemporaryDirectory()
tree = subprocess.run(["git", "-C", sys.argv[1], "archive", "HEAD", "components/data", "tests/unit"], check=True, capture_output=True).stdout
subprocess.run(["tar", "-xf", "-", "-C", place.name], input=tree, check=True)
for patch in sorted((Path(__file__).resolve().parents[2] / "packages/dynoshell").glob("*.patch")):      # only the parts of a patch for these files
    parts = re.split(r"(?m)^(?=diff --git )", patch.read_text(encoding="utf-8"))
    mine = "".join(p for p in parts if re.match(r"diff --git a/(components/data/(Displays|HyprEval|Quote)\.js|tests/unit/displays\.test\.cjs) ", p))
    if mine: subprocess.run(["patch", "-p1", "-s", "-E", "-d", place.name], input=mine.encode(), check=True)

def module(name):
    text = Path(place.name, "components/data", name).read_text(encoding="utf-8")
    needs = re.findall(r'^\.import "(\w+\.js)" as (\w+)$', text, re.M); body = re.sub(r"^\.(import|pragma).*$", "", text, flags=re.M)
    names = re.findall(r"^(?:function|var) (\w+)", body, re.M)
    return f"(function ({', '.join(n for _, n in needs)}) {{ {body}\nreturn {{ {', '.join(f'{n}: {n}' for n in names)} }} }})({', '.join(module(f) for f, _ in needs)})"
def run(code):
    r = js.evaluate(code)
    if r.isError(): sys.exit(f"FAILED {r.toString()} (line {r.property('lineNumber').toInt()})")
    return r.toVariant()
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, seen)

run("var m = " + module("Displays.js"))
fit = lambda w, h, s: run(f"m.fitScale({w}, {h}, {s})")
ok("175 % on a 2560x1600 panel is what Hyprland makes of it", fit(2560, 1600, 1.75) == 1.6667, fit(2560, 1600, 1.75))
ok("a scale that fits is left alone", all(fit(2560, 1600, s) == s for s in (1, 1.25, 1.28, 1.3333, 1.6, 1.6667, 2)) and fit(3840, 2160, 1.5) == 1.5)
for w, h in ((2560, 1600), (2880, 1800), (3072, 1920), (1920, 1080), (3840, 2160), (5120, 2880), (1366, 768)):
    offered = [float(o["value"]) for o in run(f"m.scaleOptions({{ width: {w}, height: {h}, scale: 1, scales: [] }})")]
    whole = lambda s: all(abs(n * 120 / round(s * 120) - round(n * 120 / round(s * 120))) < 1e-9 or abs(n / s - round(n / s)) < 1e-9 for n in (w, h))
    ok(f"{w}x{h} is offered only whole points, each once", all(map(whole, offered)) and len(offered) == len(set(offered)), offered)
screen = '{ name: "eDP-1", width: 2560, height: 1600, refresh: 60, x: 0, y: 0, scale: 1.6666666, transform: 0, disabled: false, modes: [], mirrorOf: "" }'
ok("a stored 1.75 is met by the screen as it is, so nothing is sent again", run(f'm.meets({screen}, {{ scale: 1.75 }})') is True)
ok("and the file for Hyprland holds the scale it can have", 'scale = "1.6667"' in run(f'm.configLua({{ "eDP-1": {{ scale: 1.75 }} }}, [{screen}])'))

# The island's own test, with as much of node's assert as it uses
run("""var said = [], same = function (a, b) { return JSON.stringify(sorted(a)) === JSON.stringify(sorted(b)) }
function sorted(v) { if (Array.isArray(v)) return v.map(sorted); if (v && typeof v === "object") { var o = {}; Object.keys(v).sort().forEach(function (k) { o[k] = sorted(v[k]) }); return o } return v === undefined ? "undefined" : v }
function fail(w, a, b) { throw new Error((w || "") + " " + JSON.stringify(a) + " is not " + JSON.stringify(b)) }
var assert = function (v, w) { if (!v) fail(w, v, true) }
assert.ok = assert; assert.equal = assert.strictEqual = function (a, b, w) { if (!Object.is(a, b)) fail(w, a, b) }
assert.notEqual = function (a, b, w) { if (Object.is(a, b)) fail(w, a, "another") }
assert.deepEqual = function (a, b, w) { if (!same(a, b)) fail(w, a, b) }
assert.match = function (a, r, w) { if (!r.test(a)) fail(w, a, String(r)) }; assert.doesNotMatch = function (a, r, w) { if (r.test(a)) fail(w, a, "no " + r) }
var console = { log: function (t) { said.push(String(t)) } }""")
test = re.sub(r"^#!.*", "", Path(place.name, "tests/unit/displays.test.cjs").read_text(encoding="utf-8"))
test = re.sub(r"\{ \.\.\.(\w+), ([^{}]*) \}", r"Object.assign({}, \1, { \2 })", test)      # Qt's engine cannot spread an object
run(f"(function (require, process) {{ {test}\n}})(function (n) {{ return n === './_load.cjs' ? function () {{ return m }} : assert }}, {{ exit: function () {{}} }})")
ok("the island's own test of its displays", bool(run("said.length")), run("said.join(' ')"))
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
