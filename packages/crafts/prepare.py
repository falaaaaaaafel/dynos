#!/usr/bin/env python3
"""Fetches the source of one app at its pinned commit and turns it into the version of dynOS.

    prepare.py APP FOLDER            everything, ready for cargo in FOLDER/app
    prepare.py APP FOLDER --patched  only the patches: the tree that the project's own tests run on
    prepare.py APP FOLDER --finish   the texts and names, after --patched
    prepare.py APP FOLDER --marks    our icon in place of the marks that the app shows (needs rsvg-convert)
    prepare.py APP FOLDER --changed  lists the packages that the patches touch, for their own tests
    prepare.py APP FOLDER --lock     checks what the first cargo run changed in Cargo.lock
    prepare.py APP FOLDER --note     prints what the package says about where the app comes from

The apps take the shared libraries (craft-libs) and the toolkit (egui) from Git by commit. Both get changes here, so FOLDER
holds a repository of each with one commit: the pinned tree and our patches. The pins of the app then name that commit, and
FOLDER/gitconfig tells Git to take those two from FOLDER. An app may also borrow crates of another app (`borrowed`), which name the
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
EGUI_TOPICS = ("frames", "scroll-edge", "texts")
LIBS_TOPICS = ("look", "key-signs", "island-menus", "no-updater", "pages", "scroll-edge")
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


def add_dynos(folder):
    """What all seven share: the crate and the theme."""
    to = os.path.join(folder, "crates", "dynos")
    shutil.rmtree(to, ignore_errors=True)
    shutil.copytree(os.path.join(HERE, "dynos"), to, ignore=shutil.ignore_patterns("target", "Cargo.lock"))
    shutil.copy(os.path.join(HERE, "theme", "dynos.json"), os.path.join(folder, "crates", "theme", "themes", "artcraft.json"))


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
    for topic in EGUI_TOPICS:
        patch(os.path.join(folder, "egui"), f"egui/{topic}.patch")
    for topic in LIBS_TOPICS:
        patch(os.path.join(folder, "libs"), libs_patch(app, topic))
    add_dynos(os.path.join(folder, "libs"))
    for topic in settings["patches"].split():
        patch(os.path.join(folder, "app"), f"{app}/{topic}.patch")
    seal(settings, folder)


def pinned(settings):
    """The commits that the app names itself, by the folder their source is in."""
    borrowed = (settings.get("borrowed") or " ").split(" ")[1]
    return {"egui": settings["egui"], "libs": settings["libs"], "libs-also": settings.get("libs_also"), "borrowed": borrowed}


def seal(settings, folder):
    """Packs the libraries as they are now and pins the app to them. What was pinned before is in FOLDER/pins.json."""
    path = os.path.join(folder, "pins.json")
    before = pinned(settings)
    if os.path.exists(path):
        with open(path, encoding="utf-8") as file:
            before.update(json.load(file))
    after = {}
    for name in ("egui", "libs", "libs-also", "borrowed"):
        if before[name]:
            if name == "libs":
                # Its own tests are to run with the same toolkit.
                repin(os.path.join(folder, name), {before["egui"]: after["egui"]})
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
        for name, project in [("libs", "craft-libs"), ("egui", "egui.git"), ("egui", "egui")] + others:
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
           f"commit {settings['commit']}, with craft-libs {settings['libs']} and egui {settings['egui']}{borrowed}.",
           "It may be used under the MIT licence or the Apache licence 2.0; both are in this folder, with its NOTICE and ATTRIBUTION.md.",
           f"ArtCraft and {project} are names of the ArtCraft Team. It has no part in dynOS and does not answer for {name}:",
           "please report what is wrong with it to dynOS.", "",
           "What dynOS changed (packages/crafts in its source):",
           "- the texts: its own names for the seven apps, and signs for the keys (words.py)"]
    for path in [f"egui/{topic}.patch" for topic in EGUI_TOPICS] + [libs_patch(app, topic) for topic in LIBS_TOPICS] + own:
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
