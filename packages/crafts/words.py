"""Changes the texts an app shows, after the patches: the signs of the keys instead of their PC names, and the names the apps
have in dynOS, in the window and in the messages of the engine. It works on the source and on the translation catalogues with the same rules, because a catalogue finds a
translation by the English text.

A string that is one whole chord ("Ctrl+S") is data that the shortcut code reads; the patches turn it into signs when it is
drawn. Here only sentences change, and the few labels a project's conf lists."""
import os
import re

from rust_text import is_test, literals

NAMES = {
    "WordCraft": "Theorem",
    "GridCraft": "Tensor",
    "DeckCraft": "Parallax",
    "PhotoCraft": "Chroma",
    "FilmCraft": "Momentum",
    "VectorCraft": "Vector",
    "EffectCraft": "Kinetic",
}

# Key names, in the order in which signs are written.
ORDER = "⌃⌥⇧⌘"
SIGN = {"ctrl": "⌘", "strg": "⌘", "control": "⌘", "cmd": "⌘", "command": "⌘", "alt": "⌥", "option": "⌥", "opt": "⌥", "shift": "⇧", "maj": "⇧",
        "umschalt": "⇧", "mayús": "⇧", "maiusc": "⇧", "⌘": "⌘", "⌥": "⌥", "⇧": "⇧", "⌃": "⌃"}
# Both keys at once: the second one has to stay apart.
BOTH = re.compile(r"\b(?:Ctrl ?\+ ?(?:Cmd|Command)|(?:Cmd|Command) ?\+ ?Ctrl)\b(?:\+(?=\w))?")
HELD = r"(?:Ctrl|Strg|Cmd|Command|Control|Alt|Option|Opt|Shift|Maj|Umschalt|Mayús|Maiusc|⌘|⌥|⇧|⌃)"
SAME = [
    (re.compile(r"\bCtrl \(Cmd on (?:a )?Mac\)|\bCtrl \(⌘ on (?:a )?Mac\)|(?:⌘|Cmd|Command) \((?:Ctrl|Strg) [^()]*\)|\bCtrl \((?:⌘|Cmd)\)"), "⌘"),
    (re.compile(r"(?:Command|Cmd|⌘)-(\w+) \(Mac(?:OS)?\) or Ctrl-\1 \(Windows[^)]*\)", re.I), r"⌘-\1"),
    (re.compile(r"(?:⌘|\bCmd|\bCommand) ?(?:/|or|ou|oder|o|または|或) ?(?:Ctrl|Strg)\b|\b(?:Ctrl|Strg) ?(?:/|or|ou|oder|o|または|或) ?(?:⌘|Cmd\b|Command\b)"), "⌘"),
]
# Two keys named as two: `Cmd, Ctrl or Alt`.
APART = re.compile(r"\bCmd, Ctrl\b|⌘, Ctrl\b")
# A chord in code quotes is what an agent has to send, not a sign for a person.
CODE = re.compile(r"""(?<=["`])(?:(?:Ctrl|Cmd|Alt|Shift)\+)+[^\s"`\\]+(?=\\?["`])""")
CHORD = re.compile(rf"(?<![\w⌘⌥⇧⌃+])({HELD}(?:\+{HELD})*)\+(?=\S)")
PC = re.compile(r"\b(?:Ctrl|Strg|CTRL|STRG|Cmd)\b(?!\0)")
# What only a PC keyboard names; a sentence without one of these has nothing to change.
ASKED = re.compile(r"\b(?:ctrl|strg|cmd)\b", re.I)


def _chord(found):
    held = {SIGN[key.lower()] for key in found.group(1).split("+")}
    return "".join(sign for sign in ORDER if sign in held)


def signs(text):
    """A sentence with the keys as signs: `Ctrl+Shift+P` is ⇧⌘P, `Ctrl-click` is ⌘-click."""
    if not ASKED.search(text):
        return text
    plain = text.replace(r"\u{2318}", "⌘").replace(r"\u{2325}", "⌥").replace(r"\u{21e7}", "⇧").replace(r"\u{21E7}", "⇧")
    plain = BOTH.sub("⌃⌘", CODE.sub(lambda found: found.group().replace("Ctrl", "Cmd").replace("+", "\0+", 1), plain))
    plain = APART.sub("⌘, ⌃", plain)
    for pattern, sign in SAME:
        plain = pattern.sub(sign, plain)
    plain = CHORD.sub(_chord, plain)
    plain = PC.sub("⌘", plain)
    # `⌘-click`, but `⌘C` and `⌘Enter`.
    plain = re.sub(r"(?<=[⌘⌥⇧⌃])(?=[a-zà-öø-ÿ]{3,})", "-", plain)
    # `⌘/⌘` where a sentence gave both names in another way.
    return re.sub(r"⌘ ?/ ?⌘", "⌘", plain).replace("\0", "")


def is_sentence(text):
    """Whether a literal is words for a person and not a chord, an identifier or a table of chords."""
    if re.search(r"[^\W\d_a-zA-Z]", text):
        return True
    # A label in two lines, `About\nGridCraft`, has no space.
    if r"\n" in text and any(name in text for name in NAMES):
        return True
    if " " not in text.strip():
        return False
    parts = re.split(r" / | \| |, ?", text.strip())
    return not all(re.fullmatch(r"(?:(?:Mod|Ctrl|Cmd|Alt|Shift|Physical|Control|Command)\+)*\S+", part) for part in parts)


NAME = re.compile(r"(?:(?<![\w/\-])|(?<=\\n))(?<!\w\.)([Aa]n? )?(" + "|".join(NAMES) + r")(?!\w|\.(?:app|exe|desktop)\b| contributors| website)")
# The apps of dynOS are parts of dynOS. About still says which project an app is based on, and who made that.
FAMILY = re.compile(r" ?\bPart of (?:the )?ArtCraft(?: family(?: of creative apps)?)?\.(?: (?=\w))?")
# What the engine writes into files, what an agent may send and the names of stored settings: data, not words for a person.
DATA = re.compile(r"""^\{[^{}]*[,:?"]|^\s*[#%<|/]|=\\?"|%%|xpacket|/Creator|editing data|\bCMYK\b|(?:GPU Acceleration|Software Only) \(""")
# Who holds the rights and who made it: that is said with the first name.
COPYRIGHT = re.compile(r"©|\([cC]\) 20|Copyright|who built ")


def names(text):
    """The names the apps have in dynOS. Lines about rights and makers keep the first name."""
    if COPYRIGHT.search(text):
        return text
    text = FAMILY.sub("", text)

    def one(found):
        article, name = found.group(1) or "", NAMES[found.group(2)]
        if article:
            article = article[0] + " "
        return article + name

    return NAME.sub(one, text)


ANY = re.compile(r"ctrl|strg|\bcmd\b|craft|ai\.storyteller", re.I)


def is_told(text):
    """Whether a literal of the engine is a sentence that the app may show, as an error or a hint."""
    return len(text.split()) >= 4 and not DATA.search(text)


def _rewrite(source, change):
    out, last = [], 0
    if not ANY.search(source):
        return source
    for start, end, _raw in literals(source):
        text = source[start:end]
        new = change(text)
        if new != text:
            out += [source[last:start], new]
            last = end
    return "".join(out + [source[last:]]) if out else source


def _files(root, folders):
    for folder in folders:
        top = os.path.join(root, folder)
        if os.path.isfile(top):
            yield folder
        for at, inner, files in os.walk(top):
            inner[:] = sorted(name for name in inner if name not in ("target", ".git"))
            for name in sorted(files):
                path = os.path.relpath(os.path.join(at, name), root)
                if name.endswith(".rs") and not is_test(path) and "-cli/" not in path:
                    yield path


def _change(root, path, change):
    with open(os.path.join(root, path), encoding="utf-8", newline="") as file:
        old = file.read()
    new = change(old)
    if new != old:
        with open(os.path.join(root, path), "w", encoding="utf-8", newline="") as file:
            file.write(new)
    return new != old


def source(root, app, app_id, keep=(), whole=(), labels=()):
    """Changes the texts of one project below `root`. `keep` are files whose names are data, `whole` files of the engine that hold
    texts for a person, `labels` (path, old, new) for labels that are no sentences. Returns how many files changed."""
    changed = set()
    everywhere = list(_files(root, ("crates", "apps")))
    shown = {path for path in everywhere if re.match(r"crates/ui-(?:egui|base[\w-]*)/src/|apps/[\w-]+/src/", path) }
    shown = {path for path in shown if not any(path == name or path.endswith("/" + name) for name in keep)} | set(whole)
    # The rest is not on the screen itself, but its messages are.
    told = {path for path in everywhere if not re.match(r"crates/(?:mcp|cli|bridge|automation|testkit|test-\w+)/|.*/build\.rs$|crates/color/src/cms\.rs$", path)}
    for path in whole:
        if path not in everywhere:
            raise SystemExit(f"{path}: not in this version")
    for path, old, new in labels:
        with open(os.path.join(root, path), encoding="utf-8") as file:
            count = file.read().count(old)
        if count == 0:
            raise SystemExit(f"{path}: {old!r} is not in this version")
        changed |= {path} if _change(root, path, lambda text: text.replace(old, new)) else set()

    def words(path):
        def change(text):
            if is_sentence(text):
                text = signs(text)
            if path in shown or path in told and is_told(text):
                text = names(text)
            if path in shown:
                if app_id and re.fullmatch(rf"ai\.storyteller\.{app}(\.desktop)?", text):
                    text = text.replace(f"ai.storyteller.{app}", app_id)
            return text

        return lambda old: _rewrite(old, change)

    for path in everywhere:
        if _change(root, path, words(path)):
            changed.add(path)
    return len(changed)


def library(root, labels):
    """Changes the texts of the shared library: the signs of the keys. It names no app."""
    changed = set()
    for path, old, new in labels:
        with open(os.path.join(root, path), encoding="utf-8") as file:
            if old not in file.read():
                raise SystemExit(f"{path}: {old!r} is not in this version")
        changed |= {path} if _change(root, path, lambda text: text.replace(old, new)) else set()
    for path in _files(root, ("crates",)):
        if _change(root, path, lambda text: _rewrite(text, lambda words: signs(words) if is_sentence(words) else words)):
            changed.add(path)
    return len(changed)


def catalogue(text):
    """A translation catalogue: context, English text and translation, with a tab between them."""
    out = []
    for line in text.split("\n"):
        columns = line.split("\t")
        if not line.startswith("#") and len(columns) >= 3:
            if not columns[0].startswith("@id") and is_sentence(columns[1]):
                columns[1] = signs(columns[1])
            columns[1] = names(columns[1])
            columns[2:] = [names(signs(column)) for column in columns[2:]]
        out.append("\t".join(columns))
    return "\n".join(out)


def catalogues(root):
    """Changes every catalogue below `root` and returns how many."""
    count = 0
    for at, inner, files in os.walk(root):
        inner[:] = [name for name in inner if name != ".git"]
        for name in files:
            if name.endswith(".tsv"):
                count += _change(root, os.path.relpath(os.path.join(at, name), root), catalogue)
    return count
