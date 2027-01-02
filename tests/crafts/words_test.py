#!/usr/bin/env python3
"""Tests of packages/crafts/words.py and rust_text.py: texts change, code and data do not."""
import json
import os
import re
import sys
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "packages", "crafts"))
import words  # noqa: E402
from rust_text import is_test, literals  # noqa: E402


class Signs(unittest.TestCase):
    CASES = {
        "Quick Analysis (Ctrl+Q)": "Quick Analysis (⌘Q)",
        "{label} (Ctrl+Alt+Shift+P)": "{label} (⌥⇧⌘P)",
        r"\u{2318}/Ctrl+Enter to {verb}": "⌘Enter to {verb}",
        "Easy Ease Out (Ctrl+Shift+F9)": "Easy Ease Out (⇧⌘F9)",
        "Lissage sortant (Ctrl+Maj+F9)": "Lissage sortant (⇧⌘F9)",
        "aus einem Ordner öffnen (Strg+O)": "aus einem Ordner öffnen (⌘O)",
        "hold Ctrl (Cmd on Mac) while dragging": "hold ⌘ while dragging",
        "Command-drag (Mac) or Ctrl-drag (Windows) to adjust": "⌘-drag to adjust",
        "Cmd/Ctrl-Click to Select Objects Behind": "⌘-Click to Select Objects Behind",
        "Ctrl+drag: a copy of the object": "⌘-drag: a copy of the object",
        "{c} needs Cmd, Ctrl or Alt to work": "{c} needs ⌘, ⌃ or Alt to work",
        "the Ctrl+Cmd+V keys": "the ⌃⌘V keys",
        "Use a key combination with Ctrl, Alt or a function key.": "Use a key combination with ⌘, Alt or a function key.",
        "size: Cmd/Ctrl+Shift+. and Cmd/Ctrl+Shift+, change it": "size: ⇧⌘. and ⇧⌘, change it",
        "⌘/Ctrl 拖动定位点可记录其运动": "⌘ 拖动定位点可记录其运动",
        "Nothing here has a key": "Nothing here has a key",
        "Alt+Shift+K is no concern of this": "Alt+Shift+K is no concern of this",
        "Controls and Ctrlx stay": "Controls and Ctrlx stay",
    }

    def test_sentences(self):
        for text, wanted in self.CASES.items():
            with self.subTest(text):
                self.assertEqual(words.signs(text), wanted)
                self.assertEqual(words.signs(wanted), wanted, "a second run changes nothing")

    def test_a_chord_for_an_agent_stays_one_that_the_app_reads(self):
        self.assertEqual(words.signs(r'shortcut?: \"Ctrl+Shift+M\" | \"M\"'), r'shortcut?: \"Cmd+Shift+M\" | \"M\"')
        self.assertEqual(words.signs("press a key (`Space`, `Ctrl+K`, `Shift+Delete`)"), "press a key (`Space`, `Cmd+K`, `Shift+Delete`)")

    def test_data_is_no_sentence(self):
        for text in ("Ctrl", "Ctrl+S", "Ctrl+", "#Ctrl", "ctrl+shift+", "Mod+H / Ctrl+H", "Mod+Ctrl+F / F11", "filmcraft-ctrl-wheels"):
            self.assertFalse(words.is_sentence(text), text)
        for text in ("Alt or Ctrl", "⌘/Ctrl+ドラッグでピンの動きを記録", "Press Ctrl"):
            self.assertTrue(words.is_sentence(text), text)


class Names(unittest.TestCase):
    def test_names(self):
        for text, wanted in {
            "Quit PhotoCraft": "Quit Chroma",
            "Save an EffectCraft project": "Save a Kinetic project",
            "Open in VectorCraft…": "Open in Vector…",
            "“{name}” is not a DeckCraft file": "“{name}” is not a Parallax file",
            "WordCraft": "Theorem",
            r"About\nGridCraft": r"About\nTensor",
        }.items():
            self.assertEqual(words.names(text), wanted)

    def test_the_family_is_not_dynos(self):
        for text, wanted in {
            "A clean-room, open-source, Rust-native spreadsheet. Part of ArtCraft.": "A clean-room, open-source, Rust-native spreadsheet.",
            "Part of ArtCraft. MIT OR Apache-2.0.": "MIT OR Apache-2.0.",
            "Runs in the browser. Part of the ArtCraft family of creative apps.": "Runs in the browser.",
            "Based on {project} by the ArtCraft Team, changed for dynOS.": "Based on {project} by the ArtCraft Team, changed for dynOS.",
        }.items():
            self.assertEqual(words.names(text), wanted)

    def test_messages_of_the_engine(self):
        for text in (
            "{name}: not a document WordCraft can open ({e})",
            "No dictionary is available on this system (GridCraft uses the system word list).",
            "{} video in MXF (FilmCraft has no {} decoder)",
        ):
            self.assertTrue(words.is_told(text), text)
        for text in (
            "FilmCraft",
            "FilmCraft GPU Acceleration (wgpu)",
            "FilmCraft Previews",
            r"# written by FilmCraft\n",
            "VectorCraft Generic CMYK (SWOP-like)",
            '{"path":".atn file"?,"set":name? (the set PhotoCraft Actions)}',
            r'<?xpacket begin=\"\" id=\"x\"?>\n<x CreatorTool=\"FilmCraft\">',
            "<< /Title {} /Creator (PhotoCraft) /Producer {} >>",
        ):
            self.assertFalse(words.is_told(text), text)

    def test_who_made_it_stays(self):
        for text in (
            "MIT OR Apache-2.0. Copyright (c) 2026 ArtCraft Team and the WordCraft contributors.",
            "© 2026 ArtCraft Team and the DeckCraft contributors",
            "PhotoCraft website",
            "The people and models who built DeckCraft.",
            "github.com/storytold/wordcraft",
            "/Applications/VectorCraft.app",
            "X-EffectCraft-AppImage=true",
            "Caches/GridCraft",
        ):
            self.assertEqual(words.names(text), text)


class Source(unittest.TestCase):
    RUST = '''// "Ctrl+S here" is a comment
/* "Ctrl one" /* nested */ "Ctrl two" */
fn a<'a>(x: &'a str) { say("Press Ctrl+S now"); say(r#"Raw "Ctrl+S" now"#); let c = '"'; key("Ctrl+S"); bytes(b"Ctrl a b"); }
#[cfg(test)]
mod tests { fn t() { assert!("Press Ctrl+S now"); } }
fn b() { say("Later Ctrl+P too") }
'''

    def test_only_texts(self):
        self.assertEqual([self.RUST[a:b] for a, b, _ in literals(self.RUST)], ["Press Ctrl+S now", 'Raw "Ctrl+S" now', "Ctrl+S", "Later Ctrl+P too"])

    def test_rewrite(self):
        new = words._rewrite(self.RUST, lambda text: words.signs(text) if words.is_sentence(text) else text)
        self.assertIn('say("Press ⌘S now")', new)
        self.assertIn('assert!("Press Ctrl+S now")', new)
        self.assertIn('key("Ctrl+S")', new)
        self.assertIn('say("Later ⌘P too")', new)

    def test_test_files(self):
        for path in ("crates/a/src/tests/x.rs", "crates/a/tests/x.rs", "a/keyboard_tests.rs", "a/tests.rs"):
            self.assertTrue(is_test(path), path)
        for path in ("a/latest.rs", "a/contest.rs", "a/main.rs"):
            self.assertFalse(is_test(path), path)


class Catalogue(unittest.TestCase):
    def test_both_sides(self):
        old = "# Deutsch for WordCraft, Ctrl+S\n\tOpen a file (Ctrl+O)\tDatei öffnen (Strg+O)\n@id\tkeyboardShortcuts.ctrl\tStrg\n\tQuit WordCraft\tWordCraft beenden\n"
        new = "# Deutsch for WordCraft, Ctrl+S\n\tOpen a file (⌘O)\tDatei öffnen (⌘O)\n@id\tkeyboardShortcuts.ctrl\t⌘\n\tQuit Theorem\tTheorem beenden\n"
        self.assertEqual(words.catalogue(old), new)

    def test_the_key_is_the_text_in_the_source(self):
        text = "Bold choice. Ctrl+Z is right there if you need it."
        self.assertEqual(words.catalogue(f"\t{text}\tx").split("\t")[1], words.names(words.signs(text)))


class Taken(unittest.TestCase):
    def test_the_list_is_that_of_the_desktop(self):
        """What the desktop keeps for itself is written once for all apps and once in the crate of ours."""
        root = os.path.join(os.path.dirname(os.path.abspath(__file__)), "../..")
        with open(os.path.join(root, "packages/crafts/dynos/src/signs.rs"), encoding="utf-8") as file:
            rows = re.findall(r"\((true|false), (true|false), \"([^\"]+)\", '(.)'\)", file.read())
        ours = {}
        for shift, option, keys, sign in rows:
            held = ("A" if option == "true" else "") + ("S" if shift == "true" else "")
            ours.setdefault(held, {}).update({key: {"⌃": "T", "⌥": "A"}[sign] for key in keys.split()})
        with open(os.path.join(root, "profile/airootfs/usr/share/dynos/keys/taken.json"), encoding="utf-8") as file:
            self.assertEqual(ours, json.load(file)["app"])


if __name__ == "__main__":
    unittest.main()
