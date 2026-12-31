"""What apps from elsewhere have in common: their place in the launcher, their pictures, what is fetched for them, and the
one small window that asks, shows how far it is, or says what is wrong."""
import contextlib
import hashlib
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
import urllib.error
import urllib.request
from pathlib import Path

HOME = Path.home()
DATA = Path(os.environ.get("XDG_DATA_HOME") or HOME / ".local/share")
STATE = Path(os.environ.get("XDG_STATE_HOME") or HOME / ".local/state") / "dynos"
CACHE = Path(os.environ.get("XDG_CACHE_HOME") or HOME / ".cache") / "dynos"
ENTRIES, ICONS, OURS = DATA / "applications", DATA / "icons/hicolor/256x256/apps", DATA / "dynos"
SAY_YES = False                                  # dynos-app --yes: for programs, and where there is no screen


class Problem(Exception):
    """One sentence for the person: what is wrong, and what to do."""


def size(n):
    return f"{n / 1e9:.1f} GB" if n >= 1e9 else f"{max(1, round(n / 1e6))} MB"


def used(folder):
    """How much of the disk a folder takes, in bytes."""
    if not Path(folder).exists():
        return 0
    out = subprocess.run(["du", "-sB1", str(folder)], capture_output=True, text=True).stdout.split()
    return int(out[0]) if out else 0


def slug(name):
    return re.sub(r"[^a-z0-9]+", "-", name.lower().replace("+", "p")).strip("-")[:48] or "app"


def scale():
    """Dots of the screen for each one of the desktop; the sharpest screen counts."""
    with contextlib.suppress(OSError, ValueError, subprocess.SubprocessError):
        screens = json.loads(subprocess.run(["hyprctl", "-j", "monitors"], capture_output=True, text=True, timeout=5).stdout)
        return max(float(s["scale"]) for s in screens)
    return 1.0


def dark():
    out = subprocess.run(["gsettings", "get", "org.gnome.desktop.interface", "color-scheme"], capture_output=True, text=True)
    return "dark" in out.stdout


def remember(name, value=None):
    """A few facts that last, in one file for each kind."""
    file = STATE / f"{name}.json"
    if value is None:
        with contextlib.suppress(OSError, ValueError):
            return json.loads(file.read_text())
        return {}
    STATE.mkdir(parents=True, exist_ok=True)
    file.write_text(json.dumps(value))
    return value


# ---- the launcher ------------------------------------------------------------------------------------------------------------
def line(text):
    return re.sub(r"[\x00-\x1f]+", " ", str(text or "")).strip()


def enter(app, name, kind, file, window="", icon="", about="", types=(), group="", hidden=False):
    """Gives an app its place. `app` is the name of the .desktop file; the file itself says where the app is, so nothing has
    to be quoted. True when something changed."""
    rows = ["[Desktop Entry]", "Type=Application", f"Name={line(name)}", f"Exec=dynos-app run {app} %F", f"Icon={icon or 'application-x-executable'}"]
    rows += [f"Comment={line(about)}"] if about else []
    rows += [f"StartupWMClass={line(window)}"] if window else []
    rows += [f"MimeType={';'.join(types)};"] if types else []
    rows += [f"Categories={group}"] if group else []
    rows += ["NoDisplay=true"] if hidden else ["Actions=remove;"]
    rows += [f"X-dynOS-Kind={kind}", f"X-dynOS-File={line(file)}"]
    rows += [] if hidden else ["", "[Desktop Action remove]", "Name=Remove from dynOS…", f"Exec=dynos-app remove {app}"]
    text, to = "\n".join(rows) + "\n", ENTRIES / f"{app}.desktop"
    if to.exists() and to.read_text(encoding="utf-8") == text:
        return False
    ENTRIES.mkdir(parents=True, exist_ok=True)
    new = to.with_suffix(".new")                 # the shell looks again when a name in the folder changes, not when a file does
    new.write_text(text, encoding="utf-8")
    new.replace(to)
    if types:
        subprocess.run(["update-desktop-database", "-q", str(ENTRIES)], capture_output=True)
    return True


def entries(kind=None):
    """The apps from elsewhere: {id: {name, kind, file, window, icon, hidden}}."""
    found = {}
    for file in sorted(ENTRIES.glob("dynos-*.desktop")):
        facts = dict(row.split("=", 1) for row in file.read_text(encoding="utf-8", errors="replace").split("\n[")[0].splitlines() if "=" in row)
        if "X-dynOS-Kind" in facts and kind in (None, facts["X-dynOS-Kind"]):
            found[file.stem] = {"name": facts.get("Name", ""), "kind": facts["X-dynOS-Kind"], "file": facts.get("X-dynOS-File", ""), "window": facts.get("StartupWMClass", ""),
                                "icon": facts.get("Icon", ""), "hidden": facts.get("NoDisplay") == "true"}
    return found


def leave(app):
    for file in (ENTRIES / f"{app}.desktop", ICONS / f"{app}.png"):
        file.unlink(missing_ok=True)


def picture(app, data):
    """The app's own icon as a picture of 256 px. Without one the entry shows a general icon."""
    if not data:
        return ""
    ICONS.mkdir(parents=True, exist_ok=True)
    to = ICONS / f"{app}.png"
    return str(to) if draw(data, to) else ""


def draw(data, to):
    if not shutil.which("magick"):
        return False
    with tempfile.NamedTemporaryFile(suffix=".png" if data[:4] == b"\x89PNG" else ".ico") as f:
        f.write(data)
        f.flush()
        done = subprocess.run(["magick", f.name + "[0]", "-background", "none", "-filter", "Lanczos", "-resize", "256x256", "-gravity", "center", "-extent", "256x256", f"PNG32:{to}"], capture_output=True)
    return done.returncode == 0 and Path(to).exists()


# ---- starting ----------------------------------------------------------------------------------------------------------------
def become(kind, name, command, env, log, fresh=False):
    """This process becomes a small shell that waits for the app, because only when it ends its new entries are known, or why it
    failed. Python and all of this leave the memory while the app runs. Then: dynos-app after KIND CODE SECONDS WHERE-IN-THE-LOG NAME."""
    log.parent.mkdir(parents=True, exist_ok=True)
    if fresh and log.exists() and log.stat().st_size > 1 << 20:
        log.write_bytes(b"")
    begin = log.stat().st_size if log.exists() else 0
    script = 't=$(date +%s); "$@" >>"$DYNOS_LOG" 2>&1 </dev/null; exec dynos-app after "$DYNOS_KIND" $? $(($(date +%s) - t)) "$DYNOS_FROM" "$DYNOS_NAME"'
    os.execvpe("sh", ["sh", "-c", script, f"dynos-{kind}", *command], dict(env, DYNOS_LOG=str(log), DYNOS_FROM=str(begin), DYNOS_NAME=name, DYNOS_KIND=kind))


def said(log, begin):
    """What the log got since then."""
    with contextlib.suppress(OSError), log.open("rb") as f:
        f.seek(int(begin))
        return f.read(1 << 20).decode("utf-8", "replace")
    return ""


# ---- fetching ----------------------------------------------------------------------------------------------------------------
def fetch(url, to, far=lambda part, words=None: None, sha256=None, sha512=None, length=0, what="The file"):
    """A file from the internet. What was there already when the connection broke is not fetched again, and a file that is not
    what it should be is not used."""
    to = Path(to)
    part = to.with_name(to.name + ".part")
    to.parent.mkdir(parents=True, exist_ok=True)
    if length and shutil.disk_usage(to.parent).free < length * 1.1:
        raise Problem(f"There is not enough room: {what} needs {size(length)}. Empty the Trash or remove an app, then try again.")
    for go in range(5):
        have = part.stat().st_size if part.exists() else 0
        try:
            ask = urllib.request.Request(url, headers={"User-Agent": "dynOS", **({"Range": f"bytes={have}-"} if have else {})})
            with urllib.request.urlopen(ask, timeout=60) as source, part.open("ab" if have and source.status == 206 else "wb") as f:
                have = f.tell()
                end = have + int(source.headers.get("Content-Length") or 0)
                whole = end or length
                while block := source.read(1 << 18):
                    f.write(block)
                    have += len(block)
                    far(have / whole if whole else None, f"{size(have)} of {size(whole)}" if whole else size(have))
            if have < end:                       # Python says nothing when the other side hangs up in the middle
                raise ConnectionError(f"{have} of {end} bytes came")
            break
        except urllib.error.HTTPError as e:
            if e.code == 416:                    # all of it is there
                break
            if go == 4 or e.code in (403, 404, 410):
                raise Problem(f"{what} is not at its place any more ({e.code}). Update dynOS, then try again.") from e
        except OSError as e:
            if go == 4:
                raise Problem("The connection to the internet broke off. Try again; what is there already is kept.") from e
        time.sleep(2 ** go)
    for name, right in (("sha256", sha256), ("sha512", sha512)):
        if right:
            sum_ = hashlib.new(name)
            with part.open("rb") as f:
                while block := f.read(1 << 20):
                    sum_.update(block)
            if sum_.hexdigest() != right.lower():
                part.unlink()
                raise Problem(f"{what} is not what it should be, so it was thrown away. Try again later.")
    part.replace(to)
    return to


def accent():
    with contextlib.suppress(OSError, ValueError, AttributeError):
        chosen = json.loads((STATE / "look.json").read_text()).get("accent", "")
        if re.fullmatch(r"#[0-9a-fA-F]{6}", chosen):
            return chosen
    return "#0a84ff"


# ---- the window --------------------------------------------------------------------------------------------------------------
def window(title, text, yes=None, job=None, no="Cancel", icon="application-x-executable", app="dynos-app", other=None):
    """Asks (with `yes`), then does the job and shows how far it is. True when all was done, False when the person said no,
    "other" when they took the third way, which has a quiet button of its own under the two.
    A Problem in the job is shown here, and comes back as SystemExit: it has been told."""
    if SAY_YES or not (os.environ.get("WAYLAND_DISPLAY") or os.environ.get("DISPLAY")):
        print(f"{title}\n{text}")
        if yes and not SAY_YES and (not sys.stdin.isatty() or input(f"{yes}? [y/N] ").lower() != "y"):
            return False
        if job:
            try:
                job(lambda part=None, words=None: None)
            except Problem as e:
                print(e, file=sys.stderr)
                raise SystemExit(1) from e
        return True
    import gi
    gi.require_version("Gtk", "4.0")
    gi.require_version("Adw", "1")
    from gi.repository import Adw, Gdk, GLib, Gtk, Pango
    GLib.set_prgname(app)
    Adw.init()
    paint = Gtk.CssProvider()                    # the colour of dynOS, on what a person can press
    paint.load_from_string(":root { --accent-bg-color: %s; }" % accent())
    Gtk.StyleContext.add_provider_for_display(Gdk.Display.get_default(), paint, Gtk.STYLE_PROVIDER_PRIORITY_USER)
    loop, end = GLib.MainLoop(), {"done": False, "problem": None, "stop": False}
    win = Adw.Window(title="", default_width=440, resizable=False)
    column = Gtk.Box(orientation=Gtk.Orientation.VERTICAL, spacing=12, margin_start=28, margin_end=28, margin_bottom=24)
    face = Gtk.Image(pixel_size=72)
    face.set_from_file(icon) if icon.startswith("/") else face.set_from_icon_name(icon)
    head = Gtk.Label(label=title, wrap=True, justify=Gtk.Justification.CENTER, css_classes=["title-3"])
    words = Gtk.Label(label=text, wrap=True, wrap_mode=Pango.WrapMode.WORD_CHAR, justify=Gtk.Justification.CENTER, selectable=False)
    bar = Gtk.ProgressBar(visible=False, margin_top=4)
    small = Gtk.Label(visible=False, css_classes=["dim-label", "caption", "numeric"])
    row = Gtk.Box(spacing=10, homogeneous=True, margin_top=8)
    refuse, agree = Gtk.Button(label=no), Gtk.Button(label=yes or "", css_classes=["suggested-action"])
    for w in (face, head, words, bar, small, row):
        column.append(w)
    row.append(refuse)
    if yes:
        row.append(agree)
        win.set_default_widget(agree)
    if other:
        third = Gtk.Button(label=other, css_classes=["flat"])
        third.connect("clicked", lambda *_: (end.update(done="other"), loop.quit()))
        column.append(third)
    view = Adw.ToolbarView(content=column)
    view.add_top_bar(Adw.HeaderBar(show_title=False))
    win.set_content(view)

    def far(part=None, note=None):
        if end["stop"]:
            raise InterruptedError
        GLib.idle_add(lambda: (bar.set_fraction(min(1, part)) if part is not None else bar.pulse(), small.set_label(note or ""), False)[-1])

    def work():
        try:
            job(far)
            end["done"] = True
        except InterruptedError:
            pass
        except Problem as e:
            end["problem"] = str(e)
        except Exception as e:                  # a mistake of ours: say that, and keep the rest for the log
            import traceback
            traceback.print_exc()
            end["problem"] = f"Something in dynOS went wrong ({type(e).__name__}). What happened is in {STATE}/apps.log."
        GLib.idle_add(over)

    def over():
        if not end["problem"]:
            return loop.quit()
        head.set_label("That did not work")
        words.set_label(end["problem"])
        for w in (bar, small, agree):
            w.set_visible(False)
        refuse.set_label("OK")
        refuse.set_sensitive(True)
        win.set_default_widget(refuse)
        refuse.grab_focus()
        return False

    def begin(*_):
        if not job:
            end["done"] = True
            return loop.quit()
        agree.set_visible(False)
        bar.set_visible(True)
        small.set_visible(True)
        threading.Thread(target=work, daemon=True).start()

    def stop(*_):
        end["stop"] = True
        if not bar.get_visible() or end["problem"]:
            loop.quit()
        refuse.set_sensitive(False)
        return bar.get_visible() and not end["problem"]
    agree.connect("clicked", begin)
    refuse.connect("clicked", stop)
    win.connect("close-request", stop)
    keys = Gtk.EventControllerKey()
    keys.connect("key-pressed", lambda _c, key, *_: key == Gdk.KEY_Escape and (stop(), True)[1])
    win.add_controller(keys)
    if not yes and job:
        begin()
    win.present()
    loop.run()
    win.destroy()
    while GLib.MainContext.default().iteration(False):
        pass
    if end["problem"]:
        raise SystemExit(1)
    return end["done"]


def tell(title, text, icon="dialog-warning", app="dynos-app"):
    window(title, text, no="OK", icon=icon, app=app)


def notify(title, text, icon="dynos-settings"):
    subprocess.run(["notify-send", "-a", "dynOS", "-i", icon, line(title), line(text)], capture_output=True)
