#!/usr/bin/env python3
"""The icon of Horizon: an event horizon. What a black hole with a disk of hot gas looks like, worked out and not drawn.

Around a mass without spin (Schwarzschild, M = 1) the ray of each pixel is followed back to where its light comes from: u'' + u = 3u^2
with u = 1/r. Rays that pass closer than sqrt(27) M never come back: that is the dark. The others meet the disk, which is seen from almost
beside it, up to three times: in front, above (its far side, bent over the hole) and below. Its gas goes around at r^-3/2, so the side that
comes nearer is brighter and bluer and the other one dimmer and redder; gravity takes some of the colour of both. The brightness of that is
held back a little, as in films, or one half would be all there is to see. Needs numpy and Pillow: make-horizon.py [OUT.png]"""
import pathlib, re, sys
import numpy as np
from PIL import Image, ImageDraw

LOOK = pathlib.Path(__file__).parent.parent / "profile/airootfs/usr/share/dynos/shell/look"
OUT, N = 512, 2048                                     # the picture, and how many rays it has on a side
HALF, INCLINE, TILT = 17.4, 83.5, -16                  # half the picture in M; degrees from above the disk; degrees it is turned in the picture
INNER, OUTER, LOW = 4.9, 13.6, .35                     # the disk from and to; how far below the middle the hole is
BEAM, GAIN = .75, 1.6                                  # 4 is what nature does, 0 nothing at all
WARM = [(.40, "#8a1c00"), (.62, "#e4560c"), (.78, "#ff9a2e"), (.95, "#ffd07c"), (1.12, "#fff1d6"), (1.35, "#f2f6ff")]  # colour that was sent: 1
SKY = [(0, "#0b0e2a"), (.5, "#090c28"), (1, "#03040c")]
Y, X = (np.mgrid[0:N, 0:N] + .5) / N


def rgb(hexes):
    return (np.array([int(hexes[i:i + 2], 16) for i in (1, 3, 5)]) / 255) ** 2.2


def ramp(t, stops):
    colours = np.array([rgb(c) for _, c in stops])
    return np.stack([np.interp(t, [at for at, _ in stops], colours[:, k]) for k in range(3)], -1)


def half_size(a):
    return a.reshape(N // 2, 2, N // 2, 2, *a.shape[2:]).mean((1, 3))


def blur(a, r):
    n = len(a)
    f = np.fft.rfftfreq(n)[None, :] ** 2 + np.fft.fftfreq(n)[:, None] ** 2
    k = np.exp(-2 * (np.pi * r) ** 2 * f)
    return np.stack([np.clip(np.fft.irfft2(np.fft.rfft2(a[..., c]) * k, (n, n)), 0, None) for c in range(a.shape[2])], -1)


def rays(b, turns=3.2 * np.pi, n=1600):
    """u at each of n angles for every distance b at which a ray would pass if it were straight; 1 once it fell in, 0 once it is away"""
    h, u, v = turns / n, np.zeros_like(b), 1 / b
    out, fell = np.zeros((n + 1, len(b))), np.zeros(len(b), bool)
    bend = lambda u: 3 * u * u - u
    for i in range(1, n + 1):
        k1, l1 = v, bend(u)
        k2, l2 = v + h / 2 * l1, bend(u + h / 2 * k1)
        k3, l3 = v + h / 2 * l2, bend(u + h / 2 * k2)
        k4, l4 = v + h * l3, bend(u + h * k3)
        u, v = u + h / 6 * (k1 + 2 * k2 + 2 * k3 + k4), v + h / 6 * (l1 + 2 * l2 + 2 * l3 + l4)
        fell |= u > .5
        away = u < 0
        u, v = np.where(fell, .5, np.where(away, 0, u)), np.where(fell | away, 0, v)
        out[i] = np.where(fell, 1, u)
    return out, h


def hole():
    """For every pixel: light, its colour, how much of the sky behind is still seen, and the dark"""
    x, y, t, i = (X * 2 - 1) * HALF, -(Y * 2 - 1) * HALF + LOW, np.radians(TILT), np.radians(INCLINE)
    a, b = x * np.cos(t) + y * np.sin(t), -x * np.sin(t) + y * np.cos(t)
    far = np.hypot(a, b) + 1e-6
    grid = np.linspace(.02, far.max() + .01, 2400)
    table, h = rays(grid)
    first = np.arctan2(-np.cos(i), b / far * np.sin(i)) % np.pi  # the angle at which the ray goes through the plane of the disk
    at = (far - grid[0]) / (grid[1] - grid[0])
    col = np.clip(at.astype(int), 0, len(grid) - 2)
    fc = at - col
    light, sent, clear = np.zeros_like(x), np.zeros_like(x), np.ones_like(x)
    for k in range(3):
        phi = (first + k * np.pi) / h
        row = np.clip(phi.astype(int), 0, len(table) - 2)
        fr = phi - row
        u = (table[row, col] * (1 - fr) + table[row + 1, col] * fr) * (1 - fc) + (table[row, col + 1] * (1 - fr) + table[row + 1, col + 1] * fr) * fc
        r = 1 / np.clip(u, 1e-4, 1)
        there = np.clip((r - INNER) / .55, 0, 1) * np.clip((OUTER - r) / (OUTER * .42), 0, 1)
        there = there * there * (3 - 2 * there)
        shift = np.sqrt(np.clip(1 - 3 / np.maximum(r, 3.01), 0, 1)) / np.maximum(1 + r ** -1.5 * a * np.sin(i), .2)
        shines = clear * there * (INNER / r) ** 1.5 * shift ** BEAM * (1 + .05 * np.sin(r * 4.3))
        light += shines
        sent += shines * shift
        clear *= 1 - np.clip(there * 1.15, 0, .97)
    dark = np.clip((np.sqrt(27) - far) * N / HALF / 2, 0, 1)
    return light, np.where(light > 1e-6, sent / np.maximum(light, 1e-6), 1), clear, dark


def stars():
    """A few, and none of them where the hole would have bent its light away"""
    rng, out = np.random.default_rng(8), np.zeros((N // 2, N // 2))
    y, x = (np.mgrid[0:N // 2, 0:N // 2] + .5) / (N // 2)
    for _ in range(16):
        at, size, strong = rng.uniform(.11, .89, 2), rng.uniform(1, 3.2) / 1024, rng.uniform(.25, 1)
        if np.hypot(*(at - .5)) > .27:
            out += strong * np.exp(-((x - at[0]) ** 2 + (y - at[1]) ** 2) / (2 * size ** 2))
    return out[..., None]


def plate():
    """The plate that all icons of this system have"""
    path = re.search(r'd="(M[^"]+Z)"', (LOOK / "plate.svg").read_text())[1]
    mask = Image.new("L", (N, N))
    ImageDraw.Draw(mask).polygon([tuple(float(v) * N / 1024 for v in p.split()) for p in re.findall(r"[\d.]+ [\d.]+", path)], fill=255)
    return half_size(np.asarray(mask) / 255)


def main(path):
    light, shift, clear, dark = hole()
    glow = ramp(shift, WARM) * (light * GAIN)[..., None] + np.clip(light * GAIN - .8, 0, None)[..., None] * .7  # what is too bright is white
    glow, clear, dark, mask = half_size(glow), half_size(clear)[..., None], half_size(dark)[..., None], plate()
    y = half_size(Y)
    haze = (blur(glow, 7) * .30 + blur(glow, 28) * .28 + blur(glow, 85) * .30) * (1 - .94 * dark * clear)  # none in front of the dark
    c = (ramp((y * 1024 - 100) / 824, SKY) + stars()) * clear * (1 - dark) + glow + haze
    c = np.where(c > .8, .8 + .2 * (1 - np.exp(-(c - .8) / .2)), c) ** (1 / 2.2)
    rim = np.clip(mask - blur(mask[..., None], 3.2)[..., 0], 0, 1) * 2.2 * np.interp(y, [.1, .42, .9], [.35, .04, .14])
    c += (1 - c) * np.clip(rim, 0, 1)[..., None]
    done = (np.dstack([np.clip(c, 0, 1), mask]) * 255 + .5).astype(np.uint8)
    Image.fromarray(done, "RGBA").resize((OUT, OUT), Image.LANCZOS).save(path, optimize=True)


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else LOOK / "horizon.png")
