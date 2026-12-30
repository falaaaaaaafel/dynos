#!/usr/bin/env python3
"""Cuts the signs of keys out of Inter (rsms.me/inter, SIL Open Font License 1.1, no reserved name), for sign-keys.
usage: make-signs.py InterVariable.ttf profile/airootfs/usr/share/dynos/keys/signs.ttf"""
import sys

from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib import instancer

font = instancer.instantiateVariableFont(TTFont(sys.argv[1]), {"opsz": 14})
options = subset.Options()
options.layout_features, options.name_IDs, options.hinting = [], [0, 1, 2, 13, 14], False
cutter = subset.Subsetter(options)
cutter.populate(text="⌘⌥⇧⌃⎋⌫⌦↩⏎⇥⇤←→↑↓⇞⇟↖↘␣⇪")
cutter.subset(font)
for record in font["name"].names:
    if record.nameID == 1:
        record.string = "dynOS Keys"
font.save(sys.argv[2])
