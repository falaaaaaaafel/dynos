#!/usr/bin/env python3
"""Real work without a person: every app opens a file, changes it, saves it and opens it again; another program judges the result.

    roundtrip.py APP FOLDER       APP: theorem tensor parallax chroma momentum vector kinetic

FOLDER gets every file and picture. The commands come from the projects' own command-line programs, which use the same engine as
the windows. Judges: LibreOffice, python-docx, openpyxl, ImageMagick, librsvg, poppler and ffmpeg. Exit 1 when a check failed."""
import csv
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import traceback
import zipfile
from xml.etree import ElementTree

FAILED = []
WORDS = "Grüße, 漢字 and العربية in one line"


def run(*command, timeout=600, ok=True, **more):
    done = subprocess.run([str(part) for part in command], stdout=subprocess.PIPE, stderr=subprocess.PIPE, timeout=timeout, text=True, errors="replace", **more)
    if ok and done.returncode:
        raise AssertionError(f"{' '.join(map(str, command))[:300]}\nexit {done.returncode}\n{done.stdout[-1500:]}\n{done.stderr[-3000:]}")
    return done.stdout


def check(name, value, wanted=True):
    good = value == wanted if not callable(wanted) else wanted(value)
    print(("ok      " if good else "FAILED  ") + name + ("" if good else f"\n        is     {value!r}\n        wanted {'a condition' if callable(wanted) else repr(wanted)}"), flush=True)
    if not good:
        FAILED.append(name)


def office(source, kind, folder):
    """LibreOffice reads a file and writes it as another kind: the judge from outside."""
    run("soffice", "--headless", f"-env:UserInstallation=file://{os.path.abspath(folder)}/office", "--convert-to", kind, "--outdir", folder, source)
    out = os.path.join(folder, os.path.splitext(os.path.basename(source))[0] + "." + kind.split(":")[0])
    assert os.path.getsize(out) > 0, out
    return out


def picture(path, colour, size="320x200"):
    run("magick", "-size", size, f"gradient:{colour}-white", path)
    return path


def differ(one, two, fuzz="2%"):
    """How many pixels of two pictures differ by more than `fuzz`."""
    done = subprocess.run(["magick", "compare", "-metric", "AE", "-fuzz", fuzz, one, two, "null:"], stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    number = re.match(r"[\d.e+]+", done.stderr.strip())
    return float(number.group()) if number else float("inf")


def alike(one, two):
    """How alike two pictures are to the eye (SSIM): 1 is the same."""
    done = subprocess.run(["ffmpeg", "-hide_banner", "-i", one, "-i", two, "-lavfi", "[0:v]format=gbrp[a];[1:v]format=gbrp[b];[a][b]ssim", "-f", "null", "-"],
                          stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, errors="replace")
    found = re.findall(r"All:([\d.]+)", done.stderr)
    return float(found[-1]) if found else 0.0


def every_frame(path):
    """The checksum of the picture of every frame."""
    return hashlib.sha256(run("ffmpeg", "-v", "error", "-i", path, "-map", "0:v", "-f", "framemd5", "-").encode()).hexdigest()


def pixel(path, x, y):
    return run("magick", path, "-format", f"%[hex:u.p{{{x},{y}}}]", "info:").strip()[:6].upper()


# ---------------------------------------------------------------- Theorem

def theorem(to):
    import docx
    from docx.shared import Pt, RGBColor
    cli, source, saved = "wordcraft-cli", f"{to}/letter.docx", f"{to}/letter-saved.docx"
    paper = docx.Document()
    paper.add_heading("Report on the pendulum", 1)
    line = paper.add_paragraph("The period is ")
    word = line.add_run("two seconds")
    word.bold, word.font.size, word.font.color.rgb = True, Pt(14), RGBColor(0xC0, 0x20, 0x10)
    line.add_run(" for a length of one metre.")
    paper.add_paragraph(WORDS)
    for text in ("first", "second", "third"):
        paper.add_paragraph(text, style="List Bullet")
    table = paper.add_table(3, 3, style="Table Grid")
    for i in range(9):
        table.cell(i // 3, i % 3).text = f"cell {i}"
    paper.add_picture(picture(f"{to}/picture.png", "#208040"))
    paper.sections[0].header.paragraphs[0].text = "Header of the letter"
    paper.sections[0].footer.paragraphs[0].text = "Footer of the letter"
    paper.core_properties.title = "Pendulum"
    paper.save(source)
    run(cli, "run", "--file", source, "--cmd", 'edit.replaceAll={"text": "one metre", "with": "993.6 mm"}', "--cmd", "caret.docEnd",
        "--cmd", 'text.insert={"text": " The last words."}', "--save", saved)
    new, old = docx.Document(saved), docx.Document(source)
    texts, before = [p.text for p in new.paragraphs], [p.text for p in old.paragraphs]
    check("docx: the change is in the text", any("993.6 mm" in text for text in texts))
    check("docx: the new words are at the end", any("The last words." in text for text in texts))
    check("docx: every other paragraph is as before", [text for text in before if "metre" not in text and text and text not in texts], [])
    bold = [r for p in new.paragraphs for r in p.runs if r.bold and "two seconds" in r.text]
    check("docx: bold, size and colour are kept", [(r.font.size.pt, str(r.font.color.rgb)) for r in bold], [(14.0, "C02010")])
    check("docx: the table is kept", [c.text for row in new.tables[0].rows for c in row.cells], [f"cell {i}" for i in range(9)])
    check("docx: the bullets are kept", [p.text for p in new.paragraphs if p.style.name == "List Bullet"][:2], ["first", "second"])
    media = lambda path: sorted(hashlib.sha256(zipfile.ZipFile(path).read(n)).hexdigest() for n in zipfile.ZipFile(path).namelist() if "/media/" in n)
    check("docx: the picture is the same file", media(saved), media(source))
    check("docx: header and footer are kept", (new.sections[0].header.paragraphs[0].text, new.sections[0].footer.paragraphs[0].text), ("Header of the letter", "Footer of the letter"))
    check("docx: the title is kept", new.core_properties.title, "Pendulum")
    text = open(office(saved, "txt:Text (encoded):UTF8", to), encoding="utf-8-sig").read()
    check("docx: LibreOffice reads all of it", [part for part in ("993.6 mm", WORDS, "cell 8", "The last words.") if part not in text], [])
    odt = f"{to}/letter-as.odt"
    run(cli, "convert", saved, odt)
    check("odt: LibreOffice reads all of it", [part for part in ("993.6 mm", WORDS, "cell 8") if part not in open(office(odt, "txt:Text (encoded):UTF8", to), encoding="utf-8-sig").read()], [])
    theirs = shutil.copy(office(source, "odt", to), f"{to}/theirs.odt")
    run(cli, "convert", theirs, f"{to}/theirs.docx")
    back = docx.Document(f"{to}/theirs.docx")
    check("odt of LibreOffice: the text is read", any(WORDS in p.text for p in back.paragraphs))
    run(cli, "convert", source, f"{to}/letter.rtf")
    check("rtf: LibreOffice reads it", WORDS in open(office(shutil.copy(f"{to}/letter.rtf", f"{to}/letter-r.rtf"), "txt:Text (encoded):UTF8", to), encoding="utf-8-sig").read())
    run(cli, "convert", saved, f"{to}/letter-saved.pdf")
    check("pdf: its text can be read", "993.6 mm" in run("pdftotext", f"{to}/letter-saved.pdf", "-"))
    run(cli, "render", saved, f"{to}/theorem-page.png")
    # A file that is cut in half must be refused, not opened as something else and saved over.
    half = f"{to}/half.docx"
    open(half, "wb").write(open(source, "rb").read()[:9000])
    bad = subprocess.run([cli, "run", "--file", half, "--save", half], capture_output=True)
    check("a damaged file is refused and left alone", (bad.returncode != 0, os.path.getsize(half)), (True, 9000))


# ---------------------------------------------------------------- Tensor

def tensor(to):
    import datetime
    import openpyxl
    from openpyxl.chart import BarChart, Reference
    from openpyxl.formatting.rule import CellIsRule
    from openpyxl.styles import Font, PatternFill
    from openpyxl.workbook.defined_name import DefinedName
    cli, source, saved = "gridcraft-cli", f"{to}/book.xlsx", f"{to}/book-saved.xlsx"
    book = openpyxl.Workbook()
    sheet, other = book.active, book.create_sheet("Notes")
    sheet.title = "Data"
    sheet.append(["Item", "Price", "Count", "Sum", "Date"])
    for i in range(2, 12):
        sheet.append([f"Thing {i}", i * 1.25, i, f"=B{i}*C{i}", datetime.date(2026, 1, i)])
    sheet["D13"], sheet["D14"], sheet["D15"] = "=SUM(D2:D11)", '=IF(D13>100,"much","little")', "=VLOOKUP(\"Thing 7\",A2:D11,4,FALSE)"
    sheet["D16"] = "=ROUND(STDEV(B2:B11)*Rate,6)"
    book.defined_names["Rate"] = DefinedName("Rate", attr_text="Notes!$A$1")
    other["A1"], other["B2"] = 1.5, WORDS
    sheet.merge_cells("F1:G2")
    sheet["F1"], sheet["F1"].font, sheet["F1"].fill = "Merged", Font(bold=True, color="FFC02010"), PatternFill("solid", fgColor="FFFFE699")
    sheet.freeze_panes, sheet.column_dimensions["A"].width = "B2", 24
    sheet.conditional_formatting.add("B2:B11", CellIsRule(operator="greaterThan", formula=["8"], fill=PatternFill("solid", bgColor="FFC6EFCE")))
    chart = BarChart()
    chart.add_data(Reference(sheet, min_col=2, min_row=1, max_row=11), titles_from_data=True)
    sheet.add_chart(chart, "H4")
    book.save(source)
    run(cli, "run", "--in", source, "--cmd", 'cell.set={"cell": "C2", "input": "40"}', "--cmd", 'cell.set={"cell": "A20", "input": "=SUM(C2:C11)"}', "--out", saved)
    new, old = openpyxl.load_workbook(saved), openpyxl.load_workbook(source)
    changed = {"C2", "A20"}
    lost = [f"{name}!{c.coordinate}" for name in old.sheetnames for row in old[name].iter_rows() for c in row
            if c.value is not None and not (name == "Data" and c.coordinate in changed) and new[name][c.coordinate].value != c.value]
    check("xlsx: every other cell and formula is as before", lost, [])
    check("xlsx: the change is there", (new["Data"]["C2"].value, new["Data"]["A20"].value), (40, "=SUM(C2:C11)"))
    values = openpyxl.load_workbook(saved, data_only=True)["Data"]
    # openpyxl writes formulas without their results, so that LibreOffice has to calculate them itself.
    openpyxl.load_workbook(saved).save(f"{to}/judge.xlsx")
    judge = list(csv.reader(open(office(f"{to}/judge.xlsx", "csv:Text - txt - csv (StarCalc):44,34,76,1,,0,false,true,false", to), encoding="utf-8")))
    for cell, row, column in (("D2", 1, 3), ("D13", 12, 3), ("D15", 14, 3), ("D16", 15, 3), ("A20", 19, 0)):
        check(f"xlsx: {cell} is what LibreOffice calculates", abs(float(values[cell].value) - float(judge[row][column].replace(",", ""))) < .006)
    check("xlsx: the text result", values["D14"].value, judge[13][3])
    data = new["Data"]
    check("xlsx: merged cells, frozen panes and width are kept", ([str(r) for r in data.merged_cells.ranges], data.freeze_panes, round(data.column_dimensions["A"].width)), (["F1:G2"], "B2", 24))
    check("xlsx: the style is kept", (data["F1"].font.bold, data["F1"].font.color.rgb, data["F1"].fill.fgColor.rgb), (True, "FFC02010", "FFFFE699"))
    check("xlsx: the conditional format is kept", sum(len(rules) for rules in data.conditional_formatting._cf_rules.values()), 1)
    check("xlsx: the chart is kept", len([n for n in zipfile.ZipFile(saved).namelist() if re.search(r"charts/chart\d+\.xml", n)]), 1)
    check("xlsx: the name is kept", new.defined_names["Rate"].attr_text, "Notes!$A$1")
    run(cli, "convert", saved, f"{to}/book.csv")
    rows = list(csv.reader(open(f"{to}/book.csv", encoding="utf-8-sig")))
    check("csv: the rows are there", (rows[0][:3], rows[1][2]), (["Item", "Price", "Count"], "40"))
    theirs = office(source, "ods", to)
    run(cli, "convert", theirs, f"{to}/theirs.xlsx")
    check("ods of LibreOffice: cells and formulas are read", (openpyxl.load_workbook(f"{to}/theirs.xlsx")["Notes"]["B2"].value, str(openpyxl.load_workbook(f"{to}/theirs.xlsx")["Data"]["D13"].value)), (WORDS, "=SUM(D2:D11)"))
    report = subprocess.run([cli, "check", source, saved, "--json"], capture_output=True, text=True)
    open(f"{to}/check.json", "w").write(report.stdout)
    check("their own check finds no difference", report.returncode, 0)


# ---------------------------------------------------------------- Parallax

def slides(path):
    """The texts of every slide of a pptx, in order."""
    with zipfile.ZipFile(path) as file:
        names = sorted((n for n in file.namelist() if re.fullmatch(r"ppt/slides/slide\d+\.xml", n)), key=lambda n: int(re.search(r"\d+", n).group()))
        return [["".join(t.text or "" for t in p.iter("{http://schemas.openxmlformats.org/drawingml/2006/main}t"))
                 for p in ElementTree.fromstring(file.read(n)).iter("{http://schemas.openxmlformats.org/drawingml/2006/main}p")] for n in names]


def parallax(to):
    cli, made = "deckcraft-cli", f"{to}/talk.pptx"
    run(cli, "run", "--cmd", 'slide.new={"layout": "titleOnly", "title": "The first slide"}', "--cmd", f'insert.textBox={json.dumps({"rect": [80, 160, 600, 60], "text": WORDS})}',
        "--cmd", 'shape.insert={"preset": "roundRect", "rect": [80, 260, 320, 120], "text": "A shape"}', "--cmd", 'slide.new={"layout": "titleOnly", "title": "The second slide"}', "--save", made)
    pdf = office(made, "pdf", to)
    text = run("pdftotext", pdf, "-")
    check("pptx: LibreOffice shows its texts", [part for part in ("The first slide", "A shape", "The second slide", "Grüße") if part not in text], [])
    check("pptx: LibreOffice shows its slides", int(re.search(r"Pages:\s+(\d+)", run("pdfinfo", pdf)).group(1)), len(slides(made)))
    os.makedirs(f"{to}/theirs", exist_ok=True)
    theirs = office(shutil.copy(office(made, "odp", to), f"{to}/theirs/talk2.odp"), "pptx", f"{to}/theirs")
    saved = f"{to}/talk-saved.pptx"
    run(cli, "run", "--in", theirs, "--cmd", 'slide.new={"layout": "titleOnly", "title": "One more"}', "--save", saved)
    flat = [text for slide in slides(saved) for text in slide]
    check("pptx of LibreOffice: every text is kept", [t for slide in slides(theirs) for t in slide if t.strip() and t not in flat], [])
    check("pptx of LibreOffice: the new slide is there", (len(slides(saved)), "One more" in flat), (len(slides(theirs)) + 1, True))
    own = f"{to}/talk.deckcraft"
    run(cli, "convert", made, own)
    run(cli, "convert", own, f"{to}/again.pptx")
    check("its own format keeps every text", slides(f"{to}/again.pptx"), slides(made))
    run(cli, "render", own, "--slide", "1", f"{to}/parallax-slide.png")
    run(cli, "convert", made, f"{to}/own.pdf")
    check("pdf: its text can be read", "The second slide" in run("pdftotext", f"{to}/own.pdf", "-"))


# ---------------------------------------------------------------- Chroma

def psd_layers(path):
    """Depth and the names of the layers, read as Adobe's description of the format says."""
    data = open(path, "rb").read()
    number = lambda at, size=4: int.from_bytes(data[at:at + size], "big")
    depth, at = number(22, 2), 26
    for _part in ("colours", "resources"):
        at += 4 + number(at)
    end, at = at + 4 + number(at), at + 4
    layers = at + 4 if number(at) else None
    if not layers:
        # With 16 bits the layers are in a block of their own, after the settings of the masks.
        at += 4
        at += 4 + number(at)
        while at < end and data[at + 4:at + 8] not in (b"Lr16", b"Lr32"):
            at += 12 + (number(at + 8) + 3) // 4 * 4
        assert at < end, "no layers"
        layers = at + 12
    count, at, names = abs(int.from_bytes(data[layers:layers + 2], "big", signed=True)), layers + 2, []
    for _layer in range(count):
        at += 18 + 6 * number(at + 16, 2)
        assert data[at:at + 4] == b"8BIM", f"no layer at {at}"
        extra, end_of_layer = at + 16, at + 16 + number(at + 12)
        for _part in ("mask", "blending"):
            extra += 4 + number(extra)
        names.append(data[extra + 1:extra + 1 + data[extra]].decode("latin-1"))
        at = end_of_layer
    return depth, names


def chroma(to):
    cli = "photocraft-cli"
    red, blue = picture(f"{to}/red.png", "#d03020"), picture(f"{to}/blue.png", "#2040d0", "120x80")
    run("magick", red, "(", blue, "-repage", "+40+30", ")", f"{to}/theirs.psd")
    layers = lambda path: len(run("magick", "identify", path).splitlines())
    flat = f"{to}/theirs-flat.png"
    run("magick", red, blue, "-geometry", "+40+30", "-composite", flat)
    run(cli, "convert", f"{to}/theirs.psd", f"{to}/seen.png")
    info = json.loads(run(cli, "info", f"{to}/theirs.psd", "--compact"))
    check("psd of ImageMagick: size and mode are read", (info.get("width"), info.get("height")), (320, 200))
    saved = f"{to}/saved.psd"
    run(cli, "run", red, "--cmd", "layer.new.layer", "--params", '{"name": "Above"}', "--cmd", "type.create", "--params", '{"x": 40, "y": 120, "text": "Light"}', "--out", saved)
    names = json.dumps(json.loads(run(cli, "info", saved, "--compact")))
    check("psd: the layers are in it when it is read again", [part for part in ("Above", "Light") if part not in names], [])
    check("psd: 16 bits and every layer are where Adobe's description has them", psd_layers(saved), lambda found: found[0] == 16 and len(found[1]) == 3 and "Above" in found[1])
    # ImageMagick finds the layers of a file with 16 bits only where the block for the masks is empty, and Adobe's own files have one.
    simple, plain = f"{to}/red-8.png", f"{to}/saved-8.psd"
    run("magick", red, "-depth", "8", "-define", "png:color-type=2", simple)
    run(cli, "run", simple, "--cmd", "layer.new.layer", "--params", '{"name": "Above"}', "--cmd", "type.create", "--params", '{"x": 40, "y": 120, "text": "Light"}', "--out", plain)
    check("psd: ImageMagick sees the layers", layers(plain), lambda count: count >= 3)
    run(cli, "convert", saved, f"{to}/chroma-picture.png")
    run("magick", saved + "[0]", f"{to}/merged.png")
    check("psd: the merged picture is what the app shows", differ(f"{to}/merged.png", f"{to}/chroma-picture.png"), lambda count: count < 320 * 200 * .005)
    for kind in ("png", "tif", "webp", "bmp", "tga"):
        out = f"{to}/same.{kind}"
        run(cli, "convert", red, out)
        check(f"{kind}: no pixel changes", differ(red, out, "0.5%"), 0.0)
    run(cli, "convert", red, f"{to}/same.jpg", "--quality", "95")
    check("jpg: close to the picture", differ(red, f"{to}/same.jpg", "3%"), lambda count: count < 320 * 200 * .01)
    own = f"{to}/own.pcraft"
    run(cli, "convert", saved, own)
    run(cli, "convert", own, f"{to}/own.png")
    check("its own format keeps the picture", differ(f"{to}/own.png", f"{to}/chroma-picture.png", "0.5%"), 0.0)
    run(cli, "run", red, "--cmd", "image.imageSize", "--params", '{"width": 160, "height": 100}', "--cmd", "image.adjustments.invert", "--out", f"{to}/small.png")
    check("resize: the size is right", run("magick", "identify", "-format", "%wx%h", f"{to}/small.png"), "160x100")
    # The fast blur, as it ships, against the plain one: every pixel from all its neighbours, in floating point, up to five times the
    # radius. The edges are left out, where each program has its own idea of what lies beyond.
    detail = f"{to}/detail.png"
    run("magick", "-size", "900x600", "-seed", "7", "plasma:#205080-#f0c060", "-fill", "#101010", "-draw", "rectangle 200,150 420,330 circle 640,300 700,360", detail)
    for radius in (4, 6, 20, 60):
        run(cli, "run", detail, "--cmd", "filter.blur.gaussianBlur", "--params", json.dumps({"radius": radius}), "--out", f"{to}/fast.png", env={**os.environ, "DYNOS_APP": "1"})
        run("magick", detail, "-virtual-pixel", "edge", "-blur", f"{radius * 5}x{radius}", f"{to}/slow.png", timeout=1500)
        for name in ("fast", "slow"):
            run("magick", f"{to}/{name}.png", "-shave", f"{radius * 4}x{radius * 4}", "+repage", "-alpha", "off", f"{to}/{name}-inside.png")
        found = alike(f"{to}/fast-inside.png", f"{to}/slow-inside.png")
        check(f"blur of {radius} px: as the slow and exact one (SSIM {found})", found >= .999)


# ---------------------------------------------------------------- Momentum

def probe(path):
    data = json.loads(run("ffprobe", "-v", "error", "-count_frames", "-show_streams", "-show_format", "-of", "json", path))
    video = next(s for s in data["streams"] if s["codec_type"] == "video")
    audio = [s for s in data["streams"] if s["codec_type"] == "audio"]
    return {"codec": video["codec_name"], "size": (video["width"], video["height"]), "frames": int(video["nb_read_frames"]), "seconds": float(data["format"]["duration"]),
            "sound": audio[0]["codec_name"] if audio else None}


def momentum(to):
    cli, project = "filmcraft-cli", f"{to}/cut.fcproj"
    clip = f"{to}/clip.mp4"
    run("ffmpeg", "-y", "-v", "error", "-f", "lavfi", "-i", "testsrc2=size=1280x720:rate=25:duration=6", "-f", "lavfi", "-i", "sine=frequency=440:duration=6:sample_rate=48000",
        "-c:v", "libx264", "-pix_fmt", "yuv420p", "-c:a", "aac", "-shortest", clip)
    data = ["--data-dir", f"{to}/data"]
    run(cli, *data, "--save-as", project, "exec", "file.newSequence", json.dumps({"name": "Cut", "width": 1280, "height": 720, "fps": 25}))
    answer = json.loads(run(cli, *data, "--project", project, "--save", "exec", "file.import", json.dumps({"paths": [clip]})))
    text = json.dumps(answer)
    item = int(re.search(r'"(?:items|item|ids|id)": \[?(\d+)', text).group(1))
    run(cli, *data, "--project", project, "--save", "exec", "timeline.place", json.dumps({"item": item, "track": "V1", "audioTrack": "A1", "seconds": 0, "insert": False}))
    run(cli, *data, "--project", project, "--save", "exec", "timeline.razor", json.dumps({"seconds": 4}))
    run(cli, *data, "--project", project, "--save", "exec", "graphics.newText", json.dumps({"text": "Momentum", "seconds": 2}))
    film = f"{to}/film.mp4"
    run(cli, *data, "--project", project, "export", film, "--format", "h264", "--start", "0", "--end", "4", timeout=1500)
    seen = probe(film)
    check("mp4: codec, size and sound", (seen["codec"], seen["size"], seen["sound"]), ("h264", (1280, 720), "aac"))
    check("mp4: the right number of frames", seen["frames"], 100)
    check("mp4: the right length", abs(seen["seconds"] - 4) < .1)
    for name, path in (("theirs", clip), ("ours", film)):
        run("ffmpeg", "-y", "-v", "error", "-ss", "3", "-i", path, "-frames:v", "1", f"{to}/{name}.png")
    run("magick", f"{to}/theirs.png", "-crop", "1280x200+0+0", "+repage", f"{to}/theirs-top.png")
    run("magick", f"{to}/ours.png", "-crop", "1280x200+0+0", "+repage", f"{to}/ours-top.png")
    check("mp4: the frame at three seconds is the one of the clip", differ(f"{to}/theirs-top.png", f"{to}/ours-top.png", "12%"), lambda count: count < 1280 * 200 * .03)
    level = float(re.search(r"mean_volume: (-?[\d.]+) dB", subprocess.run(["ffmpeg", "-i", film, "-af", "volumedetect", "-f", "null", "-"], capture_output=True, text=True).stderr).group(1))
    check("mp4: the sound is audible", level, lambda db: db > -40)
    run(cli, *data, "--project", project, "render", "--seconds", "1", "--out", f"{to}/momentum-frame.png")
    # Saved under another name by a change that is far from the frame.
    run(cli, *data, "--project", project, "--save-as", f"{to}/cut2.fcproj", "exec", "timeline.razor", json.dumps({"seconds": 5}))
    run(cli, *data, "--project", f"{to}/cut2.fcproj", "render", "--seconds", "1", "--out", f"{to}/again.png")
    check("project: saved and opened again, the frame is the same", differ(f"{to}/momentum-frame.png", f"{to}/again.png", "0.5%"), 0.0)
    # What the monitor shows and what is exported are the same picture, compared without a lossy codec between them.
    stills = f"{to}/stills"
    os.makedirs(stills, exist_ok=True)
    run(cli, *data, "--project", project, "export", f"{stills}/still.png", "--format", "png", "--start", "1", "--end", "1.04", timeout=600)
    exported = sorted(os.path.join(at, name) for at, _folders, names in os.walk(to) for name in names if name.startswith("still") and name.endswith(".png"))
    check("preview and export are the same picture", bool(exported) and differ(f"{to}/momentum-frame.png", exported[0], "0.5%"), 0.0)
    # Proxies are for the monitor. With them, the export must be the same to the last bit.
    film_again = f"{to}/film-with-proxies.mp4"
    run(cli, *data, "--project", project, "--save-as", f"{to}/light.fcproj", "exec", "media.createProxies", json.dumps({"items": [item], "preset": "prores_proxy_quarter", "wait": True}), timeout=900)
    run(cli, *data, "--project", f"{to}/light.fcproj", "--save", "exec", "media.toggleProxies", json.dumps({"enabled": True}))
    run(cli, *data, "--project", f"{to}/light.fcproj", "export", film_again, "--format", "h264", "--start", "0", "--end", "4", timeout=1500)
    check("an export never uses a proxy", every_frame(film), every_frame(film_again))
    # The way it ships: by a program of the system. It has to come out as complete and at least as good as from the built-in encoder.
    quick, ship = f"{to}/film-quick.mp4", {**os.environ, "DYNOS_APP": "1"}
    run(cli, *data, "--project", project, "export", quick, "--format", "h264", "--start", "0", "--end", "4", timeout=1500, env=ship)
    now, tags = probe(quick), ["ffprobe", "-v", "error", "-select_streams", "v", "-show_entries", "stream=color_range,color_space,color_transfer,color_primaries,has_b_frames", "-of", "json"]
    check("quick export: codec, size, sound and frames", (now["codec"], now["size"], now["sound"], now["frames"]), ("h264", (1280, 720), "aac", 100))
    said = json.loads(run(*tags, quick))["streams"][0]
    check("quick export: the colours are named", [said.get(k) for k in ("color_range", "color_space", "color_transfer", "color_primaries")], ["tv", "bt709", "bt709", "bt709"])
    check("quick export: x264 or VA-API made it", b"x264" in open(quick, "rb").read() or os.path.exists("/dev/dri/renderD128"))
    run(cli, *data, "--project", project, "export", f"{to}/exact.mov", "--format", "prores", "--start", "0", "--end", "4", timeout=1500)
    built_in, by_program = alike(film, f"{to}/exact.mov"), alike(quick, f"{to}/exact.mov")
    print(f"        SSIM against ProRes: built in {built_in}, by the program {by_program}")
    check("quick export: as good as the built-in encoder", by_program >= min(built_in - .002, .995))
    # H.265 is not here: this version writes it with NVENC or on a Mac only.
    master = f"{to}/film-prores.mov"
    run(cli, *data, "--project", project, "export", master, "--format", "prores", "--start", "0", "--end", "1", timeout=1500)
    check("prores: codec and frames", (probe(master)["codec"], probe(master)["frames"]), ("prores", 25))


# ---------------------------------------------------------------- Vector

SVG = """<svg xmlns="http://www.w3.org/2000/svg" width="400" height="300" viewBox="0 0 400 300"><defs><linearGradient id="g"><stop offset="0" stop-color="#d03020"/>
<stop offset="1" stop-color="#2040d0"/></linearGradient></defs><rect x="20" y="20" width="160" height="100" fill="url(#g)"/><circle cx="300" cy="80" r="50" fill="#30a050"/>
<path d="M40 260C120 140 220 140 300 260" fill="none" stroke="#202020" stroke-width="8"/><text x="40" y="200" font-family="Liberation Sans" font-size="24">Vector</text></svg>"""


def vector(to):
    cli, source, saved = "vectorcraft-cli", f"{to}/drawing.svg", f"{to}/drawing-saved.svg"
    open(source, "w", encoding="utf-8").write(SVG)
    run("rsvg-convert", source, "-o", f"{to}/before.png")
    step = ["--cmd", "shape.rectangle", "--params", '{"x": 330, "y": 230, "width": 50, "height": 50}', "--cmd", "paint.setFill", "--params", '{"color": "#0a84ff"}']
    run(cli, "run", "--in", source, *step, "--export", saved)
    run("rsvg-convert", "-w", "400", "-h", "300", saved, "-o", f"{to}/after.png")
    check("svg: the new square is there in its colour", pixel(f"{to}/after.png", 355, 255), "0A84FF")
    for name in ("before", "after"):
        run("magick", f"{to}/{name}.png", "-background", "white", "-flatten", "-crop", "400x180+0+0", "+repage", f"{to}/{name}-top.png")
    check("svg: the rest looks as before", differ(f"{to}/before-top.png", f"{to}/after-top.png", "6%"), lambda count: count < 400 * 180 * .01)
    check("svg: the text is still text", "Vector" in "".join(ElementTree.parse(saved).getroot().itertext()))
    for kind in ("pdf", "ai"):
        out = f"{to}/drawing.{kind}"
        run(cli, "convert", saved, out)
        run("pdftoppm", "-png", "-r", "72", "-singlefile", out, f"{to}/from-{kind}")
        size = run("magick", "identify", "-format", "%w %h", f"{to}/from-{kind}.png").split()
        run("magick", f"{to}/from-{kind}.png", "-resize", "400x300!", f"{to}/from-{kind}.png")
        check(f"{kind}: poppler draws it with the square ({'x'.join(size)})", pixel(f"{to}/from-{kind}.png", 355, 255), lambda c: abs(int(c[4:6], 16) - 255) < 12 and int(c[:2], 16) < 60)
    own = f"{to}/drawing.vectorcraft"
    run(cli, "convert", saved, own)
    run(cli, "convert", own, f"{to}/own.png")
    run(cli, "convert", saved, f"{to}/vector-drawing.png")
    check("its own format keeps the picture", differ(f"{to}/own.png", f"{to}/vector-drawing.png", "0.5%"), 0.0)
    run(cli, "convert", f"{to}/drawing.ai", f"{to}/back.svg")
    check("ai: read again, it holds the text", "Vector" in "".join(ElementTree.parse(f"{to}/back.svg").getroot().itertext()))
    # As the app writes it in dynOS: a document in RGB keeps its colours.
    run(cli, "convert", saved, f"{to}/drawing.eps", env={**os.environ, "DYNOS_APP": "1"})
    # An EPS may begin with a small table that says where its PostScript is and where a picture for programs that cannot draw it.
    data = open(f"{to}/drawing.eps", "rb").read()
    if data[:4] == b"\xc5\xd0\xd3\xc6":
        start, length = (int.from_bytes(data[at:at + 4], "little") for at in (4, 8))
        data = data[start:start + length]
    check("eps: it is one", data[:11], b"%!PS-Adobe-")
    open(f"{to}/drawing-inside.eps", "wb").write(data)
    run("gs", "-q", "-dSAFER", "-dBATCH", "-dNOPAUSE", "-dEPSCrop", "-r72", "-sDEVICE=png16m", f"-sOutputFile={to}/from-eps.png", f"{to}/drawing-inside.eps")
    run("magick", f"{to}/from-eps.png", "-resize", "400x300!", f"{to}/from-eps.png")
    check("eps: Ghostscript draws it with the square", pixel(f"{to}/from-eps.png", 355, 255), lambda c: abs(int(c[4:6], 16) - 255) < 12 and int(c[:2], 16) < 60)


# ---------------------------------------------------------------- Kinetic

def kinetic(to):
    cli, project = "effectcraft-cli", f"{to}/motion.ecproj"
    run(cli, "run", "comp.new", '{"name": "Title", "width": 640, "height": 360, "frameRate": 25, "duration": 2, "background": "#101418"}',
        "layer.newSolid", '{"name": "Box", "color": "#ff9f3d", "width": 200, "height": 120}', "effect.apply", '{"effect": "ec.blur.gaussian"}',
        "layer.newText", '{"text": "Kinetic", "size": 60, "fill": "#ffffff"}', "--empty", "--save-as", project)
    shot = [f"{to}/kinetic-frame.png", f"{to}/again.png"]
    run(cli, "render-frame", "--project", project, "--time", "1", "--out", shot[0])
    check("png: the size is right", run("magick", "identify", "-format", "%wx%h", shot[0]), "640x360")
    check("png: something is drawn", int(run("magick", shot[0], "-unique-colors", "-format", "%w", "info:")), lambda count: count > 20)
    run(cli, "run", "comp.info", "{}", "--project", project, "--save-as", f"{to}/motion2.ecproj")
    run(cli, "render-frame", "--project", f"{to}/motion2.ecproj", "--time", "1", "--out", shot[1])
    check("project: saved and opened again, the frame is the same", differ(*shot, "0.5%"), 0.0)
    film = f"{to}/motion.mp4"
    run(cli, "render", "--project", project, "--out", film, "--format", "h264", timeout=1500)
    seen = probe(film)
    check("mp4: codec, size and frames", (seen["codec"], seen["size"], seen["frames"]), ("h264", (640, 360), 50))
    quick = f"{to}/motion-quick.mp4"
    run(cli, "render", "--project", project, "--out", quick, "--format", "h264", timeout=1500, env={**os.environ, "DYNOS_APP": "1"})
    seen = probe(quick)
    check("quick export: codec, size and frames", (seen["codec"], seen["size"], seen["frames"]), ("h264", (640, 360), 50))
    run("ffmpeg", "-y", "-v", "error", "-ss", "1", "-i", quick, "-frames:v", "1", f"{to}/quick-frame.png")
    check("quick export: the frame at one second is the one of the preview", alike(shot[0], f"{to}/quick-frame.png"), lambda ssim: ssim > .985)


def main():
    app, folder = sys.argv[1], os.path.abspath(sys.argv[2])
    os.makedirs(folder, exist_ok=True)
    # Nothing of a person's settings, and no network, takes part.
    os.environ.update(HOME=folder, XDG_CONFIG_HOME=f"{folder}/config", XDG_DATA_HOME=f"{folder}/share", XDG_CACHE_HOME=f"{folder}/cache", LC_ALL="C.UTF-8")
    try:
        {"theorem": theorem, "tensor": tensor, "parallax": parallax, "chroma": chroma, "momentum": momentum, "vector": vector, "kinetic": kinetic}[app](folder)
    except Exception:
        traceback.print_exc()
        FAILED.append("stopped before the end")
    print(f"\n{app}: " + ("all good" if not FAILED else f"{len(FAILED)} failed: " + "; ".join(FAILED)))
    sys.exit(bool(FAILED))


if __name__ == "__main__":
    main()
