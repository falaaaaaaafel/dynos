#!/usr/bin/env python3
# Draws the icons of the apps that dynOS renames (apps.conf): white lines and one yellow mark on the shared plate
# (packages/apps/icon.py). Usage: assets/icons/make.py   Writes profile/airootfs/usr/share/icons/hicolor/scalable/apps/dynos-NAME.svg
import subprocess, sys, tempfile
from pathlib import Path
ROOT = Path(__file__).resolve().parents[2]; OUT = ROOT / "profile/airootfs/usr/share/icons/hicolor/scalable/apps"; OUT.mkdir(parents=True, exist_ok=True)
MARK = "#ffd60a"
def line(d, width=60, colour="#fff"): return f'<path d="{d}" fill="none" stroke="{colour}" stroke-width="{width}" stroke-linecap="round" stroke-linejoin="round"/>'
def dot(x, y, r=46, colour=MARK): return f'<circle cx="{x}" cy="{y}" r="{r}" fill="{colour}"/>'
def ring(x, y, r, width=60): return f'<circle cx="{x}" cy="{y}" r="{r}" fill="none" stroke="#fff" stroke-width="{width}"/>'
ICONS = {
    # what follows from what: lines of text, and where the next word goes
    "axiom": ("#6b7280", "#343a44", line("M318 366H706M318 512H706M318 658H500") + line("M606 604V712", 60, MARK)),
    # white light in, its colours out: red is bent least
    "prism": ("#343a46", "#0f1116", line("M176 566L396 506", 40) + line("M628 506L848 560", 30, "#ff453a") + line("M640 530L842 612", 30, MARK) + line("M652 554L828 662", 30, "#0a84ff") + line("M512 318L722 690H302Z", 56)),
    # a page that is lit
    "lumen": ("#e5484d", "#96202a", line("M566 296H376A40 40 0 0 0 336 336V688A40 40 0 0 0 376 728H648A40 40 0 0 0 688 688V418Z", 56) + dot(512, 560, 64)),
    # one particle of light on its way
    "photon": ("#1f9d8b", "#0a514b", line("M446 352L706 512 446 672Z", 60) + dot(318, 512)),
    # where a lens brings the light together
    "focal": ("#8b9097", "#494d54", line("M420 352L456 300H568L604 352H686A48 48 0 0 1 734 400V660A48 48 0 0 1 686 708H338A48 48 0 0 1 290 660V400A48 48 0 0 1 338 352Z", 52) + ring(512, 526, 104, 48) + dot(512, 526, 34)),
    # more in the same room, the deeper the more
    "density": ("#9c6f45", "#573a20", line("M322 706H702M322 634H702M322 548H702M322 444H702", 44) + dot(512, 336, 44)),
    # the parts that make a sound its own
    "timbre": ("#d9527c", "#84204a", line("M316 470V554M414 384V640M610 420V604M708 484V540", 56) + line("M512 300V724", 56, MARK)),
    # a sheet, and the light that passes over it
    "scatter": ("#3f9fd6", "#175a8e", line("M306 420V346A40 40 0 0 1 346 306H420M604 306H678A40 40 0 0 1 718 346V420M718 604V678A40 40 0 0 1 678 718H604M420 718H346A40 40 0 0 1 306 678V604", 56) + line("M330 512H694", 56, MARK)),
    # what presses leaves its shape
    "imprint": ("#63808f", "#2d434f", line("M392 430V312H632V430M392 640H338A40 40 0 0 1 298 600V470A40 40 0 0 1 338 430H686A40 40 0 0 1 726 470V600A40 40 0 0 1 686 640H632", 52) + line("M392 580H632V720H392Z", 52) + dot(650, 506, 26)),
    # what is near stays near
    "orbit": ("#3d82f0", "#153f94", '<g transform="rotate(-32 512 512)"><ellipse cx="512" cy="512" rx="262" ry="112" fill="none" stroke="#fff" stroke-width="48"/></g>' + dot(512, 512, 62, "#fff") + dot(734, 373, 48)),
    # how much light is let in
    "exposure": ("#ec8a3a", "#9c4710", ring(512, 512, 206, 56) + '<path d="M512 306A206 206 0 0 1 512 718Z" fill="#fff"/>' + dot(404, 512, 40)),
    # each setting has its place on a line
    "settings": ("#7d828a", "#3b3f46", line("M306 392H718M306 632H718", 56) + dot(604, 392, 76, "#fff") + dot(420, 632, 76)),
    # a telephone and a computer that pull on each other
    "hub": ("#2f9e6e", "#0f5238", line("M330 330H414A34 34 0 0 1 448 364V660A34 34 0 0 1 414 694H330A34 34 0 0 1 296 660V364A34 34 0 0 1 330 330Z", 52) + line("M598 400H704A34 34 0 0 1 738 434V590A34 34 0 0 1 704 624H598", 52) + dot(546, 512, 46)),
    # a window that came from another house
    "windows": ("#3a86c8", "#164a78", line("M322 340H702A34 34 0 0 1 736 374V666A34 34 0 0 1 702 700H322A34 34 0 0 1 288 666V374A34 34 0 0 1 322 340Z", 52) + line("M300 452H724", 44) + dot(512, 576, 48)),
    # an app that left its telephone
    "android": ("#4c9a57", "#1d5229", line("M420 268H604A36 36 0 0 1 640 304V720A36 36 0 0 1 604 756H420A36 36 0 0 1 384 720V304A36 36 0 0 1 420 268Z", 52) + line("M478 676H546", 40) + dot(512, 470, 58)),
    # what lies on the disk, ready to be taken
    "mac": ("#7a7f88", "#3a3e46", line("M330 300H694L752 566V678A40 40 0 0 1 712 718H312A40 40 0 0 1 272 678V566Z", 52) + line("M290 566H734", 44) + dot(660, 642, 36)),
    # it falls into its place and stays there
    "installer": ("#4a7bd8", "#1d3f86", line("M512 296V560M404 462L512 570 620 462", 60) + line("M326 700H698", 60, MARK)),
}
for name, (top, bottom, drawing) in ICONS.items():
    with tempfile.NamedTemporaryFile("w", suffix=".svgpart") as f:
        f.write(drawing); f.flush()
        subprocess.run([sys.executable, str(ROOT / "packages/apps/icon.py"), top, bottom, f.name, str(OUT / f"dynos-{name}.svg")], check=True)
print(len(ICONS), "icons in", OUT.relative_to(ROOT))
