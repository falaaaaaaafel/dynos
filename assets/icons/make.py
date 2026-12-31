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
BODY = line("M318 366H706", 54) + line("M352 366L379 698A46 46 0 0 0 425 740H599A46 46 0 0 0 645 698L672 366", 54)      # of the bin
ICONS = {
    # what follows from what: lines of text, and where the next word goes
    "axiom": ("#6b7280", "#343a44", line("M318 366H706M318 512H706M318 658H500") + line("M606 604V712", 60, MARK)),
    # white light in, its colours out: red is bent least
    # a page that is lit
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
    # how much light is let in
    "exposure": ("#ec8a3a", "#9c4710", ring(512, 512, 206, 56) + '<path d="M512 306A206 206 0 0 1 512 718Z" fill="#fff"/>' + dot(404, 512, 40)),
    # a star that was not there before, in the bag you carry home
    "nova": ("#3568d4", "#17357e", line("M344 418H680L709 682Q714 734 662 734H362Q310 734 315 682Z", 54) + line("M418 418V384A94 94 0 0 1 606 384V418", 50) + f'<path d="M512 498L536 550L592 556L550 594L561 650L512 622L463 650L474 594L432 556L488 550Z" fill="{MARK}" stroke="{MARK}" stroke-width="22" stroke-linejoin="round"/>'),
    # what is going on inside: it never stands still
    "entropy": ("#4d9e52", "#1c5428", line("M262 548H362L430 344 540 690 610 512H680", 56) + dot(738, 512, 48)),
    # what a body holds: a disk in its case, and the arm that reads it
    "mass": ("#767c86", "#363b43", line("M344 270H680A44 44 0 0 1 724 314V710A44 44 0 0 1 680 754H344A44 44 0 0 1 300 710V314A44 44 0 0 1 344 270Z", 50) + ring(512, 474, 124, 40) + dot(512, 474, 30, "#fff") + line("M634 666L566 556", 40, MARK) + dot(640, 676, 34)),
    # as long as it is long, it takes the same time
    "pendulum": ("#41474f", "#15181c", ring(512, 512, 222, 54) + line("M416 410L512 512 612 446", 46) + line("M512 512L554 620", 30, MARK) + dot(560, 634, 42)),
    # the day from which all others are counted
    "epoch": ("#dd5147", "#8f211b", line("M348 352H676A44 44 0 0 1 720 396V680A44 44 0 0 1 676 724H348A44 44 0 0 1 304 680V396A44 44 0 0 1 348 352Z", 54) + line("M304 476H720", 44) + line("M412 284V350M612 284V350", 50) + dot(604, 602, 46)),
    # many pictures, and the light they were made with
    "spectra": ("#3a93a8", "#144b5a", line("M344 410H680A44 44 0 0 1 724 454V690A44 44 0 0 1 680 734H344A44 44 0 0 1 300 690V454A44 44 0 0 1 344 410Z", 52) + line("M312 672L420 570 512 654 588 590 712 690", 44) + line("M352 314H672", 44) + dot(614, 508, 36)),
    # a body that answers to its own tone
    "resonance": ("#e2603c", "#8f2b12", line("M452 668V356L704 304V616", 52) + dot(406, 668, 72, "#fff") + dot(658, 616, 72)),
    # the smallest thing worth keeping
    "quark": ("#a98243", "#5c4018", line("M348 300H676A44 44 0 0 1 720 344V580L576 724H348A44 44 0 0 1 304 680V344A44 44 0 0 1 348 300Z", 54) + line("M576 716V624A44 44 0 0 1 620 580H712", 44) + line("M400 420H624", 48, MARK) + line("M400 528H500", 48)),
    # where you are on the round earth
    "meridian": ("#4aa46c", "#175a37", line("M512 690C420 580 366 512 366 432A146 146 0 0 1 658 432C658 512 604 580 512 690Z", 54) + dot(512, 432, 54) + line("M384 654C330 668 296 688 296 710C296 750 392 776 512 776S728 750 728 710C728 688 694 668 640 654", 40)),
    # back to what was
    "tachyon": ("#2f8a86", "#0f4644", line("M330 392A218 218 0 1 1 294 520", 56) + line("M322 296V402H428", 56) + line("M524 414V522L604 572", 52, MARK)),
    # letters, built like crystals
    "lattice": ("#5d6f9a", "#2a3553", line("M322 706L512 306 702 706", 60) + line("M396 572H628", 60, MARK)),
    # each setting has its place on a line
    "settings": ("#7d828a", "#3b3f46", line("M306 392H718M306 632H718", 56) + dot(604, 392, 76, "#fff") + dot(420, 632, 76)),
    # a window that came from another house
    "windows": ("#3a86c8", "#164a78", line("M322 340H702A34 34 0 0 1 736 374V666A34 34 0 0 1 702 700H322A34 34 0 0 1 288 666V374A34 34 0 0 1 322 340Z", 52) + line("M300 452H724", 44) + dot(512, 576, 48)),
    # an app that left its telephone
    "android": ("#4c9a57", "#1d5229", line("M420 268H604A36 36 0 0 1 640 304V720A36 36 0 0 1 604 756H420A36 36 0 0 1 384 720V304A36 36 0 0 1 420 268Z", 52) + line("M478 676H546", 40) + dot(512, 470, 58)),
    # what lies on the disk, ready to be taken
    "mac": ("#7a7f88", "#3a3e46", line("M330 300H694L752 566V678A40 40 0 0 1 712 718H312A40 40 0 0 1 272 678V566Z", 52) + line("M290 566H734", 44) + dot(660, 642, 36)),
    # a drop, and the waves that carry it
    "airdrop": ("#2f8cf0", "#0c47a6", line("M330 392A258 258 0 0 1 694 392M410 486A144 144 0 0 1 614 486", 56) + f'<path d="M512 536C566 600 594 642 594 684A82 82 0 0 1 430 684C430 642 458 600 512 536Z" fill="{MARK}"/>'),
    # what comes down lands here
    "downloads": ("#4ba3f5", "#1a5fc4", line("M300 584V684A46 46 0 0 0 346 730H678A46 46 0 0 0 724 684V584", 56) + line("M512 290V566M398 456L512 570 626 456", 60, MARK)),
    # what is not needed any more. Empty it is a line and has its lid; full it is solid, and paper looks out of it
    "trash": ("#868d97", "#434952", BODY + line("M430 366V324A40 40 0 0 1 470 284H554A40 40 0 0 1 594 324V366", 54) + line("M460 474L470 634M564 474L554 634", 44)),
    "trash-full": ("#868d97", "#434952", '<path d="M404 372L436 262 520 296 496 372ZM506 372L534 268 632 300 612 372Z" fill="#ffd60a" stroke="#ffd60a" stroke-width="18" stroke-linejoin="round"/><path d="M352 366L379 698A46 46 0 0 0 425 740H599A46 46 0 0 0 645 698L672 366Z" fill="#fff"/>' + BODY + line("M460 474L470 634M564 474L554 634", 44, "#5f6670")),
    # it falls into its place and stays there
    "installer": ("#4a7bd8", "#1d3f86", line("M512 296V560M404 462L512 570 620 462", 60) + line("M326 700H698", 60, MARK)),
}
for name, (top, bottom, drawing) in ICONS.items():
    with tempfile.NamedTemporaryFile("w", suffix=".svgpart") as f:
        f.write(drawing); f.flush()
        subprocess.run([sys.executable, str(ROOT / "packages/apps/icon.py"), top, bottom, f.name, str(OUT / f"dynos-{name}.svg")], check=True)
print(len(ICONS), "icons in", OUT.relative_to(ROOT))
