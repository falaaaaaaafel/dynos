#!/usr/bin/env python3
"""The keys of a Mac in every shortcut that GTK apps show. The compositor turns Command into the Control that those apps
listen to (keys.conf), so "Ctrl" on the screen would name the wrong key.
Writes translations "from English to English": make-labels.py AIRROOTFS"""
import struct
import sys
from pathlib import Path

# The sign behind ⌘ is not seen: it tells the fonts that an app said Ctrl (sign-keys).
KEYS = {"Ctrl": "⌘\u2064", "Shift": "⇧", "Alt": "⌥", "Super": "⌃", "Meta": "⌃", "Return": "↩", "Escape": "esc", "BackSpace": "⌫", "Delete": "⌦",
        "Tab": "⇥", "Up": "↑", "Down": "↓", "Left": "←", "Right": "→", "Page_Up": "⇞", "Page_Down": "⇟", "Home": "↖", "End": "↘"}


def catalogue(messages):
    """A .mo file: two sorted tables of (length, place), then the texts."""
    pairs = sorted((k.encode(), v.encode()) for k, v in messages.items())
    n, start = len(pairs), 28
    texts, tables = b"", ([], [])
    for side in (0, 1):
        for pair in pairs:
            tables[side].append((len(pair[side]), start + 16 * n + len(texts)))
            texts += pair[side] + b"\0"
    head = struct.pack("<7I", 0x950412DE, 0, n, start, start + 8 * n, 0, 0)
    return head + b"".join(struct.pack("<2I", *entry) for table in tables for entry in table) + texts


messages = {"": "Content-Type: text/plain; charset=UTF-8\nLanguage: en_US\n"}
messages.update({"keyboard label\x04" + key: label for key, label in KEYS.items()})
folder = Path(sys.argv[1]) / "usr/share/locale/en_US/LC_MESSAGES"
folder.mkdir(parents=True, exist_ok=True)
for domain in ("gtk30", "gtk40"):
    (folder / f"{domain}.mo").write_bytes(catalogue(messages))
