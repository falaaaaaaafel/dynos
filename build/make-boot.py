#!/usr/bin/env python3
"""Draws the pictures of the boot screen from the logo: lit and dim, for screens with ordinary and with fine pixels.
Run after a change of assets/logo.svg. Needs PySide6."""
import os, pathlib
os.environ.setdefault("QT_QPA_PLATFORM", "offscreen")
from PySide6.QtCore import QRectF
from PySide6.QtGui import QGuiApplication, QImage, QPainter
from PySide6.QtSvg import QSvgRenderer

ROOT = pathlib.Path(__file__).resolve().parents[1]
OUT = ROOT / "profile/airootfs/usr/share/plymouth/themes/dynos"
app = QGuiApplication([]); logo = QSvgRenderer(str(ROOT / "assets/logo.svg"))
for name, light in (("logo", 1), ("dim", 0.16)):
    for size, suffix in ((120, ""), (240, "-2x")):
        picture = QImage(size, size, QImage.Format_ARGB32); picture.fill(0)
        painter = QPainter(picture); painter.setRenderHint(QPainter.Antialiasing); painter.setOpacity(light); logo.render(painter, QRectF(0, 0, size, size)); painter.end()
        picture.save(str(OUT / f"{name}{suffix}.png"))
