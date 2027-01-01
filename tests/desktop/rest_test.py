#!/usr/bin/env python3
"""A window at rest draws nothing: no clock runs, no picture is taken, and what changed once behind the glass is seen in it.
Needs PySide6: python3 tests/desktop/rest_test.py [folder of DynoShell's repo]"""
import os, pathlib, shutil, sys, tempfile, time
os.environ.setdefault("QSG_RHI_BACKEND", "opengl"); os.environ.setdefault("QT_QUICK_BACKEND", "rhi")
from PySide6.QtCore import QObject, QSize, QUrl
from PySide6.QtGui import QGuiApplication, QOffscreenSurface, QOpenGLContext, QSurfaceFormat
from PySide6.QtOpenGL import QOpenGLFramebufferObject
from PySide6.QtQml import QQmlComponent, QQmlEngine
from PySide6.QtQuick import QQuickGraphicsDevice, QQuickRenderControl, QQuickRenderTarget, QQuickWindow, QSGRendererInterface

root = pathlib.Path(__file__).resolve().parents[2]; failed = 0
stage = pathlib.Path(tempfile.mkdtemp(prefix="dynos-rest-"))
shutil.copytree(root / "profile/airootfs/usr/share/dynos/shell", stage / "shell", ignore=shutil.ignore_patterns("dynoshell"))
(stage / "Scene.qml").write_text('''
import QtQuick
import "shell/kit"
import "shell/look"
AppFrame {
    id: frame
    width: 700; height: 400; title: "At rest"; look: Look { id: day }
    property bool tool: true
    property color behind: "#ff0000"
    readonly property point spot: Qt.point(width - 12 - button.width + 8, barHeight / 2)
    property real push: 0
    tools: GlassButton { id: button; look: frame.barLook; text: "Tool"; visible: frame.tool; transform: Translate { x: frame.push } }
    Rectangle { anchors.fill: parent; color: frame.behind }
}
''')
form = QSurfaceFormat(); form.setRenderableType(QSurfaceFormat.OpenGL); form.setVersion(4, 1); form.setProfile(QSurfaceFormat.CoreProfile); form.setDepthBufferSize(24); form.setStencilBufferSize(8); QSurfaceFormat.setDefaultFormat(form)
QQuickWindow.setGraphicsApi(QSGRendererInterface.OpenGL); app = QGuiApplication(sys.argv[:1])
context = QOpenGLContext(); context.setFormat(form); context.create(); surface = QOffscreenSurface(); surface.setFormat(context.format()); surface.create(); context.makeCurrent(surface)
control = QQuickRenderControl(); window = QQuickWindow(control); engine = QQmlEngine(); component = QQmlComponent(engine, QUrl.fromLocalFile(str(stage / "Scene.qml"))); item = component.create()
if item is None: print("FAILED", component.errorString()); sys.exit(1)
item.setParentItem(window.contentItem()); window.setGeometry(0, 0, 700, 400); window.setGraphicsDevice(QQuickGraphicsDevice.fromOpenGLContext(context)); control.initialize()
size = QSize(700, 400); board = QOpenGLFramebufferObject(size, QOpenGLFramebufferObject.CombinedDepthStencil); target = QQuickRenderTarget.fromOpenGLTexture(board.texture(), size); target.setMirrorVertically(True); window.setRenderTarget(target)
asked = [0]
def ask(): asked[0] += 1
control.sceneChanged.connect(ask); control.renderRequested.connect(ask)

def draw(): context.makeCurrent(surface); control.polishItems(); control.beginFrame(); control.sync(); control.render(); control.endFrame()
def live(seconds, always=False):
    """As a window lives: it draws when something asks it to. Returns how often that was."""
    end = time.time() + seconds; n = 0
    while time.time() < end:
        was = asked[0]; app.processEvents(); time.sleep(0.004)
        if always or asked[0] != was or n == 0: draw(); n += 1
    return n
def say(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)
def clocks(): return sum(o.inherits("QQuickFrameAnimation") and o.property("running") for o in item.findChildren(QObject))
def colour():
    p = item.property("spot"); c = board.toImage(True).flipped().pixelColor(int(p.x()), int(p.y())); return c.red(), c.green(), c.blue()

live(1.5, True); say("no clock runs in a window at rest", clocks() == 0, f"{clocks()} run"); n = live(1.0); say("and it draws nothing", n <= 2, f"{n} pictures in a second")
red = colour(); item.setProperty("behind", "#0000ff"); live(1.0); blue = colour()
say("what changes once behind the glass is seen in it", red[0] > red[2] + 5 and blue[2] > blue[0] + 5, f"{red} {blue}")
live(0.6, True); again = colour(); say("and that is its last word", max(abs(a - b) for a, b in zip(blue, again)) <= 2, f"{blue} {again}")
item.setProperty("tool", False); live(0.5); was = asked[0]; item.setProperty("behind", "#00ff00"); n = live(1.0); say("without glass nothing is blurred", n <= 4, f"{n} pictures")
item.setProperty("tool", True); live(1.0); green = colour(); say("glass that comes back shows what is there now", green[1] > green[0] + 5 and green[1] > green[2] + 5, str(green))
shutil.rmtree(stage); print(f"{failed} failed." if failed else "All passed."); sys.stdout.flush(); os._exit(failed > 0)
