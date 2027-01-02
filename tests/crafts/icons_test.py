#!/usr/bin/env python3
"""Tests of the icons of the office apps (packages/crafts/ribbon): the tables, the drawings, and that a change in an app is noticed."""
import os
import re
import sys
import tempfile
import unittest
import xml.etree.ElementTree as xml

sys.dont_write_bytecode = True
CRAFTS = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "packages", "crafts")
RIBBON = os.path.join(CRAFTS, "ribbon")
sys.path.insert(0, CRAFTS)
import prepare  # noqa: E402

TABLES = ("theorem", "tensor", "parallax", "catalog")
SVG = "{http://www.w3.org/2000/svg}"


def text(*path):
    with open(os.path.join(*path), encoding="utf-8") as file:
        return file.read()


class Drawings(unittest.TestCase):
    def test_every_drawing_of_a_table_is_there_and_no_other(self):
        used = {rest[0] for name in TABLES for rest in prepare.table(name).values()} - {"-"}
        self.assertEqual(used, {name[:-4] for name in os.listdir(os.path.join(RIBBON, "svg"))})

    def test_the_framework_can_read_them(self):
        """Each part has one class and one colour: none is the colour of the text, "fixed" its own."""
        for name in os.listdir(os.path.join(RIBBON, "svg")):
            with self.subTest(name):
                root = xml.fromstring(text(RIBBON, "svg", name))
                self.assertEqual(root.get("viewBox"), "0 0 20 20")
                self.assertTrue(len(root))
                for part in root:
                    self.assertEqual(part.tag, SVG + "path")
                    self.assertEqual(len(part), 0)
                    colours = {part.get(key) for key in ("fill", "stroke")} - {None, "none"}
                    if part.get("class") == "fixed":
                        self.assertRegex(" ".join(colours), r"^#[0-9A-F]{6}$")
                    else:
                        self.assertIn(part.get("class"), (None, "accent"))
                        self.assertEqual(colours, {"currentColor"})

    def test_the_signs_of_the_library_have_one_colour(self):
        """The library's own sets know no classes, and no lines in a set of filled drawings."""
        for name, rest in prepare.table("catalog").items():
            with self.subTest(name):
                drawing = text(RIBBON, "svg", rest[0] + ".svg")
                self.assertNotIn("class=", drawing)
                self.assertNotIn("stroke=", drawing)
                self.assertIn(rest[1:], ([], ["newer"]))

    def test_the_licence_goes_with_them(self):
        self.assertIn("Copyright (c) 2020 Microsoft Corporation", text(RIBBON, "LICENSE"))
        self.assertIn("Fluent-UI-System-Icons-MIT.txt", text(CRAFTS, "PKGBUILD"))


class Changes(unittest.TestCase):
    """A newer app with another set of icons must stop the build."""
    SOURCE = ("pub enum FnGlyph {\n    Star,\n}\n\npub enum Place {\n    Notice,\n}\n\n"
              "pub enum Icon {\n    Paste,\n    /// A book.\n    FnBook(FnGlyph),\n    In(Place),\n}\n")

    def app(self, source):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        at = os.path.join(folder.name, "app/crates/ui-egui/src")
        os.makedirs(at)
        with open(os.path.join(at, "icons.rs"), "w", encoding="utf-8") as file:
            file.write(source)
        return folder.name

    def test_the_icons_are_read_from_the_source(self):
        found = prepare.own_icons("gridcraft", os.path.join(self.app(self.SOURCE), "app"))
        self.assertEqual(found, {"Paste": "Paste", "FnBook(Star)": "FnBook(FnGlyph::Star)", "In(Notice)": "In(Place::Notice)"})
        source = 'icons! {\n    // Clipboard\n    Paste => "paste",\n    ZoomIn => "zoom-in",\n}\n'
        found = prepare.own_icons("deckcraft", os.path.join(self.app(source), "app"))
        self.assertEqual(found, {"paste": "deckcraft-paste", "zoom-in": "deckcraft-zoom-in"})

    def test_an_icon_more_or_less_stops_the_build(self):
        settings = {"app": "gridcraft", "name": "Tensor"}
        names = [name for name in prepare.table("tensor") if re.fullmatch(r"\w+", name)]
        groups = {group: re.findall(rf"^{entry}\((\w+)\)", text(RIBBON, "tensor.txt"), re.M) for entry, group in (("FnBook", "FnGlyph"), ("In", "Place"))}

        def source(icons):
            enums = [(name, parts) for name, parts in groups.items()] + [("Icon", icons + ["FnBook(FnGlyph)", "In(Place)"])]
            return "\n".join(f"pub enum {name} {{\n" + "".join(f"    {part},\n" for part in parts) + "}\n" for name, parts in enums)

        with self.assertRaisesRegex(SystemExit, "no drawing for Hologram"):
            prepare.ribbon(settings, self.app(source(names + ["Hologram"])))
        with self.assertRaisesRegex(SystemExit, "the app has no Paste"):
            prepare.ribbon(settings, self.app(source([name for name in names if name != "Paste"])))


if __name__ == "__main__":
    unittest.main()
