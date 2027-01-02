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
zap gauge activity cpu memory-stick thermometer orbit atom magnet move grip-vertical pin pin-off pipette flag bookmark map globe mail message-circle phone gamepad-2 app-window picture-in-picture-2 layers
undo-2 redo-2 save package archive archive-restore funnel arrow-up-down arrow-down-a-z circle-check circle-x circle-alert triangle-alert circle-question-mark loader qr-code hash braces git-branch bug crop scan
sigma delete divide percent ruler flask-conical file-search folder-tree folder-search folder-sync heart image-plus file-cog file-output file-pen file-lock file-x files list-tree inbox plug unplug split-square-horizontal text-cursor-input corner-down-left arrow-down-to-line arrow-up-to-line whole-word regex case-sensitive clock-arrow-up bell-ring send waves fingerprint
""".split()
# Drawn here, because Lucide has none like them: the same 24 x 24 and the same line.
LENS = "<circle cx='11' cy='11' r='8'/> <path d='m21 21-4.3-4.3'/>"
OWN = {
    "chevrons-right": "<path d='m6 17 5-5-5-5'/> <path d='m13 17 5-5-5-5'/>",
    "circle-arrow-down": "<circle cx='12' cy='12' r='10'/> <path d='M12 7v9.5'/> <path d='m8 12.5 4 4 4-4'/>",
    "desktop": "<rect x='2' y='4' width='20' height='16' rx='3'/> <path d='M2 8.5h20'/> <path d='M7 16h10'/>",
    "fast-forward": "<path d='m12 18 8.5-6L12 6Z'/> <path d='m3 18 8.5-6L3 6Z'/>",
    "function": "<path d='M9 4.5c-2.5-.8-3.6.6-3.9 2.6L3.5 17c-.3 2-1.2 3.2-3 2.6'/> <path d='M2 11h5.5'/> <path d='M12 8c-1.5 2.5-1.5 7.5 0 10'/> <path d='M21.5 8c1.5 2.5 1.5 7.5 0 10'/> <path d='m14.5 10.5 4.5 5'/> <path d='m19 10.5-4.5 5'/>",
    "groups": "<rect x='2' y='4' width='5' height='5' rx='1.2'/> <rect x='9.5' y='4' width='5' height='5' rx='1.2'/> <rect x='17' y='4' width='5' height='5' rx='1.2'/> <rect x='2' y='15' width='5' height='5' rx='1.2'/> <rect x='9.5' y='15' width='5' height='5' rx='1.2'/> <rect x='17' y='15' width='5' height='5' rx='1.2'/> <path d='M2 12h20'/>",
    "highlighter": "<path d='m10 15-3-3L16.5 2.8a2 2 0 0 1 2.8 2.8Z'/> <path d='m7 12-2 4 1 1 4-2'/> <path d='M3 21h18'/>",
    "markup": "<circle cx='12' cy='12' r='10'/> <path d='m8 18.8 4-12.8 4 12.8'/> <path d='M9.5 14h5'/>",
    "plus-minus": "<path d='M6 3v7'/> <path d='M2.5 6.5h7'/> <path d='M14.5 19h7'/> <path d='M18 4 7 20.5'/>",
    "rewind": "<path d='M12 18 3.5 12 12 6Z'/> <path d='M21 18l-8.5-6L21 6Z'/>",
    "signs": "<path d='M3 7h6'/> <path d='M6 4v6'/> <path d='M15 7h6'/> <path d='m3.8 15 4.4 4.4'/> <path d='M8.2 15l-4.4 4.4'/> <path d='M15 17.2h6'/> <path d='M18 14.4h.01'/> <path d='M18 20h.01'/>",
    "turn-left": "<rect x='3' y='9' width='12' height='12' rx='2'/> <path d='M20 13v-3a5 5 0 0 0-5-5h-3'/> <path d='m14.5 2-3 3 3 3'/>",
    "zoom-in": LENS + " <path d='M8 11h6'/> <path d='M11 8v6'/>",
    "zoom-one": LENS + " <path d='m9.8 9 1.7-1.2v6.4'/>",
    "zoom-out": LENS + " <path d='M8 11h6'/>",
}
source = pathlib.Path(sys.argv[1]); out = []
for name in sorted(set(NAMES)):
    file = source / "icons" / f"{name}.svg"
    if not file.exists():
        sys.exit(f"Lucide has no icon {name}")
    inner = re.search(r"<svg[^>]*>(.*)</svg>", file.read_text(), re.S).group(1)
    out.append(f'    "{name}": "' + re.sub(r"\s+", " ", inner).strip().replace(" />", "/>").replace('"', "'") + '"')
out = sorted(out + [f'    "{name}": "{shape}"' for name, shape in OWN.items()])
target = pathlib.Path(__file__).resolve().parents[1] / "profile/airootfs/usr/share/dynos/shell/look/glyphs.js"
target.write_text(".pragma library\n\n// Made by build/make-glyphs.py from Lucide, ISC License, Copyright (c) Lucide Icons and Contributors.\n// Drawn on 24 x 24 with a line of 2.\nvar SHAPES = {\n" + ",\n".join(out) + "\n}\n")
print(len(out), "icons,", target.stat().st_size, "bytes")
