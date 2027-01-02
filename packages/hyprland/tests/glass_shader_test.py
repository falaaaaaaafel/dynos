#!/usr/bin/env python3
# Draws the glass of the compositor without a compositor, with the shaders and in the steps of dynos/Panes.cpp, and measures it: is text on it
# readable whatever is behind, is everything beside the pane left as it was, does light bend at the edge and is that edge lit, is it as soft as
# was asked, does a straight line behind it end in a round hook, does the level middle go over into the edge without a seam, and does a part that is drawn anew fit the rest? The old way (acrylicfinish.frag) is measured too.
# Usage: glass_shader_test.py HYPRLAND/src/render/shaders/glsl [picture.png]   Needs PySide6 and OpenGL 3.3.
import math, os, re, sys
from PySide6.QtCore import QRect, QSize, Qt
from PySide6.QtGui import (QColor, QGuiApplication, QImage, QOffscreenSurface, QOpenGLContext, QPainter, QPen, QSurfaceFormat, QVector2D, QVector4D)
from PySide6.QtOpenGL import (QOpenGLFramebufferObject, QOpenGLFramebufferObjectFormat, QOpenGLShader, QOpenGLShaderProgram, QOpenGLTexture, QOpenGLVertexArrayObject)
from PySide6.QtQml import QJSEngine

here = os.path.dirname(os.path.abspath(__file__)); folders = [here + "/../dynos"] + sys.argv[1:2]
failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, seen)

def read(name):
    if name == "probe": return PROBE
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
MOVES, ZONE = (float(re.search(rf"GLASS_{n}\s*= ([\d.]+)", read("liquidglass.glsl"))[1]) for n in ("MOVES", "ZONE"))
def moves_of(box, scale): return MOVES * min(1, min(box[2], box[3]) / 2 / scale / ZONE) # Dynos::movesOf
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
         glassMeasures=(reach * scale, CAP * wide * scale, (5 + 23 * bend if bend else 0) * scale, 1.0), glassLook=(ink(dark), contrast, shine, MOVES * scale), glassWide=(wide, float(bend)))
    for i, (s, t) in enumerate(at): pr.setUniformValue(f"glassPane[{i}]", QVector2D(s, t * scale))

# ---- the steps of dynos/Panes.cpp ------------------------------------------------------
RGB10_A2, RGBA8, KERNEL = 0x8059, 0x8058, 8
class Picture:
    def __init__(self, w, h, format):
        f = QOpenGLFramebufferObjectFormat(); f.setInternalTextureFormat(format); self.fb = QOpenGLFramebufferObject(QSize(int(w), int(h)), f); self.w, self.h = int(w), int(h)
        gl.glBindTexture(0x0DE1, self.fb.texture()); [gl.glTexParameteri(0x0DE1, n, v) for n, v in ((0x2800, 0x2601), (0x2801, 0x2601), (0x2802, 0x812F), (0x2803, 0x812F))]
    def draw(self, box=None): # box: x, y, w, h
        self.fb.bind(); gl.glViewport(0, 0, self.w, self.h); gl.glEnable(0x0C11); gl.glScissor(*(int(v) for v in box or (0, 0, self.w, self.h))); gl.glDrawArrays(5, 0, 4); gl.glDisable(0x0C11)
def look(unit, texture): gl.glActiveTexture(0x84C0 + unit); gl.glBindTexture(0x0DE1, texture); gl.glTexParameteri(0x0DE1, 0x2801, 0x2601); gl.glTexParameteri(0x0DE1, 0x2800, 0x2601) # as look() in Panes.cpp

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
        while not share and self.sigma / self.share > (1.6 if self.share < 8 else 2) and self.share < 16: self.share *= 2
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
        blurred = cut(squares(grow(part, math.ceil(moves_of(self.box, self.scale) * self.scale) + 2), s, 3), *size)
        def use(name): pr = program(name); pr.bind(); give(pr, tex=0, glassLimit=limit, glassShare=s, contrast=1.0, brightness=1.0); return pr
        gl.glDisable(0x0BE2); look(0, t.textureId()); give(use("glassgather.frag"), glassFrom=(0.0, 0.0, float(self.fine and s == 2), 0.0)); soft.draw(cut(grow(blurred, 2 * KERNEL + 2), *size))
        weights = kernel(self.sigma / s, s)
        if weights[1][1] > 0.0002: pr = use("glassblur.frag"); [pr.setUniformValue(f"glassKernel[{i}]", QVector2D(*k)) for i, k in enumerate(weights)]; look(0, soft.fb.texture()); give(pr, glassStep=(1.0, 0.0)); half.draw(cut(grow(blurred, KERNEL + 1), *size)); look(0, half.fb.texture()); give(pr, glassStep=(0.0, 1.0)); soft.draw(blurred)
        look(0, soft.fb.texture())
        pr = use("glasslevel.frag"); give(pr, glassFrom=(*map(float, self.from_), 0.0, 0.0)); body(pr, *self.args); p = squares(part, 2, 1); self.small.draw(cut((p[0] - self.from_[0], p[1] - self.from_[1], p[2], p[3]), self.small.w, self.small.h))
        pr = use("glassrim.frag"); give(pr, glassFrom=(float(self.x), float(self.y), float(self.fine), 0.0)); body(pr, *self.args); self.rim.draw(cut((part[0] - self.x, part[1] - self.y, part[2], part[3]), self.w, self.h))
        return self
    def on(self, desk, level=True, noise=0.0):
        out = Picture(desk.width(), desk.height(), RGBA8); t = texture(desk); pr = program("glasspaint.frag"); pr.bind(); give(pr, tex=0, alpha=1.0, noise=0.0, brightness=1.0, glassFrom=(0.0, 0.0, 1 / desk.width(), 1 / desk.height()), glassOver=1, glassOverAt=(0.0, 0.0, 0.0, 0.0), glassLimit=(0.0, 0.0, 1.0, 1.0))
        gl.glDisable(0x0BE2); look(0, t.textureId()); out.draw(); gl.glEnable(0x0BE2)
        gl.glBlendFunc(1, 0x0303); look(0, self.rim.fb.texture()); give(pr, noise=noise, glassFrom=(float(self.x), float(self.y), 1 / self.w, 1 / self.h)); out.draw((self.x, self.y, self.w, self.h))
        gl.glDisable(0x0BE2)
        look(0, self.small.fb.texture()); give(pr, glassFrom=(self.from_[0] * 2.0, self.from_[1] * 2.0, 1 / (2 * self.small.w), 1 / (2 * self.small.h)))
        for dx, dy in self.level if level else []: out.draw((self.x + dx, self.y + dy, self.w - 2 * dx, self.h - 2 * dy))
        return out.fb.toImage(False).convertToFormat(QImage.Format_RGBA8888)

FROST, SOFT = 0.86, 8 # of Panes.cpp
def untold(picture): # a texture as an app hands it over: nobody has said yet how it is read
    import ctypes
    g, name = ctypes.CDLL("libGLESv2.so.2"), ctypes.c_uint(); g.glGenTextures(1, ctypes.byref(name)); g.glBindTexture(0x0DE1, name)
    g.glTexImage2D(0x0DE1, 0, 0x1908, picture.width(), picture.height(), 0, 0x1908, 0x1401, bytes(picture.constBits())); return name.value
def frosted(desk, over, dark, strength=1.0, at=(0, 0), new=None): # Dynos::paintCards: a plate on the glass, only below what lies on it and lets light through. The colours are those of lay() in Panes.cpp. `at`: how far before the glass its squares begin
    W, H = desk.width(), desk.height(); t = texture(desk); soft = Picture(math.ceil(W / SOFT) + 1, math.ceil(H / SOFT) + 1, RGB10_A2); pr = program("glassgather.frag"); pr.bind(); gl.glDisable(0x0BE2)
    give(pr, tex=0, glassLimit=(0.0, 0.0, float(W), float(H)), glassShare=SOFT, contrast=1.0, brightness=1.0, glassFrom=(*map(float, at), 0.0, 0.0)); look(0, t.textureId()); soft.draw()
    out = Picture(desk.width(), desk.height(), RGBA8); t, cards, v = texture(desk), texture(over), 0.28 if dark else 0.955; pr = program("glasspaint.frag"); pr.bind()
    give(pr, tex=0, alpha=1.0, noise=0.0, brightness=1.0, glassFrom=(0.0, 0.0, 1 / desk.width(), 1 / desk.height()), glassOver=1, glassOverAt=(0.0, 0.0, 0.0, 0.0), glassLimit=(0.0, 0.0, 1.0, 1.0), acrylicTint=(0.0, 0.0, 0.0, 0.0))
    gl.glDisable(0x0BE2); look(0, t.textureId()); out.draw(); gl.glEnable(0x0BE2); gl.glBlendFunc(1, 0x0303)
    if new == "bound": gl.glActiveTexture(0x84C1); gl.glBindTexture(0x0DE1, untold(over))
    else: look(1, untold(over) if new else cards.textureId())
    look(0, soft.fb.texture()); give(pr, alpha=strength, glassStep=tuple(map(float, at)), glassFrom=(0.0, 0.0, 1 / (SOFT * soft.w), 1 / (SOFT * soft.h)), glassOverAt=(0.0, 0.0, 1 / desk.width(), 1 / desk.height()), acrylicTint=(v, v, v, FROST)); out.draw(); gl.glDisable(0x0BE2); give(pr, acrylicTint=(0.0, 0.0, 0.0, 0.0))
    return out.fb.toImage(False).convertToFormat(QImage.Format_RGBA8888)

# ---- where each pixel looks ---------------------------------------------------------------
# The law of the bend on its own, out of the same files: for each pixel its depth and how far from it the light comes, in logical pixels.
PROBE = """#include "glassbody.glsl"
layout(location = 0) out vec4 fragColor;
uniform float part;
void main() {
    SHere here = glassHere(gl_FragCoord.xy); float press; vec2 by = -glassBent(gl_FragCoord.xy, here, press);
    float v = clamp(part < 0.5 ? by.x / glassLook.w * 0.5 + 0.5 : part < 1.5 ? by.y / glassLook.w * 0.5 + 0.5 : here.depth / glassLook.w * 0.25, 0.0, 1.0) * 255.0;
    fragColor = vec4(floor(v) / 255.0, fract(v), 0.0, 1.0);
}"""
class Bent:
    """`by`: how far from each pixel its light comes, across and down; `depth`: how deep in the pane it is. In logical pixels."""
    def __init__(self, w, h, radius, power=3.022, scale=2, bend=1.0):
        W, H = w * scale, h * scale; self.w, self.h, self.scale = W, H, scale; pr = program("probe"); pr.bind(); gl.glDisable(0x0BE2); parts = []
        for part in range(3):
            out = Picture(W, H, RGBA8); body(pr, (0.0, 0.0, float(W), float(H)), radius, power, True, 7, 1.0, 1.0, scale, bend); give(pr, part=float(part)); out.draw(); im = out.fb.toImage(False).convertToFormat(QImage.Format_RGBA8888); s = Seen(im)
            parts.append([(s.data[i] + s.data[i + 1] / 255) / 255 for i in range(0, len(s.data), 4)])
        self.across, self.down, self.deep = ([(v - m) * n * MOVES for v in p] for p, m, n in zip(parts, (0.5, 0.5, 0), (2, 2, 4)))
    def by(self, x, y): i = y * self.w + x; return self.across[i], self.down[i]
    def depth(self, x, y): return self.deep[y * self.w + x]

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
    for way in ("in the old way", "finished", "bent the most"):
        made = lambda box, dark, **more: old(desk, soft, box, dark, **more) if way == "in the old way" else Pane(box, dark, bend=1.0 if way == "bent the most" else 0.5, **more).fresh(desk).on(desk)
        for dark in (False, True):
            text = ink(dark); kept = True; shown = desk.copy(); s = QPainter(shown)
            for i, over in enumerate(("black", "white", "bars", "colours")):
                box = (25 + i * 250, 40, 200, 220); im = made(box, dark); s.drawImage(box[0] - 20, 0, im, box[0] - 20, 0, 240, H); seen = Seen(im)
                worst = min((max(l, text) + 0.05) / (min(l, text) + 0.05) for y in range(box[1] + 12, box[1] + 208, 3) for x in range(box[0] + 12, box[0] + 188, 3) for l in [seen.light(x, y)])
                ok(f"{way}: text on {'dark' if dark else 'light'} glass over {over} has a contrast of 7", worst >= 6.8, f"{worst:.2f}")
                kept &= all(seen.at(x, y) == was.at(x, y) for y in range(0, H, 7) for x in range(0, W, 5) if not (box[0] - 1 <= x <= box[0] + 200 and box[1] - 1 <= y <= box[1] + 220))
            ok(f"{way}: beside the pane every pixel is as it was", kept); s.end(); way == "finished" and q.drawImage(0, H * dark, shown)
        # Something white begins 24 pixels inside a pane over black. Nothing of it is seen 16 pixels from the edge, unless the edge bends light.
        box = (226, 40, 200, 220); im = made(box, False, contrast=1)
        seen, flat = Seen(im).light(box[0] + 16, 150), Seen(soft).light(box[0] + 16, 150) if way == "in the old way" else 0; ok(f"{way}: the edge bends light", seen > flat + 0.2, f"{seen:.2f} of it where there was {flat:.2f}")
    q.end()
    if len(sys.argv) > 2: out.save(sys.argv[2])

    # As soft as was asked. An edge from black to white, where the pane is level: how far apart are 16 and 84 percent of the light? Twice the blur.
    flat = lambda blur, x: LIGHT(Pane((130, 20, 300, 260), True, contrast=1, blur=blur).fresh(desk).on(desk), x)
    def LIGHT(im, xs): s = Seen(im); return [s.light(x, 150) for x in xs]
    for blur in (0.0, 0.05, 0.08, 0.1, 0.15, BLUR, 0.5, 1.0):
        line = flat(blur, range(190, 311)); low, high = line[0], line[-1]; part = [(v - low) / (high - low) for v in line]
        def cross(v): i = next(i for i, x in enumerate(part) if x >= v); return i - (part[i] - v) / max(part[i] - part[i - 1], 1e-6)
        wide, want = (cross(0.84) - cross(0.16)) / 2, 8 * blur * 2; ok(f"a blur of {blur} is as soft as that", abs(wide - want) <= max(0.7, 0.2 * want), f"{wide:.1f} pixels, {want:.1f} wanted")
    # The bend: at the rim the light comes from deep in the pane. What is seen runs outwards from there, turns once in a wide arc and runs in again,
    # so a line behind the glass ends in a round hook. It has to come back far, turn where it can be seen, and have no corner.
    DOCK = lambda icons: (6.5 * icons, 1.24 * icons, 1 / (1 / (0.419 * icons) + 1 / (2 * CAP)) + 0.12 * icons) # DockView.qml, Corner.js
    for name, w, h, radius, power in (("a window", 240, 180, 45.83, 3.022), ("a menu", 180, 160, 12, 3.022), ("the Dock", 140, round(DOCK(40)[1]), DOCK(40)[2], 3.022), ("a pill", 130, 36, 18, 2.0), ("a button", 90, 28, 8, 3.022), ("a ball", 40, 40, 20, 2.0)):
        one = Bent(w, h, radius, power); across, down, deep, W2 = one.across, one.down, one.deep, one.w; zone = min(ZONE, min(w, h) / 2); least = lambda l: l.index(min(l))
        moved = [one.by(W2 // 2, y)[1] for y in range(one.h // 2)]; shown_ = [(i + 0.5) / 2 + v for i, v in enumerate(moved)]; turn = least(shown_); back = shown_[0] - shown_[turn]
        ok(f"{name}: a line comes back from deep in the pane and turns where it is seen", back >= 0.75 * zone and 0.45 * zone <= turn / 2 <= 0.65 * zone, f"{back:.1f} pixels back, turned {turn / 2:.1f} from the rim, of {zone:.0f} that bend")
        ok(f"{name}: it turns once, and where the bend ends nothing is moved", all(a > b for a, b in zip(shown_[:turn], shown_[1:turn])) and all(a < b for a, b in zip(shown_[turn + 1:], shown_[turn + 2:])) and all(abs(v) < 0.05 for i, v in enumerate(moved) if i / 2 > zone), f"{moved[-1]:.2f} pixels in the middle")
        # How fast the direction changes, next to what the third power has at the rim: a corner in the line would be ten times that. In every corner of the pane too.
        most = far_ = 0; sharp = 6 * MOVES / ZONE / zone / 4
        for y in range(1, one.h // 2):
            for i in range(y * W2 + 1, y * W2 + W2 // 2):
                if min(deep[i], deep[i - 1], deep[i - W2]) > 0.3:
                    far_ = max(far_, math.hypot(across[i], down[i])); most = max(most, *(abs(p[i - d] - 2 * p[i] + p[i + d]) for p in (across, down) for d in (1, W2)))
        ok(f"{name}: the arc is round, without a corner", most <= 3 * sharp, f"{most / sharp:.2f} of what it has at the rim")
        ok(f"{name}: light is moved no further than the compositor knows", far_ <= MOVES * zone / ZONE + 0.1, f"{far_:.1f} pixels of {MOVES * zone / ZONE:.1f}")
    # A small pane bends as a large one does, in proportion to its shorter side, up to what a window has; and nothing jumps while it grows.
    small, large = Bent(200, 44, 13), Bent(400, 88, 26); off_ = 0
    for y in range(0, small.h, 3):
        for x in range(0, small.w, 3):
            if small.depth(x, y) > 0.5: off_ = max(off_, *(abs(sum(large.by(2 * x + i, 2 * y + j)[k] for i in (0, 1) for j in (0, 1)) / 8 - small.by(x, y)[k]) for k in (0, 1)))
    ok("twice as large, a pane bends twice as far at each place", off_ <= 0.1, f"{off_:.3f} pixels off")
    most = []
    for icons in range(16, 129, 4): w, h, radius = DOCK(icons); one = Bent(round(w / 4), round(h), radius); zone = min(ZONE, round(h) / 2); most.append((round(h), one.by(one.w // 2, 0)[1], MOVES * zone / ZONE * (1 - 0.25 / zone) ** 3))
    ok("the Dock bends in proportion at every size, without a jump", all(abs(m - want) <= 0.3 for h, m, want in most), " ".join(f"{h}:{m:.1f}" for h, m, _ in most[::4]))
    steps = [max(Bent(150, 150, 45.83, bend=b).down) for b in (0.0, 0.01, 0.2, 0.4, 0.6, 0.8, 1.0)]; ok("the setting goes evenly from nothing to all of it", abs(steps[0]) < 0.01 and all(abs(v - b * steps[-1]) < 0.1 for v, b in zip(steps, (0, 0.01, 0.2, 0.4, 0.6, 0.8, 1.0))), " ".join(f"{v:.1f}" for v in steps))

    # And so it is in the finished picture: a straight line behind the pane, across its edge at 45 degrees. Where it is seen at each depth tells
    # which place of it is shown there.
    def shown(wide, blur, bend, scale=2):
        line = QImage(700, 600, QImage.Format_RGBA8888); line.fill(Qt.white); p = QPainter(line); p.setRenderHint(QPainter.Antialiasing); p.setPen(QPen(Qt.black, 3)); p.drawLine(100, 150, 500, 550); p.end()
        s = Seen(Pane((100, 20, 560, 560), False, radius=45.83 if wide else 12, contrast=1, shine=0.0, blur=blur, bend=bend, scale=scale).fresh(line).on(line)); depths = []
        for x in range(2, 60 * scale + 1): # the line's weight in each column
            column = [s.light(100 + x, y) for y in range(130, 360)]; ground = sorted(column)[len(column) // 2]; weight = [max(ground - v, 0) for v in column]; weight = [v if v > max(weight) * 0.2 else 0 for v in weight]; depths.append((sum(i * w for i, w in enumerate(weight)) / max(sum(weight), 1e-9) - 20) / scale)
        return depths
    for wide, name in ((True, "a window"), (False, "a menu")):
        for blur in (0.0, 0.1, BLUR):
            at = shown(wide, blur, 1.0); moved = [v - (i + 2.5) / 2 for i, v in enumerate(at)]; turn = at.index(min(at)) / 2 + 1.25
            ok(f"behind {name} with a blur of {blur} a line comes back in a wide hook", at[0] - min(at) >= 32 and 22 <= turn <= 30 and abs(moved[-1]) <= 0.6, f"{at[0] - min(at):.1f} pixels back, turned {turn:.1f} from the rim, {moved[-1]:.1f} off behind it")
            ok("and no further than is drawn anew", max(moved) <= MOVES + 0.5, f"{max(moved):.1f} pixels")
    # Thin lines are pressed together near the rim. They may have a fine fringe there, but not be a rainbow: grey stays nearly grey.
    thin = QImage(700, 600, QImage.Format_RGBA8888); thin.fill(Qt.white); p = QPainter(thin)
    for x in range(0, 700, 14): p.fillRect(x, 0, 3, 600, Qt.black)
    p.end()
    for bend, most in ((0.3, 10), (0.6, 45), (1.0, 80)):
        s = Seen(Pane((100, 20, 560, 560), False, radius=45.83, contrast=7, blur=0.0, bend=bend).fresh(thin).on(thin)); seen = max(max(c) - min(c) for c in (s.at(x, y) for x in range(104, 400) for y in range(24, 60, 2)))
        ok(f"thin lines behind an edge bent by {bend} keep their colour", seen <= most, f"{seen} of 255")
    told = read("Glass.hpp"); ok("the compositor knows how far light is moved", all(float(re.search(rf"GLASS_{n}\s*= ([\d.]+)", told)[1]) == v for n, v in (("MOVES", MOVES), ("ZONE", ZONE))))

    # The light on the edge takes nothing from the text: 16 pixels from the edge of a window, 6 from that of a menu, over the worst there can be.
    # And from there to the rim the light goes evenly: no step, no band.
    def ground(kind):
        im = QImage(460, 340, QImage.Format_RGBA8888); im.fill(Qt.black if kind == "black" else Qt.white); p = QPainter(im)
        for i in range(40): kind == "bars" and p.fillRect(i * 12, 0, 6, 340, Qt.black); kind == "rows" and p.fillRect(0, i * 24, 460, 12, Qt.black)
        p.end(); return im
    grounds = {k: ground(k) for k in ("white", "black", "bars", "rows")}; white = []
    for name, radius, deep in (("a window", 45.83, 32), ("a menu", 12, 12)):
        for dark in (False, True):
            for bend in (0.6, 1.0):
                text, worst = ink(dark), 99
                for kind, im in grounds.items():
                    s = Seen(Pane((20, 20, 420, 300), dark, radius=radius, blur=0.0, bend=bend).fresh(im).on(im)); worst = min([worst] + [(max(l, text) + 0.05) / (min(l, text) + 0.05) for y in range(20 + deep, 100) for x in range(130, 330, 3) for l in [s.light(x, y)]])
                    if kind in ("white", "black") and bend == 1.0 and radius > 20: line = [s.at(230, y)[1] for y in range(23, 100)]; white.append((max(abs(u - v) for u, v in zip(line, line[1:])), "dark" if dark else "light", kind))
                ok(f"text on {'dark' if dark else 'light'} glass of {name} bent by {bend} can be read from {deep // 2} pixels on", worst >= 6.8, f"{worst:.2f}")
    ok("from the rim of a window inwards the light has no step", max(white)[0] <= 10, "at most {} of 255 from pixel to pixel, {} glass over {}".format(*max(white)))
    # What is dark behind dark glass has more light in the rim than where the text is, and its colour: else the hook is not seen over a dark wallpaper.
    dim = QImage(460, 340, QImage.Format_RGBA8888); dim.fill(QColor(58, 74, 92)); s = Seen(Pane((20, 20, 420, 300), True, radius=45.83, blur=0.0, bend=1.0).fresh(dim).on(dim)); rim, inside = (sum(s.light(x, y) for x in range(200, 260)) / 60 for y in (28, 56))
    c = s.at(230, 28); ok("the rim of dark glass shows what is dark behind it", rim >= 1.5 * inside and c[2] - c[0] >= 30, f"{rim:.3f} of light, {inside:.3f} where the text is, colours {c[2] - c[0]} apart")

    # The colour of the glass reaches its rim. Where it gave way there was a clear frame around a dark pane over something bright. Measured from
    # 2 pixels inside the rim on, where only the line of light is left, and on all four sides.
    for dark, sky in ((True, QColor(205, 216, 242)), (True, QColor(12, 20, 44)), (False, QColor(12, 20, 44)), (False, QColor(205, 216, 242))):
        im = QImage(460, 340, QImage.Format_RGBA8888); im.fill(sky)
        for name, radius in (("a window", 45.83), ("a menu", 12)):
            s = Seen(Pane((20, 20, 420, 300), dark, radius=radius, blur=0.0, bend=1.0).fresh(im).on(im)); middle = s.at(230, 170)[1]
            off = max((abs(s.at(x, y)[1] - middle), side, d // 2) for d in range(4, 24) for side, x, y in (("top", 230, 20 + d), ("bottom", 230, 319 - d), ("left", 20 + d, 170), ("right", 439 - d, 170)))
            ok(f"the colour of {name} of {'dark' if dark else 'light'} glass over {sky.name()} reaches its rim", off[0] <= 30, f"{off[0]} of 255 off at the {off[1]}, {off[2]} pixels inside; {middle} in the middle, {sky.green()} behind")

    # The curve of the edge can be seen with nothing behind it: it has another light than the middle, and more of it towards the lamp.
    plain = QImage(W, H, QImage.Format_RGBA8888); plain.fill(QColor(128, 128, 128))
    for dark in (False, True):
        s = Seen(Pane((520, 20, 460, 260), dark, radius=32).fresh(plain).on(plain)); middle, lit, shaded = s.light(750, 150), s.light(750, 26), s.light(961, 39); ok(f"the curve of {'dark' if dark else 'light'} glass is lit", lit > shaded * 1.04 and max(abs(lit - middle), abs(shaded - middle)) > middle * 0.05, f"{lit:.3f} at the top, {middle:.3f} in the middle, {shaded:.3f} beside the lamp")

    # The level part comes from a picture half as wide. Where the two meet it must be what the edge would have been there, pixel by pixel;
    # further in there is nothing beside it to tell, and the finest of these patterns may be a little softer. These stripes of black and
    # white and pure colours are the worst there can be; below a wallpaper the two hardly differ.
    # One pixel where two pure colours meet just there is not a seam: the finest thousandth of them may differ more, as it does without any bend.
    def far(a, b, at=None, least=0): a, b = Seen(a), Seen(b); return sorted((abs(x - y) for u, v in at or [(u, v) for v in range(0, H, 2) for u in range(500, 1000, 3)] for x, y in zip(a.at(u, v), b.at(u, v))), reverse=True)[least]
    def joins(one): return [(int(x), int(y)) for dx, dy in one.level for i in range(4) for x, y in [(one.x + dx + i, y) for y in range(one.y + dy, one.y + one.h - dy, 3)] + [(one.x + one.w - dx - 1 - i, y) for y in range(one.y + dy, one.y + one.h - dy, 3)] + [(x, one.y + dy + i) for x in range(one.x + dx, one.x + one.w - dx, 3)] + [(x, one.y + one.h - dy - 1 - i) for x in range(one.x + dx, one.x + one.w - dx, 3)]]
    for contrast, bend in ((1, 0.5), (7, 0.5), (1, 1.0), (7, 1.0)):
        for dark in (False, True):
            one = Pane((520, 21.5, 460, 256.25), dark, contrast=contrast, bend=bend).fresh(desk); pair = one.on(desk), one.on(desk, level=False); most, inside = far(*pair, joins(one), 3 * len(joins(one)) // 1000), far(*pair); ok(f"no seam between middle and edge, {'dark' if dark else 'light'} glass for text of {contrast}, bent by {bend}", one.level and most <= 14 and inside <= 20, f"at most {most} of 255, {inside} further in")
    real = QImage(here + "/../../../profile/airootfs/usr/share/backgrounds/dynos/newton-prism-light.jpg").scaled(W, H, Qt.KeepAspectRatioByExpanding, Qt.SmoothTransformation).copy(0, 0, W, H).convertToFormat(QImage.Format_RGBA8888)
    for dark in (False, True): one = Pane((520, 21.5, 460, 256.25), dark).fresh(real); most = far(one.on(real), one.on(real, level=False)); ok(f"nor over a wallpaper, {'dark' if dark else 'light'} glass", not real.isNull() and most <= 4, f"at most {most} of 255")
    # A part drawn anew after something changed behind it: the same as if all had been drawn anew.
    other = desk.copy(); p = QPainter(other); p.fillRect(700, 120, 60, 40, Qt.red); p.end(); one = Pane((520, 20, 460, 260), False).fresh(desk); before = one.on(other)
    one.fresh(other, (600, 20, 260, 260)); most = far(one.on(other), Pane((520, 20, 460, 260), False).fresh(other).on(other)); ok("a part drawn anew fits the rest", most <= 1 and far(before, one.on(other)) > 10, f"at most {most} of 255")
    # And where the glass bends the most: the compositor draws no more anew than this around a change (reachOf in Panes.cpp). One change is seen in
    # the edge, one lies just too deep for it, and one is beside the pane, where the edge mirrors from.
    for name, box, radius in (("a window", (520, 20, 460, 260), 45.83), ("the Dock", (520, 90, 460, 100), 15.1)):
        for blur in (0.0, BLUR):
            made = lambda: Pane(box, True, radius=radius, blur=blur, bend=1.0); one = made(); reach = math.ceil(one.share * (KERNEL + 4) + (moves_of(box, one.scale) + 2) * one.scale); x0, y0 = box[0], box[1]
            middle = y0 + box[3] // 2 - 20
            for what, at in (("45 pixels deep in", (x0 + 90, middle, 30, 40)), ("deeper than its bend in", (x0 + reach + 3, middle, 30, 40)), ("close beside", (x0 - 16, middle, 12, 40)), ("further beside", (x0 - 80, middle, 40, 40))):
                other = desk.copy(); p = QPainter(other); p.fillRect(*at, QColor(255, 0, 90)); p.end(); one = made().fresh(desk); before = one.on(other); a, b, c, d = max(x0, at[0] - reach), max(y0, at[1] - reach), min(x0 + box[2], at[0] + at[2] + reach), min(y0 + box[3], at[1] + at[3] + reach)
                one.fresh(other, (a, b, c - a, d - b)); most = far(one.on(other), made().fresh(other).on(other))
                ok(f"and {what} {name} with a blur of {blur}", most <= 1 and ("beside" in what or far(before, one.on(other)) > 3), f"at most {most} of 255, {far(before, one.on(other))} without that, {reach} pixels drawn around it")
    # A card that lies on clear glass: the glass below it is frosted, and beside it, pixel for pixel, as clear as it was. In light and in dark glass.
    card, rest = (532, 70, 240, 120), [(u, v) for v in range(24, 276, 2) for u in range(524, 976, 3) if not (528 <= u < 776 and 66 <= v < 194)]
    light = lambda picture, at: [sum(picture.pixelColor(u, v).getRgb()[:3]) / 3 for u, v in at]; spread = lambda l: max(l) - min(l)
    for dark in (False, True):
        over = QImage(W, H, QImage.Format_RGBA8888_Premultiplied); over.fill(Qt.transparent); p = QPainter(over); p.fillRect(*card, QColor(255, 255, 255, 22) if dark else QColor(0, 0, 0, 16)); p.end()
        shown = Pane((520, 20, 460, 260), dark, radius=45.83, blur=0.0, bend=1.0).fresh(desk).on(desk); out = frosted(shown, over, dark); inside = [(u, v) for v in range(74, 186, 2) for u in range(534, 768, 3)]
        name, had, has = "dark" if dark else "light", spread(light(shown, inside)), spread(light(out, inside)); ok(f"{name} glass is as it was beside a card", far(out, shown, rest) == 0, f"{far(out, shown, rest)} of 255 off")
        ok(f"and frosted below it: a little of what is behind shows", had >= 20 and has <= 0.2 * had, f"lights differ by {has:.0f} of 255, in the clear glass by {had:.0f}")
        edge = lambda picture: max(abs(a - b) for v in range(76, 184, 6) for a, b in [(light(picture, [(u, v)])[0], light(picture, [(u + 2, v)])[0]) for u in range(536, 766)]); hard, soft = edge(shown), edge(out)
        ok("and softly: no edge of it is left", hard >= 20 and soft <= 6, f"from a pixel to the second one beside it the light changes by up to {soft:.1f} of 255, in the clear glass by {hard:.0f}")
        first, bare = frosted(shown, over, dark, new="looked at"), frosted(shown, over, dark, new="bound")
        ok("the first picture of an app shows its cards and no others", far(first, out, rest + inside) == 0, f"{far(first, out, rest + inside)} of 255 off; only bound and not told how to be read, the glass flashes by {far(bare, out, rest)}")
        # The squares lie still on the screen: a pane that begins at another pixel shows the same in its cards, but for the grain, which is its own.
        moved = [frosted(shown.copy(m, n, W - m, H - n), over.copy(m, n, W - m, H - n), dark, at=(m, n)) for m, n in ((3, 5), (7, 1))]
        most = max(abs(light(out, [(u, v)])[0] - light(p, [(u - m, v - n)])[0]) for p, (m, n) in zip(moved, ((3, 5), (7, 1))) for u, v in inside[::7]); ok("which stays where it is when the window moves", most <= 4.5, f"at most {most:.1f} of 255, and the grain alone makes 3.6")

def told(): # so Panes.cpp binds what it reads in look() and nowhere else
    source = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "../dynos/Panes.cpp")).read(); body = source.split("static void look(", 1)[1].split("\n}", 1)[0]
    ok("every picture that the glass reads is told how to be read", body.count("->bind()") == 1 and "MIN_FILTER" in body and not re.search(r"(?:surface|[Tt]exture(?:\(\))?)->bind\(\)", source.replace(body, "")))

if __name__ == "__main__":
    told()
    test(); print("Some tests failed." if failed else "All passed."); sys.stdout.flush(); os._exit(failed > 0)
