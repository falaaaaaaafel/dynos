#!/usr/bin/env python3
"""Every single frame of the island while it changes, whatever opens and closes it. Nothing is ever drawn outside its surface or cut
off by its corners, two things are never seen over each other, nothing on it leaps, it never goes past its goal, it is not empty for
long, it closes the same way as it opened, and the pill beside it is as wide as what is in it.
usage: island_motion_test.py DYNOSHELL PYTHON_WITH_PYSIDE6 [--tree]              --tree: DYNOSHELL has all patches in it already
                             [--without within.patch] [--show STEP…] [--only STEP…]            how it was before; every frame of a step; only these steps"""
import importlib.util, json, re, shutil, subprocess, sys, tempfile
from pathlib import Path

SHELL, PYTHON, HERE = Path(sys.argv[1]).resolve(), sys.argv[2], Path(__file__).resolve().parent
BACK = {"click-outside": "centre", "spotlight-outside": "spotlight", "calendar-outside": "calendar", "closed": "open", "popup-gone": "weather", "banner-gone": "banner", "volume-gone": "volume"}
def named(option):
    rest = sys.argv[sys.argv.index(option) + 1:] if option in sys.argv else []
    return rest[:next((i for i, a in enumerate(rest) if a.startswith("--")), len(rest))]
WITHOUT, SHOW, ONLY = named("--without"), named("--show"), named("--only")
ROOT = HERE.parents[1]
STEPS = [("rest", ["battery:always:71:full:charging", "pill:window"]), ("desktop-2", ["badge:2", "pill:empty"]), ("desktop-2-gone", ["badge:none"]), ("desktop-1", ["badge:1", "pill:window"]), ("desktop-1-gone", ["badge:none"]),
         ("volume", ["live:hud"]), ("volume-gone", ["live:none"]), ("music", ["live:media", "media:playing"]), ("music-desktop", ["badge:12"]), ("music-desktop-gone", ["badge:none"]), ("music-volume", ["live:hud"]), ("music-gone", ["live:none"]),
         ("banner", ["banner:on"]), ("banner-gone", ["banner:off"]), ("hover", ["hover:on"]), ("hover-gone", ["hover:off"]), ("open", ["open"]), ("closed", ["close"]), ("dashboard", ["req:dashboard"]), ("weather", ["req:weather"]), ("popup-gone", ["none"]),
         # Whatever closes a popup: a click outside it and Escape (popup and row in one), the island itself, its key while it still opens, another popup, and the pointer that is still there.
         ("centre", ["req:control-centre"]), ("click-outside", ["none", "close"]), ("spotlight", ["req:spotlight"]), ("spotlight-outside", ["none", "close"]),
         ("half-open", ["req:control-centre", ["none", 120], ["close", 0]]), ("half-closed", ["req:control-centre", ["none", 600], ["close", 0], ["req:control-centre", 90]]), ("all-at-once", ["none", "close"]), ("calendar", ["req:calendar"]), ("calendar-outside", ["none", "close"]), ("another", ["req:calendar"]), ("another-half-way", ["req:weather", ["req:control-centre", 90]]),
         ("pointer-on-it", ["row:on", ["none", 300], ["close", 0]]), ("pointer-away", ["hover:off"]), ("centre-again", ["req:control-centre"]), ("row-stays", ["row:on", ["none", 300]]), ("row-left", ["hover:off"]),
         ("banner-comes", ["req:control-centre", ["none", 700], ["banner:on", 60]]), ("banner-leaves", ["banner:off"]), ("desktop-while-open", ["req:weather", ["none", 700], ["badge:3", 40]]), ("desktop-there", ["badge:none"]),
         ("networks", ["req:control-centre", ["wifi:on", 900]]), ("networks-fold", ["wifi:off"]), ("networks-again", ["wifi:on", ["wifi:off", 120], ["wifi:on", 80]]), ("networks-outside", ["none"]), ("twice", ["open", ["close", 60], ["open", 60], ["close", 60]])]
TWO_WAYS = "half-open half-closed another-half-way pointer-on-it row-stays banner-comes desktop-while-open twice".split()    # they turn back on purpose

STEPS = [s for s in STEPS if not ONLY or s[0] in ONLY]

def replaced(path, *pairs):
    text = path.read_text()
    for old, new in pairs:
        assert text.count(old) == 1, (path.name, old, text.count(old))
        text = text.replace(old, new)
    path.write_text(text)

FRAME = """    // Every frame: where each thing is and how much of it can be seen.
    QtObject {
        id: windowsM
        property var active: null
        property string layout: ""
        property var minimised: []
    }
    // The menus of the app in front, as on the real desktop: the row is far wider with them than most popups are.
    QtObject {
        id: menusM
        property var titles: ["Vault", "File", "Edit", "View", "Window", "Help"]
        readonly property int system: -1
        readonly property int none: -2
        property int which: none
        property var levels: []
        readonly property var items: []
        signal arrived()
        function open(at) {}
        function close() {}
        function enter(level, index) {}
        function leave(stay) {}
        function choose(level, index) {}
    }
    property var names: null
    function namesIn(item) {
        for (const i of item.children) { const found = i.inkWidth !== undefined && i.titles !== undefined ? i : namesIn(i); if (found) return found }
        return null
    }
    // The names that can be seen, and the clock after them.
    function words() {
        if (!names) names = namesIn(island.pillModuleItem)
        const row = names.parent, clock = row.children[Array.from(row.children).indexOf(names) + 1]
        return { names: names.children.filter(i => i.word !== undefined).map(i => { const b = box(i), air = (b[1] - b[0]) * (1 - i.word / Math.max(1, i.width)) / 2; return [b[0] + air, b[1] - air, b[2]] }), clock: box(clock) }
    }
    function seen(item) { let o = 1; for (let i = item; i && i !== stage; i = i.parent) o *= i.visible ? i.opacity : 0; return Math.round(o * 1000) / 1000 }
    function box(item) { const a = item.mapToItem(stage, 0, 0), b = item.mapToItem(stage, item.width, 0); return [r2(a.x), r2(b.x), seen(item)] }
    function area(item, on) { const a = item.mapToItem(on, 0, 0), b = item.mapToItem(on, item.width, item.height); return [r2(a.x), r2(a.y), r2(b.x), r2(b.y)] }
    // The module row, from its first button to its last.
    property var buttons: null
    function button(item, id) {
        for (const i of item.children) { const found = i.moduleId === id ? i : button(i, id); if (found) return found }
        return null
    }
    function ends(row) {
        if (!buttons) buttons = [button(row, "system-info"), button(row, "control-centre")]
        const first = box(buttons[0]), last = box(buttons[1])
        return [first[0], last[1], first[2]]
    }
    property var windowPill: null
    // The Control Centre, whose parts open while it is open.
    property var centre: null
    function centreIn(item) {
        for (const i of item.children) { const found = i.expandedSection !== undefined ? i : centreIn(i); if (found) return found }
        return null
    }
    function frame() {
        const c = island.idleContentItem, s = island.surfaceInputRegion, layer = findLayer(), popups = []
        const at = s.mapToItem(stage, 0, 0).x
        for (const p of layer ? layer.children : []) if (p.popup && p.contentOpacity !== undefined && p.visible) popups.push([popupName(p), r2(p.contentOpacity), area(p, s), p.popup.cornerRadius])
        if (!windowPill) for (const p of island.children) if (p.layoutShown !== undefined) windowPill = p
        const hud = c.parent.children.filter(i => i.item && i.item.hud !== undefined)[0], parts = []
        const walk = item => { for (const i of item.children) if (i.words !== undefined) parts.push(box(i)); else walk(i) }
        if (windowPill) walk(windowPill)
        if (!centre && layer) centre = centreIn(layer)
        const inside = centre && centre.active && seen(centre) > 0.99 ? centre.parent.height - centre.height : 0
        frames.push({ inside: r2(inside), x: r2(at), w: r2(s.width), h: r2(s.height), r: r2(s.radius), ring: box(c.ringItem), logo: box(c.logoItem), clock: box(c.clockItem), cover: box(c.coverItem), badge: box(c.parent.badgeItem.glyph),
                      hud: hud ? box(hud) : null, banner: box(island.bannerItem.contentItem), module: ends(island.pillModuleItem), words: words(), popups: popups,
                      pill: windowPill ? box(windowPill) : null, parts: parts })
    }
    property var frames: []
    FrameAnimation { running: true; onTriggered: stage.frame() }
"""

def run(steps):
    with tempfile.TemporaryDirectory() as folder:
        work = Path(folder) / "dynoshell"
        shutil.copytree(SHELL, work, ignore=shutil.ignore_patterns(".git"))
        template = work / "tests/harness/Harness.qml.tmpl"  # `long` is a reserved word in Qt 6.10
        template.write_text(re.sub(r'(?<![":\w])long(?![":\w])', "much", template.read_text()))
        for patch in sorted((ROOT / "packages/dynoshell").glob("*.patch")):
            if patch.name not in WITHOUT and "--tree" not in sys.argv:
                subprocess.run(["patch", "-p1", "-E", "-s", "-i", str(patch)], cwd=work, check=True)
        for part in ("look/EdgeBlur.qml", "look/EdgeFade.js", "look/edge.frag.qsb", "physics/Body.qml", "physics/Beat.qml", "physics/Beat.js", "physics/Pulse.qml", "physics/Newton.js", "physics/Morph.js", "physics/Morph.qml"):    # as desktop-parts.sh does
            shutil.copy(ROOT / "profile/airootfs/usr/share/dynos/shell" / part, work / "components/layout")
        replaced(template, ("    property var samples: []\n", "    property var samples: []\n" + FRAME),
                 ("            samples.push({ fades", "            samples.push({ at: frames.length, fades"),
                 ('        else console.warn("HARNESS unknown action", a)\n', """        else if (a === "pill:window") { windowsM.active = { address: "0x1", state: "tiled", pinned: false }; windowsM.layout = "dwindle" }
        else if (a === "pill:empty") windowsM.active = null
        else if (a === "wifi:on" || a === "wifi:off") { if (centre) centre.expandedSection = a === "wifi:on" ? "wifi" : "" }
        else if (a === "row:on") { const r = island.surfaceInputRegion.mapToItem(stage, 0, 0); pointerRequested(stage.width / 2, r.y + 14) }
        else console.warn("HARNESS unknown action", a)
"""), ("        activePopup: stage.activePopup\n", "        activePopup: stage.activePopup\n        windowManager: windowsM\n        appMenus: menusM\n"),
                 ("out.samples = stage.samples\n", "out.samples = stage.samples; out.frames = stage.frames\n"), ('lastSig = ""; samples = []', 'lastSig = ""; samples = []; frames = []'))
        (work / "tests/harness/scenarios/dynos.json").write_text(json.dumps([{"name": n, "actions": a} for n, a in steps]))
        spec = importlib.util.spec_from_file_location("harness", work / "tests/harness/run.py")
        harness = importlib.util.module_from_spec(spec); spec.loader.exec_module(harness)
        return harness.run_scenario(PYTHON, work, "dynos")

out, bad, SEEN = run(STEPS), 0, 0.03
if len(out["results"]) != len(STEPS):
    print(f"only {len(out['results'])} of {len(STEPS)} steps", out["stderr"][-800:], out["warnings"][:6]); sys.exit(1)
total = {"outside": 0, "cut off": 0, "over each other": 0, "leaps": 0, "past its goal": 0, "empty": 0, "a name under the clock": 0, "another way back": 0, "pill": 0, "parts": 0}
way = {}

def ones(f): return [f["clock"][2], f["badge"][2], f["hud"][2] if f["hud"] else 0, f["banner"][2], f["module"][2]]

def cut(f, area, inset, corner):
    """How far the corners of a box, itself with round corners, lie outside the round corners of the surface."""
    worst = max(-area[0], -area[1], area[2] - f["w"], area[3] - f["h"])
    for x, y in ((area[0], area[1]), (f["w"] - area[2], area[1]), (area[0], f["h"] - area[3]), (f["w"] - area[2], f["h"] - area[3])):
        dx, dy = f["r"] - x - corner, f["r"] - y - corner
        if dx > 0 and dy > 0: worst = max(worst, (dx * dx + dy * dy) ** 0.5 + corner - f["r"])
    return worst

for step in out["results"]:
    frames, faults = step["frames"], {name: 0 for name in total}
    worst = 0
    for f in frames:
        left, right = f["x"], f["x"] + f["w"]
        far = [max(left - f[n][0], f[n][1] - right) for n in ("ring", "logo", "clock", "cover", "badge") if f[n][2] > SEEN]
        worst = max([worst] + far)
        faults["outside"] += any(d > 0.6 for d in far)
        faults["over each other"] += sum(o > SEEN for o in ones(f)) > 1 or sum(p[1] > SEEN for p in f["popups"]) > 1 or (f["clock"][2] > SEEN and any(p[1] > SEEN for p in f["popups"]))
        faults["empty"] += all(o < 0.01 for o in ones(f)) and all(p[1] < 0.01 for p in f["popups"])
        faults["cut off"] += any(p[1] > SEEN and cut(f, p[2], 0, min(p[3], 26) * min(1, (p[2][2] - p[2][0]) / max(1, f["w"]))) > 0.6 for p in f["popups"])
        faults["a name under the clock"] += any(n[2] > SEEN and n[1] > f["words"]["clock"][0] + 0.6 for n in f["words"]["names"])
        if f["pill"] and f["pill"][2] > SEEN and f["parts"]:    # 5 px of air at each side; what cannot be seen yet has its room already
            faults["pill"] += not -1 < f["pill"][1] - f["pill"][0] - sum(p[1] - p[0] for p in f["parts"] if p[1] > p[0]) < 11
    # What opens in it takes the room that is made for it, and no other.
    faults["parts"] = sum(abs(f["inside"]) > 1.5 for f in frames)
    # What is seen moves with the edge of the surface, never faster.
    for a, b in zip(frames, frames[1:]):
        edge = max(abs(a["w"] - b["w"]) / 2, abs(a["h"] - b["h"])) * 1.25 + 1.5    # it draws in a little more than the edge, for the round corners
        seen = [(a[n], b[n]) for n in ("clock", "badge", "banner", "module", "ring", "logo", "cover") if a[n][2] > SEEN and b[n][2] > SEEN]
        faults["leaps"] += any(abs(x[i] - y[i]) > edge for x, y in seen for i in (0, 1)) or any(p[0] == q[0] and p[1] > SEEN and q[1] > SEEN and max(abs(x - y) for x, y in zip(p[2], q[2])) > 2 * edge for p in a["popups"] for q in b["popups"])
    # As it opened: the same width, corner and content at the same height.
    shapes = [(f["h"], f["w"], f["r"], *(round(o, 2) for o in ones(f))) for f in frames if len({x["h"] for x in frames}) > 3]
    if step["label"] in BACK and BACK[step["label"]] in way:
        forth = sorted(way[BACK[step["label"]]])
        for h, *rest in shapes:
            k = next((i for i in range(len(forth) - 1) if forth[i][0] <= h <= forth[i + 1][0] and forth[i][0] < forth[i + 1][0]), None)
            if k is None: continue
            t = (h - forth[k][0]) / (forth[k + 1][0] - forth[k][0])
            faults["another way back"] += any(not min(a, b) - by <= c <= max(a, b) + by for a, b, c, by in zip(forth[k][1:], forth[k + 1][1:], rest, (3, 6) + (0.1,) * 5))
    way[step["label"]] = shapes
    faults["empty"] = max(0, faults["empty"] - (8 if step["label"] in TWO_WAYS else 3))    # some hundredths of a second between the one and the other
    for axis in ("w", "h"):
        end, start = frames[-1][axis], frames[0][axis]
        faults["past its goal"] += step["label"] not in TWO_WAYS and sum((f[axis] - end) * (1 if end >= start else -1) > 0.6 for f in frames)
    moving = sum(a["w"] != b["w"] or a["h"] != b["h"] for a, b in zip(frames, frames[1:]))
    if step["label"] in SHOW:
        for i, f in enumerate(frames):
            if not i or f != frames[i - 1]: print("   ", {k: v for k, v in f.items() if k not in ("parts", "words", "ring", "logo", "cover", "badge" if f["badge"][2] < 0.01 else "", "banner" if f["banner"][2] < 0.01 else "")})
    print("{:20}{:4} frames, {:3} moving   ".format(step["label"], len(frames), moving) + ("  ".join(f"{n}: {c}" for n, c in faults.items() if c) or "solid") + (f"   ({worst:.0f} px outside)" if worst > 0.6 else ""))
    for n in total: total[n] += faults[n]
print("\n" + "  ".join(f"{n}: {c} frames" for n, c in total.items()))
print("All passed." if not any(total.values()) else "FAILED")
sys.exit(any(total.values()))
