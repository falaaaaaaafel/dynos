#!/usr/bin/env python3
"""No text of an app may say Ctrl. This reads the source and the translations after prepare.py; window_test.py reads what a running app draws.

    no_ctrl_test.py FOLDER...        FOLDER is what prepare.py filled (app, libs and perhaps i18n)

A string that is nothing but a chord ("Ctrl+S") is data for the shortcut code and is drawn as signs; every other string that
names the key is a mistake, unless ALLOWED says why it never reaches the screen."""
import os
import re
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../packages/crafts"))
sys.dont_write_bytecode = True
from rust_text import literals  # noqa: E402
from words import _files, is_sentence  # noqa: E402

KEY = re.compile(r"\b(?:ctrl|strg)\b", re.I)
# A label of the shared library: `"actions.ctrl" = "Ctrl"`.
LABEL = re.compile(r'"[\w.]+" = "$')
# (end of the path, part of the string): what a command takes from a script, or prints for a developer.
ALLOWED = (
    ("", '"ctrl"'),             # the name of a parameter
    ("", '\\"ctrl\\"'),
    ("", "ctrl?:"),
    ("", "ctrl: bool"),
    ("automation/src/tools.rs", "`modifiers`"),  # tells an agent the parameters
    ("ui-egui/src/control.rs", "accepts only boolean shift, alt, cmd, ctrl"),
)


def said(root):
    for path in _files(root, ("crates", "apps")):
        with open(os.path.join(root, path), encoding="utf-8") as file:
            source = file.read()
        if not KEY.search(source):
            continue
        for start, end, _raw in literals(source):
            text = source[start:end]
            shown = is_sentence(text) or LABEL.search(source, max(0, start - 80), start)
            if KEY.search(text) and shown and not any(path.endswith(where) and part in text for where, part in ALLOWED):
                yield f"{path}:{source.count(chr(10), 0, start) + 1}: {text[:160]!r}"


def translated(root):
    for at, _inner, files in os.walk(root):
        for name in sorted(files):
            if not name.endswith(".tsv"):
                continue
            with open(os.path.join(at, name), encoding="utf-8") as file:
                for number, line in enumerate(file, 1):
                    columns = line.rstrip("\n").split("\t")
                    if line.startswith("#") or len(columns) < 3:
                        continue
                    if any(KEY.search(column) for column in columns[2:]) or (KEY.search(columns[1]) and is_sentence(columns[1])):
                        yield f"{os.path.relpath(os.path.join(at, name), root)}:{number}: {line.strip()[:160]!r}"


def main():
    wrong = []
    for folder in sys.argv[1:]:
        for part in ("app", "libs"):
            wrong += [f"{part}/{line}" for line in said(os.path.join(folder, part))]
        wrong += [f"i18n/{line}" for line in translated(os.path.join(folder, "i18n", "locales"))]
    print("\n".join(wrong))
    print(f"{len(wrong)} texts name the key" if wrong else "no text names the key")
    sys.exit(bool(wrong) or len(sys.argv) < 2)


if __name__ == "__main__":
    main()
