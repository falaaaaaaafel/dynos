#!/usr/bin/env python3
"""Fetches the source of one app at its pinned commit and turns it into the version of dynOS.

    prepare.py APP FOLDER            everything, ready for cargo in FOLDER/app
    prepare.py APP FOLDER --patched  only the patches: the tree that the project's own tests run on
    prepare.py APP FOLDER --finish   the texts and names, after --patched
    prepare.py APP FOLDER --marks    our icon in place of the marks that the app shows (needs rsvg-convert)
    prepare.py APP FOLDER --changed  lists the packages that the patches touch, for their own tests
    prepare.py APP FOLDER --lock     checks what the first cargo run changed in Cargo.lock
    prepare.py APP FOLDER --note     prints what the package says about where the app comes from

The apps take the shared libraries (craft-libs), the toolkit (egui) and its way to the screen (winit) from Git by commit. All get
changes here, so FOLDER holds a repository of each with one commit: the pinned tree and our patches. The pins of the app then name that commit, and
FOLDER/gitconfig tells Git to take those from FOLDER. An app may also borrow crates of another app (`borrowed`), which name the
same libraries: those get the same new pins, or there would be two of each library whose types do not fit together. The commits have a fixed author and date, so that the same source
always gives the same commit and a build can use what an earlier one compiled.
"""
import json
import os
import re
import shlex
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import words  # noqa: E402

HOME = "https://github.com/storytold/"
EGUI_TOPICS = ("frames", "last-picture", "scroll-edge", "texts")
WINIT_TOPICS = ("pointer-gone",)
LIBS_TOPICS = ("look", "key-signs", "island-menus", "no-updater", "pages", "scroll-edge", "status-bar")
# Labels of the shared library that are no sentences: path, text now, text in dynOS.
LIBS_LABELS = (
    ("crates/menu/src/shortcuts/words.rs", '"keyboardShortcuts.ctrl" = "Ctrl"', '"keyboardShortcuts.ctrl" = "⌘"'),
    ("crates/menu/src/shortcuts/words.rs", '"keyboardShortcuts.modCtrl" = "Ctrl"', '"keyboardShortcuts.modCtrl" = "⌃"'),
    ("crates/menu/src/shortcuts/words.rs", '"keyboardShortcuts.modCmd" = "Cmd"', '"keyboardShortcuts.modCmd" = "⌘"'),
)
# The same for a part that only the newer revisions have.
LIBS_LABELS_NEW = (("crates/automation/src/ui/actions/words.rs", '"actions.ctrl" = "Ctrl"', '"actions.ctrl" = "⌘"'),)
FIXED = {
    "GIT_AUTHOR_NAME": "dynOS", "GIT_AUTHOR_EMAIL": "dynos@localhost", "GIT_AUTHOR_DATE": "2026-01-01T00:00:00Z",
    "GIT_COMMITTER_NAME": "dynOS", "GIT_COMMITTER_EMAIL": "dynos@localhost", "GIT_COMMITTER_DATE": "2026-01-01T00:00:00Z",
    "GIT_CONFIG_GLOBAL": os.devnull, "GIT_CONFIG_SYSTEM": os.devnull, "GIT_TERMINAL_PROMPT": "0",
}


def conf(app):
    """The settings of an app: lines of name="value", as the shell reads them."""
    with open(os.path.join(HERE, "apps", app + ".conf"), encoding="utf-8") as file:
        parts = shlex.split(file.read(), comments=True)
    return dict(part.split("=", 1) for part in parts)


def git(folder, *arguments, give=None):
    run = subprocess.run(("git", "-c", "core.autocrlf=false", "-C", folder) + arguments, env={**os.environ, **FIXED}, input=give,
                         stdout=subprocess.PIPE, check=True)
    return run.stdout.decode().strip()


def fetch(project, commit, folder):
    """The tree of one commit, without history. Git checks that the content belongs to the commit."""
    if os.path.isdir(os.path.join(folder, ".git")) and git(folder, "rev-parse", "HEAD") == commit:
        git(folder, "reset", "-q", "--hard")
        git(folder, "clean", "-qfd")
        return
    os.makedirs(folder, exist_ok=True)
    git(folder, "init", "-q")
    git(folder, "fetch", "-q", "--depth", "1", HOME + project, commit)
    git(folder, "checkout", "-q", "--detach", "FETCH_HEAD")
    if git(folder, "rev-parse", "HEAD") != commit:
        raise SystemExit(f"{project}: not the commit that was asked for")


def patch(folder, path):
    try:
        git(folder, "apply", "--whitespace=nowarn", os.path.join(HERE, "patches", path))
    except subprocess.CalledProcessError:
        raise SystemExit(f"patches/{path} does not fit")
    print("patched", path, flush=True)


def libs_patch(app, topic):
    own = os.path.join("libs", app, topic + ".patch")
    return own if os.path.exists(os.path.join(HERE, "patches", own)) else os.path.join("libs", topic + ".patch")


def libs_topics(settings):
    """What changes in the shared libraries: the same for all seven, and what only this app needs."""
    return LIBS_TOPICS + tuple(settings.get("libs_patches", "").split())


def has_ribbon(settings):
    """Whether the app gets the icons of ribbon/: the three for the office."""
    return os.path.exists(os.path.join(HERE, "ribbon", settings["name"].lower() + ".txt"))


def add_dynos(folder):
    """What all seven share: the crate and the theme."""
    to = os.path.join(folder, "crates", "dynos")
    shutil.rmtree(to, ignore_errors=True)
    shutil.copytree(os.path.join(HERE, "dynos"), to, ignore=shutil.ignore_patterns("target", "Cargo.lock"))
    shutil.copy(os.path.join(HERE, "theme", "dynos.json"), os.path.join(folder, "crates", "theme", "themes", "artcraft.json"))


def table(name):
    """A table of ribbon/: what the app or the library calls an icon, the drawing that stands for it, and a word more where there is one."""
    found = {}
    with open(os.path.join(HERE, "ribbon", name + ".txt"), encoding="utf-8") as file:
        for line in file:
            if line.strip() and not line.startswith("#"):
                icon, *rest = line.split()
                if icon in found:
                    raise SystemExit(f"ribbon/{name}.txt: {icon} stands there twice")
                found[icon] = rest
    return found


def own_icons(app, root):
    """The icons that the source of an app has, and what its code or the library calls each."""
    def read(name):
        with open(os.path.join(root, "crates/ui-egui/src", name), encoding="utf-8") as file:
            return file.read()

    if app == "wordcraft":
        found = {stem: name for name, stem in re.findall(r'\("([^"]+)", include_bytes!\("\.\./icons/([^"]+)\.svg"\)\)', read("icons.rs"))}
        files = {name[:-4] for name in os.listdir(os.path.join(root, "crates/ui-egui/icons")) if name.endswith(".svg")} - {"painter-fill"}
        if files != set(found):
            raise SystemExit("wordcraft: its table of icons and its folder do not agree: " + " ".join(sorted(files ^ set(found))))
        return found
    if app == "deckcraft":
        block = re.search(r"^icons! \{\n(.*?)^\}", read("icons.rs"), re.M | re.S)
        return {name: "deckcraft-" + name for name in re.findall(r'^ +\w+ => "([^"]+)",', block.group(1), re.M)}
    groups = {name: re.findall(r"^    (\w+)(?:\((\w+)\))?,", block, re.M)
              for name, block in re.findall(r"^pub enum (\w+) \{\n(.*?)^\}", read("icons.rs"), re.M | re.S)}
    found = {}
    for name, group in groups["Icon"]:
        if group:
            found.update({f"{name}({one})": f"{name}({group}::{one})" for one, _ in groups[group]})
        else:
            found[name] = name
    return found


def ribbon(settings, folder):
    """The icons of Theorem, Tensor and Parallax: those of ribbon/ in place of the app's own. A new version of an app that has an icon
    more or less than the table stops here, so that no icon stays in another style without anybody noticing."""
    app, root, here = settings["app"], os.path.join(folder, "app"), os.path.join(HERE, "ribbon")
    wanted, known = table(settings["name"].lower()), own_icons(app, root)
    wrong = [f"no drawing for {icon}" for icon in sorted(set(known) - set(wanted))] + [f"the app has no {icon}" for icon in sorted(set(wanted) - set(known))]
    if wrong:
        raise SystemExit(f"ribbon/{settings['name'].lower()}.txt does not fit {app}:\n  " + "\n  ".join(wrong))
    used = {icon: rest[0] for icon, rest in wanted.items() if rest[0] != "-"}
    missing = sorted({name for name in used.values() if not os.path.isfile(os.path.join(here, "svg", name + ".svg"))})
    if missing:
        raise SystemExit("ribbon/svg has no " + " ".join(missing))
    to = os.path.join(root, "crates/ui-egui/src/icons")
    shutil.rmtree(os.path.join(to, "office"), ignore_errors=True)
    os.makedirs(os.path.join(to, "office"))
    for name in sorted(set(used.values())):
        shutil.copy(os.path.join(here, "svg", name + ".svg"), os.path.join(to, "office"))
    # GridCraft names its icons in code only, so its set is told apart by the drawings themselves.
    entries = {"dynos." + name: name for name in used.values()} if app == "gridcraft" else {known[icon]: name for icon, name in used.items()}
    lines = ["//! Written by prepare.py of dynOS from its table of icons. The drawings are from Microsoft's Fluent UI System Icons (MIT licence).", "",
             "use craft_dynos_icons::AppIcons;", "", "/// What dynOS shows, drawn as drawn: the lines keep the width that the drawings have.",
             'pub(super) static ICONS: AppIcons = AppIcons::new("dynos", None, &[']
    lines += [f'    ("{name}", include_bytes!("office/{entries[name]}.svg")),' for name in sorted(entries)] + ["]);"]
    if app == "gridcraft":
        lines[2] = "use super::{FnGlyph, Icon, Place};\nuse craft_dynos_icons::AppIcons;"
        lines += ["", "/// The name of the drawing for `icon`.", "pub(super) fn drawing(icon: Icon) -> &'static str {", "    match icon {"]
        lines += [f'        Icon::{known[icon]} => "dynos.{used[icon]}",' for icon in known] + ["    }", "}"]
    text = "\n".join(lines).replace("craft_dynos_icons", "craft_ui::primitives" if app == "gridcraft" else "craft::ui::primitives") + "\n"
    with open(os.path.join(to, "office.rs"), "w", encoding="utf-8") as file:
        file.write(text)
    print("icons of the ribbon:", len(used), "of", len(known), flush=True)
    library_icons(folder)


def library_icons(folder):
    """The general signs of the shared library as one more of its sets, "fluent", which the theme of these apps asks for. What has no
    line in ribbon/catalog.txt keeps today's drawing: the library would otherwise take it from a third set."""
    at, here = os.path.join(folder, "libs/crates/ui-contract/icons"), os.path.join(HERE, "ribbon")
    with open(os.path.join(at, "icons.toml"), encoding="utf-8") as file:
        head, *icons = file.read().split("[[icon]]\n")
    to, wanted, strokes, files = os.path.join(at, "fluent"), table("catalog"), set(), set()
    os.makedirs(to)
    for number, text in enumerate(icons):
        values = dict(re.findall(r'^(\w+) = "([^"]+)" *(?:#.*)?$', text, re.M))
        if values["name"] in wanted:
            name = wanted.pop(values["name"])[0]
            own, source = name.replace("_", "-"), os.path.join(here, "svg", name + ".svg")
        elif "lucide" in values:
            own, source = "lucide-" + values["lucide"], os.path.join(at, "lucide", values["lucide"] + ".svg")
            strokes.add(own)
        else:
            continue
        files.add((own, source))
        icons[number] = re.sub(r"\n*\Z", lambda end: f'\nfluent = "{own}"' + end.group(), text, count=1)
    left = sorted(name for name, rest in wanted.items() if "newer" not in rest)
    if left:
        raise SystemExit("ribbon/catalog.txt: the library has no " + " ".join(left))
    for own, source in files:
        shutil.copy(source, os.path.join(to, own + ".svg"))
    with open(os.path.join(to, "LICENSE"), "w", encoding="utf-8") as file:
        for path, what in ((os.path.join(here, "LICENSE"), "Fluent UI System Icons"), (os.path.join(at, "lucide/LICENSE"), "Lucide (the files lucide-*.svg)")):
            with open(path, encoding="utf-8") as text:
                file.write(f"{what}\n\n{text.read().strip()}\n\n")
    listed = ", ".join(f'"{name}"' for name in sorted(strokes))
    head += '[[set]]\nid = "fluent"\ntitle = "Fluent UI System Icons"\nlicence = "MIT"\nkind = "fill"\n' \
            f"drawing_stroke_width = 2.0\nstroke_drawings = [{listed}]\n\n"
    with open(os.path.join(at, "icons.toml"), "w", encoding="utf-8") as file:
        file.write("[[icon]]\n".join([head] + icons))
    theme = os.path.join(folder, "libs/crates/theme/themes/artcraft.json")
    with open(theme, encoding="utf-8") as file:
        text = file.read()
    new = re.sub(r'^(\s*)"variants":', r'\1"icon_pack": "craft.fluent",\n\1"variants":', text, count=1, flags=re.M)
    if new == text:
        raise SystemExit("theme/dynos.json: no place for the icon pack")
    with open(theme, "w", encoding="utf-8") as file:
        file.write(new)
    print("icons of the library:", len(files) - len(strokes), "new,", len(strokes), "as they were", flush=True)


def pack(folder, branch, message):
    """One commit without a parent that holds the tree as it is now. Cargo can fetch it by its name."""
    git(folder, "add", "-A", ".")
    commit = git(folder, "commit-tree", git(folder, "write-tree"), "-m", message)
    git(folder, "update-ref", "refs/heads/" + branch, commit)
    git(folder, "config", "uploadpack.allowAnySHA1InWant", "true")
    return commit


def repin(folder, pins):
    """Writes the new commits in place of the pinned ones, in every manifest and lock file."""
    for at, inner, files in os.walk(folder):
        inner[:] = [name for name in inner if name not in (".git", "target")]
        for name in files:
            if name in ("Cargo.toml", "Cargo.lock"):
                path = os.path.join(at, name)
                with open(path, encoding="utf-8") as file:
                    old = file.read()
                new = old
                for before, after in pins.items():
                    new = new.replace(before, after)
                if new != old:
                    with open(path, "w", encoding="utf-8") as file:
                        file.write(new)


def patched(settings, folder):
    app = settings["app"]
    fetch(app, settings["commit"], os.path.join(folder, "app"))
    fetch("craft-libs", settings["libs"], os.path.join(folder, "libs"))
    fetch("egui", settings["egui"], os.path.join(folder, "egui"))
    if settings.get("libs_also"):
        fetch("craft-libs", settings["libs_also"], os.path.join(folder, "libs-also"))
    if settings.get("borrowed"):
        fetch(*settings["borrowed"].split(), os.path.join(folder, "borrowed"))
    if settings.get("i18n"):
        fetch("craft-i18n", settings["i18n"], os.path.join(folder, "i18n"))
    fetch("winit", settings["winit"], os.path.join(folder, "winit"))
    for topic in WINIT_TOPICS:
        patch(os.path.join(folder, "winit"), f"winit/{topic}.patch")
    for topic in EGUI_TOPICS:
        patch(os.path.join(folder, "egui"), f"egui/{topic}.patch")
    for topic in libs_topics(settings):
        patch(os.path.join(folder, "libs"), libs_patch(app, topic))
    add_dynos(os.path.join(folder, "libs"))
    for topic in settings["patches"].split():
        patch(os.path.join(folder, "app"), f"{app}/{topic}.patch")
    if has_ribbon(settings):
        ribbon(settings, folder)
    seal(settings, folder)


def pinned(settings):
    """The commits that the app names itself, by the folder their source is in."""
    borrowed = (settings.get("borrowed") or " ").split(" ")[1]
    return {"winit": settings["winit"], "egui": settings["egui"], "libs": settings["libs"], "libs-also": settings.get("libs_also"), "borrowed": borrowed}


def seal(settings, folder):
    """Packs the libraries as they are now and pins the app to them. What was pinned before is in FOLDER/pins.json."""
    path = os.path.join(folder, "pins.json")
    before = pinned(settings)
    if os.path.exists(path):
        with open(path, encoding="utf-8") as file:
            before.update(json.load(file))
    after = {}
    for name in ("winit", "egui", "libs", "libs-also", "borrowed"):
        if before[name]:
            if name == "libs":
                # Its own tests are to run with the same toolkit.
                repin(os.path.join(folder, name), {before[part]: after[part] for part in after})
            if name == "borrowed":
                repin(os.path.join(folder, name), {before[part]: after[part] for part in after})
            after[name] = pack(os.path.join(folder, name), "dynos", f"{name} for dynOS")
    # One repository answers for craft-libs, so the second revision goes into it.
    if after.get("libs-also"):
        git(os.path.join(folder, "libs"), "fetch", "-q", "--update-shallow", os.path.join(folder, "libs-also"), "+dynos:refs/heads/dynos-also")
    repin(os.path.join(folder, "app"), {before[name]: after[name] for name in after})
    with open(path, "w", encoding="utf-8") as file:
        json.dump(after, file)
    with open(os.path.join(folder, "gitconfig"), "w", encoding="utf-8") as file:
        others = [("borrowed", settings["borrowed"].split()[0])] if settings.get("borrowed") else []
        for name, project in [("libs", "craft-libs"), ("egui", "egui.git"), ("egui", "egui"), ("winit", "winit.git"), ("winit", "winit")] + others:
            file.write(f'[url "file://{os.path.join(folder, name)}/.git"]\n\tinsteadOf = {HOME}{project}\n')
        file.write("[safe]\n\tdirectory = *\n")


def finish(settings, folder):
    labels = [tuple(part.strip() for part in line.split(" | ")) for line in settings.get("labels", "").splitlines() if line.strip()]
    count = words.source(os.path.join(folder, "app"), settings["app"], f"org.dynos-crafts.{settings['name']}", settings.get("keep", "").split(),
                         settings.get("whole", "").split(), labels)
    print("texts of the app:", count, "files", flush=True)
    libs = os.path.join(folder, "libs")
    new = tuple(label for label in LIBS_LABELS_NEW if os.path.exists(os.path.join(libs, label[0])))
    print("texts of the libraries:", words.library(libs, LIBS_LABELS + new), "files", flush=True)
    if settings.get("i18n"):
        print("translations:", words.catalogues(os.path.join(folder, "i18n", "locales")), "files", flush=True)
    seal(settings, folder)


def marks(settings, folder):
    """The app draws its icon in its window, and some also the logo of the first authors, which is theirs alone: ours in place of both."""
    app, root, count = settings["app"], os.path.join(folder, "app"), 0
    icon = os.path.join(HERE, "icons", f"org.dynos-crafts.{settings['name']}.svg")
    for path in git(root, "ls-files", "assets/app-icon", "docs/brand").splitlines():
        to = os.path.join(root, path)
        if re.fullmatch(rf"assets/app-icon/hicolor/\d+x\d+/apps/ai\.storyteller\.{app}\.png|docs/brand/artcraft-(mark|logo|logo-white)\.png", path):
            with open(to, "rb") as file:
                head = file.read(24)
            size = str(min(int.from_bytes(head[16:20], "big"), int.from_bytes(head[20:24], "big")))
            subprocess.run(["rsvg-convert", "--width", size, "--height", size, "--output", to, icon], check=True)
        elif path == f"assets/app-icon/{app}-mark.svg":
            shutil.copy(icon, to)
        else:
            continue
        count += 1
    if not count:
        raise SystemExit(f"{app}: no mark was found")
    print("marks:", count, "pictures", flush=True)


def changed(folder):
    """The packages whose source differs from the pinned commit: `app NAME` or `libs NAME`. Their own tests have to pass again."""
    found = set()
    for part in ("app", "libs"):
        root = os.path.join(folder, part)
        for path in git(root, "diff", "--name-only", "HEAD").splitlines() + ["crates/dynos/src/lib.rs"] * (part == "libs"):
            at = os.path.dirname(path)
            while path.endswith(".rs") and at and not os.path.exists(os.path.join(root, at, "Cargo.toml")):
                at = os.path.dirname(at)
            if path.endswith((".rs", ".json")) and at and os.path.exists(os.path.join(root, at, "Cargo.toml")):
                with open(os.path.join(root, at, "Cargo.toml"), encoding="utf-8") as file:
                    found.add((part, re.search(r'^name\s*=\s*"([^"]+)"', file.read(), re.M).group(1)))
    return sorted(found)


def packages(text):
    """What a Cargo.lock names: (name, version, source, checksum)."""
    found = set()
    for part in text.split("[[package]]")[1:]:
        values = dict(re.findall(r'^(name|version|source|checksum) = "([^"]*)"$', part, re.M))
        found.add(tuple(values.get(key, "") for key in ("name", "version", "source", "checksum")))
    return found


def lock(settings, folder):
    """The first cargo run writes our crate into Cargo.lock. Nothing else may be new or have another version."""
    app = os.path.join(folder, "app")
    with open(os.path.join(folder, "pins.json"), encoding="utf-8") as file:
        after = json.load(file)
    old = git(app, "show", "HEAD:Cargo.lock")
    for name, before in pinned(settings).items():
        if before:
            old = old.replace(before, after[name])
    with open(os.path.join(app, "Cargo.lock"), encoding="utf-8") as file:
        new = packages(file.read())
    extra = [entry for entry in new - packages(old) if entry[0] != "craft-dynos"]
    if extra:
        raise SystemExit("Cargo.lock names what upstream did not:\n" + "\n".join("  " + " ".join(entry) for entry in sorted(extra)))
    print("Cargo.lock: only craft-dynos is new")


def note(settings):
    name, project, app = settings["name"], settings["project"], settings["app"]
    own = [f"{app}/{topic}.patch" for topic in settings["patches"].split()]
    borrowed = " and crates of {} {}".format(*settings["borrowed"].split()) if settings.get("borrowed") else ""
    out = [f"{name} is {project} {settings['version']} with changes for dynOS.", "",
           f"{project} is made by the ArtCraft Team and its contributors: {HOME}{app}",
           f"commit {settings['commit']}, with craft-libs {settings['libs']}, egui {settings['egui']} and winit {settings['winit']}{borrowed}.",
           "It may be used under the MIT licence or the Apache licence 2.0; both are in this folder, with its NOTICE and ATTRIBUTION.md.",
           f"ArtCraft and {project} are names of the ArtCraft Team. It has no part in dynOS and does not answer for {name}:",
           "please report what is wrong with it to dynOS.", "",
           "What dynOS changed (packages/crafts in its source):",
           "- the texts: its own names for the seven apps, and signs for the keys (words.py)"]
    if has_ribbon(settings):
        out.append("- the icons: those of Microsoft's Fluent UI System Icons, some with colours or put together by us (ribbon/); "
                   "their licence is in Fluent-UI-System-Icons-MIT.txt")
    for path in [f"winit/{topic}.patch" for topic in WINIT_TOPICS] + [f"egui/{topic}.patch" for topic in EGUI_TOPICS] + [libs_patch(app, topic) for topic in libs_topics(settings)] + own:
        with open(os.path.join(HERE, "patches", path), encoding="utf-8") as file:
            out.append(f"- {file.read().split(chr(10) + chr(10), 1)[0].strip().replace(chr(10), ' ')} ({path})")
    print("\n".join(out))


def main():
    app, folder = sys.argv[1], os.path.abspath(sys.argv[2])
    step = sys.argv[3] if len(sys.argv) > 3 else ""
    settings = conf(app)
    if step in ("", "--patched"):
        if os.path.exists(os.path.join(folder, "pins.json")):
            os.remove(os.path.join(folder, "pins.json"))
        patched(settings, folder)
    if step in ("", "--finish"):
        finish(settings, folder)
    if step == "--marks":
        marks(settings, folder)
    if step == "--changed":
        print("\n".join(" ".join(entry) for entry in changed(folder)))
    if step == "--note":
        note(settings)
    if step == "--lock":
        lock(settings, folder)


if __name__ == "__main__":
    main()
