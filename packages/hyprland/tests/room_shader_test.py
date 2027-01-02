#!/usr/bin/env python3
# Draws an app into its window with the compositor's own shader (surface.frag) and counts what the round corners take off it,
# without and with the room around it (dynos/Room.hpp). Usage: room_shader_test.py HYPRLAND/src/render/shaders/glsl [picture.png]
# Needs PySide6 and OpenGL 3.3.
import math, re, sys
from PySide6.QtCore import QRectF, QSize, Qt
from PySide6.QtGui import QColor, QFont, QGuiApplication, QImage, QOffscreenSurface, QOpenGLContext, QPainter, QPainterPath, QSurfaceFormat, QVector2D, QVector4D
from PySide6.QtOpenGL import QOpenGLFramebufferObject, QOpenGLShader, QOpenGLShaderProgram, QOpenGLTexture, QOpenGLVertexArrayObject

failed, folder = 0, sys.argv[1]
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, seen)
used = {"RGBA", "ROUNDING", "ROOM"}
def whole(name, done):
    if name == "defines.h": return "\n".join(f"#define USE_{n} {int(n in used)}" for n in "RGBA DISCARD TINT ROUNDING CM TONEMAP SDR_MOD BLUR ICC MIRROR MOTION_BLUR BLUR_MATTE ALT_TONEMAP BLUR_PROPORTIONAL BLUR_ALPHA_MASK ROOM".split())
    if name in done: return ""
    done.add(name); return re.sub(r'^\s*#include "([^"]+)".*$', lambda m: whole(m[1], done), open(f"{folder}/{name}", encoding="utf-8").read(), flags=re.M)

form = QSurfaceFormat(); form.setVersion(3, 3); form.setProfile(QSurfaceFormat.CoreProfile); QSurfaceFormat.setDefaultFormat(form)
app = QGuiApplication([]); ctx = QOpenGLContext(); ctx.create(); off = QOffscreenSurface(); off.create(); assert ctx.makeCurrent(off)
gl = ctx.functions(); vao = QOpenGLVertexArrayObject(); vao.create(); vao.bind()
code = re.sub(r"^\s*(#version|#extension|precision).*$", "", whole("surface.frag", set()), flags=re.M)
program = QOpenGLShaderProgram()
program.addShaderFromSourceCode(QOpenGLShader.Vertex, "#version 330 core\nuniform vec4 part;\nuniform vec4 box;\nout vec2 v_texcoord;\nvoid main(){vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1);v_texcoord=mix(part.xy,part.zw,p);gl_Position=vec4(mix(box.xy,box.zw,p)*2.-1.,0,1);}")
good = program.addShaderFromSourceCode(QOpenGLShader.Fragment, "#version 330 core\n" + code) and program.link(); ok("the shader compiles", good, "" if good else program.log()[:900])
if not good: sys.exit(1)

W, H, POWER = 420, 260, 3.022
picture = QImage(W, H, QImage.Format_RGBA8888); picture.fill(QColor("#f4f4f2")); p = QPainter(picture); p.setFont(QFont("Helvetica", 10))
p.fillRect(0, 0, W, 34, QColor("#dfe5ec")); p.fillRect(0, H - 22, W, 22, QColor("#e9e9e7")); p.fillRect(0, H - 23, W, 1, QColor("#b8b8b8")); p.fillRect(0, 34, 110, H - 57, QColor("#e6e8ea"))
p.setPen(QColor("#303030")); p.drawText(4, H - 6, "Page 1 of 1"); p.drawText(W - 34, H - 6, "100%"); p.drawText(4, 14, "File  Edit"); p.end()
# Every pixel at the edge of the app is its own colour, so none can be taken for another.
marked = picture.copy()
for x in range(W):
    for y in list(range(12)) + list(range(H - 12, H)): marked.setPixelColor(x, y, QColor(x % 256, y % 256, 90 + (x >> 8) * 40))
for y in range(H):
    for x in list(range(12)) + list(range(W - 12, W)): marked.setPixelColor(x, y, QColor(x % 256, y % 256, 90 + (x >> 8) * 40))

def texture(im):
    t = QOpenGLTexture(QOpenGLTexture.Target2D); t.setFormat(QOpenGLTexture.RGBA8_UNorm); t.setSize(im.width(), im.height()); t.setMipLevels(1); t.allocateStorage(); t.setData(QOpenGLTexture.RGBA, QOpenGLTexture.UInt8, im.constBits())
    t.setMinMagFilters(QOpenGLTexture.Linear, QOpenGLTexture.Linear); t.setWrapMode(QOpenGLTexture.ClampToEdge); return t
def draw(im, room, scale=1):
    """As ElementRenderer.cpp: the box grows by the room, the place in the texture by as many pixels, and stops at the last."""
    w, h, r = im.width(), im.height(), round(room * scale); size = (w + 2 * r, h + 2 * r); t = texture(im)
    fbo = QOpenGLFramebufferObject(QSize(*size)); fbo.bind(); t.bind(0) # after the canvas: making one takes the texture away
    gl.glViewport(0, 0, *size); gl.glClearColor(0, 0, 0, 0); gl.glClear(0x4000); program.bind()
    reach = 32 * scale * (1 - math.sqrt(.5)) / (1 - 2 ** (-1 / POWER))
    program.setUniformValue1i("tex", 0); program.setUniformValue1f("alpha", 1.0); program.setUniformValue1f("radius", reach - 1); program.setUniformValue1f("roundingPower", POWER)
    program.setUniformValue("topLeft", QVector2D(0, 0)); program.setUniformValue("fullSize", QVector2D(*size)); program.setUniformValue("box", QVector4D(0, 0, 1, 1))
    program.setUniformValue("part", QVector4D(-r / w, -r / h, 1 + r / w, 1 + r / h))
    program.setUniformValue("uvRoom", QVector2D(max(r, 1) / w, max(r, 1) / h))
    program.setUniformValue("uvEdges", QVector4D(.5 / w, .5 / h, 1 - .5 / w, 1 - .5 / h) if r else QVector4D(0, 0, 0, 0))
    gl.glDrawArrays(5, 0, 4); gl.glFinish(); out = fbo.toImage(False).convertToFormat(QImage.Format_RGBA8888); fbo.release(); return out, r
def cut(im, out, r):
    lost = 0
    for y in range(im.height()):
        for x in range(im.width()):
            if x >= 60 and x < im.width() - 60 or y >= 60 and y < im.height() - 60: continue
            a, b = im.pixelColor(x, y), out.pixelColor(x + r, y + r)
            lost += b.alpha() < 250 or max(abs(a.red() - b.red()), abs(a.green() - b.green()), abs(a.blue() - b.blue())) > 3
    return lost

for scale in (1, 2):
    app_now = marked if scale == 1 else marked.scaled(W * 2, H * 2, Qt.IgnoreAspectRatio, Qt.FastTransformation).convertToFormat(QImage.Format_RGBA8888)
    before = cut(app_now, *draw(app_now, 0, scale)); out, r = draw(app_now, 10, scale); after = cut(app_now, out, r)
    ok(f"at scale {scale}: pixels of the app that the corners take without the room", before > 100, before); ok(f"at scale {scale}: with it", after == 0, after)
    # A page of words that goes on below the window, a list beside it, and a scroll bar's line: the paper goes on, the words do not.
    w, h, s = W * scale, H * scale, scale; page = QImage(w, h, QImage.Format_RGBA8888); page.fill(QColor("#ffffff")); p = QPainter(page); p.setRenderHint(QPainter.TextAntialiasing); p.scale(s, s)
    p.fillRect(0, 0, 130, H, QColor("#e6e8ea")); f = QFont("Helvetica"); f.setPixelSize(17); p.setFont(f); p.setPen(QColor("#101010"))
    for i in range(20): p.drawText(134, 12 + 21 * i, "What goes up must come down, says the apple to the tree."); p.drawText(1, 12 + 21 * i, "Apples and pears")
    p.end(); out, r = draw(page, 10, scale); grey = lambda x, y: out.pixelColor(x, y).red()
    ink = lambda d: sum(255 - grey(x, h + r + int(d * s)) for x in range(r + 175 * s, r + 370 * s)) / (195 * s * 239); cut_through = ink(-1)
    near = [ink(d) for d in (0, 2, 4, 6, 9.5)]
    ok(f"at scale {scale}: words that the edge cuts dissolve on the way outward", cut_through > .15 and near[0] > .8 * cut_through and all(a >= b - .002 for a, b in zip(near, near[1:])) and near[3] < .004 and near[4] < .002, [round(v, 4) for v in [cut_through] + near])
    line = [next((x for x in range(r + 100 * s, r + 160 * s) if grey(x, h + r + int(d * s)) > 243), 0) / s - 10 for d in (7, 9)]
    ok(f"at scale {scale}: the line between two papers stays where it is", all(abs(x - 130) <= 4.5 for x in line), line)
    side = [grey(int(r - d * s), y) for d in (7, 9) for y in range(r + 60 * s, r + 200 * s, 3)]; ok(f"at scale {scale}: at the side too", all(abs(v - 230) <= 4 for v in side), (min(side), max(side)))
    two = QImage(w, h, QImage.Format_RGBA8888); two.fill(QColor("#ffffff")); p = QPainter(two); p.fillRect(0, 0, 130 * s, h, QColor("#e6e8ea")); p.end(); out, r = draw(two, 10, scale)
    line = [next((x for x in range(r + 100 * s, r + 160 * s) if out.pixelColor(x, h + r + int(d * s)).red() > 243), 0) / s - 10 for d in (1, 3, 5, 7, 9)]
    ok(f"at scale {scale}: and without words to the pixel", all(abs(x - 130) <= 1 for x in line), line)
    plain = QImage(w, h, QImage.Format_RGBA8888); plain.fill(QColor("#3a6ea5")); out, r = draw(plain, 10, scale)
    ok(f"at scale {scale}: one colour goes on as it is", all(abs(out.pixelColor(x, y).green() - 0x6e) <= 1 for x in range(0, w + 2 * r, 5) for y in range(0, h + 2 * r, 5) if out.pixelColor(x, y).alpha() == 255))
    out = draw(page, 10, scale)[0]; w, h = out.width(), out.height() # where it is only paper, no letter may be left as a line
    left = [min(c.redF(), c.greenF(), c.blueF()) for y in (2 * scale, h - 1 - 2 * scale) for c in (out.pixelColor(x, y) for x in range(40 * scale, w - 40 * scale))]
    ok(f"at scale {scale}: and nothing of them is drawn out into a line", min(left) > .86, round(min(left), 2))
    if len(sys.argv) > 2: out.save(sys.argv[2].replace(".png", f"-words-{scale}.png"))
    # Tabs that begin two dots below the edge, as in Firefox: above them goes on what is there, and not the tab. A single line at the edge is no paper.
    for name, strip, line in (("tabs near the edge leave what is above them", 2, None), ("a hairline at the edge is not drawn out", 0, "#404040")):
        page = QImage(w, h, QImage.Format_RGBA8888); page.fill(QColor("#ffffff")); p = QPainter(page); p.setRenderHint(QPainter.Antialiasing); p.scale(s, s)
        if strip: p.setBrush(QColor("#dcdce0")); p.setPen(QColor("#b0b0b4")); p.drawRoundedRect(QRectF(93.5, strip + .5, 150, 25), 12, 12)
        else: p.fillRect(0, 0, W, 1, QColor(line))
        p.end(); out, r = draw(page, 10, scale); rows = range(0, r - s) if strip else range(0, 2 * s)
        dark = min(out.pixelColor(x, y).red() for y in rows for x in range(50 * s, out.width() - 50 * s)); ok(f"at scale {scale}: {name}", dark > 252, dark)
    # A browser: the strip with its tabs, a bar with round corners that reach the edge, a hairline, and the page. Each goes on beside itself, and
    # where one ends and the next begins there is no smear.
    for name, strip, bar, line in (("dark", "#39393c", "#242425", "#4a4a4c"), ("light", "#d4d4d9", "#f4f4f6", "#c9c9ce")):
        page = QImage(W * s, H * s, QImage.Format_RGBA8888); page.fill(QColor(strip)); p = QPainter(page); p.setRenderHint(QPainter.Antialiasing); p.scale(s, s); p.setPen(Qt.NoPen)
        p.setBrush(QColor(bar)); p.drawRoundedRect(QRectF(0, 70, W, 60), 8, 8); p.fillRect(0, 90, W, 30, QColor(bar)); p.fillRect(0, 119, W, 1, QColor(line)); p.fillRect(0, 120, W, H - 120, QColor("#ffffff")); p.end()
        out, r = draw(page, 10, scale); sides = [*range(0, r), *range(out.width() - r, out.width())]
        uneven = lambda y: max(max(v) - min(v) for v in zip(*((c.red(), c.blue()) for c in (out.pixelColor(x, y) for x in sides))))
        odd = {y // s - 10 for y in range(r + 50 * s, r + 150 * s) if uneven(y) > 4}; ok(f"at scale {scale}: beside a {name} browser there is no smear", len(odd) == 0, sorted(odd))
        ends = [out.pixelColor(x, r + y * s).red() for x in sides for y in (60, 100)]; ok(f"at scale {scale}: and each part has its own colour there", max(abs(a - QColor(c).red()) for a, c in zip(ends, (strip, bar) * len(sides))) <= 2)
        gone = sum(abs(out.pixelColor(x, r + 119 * s).red() - QColor(line).red()) > 3 for x in sides); ok(f"at scale {scale}: and its hairline goes on to the end of the window", gone == 0, gone)
        if len(sys.argv) > 2: out.save(sys.argv[2].replace(".png", f"-browser-{name}-{scale}.png"))
    # A bubble with its shadow and a round button close to the side: beside itself goes on what is at the edge, and not what stands before it.
    for name, strip, bar, bubble in (("dark", "#39393c", "#242425", "#a8c7fa"), ("light", "#d4d4d9", "#f4f4f6", "#3a5f9a")):
        page = QImage(W * s, H * s, QImage.Format_RGBA8888); page.fill(QColor(strip)); p = QPainter(page); p.setRenderHint(QPainter.Antialiasing); p.scale(s, s); p.setPen(Qt.NoPen)
        p.fillRect(0, 40, W, 40, QColor(bar)); p.fillRect(0, 79, W, 1, QColor("#808084")); p.fillRect(0, 80, W, H - 80, QColor("#ffffff")); p.setBrush(QColor("#45464f")); p.drawEllipse(QRectF(W - 39.5, 43.5, 33, 33))
        for i in range(6): p.setBrush(QColor(0, 0, 0, 5)); p.drawRoundedRect(QRectF(W - 163 - i * .7, 90 - i * .7, 160 + i * 1.4, 110 + i * 1.4), 10 + i, 10 + i)
        p.setBrush(QColor(bubble)); p.drawRoundedRect(QRectF(W - 163, 90, 160, 110), 10, 10); p.end(); out, r = draw(page, 10, scale); edge = W * s - 1
        far = lambda a, b: max(abs(a.red() - b.red()), abs(a.green() - b.green()), abs(a.blue() - b.blue()))
        odd = {y // s for y in range(36 * s, 216 * s) for d in (3, 5, 7, 9) if far(out.pixelColor(r + edge + d * s, r + y), page.pixelColor(edge, y)) > 12 and min(abs(y / s - e) for e in (40, 79.5)) > 1.6}
        ok(f"at scale {scale}: a bubble and a button near the side of a {name} browser leave no stain", not odd, sorted(odd))
    # A bubble closer still, in a deeper shadow; and the line that marks a chosen row, which is no page.
    page = QImage(W * s, H * s, QImage.Format_RGBA8888); page.fill(QColor("#ffffff")); p = QPainter(page); p.setRenderHint(QPainter.Antialiasing); p.scale(s, s); p.setPen(Qt.NoPen); p.fillRect(0, 0, W, 60, QColor("#242425"))
    for i in range(7): p.setBrush(QColor(0, 0, 0, 5)); p.drawRoundedRect(QRectF(W - 162 - i * .5, 66 - i * .5, 159.5 + i, 130 + i), 10, 10)
    p.setBrush(QColor("#aac7ff")); p.drawRoundedRect(QRectF(W - 162, 66, 159.5, 130), 10, 10); p.fillRect(0, 100, 2, 40, QColor("#0a84ff")); p.end(); out, r = draw(page, 10, scale); edge = W * s - 1
    odd = sorted({y // s for y in range(64 * s, 220 * s) for d in (3, 5, 7, 9) if abs(out.pixelColor(r + edge + d * s, r + y).red() - page.pixelColor(edge, y).red()) > 10}); ok(f"at scale {scale}: nor does one that almost touches the side", not odd, odd)
    blue = sum(out.pixelColor(r - 6 * s, r + y).red() < 200 for y in range(95 * s, 145 * s)) / s; ok(f"at scale {scale}: the line of a chosen row is not drawn out", blue == 0, blue)
    # Large letters that the edge cuts go on as they are: to dissolve them took turns from dot to dot, which were stripes.
    page = QImage(W * s, H * s, QImage.Format_RGBA8888); page.fill(QColor("#ffffff")); p = QPainter(page); p.setRenderHint(QPainter.TextAntialiasing); p.scale(s, s); f = QFont("Helvetica"); f.setPixelSize(92); f.setBold(True); p.setFont(f); p.setPen(QColor("#202022"))
    p.drawText(60, H + 28, "Aa Hn"); p.end(); out, r = draw(page, 10, scale); rows = [[out.pixelColor(r + x, r + H * s - 1 + d * s).red() for x in range(50 * s, W * s - 50 * s)] for d in (0, 3, 6, 9)]
    stripes = [sum(abs(a - b) > 90 for a, b in zip(rows[0], row)) / s for row in rows[1:]]; turns = [sum((a > 140) != (b > 140) for a, b in zip(row, row[1:])) for row in rows]
    ok(f"at scale {scale}: large letters go on without stripes", max(stripes) <= 11 and max(turns) <= turns[0] + 2, (stripes, turns)) # a bowl that has only just begun dissolves
    if len(sys.argv) > 2: out.save(sys.argv[2].replace(".png", f"-large-{scale}.png"))
# Apps that round their own corners leave a hole there; one that is see-through all over is left as it is.
def own_corners(round_by, see=1.0):
    im = QImage(W, H, QImage.Format_RGBA8888_Premultiplied); im.fill(Qt.transparent); p = QPainter(im); p.setRenderHint(QPainter.Antialiasing); path = QPainterPath(); path.addRoundedRect(0, 0, W, H, round_by, round_by); p.setClipPath(path)
    p.setOpacity(see); p.fillRect(0, 0, W, 40, QColor("#c04040")); p.fillRect(0, 40, W, H - 40, QColor("#4060c0")); p.end(); return im
def holes(out, r, least):
    n = 0; w, h = out.width(), out.height(); e = 45.73 - 1
    for y in range(h):
        for x in range(w):
            dx, dy = max(e - min(x + .5, w - x - .5), 0), max(e - min(y + .5, h - y - .5), 0)
            if (dx ** POWER + dy ** POWER) ** (1 / POWER) < e - 2: n += out.pixelColor(x, y).alpha() < least
    return n
for by in (8, 12, 15):
    out, r = draw(own_corners(by), 10); n = holes(out, r, 249); ok(f"no hole where an app rounds its own corners by {by}", n == 0, n)
    c = out.pixelColor(16, 14); ok("  and the colour there is the one of the app", c.red() > 180 and c.green() < 80, c.name())
glass = own_corners(0, 0.6); q = QPainter(glass); q.fillRect(16, 16, 12, 12, Qt.white); q.end(); out, r = draw(glass, 10)
n = sum(abs(out.pixelColor(x, y).alpha() - 153) > 3 for x in range(12, 26) for y in range(14, 26)); ok("a see-through app stays so in its corner", n == 0, n)

if len(sys.argv) > 2:
    big = QImage(W * 2, H * 2, QImage.Format_RGBA8888); q = QPainter(big); q.scale(2, 2); q.fillRect(0, 0, W, H, QColor("#f4f4f2")); q.setFont(QFont("Helvetica", 10))
    q.fillRect(0, 0, W, 34, QColor("#dfe5ec")); q.fillRect(0, 34, 110, H - 57, QColor("#e6e8ea")); q.fillRect(0, H - 22, W, 22, QColor("#e9e9e7")); q.fillRect(0, H - 23, W, 1, QColor("#b8b8b8"))
    q.setPen(QColor("#303030")); q.drawText(4, H - 6, "Page 1 of 1"); q.drawText(W - 30, H - 6, "100%"); q.drawText(4, 14, "File   Edit   View"); q.end()
    a, b = draw(big, 0, 2)[0], draw(big, 10, 2)[0]; sheet = QImage(a.width() + b.width() + 120, b.height() + 80, QImage.Format_RGB32); sheet.fill(QColor("#2b3a67")); q = QPainter(sheet); q.drawImage(40, 60, a); q.drawImage(80 + a.width(), 40, b); q.end(); sheet.save(sys.argv[2])
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
