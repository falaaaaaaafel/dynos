#!/usr/bin/env python3
"""The compositor's settings in the order in which they are loaded: DynoShell's hyprland.lua, dynOS's, what was chosen in Settings,
the shortcuts, and what somebody wrote themself. A mistake here would leave a black screen, so it is run with a real Lua.
usage: LUA=lua compositor_test.py DYNOSHELL, changed or not      Needs PySide6 and Lua 5.4 or newer."""
import os, re, shutil, subprocess, sys, tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent; ROOT = HERE.parents[1]
failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

lua = os.environ.get("LUA") or shutil.which("lua")
if not lua: sys.exit("no Lua here: set LUA")
work = Path(tempfile.mkdtemp()); shell = work / "dynoshell"
shutil.copytree(sys.argv[1], shell, ignore=shutil.ignore_patterns(".git"))
if not (shell / "components/data/Sun.js").exists():
    for patch in sorted((ROOT / "packages/dynoshell").glob("*.patch")): subprocess.run(["patch", "-p1", "-E", "-s", "-d", shell, "-i", patch], check=True)

os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtCore import QCoreApplication, QUrl
from PySide6.QtQml import QQmlComponent, QQmlEngine
app = QCoreApplication([]); engine = QQmlEngine()
part = QQmlComponent(engine); part.setData(f'''import QtQml
import "{(shell / "components/data").as_uri()}/InputSettings.js" as Input
import "{(shell / "components/data").as_uri()}/Keybindings.js" as Keys
QtObject {{
    function options(json) {{ return Input.fileText(Input.parse(json), null, ["qs"], {{}}) }}
    function keys(json) {{ return Keys.confText(Keys.parseBindings(json), ["qs"]) }}
}}'''.encode(), QUrl.fromLocalFile(str(work / "x.qml")))
write = part.create(); assert write, part.errorString()

def run(options="{}", keys="{}", own=None):
    folder = Path(tempfile.mkdtemp(dir=work)); shutil.copy(shell / "config/hyprland.lua", folder)
    (folder / "input-options.lua").write_text(write.options(options)); (folder / "keybinds.lua").write_text(write.keys(keys))
    if own is not None: (folder / "custom.lua").write_text(own)
    done = subprocess.run([lua, HERE / "compositor.lua", folder], capture_output=True, text=True, env={**os.environ, "HOME": str(folder)},)
    said = [line.split("\t") for line in done.stdout.splitlines()]
    for wrong in [done.stderr[-600:]] * bool(done.returncode) + [s[1] for s in said if s[0] == "problem"]: problems.append(wrong)
    return said
problems = []
last = lambda said, name: next((s[2] for s in reversed(said) if s[0] == "set" and s[1] == name), None)
gestures = lambda said: {s[1]: s[2] for s in said if s[0] == "gesture"}
events = lambda said: [s[1] for s in said if s[0] == "dispatch"]

source = (shell / "config/hyprland.lua").read_text(); default = "/usr/share/dynos/hyprland.lua"
ok("DynoShell loads what dynOS sets up", default in source)
(shell / "config/hyprland.lua").write_text(source.replace(default, str(ROOT / "profile/airootfs/usr/share/dynos/hyprland.lua")))

plain = run()
ok("everything loads", plain and not problems, problems)
ok("the look is that of dynOS", last(plain, "decoration.rounding") == "32" and last(plain, "general.border_size") == "0", last(plain, "decoration.rounding"))
ok("three fingers drag, a short press with Command is a click", last(plain, "input.touchpad.drag_3fg") == "1" and int(last(plain, "binds.drag_threshold")) > 0)
ok("four fingers swipe, none with three", {"4 horizontal", "4 up", "4 down", "5 pinch", "4 horizontal SUPER", "4 vertical SUPER", "2 pinch SUPER"} == set(gestures(plain)), gestures(plain))
binds = {s[1]: s[2] for s in plain if s[0] == "bind"}
ok("Command moves a window, Option too resizes it", binds.get("SUPER + mouse:272") == "dsp.window.drag()" and binds.get("SUPER + ALT + mouse:272") == "dsp.window.resize()", binds)
ok("a click with Option or Command is told, and goes on to whoever it was for", {(s[1], *s[2:]) for s in plain if s[0] == "bind" and "dynos-click" in s[2]} == {("ALT + mouse:272", "dsp.event(dynos-click option)", "goes on"),
    ("SUPER + mouse:272", "dsp.event(dynos-click command)", "goes on"), ("SUPER + ALT + mouse:272", "dsp.event(dynos-click option command)", "goes on")}, [s for s in plain if "mouse:272" in str(s)])
said = events(plain)
ok("up is Mission Control and never the windows of the app", "dsp.event(dynos-gesture vertical update 0.3333)" in said and "dsp.event(dynos-gesture vertical update 0.0000)" in said, said)
ok("down is the windows of the app", "dsp.event(dynos-gesture vertical update -0.8333)" in said, said)
ok("with Command a window goes along, both ways", {"dsp.window.move(workspace=r+1)", "dsp.window.move(workspace=r-1)"} <= set(said), said)

chosen = run('{"windowRounding": 20, "touchpadNaturalScroll": false, "gestureUp": "spotlight", "gesturePinch": "off", "gestureSwipe": "off"}')
key = "touchpad.natural_scroll"
ok("what is chosen in Settings counts", last(chosen, "input." + key) == "false", [s for s in chosen if key in str(s)])
ok("gestures are what was chosen", "4 horizontal" not in gestures(chosen) and not {"4 pinch", "5 pinch"} & set(gestures(chosen)) and gestures(chosen).get("4 up") == "function", gestures(chosen))
hands = [gestures(run(f'{{"gesturePinch": "{what}"}}')) for what in ("dynos", "fullscreen")]
ok("a pinch is the whole hand, whatever it does: four fingers only swipe", [h.get("5 pinch") for h in hands] == ["table", "string"] and not any("4 pinch" in h for h in hands), hands)
ok("fingers that are interrupted say so", "dsp.event(dynos-gesture vertical cancel 0.0000)" in said and "dsp.event(dynos-gesture vertical end -0.8333)" in said, said)
swipes = run('{"touchpadThreeFingerDrag": 0}')
ok("without the drag three fingers swipe", last(swipes, "input.touchpad.drag_3fg") == "0" and "3 horizontal" in gestures(swipes) and "4 up" not in gestures(swipes), gestures(swipes))
for what in ("off", "control-centre", "dashboard", "notifications", "scratchpad", "fullscreen", "float", "dynos"):
    each = run(f'{{"gestureUp": "{what}", "gestureDown": "{what}"}}')
    ok(f"up and down can be {what}", each and ("4 up" in gestures(each)) == (what != "off"), gestures(each))

own = run(own='hl.config({ decoration = { rounding = 5 } })\nhl.bind("SUPER + M", hl.dsp.exec_cmd("mine"))')
ok("the last word is one's own", last(own, "decoration.rounding") == "5")
order = [s for s in own if len(s) > 1 and s[1] == "SUPER + M"]
ok("one key does one thing", order and order[-1][0] in ("off", "bind") and any(s[0] == "off" for s in order), order)
ok("nothing went wrong on the way", not problems, problems)
broken = run(own="this is no Lua")
ok("a mistake of one's own is told, and takes nothing with it", len(problems) == 1 and "custom.lua" in problems[0] and gestures(broken) == gestures(plain), problems)
shutil.rmtree(work); sys.exit(bool(failed))
