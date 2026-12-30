#!/usr/bin/env python3
"""The desktop measures the wallpaper to choose readable letters. Whatever the scale of the screen, it has to see all of it:
a wallpaper with a dark, a light and a striped part, asked at places on both sides of their borders."""
import os, pathlib, subprocess, sys, tempfile

root = pathlib.Path(__file__).resolve().parents[2]
if len(sys.argv) < 2:
    runs = {s: subprocess.Popen([sys.executable, __file__, s], env=dict(os.environ, QT_SCALE_FACTOR=s, QT_QPA_PLATFORM="offscreen"), stdout=subprocess.PIPE, text=True) for s in ("1", "1.5", "2")}
    bad = 0
    for scale, run in runs.items():
        print(run.communicate()[0], end=""); bad += run.returncode != 0
    sys.exit(bad > 0)

from PySide6.QtCore import QElapsedTimer, QUrl
from PySide6.QtGui import QColor, QGuiApplication, QImage, QPainter
from PySide6.QtQuick import QQuickView

app = QGuiApplication([])
with tempfile.TemporaryDirectory() as at:
    paper = QImage(2560, 1600, QImage.Format.Format_RGB32); paint = QPainter(paper)
    paint.fillRect(0, 0, 1280, 1600, QColor("#101018")); paint.fillRect(1280, 0, 1280, 1600, QColor("#e8e8f0")); paint.fillRect(0, 1200, 2560, 400, QColor("#101018"))
    paint.fillRect(1800, 1360, 400, 12, QColor("#ffffff")); paint.end()
    paper.save(at + "/paper.png")
    shell = root / "profile/airootfs/usr/share/dynos/shell"
    pathlib.Path(at, "Light.qml").write_text(f'''import QtQuick
import "file://{shell}/ground"
import "file://{shell}/look"
Item {{ width: 1280; height: 800
    Look {{ id: theme }}
    GroundView {{ id: view; anchors.fill: parent; look: theme; ready: true; wallpaper: "file://{at}/paper.png" }}
    readonly property bool measured: view.tones !== null
    function told(x: real, y: real): string {{ const f = view.letters(x, y, 80, 28); return (f.dark ? "dark" : "light") + (f.veil > 0 ? " veiled" : "") }} }}''')
    view = QQuickView(); view.setSource(QUrl.fromLocalFile(at + "/Light.qml")); view.show()
    clock = QElapsedTimer(); clock.start(); scene = view.rootObject()
    while scene and not scene.property("measured") and clock.elapsed() < 15000: app.processEvents()
    asked = {(20, 20): "light", (540, 300): "light", (660, 300): "dark", (1190, 20): "dark", (1190, 560): "dark", (1190, 620): "light", (100, 760): "light", (950, 668): "light veiled"}
    heard = {p: scene.told(*p) for p in asked} if scene else {}
    print("OK    " if heard == asked else "FAILED", f"at scale {view.effectiveDevicePixelRatio():g} the letters fit every part of the wallpaper", "" if heard == asked else heard)
    sys.exit(heard != asked)
