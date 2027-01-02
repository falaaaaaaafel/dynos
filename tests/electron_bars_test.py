#!/usr/bin/env python3
"""Apps made with Electron show the three lights of dynOS and no second set of window buttons (label-keys, keys/bars.js).   usage: electron_bars_test.py"""
import glob, hashlib, json, os, shutil, struct, subprocess, sys, tempfile
from pathlib import Path

TOOL = Path(__file__).resolve().parents[1] / "profile/airootfs/usr/local/lib/dynos/label-keys"; failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
STUB = """const Module = require("module"), load = Module._load
class BrowserWindow { constructor(how) { this.how = how; console.log("WINDOW " + JSON.stringify(how)) } setTitleBarOverlay() { throw new Error("Titlebar overlay is not enabled") } static getAllWindows() { return [] } }
const electron = {}
for (const [name, value] of Object.entries({ BrowserWindow, app: { on() {}, getPath: () => process.env.XDG_CONFIG_HOME } })) Object.defineProperty(electron, name, { enumerable: true, get: () => value })
Module._load = function (name, ...more) { return name === "electron" ? electron : load.call(this, name, ...more) }"""
MAIN = """const { BrowserWindow } = require("electron")
const w = new BrowserWindow({ width: 7, titleBarStyle: "hidden", titleBarOverlay: { height: 30 } }); w.setTitleBarOverlay({ color: "#fff" }); new BrowserWindow({ width: 8 })
class Own extends BrowserWindow { mine() { return 1 } }
console.log("SAME", w instanceof BrowserWindow, BrowserWindow.getAllWindows().length, new Own({ width: 9 }).mine())"""
def archive(files):
    listed, body = {}, b""
    for name, text in files.items(): listed[name] = {"size": len(text), "offset": str(len(body))}; body += text.encode()
    head = json.dumps({"files": listed}).encode(); padded = head + b"\0" * (-len(head) % 4)
    return struct.pack("<4I", 4, len(padded) + 8, len(padded) + 4, len(head)) + padded + body
def content(file):
    data = file.read_bytes(); _, size, _, length = struct.unpack("<4I", data[:16]); listed = json.loads(data[16:16 + length])["files"]
    return {n: data[8 + size + int(e["offset"]):][:e["size"]].decode() for n, e in listed.items()}

with tempfile.TemporaryDirectory() as place:
    root = Path(place); (root / "stub.js").write_text(STUB); adapt = lambda: subprocess.run([sys.executable, "-B", TOOL, root], capture_output=True, text=True, env={**os.environ, "HOME": place})
    plain, code, arch = root / "opt/plain/resources/app", root / "usr/share/code/resources/app", root / "usr/lib/code"; packed = root / "opt/packed/resources/app.asar"
    for folder in (plain, code, arch, packed.parent): folder.mkdir(parents=True)
    product = json.dumps({"nameShort": "Code", "applicationName": "code", "dataFolderName": ".vscode"})
    (plain / "package.json").write_text('{"name": "plain", "main": "./main.js"}'); (plain / "main.js").write_text(MAIN)
    (code / "package.json").write_text('{"name": "Code", "main": "./out/main.js", "type": "module"}'); (code / "out").mkdir(); (code / "out/main.js").write_text('console.log("CODE RUNS")'); (code / "product.json").write_text(product)
    (arch / "package.json").write_text('{"name": "code-oss-dev", "type": "module"}'); (arch / "code.mjs").write_text('#!/usr/bin/electron\nconsole.log("CODE RUNS")\n'); (arch / "product.json").write_text(product)
    packed.write_bytes(archive({"package.json": '{"name": "packed", "main": "main.js"}', "main.js": MAIN}))
    first = adapt(); hooks = [plain / "dynos-keys.cjs", code / "dynos-keys.cjs", arch / "dynos-keys.cjs"]
    ok("every kind of such an app is reached", all(h.exists() and "controlsStyle" in h.read_text() for h in hooks) and "controlsStyle" in content(packed)["dynos-keys.cjs"], first)
    state = lambda: {str(f): hashlib.sha256(f.read_bytes()).hexdigest() for f in root.rglob("*") if f.is_file()}
    was = state(); adapt(); ok("a second time changes nothing", state() == was)
    # One that an earlier dynOS has changed gets what is new, and still runs its own first file.
    for hook in hooks: text = hook.read_text(); at = text.index("// The window buttons"); end = text.find("module.exports", at); hook.write_text(text[:at] + (text[end:] if end > 0 else ""))
    had = content(packed); text = had["dynos-keys.cjs"]; had["dynos-keys.cjs"] = text[:text.index("// The window buttons")] + text[text.rindex("module.exports"):]; packed.write_bytes(archive(had)); adapt()
    ok("apps that were changed before get it too", {f: h for f, h in state().items() if "asar" not in f} == {f: h for f, h in was.items() if "asar" not in f} and content(packed)["dynos-keys.cjs"] == text)
    electron = next(iter(sorted(glob.glob("/usr/lib/electron*/electron"), reverse=True)), None); node = shutil.which("node") or electron
    if not node: print("NOT TESTED: what it does when such an app starts, there is neither node nor Electron")
    else:
        def run(file, *more, **env):
            got = subprocess.run([node, "-r", root / "stub.js", file, *more], capture_output=True, text=True, timeout=60, env={"PATH": "/usr/bin", "HOME": place, "ELECTRON_RUN_AS_NODE": "1", "XDG_CONFIG_HOME": place + "/config", **env}); return got.stdout + got.stderr
        (root / "unpacked").mkdir(); [(root / "unpacked" / n).write_text(t) for n, t in content(packed).items()]
        for what, folder in (("in files", plain), ("in an archive", root / "unpacked")):
            said = run(folder / "dynos-keys.cjs"); ok(f"an app {what} draws no buttons over its page, and the rest is as it wanted", 'WINDOW {"width":7,"titleBarStyle":"hidden","frame":false}' in said and 'WINDOW {"width":8}' in said and "SAME true 0 1" in said, said)
        mine = root / "config/Code/User/settings.json"
        for what, first in (("of files", code / "dynos-keys.mjs"), ("of Arch", arch / "code.mjs")):
            shutil.rmtree(root / "config", ignore_errors=True); said = run(first); ok(f"the Code {what} runs, and is told to draw none", "CODE RUNS" in said and mine.exists() and json.loads(mine.read_text()) == {"window.controlsStyle": "hidden"}, said)
        LINE = '\n    "window.controlsStyle": "hidden"'
        for what, before, after in (("what someone has set stays, comments too", '// mine {\n{\n  // size\n  "editor.fontSize": 15,\n}\n', '// mine {\n{' + LINE + ',\n  // size\n  "editor.fontSize": 15,\n}\n'), ("nothing set yet", "{}", "{" + LINE + "\n}"), ("only a comment in it", "{ /* } */ }", "{" + LINE + "\n /* } */ }"),
                                    ("who wants the buttons keeps them", '{"window.controlsStyle": "native"}', None), ("who wants another bar keeps it", '{"window.titleBarStyle": "native"}', None), ("what is no settings file is left alone", "[1]", None)):
            mine.write_text(before); said = run(arch / "code.mjs"); ok(what, mine.read_text() == (before if after is None else after) and "CODE RUNS" in said, mine.read_text() + said); run(arch / "code.mjs"); ok("   and a second start changes nothing", mine.read_text() == (before if after is None else after))
        mine.unlink(); run(arch / "code.mjs", "--user-data-dir=/nowhere"); ok("with a folder of its own the usual one is not touched", not mine.exists())
        (root / "config/Code/User").chmod(0o500); said = run(arch / "code.mjs"); ok("where nothing can be written the app starts all the same", "CODE RUNS" in said, said); (root / "config/Code/User").chmod(0o700)
print("Some tests failed." if failed else "All passed."); sys.exit(failed > 0)
