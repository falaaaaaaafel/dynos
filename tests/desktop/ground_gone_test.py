#!/usr/bin/env python3
"""A screen that goes away has no width for a moment, and Mission Control ends that way each time. The files on the desktop must
not look for the light below their names without end then: that ate all memory of the computer.
Needs PySide6: python3 tests/desktop/ground_gone_test.py"""
import os, pathlib, shutil, subprocess, sys, tempfile, textwrap
root = pathlib.Path(__file__).resolve().parents[2]
if len(sys.argv) < 2:
    # In a process of its own, with an end: what is tested for never comes back.
    bad = 0
    for size in ((0, 700), (1000, 0), (0, 0), (1, 700), (100000, 700)):
        try: done = subprocess.run([sys.executable, __file__, *map(str, size)], timeout=40, capture_output=True, text=True); word = done.stdout.strip() or done.stderr[-300:]
        except subprocess.TimeoutExpired: word = "never came back"
        good = word == "back"; bad += not good
        print("OK    " if good else "FAILED", f"{size[0]} x {size[1]}:", word)
    print("All passed." if not bad else f"{bad} failed."); sys.exit(bool(bad))
os.environ["QT_QPA_PLATFORM"] = "offscreen"; os.environ["QT_QUICK_BACKEND"] = "software"
import resource
from PySide6.QtCore import QTimer, QUrl
from PySide6.QtGui import QGuiApplication
from PySide6.QtQuick import QQuickView
from PySide6.QtTest import QTest
stage = pathlib.Path(tempfile.mkdtemp(prefix="dynos-gone-"))
shutil.copytree(root / "profile/airootfs/usr/share/dynos/shell", stage / "shell", ignore=shutil.ignore_patterns("dynoshell"))
shutil.copy(root / "profile/airootfs/usr/share/backgrounds/dynos/newton-prism-light.jpg", stage / "light.jpg")
(stage / "Scene.qml").write_text(textwrap.dedent('''
    import QtQuick
    import "shell/dock/Stack.js" as Stack
    import "shell/ground"
    import "shell/look"
    Item {
        width: 1000; height: 700
        function measured() { return view.tones !== null }
        function become(w, h) { view.width = w; view.height = h }
        Look { id: theme; dark: false }
        GroundView {
            id: view
            width: 1000; height: 700
            look: theme; ready: true
            wallpaper: Qt.resolvedUrl("light.jpg")
            files: ["a.txt", "b.txt", "Folder"].map((n, i) => Stack.fileOf(n, "file:///d/" + n, "/d/" + n, !n.includes("."), 1000 - i))
        }
    }'''))
app = QGuiApplication([]); view = QQuickView(QUrl.fromLocalFile(str(stage / "Scene.qml"))); view.show(); scene = view.rootObject()
for _ in range(100):
    QTest.qWait(50)
    if scene.measured(): break
else: print("the wallpaper was never measured"); sys.exit(1)
scene.become(float(sys.argv[1]), float(sys.argv[2])); QTest.qWait(200); scene.become(1000.0, 700.0); QTest.qWait(200)
most = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss / (1 << 20 if sys.platform == "darwin" else 1 << 10)
print("back" if most < 1200 else f"with {most:.0f} MB"); shutil.rmtree(stage, ignore_errors=True)
