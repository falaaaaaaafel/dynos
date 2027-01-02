"""What Dynio can do, and what it may do without asking.

Every action goes through Tools.call(), whether the command parser or the language model asked for
it. The rules are here, in code, so nothing that a model writes or reads can change them:

  FREE     harmless and easy to undo, or only reads something that is not private
  EFFECT   reaches outside Dynio (opens a page, types text): free while only the user has spoken, but
           asks once text from the clipboard, screen, a file or the web is in the conversation
  LOOKUP   sends search words to a website: asks once private text is in the conversation
  ASK      deletes, installs, sends, turns off, or runs a shell command: always asks

Asking shows the user exactly what will happen. Only a yes from the user, spoken or clicked, lets it
through; silence, an unclear answer and any failure mean no.
"""
import asyncio
import configparser
import contextlib
import difflib
import json
import os
import re
import shlex
import shutil
import signal
import time
import urllib.parse
from collections import namedtuple
from datetime import datetime, timedelta

from . import commands, desk, dev, facts, hand, here, lessons, skills, state, tongue

FREE, EFFECT, LOOKUP, ASK = "free", "effect", "lookup", "ask"
Tool = namedtuple("Tool", "about params level doing")
TEXT = {"type": "string"}


def choice(*values):
    return {"type": "string", "enum": list(values)}


# `about` and the parameters are what the language model reads: short, because every word costs time. "?": need not be there. "*": it is
# not told of it. `doing` is shown to the user while the tool runs. A tool without `about` is for spoken commands only.
TOOLS = {
    "open_app": Tool("Open an app or switch to it, or a page of the settings: 'bluetooth settings'. name: the name of an app in the list, or what it is for.", {"name": TEXT}, EFFECT, "Opening {name}"),
    "close_app": Tool("Close an app.", {"name": TEXT}, EFFECT, "Closing {name}"),
    "open_page": Tool("Open a web address, or search the web in the browser: then address is the words to search for.", {"address": TEXT}, EFFECT, "Opening {address}"),
    "find_files": Tool("Find the user's files by name.", {"name": TEXT}, FREE, "Looking for {name}"),
    "open_file": Tool("Open one of the user's files.", {"path": TEXT}, EFFECT, "Opening {path}"),
    "read": Tool("Read the clipboard, the selected text, what is on the screen now, or a text file (give its path).",
                 {"source": choice("clipboard", "selection", "screen", "file"), "path?": TEXT}, FREE, "Reading the {source}"),
    "setting": Tool("Read or change a setting. value: get, on, off, up, down, +20, -20, or 0 to 100.",
                    {"name": choice("volume", "mute", "brightness", "wifi", "bluetooth", "dark mode", "do not disturb"), "value": TEXT}, FREE, "Setting: {name}"),
    "control": Tool("Do this now.", {"action": choice("play", "pause", "next", "previous", "screenshot", "lock", "sleep", "restart", "shut down")}, FREE, "{action}"),
    "remind": Tool("Set a timer or reminder. at: local time as 2026-12-31T09:00.", {"text": TEXT, "at": TEXT, "repeat?*": choice("daily", "weekdays", "weekly", "monthly", "yearly")}, FREE, "Setting a reminder"),
    "reminders": Tool("List or cancel the timers and reminders.", {"action": choice("list", "cancel"), "day?*": TEXT, "which?*": TEXT}, FREE, "Checking your reminders"),
    "calculate": Tool("Exact sums, units and money: '17*23', '15% of 80', '5 miles in km', '100 USD in IDR'.", {"expression": TEXT}, FREE, "Working it out"),
    "time_in": Tool("The time now in a city or country.", {"place": TEXT}, FREE, "Checking the time in {place}"),
    "dates": Tool("Weekday of a date, days until another date, or the date some days later. Dates as 2026-12-31.",
                  {"start": TEXT, "end?": TEXT, "days?": {"type": "integer"}}, FREE, "Checking the calendar"),
    "weather": Tool("The weather. place: a town, or empty for the user's own. day: now, today, tomorrow or a weekday.", {"place?": TEXT, "day?": TEXT, "about?*": TEXT}, LOOKUP,
                    "Checking the weather"),
    "look_up": Tool("Facts about people, places, things and events, from English Wikipedia. topic: a few English words.", {"topic": TEXT, "language?*": TEXT, "exact?*": TEXT}, LOOKUP,
                    "Looking up {topic} on Wikipedia"),
    "type_text": Tool("Type text into the window in front.", {"text": TEXT}, EFFECT, "Typing"),
    "run_command": Tool("Run a shell command, only if no other tool can do it.", {"command": TEXT}, ASK, "Running a command"),
    "remember": Tool("Remember a fact about the user for later.", {"fact": TEXT}, EFFECT, "Remembering"),
    "memories": Tool("", {}, FREE, "Remembering"),
    "forget": Tool("", {}, ASK, "Forgetting"),
    "now": Tool("The state of this computer: the song that is playing, free disk space, memory in use, the Wi-Fi network, the battery.",
                {"what": choice("playing", "disk", "memory", "network", "battery", "time", "date")}, FREE, "Checking"),
    "islamic": Tool("The Hijri date, prayer times, or when Ramadan and Eid are. what: date, next prayer, prayers, fajr, dhuhr, asr, maghrib, isha, ramadan, eid al-fitr, eid al-adha.",
                    {"what": TEXT, "day?": TEXT}, FREE, "Checking the calendar"),
    "files": Tool("", {"name": TEXT, "open?": TEXT}, FREE, "Looking for {name}"),
    "talk": Tool("", {"about": TEXT}, FREE, ""),
    "voice": Tool("", {"name": TEXT}, FREE, "Changing voice"),
    "desk": Tool("", {"action": TEXT, "app?": TEXT, "text?": TEXT}, FREE, ""),
    "project": Tool("", {"what": choice(*dev.PROJECT), "about?": TEXT, "more?": TEXT, "where?": TEXT}, FREE, "Looking at the project"),
    "project_run": Tool("", {"command": TEXT, "folder": TEXT}, ASK, "Running {command}"),
    "machine": Tool("", {"what": choice(*dev.MACHINE), "about?": TEXT, "more?": TEXT}, FREE, "Looking at the computer"),
    "convert": Tool("", {"how": choice(*dev.CONVERT), "source?": TEXT, "text?": TEXT, "more?": TEXT}, FREE, ""),
    "claude": Tool("", {"task*": TEXT, "folder*": TEXT}, ASK, "Opening Claude"),
    "lessons": Tool("", {"action": TEXT, "said?": TEXT, "means?": TEXT}, FREE, ""),
    "nothing": Tool("", {}, FREE, ""),
}
# What people call an app by what it is: (the app of dynOS, its category in .desktop files, words).
KINDS = [
    ("vault", "FileManager", {"files", "file manager", "file browser", "my files", "finder", "volt", "fault", "fallout", "berkas", "file", "pengelola file", "manajer file", "manajer berkas"}),
    ("quantum", "TerminalEmulator", {"terminal", "console", "command line", "shell", "konsol"}),
    ("sigma", "Calculator", {"calculator", "calc", "kalkulator"}),
    ("", "WebBrowser", {"browser", "web browser", "internet", "peramban"}),
    ("", "TextEditor", {"text editor", "notepad", "editor", "editor teks"}),
    ("", "Email", {"email", "mail", "surel", "e-mail"}),
    ("", "WordProcessor", {"word processor", "word", "writer", "letter", "document editor", "pengolah kata", "surat"}),
    ("", "Spreadsheet", {"spreadsheet", "spreadsheets", "excel", "sheets", "lembar kerja"}),
    ("", "Presentation", {"presentation", "slides", "powerpoint", "presentasi"}),
    ("", "Audio", {"music", "music player", "songs", "musik", "pemutar musik"}),
    ("", "Video", {"video player", "movie player", "pemutar video"}),
    ("prism", "Viewer", {"photos", "pictures", "image viewer", "photo viewer", "foto", "galeri", "gallery"}),
]
App = namedtuple("App", "name others file window kinds")
PRIVATE, OUTSIDE = "private", "outside"
BRINGS = {"read": PRIVATE, "find_files": PRIVATE, "files": PRIVATE, "run_command": PRIVATE, "project": PRIVATE, "project_run": PRIVATE, "look_up": OUTSIDE, "weather": OUTSIDE}       # `machine` and `convert` say it themselves (dev.py)
FACTS, SOURCES = {"calculate", "weather", "look_up"}, ("European Central Bank", "Open-Meteo", "Wikipedia")
ASK_ACTIONS = {"sleep": "Put the computer to sleep", "restart": "Restart the computer. Unsaved work may be lost", "shut down": "Shut the computer down. Unsaved work may be lost"}
# The pages of DynoShell's settings, and what people call them.
PAGES = {"internet": "wi-?fi|internet|network|jaringan|hotspot", "devices": "bluetooth|devices?|perangkat|headphones?", "battery": "battery|power|baterai|daya", "displays": "displays?|screen|monitor|resolution|layar|tampilan layar|resolusi",
         "sound": "sound|audio|volume|speaker|microphone|suara|mikrofon", "appearance": "appearance|theme|look|dark mode|tampilan|tema|mode gelap", "wallpaper": "wallpaper|background|gambar latar",
         "notifications": "notifications?|focus|do not disturb|notifikasi|fokus", "input": "keyboard|trackpad|touchpad|mouse|papan ketik|tetikus", "touchbar": "touch ?bar", "touchid": "touch ?id|fingerprint|sidik jari", "privacy": "privacy|security|lock ?screen|password|privasi|keamanan|kunci layar",
         "desktop": "desktop|dock|windows?|island|jendela", "dynio": "dynio|assistant|horizon|voice|asisten", "time": "calendar|time|prayers?(?: times?)?|kalender|waktu|sholat|jadwal sholat", "general": "general|system|umum|sistem|storage|update|about|tentang"}
SETTINGS = re.compile(r"(?:the |my )?(?:(?P<a>.+?) (?:settings?|preferences|pengaturan|setelan)|(?:settings?|preferences|pengaturan|setelan|setting)(?:nya)?(?: (?:for|of|untuk|page))?(?: (?:the )?(?P<b>.+))?|system (?:settings|preferences))", re.I)
# What Dynio says about itself, and what it says when it is asked for something that it cannot do.
TALK = {"thanks": "You are welcome.", "hello": "Hello. What can I do for you?", "good morning": "Good morning. What can I do for you?", "good afternoon": "Good afternoon. What can I do for you?", "good evening": "Good evening. What can I do for you?",
        "how are you": "I am well, thank you. What can I do for you?", "who are you": "I am Dynio, the assistant of this computer. Everything you tell me stays on it.",
        "which": "Which one do you mean? Tell me the name of the app or the file.", "here": "Yes, I am here. What can I do for you?", "what can you do": "I open apps, files and pages, change the volume, brightness, Wi-Fi and Bluetooth, set timers and reminders, and tell you the weather, the date, prayer times, sums and facts.",
        "no messages": "I cannot send messages or mail. I can open the app for you.", "no calls": "I cannot make calls.", "no orders": "I cannot order, book or buy anything.", "no money": "I cannot see your bank account.",
        "no house": "I cannot control lamps and other things in the house."}
PROGRAMS = re.compile(r"\.(?:desktop|sh|bash|zsh|py|pl|rb|js|jar|exe|msi|bat|appimage|run|bin|deb|rpm|flatpakref|zst)$", re.I)


class NoApp(ValueError):
    """There is no such app. The model is told which there are."""


class No(Exception):
    """The user did not say yes."""


def schemas():
    """The tools as the language model is told about them. The order is fixed: the cached prompt depends on it."""
    out = []
    for name, tool in TOOLS.items():
        if tool.about:
            out.append({"type": "function", "function": {"name": name, "description": tool.about, "parameters": {
                "type": "object", "properties": {p.rstrip("?"): kind for p, kind in tool.params.items() if not p.endswith("*")},
                "required": [p for p in tool.params if not p.endswith(("?", "*"))], "additionalProperties": False}}})
    return out


# Commands that cannot be taken back. A small model once wanted to empty Documents when Downloads was meant.
FOR_GOOD = re.compile(r"(?:^|[\s;&|(`'\"/\\])(?:rm|rmdir|unlink|shred|dd|truncate|wipefs|blkdiscard|mkfs[.\w]*|[fs]disk|sgdisk|parted)(?=[\s;&|)`'\"]|$)|\s-delete\b")


def checked(name, args):
    """The arguments if they fit the tool, else ValueError. A model's word is never taken for it."""
    tool = TOOLS.get(name)
    if not tool or not isinstance(args, dict):
        raise ValueError(f"There is no tool called {name}.")
    clean = {}
    for key, kind in tool.params.items():
        p, value = key.rstrip("?*"), args.get(key.rstrip("?*"))
        if value is None or value == "" and key.endswith(("?", "*")):
            if not key.endswith(("?", "*")):
                raise ValueError(f"{name} needs {p}.")
            continue
        if kind["type"] == "integer":
            if not re.fullmatch(r"-?\d{1,6}", str(value)):
                raise ValueError(f"{p} must be a whole number.")
            value = int(value)
        elif not isinstance(value, (str, int, float)) or isinstance(value, bool) or len(str(value)) > 8000:
            raise ValueError(f"{p} must be text.")
        else:
            value = str(value).strip() if p != "text" else str(value)
            if "enum" in kind and value not in kind["enum"]:
                raise ValueError(f"{p} must be one of: {', '.join(kind['enum'])}.")
        clean[p] = value
    if name == "run_command":
        if FOR_GOOD.search(clean["command"]):
            raise ValueError("I do not run commands that delete for good. `gio trash FILE` moves a file to the trash.")
        if not all(c.isprintable() or c in "\n\t" for c in clean["command"]):
            raise ValueError("That command has invisible characters in it.")      # what is shown must be what runs
    if name == "project_run":
        dev.checked(clean["command"], clean["folder"])
    return clean


def question(name, args, seen=frozenset()):
    """(title, detail) to ask the user first, or None when the tool may simply run.
    seen: which kinds of text that the user did not write are in the conversation."""
    level = TOOLS[name].level
    if name == "control":
        level = ASK if args["action"] in ASK_ACTIONS else FREE
    elif name == "open_file" and (PROGRAMS.search(args["path"]) or os.access(home(args["path"]), os.X_OK) and not os.path.isdir(home(args["path"]))):
        level = ASK
    elif name == "type_text" and re.search(r"[\r\n]", args["text"]):       # Return may send a message or run a command
        level = ASK
    if level == FREE or (level == EFFECT and not seen) or (level == LOOKUP and PRIVATE not in seen):
        return None
    if name == "control":
        return ASK_ACTIONS[args["action"]] + "?", ""
    return {
        "open_app": lambda: (f"Open {args['name']}?", ""),
        "close_app": lambda: (f"Close {args['name']}?", ""),
        "open_page": lambda: ("Open this page in the browser?", page(args["address"])),
        "open_file": lambda: ("Open this file? It may be a program.", home(args["path"])),
        "weather": lambda: ("Ask Open-Meteo for the weather here?", args.get("place", "")),
        "look_up": lambda: ("Search Wikipedia for this?", args["topic"]),
        "type_text": lambda: ("Type this into the window in front?", args["text"]),
        "run_command": lambda: ("Empty the trash? This cannot be undone." if "--empty" in args["command"] else "Run this command?", args["command"]),
        "project_run": lambda: dev.question(args["command"], args["folder"]),
        "remember": lambda: ("Remember this?", args["fact"]),
        "forget": lambda: ("Delete everything I remember about you?", ""),
        "claude": lambda: hand.question(args["task"], args["folder"]),
    }[name]()


def home(path):
    return os.path.realpath(os.path.join(os.path.expanduser("~"), os.path.expanduser(path)))


def page(address):
    """An https address for the browser; anything that is not an address becomes a search."""
    address = address.strip()
    if re.fullmatch(r"https?://[^\s]+", address):
        return address
    if re.fullmatch(r"(?:[\w-]+\.)+[a-zA-Z]{2,}(?::\d+)?(?:/\S*)?", address):
        return "https://" + address
    return "https://duckduckgo.com/?" + urllib.parse.urlencode({"q": address})


async def run(*command, text=None, timeout=15, limit=20_000):
    """What the command printed, or OSError in plain words."""
    try:
        p = await asyncio.create_subprocess_exec(*command, stdin=asyncio.subprocess.PIPE if text is not None else asyncio.subprocess.DEVNULL,
                                                 stdout=asyncio.subprocess.PIPE, stderr=asyncio.subprocess.STDOUT, start_new_session=True)
    except FileNotFoundError:
        raise OSError(f"{command[0]} is not installed.") from None
    try:
        out, _ = await asyncio.wait_for(p.communicate(None if text is None else text.encode()), timeout)
    except asyncio.TimeoutError:
        raise OSError(f"{command[0]} took too long.") from None
    finally:
        if p.returncode is None:
            with contextlib.suppress(ProcessLookupError):
                os.killpg(p.pid, signal.SIGKILL)     # a shell would leave behind what it started
    out = out[:limit].decode("utf-8", "replace").strip()
    if p.returncode:
        wrong = OSError(out.splitlines()[-1] if out else f"{command[0]} did not work.")
        wrong.code, wrong.output = p.returncode, out     # failed tests are an answer too (dev.py)
        raise wrong
    return out


class Tools:
    """Runs the tools. confirm(title, detail) asks the user and returns True only for a yes."""

    def __init__(self, confirm, reminders, settings, doing=lambda tool, text: None, run=run):
        self.confirm, self.reminders, self.settings, self.doing, self.run = confirm, reminders, settings, doing, run
        self.seen, self.sources = set(), set()       # sources: whose data the answer uses; the daemon empties it for each question
        self._apps = (0, [])
        self.wish = ""                               # what the user wanted before this, for "give it to Claude"
        self.lessons, self.made = lessons.Lessons(settings), []     # made: what was done for this question; the daemon empties it
        self.last = None                             # (tool, arguments, answer) of what was done last: "and tomorrow?" refers to it
        self.dev = dev.Dev(self)
        self.here = here.Here(lambda *command, **more: self.run(*command, **more), self.shell_setting)

    def new_conversation(self):
        self.seen.clear()
        self.wish = ""

    async def call(self, name, args):
        """The answer in a sentence. Raises No, ValueError or OSError."""
        args = checked(name, args)
        app = name == "run_command" and re.sub(r"^(?:open|start|launch) ", "", args["command"])
        if app and self.is_app(app):                 # a model that writes "open terminal" means the app
            name, args = "open_app", {"name": app}
        if name == "claude":                         # what is shown is what goes out
            args = {"task": hand.clean(args.get("task") or self.wish), "folder": hand.folder(args.get("folder"), None if args.get("folder") else await self.dev.chosen())}
            if not args["task"]:
                raise ValueError("What shall I ask Claude? Say it in one sentence.")
            if not hand.program():
                raise ValueError("Claude Code is not installed on this computer.")
        ask = question(name, args, self.seen)
        if ask and await self.confirm(*ask) is not True:
            raise No("The user said no.")
        if TOOLS[name].doing:
            text = TOOLS[name].doing.format(**{**{p.rstrip("?*"): "" for p in TOOLS[name].params}, **args}).strip()
            self.doing(name, text[:1].upper() + text[1:])
        if name in BRINGS:
            self.seen.add(BRINGS[name])          # before it runs: a tool that fails half-way may have read something
        answer = getattr(self, f"{name}_" if name in ("reminders", "lessons") else name)(**args)
        answer = await answer if asyncio.iscoroutine(answer) else answer
        self.sources |= {s for s in SOURCES if name in FACTS and s in answer}
        self.last = name, args, answer
        self.made.append((name, args))
        return answer

    # ---- Apps, pages and files

    def apps(self):
        """Every installed app, read again after a minute."""
        if time.monotonic() - self._apps[0] > 60 or not self._apps[1]:
            self._apps = (time.monotonic(), list(installed_apps()))
        return self._apps[1]

    def is_app(self, name):
        return self._find_app(name) is not None or settings_page(name) is not None

    def _find_app(self, name):
        """By its name, then by what it is, then by a part of its name. dynOS's own app comes first."""
        want = name.lower().strip()
        apps = self.apps()
        kind = next((k for k in KINDS if want in k[2]), ("", None, ()))
        for fits in (lambda a: want == a.name.lower(), lambda a: kind[0] == a.name.lower(), lambda a: kind[1] in a.kinds, lambda a: want in a.others,
                     lambda a: want in a.name.lower().split(), lambda a: len(want) > 3 and a.name.lower().startswith(want)):
            found = next((a for a in apps if fits(a)), None)
            if found:
                return found
        # As it was heard: "spotifi", "fire fox".
        near = difflib.get_close_matches(want.replace(" ", ""), [a.name.lower().replace(" ", "") for a in apps], 1, 0.84) if len(want) > 4 else []
        return next((a for a in apps if a.name.lower().replace(" ", "") in near), None)

    async def _windows(self, app):
        ids = {app.window.lower(), os.path.basename(app.file)[:-8].lower(), app.name.lower()} - {""}
        return [w["address"] for w in json.loads(await self.run("hyprctl", "clients", "-j", limit=2_000_000) or "[]")
                if ids & {w.get("class", "").lower(), w.get("initialClass", "").lower()} and re.fullmatch(r"0x[0-9a-f]+", w.get("address", ""))]

    async def _start(self, what, *command):
        """Opens something in a unit of its own. As a child of Dynio the app would keep the pipe of run() open, so that run() waits
        and gives up; it would end when Dynio ends, and be the first to go when memory runs out (dynio.service)."""
        try:
            await self.run("systemd-run", "--user", "--quiet", "--collect", "--expand-environment=no", "--slice=app.slice",
                           "--service-type=forking", "--property=ExitType=cgroup", "--property=GuessMainPID=no", "--", *command)
        except OSError:
            raise OSError(f"{what} could not be opened.") from None

    async def open_app(self, name):
        app, page_ = self._find_app(name), settings_page(name)
        if page_ is not None and not (app and app.name.lower() == name.lower()):
            await self.run("qs", "-c", "dynoshell", "ipc", "call", "island", *(["settingsPage", page_] if page_ else ["settings"]))
            return "Here are the settings."
        if not app:
            raise NoApp(f"There is no app called {name} on this computer.")
        windows = await self._windows(app)
        if windows:
            await self.run("hyprctl", "eval", f'hl.dispatch(hl.dsp.focus({{ window = "address:{windows[0]}" }}))')
            return f"Here is {app.name}."
        await self._start(app.name, "gio", "launch", app.file)
        return f"Opening {app.name}."

    async def close_app(self, name):
        if name == "this window":
            front = json.loads(await self.run("hyprctl", "activewindow", "-j") or "{}").get("address")
            if not front:
                raise ValueError("There is no window in front.")
            await self.run("hyprctl", "eval", f'hl.dispatch(hl.dsp.window.close({{ window = "address:{front}" }}))')
            return "The window is closing."
        app = self._find_app(name)
        windows = await self._windows(app) if app else []
        if not windows:
            raise ValueError(f"{app.name if app else name} is not open.")
        for address in windows:                   # asks the app to close, so it can still offer to save
            await self.run("hyprctl", "eval", f'hl.dispatch(hl.dsp.window.close({{ window = "address:{address}" }}))')
        return f"{app.name} is closing."

    async def open_page(self, address):
        await self._start("The page", "xdg-open", page(address))
        return "It is open in your browser."

    async def claude(self, task, folder):
        await self._start("The terminal", "dynos-quantum", "--working-directory", folder, "--title", "Claude", "-e", hand.program(), "--", task)
        return "Claude has it, in the terminal. It asks you there before it changes anything."

    async def find_files(self, name):
        found = await asyncio.get_running_loop().run_in_executor(None, find_files, name)
        return "\n".join(found) if found else f"No file has {name} in its name."

    async def files(self, name, open=""):
        """For somebody who asks: in a sentence, and at once."""
        found = await asyncio.get_running_loop().run_in_executor(None, find_files, name)
        if not found:
            return f"No file has {name} in its name."
        if open:
            return await self.call("open_file", {"path": found[0]})
        listed = [f"{os.path.basename(p)} in {os.path.relpath(os.path.dirname(p), os.path.expanduser('~')).replace('.', 'your home folder', 1) if os.path.dirname(p) == os.path.expanduser('~') else os.path.relpath(os.path.dirname(p), os.path.expanduser('~'))}" for p in found]
        return f"I found {listed[0]}." if len(listed) == 1 else f"I found {len(listed)}, the newest first: {'; '.join(listed[:3])}."

    async def open_file(self, path):
        if not os.path.exists(home(path)):
            raise ValueError(f"There is no {path}.")
        await self._start(os.path.basename(home(path)), "xdg-open", home(path))
        return f"Opening {os.path.basename(home(path))}."

    async def read(self, source, path=None):
        if source == "clipboard":
            text = await self.run("wl-paste", "--no-newline", "--type", "text")
        elif source == "selection":
            text = await self.run("wl-paste", "--primary", "--no-newline", "--type", "text")
        elif source == "file":
            text = await asyncio.get_running_loop().run_in_executor(None, read_file, path or "")
        else:
            windows = json.loads(await self.run("hyprctl", "clients", "-j", limit=2_000_000) or "[]")
            titles = [f"{w.get('class', '')}: {w.get('title', '')}" for w in sorted(windows, key=lambda w: w.get("focusHistoryID", 99)) if not w.get("hidden")]
            shot = os.path.join(os.environ.get("XDG_RUNTIME_DIR", "/tmp"), f"dynio-screen-{os.getpid()}.png")
            try:
                await self.run("grim", "-t", "png", "-l", "1", shot)
                os.chmod(shot, 0o600)
                words = await self.run("tesseract", shot, "-", "-l", "eng+ind", "--psm", "11", timeout=40)
            finally:
                if os.path.exists(shot):
                    os.remove(shot)
            text = "Windows, the front one first:\n" + "\n".join(titles[:8]) + "\nWords on the screen:\n" + re.sub(r"\s*\n\s*", "\n", words)
        return text[:3500] or f"The {source} is empty."

    async def type_text(self, text):
        await self.run("wtype", "--", text, timeout=60)
        return "Done."

    async def run_command(self, command):
        out = await self.run("bash", "-c", command + "\n", timeout=120, limit=3000)
        return out or "It ran and printed nothing."

    # ---- The computer

    async def setting(self, name, value):
        value = value.lower().rstrip("% ")
        if name in ("volume", "brightness"):
            now = await self._level(name)
            if value == "get":
                return f"The {name} is at {now} percent."
            if value in ("up", "down"):
                level = now + (10 if value == "up" else -10)
            elif re.fullmatch(r"[+-]\d{1,3}", value):
                level = now + int(value)
            elif re.fullmatch(r"\d{1,3}", value) and int(value) <= 100:
                level = int(value)
            else:
                raise ValueError(f"The {name} goes from 0 to 100.")
            level = max(5 if name == "brightness" else 0, min(100, level))    # never a black screen
            if name == "volume":
                await self.run("wpctl", "set-volume", "@DEFAULT_AUDIO_SINK@", f"{level}%")
            else:
                await self.run("brightnessctl", "--class=backlight", "set", f"{level}%")
            return f"{name.capitalize()} {level} percent."
        if value not in ("on", "off", "get"):
            raise ValueError(f"{name} can only be on or off.")
        label = {"wifi": "Wi-Fi", "bluetooth": "Bluetooth", "mute": "Mute"}.get(name, name.capitalize())
        now = await self._is_on(name)
        if value == "get":
            return f"{label} is {'on' if now else 'off'}."
        on = value == "on"
        if on != now:
            await self.run(*{
                "mute": ["wpctl", "set-mute", "@DEFAULT_AUDIO_SINK@", "1" if on else "0"],
                "wifi": ["nmcli", "radio", "wifi", value],
                "bluetooth": ["bluetoothctl", "power", value],
                "dark mode": ["qs", "-c", "dynoshell", "ipc", "call", "toggles", "darkmode"],
                "do not disturb": ["qs", "-c", "dynoshell", "ipc", "call", "toggles", "quiet", value],
            }[name])
        return f"{label} is {value}." if name != "mute" else ("The sound is off." if on else "The sound is on.")

    async def _level(self, name):
        if name == "volume":
            return round(float(re.search(r"[\d.]+", await self.run("wpctl", "get-volume", "@DEFAULT_AUDIO_SINK@"))[0]) * 100)
        return int(re.search(r"(\d+)%", await self.run("brightnessctl", "--class=backlight", "-m"))[1])

    async def _is_on(self, name):
        if name == "dark mode":
            return self.shell_setting("appearanceMode") != "light"
        command, sign = {"mute": (["wpctl", "get-volume", "@DEFAULT_AUDIO_SINK@"], "MUTED"), "wifi": (["nmcli", "radio", "wifi"], "enabled"),
                         "bluetooth": (["bluetoothctl", "show"], "Powered: yes"), "do not disturb": (["qs", "-c", "dynoshell", "ipc", "call", "toggles", "isQuiet"], "true")}[name]
        return sign in await self.run(*command)

    @staticmethod
    def shell_setting(key):
        """One of DynoShell's own settings, "" if it is not there."""
        folder = os.environ.get("XDG_CONFIG_HOME") or os.path.expanduser("~/.config")
        try:
            with open(os.path.join(folder, "dynoshell/settings.json"), encoding="utf-8") as f:
                return json.load(f).get(key, "")
        except (OSError, ValueError, AttributeError):
            return ""

    async def control(self, action):
        done = {"play": "Playing.", "pause": "Paused.", "next": "Next track.", "previous": "Previous track.", "screenshot": "Screenshot taken.",
                "lock": "Locked.", "sleep": "Good night.", "restart": "Restarting.", "shut down": "Goodbye."}[action]
        if action in ("play", "pause", "next", "previous"):
            try:
                await self.run("playerctl", action)
            except OSError:
                raise OSError("Nothing is playing.") from None
        elif action in ("screenshot", "lock"):
            await self.run("qs", "-c", "dynoshell", "ipc", "call", *(["capture", "screen"] if action == "screenshot" else ["lock", "lock"]))
        else:
            await self.run("systemctl", {"sleep": "suspend", "restart": "reboot", "shut down": "poweroff"}[action])
        return done

    async def desk(self, action, app="", text=""):
        """Windows, desktops, the tools of the screen and notes (desk.py)."""
        said, command = desk.command(action, text)
        if app:
            if not await self._windows(self._find_app(app)):
                raise OSError(f"{app} is not open.")
            await self.open_app(app)
            await asyncio.sleep(0.15)                # until the desktop knows which window is in front now
        await self.run(*command)
        return said

    async def now(self, what):
        moment = datetime.now()
        if what == "playing":
            return await self._playing()
        if what == "network":
            return await self._network()
        if what == "disk":
            space = shutil.disk_usage(os.path.expanduser("~"))
            return f"{space.free / 1e9:.0f} GB of {space.total / 1e9:.0f} GB are free on the disk."
        if what == "memory":
            with open("/proc/meminfo") as f:
                size = {k: int(v.split()[0]) * 1024 / 1e9 for k, v in (line.split(":") for line in f)}
            return f"{size['MemTotal'] - size['MemAvailable']:.1f} GB of {size['MemTotal']:.1f} GB of memory are in use, and {size['MemAvailable']:.1f} GB are available."
        if what == "time":
            return f"It is {facts.spoken_time(moment)}."
        if what == "date":
            return f"It is {facts.spoken_date(moment)}."
        for battery in sorted(os.listdir("/sys/class/power_supply")) if os.path.isdir("/sys/class/power_supply") else []:
            folder = os.path.join("/sys/class/power_supply", battery)
            if battery.startswith("BAT"):
                with open(os.path.join(folder, "capacity")) as a, open(os.path.join(folder, "status")) as b:
                    level, state = a.read().strip(), b.read().strip().lower()
                left = lasts(folder) if state == "discharging" else ""
                return f"The battery is at {level} percent" + (" and charging." if state == "charging" else f", enough for about {left}." if left else ".")
        raise OSError("I cannot see a battery.")

    async def _playing(self):
        self.seen.add(OUTSIDE)                       # the name of a song or a video may be anything
        try:
            state, title, artist = ((await self.run("playerctl", "metadata", "--format", "{{status}}\t{{title}}\t{{artist}}")).split("\t") + ["", ""])[:3]
        except OSError:
            title = ""
        if not title.strip():
            return "Nothing is playing."
        plain_ = lambda text: re.sub(r"\s+", " ", text).strip(" .")[:120]
        return f"{'Paused:' if state.strip() == 'Paused' else 'This is'} {plain_(title)}" + (f" by {plain_(artist)}" if artist.strip() else "") + "."

    async def _network(self):
        for line in (await self.run("nmcli", "-t", "-f", "ACTIVE,SSID,SIGNAL", "device", "wifi", "list", "--rescan", "no")).splitlines():
            m = re.fullmatch(r"yes:(.*):(\d+)", line)
            if m:
                return f"You are connected to {re.sub(r'.(:)', r':', m[1]) if chr(92) in m[1] else m[1]}, with a signal of {m[2]} percent."
        for line in (await self.run("nmcli", "-t", "-f", "TYPE,STATE,CONNECTION", "device")).splitlines():
            kind, state, name = (line.split(":", 2) + ["", ""])[:3]
            if state == "connected" and kind in ("ethernet", "gsm", "bt"):
                return f"You are connected to {name}."
        return "You are not connected to a network."

    async def islamic(self, what, day=""):
        """The Hijri date, the prayers and the feasts, with the place and the settings of the island."""
        now, what, offset = datetime.now(), what.lower().strip(), int(self.shell_setting("hijriOffset") or 0)
        ahead = 1 if day.lower() in ("tomorrow", "besok") else 0
        what = next((name for name in here.FEASTS if what in (name, name.replace("al-", ""), name.replace("al-", "ul-"))), {"eid": "eid al-fitr", "lebaran": "eid al-fitr", "hijri date": "date"}.get(what, what))
        if what in here.FEASTS:
            when = here.feast(what, now.date(), offset)
            name = {"ramadan": "Ramadan", "eid al-fitr": "Eid al-Fitr", "eid al-adha": "Eid al-Adha", "islamic new year": "The Islamic new year", "mawlid": "Mawlid", "isra mi'raj": "Isra Mi'raj"}[what]
            return f"{name} {'begins' if what == 'ramadan' else 'is'} on {facts.spoken_date(when)}, in {(when - now.date()).days} days. The ministry may still move it by a day."
        where, options = await self.here.place(), here.how(self.shell_setting)
        if what == "date":
            d, month, year = here.hijri(now.date() + timedelta(days=ahead), offset) if ahead else here.hijri_now(now, where, options, offset)
            return f"{'Tomorrow' if ahead else 'Today'} is {d} {here.HIJRI['en'][month - 1]} {year} in the Hijri calendar."
        if not where:
            raise ValueError("Tell me which town you mean, or set your place in the settings.")
        town = where.name or "this place"
        if what == "next prayer":
            name, when = here.next_prayer(now, where, options)
            return f"The next prayer in {town} is {here.NAMES['en'][name]} at {when:%H:%M}, in {state.span(max(60, (when - now).total_seconds() // 60 * 60))}."
        times = here.prayers(now.date() + timedelta(days=ahead), where, **options)
        if what == "prayers":
            return f"{'Tomorrow' if ahead else 'Today'} in {town}: " + ", ".join(f"{here.NAMES['en'][name]} {when:%H:%M}" for name, when in times.items()) + "."
        name = {"sunset": "maghrib", "subuh": "fajr", "dzuhur": "dhuhr", "ashar": "asr", "isya": "isha"}.get(what, what)
        if name not in here.PRAYERS and name != "imsak":
            raise ValueError("I know the Hijri date, the five prayers, Ramadan and Eid.")
        of = lambda all_: all_["fajr"] - timedelta(minutes=10) if name == "imsak" else all_[name]
        when = of(times)
        if when <= now and not day:                  # over for today: the next one is meant
            ahead, when = 1, of(here.prayers(now.date() + timedelta(days=1), where, **options))
        left = f", in {state.span((when - now).total_seconds() // 60 * 60)}" if (when - now).total_seconds() >= 60 and not (ahead and day) else ""
        return f"{'Imsak' if name == 'imsak' else here.NAMES['en'][name]} {'tomorrow' if ahead else 'today'} in {town} is at {when:%H:%M}{left}."

    def talk(self, about):
        return TALK[about]

    # ---- For programmers (dev.py)

    def project(self, **args):
        return self.dev.project(**args)

    def project_run(self, command, folder):
        return self.dev.project_run(command, folder)

    def machine(self, **args):
        return self.dev.machine(**args)

    def convert(self, **args):
        return self.dev.convert(**args)

    # ---- Reminders, memory and voice: kept by the daemon

    async def remind(self, text, at, repeat=""):
        if not repeat:
            return self.reminders.add(text, at)
        # One that comes back belongs in the calendar of the island, where it can be seen and changed.
        when = state.moment(at)
        wrong = (await self.run("qs", "-c", "dynoshell", "ipc", "call", "time", "remind", f"{when:%Y-%m-%dT%H:%M}", repeat, text.strip()[:200] or "Reminder")).strip()
        if wrong:
            raise ValueError(wrong)
        often = {"daily": "every day", "weekdays": "every weekday", "weekly": f"every {when:%A}", "monthly": "every month", "yearly": "every year"}[repeat]
        return f"I will remind you {often} at {facts.spoken_time(when)}" + (f": {text.strip()}." if text.strip() else ".")

    def reminders_(self, action, day="", which=""):
        return self.reminders.cancel(which == "last") if action == "cancel" else self.reminders.spoken(day=day)

    def remember(self, fact):
        self.settings.remember(fact)
        return "I will remember that."

    def memories(self):
        notes = self.settings.notes()
        return "You asked me to remember: " + "; ".join(notes) + "." if notes else "You have not asked me to remember anything."

    def forget(self):
        self.settings.forget()
        self.lessons.clear()
        return "I have forgotten all of it."

    def lessons_(self, action, said="", means=""):
        know, shown = self.lessons, re.sub(r"\s+", " ", said)[:80]
        if action == "teach":
            steps, rest = commands.plan(means, self.is_app)
            if not lessons.teachable(said):
                raise ValueError(tongue.both(f"“{shown}” cannot get another meaning.", f"“{shown}” tidak bisa diberi arti lain."))
            if (rest or not steps or steps[0][0] in ("lessons", "nothing")) and not skills.choose(means, skills.every()):
                raise ValueError(tongue.both(f"I do not know yet how to do “{means[:80]}” at once. Say it in another way.", f"Saya belum bisa langsung mengerjakan “{means[:80]}”. Coba katakan dengan cara lain."))
            know.learn(said, "told", means)
            return tongue.both(f"I have learned it: “{shown}” means “{means[:80]}”.", f"Sudah saya pelajari: “{shown}” berarti “{means[:80]}”.")
        if action == "list":
            return know.spoken()
        if action in ("on", "off"):
            self.settings.set("learn", action == "on")
            return tongue.both("I am learning from you again.", "Saya belajar lagi dari Anda.") if action == "on" else tongue.both("I only learn now what you teach me yourself.", "Sekarang saya hanya belajar dari yang Anda ajarkan langsung.")
        if action == "forget all":
            know.clear()
            return tongue.both("I have forgotten all my lessons.", "Semua pelajaran sudah saya lupakan.")
        said = know.last() or "" if action == "forget last" else said
        if not said or not know.unlearn(said):
            return tongue.both("I had not learned that.", "Itu belum pernah saya pelajari.")
        return tongue.both(f"I have forgotten what “{said[:80]}” means.", f"Arti “{said[:80]}” sudah saya lupakan.")

    def voice(self, name):
        self.settings.set("voice", name)
        return f"Hello, I am {self.settings['voice']}."

    def nothing(self):
        return ""

    # ---- Facts: plain functions that may wait for the internet

    async def _fact(self, function, *args):
        try:
            return await asyncio.get_running_loop().run_in_executor(None, function, *args)
        except facts.Unknown as e:
            raise ValueError(str(e)) from None
        except (KeyError, TypeError, IndexError, ValueError, OverflowError):
            raise ValueError("I could not work that out.") from None

    def calculate(self, expression):
        return self._fact(facts.calculate, expression)

    def time_in(self, place):
        return self._fact(facts.time_in, place)

    def dates(self, start, end=None, days=None):
        return self._fact(facts.dates, start, end, days)

    async def weather(self, place="", day="", about=""):
        return await self._fact(facts.weather, place or await self.town(), day, about)

    async def town(self):
        """Where the user is, as far as Dynio was told or the island knows."""
        if self.settings["place"]:
            return self.settings["place"]
        found = await self.here.place()
        return f"{found.name}, {found.country}".rstrip(", ") if found and found.name else self.shell_setting("weatherLocationName")

    def look_up(self, topic, language="en", exact=""):
        return self._fact(facts.look_up, topic, language, bool(exact))


def settings_page(name):
    """The page of the settings that is meant, "" for the settings themselves, None for something else."""
    m = SETTINGS.fullmatch(name.strip())
    if not m:
        return None
    words = (m["a"] or m["b"] or "").lower()
    return next((page_ for page_, pattern in PAGES.items() if re.fullmatch(pattern, words)), None if words and words != "system" else "")


def lasts(folder):
    """How long the battery holds at what is used now, or ""."""
    values = {}
    for name in ("energy_now", "power_now", "charge_now", "current_now"):
        with contextlib.suppress(OSError, ValueError), open(os.path.join(folder, name)) as f:
            values[name] = abs(int(f.read()))
    for left, rate in (("energy_now", "power_now"), ("charge_now", "current_now")):
        if values.get(left) and values.get(rate):
            return state.span(round(values[left] / values[rate] * 3600 / 600) * 600 or 600)
    return ""


def installed_apps():
    folders = [os.environ.get("XDG_DATA_HOME") or os.path.expanduser("~/.local/share"), os.path.expanduser("~/.local/share/flatpak/exports/share"),
               "/var/lib/flatpak/exports/share", *(os.environ.get("XDG_DATA_DIRS") or "/usr/local/share:/usr/share").split(":")]
    known = set()
    for folder in dict.fromkeys(folders):
        folder = os.path.join(folder, "applications")
        for file in sorted(os.listdir(folder)) if os.path.isdir(folder) else []:
            if not file.endswith(".desktop") or file in known:
                continue
            known.add(file)
            entry = configparser.RawConfigParser(strict=False, delimiters=("=",), comment_prefixes=("#",))
            entry.optionxform = str
            try:
                entry.read(os.path.join(folder, file), encoding="utf-8")
                e = entry["Desktop Entry"]
            except (configparser.Error, KeyError, UnicodeDecodeError):
                continue
            if e.get("Type", "Application") != "Application" or "true" in (e.get("NoDisplay", ""), e.get("Hidden", "")) or not e.get("Name"):
                continue
            others = {e.get(k, "").lower() for k in ("GenericName", "Name[id]", "GenericName[id]", "Name[en_GB]")} | {
                os.path.basename((shlex.split(e.get("Exec", "").replace("'", "")) or [""])[0]).lower(), file[:-8].rsplit(".", 1)[-1].lower()}
            yield App(e["Name"], others - {"", "env", "sh", "bash", "flatpak"}, os.path.join(folder, file), e.get("StartupWMClass", ""), e.get("Categories", "").split(";"))


def find_files(name, seconds=3, most=12):
    """Paths under the home folder with these words in the name, newest first. Hidden folders stay hidden."""
    words, found, until = name.lower().split(), [], time.monotonic() + seconds
    for folder, inside, files in os.walk(os.path.expanduser("~")):
        inside[:] = [d for d in inside if not d.startswith(".") and d not in ("node_modules", "__pycache__")]
        for item in files + inside:
            if not item.startswith(".") and all(w in item.lower() for w in words):
                path = os.path.join(folder, item)
                try:
                    found.append((os.stat(path).st_mtime, path))
                except OSError:
                    continue
        if time.monotonic() > until or len(found) > 500:
            break
    return [p for _, p in sorted(found, reverse=True)[:most]]


def read_file(path):
    """The beginning of a text file in the home folder. Hidden files, where keys and passwords live, are left alone."""
    real, root = home(path), os.path.realpath(os.path.expanduser("~"))
    if not real.startswith(root + os.sep) or any(part.startswith(".") for part in os.path.relpath(real, root).split(os.sep)):
        raise ValueError("I only read files in your home folder, and no hidden ones.")
    if os.path.isdir(real) or not os.path.exists(real):
        raise ValueError(f"There is no file {path}.")
    if real.lower().endswith(".pdf"):
        import subprocess
        if not shutil.which("pdftotext"):
            raise ValueError("I cannot read this PDF.")
        return subprocess.run(["pdftotext", "-l", "5", "--", real, "-"], capture_output=True, timeout=15).stdout.decode("utf-8", "replace")[:3500]
    with open(real, "rb") as f:
        data = f.read(12_000)
    if b"\0" in data:
        raise ValueError(f"{os.path.basename(real)} is not a text file.")
    return data.decode("utf-8", "replace")
