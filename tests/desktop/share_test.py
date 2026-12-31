#!/usr/bin/env python3
"""What can be shown to an app that wants to see the screen: the lists of the portal as names, and the answer. Needs PySide6."""
import json, pathlib, sys
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

app = QCoreApplication([]); js = QJSEngine(); failed = 0
code = (pathlib.Path(__file__).resolve().parents[2] / "profile/airootfs/usr/share/dynos/shell/panels/Share.js").read_text().replace(".pragma library", "")
loaded = js.evaluate(code + "\nthis.windows = windows; this.screens = screens; this.nameOf = nameOf; this.asked = asked")
if loaded.isError(): sys.exit(f"FAILED {loaded.toString()}")
def call(name, *values): return json.loads(js.evaluate(f"JSON.stringify({name}({', '.join(json.dumps(v) for v in values)}))").toString())
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

two = call("windows", "7[HC>]firefox[HT>]News - Page[HE>]94034[HA>]4294901761[HC>]org.dynos.Vault[HT>]a [HC>] b\nc[HE>]0[HA>]")
ok("two windows", two == [{"answer": "window:7", "app": "firefox", "title": "News - Page"}, {"answer": "window:4294901761", "app": "org.dynos.Vault", "title": "a [HC>] b c"}], two)
ok("no window", call("windows", "") == [])
ok("what is no window is left out", call("windows", "x[HC>]a[HT>]b[HE>]1[HA>]") == [])
some = call("screens", "5:eDP-1:0:0:1440:900;8:HDMI-A-1:-1920:0:1920:1080;")
ok("two screens", some == [{"answer": "screen:eDP-1", "name": "eDP-1"}, {"answer": "screen:HDMI-A-1", "name": "HDMI-A-1"}], some)
ok("a name with the signs of the list", call("screens", "5:a:b;c:0:0:10:10;4:DP-1:0:0:1:1;")[0]["name"] == "a:b;c")
ok("a broken list ends", call("screens", "9:eDP-1:0:0:1:1;") == [])
ok("names for people", [call("nameOf", "eDP-1", "Color LCD"), call("nameOf", "HDMI-A-1", "DELL U2720Q"), call("nameOf", "DP-2", "")] == ["Built-in Display", "DELL U2720Q", "Display DP-2"])
ok("only the pipe of a question gets the answer", call("asked", "/run/user/1000/dynos-share.a1B2c3D4/answer") and not any(call("asked", p) for p in ("/home/me/.bashrc", "/run/user/1000/../x/dynos-share.a/answer", "", "/run/dynos-share.a/answer; rm")))
print(f"{failed} failed." if failed else "All passed."); sys.exit(failed > 0)
