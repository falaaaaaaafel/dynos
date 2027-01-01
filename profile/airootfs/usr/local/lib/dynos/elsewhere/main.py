"""Apps made for other systems, as simply as our own.

  dynos-app open FILE…          what a double click does: .exe .msi .lnk, .apk .apks .xapk, .dmg .pkg .app
  dynos-app run ID [FILE…]      starts an app that has its place in the launcher
  dynos-app remove ID           takes it away, after a question
  dynos-app list                the apps, with their ids
  dynos-app status [KIND]       what is set up, how much room it takes, and whether it runs (KIND: windows, android, mac)
  dynos-app show KIND           a window: sets a kind up before it is needed, or says what is there and takes it all away
  dynos-app try KIND            whether apps of a kind can run here; 0 is yes
  dynos-app stop [KIND]         quits all of its apps and what they need
  dynos-app in-macos FILE       hands a Mac app to the macOS on this disk and restarts into it, after a question
  dynos-app in-vm [FILE]        macOS in a virtual machine, for what cannot run natively

With --json the answer is one line for programs. --yes answers every question of dynOS with yes, and shows no window."""
import importlib
import json
import os
import sys
import traceback
from pathlib import Path

sys.path.insert(0, os.path.dirname(os.path.realpath(__file__)))
import desk  # noqa: E402

KINDS = {"windows": (".exe", ".msi", ".lnk", ".bat", ".cmd"), "android": (".apk", ".apks", ".apkm", ".xapk"), "mac": (".dmg", ".pkg", ".app", ".mpkg")}
module = importlib.import_module


def kind_of(path):
    name = path.name.lower()
    for kind, ends in KINDS.items():
        if name.endswith(ends):
            return kind
    with path.open("rb") as f:                   # a file without its ending
        head = f.read(4)
    if head[:2] == b"MZ":
        return "windows"
    if head in (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"xar!"):
        return "mac"
    raise desk.Problem(f"“{path.name}” is not an app for Windows, Android or macOS.")


def open_one(path, more=()):
    path = Path(path).absolute()
    if not path.exists():
        raise desk.Problem(f"“{path.name}” is not there any more.")
    part = module(kind_of(path))
    what = part.open_file(path, more)
    if what:
        part.start(*what, path.stem)


def show(data, as_json, words):
    print(json.dumps(data) if as_json else words(data))


def main(argv):
    as_json, desk.SAY_YES = "--json" in argv, "--yes" in argv
    argv = [a for a in argv if a not in ("--json", "--yes")]
    do, rest = (argv or [""])[0], argv[1:]
    if "/" in do and Path(do).is_file():         # from the kernel, which knows .exe files (etc/binfmt.d/wine.conf)
        open_one(do, rest)
    elif do == "open" and rest:
        for path in rest[:-1]:                   # each in a process of its own: the last one takes this one
            if os.fork() == 0:
                rest = [path]
                break
        open_one(rest[-1])
    elif do == "run" and rest:
        entry = desk.entries().get(rest[0])
        if not entry:
            raise desk.Problem("This app is not installed any more.")
        part = module(entry["kind"])
        what = part.run(rest[0], [f for f in rest[1:] if f])
        if what:
            part.start(*what, entry["name"])
    elif do in ("after", "late") and rest:       # what the shells call that wait for an app
        getattr(module(rest[0]), do)(*rest[1:])
    elif do == "new":                            # the Start menu of the Windows apps has changed
        module("windows").new()
    elif do == "remove" and rest:
        entry = desk.entries().get(rest[0])
        if not entry:
            return
        part, done = module(entry["kind"]), {}
        words = part.remove_words(entry) if hasattr(part, "remove_words") else "It leaves dynOS. Your own files stay."
        desk.window(f"Remove “{entry['name']}”?", words, "Remove", lambda far: (far(None, "Removing"), done.update(how=part.remove(rest[0], far))), icon=entry["icon"] or part.HANDLER, app=part.HANDLER)
        show(done, as_json, lambda d: d.get("how", "kept"))
    elif do == "icon" and len(rest) == 2:        # for Vault: the picture of an app that is only a file
        data = module(kind_of(Path(rest[0]))).icon_of(Path(rest[0]))
        return 0 if data and desk.draw(data, rest[1]) else 1
    elif do == "list":
        apps = [{"id": k, **v} for k, v in desk.entries().items() if not v["hidden"]]
        show(apps, as_json, lambda all_: "\n".join(f"{a['kind']:8} {a['id']:44} {a['name']}" for a in all_))
    elif do == "status":
        kinds = [k for k in KINDS if not rest or k in rest]
        show({k: module(k).status() for k in kinds}, as_json, lambda d: "\n".join(
            f"{module(k).NAME:8} {'ready' if s['ready'] else 'not set up' + (', ' + desk.size(s['download']) + ' to download' if s['download'] else '')}: {s['engine']}, {s['apps']} apps, {desk.size(s['disk'])}{', running' if s['running'] else ''}" for k, s in d.items()))
    elif do == "show" and rest and rest[0] in KINDS:
        part = module(rest[0])
        if not part.ready():
            return 0 if part.set_up_first(part.NAME + " apps") else 1
        now = part.status()
        if desk.window(f"{part.NAME} apps are ready", f"{now['apps'] or 'No'} app{'s' * (now['apps'] != 1)}, {desk.size(now['disk'])} on the disk. Open one by a double click on its file, or from Horizon.",
                       "Remove All…", no="OK", icon=part.HANDLER, app=part.HANDLER) and not desk.SAY_YES:
            desk.window(f"Remove all {part.NAME} apps?", "The apps and everything they keep for themselves are deleted for good. Files that you saved in your own folders stay.",
                        "Remove All", lambda far: part.clear(), icon=part.HANDLER, app=part.HANDLER)
    elif do == "try" and rest and rest[0] in KINDS:
        good, words = module(rest[0]).attempt()
        show({"works": good, "words": words}, as_json, lambda d: d["words"] if good else "It does not work.")
        return 0 if good else 1
    elif do == "in-macos" and rest:
        module("restart").open_in_macos(rest[0])
    elif do == "in-vm":
        what = module("vm").open_vm(*rest[:1])
        if what:
            os.chdir(what[1])
            os.execv(what[0][0], what[0])
    elif do == "stop":
        for kind in rest or KINDS:
            module(kind).stop()
    else:
        print(__doc__.strip())
        return 0 if do in ("", "help", "--help", "-h") else 2


try:
    sys.exit(main(sys.argv[1:]))
except Exception as e:                           # what nobody thought of is said as well: silence looks like an app that will not open
    if not isinstance(e, desk.Problem):
        traceback.print_exc()
        e = f"dynOS made a mistake while it opened this: {e}."
    if sys.argv[1:2] in (["open"], ["run"], ["show"], ["in-macos"], ["in-vm"]) and not desk.SAY_YES:
        what = sys.argv[2].lower() if len(sys.argv) > 2 else ""
        app = next((f"dynos-{k}" for k, ends in KINDS.items() if k in what.split("-") or what == k or what.endswith(ends)), "dynos-mac" if sys.argv[1].startswith("in-") else "dynos-windows")
        desk.tell("That cannot be opened", str(e), app=app)
    else:
        print(e, file=sys.stderr)
    sys.exit(1)
