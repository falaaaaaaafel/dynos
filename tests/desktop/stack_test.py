#!/usr/bin/env python3
# Stack.js, the folder that opens above the Dock: its fan is the shape of a bent blade, everything stays on the screen, and the
# files come in the right order. Needs PySide6 for its JavaScript engine: python3 tests/desktop/stack_test.py
import math, pathlib, re, sys
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

root = pathlib.Path(__file__).resolve().parents[2]
source = (root / "profile/airootfs/usr/share/dynos/shell/dock/Stack.js").read_text()
app = QCoreApplication([]); js = QJSEngine(); failed = 0
r = js.evaluate(re.sub(r"^const ", "var ", source.replace(".pragma library", ""), flags=re.M), "Stack.js"); assert not r.isError(), r.toString()
def run(code):
    v = js.evaluate(code); assert not v.isError(), v.toString() + " in " + code
    return v.toVariant()
def check(what, good):
    global failed; print(("OK     " if good else "FAILED ") + what); failed += not good

# The blade, walked along in steps of a hundredth of a pixel: each step turns by the same angle.
R = run("RADIUS"); good = True
for far in (46, 300, 606):
    x = y = 0.0; n = far * 100
    for i in range(n):
        a = (i + 0.5) / n * far / R; x += math.sin(a) * far / n; y += math.cos(a) * far / n
    at = run(f"along({far},1)"); left = run(f"along({far},-1)")
    good &= abs(at["x"] - x) < 1e-3 and abs(at["y"] - y) < 1e-3 and abs(math.radians(at["turn"]) - far / R) < 1e-9 and left["x"] == -at["x"] and left["turn"] == -at["turn"]
check("the fan is a blade bent by the same moment everywhere", good)
p = run("(function(){const o=[];for(let i=0;i<=MOST;++i)o.push(along(FIRST+i*STEP,1));return o})()"); gaps = [math.dist((a["x"], a["y"]), (b["x"], b["y"])) for a, b in zip(p, p[1:])]
check("its files are equally far apart, and further than they are high", max(gaps) - min(gaps) < 1e-6 and min(gaps) > run("ICON") + 6)

good = True
for high in range(120, 1400, 20):         # with the row that opens the folder
    n = run(f"fits({high})"); good &= n == 1 or run(f"along(FIRST+{n}*STEP,1).y+ICON/2") <= high
check("a fan never reaches the island", good)
good = True
for count in range(3, 400, 7):
    for wide in (400, 860):
        n = run(f"columns({count},{wide},560)"); good &= 3 <= n <= max(3, count) and (n == 3 or n * run("CELL") <= wide)
check("a grid is never wider than its room, nor than its files", good)
check("it is a fan for a few files, a grid for many, and a grid at the side of the screen",
      run("[viewOf('auto',7,false,640),viewOf('auto',30,false,640),viewOf('auto',7,true,640),viewOf('fan',30,false,640),viewOf('list',3,true,640)].join()") == "fan,grid,grid,fan,list")

made = "[['b.pdf',5],['a.zip',9],['c.pdf',7],['new.iso.part',99],['Photo.JPG',1],['Folder',3,true]].map(f=>fileOf(f[0],'file:///'+f[0],'/'+f[0],!!f[2],f[1]))"
names = lambda by: run(f"sorted({made},'{by}').map(f=>f.name).join()")
check("the last one comes first, and one that is still written not at all", names("added") == "a.zip,c.pdf,b.pdf,Folder,Photo.JPG")
check("by name and by kind", names("name") == "a.zip,b.pdf,c.pdf,Folder,Photo.JPG" and names("kind") == "a.zip,Folder,Photo.JPG,b.pdf,c.pdf")
check("a picture shows itself, whatever the case of its ending", run(f"sorted({made},'added').filter(f=>f.picture).map(f=>f.name).join()") == "Photo.JPG")
text = """= text/plain
Default application for `text/plain': org.gnome.TextEditor.desktop
Registered applications:
\torg.gnome.TextEditor.desktop
\tcode.desktop
\tlibreoffice-writer.desktop
Recommended applications:
\torg.gnome.TextEditor.desktop
\tcode.desktop
= text/html
Default application for `text/html': firefox.desktop
Registered applications:
\tfirefox.desktop
\torg.gnome.TextEditor.desktop
\tcode.desktop
Recommended applications:
\tfirefox.desktop
"""
js.globalObject().setProperty("said", text); js.globalObject().setProperty("one", text.split("= text/html")[0])
check("which apps open a file: the one that does it by itself first", run("JSON.stringify(openers(one))") == '{"kinds":["text/plain"],"apps":["org.gnome.TextEditor","code","libreoffice-writer"],"standard":"org.gnome.TextEditor"}')
check("for two kinds only those that open both", run("JSON.stringify(openers(said))") == '{"kinds":["text/plain","text/html"],"apps":["org.gnome.TextEditor","code"],"standard":""}')
check("and none for what nobody knows", run("JSON.stringify([openers(''),openers(\"= x/y\\nNo default applications for `x/y'\\n\")])") == '[{"kinds":[],"apps":[],"standard":""},{"kinds":["x/y"],"apps":[],"standard":""}]')
sys.exit(1 if failed else 0)
