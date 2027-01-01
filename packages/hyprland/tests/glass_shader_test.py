#!/usr/bin/env python3
# Draws the glass of the compositor without a compositor, with the shaders and in the steps of dynos/Panes.cpp, and measures it: is text on it
# readable whatever is behind, is everything beside the pane left as it was, does light bend at the edge and is that edge lit, is it as soft as
# was asked, does the level middle go over into the edge without a seam, and does a part that is drawn anew fit the rest? The old way (acrylicfinish.frag) is measured too.
# Usage: glass_shader_test.py HYPRLAND/src/render/shaders/glsl [picture.png]   Needs PySide6 and OpenGL 3.3.
import math, os, re, sys
from PySide6.QtCore import QRect, QSize, Qt
from PySide6.QtGui import (QColor, QGuiApplication, QImage, QOffscreenSurface, QOpenGLContext, QPainter, QSurfaceFormat, QVector2D, QVector4D)
from PySide6.QtOpenGL import (QOpenGLFramebufferObject, QOpenGLFramebufferObjectFormat, QOpenGLShader, QOpenGLShaderProgram, QOpenGLTexture, QOpenGLVertexArrayObject)
from PySide6.QtQml import QJSEngine

here = os.path.dirname(os.path.abspath(__file__)); folders = [here + "/../dynos"] + sys.argv[1:2]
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
app = QGuiApplication.instance() or QGuiApplication([]); ctx = QOpenGLContext(); ctx.create(); off = QOffscreenSurface(); off.create(); assert ctx.makeCurrent(off)
gl = ctx.functions(); vao = QOpenGLVertexArrayObject(); vao.create(); vao.bind()

# ---- the shape of the pane, as Newton::paneOf gives it (Optics.js is the same and is what Python can run)
js = QJSEngine(); base = here + "/../../../profile/airootfs/usr/share/dynos/shell/physics/"
def script(p): return re.sub(r"^\.(pragma|import).*$", "", open(base + p, encoding="utf-8").read(), flags=re.M)
r = js.evaluate("var Newton=(function(){" + script("Newton.js") + "; return {world: world}})();var Panes=(function(){" + script("Panes.js") + "; return {MEMBERS: MEMBERS, MOST: MOST, ALL: ALL}})();" + script("Optics.js")); assert not r.isError(), r.toString()
shapes = {}
def pane(half, wide=1.0):
    if (half, wide) not in shapes:
        p = js.evaluate(f"paneOf({half}, {wide})"); shapes[half, wide] = p.property("reach").toNumber(), [(p.property("slope").property(i).toNumber(), p.property("rise").property(i).toNumber()) for i in range(32)]
    return shapes[half, wide]
def wide_of(radius, power): return js.evaluate(f"wideOf({radius / ((1 - math.sqrt(.5)) / (1 - 2 ** (-1 / power)))})").toNumber()
CAP = js.evaluate("capillary()").toNumber(); WIDE = 2 * CAP * math.sin(math.radians(34))
lin = lambda v: v / 12.92 if v <= 0.04045 else ((v + 0.055) / 1.055) ** 2.4
LIN = [lin(i / 255) for i in range(256)]
class Seen:
    """The pixels of a picture as bytes, which is much quicker than asking for one at a time."""
    def __init__(self, im): self.w, self.data = im.width(), bytes(im.convertToFormat(QImage.Format_RGBA8888).constBits())
    def at(self, x, y): i = 4 * (y * self.w + x); return self.data[i:i + 3]
    def light(self, x, y): r, g, b = self.at(x, y); return 0.2126 * LIN[r] + 0.7152 * LIN[g] + 0.0722 * LIN[b]
def ink(dark): return lin(0xf5 / 255 if dark else 0x1d / 255)

def texture(im):
    im = im.convertToFormat(QImage.Format_RGBA8888)
    t = QOpenGLTexture(QOpenGLTexture.Target2D); t.setFormat(QOpenGLTexture.RGBA8_UNorm); t.setSize(im.width(), im.height()); t.setMipLevels(1); t.allocateStorage(); t.setData(QOpenGLTexture.RGBA, QOpenGLTexture.UInt8, im.constBits())
    t.setMinMagFilters(QOpenGLTexture.Linear, QOpenGLTexture.Linear); t.setWrapMode(QOpenGLTexture.ClampToEdge); return t

programs = {}
def program(name, cm=False):
    if (name, cm) not in programs:
        code = re.sub(r"^\s*(#version|#extension|precision).*$", "", whole(name, cm, set()), flags=re.M); pr = QOpenGLShaderProgram()
        assert pr.addShaderFromSourceCode(QOpenGLShader.Vertex, "#version 330 core\nout vec2 v_texcoord;\nvoid main(){vec2 p=vec2(gl_VertexID&1,gl_VertexID>>1);v_texcoord=p;gl_Position=vec4(p*2.-1.,0,1);}"), pr.log()
        good = pr.addShaderFromSourceCode(QOpenGLShader.Fragment, "#version 330 core\n" + code) and pr.link()
        ok(f"{name} compiles {'with' if cm else 'without'} colour management" if name.startswith("acr") else f"{name} compiles", good, "" if good else pr.log()[:1200]); programs[name, cm] = pr if good else None
    return programs[name, cm]

def give(pr, **values):
    for n, v in values.items():
        if isinstance(v, bool) or isinstance(v, int): pr.setUniformValue1i(n, int(v))
        elif isinstance(v, float): pr.setUniformValue1f(n, v)
        elif len(v) == 2: pr.setUniformValue(n, QVector2D(*v))
        else: pr.setUniformValue(n, QVector4D(*v))

# What Dynos::bindGlass gives.
def body(pr, box, radius, power, dark, contrast, clear, shine, scale, bend=0.5):
    wide = wide_of(radius, power); reach, at = pane(max(1, round(min(box[2], box[3]) / 2 / scale)), wide); own = lin(0x18 / 255 if dark else 0xfb / 255)
    give(pr, acrylicExtent=box, acrylicRadius=float(radius * scale), acrylicRoundingPower=float(power), acrylicTint=(own, own, own, 0.55 - 0.5 * clear),
         glassMeasures=(reach * scale, CAP * wide * scale, (5 + 23 * bend) * scale, 1.0), glassLook=(ink(dark), contrast, shine, 22 * wide * scale), glassWide=wide)
    for i, (s, t) in enumerate(at): pr.setUniformValue(f"glassPane[{i}]", QVector2D(s, t * scale))

# ---- the steps of dynos/Panes.cpp ------------------------------------------------------
RGB10_A2, RGBA8, KERNEL = 0x8059, 0x8058, 8
class Picture:
    def __init__(self, w, h, format):
        f = QOpenGLFramebufferObjectFormat(); f.setInternalTextureFormat(format); self.fb = QOpenGLFramebufferObject(QSize(int(w), int(h)), f); self.w, self.h = int(w), int(h)
        gl.glBindTexture(0x0DE1, self.fb.texture()); [gl.glTexParameteri(0x0DE1, n, v) for n, v in ((0x2800, 0x2601), (0x2801, 0x2601), (0x2802, 0x812F), (0x2803, 0x812F))]
    def draw(self, box=None): # box: x, y, w, h
        self.fb.bind(); gl.glViewport(0, 0, self.w, self.h); gl.glEnable(0x0C11); gl.glScissor(*(int(v) for v in box or (0, 0, self.w, self.h))); gl.glDrawArrays(5, 0, 4); gl.glDisable(0x0C11)
def look(unit, texture): gl.glActiveTexture(0x84C0 + unit); gl.glBindTexture(0x0DE1, texture)

BLUR = 0.25 # of SGlassLook
UNASKED = 1 / 12 + 1 / 3
def kernel(s, share):
    s = max(s if share == 1 else math.sqrt(max(s * s - UNASKED, 0)), 0.05); g = lambda i: math.exp(-i * i / (2 * s * s)); out = [[0, 1.0]]
    for i in range(1, KERNEL, 2): w = g(i) + g(i + 1); out.append([(i * g(i) + (i + 1) * g(i + 1)) / w if w else i, w])
    total = 1 + 2 * sum(w for _, w in out[1:]); return [(o, w / total) for o, w in out]

class Pane:
    """A pane over `desk` (a QImage). fresh(part) draws a part of it anew, on(picture) puts it on a picture of the screen."""
    def __init__(self, box, dark, radius=13, power=3.022, contrast=7, clear=1.0, shine=1.0, scale=2, blur=BLUR, bend=0.5, share=None):
        self.box, self.scale, self.args = box, scale, (box, radius, power, dark, contrast, clear, shine, scale, bend); self.sigma = 8 * blur * scale
        self.share = share or (2 if self.sigma ** 2 >= 4 * UNASKED else 1); self.fine = self.sigma <= 1.6
        while not share and self.sigma / self.share > 1.6 and self.share < 16: self.share *= 2
        self.x, self.y = math.floor(box[0]), math.floor(box[1]); self.w, self.h = math.ceil(box[0] + box[2]) - self.x, math.ceil(box[1] + box[3]) - self.y
        self.wide = wide_of(radius, power); reach, at = pane(max(1, round(min(box[2], box[3]) / 2 / scale)), self.wide); steep = next((reach * (i / 31) ** 2 for i, (s, _) in enumerate(at) if s < 0.30), None)
        self.from_ = (self.x // 2 - 1, self.y // 2 - 1); self.level = []; self.rim = Picture(self.w, self.h, RGBA8); self.small = Picture(math.ceil(self.w / 2) + 3, math.ceil(self.h / 2) + 3, RGB10_A2)
        if steep is not None and not self.fine:
            side, deep = math.ceil(steep * scale) + 1, math.ceil(steep * scale + 0.3 * radius * scale) + 1; corner = max(deep, math.ceil(radius * scale) + 1)
            if min(self.w, self.h) >= 2 * corner + 8:
                self.level = [(side, corner), (corner, side), (deep, deep)]
    def fresh(self, desk, part=None):
        W, H, s = desk.width(), desk.height(), self.share; t = texture(desk); room = math.ceil(2 * self.sigma + 8 * self.scale)
        x0, y0, x1, y1 = max(0, math.floor(self.box[0] - room)), max(0, math.floor(self.box[1] - room)), min(W, math.ceil(self.box[0] + self.box[2] + room)), min(H, math.ceil(self.box[1] + self.box[3] + room))
        limit = tuple(float(v) for v in (x0, y0, x1, y1)); size = math.ceil(W / s), math.ceil(H / s); part = part or (self.x, self.y, self.w, self.h)
        if not hasattr(self, "scratch"): self.scratch = [Picture(*size, RGB10_A2) for _ in range(2)]
        soft, half = self.scratch
        def squares(p, size, more, low=(-9, -9), high=None): # a part of the screen as squares of this size
            a, b, c, d = math.floor(p[0] / size) - more, math.floor(p[1] / size) - more, math.ceil((p[0] + p[2]) / size) + more, math.ceil((p[1] + p[3]) / size) + more; return a, b, c - a, d - b
        def cut(p, w, h): a, b = max(0, p[0]), max(0, p[1]); return a, b, max(0, min(w, p[0] + p[2]) - a), max(0, min(h, p[1] + p[3]) - b)
        grow = lambda p, n: (p[0] - n, p[1] - n, p[2] + 2 * n, p[3] + 2 * n)
        blurred = cut(squares(grow(part, math.ceil(22 * self.wide * self.scale) + 2), s, 3), *size)
        def use(name): pr = program(name); pr.bind(); give(pr, tex=0, glassLimit=limit, glassShare=s, contrast=1.0, brightness=1.0); return pr
        gl.glDisable(0x0BE2); look(0, t.textureId()); give(use("glassgather.frag"), glassFrom=(0.0, 0.0, float(self.fine and s == 2), 0.0)); soft.draw(cut(grow(blurred, 2 * KERNEL + 2), *size))
        weights = kernel(self.sigma / s, s)
        if weights[1][1] > 0.0002: pr = use("glassblur.frag"); [pr.setUniformValue(f"glassKernel[{i}]", QVector2D(*k)) for i, k in enumerate(weights)]; look(0, soft.fb.texture()); give(pr, glassStep=(1.0, 0.0)); half.draw(cut(grow(blurred, KERNEL + 1), *size)); look(0, half.fb.texture()); give(pr, glassStep=(0.0, 1.0)); soft.draw(blurred)
        look(0, soft.fb.texture())
        pr = use("glasslevel.frag"); give(pr, glassFrom=(*map(float, self.from_), 0.0, 0.0)); body(pr, *self.args); p = squares(part, 2, 1); self.small.draw(cut((p[0] - self.from_[0], p[1] - self.from_[1], p[2], p[3]), self.small.w, self.small.h))
        pr = use("glassrim.frag"); give(pr, glassFrom=(float(self.x), float(self.y), float(self.fine), 0.0)); body(pr, *self.args); self.rim.draw(cut((part[0] - self.x, part[1] - self.y, part[2], part[3]), self.w, self.h))
        return self
    def on(self, desk, level=True, noise=0.0):
        out = Picture(desk.width(), desk.height(), RGBA8); t = texture(desk); pr = program("glasspaint.frag"); pr.bind(); give(pr, tex=0, alpha=1.0, noise=0.0, brightness=1.0, glassFrom=(0.0, 0.0, 1 / desk.width(), 1 / desk.height()))
        gl.glDisable(0x0BE2); look(0, t.textureId()); out.draw(); gl.glEnable(0x0BE2); gl.glBlendFunc(1, 0x0303); look(0, self.rim.fb.texture()); give(pr, noise=noise, glassFrom=(float(self.x), float(self.y), 1 / self.w, 1 / self.h)); out.draw((self.x, self.y, self.w, self.h))
        gl.glDisable(0x0BE2); look(0, self.small.fb.texture()); give(pr, glassFrom=(self.from_[0] * 2.0, self.from_[1] * 2.0, 1 / (2 * self.small.w), 1 / (2 * self.small.h)))
        for dx, dy in self.level if level else []: out.draw((self.x + dx, self.y + dy, self.w - 2 * dx, self.h - 2 * dy))
        return out.fb.toImage(False).convertToFormat(QImage.Format_RGBA8888)

# ---- the old way, for turned windows and pictures that are not for a screen --------------
def old(desk, soft, box, dark, radius=13, contrast=7, clear=1.0, scale=2):
    W, H = desk.width(), desk.height(); out = Picture(W, H, RGBA8); a, b = texture(soft), texture(desk); pr = program("acrylicfinish.frag"); pr.bind(); look(1, b.textureId()); look(0, a.textureId())
    give(pr, tex=0, sharpTex=1, acrylicEnabled=1, acrylicTransferFunction=9, acrylicStrength=1.0, acrylicLuminanceScale=1.0, noise=0.0, brightness=1.0); body(pr, box, radius, 3.022, dark, contrast, clear, 1.0, scale); out.draw()
    return out.fb.toImage(False).convertToFormat(QImage.Format_RGBA8888)

def test():
    W, H = 1000, 300
    desk = QImage(W, H, QImage.Format_RGBA8888); desk.fill(Qt.black); p = QPainter(desk)
    p.fillRect(250, 0, 250, H, Qt.white)
    for i in range(18): p.fillRect(500 + i * 14, 0, 14, H, Qt.white if i % 2 else Qt.black)
    for i in range(120): p.fillRect(750 + i % 10 * 25, i // 10 * 25, 25, 25, QColor.fromHslF((i * 7 % 40) / 40, 1, 0.5))
    p.end()
    soft = desk.scaled(W // 16, H // 16, Qt.IgnoreAspectRatio, Qt.SmoothTransformation).scaled(W, H, Qt.IgnoreAspectRatio, Qt.SmoothTransformation).convertToFormat(QImage.Format_RGBA8888)
    if not all([program("acrylicfinish.frag"), program("acrylicfinish.frag", True)] + [program(f"glass{n}.frag") for n in ("gather", "blur", "level", "rim", "paint")]): return
    was = Seen(desk); out = QImage(W, 2 * H, QImage.Format_RGBA8888); q = QPainter(out)
    for way in ("in the old way", "finished"):
        for dark in (False, True):
            text = ink(dark); kept = True; shown = desk.copy(); s = QPainter(shown)
            for i, over in enumerate(("black", "white", "bars", "colours")):
                box = (25 + i * 250, 40, 200, 220); im = old(desk, soft, box, dark) if way != "finished" else Pane(box, dark).fresh(desk).on(desk); s.drawImage(box[0] - 20, 0, im, box[0] - 20, 0, 240, H); seen = Seen(im)
                worst = min((max(l, text) + 0.05) / (min(l, text) + 0.05) for y in range(box[1] + 12, box[1] + 208, 3) for x in range(box[0] + 12, box[0] + 188, 3) for l in [seen.light(x, y)])
                ok(f"{way}: text on {'dark' if dark else 'light'} glass over {over} has a contrast of 7", worst >= 6.8, f"{worst:.2f}")
                kept &= all(seen.at(x, y) == was.at(x, y) for y in range(0, H, 7) for x in range(0, W, 5) if not (box[0] - 1 <= x <= box[0] + 200 and box[1] - 1 <= y <= box[1] + 220))
            ok(f"{way}: beside the pane every pixel is as it was", kept); s.end(); q.drawImage(0, H * dark, shown)
        # Something white begins 24 pixels inside a pane over black. Nothing of it is seen 10 pixels from the edge, unless the edge bends light.
        box = (226, 40, 200, 220); im = old(desk, soft, box, False, contrast=1) if way != "finished" else Pane(box, False, contrast=1).fresh(desk).on(desk)
        seen, flat = Seen(im).light(box[0] + 10, 150), Seen(soft).light(box[0] + 10, 150) if way != "finished" else 0; ok(f"{way}: the edge bends light", seen > flat + 0.2, f"{seen:.2f} of it where there was {flat:.2f}")
    q.end()
    if len(sys.argv) > 2: out.save(sys.argv[2])

    # As soft as was asked. An edge from black to white, where the pane is level: how far apart are 16 and 84 percent of the light? Twice the blur.
    flat = lambda blur, x: LIGHT(Pane((130, 20, 300, 260), True, contrast=1, blur=blur).fresh(desk).on(desk), x)
    def LIGHT(im, xs): s = Seen(im); return [s.light(x, 150) for x in xs]
    for blur in (0.0, 0.05, 0.08, 0.1, 0.15, BLUR, 0.5, 1.0):
        line = flat(blur, range(190, 311)); low, high = line[0], line[-1]; part = [(v - low) / (high - low) for v in line]
        def cross(v): i = next(i for i, x in enumerate(part) if x >= v); return i - (part[i] - v) / max(part[i] - part[i - 1], 1e-6)
        wide, want = (cross(0.84) - cross(0.16)) / 2, 8 * blur * 2; ok(f"a blur of {blur} is as soft as that", abs(wide - want) <= max(0.7, 0.2 * want), f"{wide:.1f} pixels, {want:.1f} wanted")
    # The curve of the edge can be seen with nothing behind it: it has another light than the middle, and more of it towards the lamp.
    plain = QImage(W, H, QImage.Format_RGBA8888); plain.fill(QColor(128, 128, 128))
    for dark in (False, True):
        s = Seen(Pane((520, 20, 460, 260), dark, radius=32).fresh(plain).on(plain)); middle, lit, shaded = s.light(750, 150), s.light(750, 26), s.light(961, 39); ok(f"the curve of {'dark' if dark else 'light'} glass is lit", lit > shaded * 1.04 and max(abs(lit - middle), abs(shaded - middle)) > middle * 0.05, f"{lit:.3f} at the top, {middle:.3f} in the middle, {shaded:.3f} beside the lamp")

    # The level part comes from a picture half as wide. Where the two meet it must be what the edge would have been there, pixel by pixel;
    # further in there is nothing beside it to tell, and the finest of these patterns may be a little softer. These stripes of black and
    # white and pure colours are the worst there can be; below a wallpaper the two hardly differ.
    def far(a, b, at=None): a, b = Seen(a), Seen(b); return max(abs(x - y) for u, v in at or [(u, v) for v in range(0, H, 2) for u in range(500, 1000, 3)] for x, y in zip(a.at(u, v), b.at(u, v)))
    def joins(one): return [(int(x), int(y)) for dx, dy in one.level for i in range(4) for x, y in [(one.x + dx + i, y) for y in range(one.y + dy, one.y + one.h - dy, 3)] + [(one.x + one.w - dx - 1 - i, y) for y in range(one.y + dy, one.y + one.h - dy, 3)] + [(x, one.y + dy + i) for x in range(one.x + dx, one.x + one.w - dx, 3)] + [(x, one.y + one.h - dy - 1 - i) for x in range(one.x + dx, one.x + one.w - dx, 3)]]
    for contrast in (1, 7):
        for dark in (False, True):
            one = Pane((520, 21.5, 460, 256.25), dark, contrast=contrast).fresh(desk); pair = one.on(desk), one.on(desk, level=False); most, inside = far(*pair, joins(one)), far(*pair); ok(f"no seam between middle and edge, {'dark' if dark else 'light'} glass for text of {contrast}", one.level and most <= 14 and inside <= 20, f"at most {most} of 255, {inside} further in")
    real = QImage(here + "/../../../profile/airootfs/usr/share/backgrounds/dynos/newton-prism-light.jpg").scaled(W, H, Qt.KeepAspectRatioByExpanding, Qt.SmoothTransformation).copy(0, 0, W, H).convertToFormat(QImage.Format_RGBA8888)
    for dark in (False, True): one = Pane((520, 21.5, 460, 256.25), dark).fresh(real); most = far(one.on(real), one.on(real, level=False)); ok(f"nor over a wallpaper, {'dark' if dark else 'light'} glass", not real.isNull() and most <= 4, f"at most {most} of 255")
    # A part drawn anew after something changed behind it: the same as if all had been drawn anew.
    other = desk.copy(); p = QPainter(other); p.fillRect(700, 120, 60, 40, Qt.red); p.end(); one = Pane((520, 20, 460, 260), False).fresh(desk); before = one.on(other)
    one.fresh(other, (600, 20, 260, 260)); most = far(one.on(other), Pane((520, 20, 460, 260), False).fresh(other).on(other)); ok("a part drawn anew fits the rest", most <= 1 and far(before, one.on(other)) > 10, f"at most {most} of 255")

if __name__ == "__main__":
    test(); print("Some tests failed." if failed else "All passed."); sys.stdout.flush(); os._exit(failed > 0)
