#!/usr/bin/env python3
"""Works in the window of one app of packages/crafts as a person does: opens a file, changes it with the keyboard and the menus, tries to
close it without saving, saves it, ends the app, has another program read the file, and opens it again. Pictures of the window in use.

Usage, inside a session bus and as a normal user: work_test.py APP FOLDER FILE
"""
import json
import os
import shutil
import subprocess
import sys
import time

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from window_test import APPS, FAILED, FIRST_NAME, App, Desktop, check, items, out, press, until  # noqa: E402

WORDS = "Written in the window"


def keys(*parts):
    """`ctrl+s` is a shortcut, `=text` is typed, anything else the name of a key."""
    for part in parts:
        if part.startswith("="):
            subprocess.run(["wtype", "-d", "80", part[1:]], check=False)
        else:
            *held, key = part.split("+")
            subprocess.run(["wtype", *[word for name in held for word in ("-M", name)], "-k", key, *[word for name in held for word in ("-m", name)]], check=False)
        time.sleep(.25)


# ---- what a person does, and how another program sees that it is in the file -----------------------------------------------

def theorem(_app):
    keys("ctrl+End", "=" + " " + WORDS)


def theorem_kept(file):
    import docx
    paper = docx.Document(file)
    return any(WORDS in text.text for text in paper.paragraphs) and paper.tables[0].cell(2, 2).text == "cell 8"


def tensor(_app):
    # The first sign opens the cell. Tensor loses what comes before the cell is open.
    keys(*["Down"] * 20, "=" + "=", "=" + "6*7", "Return")


def tensor_kept(file):
    import openpyxl
    values, formulas = openpyxl.load_workbook(file, data_only=True)["Data"], openpyxl.load_workbook(file)["Data"]
    return (values["A21"].value, formulas["A21"].value, formulas["D13"].value) == (42, "=6*7", "=SUM(D2:D11)")


def parallax(_app):
    # All boxes of the slide, the text of the first, and out of it again. Tab would go to the buttons: nobody has clicked on the slide.
    keys("ctrl+a", "F2", "=" + WORDS, "Escape", "Escape")


def parallax_kept(file):
    from roundtrip import slides
    found = slides(file)
    return WORDS in found[0] and "The second slide" in found[2]


def pixel(picture, x, y):
    return out("magick", picture, "-depth", "8", "-format", f"%[hex:u.p{{{x},{y}}}]", "info:").strip()[:6].upper()


def near(colour, wanted, by=12):
    parts = lambda text: [int(text[at:at + 2], 16) for at in (0, 2, 4)]
    return len(colour) == 6 and all(abs(one - two) <= by for one, two in zip(parts(colour), parts(wanted)))


def chroma(app):
    app.bus("Choose", "ss", "layer.newAdjustmentLayer.invert", "")
    time.sleep(1)
    keys("Return")


def chroma_kept(file):
    from roundtrip import psd_layers
    merged = file + ".png"
    subprocess.run(["magick", file + "[0]", merged], check=True)
    # The top of the picture was D03020.
    return len(psd_layers(file)[1]) == 4 and near(pixel(merged, 300, 0), "2FCFDF")


def clips(file):
    with open(file, encoding="utf-8") as text:
        project = json.load(text)["project"]
    cut = next(item["kind"]["Sequence"] for item in project["items"].values() if "Sequence" in item["kind"])
    return [len(track["items"]) for track in cut["video_tracks"]]


def momentum(_app):
    keys(*["Right"] * 10, "ctrl+k")


def momentum_kept(file):
    picture = file + ".png"
    subprocess.run(["filmcraft-cli", "--data-dir", file + "-data", "--project", file, "render", "--seconds", "1", "--out", picture], check=True, stdout=subprocess.DEVNULL)
    return sum(clips(file)) == 4 and os.path.getsize(picture) > 10000


def vector(_app):
    keys("ctrl+a", *["Right"] * 20)


def vector_kept(file):
    picture = file + ".png"
    subprocess.run(["rsvg-convert", "-w", "400", "-h", "300", file, "-o", picture], check=True)
    # The green circle ended at 350; now it ends at 370.
    return near(pixel(picture, 365, 80), "30A050") and not near(pixel(picture, 255, 80), "30A050")


def kinetic(app):
    # The names of its entries are numbers, and most need a layer that was chosen. This one adds a layer and asks nothing.
    new = next(entry for _above, entry in items(app.menus()) if entry["label"] == "Null Object")
    app.bus("Choose", "ss", new["id"], "")


def kinetic_kept(file):
    return os.path.getsize(file) > 1000


def main():
    app, folder, source = sys.argv[1], os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
    program, name = APPS[app]
    change, kept = globals()[app], globals()[app + "_kept"]
    os.makedirs(folder, exist_ok=True)
    file = os.path.join(folder, "work" + os.path.splitext(source)[1])
    shutil.copy(source, file)
    if app == "momentum":
        # The clip lies beside its project.
        shutil.copy(os.path.join(os.path.dirname(source), "clip.mp4"), folder)
    before = open(file, "rb").read()
    desktop = Desktop(folder)
    desktop.keyboard(True)
    desktop.set_look(dark=False)
    window = App(desktop, program, app + "-work", [file])
    if not check("it opens the file", bool(window.window()), f"{window.start:.1f} s"):
        sys.exit(1)
    until(window.menus, 20, .3)
    desktop.settled(app + "-work-opened")
    change(window)
    desktop.settled(app + "-work-changed")
    check("nothing is written before it is saved", open(file, "rb").read() == before)
    title = lambda: window.window().get("name") or ""
    check("the title says that there are changes", bool(until(lambda: "Edited" in title(), 5)), title())

    # Closing now would lose the work: the app has to ask, and Escape keeps it open.
    out("swaymsg", f"[pid={window.process.pid}] kill")
    time.sleep(2)
    check("closing with changes asks first", window.alive())
    desktop.settled(app + "-work-asked")
    keys("Escape")
    time.sleep(.5)
    check("after Escape it is still open", window.alive() and bool(window.window()))

    keys("ctrl+s")
    written = until(lambda: open(file, "rb").read() != before, 8, .2)
    if not written:
        # Some kinds of files ask how they shall be written.
        desktop.picture(app + "-work-save")
        keys("Return")
        written = until(lambda: open(file, "rb").read() != before, 20, .2)
    check("⌘S writes the file", bool(written))
    check("the title says that all is saved", bool(until(lambda: "Edited" not in title(), 10)), title())
    desktop.settled(app + "-work-saved")
    # With nothing to lose it closes at once.
    out("swaymsg", f"[pid={window.process.pid}] kill")
    if not check("saved, it closes without a question", bool(until(lambda: not window.alive(), 10))):
        desktop.picture(app + "-work-not-closed")
    window.end()
    saved = open(file, "rb").read()
    try:
        good, why = kept(file), ""
    except Exception as error:  # noqa: BLE001 - a file that cannot be read is what this looks for
        good, why = False, f"{type(error).__name__}: {error}"
    check("another program finds the change and the rest in the file", bool(good), why)

    again = App(desktop, program, app + "-work-again", [file])
    if check("it opens the file again", bool(again.window()), f"{again.start:.1f} s"):
        until(again.menus, 20, .3)
        desktop.settled(app + "-work-again")
        shown = again.window().get("name") or ""
        check("the title names it, without a change", "work" in shown and "Edited" not in shown and not FIRST_NAME.search(shown), shown)
        press("Escape")
        check("the opened file is as it was saved", open(file, "rb").read() == saved and again.alive())
    again.end()
    desktop.sway.terminate()
    print(f"{name}: " + (f"{len(FAILED)} failed" if FAILED else "all of it"))
    sys.exit(bool(FAILED))


if __name__ == "__main__":
    main()
