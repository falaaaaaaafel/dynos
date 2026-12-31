#!/usr/bin/env python3
# Ground.js, where the files on the desktop lie: none on another, all on the screen, and each stays where it was put.
# Needs PySide6 for its JavaScript engine: python3 tests/desktop/ground_test.py
import json, pathlib, random, re, sys
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

root = pathlib.Path(__file__).resolve().parents[2]
source = (root / "profile/airootfs/usr/share/dynos/shell/ground/Ground.js").read_text()
app = QCoreApplication([]); js = QJSEngine(); failed = 0
r = js.evaluate(re.sub(r"^const ", "var ", source.replace(".pragma library", ""), flags=re.M), "Ground.js"); assert not r.isError(), r.toString()
def run(code):
    v = js.evaluate("JSON.stringify(" + code + ")"); assert not v.isError(), v.toString() + " in " + code[:200]
    return json.loads(v.toString())
def check(what, good):
    global failed; print(("OK     " if good else "FAILED ") + what); failed += not good
J = json.dumps
AREA = {"x": 12, "y": 64, "w": 1256, "h": 640}
grid = run(f"gridOf({J(AREA)})"); W, H = run("WIDE"), run("HIGH"); room = grid["columns"] * grid["rows"]
def spots(p): return [(v["c"], v["r"]) for v in p.values()]
def inside(p, g=grid, a=AREA):
    places = [run(f"at({J(g)},{J(v)})") for v in p.values()]
    return bool(places) and all(a["x"] <= q["x"] and q["x"] + W <= a["x"] + a["w"] and a["y"] <= q["y"] and q["y"] + H <= a["y"] + a["h"] for q in places)

names = [f"f{i}" for i in range(room)]
full = run(f"arrange({J(names)},{{}},{J(grid)},false)")
check("a full desktop: every file has a cell of its own, and all of them are on the screen", len(set(spots(full))) == room and inside(full))
check("they begin at the top right and go down", [full[n] for n in names[:2]] == [{"c": 0, "r": 0}, {"c": 0, "r": 1}] and full[names[grid["rows"]]] == {"c": 1, "r": 0})
check("a disk is no file, so its name begins with a slash; two that are called alike are two", run('[nameOfDisk("NEWTON", []), nameOfDisk("NEWTON", ["/NEWTON"]), nameOfDisk("A/B", []), isDisk("/NEWTON"), isDisk("NEWTON"), shownAs("/NEWTON/2"), shownAs("a.txt")]') == ["/NEWTON", "/NEWTON/2", "/A:B", True, False, "NEWTON", "a.txt"])
more = run(f"arrange({J(names + ['x', 'y'])},{J(full)},{J(grid)},false)")
check("more files than cells: nobody is lost, and nobody else moves", len(more) == room + 2 and all(more[n] == full[n] for n in names) and inside(more))

random.seed(1687); good = still = True
for turn in range(300):                   # files come, go and are carried, by somebody without a plan
    some = random.sample(names, random.randint(1, room // 2)); kept = run(f"arrange({J(some)},{{}},{J(grid)},false)")
    held = random.sample(some, random.randint(1, len(some))); dx, dy = random.uniform(-1500, 1500), random.uniform(-900, 900)
    next = run(f"carry({J(held)},{J(kept)},{J(grid)},{dx},{dy})")
    good &= set(next) == set(some) and len(set(spots(next))) == len(some) and bool(inside(next))
    still &= all(next[n] == kept[n] for n in some if n not in held)
    left = random.sample(some, max(1, len(some) - 2)); again = run(f"arrange({J(left)},{J(next)},{J(grid)},false)")
    still &= all(again[n] == next[n] for n in left)
check("carried anywhere, no file lies on another or beside the screen", good)
check("the others stay where they are, and so do all when one is gone", still)
near = run(f"carry(['b'],{{a:{{c:3,r:2}},b:{{c:0,r:0}}}},{J(grid)},{-3 * W},{2 * H})")
check("a taken cell: the nearest free one", near["a"] == {"c": 3, "r": 2} and abs(near["b"]["c"] - 3) + abs(near["b"]["r"] - 2) == 1)
three = run(f"carry(['a','b','c'],{{a:{{c:0,r:0}},b:{{c:0,r:1}},c:{{c:1,r:0}}}},{J(grid)},{-4 * W - 20},{H + 15})")
check("several keep their pattern", three == {"a": {"c": 4, "r": 1}, "b": {"c": 4, "r": 2}, "c": {"c": 5, "r": 1}})
wide = run(f"gridOf({J(dict(AREA, w=1910, h=1000))})")
check("on a larger screen every file keeps its distance from the right", run(f"arrange(['a'],{{a:{{c:2,r:1}}}},{J(wide)},false)")["a"] == {"c": 2, "r": 1})
small = run(f"gridOf({J(dict(AREA, w=500, h=300))})"); squeezed = run(f"arrange(['a','b'],{{a:{{c:9,r:4}},b:{{c:1,r:1}}}},{J(small)},false)")
check("on a smaller one those that would be outside come in", bool(inside(squeezed, small, dict(AREA, w=500, h=300))) and squeezed["b"] == {"c": 1, "r": 1})
check("sorted: the order alone decides", run(f"arrange(['a','b'],{{a:{{c:5,r:4}},b:{{c:0,r:0}}}},{J(grid)},true)") == {"a": {"c": 0, "r": 0}, "b": {"c": 0, "r": 1}})

P = J({"a": {"c": 0, "r": 0}, "b": {"c": 0, "r": 1}, "c": {"c": 1, "r": 0}, "d": {"c": 3, "r": 3}})
check("arrow keys go to the next one in their direction, and stay where there is none",
      run(f"[next({P},'a',0,1),next({P},'a',-1,0),next({P},'c',1,0),next({P},'b',0,1),next({P},'a',1,0),next({P},'',0,1)]") == ["b", "c", "a", "d", "a", "a"])
at = run(f"at({J(grid)},{{c:0,r:1}})")
check("a frame touches the pictures and names in it, not the air between", run(f"touched({P},{J(grid)},{{x:{at['x'] + 30},y:{at['y'] + 30},w:10,h:10}})") == ["b"]
      and run(f"touched({P},{J(grid)},{{x:{at['x'] + W - 8},y:{at['y'] + 30},w:6,h:10}})") == [])
check("new names: free ones, whatever their case", run("[unused([],'New Folder'),unused(['new folder','New Folder 2'],'New Folder')]") == ["New Folder", "New Folder 3"])
check("names that cannot be", run("['', '.', '..', 'a/b', '.a', 'a b'].map(wrongName)") == [True, True, True, True, False, False])
check("a name that is changed: all but its ending is chosen", run("[stem('a.tar.gz',false),stem('Holiday.old',true),stem('.bashrc',false),stem('notes',false)]") == [5, 11, 7, 5])

# Letters can be read on every spot of any wallpaper: 4.5 to 1 and more, once the veil lies on it.
linear = lambda s: s / 12.92 if s <= 0.04045 else ((s + 0.055) / 1.055) ** 2.4
shade = lambda l: 12.92 * l if l <= 0.0031308 else 1.055 * l ** (1 / 2.4) - 0.055
lowest = 99
for _ in range(400):
    middle = random.random(); lights = [min(1, max(0, random.gauss(middle, random.choice([0.02, 0.1, 0.4])))) for _ in range(60)]
    fit = run(f"letters({J(lights)})")
    for l in lights:
        under = linear(shade(l) * (1 - fit["veil"]) + (fit["veil"] if fit["dark"] else 0)); lowest = min(lowest, (under + 0.05) / 0.0552 if fit["dark"] else 1.05 / (under + 0.05))
check(f"names can be read on any wallpaper ({lowest:.2f} to 1 at the worst)", lowest > 4.49)
line = run(f"letters({J([0.01] * 95 + [1] * 5)})"); plain = run(f"[letters({J([0.01] * 9)}), letters({J([0.8] * 9)}), letters([])]")
check("a bright line does not turn the letters over, it is veiled", line["dark"] is False and 0.5 < line["veil"] < 0.6)
check("and nothing is where nothing is needed", plain == [{"dark": False, "veil": 0}, {"dark": True, "veil": 0}, {"dark": False, "veil": 0}])

# The menu and the keys ask for nothing that Vault does not know, and Vault takes nothing that cannot be taken back.
lying = (root / "profile/airootfs/usr/share/dynos/shell/desktop/DesktopFiles.qml").read_text(); view = (root / "profile/airootfs/usr/share/dynos/shell/ground/GroundView.qml").read_text()
bus = (root / "packages/apps/vault/model/Bus.cpp").read_text(); known = set(re.findall(r'"(\w+)"', re.search(r"known\{([^}]*)\}", bus)[1]))
own = {"paste", "info", "look", "show", "copy", "eject"}
asked = (set(re.findall(r'\bact\("(\w+)"', lying)) | set(re.findall(r'wanted\("(\w+)"', view))) - own | set(re.findall(r'\border\("(\w+)"', lying))
check(f"Vault knows all of it: {' '.join(sorted(asked))}", asked <= known and not known & {"delete", "empty"})
sys.exit(failed > 0)
