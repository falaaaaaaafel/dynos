"""Apps made for other systems, as simply as our own.

  dynos-app open FILE…          what a double click does: .exe .msi .lnk, .apk .apks .xapk, .dmg .pkg .app
  dynos-app run ID [FILE…]      starts an app that has its place in the launcher
  dynos-app remove ID           takes it away, after a question
  dynos-app list                the apps, with their ids
  dynos-app status [KIND]       what is set up, how much room it takes, and whether it runs (KIND: windows, android, mac)
  dynos-app setup KIND          gets a kind ready before it is needed
  dynos-app stop [KIND]         quits all of its apps and what they need
  dynos-app clear KIND          takes away a kind with all of its apps and their data, after a question

With --json the answer is one line for programs. --yes answers every question of dynOS with yes, and shows no window."""
import importlib
import json
import os
import sys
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
    elif do == "after" and rest:
        module(rest[0]).after(*rest[1:])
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
    elif do == "setup" and rest and rest[0] in KINDS:
        module(rest[0]).set_up_first(module(rest[0]).NAME + " apps")
    elif do == "stop":
        for kind in rest or KINDS:
            module(kind).stop()
    elif do == "clear" and rest and rest[0] in KINDS:
        part = module(rest[0])
        desk.window(f"Remove all {part.NAME} apps?", f"The apps and everything they keep for themselves are deleted for good: {desk.size(part.status()['disk'])}. Files that you saved in your own folders stay.",
                    "Remove All", lambda far: part.clear(), icon=part.HANDLER, app=part.HANDLER)
    else:
        print(__doc__.strip())
        return 0 if do in ("", "help", "--help", "-h") else 2


try:
    sys.exit(main(sys.argv[1:]))
except desk.Problem as e:
    if sys.argv[1:2] in (["open"], ["run"]) and not desk.SAY_YES:
        desk.tell("That cannot be opened", str(e))
    else:
        print(e, file=sys.stderr)
    sys.exit(1)
