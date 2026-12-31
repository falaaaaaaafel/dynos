#!/usr/bin/env python3
"""Every single frame of the island while it changes: nothing is ever drawn outside its surface, two things are never seen over
each other, it never goes past its goal, and the pill beside it is as wide as what is in it.
usage: island_motion_test.py DYNOSHELL PYTHON_WITH_PYSIDE6 [--without within.patch]      the last: how it was before"""
import importlib.util, json, re, shutil, subprocess, sys, tempfile
from pathlib import Path

SHELL, PYTHON, HERE = Path(sys.argv[1]).resolve(), sys.argv[2], Path(__file__).resolve().parent
WITHOUT = sys.argv[4:] if "--without" in sys.argv else []
ROOT = HERE.parents[1]
STEPS = [("rest", ["battery:always:71:full:charging", "pill:window"]), ("desktop-2", ["badge:2", "pill:empty"]), ("desktop-2-gone", ["badge:none"]), ("desktop-1", ["badge:1", "pill:window"]), ("desktop-1-gone", ["badge:none"]),
         ("volume", ["live:hud"]), ("volume-gone", ["live:none"]), ("music", ["live:media", "media:playing"]), ("music-desktop", ["badge:12"]), ("music-desktop-gone", ["badge:none"]), ("music-volume", ["live:hud"]), ("music-gone", ["live:none"]),
         ("banner", ["banner:on"]), ("banner-gone", ["banner:off"]), ("hover", ["hover:on"]), ("hover-gone", ["hover:off"]), ("open", ["open"]), ("dashboard", ["req:dashboard"]), ("weather", ["req:weather"]), ("popup-gone", ["none"]), ("closed", ["close"])]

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
    function seen(item) { let o = 1; for (let i = item; i && i !== stage; i = i.parent) o *= i.visible ? i.opacity : 0; return Math.round(o * 1000) / 1000 }
    function box(item) { const a = item.mapToItem(stage, 0, 0), b = item.mapToItem(stage, item.width, 0); return [r2(a.x), r2(b.x), seen(item)] }
    property var windowPill: null
    function frame() {
        const c = island.idleContentItem, s = island.surfaceInputRegion, layer = findLayer(), popups = []
        for (const p of layer ? layer.children : []) if (p.popup && p.contentOpacity !== undefined && p.visible) popups.push([popupName(p), r2(p.contentOpacity)])
        if (!windowPill) for (const p of island.children) if (p.layoutShown !== undefined) windowPill = p
        const at = s.mapToItem(stage, 0, 0).x, hud = c.parent.children.filter(i => i.item && i.item.hud !== undefined)[0], parts = []
        const walk = item => { for (const i of item.children) if (i.words !== undefined) parts.push(box(i)); else walk(i) }
        if (windowPill) walk(windowPill)
        frames.push({ x: r2(at), w: r2(s.width), h: r2(s.height), ring: box(c.ringItem), logo: box(c.logoItem), clock: box(c.clockItem), cover: box(c.coverItem), badge: box(c.parent.badgeItem.glyph),
                      hud: hud ? box(hud) : null, banner: box(island.bannerItem.contentItem), module: box(island.pillModuleItem), popups: popups,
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
            if patch.name not in WITHOUT:
                subprocess.run(["patch", "-p1", "-E", "-s", "-i", str(patch)], cwd=work, check=True)
        for part in ("look/EdgeBlur.qml", "look/EdgeFade.js", "look/edge.frag.qsb", "physics/Body.qml", "physics/Newton.js"):    # as desktop-parts.sh does
            shutil.copy(ROOT / "profile/airootfs/usr/share/dynos/shell" / part, work / "components/layout")
        replaced(template, ("    property var samples: []\n", "    property var samples: []\n" + FRAME),
                 ("            samples.push({ fades", "            samples.push({ at: frames.length, fades"),
                 ('        else console.warn("HARNESS unknown action", a)\n', """        else if (a === "pill:window") { windowsM.active = { address: "0x1", state: "tiled", pinned: false }; windowsM.layout = "dwindle" }
        else if (a === "pill:empty") windowsM.active = null
        else console.warn("HARNESS unknown action", a)
"""), ("        activePopup: stage.activePopup\n", "        activePopup: stage.activePopup\n        windowManager: windowsM\n"),
                 ("out.samples = stage.samples\n", "out.samples = stage.samples; out.frames = stage.frames\n"), ('lastSig = ""; samples = []', 'lastSig = ""; samples = []; frames = []'))
        (work / "tests/harness/scenarios/dynos.json").write_text(json.dumps([{"name": n, "actions": a} for n, a in steps]))
        spec = importlib.util.spec_from_file_location("harness", work / "tests/harness/run.py")
        harness = importlib.util.module_from_spec(spec); spec.loader.exec_module(harness)
        return harness.run_scenario(PYTHON, work, "dynos")

out, bad, SEEN = run(STEPS), 0, 0.03
if len(out["results"]) != len(STEPS):
    print(f"only {len(out['results'])} of {len(STEPS)} steps", out["stderr"][-800:], out["warnings"][:6]); sys.exit(1)
total = {"outside": 0, "over each other": 0, "past its goal": 0, "pill": 0}
for step in out["results"]:
    frames, faults = step["frames"], {name: 0 for name in total}
    worst = 0
    for f in frames:
        left, right = f["x"], f["x"] + f["w"]
        far = [max(left - f[n][0], f[n][1] - right) for n in ("ring", "logo", "clock", "cover", "badge") if f[n][2] > SEEN]
        worst = max([worst] + far)
        faults["outside"] += any(d > 0.6 for d in far)
        ones = [f["clock"][2], f["badge"][2], f["hud"][2] if f["hud"] else 0, f["banner"][2], f["module"][2]]
        faults["over each other"] += sum(o > SEEN for o in ones) > 1 or sum(o > SEEN for _, o in f["popups"]) > 1 or (f["clock"][2] > SEEN and any(o > SEEN for _, o in f["popups"]))
        if f["pill"] and f["pill"][2] > SEEN and f["parts"]:    # 5 px of air at each side; what cannot be seen yet has its room already
            faults["pill"] += not -1 < f["pill"][1] - f["pill"][0] - sum(p[1] - p[0] for p in f["parts"] if p[1] > p[0]) < 11
    for axis in ("w", "h"):
        end, start = frames[-1][axis], frames[0][axis]
        faults["past its goal"] += sum((f[axis] - end) * (1 if end >= start else -1) > 0.6 for f in frames)
    moving = sum(a["w"] != b["w"] or a["h"] != b["h"] for a, b in zip(frames, frames[1:]))
    print("{:20}{:4} frames, {:3} moving   ".format(step["label"], len(frames), moving) + ("  ".join(f"{n}: {c}" for n, c in faults.items() if c) or "solid") + (f"   ({worst:.0f} px outside)" if worst > 0.6 else ""))
    for n in total: total[n] += faults[n]
print("\n" + "  ".join(f"{n}: {c} frames" for n, c in total.items()))
print("All passed." if not any(total.values()) else "FAILED")
sys.exit(any(total.values()))
