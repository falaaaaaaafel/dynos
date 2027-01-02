#!/usr/bin/env python3
"""Starts one app of packages/crafts on a desktop without a screen, looks at it and asks it for its menus.

    dbus-run-session -- window_test.py APP FOLDER [FILE]      APP: theorem tensor parallax chroma momentum vector kinetic

sway draws in software at 2560x1600 with scale 2, as on the MacBook. FOLDER gets the pictures, the log and result.json. FILE is
opened in a second start, with the settings of a new user again. Checked: the window and its name, no title bar of its own (the three
for the office have only their own, on the glass of the window), the colours of dynOS in dark and light while it runs, the menus on D-Bus, every dialog without a crash, no text that says Ctrl or
names the first authors' apps where dynOS has its own names, no offer of theirs, memory, start time, rest, and how long a frame
of the interface takes. The test asks for the menus at once, as the island of dynOS does, so the pictures show what a person sees.
WGPU_BACKEND=gl or vulkan chooses how the app draws."""
import atexit
import collections
import glob
import json
import os
import re
import signal
import statistics
import subprocess
import sys
import tempfile
import time

APPS = {"theorem": ("wordcraft", "Theorem"), "tensor": ("gridcraft", "Tensor"), "parallax": ("deckcraft", "Parallax"), "chroma": ("photocraft", "Chroma"),
        "momentum": ("filmcraft", "Momentum"), "vector": ("vectorcraft", "Vector"), "kinetic": ("effectcraft", "Kinetic")}
KEY = re.compile(r"\b(?:ctrl|strg)\b", re.I)
FIRST_NAME = re.compile(r"\b(?:Word|Grid|Deck|Photo|Film|Vector|Effect)Craft\b")
# Where the first name belongs: who made it, their website, and the colour profiles, whose names are in the files that use them.
FAIR = re.compile(r"Based on|contributors|©|who built|https?://|getartcraft\.com|github\.com|VectorCraft (?:Generic|Coated|Uncoated)\b")
# What the first authors offer beside the apps. dynOS has none of it.
OFFER = re.compile(r"discord|\bAI (?:Integrations|agents?)\b|\bLet (?:AI )?agents\b|\bMCP\b|ArtCraft Launcher|More ArtCraft|Part of (?:the )?ArtCraft", re.I)
# A key that is written out instead of drawn as a sign.
WRITTEN = re.compile(r"\w\+|\b(?:ctrl|cmd|alt|shift)\b", re.I)
# The apps whose own title row is the title bar of the window, and its measures in points (packages/crafts/dynos/src/bar.rs).
ONE_BAR, BAR, LIGHTS, CORNER = ("theorem", "tensor", "parallax"), 52, 80, 24
# The desktop behind the windows.
BEHIND = "3A3A3C"
# Paper, the ground around it and side panels (theme/dynos.json).
COLOURS = {"dark": ("1E1E20", "29292C"), "light": ("FFFFFF", "E9E9ED", "F2F2F5")}
# What leaves the app, asks for a file through the desktop or ends it.
LEAVE = re.compile(r"quit|exit|close|open|save|export|import|print|place|link|browse|folder|reveal|website|report|online|feedback|update|full ?screen|minimi[sz]e|new window", re.I)
FAILED = []


def check(name, good, detail=""):
    print(("ok      " if good else "FAILED  ") + name + (f": {detail}" if detail != "" else ""), flush=True)
    if not good:
        FAILED.append(name)
    return good


def until(question, seconds, step=.05):
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        answer = question()
        if answer:
            return answer
        time.sleep(step)
    return None


def out(*command):
    return subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, errors="replace").stdout


def read(path):
    with open(path, encoding="utf-8", errors="replace") as file:
        return file.read()


class Desktop:
    def __init__(self, folder):
        self.folder = folder
        # Sockets have short paths, and nothing of a person's settings takes part.
        run = tempfile.mkdtemp(prefix="run-")
        self.new_user()
        os.environ.update(XDG_RUNTIME_DIR=run, XDG_CURRENT_DESKTOP="Hyprland", XDG_SESSION_TYPE="wayland", LC_ALL="C.UTF-8",
                          LIBGL_ALWAYS_SOFTWARE="1")
        for name in ("DISPLAY", "WAYLAND_DISPLAY", "XDG_STATE_HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_CACHE_HOME"):
            os.environ.pop(name, None)
        config = os.path.join(run, "sway.conf")
        with open(config, "w", encoding="utf-8") as file:
            file.write(f"xwayland disable\noutput * mode 2560x1600 scale 2 bg #{BEHIND} solid_color\ndefault_border none\nfocus_follows_mouse no\n")
        log = os.path.join(folder, "sway.log")
        self.sway = subprocess.Popen(["sway", "-c", config], stdout=open(log, "w"), stderr=subprocess.STDOUT,
                                     env={**os.environ, "WLR_BACKENDS": "headless", "WLR_LIBINPUT_NO_DEVICES": "1", "WLR_RENDERER": "pixman"})
        displays = lambda: [path for path in glob.glob(run + "/wayland-*") if not path.endswith(".lock")]
        if not until(lambda: displays() and glob.glob(run + "/sway-ipc.*"), 20):
            raise SystemExit("sway did not start:\n" + read(log)[-2000:])
        os.environ["SWAYSOCK"] = glob.glob(run + "/sway-ipc.*")[0]
        os.environ["WAYLAND_DISPLAY"] = os.path.basename(displays()[0])

    def keyboard(self, there):
        """Needed for every key. Each wtype brings a keyboard and takes it away again, and where that is the only one, an app learns of it
        after the first keys are gone. This one stays and only sleeps. At rest it is away: a text cursor blinks only with one, and
        each time it does costs a lot where there is no graphics card."""
        if there:
            self.sleeping = subprocess.Popen(["wtype", "-s", "3600000"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            atexit.register(self.sleeping.terminate)
            time.sleep(.5)
        else:
            self.sleeping.terminate()
            self.sleeping.wait()

    def new_user(self):
        """A home folder in which no app was used yet."""
        home = os.environ["HOME"] = tempfile.mkdtemp(prefix="home-")
        self.look = os.path.join(home, ".local/state/dynos/look.json")
        os.makedirs(os.path.dirname(self.look))

    def set_look(self, dark):
        """As the settings of dynOS write it: a whole new file in one step."""
        with open(self.look + ".new", "w", encoding="utf-8") as file:
            json.dump({"dark": dark, "accent": "#0a84ff"}, file)
        os.replace(self.look + ".new", self.look)

    def windows(self, process):
        found, left = [], [json.loads(out("swaymsg", "-r", "-t", "get_tree") or "{}")]
        while left:
            node = left.pop()
            left += node.get("nodes", []) + node.get("floating_nodes", [])
            if node.get("app_id") and node.get("pid") == process.pid:
                found.append(node)
        return found

    def picture(self, name):
        path = os.path.join(self.folder, name + ".png")
        subprocess.run(["grim", path], check=True)
        return path

    def settled(self, name, seconds=20):
        """The picture once two in a row are equal, or the last one."""
        last, end = None, time.monotonic() + seconds
        while True:
            path = self.picture(name)
            now = out("magick", "identify", "-format", "%#", path)
            if now == last or time.monotonic() > end:
                return path
            last = now
            time.sleep(.7)


def press(*keys):
    for key in keys:
        subprocess.run(["wtype", "-k", key], check=False)
        time.sleep(.1)


def share(path, colours):
    """Which part of a picture has one of the colours, give or take a level."""
    level = lambda text: tuple(int(text[i:i + 2], 16) for i in (0, 2, 4))
    wanted = [level(colour) for colour in colours]
    count = total = 0
    for line in out("magick", path, "-alpha", "off", "-depth", "8", "-format", "%c", "histogram:info:-").splitlines():
        found = re.match(r"\s*(\d+):.*?#([0-9A-Fa-f]{6})", line)
        if found:
            number, value = int(found.group(1)), level(found.group(2))
            total += number
            count += number * any(all(abs(a - b) <= 2 for a, b in zip(value, one)) for one in wanted)
    return count / total if total else 0


def pixels(path, left, top, width, height):
    """The colours of a part of a picture, row by row."""
    found = out("magick", path, "-crop", f"{width}x{height}+{left}+{top}", "+repage", "-alpha", "off", "-depth", "8", "txt:-")
    colours = [line.split("#", 1)[1][:6] for line in found.splitlines() if "#" in line and not line.startswith("#")]
    return [colours[at:at + width] for at in range(0, len(colours), width)]


def look_at_bar(path, name=""):
    """The desktop shows through the title row, whose start is left to the lights, and the sheet below it begins where it has to."""
    clear = lambda colours: all(colour == BEHIND for colour in colours)
    start = pixels(path, 0, 0, 2 * LIGHTS, 2 * BAR)
    check(f"the place of the lights is empty{name}", len(start) == 2 * BAR and all(clear(row) for row in start))
    column = [row[0] for row in pixels(path, 2 * CORNER + 8, 0, 1, 2 * BAR + 20)]
    first = next((at for at, colour in enumerate(column) if colour != BEHIND), None)
    check(f"the sheet begins at {BAR} points{name}", first == 2 * BAR, f"{first} pixels")
    corner = [row[0] for row in pixels(path, 1, 2 * BAR, 1, 2 * CORNER + 20)]
    check(f"its corner is round{name}", clear(corner[:CORNER]) and not clear(corner[2 * CORNER:]), f"{sum(colour == BEHIND for colour in corner)} pixels at its edge")


class App:
    def __init__(self, desktop, program, name, arguments=(), texts=True, before=()):
        self.desktop, self.name = desktop, name
        self.texts, self.times, self.log = (os.path.join(desktop.folder, name + end) for end in ("-texts.txt", "-frames.txt", ".log"))
        for path in (self.texts, self.times):
            open(path, "w").close()
        env = {**os.environ, "DYNOS_FRAMES": self.times, "RUST_BACKTRACE": "1", **({"DYNOS_TEXTS": self.texts} if texts else {})}
        begin = time.monotonic()
        self.process = subprocess.Popen([*before, program, *arguments], stdout=open(self.log, "w"), stderr=subprocess.STDOUT, env=env)
        until(lambda: not self.alive() or desktop.windows(self.process), 90)
        self.start = time.monotonic() - begin

    def alive(self):
        return self.process.poll() is None

    def window(self):
        return next(iter(self.desktop.windows(self.process)), {}) if self.alive() else {}

    def border(self):
        """What sway says of the window's border: "csd" where the app wants no title bar. It says so only while the window floats."""
        out("swaymsg", f"[pid={self.process.pid}] floating enable")
        border = until(lambda: self.window().get("type") == "floating_con" and self.window().get("border"), 5)
        out("swaymsg", f"[pid={self.process.pid}] floating disable")
        return border

    def memory(self):
        return round(int(re.search(r"^Pss:\s+(\d+)", read(f"/proc/{self.process.pid}/smaps_rollup"), re.M).group(1)) / 1024)

    def time_used(self):
        fields = read(f"/proc/{self.process.pid}/stat").rsplit(")", 1)[1].split()
        return (int(fields[11]) + int(fields[12])) / os.sysconf("SC_CLK_TCK")

    def bus(self, method, *arguments):
        answer = out("busctl", "--user", "--json=short", "--timeout=10", "call", f"org.dynos.Menus.p{self.process.pid}", "/org/dynos/Menus", "org.dynos.Menus", method, *arguments)
        return json.loads(answer)["data"] if answer.strip() else None

    def frames(self, since=0):
        """How long each frame of the interface took to work out, in milliseconds: laying out and drawing, without the graphics card.
        Where a window is drawn while the one around it is worked out, `own` is what the outer one adds."""
        frames = []
        for line in read(self.times).splitlines()[since:]:
            kind, _, number = line.partition(" ")
            if kind == "ui":
                frames.append(int(number) / 1000)
            elif kind in ("mesh", "own") and frames:
                frames[-1] += int(number) / 1000
        return frames

    def causes(self, since):
        """What asked for the frames, the most frequent first."""
        found = collections.Counter(re.sub(r"\S*/crates/", "", line[4:]) for line in read(self.times).splitlines()[since:] if line.startswith("why "))
        return "; ".join(f"{number}x {text or 'the system'}" for text, number in found.most_common(3))

    def menus(self):
        answer = self.bus("All")
        return json.loads(answer[0]) if answer else []

    def lines(self):
        return read(self.times).count("\n")

    def said(self):
        """Every text that was laid out. Long sentences are laid out word by word too: a name after "on" or "the" is a part of one."""
        return sorted(set(re.sub(r"^(on|the)\n\w+Craft$", r"\1", read(self.texts), flags=re.M).splitlines()))

    def end(self):
        self.process.send_signal(signal.SIGTERM)
        try:
            self.process.wait(10)
        except subprocess.TimeoutExpired:
            self.process.kill()
        log = read(self.log)
        at = log.find("panicked at")
        check(f"{self.name}: no panic in the log", at < 0, log[max(0, at - 200):at + 1300] if at >= 0 else "")


def spread(times):
    """The middle one, the one that five in a hundred exceed, and the number of them."""
    if not times:
        return {"median_ms": None, "p95_ms": None, "frames": 0}
    return {"median_ms": round(statistics.median(times), 2), "p95_ms": round(sorted(times)[int(len(times) * .95)], 2), "frames": len(times)}


def under_keys(app, keys, times, pause=15):
    """The frames while keys are pressed one after the other, `pause` milliseconds apart."""
    since = app.lines()
    subprocess.run(["wtype", *[part for _ in range(times) for key in keys for part in ("-k", key, "-s", str(pause))]], check=False)
    time.sleep(.5)
    return app.frames(since)


def items(menus, above=()):
    for entry in menus:
        if "items" in entry:
            yield from items(entry["items"], above + (entry.get("label", ""),))
        elif not entry.get("line"):
            yield above, entry


def look_at_rest(running, result, name):
    """Ten seconds in which nobody touches the app."""
    before, since = running.time_used(), running.lines()
    time.sleep(10)
    used, frames = round((running.time_used() - before) * 10, 1), len(running.frames(since))
    result[f"cpu_at_rest_percent{name}"], result[f"frames_at_rest_in_10_s{name}"] = used, frames
    why = f", {running.causes(since)}" if frames else ""
    check("at rest it uses little", used < 3, f"{used} % of a core{why}")
    # A blinking text cursor draws twice a second; everything else has to be still.
    check("at rest it draws nothing", frames <= 25, f"{frames} frames in 10 s{why}")


def look_at_menus(app, desktop, running):
    menus = running.menus()
    entries = list(items(menus))
    if not check("the menus are on the bus", len(menus) >= 4, f"{len(menus)} menus, {len(entries)} commands"):
        return
    with open(os.path.join(desktop.folder, app + "-menus.json"), "w", encoding="utf-8") as file:
        json.dump(menus, file, ensure_ascii=False, indent=1)
    keys = [entry["key"] for _above, entry in entries if entry.get("key")]
    written = [key for key in keys if WRITTEN.search(key)]
    check("the keys are signs", not written, written[:8] or f"{len(keys)} keys")
    wrong = [entry["label"] for _above, entry in entries if FIRST_NAME.search(entry["label"]) or KEY.search(entry["label"])]
    check("the menus use our names", not wrong, wrong[:8] or "")
    offers = [entry["label"] for _above, entry in entries if OFFER.search(entry["label"])]
    check("the menus offer nothing that dynOS does not have", not offers, offers[:8] or "")
    desktop.settled(app + "-menus-in-island")
    # Every command that opens a dialog: it must draw, and close again with Escape.
    dialogs = [entry for above, entry in entries
               if entry["label"].rstrip().endswith(("…", "...")) and not entry.get("off") and not LEAVE.search(" ".join(above[1:]) + " " + entry["label"])]
    dialogs += [entry for _above, entry in entries if entry["label"].startswith("About ")]
    for number, entry in enumerate(dialogs):
        running.bus("Choose", "ss", entry["id"], "")
        time.sleep(.9)
        if not running.alive():
            check("every dialog opens without a crash", False, f"number {number + 1}, {entry['label']} ({entry['id']})")
            return
        if re.search(r"about|shortcut|settings|preferences|options", entry["label"], re.I):
            desktop.picture(app + "-" + re.sub(r"\W+", "-", entry["label"]).strip("-").lower())
        press("Escape", "Escape")
    check("every dialog opens without a crash", True, f"{len(dialogs)} of them")


def main():
    app, folder = sys.argv[1], os.path.abspath(sys.argv[2])
    file = os.path.abspath(sys.argv[3]) if len(sys.argv) > 3 else None
    program, name = APPS[app]
    os.makedirs(folder, exist_ok=True)
    desktop = Desktop(folder)
    result = {"app": app, "backend": os.environ.get("WGPU_BACKEND", "as it chooses")}
    desktop.set_look(dark=True)
    if app in ONE_BAR:
        # Without it the bar is compared with the wrong colour.
        check("the desktop behind the windows has its colour", bool(until(lambda: pixels(desktop.picture("desktop"), 0, 0, 1, 1) == [[BEHIND]], 10, .3)))
    print("== a new window")
    first = App(desktop, program, app)
    if not check("the window opens", bool(first.window()), f"{first.start:.1f} s"):
        print(read(first.log)[-4000:])
        desktop.sway.terminate()
        sys.exit(1)
    result["start_seconds"] = round(first.start, 1)
    check("the window has the name of the app", first.window().get("app_id") == f"org.dynos-crafts.{name}", first.window().get("app_id"))
    until(first.menus, 20, .3)
    part = share(desktop.settled(app + "-dark"), COLOURS["dark"])
    border = first.border()
    if app in ONE_BAR:
        check("its own title row is the title bar", border == "csd", border)
        look_at_bar(desktop.settled(app + "-dark"))
    else:
        check("it draws no title bar of its own", border != "csd", border)
    check("dark: the colours of dynOS", part > .08, f"{part:.0%} of the picture")
    result["memory_mb"] = first.memory()
    look_at_rest(first, result, "")
    desktop.keyboard(True)
    result["interface"] = spread(under_keys(first, ("Down", "Up"), 60))
    check("a frame of the interface takes less than 8 ms", result["interface"]["frames"] > 20 and result["interface"]["median_ms"] < 8, result["interface"])

    desktop.set_look(dark=False)
    light = until(lambda: share(desktop.picture(app + "-light"), COLOURS["light"]) > .08, 10, .5)
    check("light: it follows while it runs", bool(light))
    path = desktop.settled(app + "-light")
    if app in ONE_BAR:
        look_at_bar(path, ", light")
    desktop.set_look(dark=True)

    look_at_menus(app, desktop, first)
    if first.alive():
        result["memory_after_dialogs_mb"] = first.memory()
    said = first.said()
    check("texts were read", len(said) > 60, len(said))
    first.end()
    desktop.keyboard(False)

    if file:
        print("== a file")
        desktop.new_user()
        desktop.set_look(dark=True)
        second = App(desktop, program, app + "-file", [file])
        if check("it opens a file", bool(second.window()), os.path.basename(file)):
            until(second.menus, 20, .3)
            desktop.settled(app + "-file")
            title = second.window().get("name") or ""
            check("the title names the file", os.path.splitext(os.path.basename(file))[0] in title, title)
            check("the title names no app", not FIRST_NAME.search(title) and name not in title, title)
            result["memory_with_file_mb"] = second.memory()
            look_at_rest(second, result, "_with_file")
            desktop.set_look(dark=False)
            until(lambda: share(desktop.picture(app + "-file-light"), COLOURS["light"]) > .08, 10, .5)
            desktop.settled(app + "-file-light")
            desktop.set_look(dark=True)
            desktop.keyboard(True)
            look_at_menus(app + "-file", desktop, second)
        said += second.said()
        second.end()

    wrong = sorted({text for text in said if KEY.search(text)})
    check("no text says Ctrl", not wrong, wrong[:20] or "")
    written = sorted({text for text in said if re.search(r"\bCmd\b", text)})
    check("no text says Cmd", not written, written[:20] or "")
    named = sorted({text[:160] for text in said if FIRST_NAME.search(text) and not FAIR.search(text)})
    check("no text has a first name where dynOS has its own", not named, named[:20] or "")
    offers = sorted({text[:160] for text in said if OFFER.search(text)})
    check("no text offers what dynOS does not have", not offers, offers[:20] or "")
    result["failed"] = FAILED
    with open(os.path.join(folder, "result.json"), "w", encoding="utf-8") as to:
        json.dump(result, to, ensure_ascii=False, indent=1)
    desktop.sway.terminate()
    print(json.dumps(result, ensure_ascii=False, indent=1))
    sys.exit(bool(FAILED))


if __name__ == "__main__":
    main()
