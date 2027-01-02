#!/usr/bin/env python3
"""The small laws around the Dock: marks and words of an app, what a click does, when a hot corner acts, what is said about a disk, and the
displays a window can go to. Needs PySide6: python3 tests/desktop/dock_laws_test.py"""
import json, pathlib, sys
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

SHELL = pathlib.Path(__file__).resolve().parents[2] / "profile/airootfs/usr/share/dynos/shell"
app = QCoreApplication([]); failed = 0
def law(name):
    js = QJSEngine(); said = js.evaluate((SHELL / name).read_text().replace(".pragma library", ""))
    assert not said.isError(), said.toString()
    def run(code):
        got = js.evaluate("JSON.stringify(" + code + ")")
        if got.isError(): return got.toString()
        return json.loads(got.toString()) if got.isString() else None
    return run
def ok(what, seen, wanted):
    global failed; good = seen == wanted or callable(wanted) and wanted(seen); failed += not good; print("OK    " if good else "FAILED", what, "" if good else f"\n  {seen}\n  {'' if callable(wanted) else wanted}")

def all_fit(rows, most):
    for l in rows:
        ends = [(c["x"], c["x"] + c["width"]) for c in l["cards"]] + ([(l["rest"]["x"], l["rest"]["x"] + l["rest"]["width"])] if l["rest"] else [])
        if l["width"] > most or any(a[1] > b[0] for a, b in zip(ends, ends[1:])) or ends[-1][1] > l["width"] or min(c["w"] for c in l["cards"]) < 60: return False
    return True

marks = law("dock/Marks.js")
one = lambda n, front="false": f"{{ kind: 'app', running: {str(n > 0).lower()}, windows: {n}, front: {front} }}"
ok("one mark for each window, three at most", [marks(f"marksOf({one(n)}, 52)") for n in (0, 1, 2, 3, 9)], [0, 1, 2, 3, 3])
ok("one on a small Dock", marks(f"marksOf({one(5)}, 30)"), 1)
ok("those of the app in front are longer, however many", [marks(f"lengthOf({one(n, 'true')}, 52) > lengthOf({one(n)}, 52)") for n in (1, 2, 3)], [True] * 3)
ok("and do not grow past their icon", marks(f"3 * lengthOf({one(3, 'true')}, 52) + 2 * 3"), lambda wide: wide < 52 * 0.8)
ok("words", [marks(f"wordsOf({one(n)})") for n in (0, 1, 3)], ["", "Open", "3 windows"])
ok("nothing about the Trash", marks("wordsOf({ kind: 'trash' })"), "")
ok("a click on the app in front puts it away", marks("putsAway(true, true, true, 5000)"), True)
ok("not when it is switched off, behind, or with a key", [marks(f"putsAway({a})") for a in ("false, true, true, 5000", "true, false, true, 5000", "true, true, false, 5000")], [False] * 3)
ok("the keys of a click are those told with it, not those of one before", [marks(f"keysAt({a})") for a in ("{keys: 7, at: 1000}, 990", "{keys: 7, at: 1000}, 1100", "{keys: 7, at: 1000}, 2000", "undefined, 2000")], [7, 7, 0, 0])
ok("nor by the second click of two", marks("putsAway(true, true, true, 200)"), False)
ok("a file that is held opens only what is open and behind", [marks(f"springs({x})") for x in (one(1), one(1, "true"), one(0), "{ kind: 'trash' }", "undefined")], [True, False, False, False, False])

small = law("dock/Preview.js")
many = lambda n, w=1200, h=800: "[" + ", ".join(f"{{ w: {w}, h: {h} }}" for _ in range(n)) + "]"
ok("a picture is as large as its box allows", small(f"lay({many(1)}, 1200).cards[0]"), lambda c: c["h"] == 132 and abs(c["w"] - 198) <= 1)
ok("one that is flat or tall too", [small(f"lay({many(1, w, h)}, 1200).cards[0]") for w, h in ((2400, 400), (400, 1600))], lambda cs: cs[0]["w"] == 212 and cs[0]["h"] < 40 and cs[1]["h"] == 132 and cs[1]["width"] >= 92)
ok("however many there are, the row fits", [small(f"lay({many(n)}, 1240)") for n in (1, 3, 5, 8, 11, 12, 40)], lambda all: all_fit(all, 1240))
ok("and says how many it leaves out", small(f"lay({many(40)}, 1240)"), lambda l: l["rest"] and len(l["cards"]) + l["rest"]["count"] == 40)
ok("nothing is left out while there is room", small(f"lay({many(9)}, 1240)"), lambda l: l["rest"] is None and len(l["cards"]) == 9)
ok("a window without a size breaks nothing", small("lay([{ w: 0, h: 0 }], 1240).width"), lambda w: 0 < w < 1240)
ok("the wheel goes around", [small(f"chosen({a})") for a in ("-1, 1, 3", "-1, -1, 3", "2, 1, 3", "0, -1, 3", "0, 1, 0")], [0, 2, 0, 2, -1])
ok("it stays on the screen", [small(f"place({{ x: {x}, y: 740, width: 52, height: 52 }}, {{ width: 400, height: 200 }}, 'bottom', 90, {{ width: 1280, height: 800 }}, 52)") for x in (0, 600, 1228)], [{"x": 8, "y": 510}, {"x": 426, "y": 510}, {"x": 872, "y": 510}])
ok("and beside a Dock at the side", [small(f"place({{ x: 0, y: 20, width: 52, height: 52 }}, {{ width: 400, height: 200 }}, '{e}', 90, {{ width: 1280, height: 800 }}, 52)") for e in ("left", "right")], [{"x": 90, "y": 60}, {"x": 790, "y": 60}])
ok("they come after a moment, and then at once", small("waits(false) > 3 * waits(true)"), True)

turn = law("dock/Turn.js")
ok("a notch is a step, a trackpad needs many parts for one", [turn("turned(0, 120)"), turn("turned(0, -240)"), turn("turned(100, 15)"), turn("turned(100, 30)")], [{"steps": 1, "rest": 0}, {"steps": -2, "rest": 0}, {"steps": 0, "rest": 115}, {"steps": 1, "rest": 10}])
ok("the other way begins at once", turn("turned(110, -20)"), {"steps": 0, "rest": -20})

own = law("dock/Folders.js")
two_ = "[{ path: '/h/A', view: 'fan' }, { path: '/h/B', sort: 'kind' }]"
ok("only what is a folder is taken from the file", own("clean([null, 3, {}, { path: 'x' }, { path: '/h/A/' }, { path: '/h/A' }, { path: '/', view: 'nonsense' }])"), [{"path": "/h/A", "view": "auto", "sort": "name"}, {"path": "/", "view": "auto", "sort": "name"}])
ok("whatever the list is", [own(f"clean({x})") for x in ("undefined", "null", "'/h/A'", "{}", "7")], [[]] * 5)
ok("one comes, one goes, none twice", [own(f"add({two_}, '/h/C/').map(f => f.path).join()"), own(f"add({two_}, '/h/B').length"), own(f"remove({two_}, 'folder:/h/A').map(f => f.path).join()")], ["/h/A,/h/B,/h/C", 2, "/h/B"])
ok("their order is that of the Dock, and one that it does not show is kept", [own(f"order({two_}, {ids}).map(f => f.path).join()") for ids in ("['x', 'folder:/h/B', 'folder:/h/A']", "['folder:/h/B']", "[]")], ["/h/B,/h/A", "/h/B,/h/A", "/h/A,/h/B"])
ok("each has its own view", own(f"change({two_}, 'folder:/h/B', 'view', 'list')"), [{"path": "/h/A", "view": "fan", "sort": "name"}, {"path": "/h/B", "view": "list", "sort": "kind"}])
ok("names", [own(f"nameOf('{p}', '/home/me')") for p in ("/home/me", "/", "/home/me/My files")], ["Home", "Computer", "My files"])

many_ = law("dock/Groups.js")
G = "[{ id: 'group:1', apps: ['b', 'c', 'd'] }]"
both = lambda code: (lambda r: [[g["id"] + "=" + ",".join(g["apps"]) for g in r["groups"]], ",".join(r["pinned"])] if isinstance(r, dict) else r)(many_(code))
ok("a group is what has an id and apps, each app in one", many_("clean([null, { id: 'x', apps: ['a'] }, { id: 'group:1', apps: ['a', 3, 'a', 'group:2'] }, { id: 'group:2', apps: ['a'] }, { id: 'group:1', apps: ['z'] }])"), [{"id": "group:1", "apps": ["a"]}])
ok("two apps become one, where the first stood", [both("make([], ['a', 'b', 'c'], 'b', 'a', 1)"), both("make([], ['a', 'b', 'c'], 'a', 'x', 1)")], [[["group:1=b,a"], "group:1,c"], [["group:1=a,x"], "group:1,b,c"]])
ok("one more comes, once", [both(f"put({G}, ['a', 'group:1'], 'group:1', '{x}')") for x in "ab"], [[["group:1=b,c,d,a"], "group:1"], [["group:1=b,c,d"], "a,group:1"]])
ok("one leaves and stands beside it", both(f"take({G}, ['a', 'group:1', 'e'], 'group:1', 'c')"), [["group:1=b,d"], "a,group:1,c,e"])
ok("one that is left alone is no group", both("take([{ id: 'group:1', apps: ['b', 'c'] }], ['a', 'group:1'], 'group:1', 'c')"), [[], "a,b,c"])
ok("all stand in its place afterwards", both(f"open({G}, ['a', 'group:1', 'c'], 'group:1')"), [[], "a,b,d,c"])
ok("names", [many_(f"nameOf({n})") for n in ("['A']", "['A', 'B']", "['A', 'B', 'C', 'D']")], ["A", "A and B", "A, B and 2 more"])
ok("a file held over a group opens nothing", marks("springs({ kind: 'app', running: true, group: true })"), False)

icon = law("dock/OwnIcon.js")
ok("an own icon lies in our folder, or it is none", [icon(f"of({{ a: {json.dumps(f)} }}, 'a', '/h/icons')") for f in ("/h/icons/a-1.png", "/h/icons/../secret.png", "/h/icons/x/y.png", "/h/other.png", "/h/icons/a.txt", 7, None)], ["/h/icons/a-1.png"] + [""] * 6)
ok("and nothing else breaks it", [icon(f"of({x}, 'a', '/h')") for x in ("undefined", "null", "'a'", "[]")], [""] * 4)
ok("one is chosen and given back", [icon("set(undefined, 'a', '/f.png')"), icon("set({ a: '/f.png', b: '/g.png' }, 'a', '')")], [{"a": "/f.png"}, {"b": "/g.png"}])

loud = law("dock/Loud.js")
def sound(index, percent, **props): return {"index": index, "mute": False, "volume": {"front-left": {"value_percent": f"{percent}%"}, "front-right": {"value_percent": f"{percent - 5}%"}}, "properties": {k.replace("_", "."): v for k, v in props.items()}}
playing = json.dumps(json.dumps([sound(4, 60, application_process_id="77", application_name="Music"), sound(5, 80, application_process_id="900", application_process_binary="firefox"), sound(6, 30, application_process_id="12", application_name="Other")]))
ask = lambda pids, names, text=playing: loud(f"of({text}, {{ pids: {json.dumps(pids)}, names: {json.dumps(names)} }})")
ok("the sounds of an app, by its process or its name", [ask([77], ["org.example.Player"]), ask([33], ["firefox.desktop", "Firefox", None])], [[{"index": 4, "percent": 60, "muted": False}], [{"index": 5, "percent": 80, "muted": False}]])
ok("and no other's", ask([1], ["org.dynos.Vault", "Vault", "dynos-vault"]), [])
ok("pactl may say anything", [ask([77], ["a"], json.dumps(t)) for t in ("", "No PulseAudio daemon running", "{}", "[null, 3, {}]", '[{"index": "x"}]')], [[]] * 5)
ok("steps of five, from 0 to 100", [loud(f"after({a})") for a in ("50, 1", "52, -1", "98, 3", "3, -2", "130, 1", "130, -1")], [55, 45, 100, 0, 130, 125])

arm = law("panels/CornerArm.js")
full = "[{ workspace: { id: 1 }, fullscreen: 2 }, { workspace: { id: 2 }, fullscreen: 0 }]"
ok("no corner over an app that fills the screen", [arm(f"open({full}, 1, false)"), arm(f"open({full}, 2, false)"), arm(f"open({full}, 1, true)")], [False, True, True])
ok("a zoomed window is none of those", arm("open([{ workspace: { id: 1 }, fullscreen: 1 }], 1, false)"), True)
ok("it acts when the pointer went there", arm("acts(true, true, 10000, 0)"), True)
ok("not when it left, or a game began", [arm("acts(false, true, 10000, 0)"), arm("acts(true, false, 10000, 0)")], [False, False])
ok("nor when only what was over it went away, in whatever order that is heard", [arm("acts(true, true, 10000, 9900)"), arm("acts(true, true, 10000, 10040)")], [False, False])

disk = law("desktop/DiskNews.js")
ok("only what is new is greeted, and nothing at the start", [disk("fresh(null, [{ id: 'a', disk: 'usb' }])"), disk("fresh(['a'], [{ id: 'a', disk: 'usb' }, { id: 'b', disk: 'card' }, { id: 'c', disk: 'disk' }]).map(d => d.id)")], [[], ["b"]])
ok("sizes as on the box of the disk", [disk(f"size({n})") for n in (0, 999, 1500, 12_345_000, 31_998_500_000, 999_700_000_000, 2e12)], ["0 bytes", "999 bytes", "2 KB", "12.3 MB", "32 GB", "1 TB", "2 TB"])
ok("what df says", disk("room('      Avail    1B-blocks\\n 12400000000 31998500000\\n')"), "12.4 GB free of 32 GB")
ok("or does not say", [disk(f"room({json.dumps(t)})") for t in ("", "df: nothing there", "Avail Size\n- -", "0 0")], [""] * 4)
ok("the name of a disk is one word of the command, whatever is in it", disk("greeting('a\"; rm -rf ~; $(b)', '').filter(w => w.includes('rm -rf')).length"), 1)

menus = law("menus/Menus.js")
two = "[{ name: 'eDP-1', model: 'Color LCD' }, { name: 'DP-2', model: 'U2720Q' }, { name: 'HDMI-A-1', model: '' }]"
ok("the displays a window is not on", [menus(f"displays({two}, 'eDP-1')"), menus(f"displays({two}, 'DP-2')[0].label")], [[{"name": "DP-2", "label": "U2720Q"}, {"name": "HDMI-A-1", "label": "HDMI-A-1"}], "Built-in Display"])
window = lambda more: f"of({{ id: 'x', name: 'X', windows: [], active: '0x1', minimized: [], full: false, kept: true, displays: {more} }}, {{}}).find(m => m.title === 'Window').items"
ok("one other display is named in the menu, more have a menu of their own, none is not mentioned", [menus(window(f"displays({n}, 'eDP-1')") + ".filter(i => /^Move to/.test(i.label || '')).map(i => i.label)") for n in (two, two.split(", { name: 'HDMI")[0] + "]", "[]")], [["Move to Display"], ["Move to U2720Q"], []])
ok("Keep on Top is checked while it is", menus(window("[]") + ".find(i => i.label === 'Keep on Top').checked"), True)
print(f"{failed} failed." if failed else "All passed."); sys.exit(failed > 0)
