"""Stands in for DynoShell's tests/harness/qt_runner.py: the same harness, drawn by the graphics card into memory, with a
picture of every step once it has settled. usage: photo_runner.py IMPORT_PATH QML_FILE TIMEOUT; PHOTOS=folder, SCALE=2"""
import os, sys
os.environ.setdefault("QSG_RHI_BACKEND", "opengl"); os.environ.setdefault("QT_QUICK_BACKEND", "rhi")
from PySide6.QtCore import QElapsedTimer, QEvent, QPointF, QSize, Qt, QTimer, QUrl, qInstallMessageHandler
from PySide6.QtGui import QGuiApplication, QKeyEvent, QMouseEvent, QOffscreenSurface, QOpenGLContext, QSurfaceFormat
from PySide6.QtOpenGL import QOpenGLFramebufferObject
from PySide6.QtQml import QQmlComponent, QQmlEngine
from PySide6.QtQuick import QQuickGraphicsDevice, QQuickRenderControl, QQuickRenderTarget, QQuickWindow, QSGRendererInterface

qInstallMessageHandler(lambda mode, context, message: print(f"{mode.name[2].upper()}|{(context.file or '').split('/')[-1]}:{context.line}|{message}", flush=True))
form = QSurfaceFormat(); form.setVersion(4, 1); form.setProfile(QSurfaceFormat.CoreProfile); form.setDepthBufferSize(24); form.setStencilBufferSize(8); QSurfaceFormat.setDefaultFormat(form)
QQuickWindow.setGraphicsApi(QSGRendererInterface.OpenGL)
app = QGuiApplication(sys.argv[:1])
if sys.platform == "darwin":  # no icon in the Dock of this computer
    import ctypes, ctypes.util
    objc = ctypes.CDLL(ctypes.util.find_library("objc")); objc.objc_getClass.restype = objc.sel_registerName.restype = objc.objc_msgSend.restype = ctypes.c_void_p
    objc.objc_msgSend.argtypes = [ctypes.c_void_p, ctypes.c_void_p]; me = objc.objc_msgSend(objc.objc_getClass(b"NSApplication"), objc.sel_registerName(b"sharedApplication"))
    objc.objc_msgSend.argtypes = [ctypes.c_void_p, ctypes.c_void_p, ctypes.c_long]; objc.objc_msgSend(me, objc.sel_registerName(b"setActivationPolicy:"), 2)
context = QOpenGLContext(); context.setFormat(form); context.create(); surface = QOffscreenSurface(); surface.setFormat(context.format()); surface.create(); context.makeCurrent(surface)
control = QQuickRenderControl(); window = QQuickWindow(control); engine = QQmlEngine(); engine.addImportPath(sys.argv[1])
component = QQmlComponent(engine, QUrl.fromLocalFile(sys.argv[2])); root = component.create()
if root is None:
    print("E|load|" + component.errorString(), flush=True); sys.exit(3)
scale = float(os.environ.get("SCALE", "2")); w, h = int(root.property("width")), int(root.property("height"))
root.setParentItem(window.contentItem()); window.setGeometry(0, 0, w, h); window.contentItem().setSize(QSize(w, h).toSizeF())
window.setGraphicsDevice(QQuickGraphicsDevice.fromOpenGLContext(context)); control.initialize()
size = QSize(int(w * scale), int(h * scale)); board = QOpenGLFramebufferObject(size, QOpenGLFramebufferObject.CombinedDepthStencil)
target = QQuickRenderTarget.fromOpenGLTexture(board.texture(), size); target.setDevicePixelRatio(scale); target.setMirrorVertically(True); window.setRenderTarget(target)
QGuiApplication.sendEvent(window, QEvent(QEvent.Type.WindowActivate))

def move(x, y, kind=QEvent.Type.MouseMove, button=Qt.MouseButton.NoButton, held=Qt.MouseButton.NoButton):
    QGuiApplication.sendEvent(window, QMouseEvent(kind, QPointF(x, y), QPointF(x, y), button, held, Qt.KeyboardModifier.NoModifier))
def click(x, y):
    move(x, y); left = Qt.MouseButton.LeftButton
    move(x, y, QEvent.Type.MouseButtonPress, left, left); move(x, y, QEvent.Type.MouseButtonRelease, left)
root.pointerRequested.connect(move); root.clickRequested.connect(click)
if root.metaObject().indexOfSignal("keyWanted(int,QString)") >= 0:
    root.keyWanted.connect(lambda key, text: [QGuiApplication.sendEvent(window.activeFocusItem() or window, QKeyEvent(kind, key, Qt.KeyboardModifier.NoModifier, text)) for kind in (QEvent.Type.KeyPress, QEvent.Type.KeyRelease)])

done, clock = 0, QElapsedTimer(); clock.start()
def tick():
    global done
    step = root.property("stepIndex")
    if step > done:  # the board still holds the last frame of the step before
        context.makeCurrent(surface); board.toImage(False).save(os.path.join(os.environ["PHOTOS"], f"{done:02d}.png")); done = step
    context.makeCurrent(surface); control.polishItems(); control.beginFrame(); control.sync(); control.render(); control.endFrame()
    if clock.elapsed() > int(sys.argv[3]) * 1000:
        print("TIMEOUT", flush=True); app.exit(4)
timer = QTimer(); timer.setInterval(16); timer.setTimerType(Qt.TimerType.PreciseTimer); timer.timeout.connect(tick); timer.start()
root.finished.connect(lambda: QTimer.singleShot(50, app.quit)); sys.exit(app.exec())
