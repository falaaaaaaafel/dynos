#!/usr/bin/env python3
# The sounds of dynOS against the physics they claim, and as files: right tones, no crack at either end, never too loud.
# Usage: python3 tests/sounds_test.py
import array, importlib.util, math, pathlib, sys, wave
root = pathlib.Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("make", root / "build/make-sounds.py"); make = importlib.util.module_from_spec(spec); sys.dont_write_bytecode = True; spec.loader.exec_module(make)
failed = 0
def check(what, good):
    global failed; print(("OK     " if good else "FAILED ") + what); failed += not good

check("a free bar has the tones of Euler and Bernoulli", all(abs(a - b) < 2e-3 for a, b in zip(make.bar(4), (1, 2.7565, 5.4039, 8.9330))))
# A half sine of T seconds, summed up in small steps, against the formula for its spectrum.
good = True
for f, T in ((200, 0.001), (900, 0.001), (2600, 0.0006), (500, 0.001)):
    n = 4000; re = im = 0
    for i in range(n):
        t = (i + 0.5) / n * T; s = math.sin(math.pi * t / T) * math.pi / (2 * T) * T / n; re += s * math.cos(2 * math.pi * f * t); im += s * math.sin(2 * math.pi * f * t)
    good &= abs(math.hypot(re, im) - make.push(f, T)) < 1e-3
check("a touch wakes the tones that half a sine contains", good)
flights = [b[0] - a[0] for a, b in zip(make.bounces(0.23, 0.74, 5), make.bounces(0.23, 0.74, 5)[1:])]
check("each flight of the ball is shorter by its restitution", all(abs(b / a - 0.74) < 1e-9 for a, b in zip(flights, flights[1:])))

def power(x, f, rate):                    # Goertzel: how much of this tone is in it
    c = 2 * math.cos(2 * math.pi * f / rate); a = b = 0.0
    for v in x: a, b = v + c * a - b, a
    return math.sqrt(max(0, a * a + b * b - c * a * b)) / len(x)
heard = {"desktop-login": (make.D4, make.A4, make.D5), "complete": (make.A4, make.D5), "power-plug": (make.D5, make.A5), "battery-low": (make.D5, make.A4, make.D4), "dialog-error": (233.08,)}
files = sorted((root / "profile/airootfs/usr/share/sounds/dynos/stereo").glob("*.wav"))
check("all seven are there, and the theme names their folder", len(files) == 7 and "[stereo]" in (root / "profile/airootfs/usr/share/sounds/dynos/index.theme").read_text())
for path in files:
    with wave.open(str(path)) as f: rate, raw = f.getframerate(), array.array("h", f.readframes(f.getnframes()))
    if sys.byteorder == "big": raw.byteswap()
    left, right = raw[0::2], raw[1::2]; top = max(map(abs, raw)) / 32767; n = len(left)
    quiet = all(side[0] == 0 and max(map(abs, side[-48:])) < 0.004 * 32767 for side in (left, right))
    level = all(abs(sum(side) / n) < 20 for side in (left, right)); jump = max(abs(b - a) for a, b in zip(left, left[1:])) / 32767
    check(f"{path.stem}: {n / rate:.1f} s, peak {20 * math.log10(top):.1f} dB, no crack, no hum of its own", 0.1 < top < 0.26 and quiet and level and jump < 0.8 * top)
    if path.stem in heard:
        mix = [a + b for a, b in zip(left, right)][:rate]; tones = heard[path.stem]; between = [t * 1.03 for t in tones] + [t * 0.965 for t in tones]
        check(f"{path.stem}: its tones are the ones that were meant", min(power(mix, t, rate) for t in tones) > 2.5 * max(power(mix, t, rate) for t in between))
sys.exit(1 if failed else 0)
