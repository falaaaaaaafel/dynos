#!/usr/bin/env python3
"""Opens each app, does one real thing in it, closes it, looks for what it kept and for what still runs.   apps_test.py FOLDER APP..."""
import datetime, glob, json, os, re, shutil, sqlite3, subprocess, sys, time
from pathlib import Path
sys.path[:0] = [str(Path(__file__).parent), str(Path(__file__).resolve().parents[1] / "bars")]
from ui import *
import measure

OUT, HOME = Path(sys.argv[1]), Path.home(); failed = 0; now = ""
# Belongs to every desktop (portals, accessibility, sound, passwords, volumes), not to the app
OLD = {"nova": "Bazaar", "entropy": "Resources", "mass": "Disks", "pendulum": "Clocks", "spectra": "Shotwell", "resonance": "Lollypop", "quark": "Iotas", "meridian": "Maps", "tachyon": "Pika Backup", "lattice": "Fonts"}
COMMON = re.compile(r"mouse\.py|xdg-|at-spi|dbus-|gvfs|gvfsd|udisks2-volume|keyring|<defunct>|pipewire|wireplumber|sway|dconf|fusermount|Xwayland|glycin|bwrap|p11-kit|python3 -W|\bps\b|wtype|grim")


def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", f"{now}: {what}", "" if good else str(seen)[:600], flush=True); return good
def info(*words): print("INFO  ", f"{now}:", *words, flush=True)
def running(): return {line.split(None, 1)[1] for line in sh("ps", "-u", str(os.getuid()), "-o", "rss=,args=").splitlines() if len(line.split(None, 1)) == 2 and not COMMON.search(line)}


class App:
    def __init__(self, *words, wait=None, seconds=30, settle=2, env=None):
        self.before = running(); self.log = open(OUT / f"{now}.log", "a")
        self.run = subprocess.Popen(words, stdout=self.log, stderr=self.log, env={**os.environ, **(env or {})})
        end = time.time() + seconds
        while not windows() and time.time() < end: time.sleep(0.2)
        if wait: find(wait, seconds=seconds)
        time.sleep(settle)

    def memory(self): return sum(int(line.split()[0]) for line in sh("ps", "-u", str(os.getuid()), "-o", "rss=,args=").splitlines() if line.split(None, 1)[1] not in self.before and not COMMON.search(line)) // 1024

    def close(self, seconds=8, leaves=None):
        info(f"{self.memory()} MB while it is open")
        for _ in range(4):
            if not windows(): break
            sway('[title=".*"]', "kill"); time.sleep(1.2)
        end = time.time() + seconds; left = running() - self.before
        while left and time.time() < end: time.sleep(1); left = running() - self.before
        if leaves is None: ok("nothing runs after it was closed", not left, left)
        else: info("after it was closed:", left or "nothing")
        self.end(); return left

    def end(self):
        for line in sh("ps", "-u", str(os.getuid()), "-o", "pid=,args=").splitlines():
            pid, args = line.strip().split(None, 1)
            if args not in self.before and not COMMON.search(line): subprocess.run(["kill", pid], stderr=subprocess.DEVNULL)
        time.sleep(1)


def shot(what="", window=None):
    """The window alone, at the scale of the Mac's screen, and what a screen reader finds in it."""
    f = OUT / f"{now}{'-' + what if what else ''}.png"; w = window or next((w for w in windows() if w["focused"]), (windows() or [None])[-1])
    sway("seat", "seat0", "cursor", "set", "4", "796"); time.sleep(0.4)
    if w: r = w["rect"]; subprocess.run(["grim", "-g", f'{r["x"]},{r["y"]} {r["width"]}x{r["height"]}', str(f)])
    else: subprocess.run(["grim", str(f)])
    subprocess.run(["grim", str(f.with_suffix(".screen.png"))]); f.with_suffix(".tree").write_text(tree())
    return f


def lights(many=3, name="lights"):
    f = shot(name); r = subprocess.run([sys.executable, str(Path(measure.__file__)), now, str(f), "2", "0", str(many)], capture_output=True, text=True); print(r.stdout.strip(), flush=True)
    global failed; failed += r.returncode; f.with_suffix(".screen.png").unlink(missing_ok=True); f.with_suffix(".tree").unlink(missing_ok=True)


def dark(on=True):
    g = lambda *w: sh("gsettings", "set", "org.gnome.desktop.interface", *w)
    g("color-scheme", "prefer-dark" if on else "default"); g("gtk-theme", "dynOS-dark" if on else "dynOS"); time.sleep(2)


def reads(f):
    """No Ctrl on the screen, and the app says the name that dynOS gives it."""
    said = f.with_suffix(".tree").read_text(); seen = re.findall(r".*(?:Ctrl|Control\+|CTRL).*", said); ok(f"no Ctrl in {f.stem}", not seen, seen)
    seen = re.findall(rf".*(?:\b{OLD[now]}\b).*" if now in ("nova", "spectra", "resonance", "quark", "tachyon") else rf".*'{OLD[now]}'.*", said) if now in OLD else []; titles = [x for x in seen if x.lstrip().startswith("frame:") or now == "nova"]; seen = [x for x in seen if x not in titles]; ok(f"its own name in {f.stem}", not seen, seen)
    if titles: info("still says in its title, or as a row of the store:", titles[0].strip())


def keys(*also):
    """The window that lists the shortcuts of an app, where it has one."""
    many = len(tree().splitlines()); key("-M", "ctrl", "-k", "question", "-m", "ctrl"); time.sleep(1.5)
    if len(tree().splitlines()) > many + 5: reads(shot("keys")); key("-k", "Escape"); time.sleep(0.8)
    else: info("no list of shortcuts")


def both(what=""):
    reads(shot(what)); dark(); shot((what + "-" if what else "") + "dark"); dark(False)


def until(test, seconds=20):
    end = time.time() + seconds
    while time.time() < end:
        try:
            r = test()
            if r: return r
        except Exception: pass
        time.sleep(0.5)
    return None


# ----------------------------------------------------------------------------------------------------------------------
def nova():
    ok("Flathub is there, without a question", "flathub" in sh("flatpak", "remotes", "--system", "--columns=name"), sh("flatpak", "remotes"))
    a = App("bazaar-daemon", wait="Trending|Popular|Browse", seconds=90, settle=10)
    ok("nobody is asked to set it up", not find("Set Up Flathub", seconds=1)); lights(); both(); keys()
    left = a.close(seconds=90, leaves=True); info("processes left:", left)
    app = "org.gnome.Calculator"
    a = App("bazaar-daemon", f"appstream:{app}", wait="Install", seconds=60, settle=6); shot("app")
    press("^Install .* from", "button"); time.sleep(3); shot("asks"); press("^(Install|Confirm|Continue)$", "button", seconds=3)
    there = until(lambda: app in sh("flatpak", "list", "--app", "--columns=application"), 420); shot("installed")
    ok("an app from the store is installed", there, sh("flatpak", "list"))
    ok("and is in the list of apps", Path(f"/var/lib/flatpak/exports/share/applications/{app}.desktop").exists()); a.close(seconds=60, leaves=True)
    if there: b = App("flatpak", "run", app, seconds=40, settle=4); shot("runs"); ok("and opens", windows()); info("the lights of an app from the store:"); lights(name="store-lights"); b.end()


def entropy():
    victim = subprocess.Popen([shutil.copy("/usr/bin/sleep", "/tmp/newtons-apple"), "900"]); time.sleep(0.5); info("the program to end runs:", victim.poll() is None)
    a = App("gio", "launch", "/usr/local/share/applications/org.gnome.Resources.desktop", wait="Processor", settle=4); lights(); both(); keys()
    go("^Processes$", "^Process$", "label"); time.sleep(1); shot("list"); press("Toggle search field"); time.sleep(0.5); write("newtons"); time.sleep(3); shot("search")
    click("newtons-apple"); time.sleep(1); shot("chosen"); (OUT / "entropy-chosen.txt").write_text(tree()); press("End Process", "button"); time.sleep(1.5); shot("asks"); press("End Process", "button", seconds=3, within="alert")
    ok("a program is ended from it", until(lambda: victim.poll() is not None, 10)); shot("ended"); a.close()


def mass():
    stick, mac = Path("/tmp/stick").read_text().strip(), Path("/tmp/mac").read_text().strip()
    call = lambda dev, method, *w: subprocess.run(["gdbus", "call", "--system", "--dest", "org.freedesktop.UDisks2", "--object-path", "/org/freedesktop/UDisks2/block_devices/" + dev[5:], "--method", method, *w], capture_output=True, text=True)
    kind = lambda dev: sh("lsblk", "-no", "FSTYPE", dev)
    info("disks:", sh("lsblk", "-o", "NAME,PARTTYPE,FSTYPE,SIZE", stick, mac).replace("\n", " | "))
    for what, dev, method, words in (("formatting the partition of macOS", mac + "p2", "org.freedesktop.UDisks2.Block.Format", ("ext4", "{}")),
                                     ("formatting the partition beside it", mac + "p1", "org.freedesktop.UDisks2.Block.Format", ("vfat", "{}")),
                                     ("a new partition table over macOS", mac, "org.freedesktop.UDisks2.Block.Format", ("gpt", "{}")),
                                     ("deleting the partition of macOS", mac + "p2", "org.freedesktop.UDisks2.Partition.Delete", ("{}",)),
                                     ("writing an image over macOS", mac + "p2", "org.freedesktop.UDisks2.Block.OpenForRestore", ("{}",))):
        r = call(dev, method, *words); ok(what + " is refused", r.returncode and "NotAuthorized" in r.stderr, r.stdout + r.stderr)
    ok("macOS is untouched", "7c3457ef" in sh("lsblk", "-no", "PARTTYPE", mac + "p2"))
    a = App("gnome-disks", "--block-device", mac + "p2", wait="Partition|Volumes", settle=4); shot("macos"); a.end()
    a = App("gnome-disks", "--block-device", stick, "--format-device", settle=4); shot("format"); click("Volume Name", "text"); write("Newton"); press("all systems and devices", "radio button"); press("^Next$", "button"); time.sleep(1.5); shot("sure"); press("^Format$", "button"); time.sleep(6); shot("formatted")
    ok("a stick is formatted", "vfat" in sh("lsblk", "-no", "FSTYPE,LABEL", stick) and "NEWTON" in sh("lsblk", "-no", "FSTYPE,LABEL", stick).upper(), sh("lsblk", "-no", "FSTYPE,LABEL", stick))
    a.end(); a = App("gnome-disks", "--block-device", stick, settle=4); lights(); both(); a.close()


def pendulum():
    a = App("gnome-clocks", wait="World"); press("^Alarms$", "page tab"); lights(); press("Add Alarm"); time.sleep(1); shot("new")
    bare = [t for t, _ in everything() if role(t) == "button" and not name(t) and state(t, "SHOWING") and "click" in actions(t)]; Atspi.Action.do_action(bare[-1], actions(bare[-1]).index("click")); time.sleep(1.5); both(); keys()
    kept = sh("gsettings", "get", "org.gnome.clocks", "alarms"); ok("an alarm is set", "ring_time" in kept, kept); left = a.close(seconds=45, leaves=True)
    a = App("gnome-clocks", wait="World"); press("^Alarms$", "page tab"); shot("again"); ok("and is there again", sh("gsettings", "get", "org.gnome.clocks", "alarms") == kept); a.end()
    # What the timer of dynOS does (usr/local/lib/dynos/alarms): it opens the closed app when the alarm is due.
    at = datetime.datetime.now().astimezone().replace(microsecond=0) + datetime.timedelta(seconds=3)
    sh("gsettings", "set", "org.gnome.clocks", "alarms", f"[{{'name': <'Tea'>, 'id': <'newton'>, 'hour': <{at.hour}>, 'minute': <{at.minute}>, 'ring_time': <'{at.isoformat()}'>, 'days': <@ai []>, 'snooze_minutes': <10>, 'ring_minutes': <5>}}]")
    time.sleep(4); a = App("gapplication", "launch", "org.gnome.clocks", settle=3); ok("an alarm that is due rings when the app is opened", find("Snooze", seconds=5)); shot("rings"); press("^Stop$"); a.end(); sh("gsettings", "reset", "org.gnome.clocks", "alarms")
    a = App("gnome-clocks", wait="World"); press("^Timer$", "page tab"); time.sleep(1); (OUT / "pendulum-timer.txt").write_text(tree()); press("^1 ?m|^Start|minute", "button", seconds=3); time.sleep(1); shot("timer"); left = a.close(seconds=6, leaves=True); info("a countdown goes on after the window was closed:", bool(left))


def epoch():
    d = HOME / "mail"; d.mkdir(exist_ok=True); (d / "user.js").write_text('user_pref("app.use_without_mail_account", true); user_pref("mailnews.start_page.enabled", false); user_pref("accessibility.force_disabled", -1); user_pref("datareporting.policy.dataSubmissionEnabled", false);')
    line = next(l[5:] for l in Path("/usr/share/applications/dynos-calendar.desktop").read_text().splitlines() if l.startswith("Exec=")).split()
    a = App(*line, "--profile", str(d), seconds=40, settle=14); lights(); both()
    ok("it opens at the calendar", find("New Event", seconds=8)); ok("without a yellow bar", not find("calendars are currently disabled", seconds=1)); press("New Event", "button"); time.sleep(5); shot("event"); write("Lunch with Newton"); time.sleep(1); shot("written")
    press("Save and Close|^Save$", "button") or key("-M", "ctrl", "-k", "l", "-m", "ctrl"); time.sleep(3); shot("saved")
    rows = lambda: sqlite3.connect(f"file:{glob.glob(str(d / 'calendar-data/local.sqlite'))[0]}?mode=ro", uri=True).execute("select title from cal_events").fetchall()
    a.close(seconds=15); ok("an event is kept", until(lambda: "Newton" in str(rows()), 8), glob.glob(str(d / "calendar-data/*")))
    a = App(*line, "--profile", str(d), seconds=40, settle=14); shot("again"); ok("and is shown again", find("Lunch with Newton", seconds=8)); a.end()


def spectra():
    for f in sorted(Path("/usr/share/backgrounds/dynos").glob("*.jpg"))[:12]: shutil.copy(f, HOME / "Pictures")
    subprocess.run(["heif-enc", "-q", "80", "/usr/share/backgrounds/dynos/mist-sea.jpg", "-o", str(HOME / "Pictures/iPhone.heic")], stdout=subprocess.DEVNULL); made = len(list((HOME / "Pictures").iterdir())); info("pictures:", made, sh("gio", "info", "-a", "standard::content-type", str(HOME / "Pictures/iPhone.heic"))[-60:])
    a = App("shotwell", wait="Welcome", settle=3); shot("welcome"); press("Import photos", "check box"); press("Don.t show", "check box"); press("^OK$", "button"); time.sleep(12); shot("import")
    press("^OK$", "button", seconds=3); time.sleep(1); click("^Photos$", "label"); time.sleep(2); both()
    db = f"file:{HOME}/.local/share/shotwell/data/photo.db?mode=ro&immutable=1"; count = lambda: sqlite3.connect(db, uri=True).execute("select count(*) from PhotoTable").fetchone()[0]
    a.close(); ok("photos are taken into the library", count() == made, count()); a = App("shotwell", settle=6); shot("again"); info("texts:", [name(t) for t, _ in everything() if role(t) == "label"][:30]); a.close()


def resonance():
    i = 0
    for artist, titles in (("Ohm", ("Series", "Parallel")), ("Hertz", ("Beats", "Standing Wave")), ("Doppler", ("Coming", "Going"))):
        for title in titles:
            i += 1; f = HOME / f"Music/{i}.flac"
            subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi", "-i", f"sine=frequency={110 * i}:duration=40", "-i", f"/usr/share/backgrounds/dynos/{('hills-dawn', 'mist-sea', 'folds-sand')[(i - 1) // 2]}.jpg", "-map", "0", "-map", "1", "-vf", "crop=ih:ih,scale=600:600", "-disposition:v", "attached_pic",
                            "-metadata", f"artist={artist}", "-metadata", f"album={artist} One", "-metadata", f"title={title}", "-metadata", f"track={i}", str(f)])
    subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-f", "lavfi", "-i", "sine=frequency=440:duration=40", "-c:a", "aac", "-metadata", "artist=Kelvin", "-metadata", "album=Kelvin One", "-metadata", "title=Absolute", str(HOME / "Music/7.m4a")])      # as from a Mac
    sh("pactl", "load-module", "module-null-sink", "sink_name=test")
    info("songs:", sh("bash", "-c", "ls -la ~/Music; gio info -a standard::content-type ~/Music/1.flac | tail -1; gst-inspect-1.0 flacdec | head -3; xdg-user-dir MUSIC").replace("\n", " | "))
    a = App("lollypop", settle=14); lights(); both()
    for f in (HOME / ".local/share/lollypop").glob("*.db"):
        b = sqlite3.connect(f"file:{f}?mode=ro", uri=True); info(f.name, {t: b.execute(f"select count(*) from {t}").fetchone()[0] for t, in b.execute("select name from sqlite_master where type='table'").fetchall()})
    a.close(); a = App("lollypop", settle=8); reads(shot("again")); (OUT / "resonance-again.txt").write_text(tree())
    sh("playerctl", "play"); time.sleep(3); info("after Play:", sh("playerctl", "status")); albums = find("Ohm One|Series", seconds=4); info("an album is shown:", bool(albums))
    if sh("playerctl", "status") != "Playing" and albums: point(*place(albums), times=2); time.sleep(3); shot("album"); (OUT / "resonance-album.txt").write_text(tree()); press("Play|^Series$", seconds=3); time.sleep(3)
    shot("plays")
    info("players:", sh("playerctl", "-l"), sh("playerctl", "metadata")[:400]); one = sh("playerctl", "position"); time.sleep(2); two = sh("playerctl", "position")
    ok("music plays", sh("playerctl", "status") == "Playing" and one != two, (one, two, sh("playerctl", "status"))); a.close()
    r = subprocess.run(["gst-launch-1.0", "-q", "filesrc", f"location={HOME}/Music/7.m4a", "!", "decodebin", "!", "audioconvert", "!", "fakesink"], capture_output=True, text=True); ok("a song from a Mac (AAC) is decoded", not r.returncode and not r.stderr.strip(), r.stderr)


def quark():
    a = App("iotas", wait="New Note"); lights(); shot("first"); keys(); press("^New Note$", "button"); time.sleep(1.5); write("# Gravity"); key("-k", "Return"); key("-k", "Return"); write("What goes up must come **down**."); key("-k", "Return"); key("-k", "Return"); write("* an apple"); key("-k", "Return"); write("the moon")
    time.sleep(4); both(); a.close(); a = App("iotas", wait="Gravity", settle=2); shot("again"); ok("a note is there again after a restart", find("Gravity", seconds=6)); a.close()


def meridian():
    a = App("gnome-maps", wait="Route Planner", settle=12); lights(); both(); keys(); click("", "text"); write("Jakarta"); time.sleep(6); shot("finds")
    ok("a place is found", find("Jakarta", seconds=8, need=lambda t: role(t) not in ("text", "entry"))); key("-k", "Down"); key("-k", "Return"); time.sleep(10); both("place"); a.close()


def tachyon():
    drive = Path("/tmp/drive").read_text().strip(); info("the drive:", sh("udisksctl", "mount", "-b", drive)); unit = Path("/dynos/profile/airootfs/etc/systemd/user/dynos-backup.service").read_text()
    condition = lambda: subprocess.run(["bash", "-c", re.search(r"^ExecCondition=(.*)$", unit, re.M)[1].replace("%E", str(HOME / ".config")).replace("%%", "%")]).returncode
    work = HOME / "Documents/thesis.txt"; work.write_text("An apple falls.\n"); word = "apples-fall-9.81"
    a = App("pika-backup", wait="Setup Backup"); lights(); both(); keys(); ok("nothing runs in the background without a schedule", condition())
    press("Setup Backup", "button"); time.sleep(1); shot("setup"); go("^Create New Repository$", "^Location on Disk$"); shot("where"); go("Gravity", "^Configure Repository$"); time.sleep(1); shot("folder")
    press("Continue$", "button"); time.sleep(1.5); shot("password"); press("^Use Encryption$", "switch"); time.sleep(1); press("^Use Encryption$", "button", seconds=4, within="alert"); time.sleep(1); click("^Encryption Password$"); write(word); click("^Repeat Password$"); write(word); shot("password-typed"); press("Create$", "button"); find("Back Up .?Now", seconds=40); time.sleep(2); shot("ready")
    press("Back Up .?Now", "button"); done = lambda: [f for f in HOME.rglob("history*.json") if '"Completed"' in f.read_text()] if not find("Abort", "button", seconds=0) else None
    ok("files are backed up to the drive", until(done, 60), [str(f) for f in HOME.rglob("*.json")][:9]); time.sleep(2); shot("done"); info("on the drive:", sh("du", "-sh", *map(str, Path("/run/media/tester").glob("*/*"))).replace("\n", " | "))
    work.unlink(); press("Archives$") or click("Archives$"); time.sleep(3); shot("archives"); go(", tester$", "^Browse Saved Files$")
    time.sleep(1); shot("archive"); press("Browse Saved Files", seconds=3) or click("Browse Saved Files"); saved = until(lambda: [f for m in Path("/proc/mounts").read_text().splitlines() if "borg" in m for f in Path(m.split()[1].replace("\\040", " ")).rglob("thesis.txt")], 40); shot("browse")
    ok("a deleted file is there in the backup", saved and saved[0].read_text() == "An apple falls.\n", Path("/proc/mounts").read_text()[-300:])
    if saved: shutil.copy(saved[0], work); ok("and comes back", work.read_text() == "An apple falls.\n")
    press("Schedule$") or click("Schedule$"); time.sleep(1); shot("schedule"); switch = next((t for t, _ in everything() if role(t) == "switch" and state(t, "SHOWING") and "toggle" in actions(t)), None); info("a switch:", bool(switch))
    if switch: Atspi.Action.do_action(switch, actions(switch).index("toggle"))
    time.sleep(2); shot("schedule-on"); ok("with a schedule its watcher starts", not condition(), sh("bash", "-c", "jq -c .[].schedule ~/.config/pika-backup/backup.json")); a.close(leaves=True)
    settings = HOME / ".config/pika-backup/backup.json"; info("its settings:", " ".join(settings.read_text().split())); settings.write_text(re.search(r"echo '(\[\{.*?\}\])' \| as tee", Path("/dynos/tests/qemu/essentials.sh").read_text())[1])      # those of the desktop test are good too
    w = App("pika-backup-monitor", seconds=4, settle=2); info("the watcher takes", w.memory(), "MB"); ok("and stays", w.run.poll() is None); w.end()


def lattice():
    a = App("gnome-font-viewer", wait="Search|Adwaita", settle=4); lights(); both(); keys(); a.close()
    f = next(iter(sorted(Path("/usr/share/fonts").rglob("Inter*.[to]t[fc]"))), None) or next(iter(Path("/usr/share/fonts").rglob("*.ttf"))); new = HOME / "Downloads/Apple.ttf"; new.parent.mkdir(exist_ok=True); 
    from fontTools.ttLib import TTFont
    font = TTFont(f, fontNumber=0)
    for n in font["name"].names: n.string = n.toUnicode().replace("Inter", "Newton Sans").encode(n.getEncoding(), "replace") if n.nameID in (1, 3, 4, 6, 16) else n.toUnicode().encode(n.getEncoding(), "replace")
    font.save(new)
    a = App("gio", "open", str(new), settle=4); reads(shot("font")); press("^Install$", "button"); time.sleep(2); there = list((HOME / ".local/share/fonts").rglob("*")) ; ok("a font is installed", there); shot("installed"); a.close()


def bitwarden():
    for f in sorted(Path("/usr/share").rglob("bitwarden*.[ps][nv]g"), key=lambda f: f.stat().st_size)[-1:]: shutil.copy(f, OUT / f"bitwarden-icon{f.suffix}")
    a = App("bitwarden-desktop", settle=12); both(); a.close(seconds=12)


def types():
    global now; now = "types"
    chosen = dict(line.split("=", 1) for line in Path("/etc/xdg/mimeapps.list").read_text().splitlines() if "=" in line and line[0] != "#")
    for want, given in chosen.items():
        first = next((g for g in given.strip(";").split(";") if any((Path(d) / g).exists() for d in ("/usr/share/applications", "/usr/local/share/applications"))), None)
        if first and re.search("Bazaar|gnome|Shotwell|Pika|Lollypop", first): said = sh("gio", "mime", want).splitlines()[:1]; ok(f"{want} opens in {first}", said and said[0].endswith(first), said)


for now in sys.argv[2:]:
    print("===", now, flush=True)
    try: globals()[now]()
    except Exception as e:
        import traceback; ok("the test ran", False, traceback.format_exc()[-500:]); shot("fault")
        for w in windows(): subprocess.run(["kill", str(w["pid"])])
types(); print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
