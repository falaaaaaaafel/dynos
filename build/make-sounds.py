#!/usr/bin/env python3
# The sounds of dynOS, worked out from the physics of what is struck: no recordings. Writes the sound theme "dynos".
# Usage: python3 build/make-sounds.py [folder, default profile/airootfs/usr/share/sounds/dynos]
#
# A thing that is struck swings in its modes, each a sine that dies away:
#   which tones   a free bar bends by EI·y'''' = −ρA·ÿ, so its tones lie at (βᵢL)² with cos(βL)·cosh(βL) = 1: 1 : 2.757 : 5.404 : 8.933;
#                 a glass (a ring) by f ∝ n(n²−1)/√(n²+1), n = 2, 3, 4 …: 1 : 2.828 : 5.423 : 8.771
#   how long      losses inside grow with the square of the tone, those into the air do not depend on it: 1/τ = a + b·f²
#   how bright    two balls touch for T seconds (Hertz), a push shaped like half a sine: its spectrum |cos(πfT) / (1 − (2fT)²)|; a hard
#                 and quick touch wakes the high tones, a soft one does not
import array, math, pathlib, sys, wave

RATE = 48000

def bar(count=5):
    tones = []
    for i in range(count):                # Newton's method, from (i + 3/2)π, where the roots nearly are
        x = (i + 1.5) * math.pi
        for _ in range(20):
            x -= (math.cos(x) - 1 / math.cosh(x)) / (-math.sin(x) + math.sinh(x) / math.cosh(x) ** 2)
        tones.append(x * x)
    return [t / tones[0] for t in tones]
def ring(count=6):
    f = [n * (n * n - 1) / math.sqrt(n * n + 1) for n in range(2, 2 + count)]
    return [x / f[0] for x in f]

# a: 1/s, b: s; how loud each mode is where it is struck: at a quarter of the length, or at the rim
MATERIALS = {"glass": (ring(), 2.6, 5.5e-7), "steel": (bar(), 3.4, 2.4e-7), "wood": (bar(4), 26.0, 9.0e-6)}

def push(f, touch):
    x = 2 * f * touch
    return math.pi / 4 if abs(x - 1) < 1e-6 else abs(math.cos(math.pi * f * touch) / (1 - x * x))

class Sound:
    def __init__(self, seconds): self.n = int(seconds * RATE); self.left = [0.0] * self.n; self.right = [0.0] * self.n

    # at: seconds; tone: Hz of the lowest mode; touch: seconds of contact; side: −1 left … 1 right
    def strike(self, at, tone, material="glass", loud=1.0, touch=0.0006, side=0.0, longer=1.0):
        ratios, a, b = MATERIALS[material]; first = int(at * RATE)
        for i, ratio in enumerate(ratios):
            f = tone * ratio
            if f > 17000: break
            loss = (a + b * f * f) / longer; size = loud * push(f, touch) / (1 + 0.6 * i)
            w = 2 * math.pi * f / RATE; keep = math.exp(-loss / RATE); c = 2 * math.cos(w) * keep; d = keep * keep
            here = max(-1, min(1, side + 0.25 * (-1) ** i)); l = size * math.cos((here + 1) * math.pi / 4); r = size * math.sin((here + 1) * math.pi / 4)
            y1, y2 = 0.0, -math.sin(w) / keep  # a sine that starts at 0: y[n] = c·y[n−1] − d·y[n−2]
            for n in range(first, min(self.n, first + int(8 / loss * RATE))):
                self.left[n] += y1 * l; self.right[n] += y1 * r
                y1, y2 = c * y1 - d * y2, y1

    # The walls of a small room answer: a few reflections, each later and weaker, other ones for each ear.
    def room(self, amount=0.16):
        for side, delays in ((self.left, (0.0113, 0.0197, 0.0311)), (self.right, (0.0131, 0.0223, 0.0287))):
            dry = side[:]
            for k, late in enumerate(delays):
                d, g = int(late * RATE), amount * 0.62 ** k
                for n in range(d, self.n): side[n] += dry[n - d] * g

    def save(self, path, peak):
        top = max(max(map(abs, self.left)), max(map(abs, self.right))); scale = 10 ** (peak / 20) / top * 32767
        out = array.array("h"); fade = int(0.03 * RATE)
        for n in range(self.n):
            e = min(1.0, (self.n - n) / fade) * scale
            out.append(round(self.left[n] * e)); out.append(round(self.right[n] * e))
        if sys.byteorder == "big": out.byteswap()
        with wave.open(str(path), "wb") as f: f.setnchannels(2); f.setsampwidth(2); f.setframerate(RATE); f.writeframes(out.tobytes())

# Times of a ball that is dropped and keeps `restitution` of its speed at each impact: each flight is that much shorter.
def bounces(first, restitution, count):
    t, flight, out = 0.0, first, []
    for i in range(count): out.append((t, restitution ** i)); t += flight; flight *= restitution
    return out

D4, FIS4, A4, D5, FIS5, A5, D6 = 293.66, 369.99, 440.0, 587.33, 739.99, 880.0, 1174.66

def sounds():
    s = Sound(2.6)                        # the desktop is there: a ball falls on glasses, each higher than the one before
    for (t, v), tone, side in zip(bounces(0.23, 0.74, 5), (D4, A4, D5, FIS5, A5), (-0.5, 0.2, -0.1, 0.5, 0)): s.strike(0.02 + t, tone, "glass", 0.55 + 0.45 * v, 0.0011, side, 1.5)
    s.room(0.2); yield "desktop-login", s, -13
    s = Sound(1.1)                        # power: two steel balls touch, the push goes on into the glass
    s.strike(0.0, 1568, "steel", 0.4, 0.00022, -0.3, 0.35); s.strike(0.055, D5, "glass", 1, 0.0009, 0.2); s.strike(0.055, A5, "glass", 0.5, 0.0009, 0.3); s.room(); yield "power-plug", s, -15
    s = Sound(0.75)                       # no: a dull knock, twice
    for t, v in ((0, 1), (0.115, 0.8)): s.strike(t, 233.08, "wood", v, 0.0019, 0, 1.6)
    s.room(0.1); yield "dialog-error", s, -13
    s = Sound(1.2)                        # done: from the fifth up to the octave
    s.strike(0, A4, "glass", 0.8, 0.0010, -0.2); s.strike(0.13, D5, "glass", 1, 0.0010, 0.2); s.room(); yield "complete", s, -16
    s = Sound(1.0)                        # the Trash: small hard things fall and come to rest
    for k, (tone, side) in enumerate(((2217, -0.5), (1865, 0.4), (2794, 0.0))):
        for t, v in bounces(0.115 - 0.02 * k, 0.62, 6): s.strike(0.045 * k + t, tone * (1 + 0.013 * k), "wood", v * (1 - 0.18 * k), 0.00012, side, 0.8)
    s.room(0.22); yield "trash-empty", s, -16
    s = Sound(0.4)                        # a picture of the screen: a shutter opens and closes
    for t, v in ((0, 0.7), (0.062, 1)): s.strike(t, 1480, "wood", v, 0.00008, 0, 0.5); s.strike(t + 0.004, 3136, "steel", v * 0.16, 0.00006, 0.2, 0.12)
    s.room(0.12); yield "screen-capture", s, -16
    s = Sound(1.6)                        # the battery is nearly empty: a glass that falls
    s.strike(0, D5, "glass", 1, 0.0012, -0.1); s.strike(0.21, A4, "glass", 0.9, 0.0014, 0.1); s.strike(0.42, D4, "glass", 0.9, 0.0017, 0); s.room(); yield "battery-low", s, -14

if __name__ == "__main__":
    root = pathlib.Path(__file__).resolve().parents[1]
    to = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else root / "profile/airootfs/usr/share/sounds/dynos"
    (to / "stereo").mkdir(parents=True, exist_ok=True)
    (to / "index.theme").write_text("[Sound Theme]\nName=dynOS\nComment=Struck glass, steel and wood, worked out by build/make-sounds.py\nInherits=freedesktop\nDirectories=stereo\n\n[stereo]\nOutputProfile=stereo\n")
    for name, sound, peak in sounds():
        sound.save(to / "stereo" / f"{name}.wav", peak); print(f"{name}: {sound.n / RATE:.1f} s")
