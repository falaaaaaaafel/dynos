#!/usr/bin/env python3
# Puts a drawing on the plate that all icons of dynOS share: 824 of 1024 pixels, corners |x|^n + |y|^n = r^n with n = 3.022
# (look/Corner.js) and r = 0.419 / 2 of the side times the reach of that curve, light from above.
# The plate itself stands in shape-icon, which gives the pictures of all other apps the same one.
# Usage: icon.py TOP_COLOUR BOTTOM_COLOUR DRAWING.svg-fragment OUT.svg     The drawing uses 0..1024 in both directions.
import importlib.machinery, importlib.util, pathlib, sys
sys.dont_write_bytecode = True
top, bottom, drawing, out = sys.argv[1:]
file = pathlib.Path(__file__).resolve().parents[2] / "profile/airootfs/usr/local/lib/dynos/shape-icon"
shape = importlib.util.module_from_spec(importlib.util.spec_from_loader("shape", importlib.machinery.SourceFileLoader("shape", str(file)))); shape.__spec__.loader.exec_module(shape)
open(out, "w", encoding="utf-8").write(shape.tile([top, bottom], open(drawing, encoding="utf-8").read().strip()))
