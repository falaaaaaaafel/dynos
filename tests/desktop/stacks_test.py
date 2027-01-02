#!/usr/bin/env python3
"""Stacks on the desktop: which file belongs to which pile, where the piles and the files of an open one lie, that a pile opens, is
turned through and closes under a hand with movements that never go back, what its menu asks of Vault, and that one Undo takes it
back. Needs PySide6: [VAULT=a dynos-vault that was just built] python3 tests/desktop/stacks_test.py"""
import atexit, datetime, json, os, pathlib, random, re, shutil, subprocess, sys, tempfile, time
os.environ["QT_QPA_PLATFORM"] = "offscreen"; os.environ["QT_QUICK_BACKEND"] = "software"
from PySide6.QtCore import QObject, QPoint, QPointF, QProcess, QProcessEnvironment, Qt, QUrl, Signal, Slot
from PySide6.QtGui import QGuiApplication, QWheelEvent
from PySide6.QtQml import QJSEngine
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest

root = pathlib.Path(__file__).resolve().parents[2]; shell = root / "profile/airootfs/usr/share/dynos/shell"; failed = 0; J = json.dumps
app = QGuiApplication(sys.argv[:1]); js = QJSEngine()
def say(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
def load(path):
    text = re.sub(r"^\.(pragma|import).*$", "", (shell / path).read_text(), flags=re.M); return text, re.findall(r"^(?:const|function) (\w+)", text, flags=re.M)
for name, path in (("Ground", "ground/Ground.js"), ("Stack", "dock/Stack.js"), ("Piles", "ground/Piles.js")):
    text, own = load(path); r = js.evaluate(f"var {name} = (function () {{ {text}\nreturn {{ {', '.join(own)} }} }})()", path); assert not r.isError(), r.toString()
def run(code):
    v = js.evaluate("JSON.stringify(" + code + ")"); assert not v.isError(), v.toString() + " in " + code[:200]
    return json.loads(v.toString())

# ---- which pile ------------------------------------------------------------------------------------------
stamp = lambda *when: int(datetime.datetime(*when).timestamp() * 1000)
TODAY = stamp(2026, 12, 31); DAY = 86400000
def file(name, **more): return {**run(f"Stack.fileOf({J(name)}, 'file:///d/x', {J('/d/' + name)}, {J('.' not in name)}, 1000)"), **more}
def piles(files, by): return [(s["name"], s["files"]) for s in run(f"Piles.sectionsOf({J(files)}, {J(by)}, {TODAY})")]
kinds = {"a.jpg": "Images", "b.pdf": "PDF Documents", "c.docx": "Documents", "notes.md": "Documents", "d.xlsx": "Spreadsheets", "e.pptx": "Presentations", "f.mp4": "Movies", "g.flac": "Music", "h.tar": "Archives", "i.py": "Code", "Folder": "Folders", "j.unknown": "Other", "k.iso": "Other",
    "Screenshot 2026-12-31 at 11.40.png": "Screenshots", "Screen Shot 2019.png": "Screenshots", "screenshot-20261231-134010.png": "Screenshots", "My screenshot.png": "Images", "Screenshot notes.txt": "Documents"}
of = {n: name for name, some in piles([file(n) for n in kinds], "kind") for n in some}
say("each file in the pile of its kind, screenshots in one of their own", of == kinds, {n: (of.get(n), k) for n, k in kinds.items() if of.get(n) != k})
order = [name for name, _ in piles([file(n) for n in kinds], "kind")]
say("the piles are always in the same order", order == [k[1] for k in run("Piles.KINDS")], order)
times = {"now": (stamp(2026, 12, 31, 23, 59), "Today"), "early": (stamp(2026, 12, 31), "Today"), "late": (stamp(2026, 12, 30, 23, 59), "Yesterday"), "week": (stamp(2026, 12, 24), "Previous 7 Days"), "eight": (stamp(2026, 12, 23, 23, 59), "Previous 30 Days"),
    "month": (stamp(2026, 12, 1), "Previous 30 Days"), "november": (stamp(2026, 11, 30, 23, 59), "November"), "january": (stamp(2026, 1, 1), "January"), "year": (stamp(2025, 12, 31, 23, 59), "2025"), "old": (stamp(1999, 5, 5), "1999"), "tomorrow": (stamp(2027, 1, 2), "Today")}
for by, key in (("modified", "time"), ("added", "added")):
    got = piles([{**file(n + ".txt", time=5), key: t} for n, (t, _) in times.items()], by); of = {n[:-4]: name for name, some in got for n in some}
    say(f"by the date {by}: to the minute, also at midnight", of == {n: name for n, (_, name) in times.items()}, of)
    say("the latest first, and in a pile too", [g[0] for g in got] == ["Today", "Yesterday", "Previous 7 Days", "Previous 30 Days", "November", "January", "2025", "1999"] and got[0][1] == ["tomorrow.txt", "now.txt", "early.txt"], got)
say("a file whose day of coming nobody wrote down is as old as it says", piles([file("a.txt", time=TODAY)], "added")[0][0] == "Today")
sizes = [(0, "Under 1 MB"), (999999, "Under 1 MB"), (10**6, "1 MB to 10 MB"), (10**7, "10 MB to 100 MB"), (10**8, "100 MB to 1 GB"), (10**9, "Over 1 GB"), (10**12, "Over 1 GB")]
of = {n: name for name, some in piles([file(f"{s}.bin", size=s) for s, _ in sizes] + [file("Folder")], "size") for n in some}
say("by size", of == {**{f"{s}.bin": name for s, name in sizes}, "Folder": "Folders"}, of)
got = piles([file("1.a", tags=["green", "Red"]), file("2.a", tags=["Red"]), file("3.a", tags=[]), file("4.a", tags=["Work"]), file("5.a")], "tag")
say("by tag: the first one counts, the colours of Vault first, no tag last", [(g[0], sorted(g[1])) for g in got] == [("Red", ["2.a"]), ("Green", ["1.a"]), ("Work", ["4.a"]), ("No Tags", ["3.a", "5.a"])], got)
said = '# file: /d/a b\\134c\\012.txt\nuser.xdg.tags="Red,My \\"own\\", Blue"\n\n# file: /d/Übung.txt\nuser.xdg.tags="Grün"\n'
say("tags are read as getfattr writes them", run(f"Piles.tagsOf({J(said)})") == {"/d/a b\\c\n.txt": ["Red", 'My "own"', "Blue"], "/d/Übung.txt": ["Grün"]}, run(f"Piles.tagsOf({J(said)})"))

# ---- the day a file came -------------------------------------------------------------------------------------
def dates(files, before, known, left, live, now): r = run(f"Piles.datesOf({J(files)},{J(before)},{J(known)},{J(left)},{J(live)},{now})"); return r["dates"], r["left"]
a, b, c = ({"name": n, "time": t, "size": s} for n, t, s in (("a", 100, 1), ("b", 200, 2), ("c", 300, 3)))
known, left = dates([a, b], [], {}, {}, False, 9000); say("what was there before anybody looked is as old as it says", known == {"a": 100, "b": 200}, known)
known, left = dates([a, b, c], [a, b], known, left, True, 10000); say("what comes later came now", known == {"a": 100, "b": 200, "c": 10000}, known)
gone, left = dates([b, c], [a, b, c], known, left, True, 11000); back, _ = dates([{**a, "time": 11500, "size": 9}, b, c], [b, c], gone, left, True, 11500)
say("a file that is saved goes for a moment and comes back as old as it was", back == known, back)
back, _ = dates([a, b, c], [b, c], gone, left, True, 22000); say("one that comes back after a while came then", back["a"] == 22000, back)
new, _ = dates([{**a, "name": "z"}, b, c], [a, b, c], known, {}, True, 12000); say("another name is not another file", new == {"z": 100, "b": 200, "c": 10000}, new)
some = [file("old.txt", time=TODAY - 31 * DAY), file("new.txt", time=TODAY - 29 * DAY), file("came.txt", time=5, added=TODAY - DAY), file("Folder", time=5), {**file("/USB", time=5), "disk": "usb"}]
say("old is what nobody has written or put here for 30 days; folders and disks stay", [f["name"] for f in run(f"Piles.oldOf({J(some)}, {TODAY})")] == ["old.txt"])

# ---- where they lie --------------------------------------------------------------------------------------------
AREA = {"x": 12, "y": 64, "w": 1256, "h": 640}; grid = run(f"Ground.gridOf({J(AREA)})"); C, R = grid["columns"], grid["rows"]
say("room is given so that all are content, the small ones first", run("[Piles.share([1,9,9],7), Piles.share([2,2],9), Piles.share([5,5],0), Piles.share([],3)]") == [[1, 3, 3], [2, 2], [0, 0], []], run("Piles.share([1,9,9],7)"))
random.seed(1687); alone = seen = still = slid = same = whole = True; worst = ""
for turn in range(400):
    sections = [{"key": f"//kind {k}", "name": f"K{k}", "files": [f"{k}-{i}" for i in range(random.choice([1, 2, 3, 7, 12, 40]))]} for k in range(random.randint(1, 12))]; disks = ["/USB"][:random.randint(0, 1)]
    heads = [s["key"] for s in sections if len(s["files"]) > 1]; wanted = random.sample(heads, random.randint(0, min(3, len(heads))))
    kept = {k: {"c": random.randrange(C + 2), "r": random.randrange(R)} for k in random.sample(heads, min(len(heads), random.choice([0, 0, 1, 2])))}
    shut, now = (run(f"Piles.lay({J(grid)},{J(disks)},{J(sections)},{J(w)},{J(kept)})") for w in ([], wanted))
    P, Q = shut["places"], now["places"]; cell = lambda p: (p["c"], p["r"])
    for l in (shut, now):
        alone &= len({cell(p) for p in l["places"].values()}) == len(l["places"]); seen &= all(0 <= p["c"] < C and 0 <= p["r"] < R for p in l["places"].values()) and set(l["names"]) == set(l["places"])
        lying = set(l["places"]) | set(l["inside"]); every = {n for s in sections for n in s["files"]}; whole &= every <= lying and not every & set(l["places"]) & set(l["inside"]) and all(len(r) == sum(n in l["inside"] for n in r) for r in l["rest"].values())
    still &= all(cell(P[k]) == cell(p) == cell(Q[k]) for k, p in kept.items() if p["c"] < C and sum(cell(o) == cell(p) for o in kept.values()) == 1)
    if not kept:
        slid &= all(Q[n]["r"] == P[n]["r"] and Q[n]["c"] >= P[n]["c"] for n in P)
        for r in range(R):                # who was beside whom stays so
            row = sorted((P[n]["c"], Q[n]["c"]) for n in P if P[n]["r"] == r); slid &= all(x[1] < y[1] for x, y in zip(row, row[1:]))
        for k in now["open"]: slid &= all(Q[n]["c"] > Q[k]["c"] for n in Q if n.startswith(k[7:] + "-") or n == k + "//more")
    same &= shut == run(f"Piles.lay({J(grid)},{J(disks)},{J(sections)},[],{J(kept)})")
say("400 desktops with piles open and closed: no two in one place", alone); say("all of them on the screen", seen); say("no file is lost: it lies there, or in a pile", whole)
say("a pile with a place of its own stays in it, whatever opens", still); say("the files of an open pile lie beside it, and the others only slide aside in their row", slid); say("closed again, all is as before", same)
one = run(f"Piles.lay({J(grid)},[],[{{key:'//kind a',name:'A',files:['x']}}],['//kind a'],{{}})"); say("a pile with one file is just that file", one["places"] == {"x": {"c": 0, "r": 0}} and one["open"] == {} and one["heads"] == {"x": "//kind a"}, one)
many = run(f"Piles.lay({J(grid)},[],[{{key:'//kind a',name:'A',files:Array.from({{length:500}},(_, i)=>'f'+i)}}],['//kind a'],{{}})"); n = (C - 1) * R
say("more than there is room for: the last place is for the rest", "f%d" % (n - 2) in many["places"] and "//kind a//more" in many["places"] and len(many["rest"]["//kind a//more"]) == 500 - n + 1, len(many["places"]))
lay = run(f"Piles.lay({J(grid)},['/USB'],[{{key:'//kind a',name:'A',files:['a1','a2']}},{{key:'//kind b',name:'B',files:['b1','b2']}}],[],{{}})")
def pin(names, dx, dy, kept={}): return run(f"Piles.pin({J(names)},{J(lay['heads'])},{J(lay['places'])},{J(kept)},{J(grid)},{dx},{dy})")
step = run(f"Ground.at({J(grid)},{{c:1,r:0}}).x - Ground.at({J(grid)},{{c:0,r:0}}).x")
say("a pile that is carried stays where it was let go", pin(["//kind a"], 3 * step, 0) == {"//kind a": {"c": 3, "r": 1}}, pin(["//kind a"], 3 * step, 0)); say("a small movement is none", pin(["//kind a"], 5, 5) == {})
both = pin(["//kind a"], 3 * step, 0, {"//kind b": {"c": 3, "r": 1}}); lay["places"]["//kind b"] = {"c": 3, "r": 1}; both = pin(["//kind a"], 3 * step, 0, {"//kind b": {"c": 3, "r": 1}})
say("not on another one that has its place", both["//kind a"] != {"c": 3, "r": 1}, both)

# ---- the cards --------------------------------------------------------------------------------------------------
poses = run("Array.from({length: 601}, (_, i) => Piles.pose(-1.5 + i / 100))"); jump = max(abs(p[k] - q[k]) for k in ("turn", "seen") for p, q in zip(poses, poses[1:])); far = max(abs(p["x"] - q["x"]) for p, q in zip(poses, poses[1:]))
say("a card turned away has no jump anywhere on its way", jump <= 0.17 and far <= run("Ground.ICON") / 2 / 100 + 1e-9, (jump, far))
say("the top one lies straight and is whole, the fourth is not seen", run("Piles.pose(0)") == {"x": 0, "turn": 0, "seen": 1, "words": 0} and run("Piles.pose(3).seen") == 0 and run("Piles.pose(-1).seen") == 0)
say("half way between two poses is the middle", run("Piles.between(Piles.LOOSE, Piles.pose(1), 0.5)") == {"x": 0, "turn": -3.5, "seen": 1, "words": 0.5}, run("Piles.between(Piles.LOOSE, Piles.pose(1), 0.5)"))
good = True
for _ in range(500):
    line = [str(i) for i in range(random.randint(2, 30))]; here = random.uniform(0, len(line) - 1); top = line[int(here)]
    after = [f"n{i}" for i in range(random.randint(0, 4))] + [l for l in line if random.random() > 0.2 or l == top]; now = run(f"Piles.follow({J(line)},{here},{J(after)})"); good &= after[int(now + 1e-9)] == top and abs(now - here - round(now - here)) < 1e-6
    way = run(f"Piles.shorten({J(line)},{here})"); good &= run(f"Piles.cards({J(line)},{here},0)") == run(f"Piles.cards({J(way['line'])},{way['at']},0)") and way["at"] <= 4 and way["line"][:3] == line[:3]
say("files come and go under the hand: the card on top stays, and the way back is short", good)
say("it is turned from the first to the last and not further", run("[Piles.turned([1,2,3], 0, -1), Piles.turned([1,2,3], 1, 5), Piles.turned([1,2,3], 1, 0.5)]") == [0, 2, 1.5])

# ---- the desktop under a hand -------------------------------------------------------------------------------------
stage = pathlib.Path(tempfile.mkdtemp(prefix="dynos-stacks-")); shutil.copytree(shell, stage / "shell", ignore=shutil.ignore_patterns("dynoshell"))
light = shell.parents[1] / "backgrounds/dynos/newton-prism-light.jpg"; (stage / "d").mkdir()
for n in ["a.jpg", "b.jpg", "c.jpg"] + [f"{i:03}.jpg" for i in range(300)]: (stage / "d" / n).symlink_to(light)
(stage / "Scene.qml").write_text('''
import QtQuick
import "shell/dock/Stack.js" as Stack
import "shell/ground"
import "shell/ground/Ground.js" as Ground
import "shell/look"
Item {
    id: scene
    width: 1300; height: 760
    property var kept: ({})
    property var log: []
    property var names: ["1.pdf", "2.pdf", "3.pdf", "4.pdf", "5.pdf", "a.jpg", "b.jpg", "c.jpg", "one.mp3", "x.docx", "y.docx", "Holiday", "Projects"]
    property var ages: ({})
    property string by: "kind"
    function say(what, more) { log = log.concat([what + " " + more]) }
    function heard() { const l = log; log = []; return JSON.stringify(l) }
    function seen() { const h = view.heaps, p = {}; for (const k in h) p[h[k].title] = { showing: h[k].showing, at: h[k].at, open: h[k].open, upper: h[k].files[h[k].upper] }; return JSON.stringify({ chosen: view.chosen, naming: view.naming, at: view.at, kept: kept, open: view.openPiles, piles: p, laid: view.laid }) }
    function spot(name) { const p = Ground.at(view.grid, view.places[name]); return JSON.stringify([p.x, p.y]) }
    function files() { return view.children.filter(c => c.cell !== undefined && c.file !== undefined) }
    function look() {                     // where everything is in this moment
        const all = {}
        for (const c of files()) all[c.name] = { x: c.x, y: c.y, seen: c.opacity, turn: c.pose.turn, z: c.z, home: c.home, words: c.pose.words }
        for (const k in view.heaps) { const h = view.heaps[k]; all[k] = { x: h.x, y: h.y, seen: h.opacity, turn: 0, z: h.z, home: "", words: 1 } }
        return JSON.stringify(all)
    }
    function add(name, age) { ages = Object.assign({}, ages, { [name]: age }); names = names.concat([name]) }
    function take(name) { names = names.filter(n => n !== name) }
    function hand(x, y, urls) { view.drop(x, y, urls) }
    function carry(name, dx, dy) { const p = Ground.at(view.grid, view.places[name]); view.chosen = [name]; view.carriedFrom = Qt.point(p.x + 50, p.y + 40); view.carrying = true; view.drop(p.x + 50 + dx, p.y + 40 + dy, []); view.carrying = false }
    function rename(name) { view.rename(name) }
    Look { id: theme; dark: false }
    GroundView {
        id: view
        anchors.fill: parent
        look: theme; ready: true; focus: true
        area: Qt.rect(12, 60, 1276, 620)
        stacks: scene.by
        files: Stack.sorted(scene.names.map((n, i) => Stack.fileOf(n, Qt.resolvedUrl("d/" + n), "/d/" + n, !n.includes("."), scene.ages[n] || 1000 - i)), "name")
        kept: scene.kept
        onPlaced: scene.say("placed", "")
        onPinned: now => { scene.kept = Object.assign({}, scene.kept, now); scene.say("pinned", Object.keys(now).join()) }
        onOpened: some => scene.say("open", some.map(f => f.name).join())
        onMenuWanted: (some, x, y, pile) => scene.say("menu", some.map(f => f.name).join() + (pile ? "|" + pile.name + "|" + pile.open + "|" + pile.fixed : ""))
        onWanted: (what, some) => scene.say(what, some.map(f => f.name).join())
        onRenamed: (file, name) => scene.say("rename", file.name + ">" + name)
        onDropped: (urls, into) => scene.say("drop", urls.join() + ">" + into)
        onEmptied: scene.say("beside", "")
    }
}
''')
view = QQuickView(); told = []; view.engine().warnings.connect(lambda all: told.extend(w.toString() for w in all)); view.setSource(QUrl.fromLocalFile(str(stage / "Scene.qml"))); scene = view.rootObject()
if scene is None: print("FAILED", [e.toString() for e in view.errors()]); sys.exit(1)
view.show(); view.requestActivate(); QTest.qWait(600)
state, look, heard = (lambda: json.loads(scene.seen())), (lambda: json.loads(scene.look())), (lambda: json.loads(scene.heard()))
L, NO, CMD, SHIFT = Qt.LeftButton, Qt.NoModifier, Qt.ControlModifier, Qt.ShiftModifier
PDF, IMG, DOC, DIR = "//kind pdf", "//kind image", "//kind document", "//kind folder"; double = app.styleHints().mouseDoubleClickInterval() + 60
def at(name, x=52, y=40): p = json.loads(scene.spot(name)); return QPoint(int(p[0] + x), int(p[1] + y))
def click(p, button=L, mods=NO): QTest.mouseClick(view, button, mods, p); QTest.qWait(15)
def key(k, mods=NO): QTest.keyClick(view, k, mods); QTest.qWait(15)
def pause(ms=900): QTest.qWait(ms)
def running(): return sum(o.inherits("QQuickFrameAnimation") and bool(o.property("running")) for o in scene.findChildren(QObject))
def film(what=None):                      # does it, and sees every step until all is still
    seen = [look()]; still = 0
    if what: what()
    while still < 12 and len(seen) < 2000:
        now = look(); still = 0 if now != seen[-1] or running() else still + 1
        if now != seen[-1]: seen.append(now)
        QTest.qWait(6)
    return seen
def back(line):                           # how far it went the other way, all in all
    low = high = line[0]; up = down = 0
    for v in line: low, high = min(low, v), max(high, v); up, down = max(up, v - low), max(down, high - v)
    return min(up, down)
def calm(frames, names=None):             # each goes one way only, straight, and is never gone in between
    bad = []
    for n in names or {n for f in frames for n in f}:
        way = [f[n] for f in frames if n in f]
        for k, most in (("x", 0.05), ("y", 0.05), ("seen", 0.01), ("turn", 0.05)):
            if back([p[k] for p in way]) > most: bad.append((n, k, back([p[k] for p in way])))
        a, b = way[0], way[-1]; long = ((b["x"] - a["x"]) ** 2 + (b["y"] - a["y"]) ** 2) ** 0.5
        if long > 1 and max(abs((b["x"] - a["x"]) * (p["y"] - a["y"]) - (b["y"] - a["y"]) * (p["x"] - a["x"])) / long for p in way) > 1: bad.append((n, "not straight", [(round(p["x"], 1), round(p["y"], 1)) for p in way][:12]))
        there = [n in f for f in frames]
        if back([int(t) for t in there]) > 0: bad.append((n, "gone and back"))
    return bad
def overlap(frame):                       # two names that can both be read, one on the other
    some = [(n, p) for n, p in frame.items() if p["seen"] > 0.5 and p["words"] > 0.75]; return [(n, m) for i, (n, p) in enumerate(some) for m, q in some[i + 1:] if abs(p["x"] - q["x"]) < 70 and abs(p["y"] - q["y"]) < 70]

s, l = state(), look()
say("the piles are there at once, with the three newest of each on them", set(s["piles"]) == {"PDF Documents", "Images", "Documents", "Folders"} and sorted(n for n in l if l[n]["home"] == PDF) == ["1.pdf", "2.pdf", "3.pdf"], sorted(l))
say("the newest on top, the others turned under it", l["1.pdf"]["z"] > l["2.pdf"]["z"] > l["3.pdf"]["z"] > 1 and [l[n]["turn"] for n in ("1.pdf", "2.pdf", "3.pdf")] == run("Piles.TURNS"), {n: l[n] for n in ("1.pdf", "2.pdf")})
say("a file that is alone lies there by itself", l["one.mp3"]["home"] == "" and "//kind sound" not in l); say("no place of a file is written down while there are piles", s["kept"] == {} and heard() == [])

f = film(lambda: click(at(PDF))); s = state(); mine = [f"{i}.pdf" for i in range(1, 6)]
say("a click opens a pile", s["open"] == [PDF] and s["piles"]["PDF Documents"]["open"] and all(n in s["laid"]["places"] for n in mine), s["open"])
say("its files fly out of it, straight and never back", len(f) > 8 and not calm(f), (len(f), calm(f)[:4])); say("they come from the pile", all(abs(next(q[n] for q in f if n in q)["y"] - f[0][PDF]["y"]) < 60 for n in mine), "")
say("in no frame two names on one another", not any(overlap(q) for q in f), [overlap(q) for q in f if overlap(q)][:2]); say("the others stay in their row", all(abs(q[n]["y"] - f[0][n]["y"]) < 0.01 for q in f for n in (IMG, DOC, DIR, "one.mp3")))
say("then nothing runs any more", running() == 0, running()); say("each of them where the law says", all([f[-1][n]["x"], f[-1][n]["y"]] == json.loads(scene.spot(n)) for n in mine + [IMG, DOC, DIR]))
pause(double); click(at("2.pdf")); say("an open one's files are files: a click chooses", state()["chosen"] == ["2.pdf"], state()["chosen"]); pause(double)
QTest.mouseClick(view, L, NO, at("3.pdf")); QTest.mouseDClick(view, L, NO, at("3.pdf")); QTest.qWait(20); say("a double click opens", heard() == ["open 3.pdf"]); pause(double)
f = film(lambda: click(at(PDF))); say("a second click closes it again, and they go back the same way", state()["open"] == [] and not calm(f) and not any(overlap(q) for q in f), (state()["open"], calm(f)[:4]))
now = look(); say("all is as it was before", {n: (p["x"], p["y"], p["turn"]) for n, p in now.items() if p["seen"]} == {n: (p["x"], p["y"], p["turn"]) for n, p in l.items()}, set(now) ^ set(l))
pause(double); QTest.mouseClick(view, L, NO, at(PDF)); QTest.mouseDClick(view, L, NO, at(PDF)); pause(); say("a hand that clicks twice has it open, not open and closed", state()["open"] == [PDF], state()["open"])

pause(double); click(at(DOC)); pause(1200); say("several can be open", state()["open"] == [PDF, DOC]); heard()
key(Qt.Key_Escape); pause(); say("Escape closes the last one, and chooses it", state()["open"] == [PDF] and state()["chosen"] == [DOC], state()["open"])
click(at(DOC)); pause(1200); click(QPoint(200, 600)); pause(1200); say("a click on the desktop closes all, and is not one for Mission Control", state()["open"] == [] and heard() == []); pause(double)
click(QPoint(200, 600)); say("the next one is", heard() == ["beside "]); pause(double)
click(at(PDF)); QTest.qWait(120); f = film(lambda: key(Qt.Key_Escape)); say("closed while it opens: it turns round without a jump", state()["open"] == [] and max(abs(q[n]["x"] - p[n]["x"]) for p, q in zip(f, f[1:]) for n in q if n in p) < 90, "")

# ---- keys ---------------------------------------------------------------------------------------------------------
heard(); key(Qt.Key_Escape); pause(double); click(at(IMG), Qt.RightButton); say("the other button: the menu of the pile, about all of it", heard() == ["menu a.jpg,b.jpg,c.jpg|Images|false|false"] and state()["chosen"] == [IMG] and state()["open"] == [])
key(Qt.Key_Down); say("the arrows go from pile to pile", state()["chosen"] == [PDF], state()["chosen"]); key(Qt.Key_Return); pause(1200); say("Return opens it", state()["open"] == [PDF])
key(Qt.Key_Left); say("and the arrows go into it", state()["chosen"][0] in mine, state()["chosen"]); key(Qt.Key_Escape); pause(1200); key(Qt.Key_Space); pause(1200); say("Space too", state()["open"] == [PDF]); key(Qt.Key_Space); pause(1200); say("and closes it", state()["open"] == []); heard()
for k, mods, what in ((Qt.Key_C, CMD, "copy"), (Qt.Key_Backspace, CMD, "trash"), (Qt.Key_D, CMD, "duplicate"), (Qt.Key_I, CMD, "info")): key(k, mods); h = heard(); say(f"key: {what} is for all of the pile", h == [what + " " + ",".join(mine)], h)
key(Qt.Key_O, CMD); pause(1000); say("Command O opens the pile, not all of its files", state()["open"] == [PDF] and heard() == []); key(Qt.Key_Escape); pause(1000); key(Qt.Key_Escape)
for c in "im": QTest.keyClick(view, c)
QTest.qWait(20); say("typing goes to the name of a pile", state()["chosen"] == [IMG], state()["chosen"]); QTest.qWait(1000); key(Qt.Key_Escape)
key(Qt.Key_A, CMD); key(Qt.Key_C, CMD); h = heard(); say("Command A means every file, also in the piles", len(h) == 1 and len(h[0].split(" ", 1)[1].split(",")) == 13, h); key(Qt.Key_Escape)
scene.rename("4.pdf"); pause(1200); say("a file that gets its name comes out of its pile first", state()["naming"] == "4.pdf" and state()["open"] == [PDF], state()["naming"]); key(Qt.Key_Escape); key(Qt.Key_Escape); pause(1200); key(Qt.Key_Escape); heard()

# ---- turned through --------------------------------------------------------------------------------------------------
def wheel(name, notches=0, fingers=0.0, up=0.0, phase=Qt.NoScrollPhase):
    p = QPointF(at(name)); view.sendWheel(p) if hasattr(view, "sendWheel") else app.sendEvent(view, QWheelEvent(p, view.mapToGlobal(p), QPoint(int(fingers), int(up)), QPoint(int(fingers), int(up) + 120 * notches), Qt.NoButton, NO, phase, False)); app.processEvents()
top = lambda: state()["piles"]["PDF Documents"]
QTest.mouseMove(view, at(PDF)); QTest.qWait(60); f = film(lambda: wheel(PDF, -1)); say("one notch of the wheel: the next file, and its name", top()["showing"] == "2.pdf" and top()["at"] == 1 and not calm(f), (top(), calm(f)[:3]))
say("the first card has gone to the side", "1.pdf" not in look() or look()["1.pdf"]["seen"] == 0, ""); wheel(PDF, -9); film(); say("not further than the last", top()["showing"] == "5.pdf" and top()["at"] == 4, top()); wheel(PDF, 1); film(); say("and back", top()["showing"] == "4.pdf", top())
key(Qt.Key_Space); say("Space looks at the one that is shown", heard() == ["look 4.pdf"], ""); click(at(PDF)); say("a click opens that file, not the pile", heard() == ["open 4.pdf"] and state()["open"] == [], ""); pause(double)
click(at(PDF), Qt.RightButton); h = heard(); say("its menu is the menu of that file", h == ["menu 4.pdf"], h)
f = film(lambda: QTest.mouseMove(view, QPoint(300, 600))); say("the hand goes away: the newest is on top again, by the short way", top()["showing"] == "" and top()["at"] == 0 and top()["upper"] == "1.pdf" and running() == 0, top()); key(Qt.Key_Escape)
QTest.mouseMove(view, at(PDF)); QTest.qWait(60); wheel(PDF, 0, -15, 0, Qt.ScrollBegin); part = [top()["at"]]; cards = [look()]
for _ in range(5): wheel(PDF, 0, -10, 1, Qt.ScrollUpdate); part.append(top()["at"]); cards.append(look())
EACH = run("Piles.EACH"); say("fingers hold the card: it goes as far as they do", all(abs(p - (15 + 10 * i) / EACH) < 1e-6 for i, p in enumerate(part)), part)
true = [(l[n]["turn"], l[n]["seen"], run(f"Piles.pose({i - p})")) for p, l in zip(part, cards) for i, n in enumerate(mine) if n in l]; say("and the others under it turn at once with it", all(abs(t - w["turn"]) < 1e-6 and abs(s - w["seen"]) < 1e-6 for t, s, w in true), [t for t in true if abs(t[0] - t[2]["turn"]) > 1e-6][:3])
wheel(PDF, 0, 0, 0, Qt.ScrollEnd); film(); say("let go, it comes to rest on one file", top()["at"] == round(part[-1]), top()); was = top()["at"]
wheel(PDF, 0, 2, 40, Qt.ScrollUpdate); film(); say("up and down with two fingers turns nothing", top()["at"] == was, top()); QTest.mouseMove(view, QPoint(300, 600)); film(); heard()

# ---- files come, go and are carried --------------------------------------------------------------------------------------
f = film(lambda: scene.add("0.pdf", 5000)); s = look(); say("a new file comes to lie on its pile with one movement", top()["upper"] == "0.pdf" and s["0.pdf"]["home"] == PDF and s["0.pdf"]["seen"] == 1 and not calm(f, ["0.pdf", "1.pdf", "2.pdf", PDF, IMG]), calm(f)[:4])
scene.hand(400, 500, ["file:///x/drop%20me.pdf"]); say("dropped on the desktop: it is asked for", heard() == ["drop file:///x/drop%20me.pdf>"]); f = film(lambda: scene.add("drop me.pdf", 6000)); way = [q["drop me.pdf"] for q in f if "drop me.pdf" in q]
say("and flies from the hand to its pile", abs(way[0]["x"] + 52 - 400) < 60 and abs(way[0]["y"] - 500) < 90 and way[-1]["home"] == PDF and top()["upper"] == "drop me.pdf" and not calm(f, ["drop me.pdf"]), (way[:1], way[-1:], calm(f, ["drop me.pdf"])))
f = film(lambda: scene.take("drop me.pdf")); say("one that goes leaves the next on top", top()["upper"] == "0.pdf" and "drop me.pdf" not in look(), top())
scene.add("two.mp3", 5000); film(); s = look(); say("a second song makes a pile of the first", s["one.mp3"]["home"] == s["two.mp3"]["home"] == "//kind sound" and state()["piles"].get("Music"), s["one.mp3"])
scene.take("two.mp3"); film(); s = look(); say("and without it that is a file again", s["one.mp3"]["home"] == "" and "//kind sound" not in s and s["one.mp3"]["seen"] == 1, s.get("one.mp3"))
was = state()["laid"]["places"]; f = film(lambda: scene.carry(PDF, -500, 100)); s = state(); say("a pile that is carried stays where it is put", heard() == ["pinned " + PDF] and s["kept"][PDF] == s["laid"]["places"][PDF] != was[PDF] and not calm(f), (s["kept"], calm(f)[:3]))
f = film(lambda: click(at(PDF))); s = state(); say("it opens there, and stays", s["laid"]["places"][PDF] == s["kept"][PDF] and s["open"] == [PDF] and not calm(f) and not any(overlap(q) for q in f), (s["open"], calm(f)[:3], [overlap(q) for q in f if overlap(q)][:2])); pause(double)
click(at(PDF)); film(); scene.setProperty("kept", {}); film(); heard()
was = state()["laid"]["places"]; scene.carry("one.mp3", -500, 100); film(); h = heard(); say("a file that is alone in its pile can have its place too", h == ["pinned //kind sound"], h); scene.setProperty("kept", {}); film()
scene.setProperty("by", "modified"); film(); s = state(); say("other piles: nothing is left of the old ones", all(k.startswith("//modified ") for k in look() if k.startswith("//")) and set(s["laid"]["inside"]) <= set(look()) | set(s["laid"]["inside"]), list(look()))
f = film(lambda: scene.setProperty("by", "")); l = look(); say("without stacks every file lies by itself again", not [n for n in l if n.startswith("//")] and len(l) == 14 and all(p["home"] == "" and p["seen"] == 1 and p["turn"] == 0 for p in l.values()), sorted(l)); say("and has a place that is written down", heard()[-1:] == ["placed "])
scene.setProperty("by", "kind"); film(); scene.setProperty("names", [f"{i:03}.jpg" for i in range(300)]); film(); say("300 pictures: only the cards that are seen are there", len([n for n in look() if n.endswith(".jpg")]) == 3, len(look()))
click(at(IMG)); film(); s = state(); more = IMG + "//more"; shown = [n for n in look() if n.endswith(".jpg")]; say("open: as many as there is room for, and a place for the rest", more in s["laid"]["places"] and len(shown) == 300 - len(s["laid"]["rest"][more]), len(shown))
pause(double); heard(); click(at(more)); h = heard(); say("a click there shows them in Vault", len(h) == 1 and h[0].startswith("show ") and len(h[0].split(",")) == 300 - len(shown), h[0][:60] if h else h); pause(double)
click(at(IMG)); film(lambda: QTest.mouseMove(view, QPoint(300, 600))); say("closed: their pictures are let go again", len([n for n in look() if n.endswith(".jpg")]) == 3 and running() == 0, len(look())); say("nothing was complained about", not told, told[:3])
view.hide()

# ---- the menu, and the real Vault -----------------------------------------------------------------------------------------
# DesktopFiles.qml with a home folder of its own, and Vault on a bus of its own: what the menu asks for really happens, and Undo takes it back.
vault = os.environ.get("VAULT") or shutil.which("dynos-vault") or ""; missing = [t for t in ("dbus-daemon", "gdbus", "setfattr", "getfattr") if not shutil.which(t)] + ([] if vault else ["dynos-vault"])
class Runner(QObject):                    # what Quickshell does: it starts programs, and reads and writes files
    ended = Signal(int, str)
    def __init__(self): super().__init__(); self.log = []; self.all = {}; self.env = {}
    @Slot("QVariantList")
    def go(self, what):
        what = [str(w) for w in what]; self.log.append(what)
        if what[0] in ("gdbus", "gio"): subprocess.Popen(what, env=self.env, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
    @Slot(int, "QVariantList")
    def start(self, number, what):
        self.halt(number); p = QProcess(self); e = QProcessEnvironment()
        for k, v in self.env.items(): e.insert(k, v)
        p.setProcessEnvironment(e); self.all[number] = p; p.finished.connect(lambda *_: self.all.get(number) is p and self.ended.emit(number, bytes(p.readAllStandardOutput()).decode())); what = [str(w) for w in what]; p.start(what[0], what[1:])
    @Slot(int)
    def halt(self, number):
        p = self.all.pop(number, None)
        if p: p.kill(); p.waitForFinished(500)
    @Slot(str, result=str)
    def read(self, path): p = pathlib.Path(path); return p.read_text() if p.is_file() else "\0"
    @Slot(str, str)
    def write(self, path, text): p = pathlib.Path(path); p.parent.mkdir(parents=True, exist_ok=True); p.write_text(text)
    @Slot(str, result=str)
    def name(self, key): return self.env.get(key, "")
if missing: print("SKIPPED the menu with the real Vault: there is no " + ", ".join(missing))
else:
    home, desktop = stage / "home", stage / "home/Desktop"; runner = Runner()
    for d in (desktop, home / "Documents", home / "Pictures", stage / "run", home / ".local/state/dynos"): d.mkdir(parents=True)
    (stage / "run").chmod(0o700)
    runner.env = {"PATH": os.environ["PATH"], "LANG": "C.UTF-8", "HOME": str(home), "XDG_RUNTIME_DIR": str(stage / "run"), "QT_QPA_PLATFORM": "offscreen", "QT_QUICK_BACKEND": "software", "GIO_USE_VFS": "local", "GIO_USE_VOLUME_MONITOR": "unix"}
    service = stage / "run/dbus-1/services/org.dynos.Vault.service"; service.parent.mkdir(parents=True); service.write_text(f"[D-BUS Service]\nName=org.dynos.Vault\nExec={vault} --service --qml {stage}/apps\n") # looked for before those of the system
    shutil.copytree(root / "packages/apps/vault/qml", stage / "apps/vault") # its pages from this source, not those that are installed
    lasts = b"dynos-vault-deeds" in pathlib.Path(vault).read_bytes() # it ends after each job, so it has to write down what can be undone
    bus = subprocess.Popen(["dbus-daemon", "--session", "--nofork", "--print-address=1"], env=runner.env, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True); atexit.register(bus.kill); runner.env["DBUS_SESSION_BUS_ADDRESS"] = bus.stdout.readline().strip()
    month = time.time() - 40 * 86400; files = {"1.pdf": 0, "2.pdf": 0, "3.pdf": 0, "a.jpg": 0, "b.jpg": 0, "old one.txt": month, "old two.txt": month, "Übung.docx": month}
    for i, (n, t) in enumerate(files.items()): (desktop / n).write_bytes(light.read_bytes() if n.endswith("jpg") else n.encode()); os.utime(desktop / n, (t or time.time() - i, t or time.time() - i))
    (desktop / "Holiday").mkdir(); subprocess.run(["setfattr", "-n", "user.xdg.tags", "-v", "Red", desktop / "a.jpg"]); subprocess.run(["setfattr", "-n", "user.xdg.tags", "-v", "Red,Blue", desktop / "Übung.docx"])
    for name, text in {
        "Quickshell/qmldir": "module Quickshell\nsingleton Quickshell 1.0 Quickshell.qml\n", "Quickshell/Quickshell.qml": "pragma Singleton\nimport QtQuick\nQtObject { function execDetached(what) { runner.go(what) } function env(name) { return runner.name(name) } }\n",
        "Quickshell/Io/qmldir": "module Quickshell.Io\nProcess 1.0 Process.qml\nFileView 1.0 FileView.qml\nStdioCollector 1.0 StdioCollector.qml\n", "Quickshell/Io/StdioCollector.qml": "import QtQuick\nQtObject { property string text; signal streamFinished() }\n",
        "Quickshell/Io/FileView.qml": "import QtQuick\nItem { property string path; property bool watchChanges; property bool printErrors; property bool atomicWrites; property string said; signal loaded(); signal loadFailed(); signal fileChanged(); function text() { return said }\n    function reload() { said = runner.read(path); if (said === '\\0') loadFailed(); else loaded() } function setText(t) { runner.write(path, t) } Component.onCompleted: reload() }\n",
        "Quickshell/Io/Process.qml": "import QtQuick\nItem { id: p; readonly property int number: Math.floor(Math.random() * 1e9); property var command; property var environment; property bool running; property var stdout; signal exited(int code, int status)\n    function exec(what) { command = what; if (running) said(''); running = true; runner.start(number, what) } onRunningChanged: if (running && command[0] === 'sh' && !environment) runner.start(number, command)\n    function said(text) { running = false; stdout.text = text; stdout.streamFinished() } Connections { target: runner; function onEnded(n, text) { if (n === p.number) p.said(text) } } }\n",
    }.items(): (stage / "stubs" / name).parent.mkdir(parents=True, exist_ok=True); (stage / "stubs" / name).write_text(text)
    (stage / "Whole.qml").write_text("""
import QtQuick
import "shell/desktop"
import "shell/ground"
import "shell/look"
Item {
    id: os
    width: 1300; height: 760
    property var asked: []; property string home: ""; property bool begun: false; property var question: null
    QtObject { id: kept; property string desktopSort: ""; property bool desktopDisks: false; property bool desktopStacks: false; property string desktopStacksBy: "kind" }
    property var settings: ({ home: os.home, state: os.home + "/.local/state/dynos", kept: kept })
    property var apps: ({ entryOf: id => null, nameOf: id => id, run: what => os.asked = os.asked.concat([what.join(" ")]) })
    property var act: ({ airdrop: paths => os.asked = os.asked.concat(["airdrop " + paths.length]), sure: about => os.question = about })
    Look { id: theme }
    Loader { id: lying; active: os.begun; sourceComponent: DesktopFiles { desk: os; onNaming: name => os.asked = os.asked.concat(["naming " + name]) } }
    GroundView {
        id: view
        anchors.fill: parent; look: theme; area: Qt.rect(12, 60, 1276, 620); focus: true
        ready: lying.item !== null && lying.item.ready; files: ready ? lying.item.files : []; kept: lying.item ? lying.item.places : ({}); stacks: lying.item ? lying.item.stacks : ""; today: lying.item ? lying.item.today : 0
        onPlaced: now => lying.item.place(now); onPinned: now => lying.item.pin(now); onWanted: (what, some) => lying.item.act(what, some); onGridChanged: if (lying.item) lying.item.grid = grid
    }
    function piles() { const all = {}; for (const s of view.sections) all[s.name] = s.files; return JSON.stringify([view.stacks, all, view.ready]) }
    property var items: []
    function menu(pile) {                 // the menu as panels/Ground.qml makes it, for a pile or beside all
        const s = view.sections.find(s => s.name === pile), some = s ? view.files.filter(f => s.files.includes(f.name)) : [], one = s ? { key: s.key, name: s.name, open: false, fixed: view.kept[s.key] !== undefined, place: view.places[s.key] } : null
        items = []; lying.item.withMenu(some, () => items = one ? lying.item.menuOfPile(some, one) : lying.item.menuOf(some), one)
    }
    function labels() { return JSON.stringify(items.map(i => i.line ? "-" : i.label)) }
    function find(label) { let list = items, hit; for (const part of label.split(" > ")) { hit = list.find(i => i.label === part); list = hit && hit.items || [] } return hit }
    function has(label) { return !!find(label) }
    function checked(label) { return find(label).checked === true }
    function use(label) { find(label).run() }
    function say(yes) { const q = question; question = null; if (q && yes) q.run(); return q ? q.title + "|" + q.word : "" }
    function heard() { const a = asked; asked = []; return JSON.stringify(a) }
    function dates() { return JSON.stringify(lying.item.dates) }
    function open(n) { lying.item.openAll(Array.from({ length: n }, (_, i) => ({ path: "/d/" + i, folder: false }))) }
    function rows() { let n = 0; for (const c of view.children) if (c.file !== undefined && c.cell !== undefined) ++n; return n }
}
""")
    subprocess.run(["cp", "-a", desktop, stage / "first"]); whole = QQuickView(); whole.rootContext().setContextProperty("runner", runner); whole.engine().addImportPath(str(stage / "stubs")); whole.engine().warnings.connect(lambda w: told.extend(x.toString() for x in w)); whole.setSource(QUrl.fromLocalFile(str(stage / "Whole.qml"))); desk = whole.rootObject()
    if desk is None: print("FAILED", [e.toString() for e in whole.errors()]); os._exit(1)
    whole.show(); desk.setProperty("home", str(home)); desk.setProperty("begun", True)
    def until(good, seconds=10):
        for _ in range(int(seconds * 40)):
            if good(): return True
            QTest.qWait(25)
        return good()
    piles = lambda: json.loads(desk.piles()); there = lambda d=desktop: sorted(p.name for p in d.iterdir()); everything = there(); same = lambda: {p.name: (p.stat().st_mtime, p.read_bytes() if p.is_file() else b"") for p in desktop.iterdir()}; first = same()
    def menu(pile=""): desk.menu(pile); until(lambda: desk.labels() != "[]"); return json.loads(desk.labels())
    def orders(): some = [w for w in runner.log if "org.dynos.Vault.Do" in w]; runner.log.clear(); return some
    def undo(what):
        if not lasts:
            print("SKIPPED", what + ": this dynos-vault is from before the one that remembers what can be undone"); [shutil.rmtree(p) if p.is_dir() else p.unlink() for p in list(desktop.iterdir()) + list((home / "Documents").iterdir())]; subprocess.run(["cp", "-a", str(stage / "first") + "/.", desktop]); until(lambda: sum(len(f) for f in piles()[1].values()) == len(first)); QTest.qWait(300); runner.log.clear(); return
        until((stage / "run/dynos-vault-deeds").exists); QTest.qWait(600) # Vault has ended, and written down what it did
        desk.menu(""); until(lambda: desk.labels() != "[]"); desk.use("Undo"); good = until(lambda: same() == first); say(f"{what}: one Undo takes all of it back", good, there()); until(lambda: sum(len(f) for f in piles()[1].values()) == len(first)); runner.log.clear()
    until(lambda: piles()[2]); say("without anybody asking there are no stacks", piles()[0] == "" and piles()[1] == {}); d = json.loads(desk.dates()); say("what lay there before the first look is as old as it says", len(d) == len(first) and all(abs(d[n] / 1000 - first[n][0]) < 1 for n in first), d)
    m = menu(); say("the desktop's menu offers them", m.index("Use Stacks") + 1 == m.index("Group Stacks By") and "Sort By" in m and not desk.checked("Use Stacks") and [desk.has("Group Stacks By > " + w[1]) for w in run("Piles.WAYS")] == [True] * 5, m)
    desk.use("Use Stacks"); until(lambda: piles()[0] == "kind"); now = piles()[1]; say("chosen, they are there", now.get("Documents") and sorted(now["PDF Documents"]) == ["1.pdf", "2.pdf", "3.pdf"] and now["Folders"] == ["Holiday"], now); m = menu(); say("Sort By makes no sense then", "Sort By" not in m and desk.checked("Use Stacks"), m)
    m = menu("PDF Documents"); want = ["Open All", "Show in Vault", "-", "New Folder with These", "Compress", "Move To", "-", "Copy 3 Items", "Share with AirDrop…", "-", "Keep in This Place", "-", "Move to Trash"]; say("the menu of a pile", m == want or m == want[:1] + ["Open With"] + want[1:], m); say("no Control in any menu", "CTRL" not in desk.labels().upper() and "⌃" not in desk.labels())
    say("nothing has been asked of Vault so far", orders() == []); pdf = {"1.pdf", "2.pdf", "3.pdf"}
    desk.use("New Folder with These"); good = until(lambda: (desktop / "PDF Documents").is_dir() and set(there(desktop / "PDF Documents")) == pdf); say("New Folder with These", good and not pdf & set(there()), there()); say("is one job of Vault", len(orders()) == 1); say("and the folder gets its name next", until(lambda: "naming PDF Documents" in json.loads(desk.heard())), ""); undo("the folder")
    m = menu("PDF Documents"); say("Move To knows the folders here and at home that are there", all(desk.has("Move To > " + n) for n in ("Holiday", "Documents", "Pictures")) and not desk.has("Move To > Music"), m); desk.use("Move To > Documents"); say("Move To", until(lambda: set(there(home / "Documents")) == pdf) and not pdf & set(there()) and len(orders()) == 1, there(home / "Documents")); undo("moved")
    menu("PDF Documents"); desk.use("Move to Trash"); bin = home / ".local/share/Trash/files"; say("Move to Trash: they lie in the Trash, all of them", until(lambda: bin.is_dir() and set(there(bin)) == pdf) and not pdf & set(there()) and len(orders()) == 1, there()); undo("thrown away")
    menu("Images"); desk.use("Compress"); say("Compress", until(lambda: "Images.zip" in there()) and len(orders()) == 1, there()); undo("compressed")
    menu("Images"); desk.use("Copy 2 Items"); desk.use("Share with AirDrop…"); say("Copy and AirDrop take all of them", len(runner.log[-1][3].split("\r\n")) == 3 and "airdrop 2" in json.loads(desk.heard()), runner.log[-1:]); runner.log.clear()
    m = menu(); label = "Put Away 3 Files Older Than 30 Days"; say("old files: offered in the menu, and only there", label in m and not desk.property("question"), (m[7:9], desk.dates())); desk.use(label); d = datetime.date.today() - datetime.timedelta(days=30); name = f"Files until {d.day} {run('Piles.MONTHS')[d.month - 1]} {d.year}"
    say("they lie in a folder that says until when", until(lambda: (desktop / name).is_dir() and there(desktop / name) == ["old one.txt", "old two.txt", "Übung.docx"]) and len(orders()) == 1, there()); until(lambda: "old one.txt" not in piles()[1].get("Documents", [])); m = menu(); say("then there is nothing old to offer", not [x for x in m if x.startswith("Put Away")], m); undo("put away")
    menu("Images"); desk.use("Keep in This Place"); QTest.qWait(60); menu("Images"); kept = json.loads((home / ".local/state/dynos/desktop-files.json").read_text()); say("Keep in This Place is written down", desk.checked("Keep in This Place") and "//kind image" in kept, kept); desk.use("Keep in This Place"); QTest.qWait(60); say("and taken out again", "//kind image" not in json.loads((home / ".local/state/dynos/desktop-files.json").read_text()))
    menu(); desk.use("Group Stacks By > Tag"); say("by tag, as Vault wrote them", until(lambda: piles()[0] == "tag" and sorted(piles()[1].get("Red", [])) == ["a.jpg", "Übung.docx"]), piles()); subprocess.run(["setfattr", "-n", "user.xdg.tags", "-v", "Green", desktop / "1.pdf"]); say("a new tag is seen", until(lambda: piles()[1].get("Green") == ["1.pdf"]), piles())
    subprocess.run(["setfattr", "-x", "user.xdg.tags", desktop / "1.pdf"]); menu(); desk.use("Group Stacks By > Date Added"); until(lambda: piles()[0] == "added"); (desktop / "fresh.txt").write_bytes(b"new"); os.utime(desktop / "fresh.txt", (month, month)); say("by the day it came: a file from last month that came now is of today", until(lambda: "fresh.txt" in piles()[1].get("Today", [])), piles()); say("written down for the next start", until(lambda: json.loads((home / ".local/state/dynos/desktop-dates.json").read_text()).get("fresh.txt", 0) > (time.time() - 60) * 1000))
    menu(); desk.use("Group Stacks By > Date Modified"); say("by the day it was written: it is not", until(lambda: "fresh.txt" in [n for s, f in piles()[1].items() if s != "Today" for n in f]), piles()); (desktop / "fresh.txt").unlink()
    desk.heard(); desk.open(10); say("Open All: ten open at once", len(json.loads(desk.heard())) == 10 and desk.say(False) == ""); desk.open(11); say("over ten it asks", json.loads(desk.heard()) == [] and desk.say(True) == "Open 11 files?|Open All" and len(json.loads(desk.heard())) == 11)
    menu(); desk.use("Use Stacks"); say("switched off: every file by itself, none is lost", until(lambda: piles()[0] == "" and desk.rows() == len(first)) and same() == first, (piles()[0], desk.rows(), there())); say("nothing was complained about here either", not told, told[:3])
    whole.hide(); asked = subprocess.run(["gdbus", "call", "--session", "--dest", "org.freedesktop.DBus", "--object-path", "/org/freedesktop/DBus", "--method", "org.freedesktop.DBus.GetConnectionUnixProcessID", "org.dynos.Vault"], env=runner.env, capture_output=True, text=True).stdout; own = re.search(r"uint32 (\d+)", asked)
    if own: os.kill(int(own[1]), 15)      # the Vault of this bus, no other
    bus.terminate(); bus.wait(5)

shutil.rmtree(stage, ignore_errors=True); print(f"{failed} failed." if failed else "All passed."); sys.stdout.flush(); os._exit(failed > 0)
