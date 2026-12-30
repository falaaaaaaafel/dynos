#!/usr/bin/env python3
"""How fast one app of packages/crafts is, against the project's own package of the same version. bench.sh starts it.

    dbus-run-session -- bench.py APP BEFORE AFTER FOLDER      BEFORE, AFTER: folders with the program and its command-line program

The two take turns on the same machine, so that a busy moment hits both. FOLDER gets bench.md (the table), bench.json (every
measurement) and the pictures of the windows. The machine has no graphics card and no video part: what those give can only be
measured on the MacBook. Exit 1 when a measurement could not be made; how fast something is decides nothing here."""
import json
import os
import re
import secrets
import statistics
import subprocess
import sys
import tempfile
import time
import traceback

from roundtrip import alike, picture, probe, run
from window_test import App, Desktop, spread, under_keys, until

OWN = {"theorem": "wordcraft", "tensor": "gridcraft", "parallax": "deckcraft", "chroma": "photocraft", "momentum": "filmcraft", "vector": "vectorcraft", "kinetic": "effectcraft"}
ROWS, FAILED = [], []


class Side:
    """The programs of one side, with settings and caches of their own."""
    def __init__(self, name, own, folder):
        self.name, self.window = name, os.path.join(folder, own)
        self.cli, self.home = self.window + "-cli", tempfile.mkdtemp(prefix=name + "-")
        places = {"HOME": self.home, "XDG_CONFIG_HOME": self.home + "/config", "XDG_DATA_HOME": self.home + "/share", "XDG_CACHE_HOME": self.home + "/cache"}
        self.env = {**places, **({"DYNOS_APP": "1"} if name == "after" else {})}

    def do(self, *arguments, timeout=1800):
        """Runs the command-line program and returns the seconds it took and what it said."""
        began = time.monotonic()
        said = run(self.cli, *arguments, timeout=timeout, env={**os.environ, **self.env})
        return time.monotonic() - began, said

    def start(self, desktop, name, *arguments):
        return App(desktop, self.window, f"{name}-{self.name}", arguments, texts=False, before=("env", *(f"{key}={value}" for key, value in self.env.items())))


def row(what, unit, measure, sides, times=3):
    """Measures both sides in turns. `measure(side)` returns a number, or several with a name each."""
    found = {}
    try:
        for turn in range(times):
            for side in sides if turn % 2 == 0 else sides[::-1]:
                answer = measure(side)
                for part, value in (answer if isinstance(answer, dict) else {"": answer}).items():
                    found.setdefault(part, {}).setdefault(side.name, []).append(value)
    except Exception:
        traceback.print_exc()
        FAILED.append(what)
    for part, values in found.items():
        ROWS.append({"what": f"{what}{': ' if part else ''}{part}", "unit": unit, **values})
        print(json.dumps(ROWS[-1]), flush=True)


def note(what, unit, side, value):
    ROWS.append({"what": what, "unit": unit, side.name: [value]})
    print(json.dumps(ROWS[-1]), flush=True)


def each(side, start, command, end, more=5):
    """Seconds for one more run of a command, without the opening and saving around it."""
    once, often = (side.do(*start, *command * times, *end)[0] for times in (1, 1 + more))
    return (often - once) / more


def windows(app, desktop, sides, file, keys):
    """Opening with and without a file, the memory, and the frames of ours while someone pages through the file."""
    def opened(side, *files):
        window = side.start(desktop, app, *files)
        if not window.window():
            raise AssertionError(f"{side.name}: no window\n" + open(window.log, encoding="utf-8", errors="replace").read()[-2000:])
        seconds = window.start
        window.process.terminate()
        window.process.wait(20)
        return seconds
    for side in sides:                                  # the first start of all writes settings and reads the disk
        opened(side)
    row("window is there", "s", opened, sides)
    if not file:
        return
    row("window with the file", "s", lambda side: opened(side, file), sides)
    for side in sides:
        window = side.start(desktop, app + "-file", file)
        desktop.settled(f"{app}-{side.name}", 40)
        note("memory with the file open", "MB", side, window.memory())
        frames = under_keys(window, keys, 100 // len(keys), 30)
        desktop.picture(f"{app}-{side.name}-after-keys")
        if side.name == "after":
            for name, value in spread(frames).items():
                note(f"interface while paging, {name.replace('_', ' ')}", "" if name == "frames" else "ms", side, value)
        window.process.terminate()
        window.process.wait(20)


# ---------------------------------------------------------------- what each app does

def theorem(to, desktop, sides):
    import docx
    paper, file = docx.Document(), f"{to}/pages.docx"
    text = "The period of a pendulum depends on its length and on gravity, not on the mass that swings. " * 4
    for page in range(300):
        paper.add_heading(f"Page {page + 1}", 1)
        for _ in range(4):
            paper.add_paragraph(text)
        paper.add_page_break()
    paper.save(file)
    row("300 pages: open, change, save", "s", lambda side: side.do("run", "--file", file, "--cmd", "caret.docEnd", "--cmd", 'text.insert={"text": "The end."}', "--save", f"{to}/out.docx")[0], sides)
    windows("theorem", desktop, sides, file, ["Next"])


def tensor(to, desktop, sides):
    import openpyxl
    book, file = openpyxl.Workbook(write_only=True), f"{to}/rows.xlsx"
    sheet = book.create_sheet("Rows")
    for line in range(1, 100_001):
        sheet.append([line, f"item {line % 977}", line * 1.25, line % 13, f"=C{line}*D{line}", f"=IF(D{line}>6,E{line},0)"])
    book.save(file)
    row("100,000 rows: open, change, work out, save", "s", lambda side: side.do("run", "--in", file, "--cmd", 'cell.set={"cell": "C1", "input": "7"}', "--out", f"{to}/out.xlsx")[0], sides)
    windows("tensor", desktop, sides, file, ["Next"])


def parallax(to, desktop, sides):
    def steps(side):
        return {step["step"]: step["medianMs"] for step in json.loads(side.do("bench", "--sample", "--runs", "5", "--json")[1])["steps"]}
    row("sample", "ms", steps, sides)
    file = f"{to}/slides.pptx"
    sides[0].do("run", *(part for n in range(40) for part in ("--cmd", 'slide.new={"layout": "titleOnly", "title": "Slide %d"}' % (n + 1))), "--save", file)
    windows("parallax", desktop, sides, file, ["Next", "Prior"])


def chroma(to, desktop, sides):
    photo = picture(f"{to}/photo.jpg", "#204060", "6000x4000")
    run("magick", photo, "-seed", "3", "-attenuate", "0.4", "+noise", "Gaussian", "-quality", "92", photo)
    points = [[600 + 120 * i, 2000 + (i * 397 % 1200)] for i in range(40)]
    start, end = ("run", photo), ("--out", f"{to}/out.bmp")
    row("24 MP: open and save", "s", lambda side: side.do("convert", photo, f"{to}/out.bmp")[0], sides)
    stroke = ("--cmd", "paint.stroke", "--params", json.dumps({"points": points, "size": 300, "hardness": 0.0, "color": "#c03020"}))
    row("24 MP: one stroke of a soft 300 px brush", "s", lambda side: each(side, start, stroke, end), sides)
    blur = ("--cmd", "filter.blur.gaussianBlur", "--params", '{"radius": 20}')
    row("24 MP: Gaussian blur of 20 px", "s", lambda side: each(side, start, blur, end, 3), sides)

    def report(side):
        side.do("perf-report", "--out", f"{to}/report.json")
        with open(f"{to}/report.json", encoding="utf-8") as file:
            rows = re.findall(r'"name": "([^"]+)"|"p50Ms": ([\d.]+)', file.read())
        found, name = {}, None
        for title, number in rows:                      # every name is followed by its time
            if title:
                name = title
            elif name:
                found.setdefault(name, float(number))
        return found
    row("12 MP", "ms", report, sides, 2)
    windows("chroma", desktop, sides, photo, ["Tab"])


def momentum(to, desktop, sides):
    noise = "noise=alls=5:allf=t"
    film = lambda name, size, seconds: run("ffmpeg", "-y", "-v", "error", "-f", "lavfi", "-i", f"testsrc2=size={size}:rate=30:duration={seconds},{noise}", "-f", "lavfi", "-i",
                                           f"sine=frequency=330:sample_rate=48000:duration={seconds}", "-c:v", "libx264", "-preset", "veryfast", "-crf", "12", "-g", "30", "-pix_fmt", "yuv420p",
                                           "-color_range", "tv", "-colorspace", "bt709", "-color_trc", "bt709", "-color_primaries", "bt709", "-c:a", "aac", f"{to}/{name}", timeout=3000)
    film("hd.mp4", "1920x1080", 30)
    film("large.mp4", "3840x2160", 12)
    film("large2.mp4", "3840x2160", 12)

    def project(side, name, size, clips):
        """One track for each clip; those above the first let the picture under them through."""
        path = f"{to}/{name}-{side.name}.fcproj"
        side.do("--save-as", path, "exec", "file.newSequence", json.dumps({"name": name, "width": size[0], "height": size[1], "fps": 30}))
        items = []
        for number, clip in enumerate(clips, 1):
            said = side.do("--project", path, "--save", "exec", "file.import", json.dumps({"paths": [clip]}))[1]
            items.append(int(re.search(r'"(?:items|item|ids|id)":\s*\[?\s*(\d+)', said).group(1)))
            placed = side.do("--project", path, "--save", "exec", "timeline.place", json.dumps({"item": items[-1], "track": f"V{number}", "audioTrack": f"A{number}", "seconds": 0, "insert": False}))[1]
            if number > 1:
                clip_id = int(re.search(r'"clips":\s*\[\s*(\d+)', placed).group(1))
                side.do("--project", path, "--save", "exec", "effects.setParam", json.dumps({"clip": clip_id, "effect": "opacity", "param": "opacity", "value": 50}))
        return path, items

    cuts = {side.name: project(side, "hd", (1920, 1080), [f"{to}/hd.mp4"])[0] for side in sides}
    row("open a project", "s", lambda side: side.do("--project", cuts[side.name], "inspect")[0], sides)
    out = {side.name: f"{to}/export-{side.name}.mp4" for side in sides}
    row("export 30 s of 1080p30", "s", lambda side: side.do("--project", cuts[side.name], "export", out[side.name], "--format", "h264")[0], sides, 2)
    for side in sides:
        if os.path.exists(out[side.name]):
            seen = probe(out[side.name])
            note("export: frames", "", side, seen["frames"])
            note("export: likeness to the clip (SSIM)", "", side, alike(out[side.name], f"{to}/hd.mp4"))
            note("export: size", "MB", side, round(os.path.getsize(out[side.name]) / 1e6, 1))
    row("decode 4K", "frames/s", lambda side: float(re.search(r"([\d.]+) fps", side.do("bench-decode", f"{to}/large.mp4", "--frames", "120")[1]).group(1)), sides, 2)

    layers = {}
    for side in sides:
        layers[side.name], items = project(side, "layers", (3840, 2160), [f"{to}/large.mp4", f"{to}/large2.mp4"])
        if side.name == "after":                        # the window makes them by itself when the clips are imported
            note("making light copies of two 12 s clips in 4K", "s", side,
                 side.do("--project", layers["after"], "--save", "exec", "media.createProxies", json.dumps({"items": items, "preset": "prores_proxy_half", "wait": True}))[0])

    def playing(side):
        port, side.env["FILMCRAFT_CONTROL_TOKEN"] = 9800 + secrets.randbelow(100), secrets.token_hex(32)
        window = side.start(desktop, "momentum-play", "--control", str(port), layers[side.name])
        ask = lambda command: json.loads(side.do("--bridge", f"127.0.0.1:{port}", "exec", command)[1])

        def ready():
            try:
                return ask("perf.stats")
            except (AssertionError, ValueError):
                return None
        try:
            if not until(ready, 60, 1):
                raise AssertionError("the window does not answer")
            time.sleep(4)
            ask("playback.toggle")
            time.sleep(10)
            stats = ask("perf.stats")
            desktop.picture(f"momentum-playing-{side.name}")
            return {"frames shown": stats["playback"]["shown"], "frames dropped": stats["playback"]["dropped"], "memory (MB)": window.memory()}
        finally:
            window.process.terminate()
            window.process.wait(20)
    row("play 10 s of 4K30 with two layers", "", playing, sides, 2)
    windows("momentum", desktop, sides, cuts["before"], ["Right"])


def vector(to, desktop, sides):
    shapes = "".join(f'<circle cx="{17 * n % 2000}" cy="{29 * n % 1400}" r="{3 + n % 23}" fill="#{n * 7919 % 0xffffff:06x}" fill-opacity="0.7"/>' for n in range(20_000))
    file = f"{to}/shapes.svg"
    with open(file, "w", encoding="utf-8") as svg:
        svg.write(f'<svg xmlns="http://www.w3.org/2000/svg" width="2000" height="1400">{shapes}</svg>')
    row("20,000 shapes: open and draw", "s", lambda side: side.do("convert", file, f"{to}/shapes.png")[0], sides)
    row("50,000 paths: the project's own budget test", "s", lambda side: side.do("perf", "--paths", "50000")[0], sides, 2)
    for side in sides:
        with open(f"{to}/perf-{side.name}.txt", "w", encoding="utf-8") as said:
            said.write(side.do("perf", "--paths", "50000")[1])
    windows("vector", desktop, sides, file, ["Right"])


def kinetic(to, desktop, sides):
    project = f"{to}/motion.ecproj"
    sides[0].do("run", "comp.new", '{"name": "Title", "width": 1920, "height": 1080, "frameRate": 30, "duration": 5, "background": "#101418"}',
                "layer.newSolid", '{"name": "Box", "color": "#ff9f3d", "width": 900, "height": 500}', "effect.apply", '{"effect": "ec.blur.gaussian"}',
                "layer.newText", '{"text": "Kinetic", "size": 200, "fill": "#ffffff"}', "--empty", "--save-as", project)
    row("export 5 s of 1080p30", "s", lambda side: side.do("render", "--project", project, "--out", f"{to}/motion-{side.name}.mp4", "--format", "h264")[0], sides)
    for side in sides:
        note("export: frames", "", side, probe(f"{to}/motion-{side.name}.mp4")["frames"])
    row("likeness of the two exports (SSIM)", "", lambda _side: alike(f"{to}/motion-before.mp4", f"{to}/motion-after.mp4"), sides[1:], 1)
    row("30 frames of the project's demo at half size", "s", lambda side: side.do("bench", "--n", "3", "--play", "30", "--scale", "0.5")[0], sides, 2)
    windows("kinetic", desktop, sides, project, ["Next", "Prior"])


def table(app):
    number = lambda values: None if not values else statistics.median(values)
    shown = lambda value, unit: "" if value is None else f"{value:.4g}{' ' + unit if unit else ''}"
    lines = [f"### {app}", "", "| What | Before | After | Before / after |", "|---|---|---|---|"]
    for entry in ROWS:
        before, after = number(entry.get("before")), number(entry.get("after"))
        lines.append(f"| {entry['what']} | {shown(before, entry['unit'])} | {shown(after, entry['unit'])} | {f'{before / after:.2f}' if before and after else ''} |")
    return "\n".join(lines + ["", "Before: the project's own package. After: ours. Medians; four threads, no graphics card.", ""])


def main():
    app, before, after, folder = sys.argv[1], *map(os.path.abspath, sys.argv[2:5])
    work = tempfile.mkdtemp(prefix="bench-")
    sides = [Side("before", OWN[app], before), Side("after", OWN[app], after)]
    desktop = Desktop(folder)
    try:
        {"theorem": theorem, "tensor": tensor, "parallax": parallax, "chroma": chroma, "momentum": momentum, "vector": vector, "kinetic": kinetic}[app](work, desktop, sides)
    except Exception:
        traceback.print_exc()
        FAILED.append("stopped before the end")
    finally:
        desktop.sway.terminate()
        with open(f"{folder}/bench.json", "w", encoding="utf-8") as file:
            json.dump({"app": app, "rows": ROWS, "failed": FAILED}, file, indent=1)
        with open(f"{folder}/bench.md", "w", encoding="utf-8") as file:
            file.write(table(app))
    print(table(app))
    sys.exit(bool(FAILED))


if __name__ == "__main__":
    main()
