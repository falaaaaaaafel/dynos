#!/usr/bin/env python3
"""The names of keys: the same rules in the fonts (sign-keys), in texts of apps (label-keys) and on pages (keys.js), and a table of
the shortcuts that belong to the desktop which agrees with the desktop.   usage: keys_test.py
Fonts need fontTools and uharfbuzz (python-fonttools, python-uharfbuzz), pages node or the jsc of macOS; what is missing is said."""
import json, re, runpy, shutil, string, struct, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]; FILES = ROOT / "profile/airootfs"; KEYS = FILES / "usr/share/dynos/keys"; TOOLS = FILES / "usr/local/lib/dynos"; failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
examples = json.loads((ROOT / "tests/keys/examples.json").read_text("utf-8")); taken = json.loads((KEYS / "taken.json").read_text("utf-8"))
def wrong(shown): return [(text, seen, want) for (text, want), seen in zip(examples, shown) if seen != want]

# 1. Texts of apps
sys.argv = ["label-keys", "/nonexistent"]; mac = runpy.run_path(str(TOOLS / "label-keys"), run_name="tool")["mac"]
ok(f"label-keys: {len(examples)} names", not (w := wrong([mac(t) for t, _ in examples])), w)
ok("a second time changes nothing", all(mac(want) == want for _, want in examples), [w for _, w in examples if mac(w) != w])

# 2. The table and the desktop. What ⌘ and a key do there, an app never hears.
names = {"escape": "escape", "return": "return", "tab": "tab", "space": "space", "grave": "grave"}
binds = [b.lower().replace(" ", "").split("+") for b in re.findall(r'^bind\("([^"]+)"', (FILES / "usr/share/dynos/hyprland.lua").read_text("utf-8"), re.M)]
desk = {("".join(sorted({"shift": "S", "alt": "A"}[m] for m in b[1:-1])), b[-1]) for b in binds if b[0] == "super" and "ctrl" not in b and not b[-1].startswith("mouse")}
does_the_same = {("", "q")}                                       # ⌘Q quits, as it does in the app
ok("every shortcut of the desktop is in taken.json", not (w := {d for d in desk - does_the_same if d[1] not in taken["app"].get(d[0], {})}), w)
rules = [line.split("#")[0].split("=") for line in (FILES / "usr/share/dynos/keys.conf").read_text("utf-8").splitlines() if "=" in line and ":" not in line and not line.startswith(("#", "command"))]
conf = {tuple(sorted(a.strip().split("+"))): b.strip() for a, b in rules}
moved = lambda held, key: conf.get(tuple(sorted((["shift"] if held else []) + ["alt", key])))
for held, kinds in taken["app"].items():
    for key, kind in kinds.items():
        if kind == "A": ok(f"⌥{'⇧' * bool(held)}{key} is Control and {key} to an app", moved(held, key) == ("ctrl+shift+" if held else "ctrl+") + key, moved(held, key))
        else: ok(f"⌘{held}{key} is not for apps", (held, key) in desk or "super+" + key in {"+".join(k) for k in conf} | {"+".join(reversed(k)) for k in conf}, (held, key))
ok("each key has a name", all(k in taken["names"] for kinds in taken["app"].values() for k in kinds))
menus = (FILES / "usr/share/dynos/shell/menus/AppMenus.js").read_text("utf-8"); listed = re.sub(r'(\w+): ', r'"\1": ', re.search(r"^const TAKEN = (.*)$", menus, re.M).group(1))
ok("the menus in the island say the same", {held: {k: kind for sign, kind in (("⌃", "T"), ("⌥", "A")) for k in signs.get(sign, "").split()} for held, signs in json.loads(listed).items()} == taken["app"], listed)

# 3. Pages
shell = shutil.which("node") or next((p for p in ("/System/Library/Frameworks/JavaScriptCore.framework/Versions/A/Helpers/jsc",) if Path(p).exists()), None)
if shell:
    with tempfile.TemporaryDirectory() as d:
        script = Path(d) / "t.js"
        script.write_text((KEYS / "keys.js").read_text("utf-8") + f"\n;const out = {json.dumps([t for t, _ in examples])}.map(t => dynosKeys({{defaultView: {{}}}}, {json.dumps(taken)})(t)); (typeof print === 'function' ? print : console.log)(JSON.stringify(out))", "utf-8")
        seen = subprocess.run([shell, str(script)], capture_output=True, text=True); out = json.loads(seen.stdout) if seen.stdout.startswith("[") else []
    ok(f"keys.js: {len(examples)} names", len(out) == len(examples) and not (w := wrong(out)), seen.stderr or (wrong(out) if out else seen.stdout))
else: print("NOT TESTED: pages, there is no node")

# 4. Apps made with Electron: an archive, an app that lies open, and the Code of Arch
with tempfile.TemporaryDirectory() as d:
    def pack(files):
        at, listed = 0, {}
        for name, text in files.items(): listed[name] = {"size": len(text), "offset": str(at)}; at += len(text)
        head = json.dumps({"files": {**listed, "deep": {"files": {}}}}).encode(); full = head + b"\0" * (-len(head) % 4)
        return struct.pack("<4I", 4, len(full) + 8, len(full) + 4, len(head)) + full + b"".join(files.values())
    def unpack(data):
        _, size, _, length = struct.unpack("<4I", data[:16]); listed = json.loads(data[16:16 + length])["files"]
        return {n: data[8 + size + int(e["offset"]):8 + size + int(e["offset"]) + e["size"]] for n, e in listed.items() if "offset" in e}
    root = Path(d) / "root"; app = root / "opt/Notes/resources"; app.mkdir(parents=True); archive = app / "app.asar"
    archive.write_bytes(pack({"main.js": b"module.exports = 1", "package.json": b'{"name": "notes", "main": "main.js"}'})); archive.chmod(0o640)
    module = root / "opt/Coder/resources/app"; module.mkdir(parents=True); (module / "package.json").write_text('{"type": "module", "main": "./out/main.js"}')
    code = root / "usr/lib/code"; code.mkdir(parents=True); (code / "package.json").write_text('{"type": "module", "main": "./out/main.js"}'); (code / "code.mjs").write_text('#!/usr/bin/electron\nimport { app } from "electron/main";\n')
    pak = root / "opt/Browser/locales/en-US.pak"; pak.parent.mkdir(parents=True); pak.write_bytes(struct.pack("<IIHH", 5, 1, 2, 0) + struct.pack("<HIHIHI", 1, 30, 2, 33, 0, 37) + b"\x1f\x8b\x08Ctrl"); (root / "opt/Browser/chrome").touch()
    tools = Path(d) / "tools"; shutil.copytree(TOOLS, tools / "local/lib/dynos"); shutil.copytree(KEYS, tools / "share/dynos/keys")
    for old in (tools / "share/dynos/keys").glob("*.crx"): old.unlink()
    broken = root / "opt/Broken/resources"; broken.mkdir(parents=True); (broken / "app.asar").write_bytes(b"nothing of the kind")
    image = Path(d) / "image/usr"; image.mkdir(parents=True); (image / "share").symlink_to(tools / "share")
    made = shutil.which("openssl") and subprocess.run([sys.executable, str(ROOT / "build/make-extension.py"), str(image.parent)], capture_output=True, text=True)
    run = lambda: subprocess.run([sys.executable, str(tools / "local/lib/dynos/label-keys"), str(root)], capture_output=True, text=True); first = run(); inside = unpack(archive.read_bytes())
    ok("an archive runs our file first, then its own", json.loads(inside["package.json"])["main"] == "dynos-keys.cjs" and b'require("./main.js")' in inside["dynos-keys.cjs"] and inside["main.js"] == b"module.exports = 1" and archive.stat().st_mode & 0o777 == 0o640, inside)
    ok("a module is imported", json.loads((module / "package.json").read_text())["main"] == "dynos-keys.mjs" and (module / "dynos-keys.mjs").read_text().endswith('import "./out/main.js";\n') and (module / "dynos-keys.cjs").exists())
    ok("Code, whose first line is for the shell", (code / "code.mjs").read_text().startswith('#!/usr/bin/electron\nimport "./dynos-keys.cjs";\nimport { app }') and (code / "dynos-keys.cjs").exists())
    ok("what is no archive is named and stays", "Broken" in first.stderr and (broken / "app.asar").read_bytes() == b"nothing of the kind", first.stderr)
    told = list((root / "opt/Browser/extensions").glob("*.json")) if made and (root / "opt/Browser/initial_preferences").exists() else []
    if made: ok("a browser is told about the extension", len(told) == 1 and re.fullmatch("[a-p]{32}", told[0].stem) and Path(json.loads(told[0].read_text())["external_crx"]).read_bytes()[:4] == b"Cr24", made.stderr or told)
    ok("and says ⌘ in its texts", pak.read_bytes().endswith("⌘".encode()), pak.read_bytes())
    before = {f: f.read_bytes() for f in root.rglob("*") if f.is_file()}; second = run()
    ok("a second time changes nothing there", before == {f: f.read_bytes() for f in root.rglob("*") if f.is_file()} and not second.stdout, second.stdout)
    if shell and "node" in shell: ok("our file is JavaScript", not (e := subprocess.run([shell, "--check", str(code / "dynos-keys.cjs")], capture_output=True, text=True).stderr), e)

# 5. Fonts
try: import uharfbuzz as hb; from fontTools.fontBuilder import FontBuilder; from fontTools.ttLib import TTFont, TTCollection; from fontTools.pens.ttGlyphPen import TTGlyphPen; from fontTools.pens.t2CharStringPen import T2CharStringPen; from fontTools.feaLib.builder import addOpenTypeFeaturesFromString
except ImportError as missing: print("NOT TESTED: fonts,", missing); hb = None
def font(place, kind="glyf", fixed=False, letters=None, licence="This Font Software is licensed under the SIL Open Font License, Version 1.1.", features=""):
    """A font of boxes with the letters of the examples; "+" has another form behind a capital, as in many fonts."""
    letters = letters or sorted({c for t, w in examples for c in t if c not in "⌘⇧⌥⌃⇥←→\u2064"} | {"é"} | set(string.ascii_letters))
    order = [".notdef"] + [f"g{ord(c)}" for c in letters] + ["plus.case"]; b = FontBuilder(1000, isTTF=kind == "glyf"); b.setupGlyphOrder(order); b.setupCharacterMap({ord(c): f"g{ord(c)}" for c in letters})
    wide = {g: 600 if fixed else 300 + 7 * (i % 50) for i, g in enumerate(order)}; shapes = {}
    for g in order:
        pen = TTGlyphPen(None) if kind == "glyf" else T2CharStringPen(wide[g], None); pen.moveTo((20, 0)); [pen.lineTo(p) for p in ((20, 700), (wide[g] - 20, 700), (wide[g] - 20, 0))]; pen.closePath(); shapes[g] = pen.glyph() if kind == "glyf" else pen.getCharString()
    b.setupGlyf(shapes) if kind == "glyf" else b.setupCFF("Box", {}, shapes, {}); b.setupHorizontalMetrics({g: (w, 20) for g, w in wide.items()}); b.setupHorizontalHeader(ascent=800, descent=-200); b.setupNameTable({"familyName": "Box", "styleName": "Regular", "licenseDescription": licence}); b.setupOS2(sCapHeight=700); b.setupPost()
    addOpenTypeFeaturesFromString(b.font, features or f"feature calt {{ sub [g{ord('C')} g{ord('K')}] g{ord('+')}' by plus.case; }} calt; feature liga {{ sub g{ord('W')} g{ord('W')} by plus.case; }} liga;"); b.save(place)
def reader(place, number=0):
    f = TTFont(place, fontNumber=number); order = f.getGlyphOrder(); names = {}
    for code, glyph in f.getBestCmap().items(): names.setdefault(glyph, chr(code))
    data = f["dyOS"].data; about = json.loads(data[:data.index(b"\n")]); signs = {order[about["first"] + i]: {"C": "⌘", "S": "⇧", "A": "⌥", "T": "⌃", "blank": "·"}[part] for i, part in enumerate(about["glyphs"])}
    own = hb.Font(hb.Face(hb.Blob.from_file_path(str(place)), number))
    def read(text, features=None):
        run = hb.Buffer(); run.add_str(text); run.guess_segment_properties(); hb.shape(own, run, features or {})
        return "".join(signs.get(g, names.get(g, "?")) for g in (order[i.codepoint] for i in run.glyph_infos)).replace("\u2064", ""), sum(p.x_advance for p in run.glyph_positions)
    return read
if hb:
    with tempfile.TemporaryDirectory() as d:
        d = Path(d); run = lambda *more: subprocess.run([sys.executable, "-B", str(TOOLS / "sign-keys"), *more], capture_output=True, text=True)
        font(d / "a.ttf"); font(d / "b.otf", "CFF "); font(d / "m.ttf", fixed=True); font(d / "own.ttf", licence="All rights reserved."); font(d / "icons.ttf", letters=list("abc"), features="languagesystem DFLT dflt;"); (d / "broken.ttf").write_bytes(b"\0\1\0\0nothing"); (d / "a.ttf").chmod(0o640)
        both = TTCollection(); both.fonts = [TTFont(d / "a.ttf"), TTFont(d / "b.otf")]; both.save(d / "two.ttc"); (d / "stored.ttf").hardlink_to(d / "a.ttf") if hasattr(Path, "hardlink_to") else __import__("os").link(d / "a.ttf", d / "stored.ttf")
        store = d / "store"; store.mkdir(); (d / "stored.ttf").rename(store / "object"); old = {f.name: f.read_bytes() for f in [*d.glob("*.*"), store / "object"]}
        first = run(str(d)); ok("a font nobody may change stays, and so do icons and a broken one", all((d / f).read_bytes() == old[f] for f in ("own.ttf", "icons.ttf", "broken.ttf")) and "broken.ttf stays" in first.stderr, first.stdout + first.stderr)
        ok("four of them changed", first.stdout.startswith("4 of 7"), first.stdout); ok("rights stay", (d / "a.ttf").stat().st_mode & 0o777 == 0o640); ok("another link to the file keeps the old one (Flatpak's store)", (store / "object").read_bytes() == old["object"])
        for name, number in (("a.ttf", 0), ("b.otf", 0), ("two.ttc", 0), ("two.ttc", 1)):
            read = reader(d / name, number); ok(f"{name}: {len(examples)} names", not (w := wrong([read(t)[0] for t, _ in examples])), w)
        read = reader(d / "a.ttf"); ok("with letters apart and without ligatures too", read("Ctrl+K", {"liga": False, "clig": False, "calt": False, "kern": False})[0] == "⌘K")
        fixed = reader(d / "m.ttf"); plain = [(t, w) for t, w in examples if "\u2064" not in t and "⌘" not in t]
        ok("in a font of one width no column moves", all(fixed(t)[1] == 600 * len(t) for t, _ in plain), [(t, fixed(t)) for t, _ in plain if fixed(t)[1] != 600 * len(t)])
        ok("and the names are the same", not (w := [(t, fixed(t)[0], w) for t, w in plain if fixed(t)[0].replace("·", "") != w]), w); marked = [(t, w) for t, w in examples if "\u2064" in t]
        ok("signs keep their cells as well", not (w := [(t, fixed(t), w) for t, w in marked if fixed(t)[0].replace("·", "") != w or fixed(t)[1] != 600 * len(t.replace("\u2064", ""))]), w); ok("the sign stands before its key", fixed("Ctrl+Shift+P")[0] == "·" * 9 + "⇧⌘P", fixed("Ctrl+Shift+P"))
        ok("Control in a terminal", [fixed(t, {"DYNT": True})[0].replace("·", "") for t in ("Ctrl+C", "Ctrl+Shift+C", "Alt+Ctrl+x", "ctrl")] == ["⌃C", "⌃⇧C", "⌃⌥x", "⌃"], [fixed(t, {"DYNT": True}) for t in ("Ctrl+C", "Ctrl+Shift+C")])
        ok("the font's own rules still work", TTFont(d / "a.ttf")["GSUB"].table.LookupList.LookupCount > 6 and read("WWC+")[0] == "?C?", read("WWC+"))
        now = {f: f.read_bytes() for f in d.glob("*.*")}; again = run(str(d)); ok("a second time changes nothing", again.stdout.startswith("0 of 7") and all(f.read_bytes() == b for f, b in now.items()), again.stdout)
        ok("--all is for the user's own computer", run("--all", str(d)).stdout.startswith("1 of 7")); ok("no leftovers", not list(d.rglob(".*")))
        tool = runpy.run_path(str(TOOLS / "sign-keys"), run_name="tool"); f = TTFont(d / "a.ttf"); data = f["dyOS"].data; f["dyOS"].data = data.replace(b'"version": 1', b'"version": 0'); f.save(d / "older.ttf")
        ok("newer rules take the place of older ones", run(str(d / "older.ttf")).stdout.startswith("1 of 1") and not (w := wrong([reader(d / "older.ttf")(t)[0] for t, _ in examples])), w)
        ok("and do not pile up", TTFont(d / "older.ttf")["GSUB"].table.LookupList.LookupCount == TTFont(d / "a.ttf")["GSUB"].table.LookupList.LookupCount)
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
