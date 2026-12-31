#!/usr/bin/env python3
# Writes the line icons of the desktop (look/glyphs.js) from Lucide (https://lucide.dev, ISC licence).
# Usage: make-glyphs.py FOLDER_OF_lucide-static     (npm package lucide-static, unpacked)
import pathlib, re, sys
NAMES = """
folder folder-open folder-plus folder-up folder-heart file file-text file-image file-video file-audio file-archive file-code file-spreadsheet file-plus files
house monitor hard-drive usb server network cloud smartphone download image images film music book-open trash trash-2 star clock history tag tags
search x plus minus check chevron-left chevron-right chevron-up chevron-down chevrons-up-down arrow-left arrow-right arrow-up arrow-down arrow-up-right ellipsis menu
layout-grid list columns-3 gallery-thumbnails table-2 panel-left panel-right panel-bottom square-split-horizontal square-split-vertical rows-2 columns-2 maximize minimize
eye eye-off share share-2 copy clipboard clipboard-paste scissors pencil pencil-line link external-link info lock lock-open key shield eject rotate-cw rotate-ccw refresh-cw repeat arrow-left-right replace
sliders-horizontal settings settings-2 palette sun moon sun-moon contrast type bold italic keyboard mouse-pointer hand accessibility
wifi wifi-off bluetooth battery battery-charging volume volume-1 volume-2 volume-x mic mic-off camera video cast printer airplay
play pause square circle circle-dot skip-back skip-forward power log-out user users bell bell-off calendar calculator terminal square-terminal command option sparkles wand-sparkles bot
zap gauge activity cpu memory-stick thermometer orbit atom magnet move grip-vertical pin pin-off flag bookmark map globe mail message-circle phone gamepad-2 app-window picture-in-picture-2 layers
undo-2 redo-2 save package archive archive-restore funnel arrow-up-down arrow-down-a-z circle-check circle-x circle-alert triangle-alert circle-question-mark loader qr-code hash braces git-branch bug crop scan
sigma delete divide percent ruler flask-conical file-search folder-tree folder-search folder-sync heart image-plus file-cog file-output file-pen file-lock file-x files list-tree inbox plug unplug split-square-horizontal text-cursor-input corner-down-left arrow-down-to-line arrow-up-to-line whole-word regex case-sensitive clock-arrow-up bell-ring send waves fingerprint
""".split()
source = pathlib.Path(sys.argv[1]); out = []
for name in sorted(set(NAMES)):
    file = source / "icons" / f"{name}.svg"
    if not file.exists():
        sys.exit(f"Lucide has no icon {name}")
    inner = re.search(r"<svg[^>]*>(.*)</svg>", file.read_text(), re.S).group(1)
    out.append(f'    "{name}": "' + re.sub(r"\s+", " ", inner).strip().replace(" />", "/>").replace('"', "'") + '"')
target = pathlib.Path(__file__).resolve().parents[1] / "profile/airootfs/usr/share/dynos/shell/look/glyphs.js"
target.write_text(".pragma library\n\n// Made by build/make-glyphs.py from Lucide, ISC License, Copyright (c) Lucide Icons and Contributors.\n// Drawn on 24 x 24 with a line of 2.\nvar SHAPES = {\n" + ",\n".join(out) + "\n}\n")
print(len(out), "icons,", target.stat().st_size, "bytes")
