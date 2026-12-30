#!/usr/bin/env python3
"""Draws the wallpapers whose shaders lie beside it. Usage: make.py [NAME ...]   (needs PySide6, and qsb of Qt in the PATH)"""
import os, pathlib, subprocess, sys, tempfile
os.environ["QSG_RHI_BACKEND"] = "opengl"
from PySide6.QtCore import QSize, QUrl
from PySide6.QtGui import QGuiApplication, QOffscreenSurface, QOpenGLContext, QSurfaceFormat
from PySide6.QtOpenGL import QOpenGLFramebufferObject
from PySide6.QtQml import QQmlComponent, QQmlEngine
from PySide6.QtQuick import QQuickGraphicsDevice, QQuickRenderControl, QQuickRenderTarget, QQuickWindow, QSGRendererInterface

here = pathlib.Path(__file__).resolve().parent; out = here.parents[1] / "profile/airootfs/usr/share/backgrounds/dynos"; W, H = 3840, 2400
form = QSurfaceFormat(); form.setRenderableType(QSurfaceFormat.OpenGL); form.setVersion(4, 1); form.setProfile(QSurfaceFormat.CoreProfile); QSurfaceFormat.setDefaultFormat(form)
QQuickWindow.setGraphicsApi(QSGRendererInterface.OpenGL); app = QGuiApplication(sys.argv[:1])
context = QOpenGLContext(); context.create(); surface = QOffscreenSurface(); surface.setFormat(context.format()); surface.create(); context.makeCurrent(surface)
control = QQuickRenderControl(); window = QQuickWindow(control); window.setGeometry(0, 0, W, H); window.setGraphicsDevice(QQuickGraphicsDevice.fromOpenGLContext(context)); control.initialize()
size = QSize(W, H); board = QOpenGLFramebufferObject(size, QOpenGLFramebufferObject.CombinedDepthStencil); target = QQuickRenderTarget.fromOpenGLTexture(board.texture(), size); target.setMirrorVertically(True); window.setRenderTarget(target)
engine = QQmlEngine(); box = pathlib.Path(tempfile.mkdtemp())
for name in sys.argv[1:] or [f.stem for f in sorted(here.glob("*.frag"))]:
    subprocess.run(["qsb", "--glsl", "150", "-o", str(box / f"{name}.qsb"), str(here / f"{name}.frag")], check=True)
    component = QQmlComponent(engine); component.setData(f'import QtQuick\nShaderEffect {{ width: {W}; height: {H}; readonly property size size: Qt.size(width, height); fragmentShader: "{name}.qsb" }}'.encode(), QUrl.fromLocalFile(str(box) + "/"))
    item = component.create(); assert item, component.errorString(); item.setParentItem(window.contentItem())
    for _ in range(2): app.processEvents(); context.makeCurrent(surface); control.polishItems(); control.beginFrame(); control.sync(); control.render(); control.endFrame()
    picture = board.toImage(True).flipped(); picture.convertToFormat(picture.Format.Format_RGB32).save(str(out / f"{name}.jpg"), quality=93); print(name); item.setParentItem(None)
sys.stdout.flush(); os._exit(0)
