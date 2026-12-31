"""Finds the three lights at the upper left of a picture and says how far they are from where the law puts them.
usage: measure.py NAME PICTURE SCALE [ROOM [LIGHTS]]     ROOM: what the compositor has already added around the app (0 or 10)"""
import sys
import numpy as np
from PIL import Image

BAR, SIDE, LIGHT, GAP = 52, 20, 12, 8                    # shell/look/Corner.js, law 5
COLOURS = [(255, 95, 87), (254, 188, 46), (40, 200, 64)]


def measure(picture, scale, many=3):
    """Centre and width of each light, and where the next thing in the bar begins, in px from the corner of the picture."""
    p = np.asarray(Image.open(picture).convert("RGB")).astype(int)[: 90 * scale, : 260 * scale]
    lights = []
    for colour in COLOURS[:many]:
        # How much of each pixel is the light: its edge is mixed with what is behind it, so the middle is right to a tenth of a pixel.
        near = np.sqrt(((p - colour) ** 2).sum(axis=2)) < 26
        if near.sum() < 20 * scale * scale: return None
        y, x = np.nonzero(near)
        cx, cy = x.mean() + 0.5, y.mean() + 0.5
        # How wide: along the row through its middle, how much of each pixel is not the bar. So its darker edge counts too.
        row = p[int(cy), max(0, int(cx - 9 * scale)): int(cx + 9 * scale)]
        far = np.sqrt(((row - row[0]) ** 2).sum(axis=1)); full = np.sqrt(((p[int(cy), int(cx)] - row[0]) ** 2).sum())
        lights.append((cx / scale, cy / scale, np.minimum(1, far / full / 0.8).sum() / scale))
    x0, y0 = round((lights[-1][0] + LIGHT / 2 + 2) * scale), round((lights[0][1] - 9) * scale)
    strip = p[max(0, y0): round((lights[0][1] + 9) * scale), x0:]
    other = np.nonzero((np.abs(strip - strip[:, :1]).max(axis=2) > 24).any(axis=0))[0]
    return lights, (x0 + other[0]) / scale if len(other) else None


if __name__ == "__main__":
    name, picture, scale = sys.argv[1], sys.argv[2], int(sys.argv[3])
    room = int(sys.argv[4]) if len(sys.argv) > 4 else 0
    found = measure(picture, scale, int(sys.argv[5]) if len(sys.argv) > 5 else 3)
    if not found: print(f"FAILED {name} at {scale}: no lights"); sys.exit(1)
    lights, after = found
    middle, step = SIDE + LIGHT / 2 - 10 + room, LIGHT + GAP
    off = max(max(abs(x - middle - i * step), abs(y - middle)) for i, (x, y, _) in enumerate(lights))
    wide = max(abs(w - LIGHT) for *_, w in lights)
    # The compositor of dynOS repeats the first row of the app above it, so nothing may begin in the first two.
    p = np.asarray(Image.open(picture).convert("RGB")).astype(int)
    touched = int((np.abs(p[1:2 * scale] - p[0]).max(axis=(0, 2)) > 8).sum() / scale)
    good = touched <= 2 and off <= 0.55 and wide <= 0.8 and (after is None or after + 10 - room >= SIDE + 3 * LIGHT + 2 * GAP + SIDE - 1.5)
    print("OK    " if good else "FAILED", f"{name} at {scale}: middles " + " ".join(f"{x + 10 - room:.1f}/{y + 10 - room:.1f}" for x, y, _ in lights)
          + f", {lights[0][2]:.1f} wide" + (f", then something at {after + 10 - room:.0f}" if after else "") + (f", {touched} px of something in the first two rows" if touched else ""))
    sys.exit(not good)
