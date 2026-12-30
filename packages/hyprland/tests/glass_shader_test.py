#!/usr/bin/env python3
# Draws the glass of the compositor (dynos/acrylicfinish.frag) without a compositor and measures it: is text on it readable
# whatever is behind, is everything beside the pane left as it was, and does light bend at the edge?
# Usage: glass_shader_test.py HYPRLAND/src/render/shaders/glsl [picture.png]   Needs PySide6 and OpenGL 3.3.
import math, os, re, sys, ctypes
from PySide6.QtCore import QSize, Qt
from PySide6.QtGui import (QColor, QGuiApplication, QImage, QOffscreenSurface, QOpenGLContext, QPainter, QSurfaceFormat, QVector2D, QVector4D)
from PySide6.QtOpenGL import QOpenGLFramebufferObject, QOpenGLShader, QOpenGLShaderProgram, QOpenGLTexture, QOpenGLVersionFunctionsFactory, QOpenGLVersionProfile, QOpenGLVertexArrayObject

here = os.path.dirname(os.path.abspath(__file__)); folders = [here + "/../dynos", sys.argv[1]]
failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, seen)

def read(name):
    for f in folders:
        if os.path.exists(f"{f}/{name}"): return open(f"{f}/{name}", encoding="utf-8").read()
    raise FileNotFoundError(name)
def whole(name, cm, done):
    if name == "defines.h": return "\n".join(f"#define USE_{n} {int(n == 'CM' and cm)}" for n in "RGBA DISCARD TINT ROUNDING CM TONEMAP SDR_MOD BLUR ICC MIRROR MOTION_BLUR BLUR_MATTE ALT_TONEMAP".split()) if name not in done and not done.add(name) else ""
    return re.sub(r'^\s*#include "([^"]+)".*$', lambda m: whole(m[1], cm, done), read(name), flags=re.M)

form = QSurfaceFormat(); form.setVersion(3, 3); form.setProfile(QSurfaceFormat.CoreProfile); QSurfaceFormat.setDefaultFormat(form)
app = QGuiApplication([]); ctx = QOpenGLContext(); ctx.create(); off = QOffscreenSurface(); off.create(); assert ctx.makeCurrent(off)
gl = ctx.functions()

# ---- the shape of the pane, as Newton::paneOf gives it (Optics.js is the same and is what Python can run)
from PySide6.QtQml import QJSEngine
js = QJSEngine(); base = here + "/../../../profile/airootfs/usr/share/dynos/shell/physics/"
def script(p): return re.sub(r"^\.(pragma|import).*$", "", open(base + p, encoding="utf-8").read(), flags=re.M)
r = js.evaluate("var Newton=(function(){" + script("Newton.js") + "; return {world: world}})();" + script("Optics.js")); assert not r.isError(), r.toString()
def pane(half): p = js.evaluate(f"paneOf({half})"); return p.property("reach").toNumber(), [(p.property("slope").property(i).toNumber(), p.property("rise").property(i).toNumber()) for i in range(32)]
CAP = js.evaluate("capillary()").toNumber(); WIDE = 2 * CAP * math.sin(math.radians(34))

W, H, SCALE = 1000, 300, 2
desk = QImage(W, H, QImage.Format_RGBA8888); desk.fill(Qt.black); p = QPainter(desk)
p.fillRect(250, 0, 250, H, Qt.white)
for i in range(18): p.fillRect(500 + i * 14, 0, 14, H, Qt.white if i % 2 else Qt.black)
for i in range(120): p.fillRect(750 + i % 10 * 25, i // 10 * 25, 25, 25, QColor.fromHslF((i * 7 % 40) / 40, 1, 0.5))
p.end()
soft = desk.scaled(W // 16, H // 16, Qt.IgnoreAspectRatio, Qt.SmoothTransformation).scaled(W, H, Qt.IgnoreAspectRatio, Qt.SmoothTransformation).convertToFormat(QImage.Format_RGBA8888)
def texture(im):
    t = QOpenGLTexture(QOpenGLTexture.Target2D); t.setFormat(QOpenGLTexture.RGBA8_UNorm); t.setSize(W, H); t.setMipLevels(1); t.allocateStorage(); t.setData(QOpenGLTexture.RGBA, QOpenGLTexture.UInt8, im.constBits())
    t.setMinMagFilters(QOpenGLTexture.Linear, QOpenGLTexture.Linear); t.setWrapMode(QOpenGLTexture.ClampToEdge); return t
sharpT, softT = texture(desk), texture(soft); vao = QOpenGLVertexArrayObject(); vao.create(); vao.bind()
lin = lambda v: v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
one = [0, 0, 0, 0]

def build(cm):
    code = whole("acrylicfinish.frag", cm, set()); code = re.sub(r"^\s*(#version|#extension|precision).*$", "", code, flags=re.M)
    pr = QOpenGLShaderProgram()
    assert pr.addShaderFromSourceCode(QOpenGLShader.Vertex, "#version 330 core\nout vec2 v_texcoord;\nvoid main(){vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1);v_texcoord=p;gl_Position=vec4(p*2.-1.,0,1);}"), pr.log()
    good = pr.addShaderFromSourceCode(QOpenGLShader.Fragment, "#version 330 core\n" + code) and pr.link()
    ok(f"the shader compiles {'with' if cm else 'without'} colour management", good, "" if good else pr.log()[:800]); return pr if good else None

def draw(pr, box, dark, radius=13, contrast=7, clear=1.0):
    fbo = QOpenGLFramebufferObject(QSize(W, H)); fbo.bind(); gl.glViewport(0, 0, W, H); pr.bind()
    gl.glActiveTexture(0x84C0); softT.bind(); gl.glActiveTexture(0x84C1); sharpT.bind()
    half = min(box[2], box[3]) / 2 / SCALE; reach, at = pane(half); body = lin(0x18 / 255 if dark else 0xfb / 255)
    for n, v in {"tex": 0, "sharpTex": 1, "acrylicEnabled": 1, "acrylicTransferFunction": 9}.items(): pr.setUniformValue1i(n, v)
    for n, v in {"acrylicRadius": radius * SCALE, "acrylicRoundingPower": 3.022, "acrylicStrength": 1, "acrylicLuminanceScale": 1, "noise": 0, "brightness": 1}.items(): pr.setUniformValue1f(n, v)
    pr.setUniformValue("acrylicExtent", QVector4D(*box)); pr.setUniformValue("acrylicTint", QVector4D(body, body, body, 0.9 - 0.75 * clear))
    pr.setUniformValue("glassMeasures", QVector4D(reach * SCALE, CAP * SCALE, 5 * SCALE, WIDE * SCALE)); pr.setUniformValue("glassLook", QVector4D(lin(0xf5 / 255 if dark else 0x1d / 255), contrast, 1, 22 * SCALE))
    for i, (s, t) in enumerate(at): pr.setUniformValue(f"glassPane[{i}]", QVector2D(s, t * SCALE))
    gl.glDrawArrays(5, 0, 4); im = fbo.toImage(False).convertToFormat(QImage.Format_RGBA8888); fbo.release(); return im
def light(c): return 0.2126 * lin(c.redF()) + 0.7152 * lin(c.greenF()) + 0.0722 * lin(c.blueF())

pr = build(False); build(True)
if pr:
    out = QImage(W, 2 * H, QImage.Format_RGBA8888); q = QPainter(out)
    for dark in (False, True):
        ink = lin(0xf5 / 255 if dark else 0x1d / 255); kept = True; shown = desk.copy(); s = QPainter(shown)
        for i, over in enumerate(("black", "white", "bars", "colours")):
            box = (25 + i * 250, 40, 200, 220); im = draw(pr, box, dark); s.drawImage(box[0] - 20, 0, im, box[0] - 20, 0, 240, H)
            worst = min((max(l, ink) + 0.05) / (min(l, ink) + 0.05) for y in range(box[1] + 12, box[1] + 208, 3) for x in range(box[0] + 12, box[0] + 188, 3) for l in [light(im.pixelColor(x, y))])
            ok(f"text on {'dark' if dark else 'light'} glass over {over} has a contrast of 7", worst >= 6.8, f"{worst:.2f}")
            kept &= all(im.pixel(x, y) == desk.pixel(x, y) for y in range(0, H, 7) for x in range(0, W, 5) if not (box[0] - 1 <= x <= box[0] + 200 and box[1] - 1 <= y <= box[1] + 220))
        ok("beside the pane every pixel is as it was", kept); s.end(); q.drawImage(0, H * dark, shown)
    # Where the edge is steep, a bar seen through the glass must not be where it is without it.
    box = (525, 40, 200, 220); im = draw(pr, box, False, contrast=1); moved = sum(abs(light(im.pixelColor(x, 150)) - light(desk.pixelColor(x, 150))) > 0.3 for x in range(526, 546))
    ok("the edge bends light", moved >= 4, f"{moved} of 20 pixels")
    q.end()
    if len(sys.argv) > 2: out.save(sys.argv[2])
print("Some tests failed." if failed else "All passed."); sys.stdout.flush(); os._exit(failed > 0)
