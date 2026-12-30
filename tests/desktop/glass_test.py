#!/usr/bin/env python3
# Is text on liquid glass readable, whatever is behind it? Measures the drawn pixels of the scene GlassProof.
# Usage: glass_test.py GlassProof-0.60.png
import sys
from PySide6.QtGui import QImage
pic = QImage(sys.argv[1]); failed = 0
lin = [c / 255 / 12.92 if c / 255 <= 0.04045 else ((c / 255 + 0.055) / 1.055) ** 2.4 for c in range(256)]
def light(c): return 0.2126 * lin[c >> 16 & 255] + 0.7152 * lin[c >> 8 & 255] + 0.0722 * lin[c & 255]
for i in range(8):
    x0, y0 = 25 + i % 4 * 250, 165 if i > 3 else 15; ink = light(0xf5f5f7 if i > 3 else 0x1d1d1f)
    seen = [light(pic.pixel(x, y)) for y in range(y0 + 6, y0 + 114) for x in range(x0 + 6, x0 + 194)]
    worst = min((max(s, ink) + 0.05) / (min(s, ink) + 0.05) for s in seen)
    good = worst >= 6.8; failed += not good # 7 less the rounding to 256 steps
    print(f"{'OK    ' if good else 'FAILED'} {'dark ' if i > 3 else 'light'} glass over {['black', 'white', 'bars', 'colours'][i % 4]}: contrast at least {worst:.2f}")
print("Some tests failed." if failed else "All passed."); sys.exit(failed > 0)
