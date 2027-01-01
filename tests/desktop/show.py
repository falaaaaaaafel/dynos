#!/usr/bin/env python3
# Draws a part of the desktop in memory, without Quickshell and without a window, and saves pictures of moments
# in time. Usage: show.py SCENE.qml OUT_PREFIX [seconds ...]     (DYNOSHELL=folder of its repo; needs PySide6)
# The scene is an Item with implicitWidth/Height and a function at(t), called before each frame: it plays the user.
import os, pathlib, shutil, sys, tempfile
os.environ.setdefault("QSG_RHI_BACKEND", "opengl")  # as in dynOS; the shaders are baked for it alone
os.environ.setdefault("QT_QUICK_BACKEND", "rhi")    # without a screen Qt takes the painter without shaders, and every picture stays black
from PySide6.QtCore import Q_ARG, QElapsedTimer, QMetaObject, QSize, QTimer, QUrl
from PySide6.QtGui import QGuiApplication, QOffscreenSurface, QOpenGLContext, QSurfaceFormat
from PySide6.QtOpenGL import QOpenGLFramebufferObject
from PySide6.QtQml import QQmlComponent, QQmlEngine
from PySide6.QtQuick import QQuickGraphicsDevice, QQuickRenderControl, QQuickRenderTarget, QQuickWindow, QSGRendererInterface

root = pathlib.Path(__file__).resolve().parents[2]
scene, prefix, times = pathlib.Path(sys.argv[1]).resolve(), sys.argv[2], [float(t) for t in sys.argv[3:]] or [1.0]
stage = pathlib.Path(tempfile.mkdtemp(prefix="dynos-show-"))
shutil.copytree(root / "profile/airootfs/usr/share/dynos/shell", stage / "shell", ignore=shutil.ignore_patterns("dynoshell"))
shell = pathlib.Path(os.environ["DYNOSHELL"])
for part in ("components/theme", "components/layout", "components/data", "assets/ui-shaders", "assets/icon-styles", "assets/icons"):
    shutil.copytree(shell / part, stage / "shell/dynoshell" / part)
shutil.copytree(scene.parent, stage / "scenes")
(stage / "wallpapers").symlink_to(root / "profile/airootfs/usr/share/backgrounds/dynos")
for app_parts in root.glob("packages/apps/*/qml"):  # the apps of dynOS, where they are installed: ../../shell/kit works
    shutil.copytree(app_parts, stage / "apps" / app_parts.parent.name)

form = QSurfaceFormat(); form.setRenderableType(QSurfaceFormat.OpenGL); form.setVersion(4, 1); form.setProfile(QSurfaceFormat.CoreProfile)
form.setDepthBufferSize(24); form.setStencilBufferSize(8); QSurfaceFormat.setDefaultFormat(form)
QQuickWindow.setGraphicsApi(QSGRendererInterface.OpenGL)
app = QGuiApplication(sys.argv[:1]); failed = []
if sys.platform == "darwin":  # no icon in the Dock of this computer
    import ctypes, ctypes.util
    objc = ctypes.CDLL(ctypes.util.find_library("objc")); objc.objc_getClass.restype = objc.sel_registerName.restype = objc.objc_msgSend.restype = ctypes.c_void_p
    objc.objc_msgSend.argtypes = [ctypes.c_void_p, ctypes.c_void_p]; me = objc.objc_msgSend(objc.objc_getClass(b"NSApplication"), objc.sel_registerName(b"sharedApplication"))
    objc.objc_msgSend.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_long]; objc.objc_msgSend(me, objc.sel_registerName(b"setActivationPolicy:"), 2)
context = QOpenGLContext(); context.setFormat(form); context.create()
surface = QOffscreenSurface(); surface.setFormat(context.format()); surface.create(); context.makeCurrent(surface)
control = QQuickRenderControl(); window = QQuickWindow(control); engine = QQmlEngine()
def warn(all):
    for w in all:
        failed.append(w); print("WARNING", w.toString().replace(str(stage), ""))
engine.warnings.connect(warn)
component = QQmlComponent(engine, QUrl.fromLocalFile(str(stage / "scenes" / scene.name)))
item = component.create()
if item is None:
    print(component.errorString().replace(str(stage), "")); shutil.rmtree(stage); sys.exit(1)
SCALE = float(os.environ.get("SCALE", "1"))
w, h = int(item.property("implicitWidth")), int(item.property("implicitHeight"))
item.setParentItem(window.contentItem()); item.setWidth(w); item.setHeight(h); window.setGeometry(0, 0, w, h); window.contentItem().setWidth(w); window.contentItem().setHeight(h)
window.setGraphicsDevice(QQuickGraphicsDevice.fromOpenGLContext(context)); control.initialize()
size = QSize(int(w * SCALE), int(h * SCALE)); board = QOpenGLFramebufferObject(size, QOpenGLFramebufferObject.CombinedDepthStencil)
target = QQuickRenderTarget.fromOpenGLTexture(board.texture(), size); target.setDevicePixelRatio(SCALE); target.setMirrorVertically(True); window.setRenderTarget(target)

clock = QElapsedTimer(); left = list(times); frames = 0
def tick():
    global frames
    if not clock.isValid(): clock.start()
    frames += 1; t = clock.elapsed() / 1000
    QMetaObject.invokeMethod(item, "at", Q_ARG("QVariant", t))
    context.makeCurrent(surface); control.polishItems(); control.beginFrame(); control.sync(); control.render(); control.endFrame()
    if left and t >= left[0]:
        picture = board.toImage(True)
        picture.flipped().convertToFormat(picture.Format.Format_RGB32).save(f"{prefix}-{left.pop(0):.2f}.png")
        if not left:
            print(f"{frames} frames in {t:.2f} s"); app.quit()
timer = QTimer(); timer.timeout.connect(tick); timer.start(8)
QTimer.singleShot(int((times[-1] + 15) * 1000), app.quit)
app.exec(); timer.stop(); shutil.rmtree(stage)
sys.stdout.flush(); os._exit(1 if left or failed else 0)
