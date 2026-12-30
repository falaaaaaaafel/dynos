#!/usr/bin/env python3
"""Gives made-up apps the names of apps.conf in a folder of its own.   usage: name_apps_test.py"""
import gettext, importlib.machinery, re, shutil, subprocess, sys, tempfile, types
import xml.dom.minidom
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1] / "profile/airootfs"; failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

lines = [l.split("=", 1) for l in (ROOT / "usr/share/dynos/apps.conf").read_text().splitlines() if l.strip() and l[0] != "#"]
apps = {a.strip(): [p.strip() for p in v.split("|")] for a, v in lines}
ours = {l[5:] for f in (ROOT / "usr/share/applications").glob("*dynos*.desktop") for l in f.read_text().splitlines() if l.startswith(("Icon=dynos-", "Icon=org.dynos."))}
pictures = ROOT / "usr/share/icons/hicolor/scalable/apps"
wanted = {v[2] for v in apps.values() if len(v) > 2} | ours; there = {p.stem for p in pictures.glob("*dynos*.svg")}
ok("every named app has its picture", wanted <= there, sorted(wanted - there))
ok("no picture is left over", there <= wanted, sorted(there - wanted))
ok("no two pictures are the same", len({p.read_bytes() for p in pictures.glob("*.svg")}) == len(there))
for p in pictures.glob("*.svg"): xml.dom.minidom.parse(str(p))

with tempfile.TemporaryDirectory() as d:
    box = Path(d); source, ours = box / "usr/share/applications", box / "usr/local/share/applications"
    for part in ("usr/share/dynos", "usr/share/icons"): shutil.copytree(ROOT / part, box / part, ignore=shutil.ignore_patterns("shell", "wallpapers*"))
    source.mkdir(parents=True)
    own = lambda app: app if "Lolly" in app else "old"
    for app in apps: (source / f"{app}.desktop").write_text(f"[Desktop Entry]\nName=Old {app}\nName[de]=Alt\nIcon={own(app)}\nExec=run %U\nKeywords=one;\n[Desktop Action new]\nName=New Window\nExec=run --new\n")
    # An app with German texts, and one that brings English ones of its own
    words = box / "usr/share/locale"; names = importlib.machinery.SourceFileLoader("names", str(ROOT / "usr/local/lib/dynos/name-apps")); kit = types.ModuleType("names")
    exec(compile(names.get_source("names").rsplit("\nmain()", 1)[0], "name-apps", "exec"), kit.__dict__)
    said = {"iotas": ["Iotas", "Welcome to Iotas", "Open {0} in Iotas", "title\x04Iotas", "https://iotas.example/Iotas", "Note"], "gnome-maps": ["Maps", "About Maps", "Maps are drawn by many", "Heatmaps"], "shotwell": ["Shotwell"]}
    for domain, all_ in said.items():
        for lang in ["de"] + ["en_US"] * (domain == "shotwell"): f = words / lang / "LC_MESSAGES" / f"{domain}.mo"; f.parent.mkdir(parents=True, exist_ok=True); f.write_bytes(kit.catalogue({"": "", **{t: "x" for t in all_}}))
    for app, old in (("org.gnome.World.Iotas", "Iotas"), ("org.gnome.Maps", "Maps")): f = source / f"{app}.desktop"; f.write_text(f.read_text().replace(f"Name=Old {app}", f"Name={old}"))
    f = source / "org.gnome.Resources.desktop"; f.write_text(f.read_text().replace("Exec=", "DBusActivatable=true\nExec=", 1))
    def english(domain, text):
        with open(words / "en_US.UTF-8/LC_MESSAGES" / f"{domain}.mo", "rb") as f: return gettext.GNUTranslations(f)._catalog.get(text, text)
    run = lambda: subprocess.run([sys.executable, str(ROOT / "usr/local/lib/dynos/name-apps"), d], check=True)
    run(); bad = []
    for app, value in apps.items():
        text = (ours / f"{app}.desktop").read_text(); main = text.split("[Desktop Action")[0]
        if value == ["hidden"]: good = "NoDisplay=true" in main
        else: good = all(re.search(f"^{k}={re.escape(v)}$", main, re.M) for k, v in zip(("Name", "GenericName", "Icon"), value)) and "Name[de]" not in main and (f"Old {app}" in main or value[0] in ("Quark", "Meridian")) and all(w in main for w in value[3:4])
        if not good or "Name=New Window" not in text or f"\nExec={value[5] + ' ' if len(value) > 5 else ''}run %U\n" not in main: bad.append(app)
    ok("each app has its name, its picture and its old name to search for", not bad, bad)
    ok("it calls itself by its new name", [english("iotas", t) for t in said["iotas"]] == ["Quark", "Welcome to Quark", "Open {0} in Quark", "Quark", "https://iotas.example/Iotas", "Note"], [english("iotas", t) for t in said["iotas"]])
    ok("a name that is an ordinary word stays a word", [english("gnome-maps", t) for t in said["gnome-maps"]] == ["Meridian", "About Meridian", "Maps are drawn by many", "Heatmaps"])
    theirs = words / "en_US/LC_MESSAGES/shotwell.mo"; ok("English texts that came with an app stay", theirs.is_file() and not list(theirs.parent.glob("iotas*")))
    text = (ours / "org.gnome.Resources.desktop").read_text(); ok("Entropy is started with our names last, and not by D-Bus", re.search(r"^Exec=env XDG_DATA_DIRS=\S*:/usr/local/share \S", text, re.M) and "DBusActivatable" not in text, text)
    titles = (box / "usr/local/share/dynos/names").read_text().splitlines(); ok("titles of windows get the names too", "iotas\tIotas\tQuark" in titles and "maps\tMaps\tMeridian" in titles and all(l.count("\t") == 2 for l in titles), titles)
    shown = box / "usr/local/share/icons/hicolor/scalable/apps"; link = shown / "org.gnome.Lollypop.svg"
    ok("an app that shows its own picture shows ours", link.is_symlink() and str(link.readlink()) == "/usr/share/icons/hicolor/scalable/apps/dynos-resonance.svg", sorted(p.name for p in shown.iterdir()))
    (shown / "mine.svg").write_text("<svg/>"); (shown / "gone.svg").symlink_to("/usr/share/icons/hicolor/scalable/apps/dynos-gone.svg")
    before = {p.name: p.read_text() for p in ours.iterdir()}; run()
    ok("pictures for what is gone go, others stay", (shown / "mine.svg").exists() and not (shown / "gone.svg").is_symlink() and link.is_symlink())
    ok("a second time changes nothing", before == {p.name: p.read_text() for p in ours.iterdir()})
    (source / "mpv.desktop").unlink(); (ours / "mine.desktop").write_text("[Desktop Entry]\nName=Mine\n"); run()
    ok("an app that is gone goes, what the user made stays", not (ours / "mpv.desktop").exists() and (ours / "mine.desktop").exists())
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
