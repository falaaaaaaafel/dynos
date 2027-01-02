"""The way to Claude Code: only the user's own words lead there, each time after a yes, and what was shown is what goes out."""
import asyncio
import os
import stat
import tempfile
import unittest

import fakes  # noqa: F401  (sets the folders)
from dynio import commands, hand, state, tongue, tools


class Words(unittest.TestCase):
    def test_what_goes_to_claude(self):
        for said, task, folder in (
                ("ask Claude to fix the failing tests in the project shop", "fix the failing tests", "shop"),
                ("Ask Claude: why does my Rust program not compile?", "why does my Rust program not compile", None),
                ("please let Claude Code rewrite the parser in ~/Projects/shop", "rewrite the parser", "~/Projects/shop"),
                ("ask cloud to write a login page", "write a login page", None),
                ("give this to Claude", "", None), ("hand it over to Claude.", "", None), ("ask Claude", "", None),
                ("Minta Claude perbaiki tes yang gagal di proyek toko", "perbaiki tes yang gagal", "toko"),
                ("suruh klaud bikin halaman login", "bikin halaman login", None),
                ("teruskan ke Claude", "", None), ("serahkan tugas ini ke Claude", "", None), ("tolong tanya ke Claude soal ini di folder toko", "soal ini", "toko")):
            steps, rest = commands.plan(said)
            self.assertEqual(rest, "", said)
            self.assertEqual(steps[0][0], "claude", said)
            self.assertEqual((steps[0][1]["task"], steps[0][1].get("folder")), (task, folder), said)

    def test_what_does_not(self):
        for said in ("who is Claude Monet?", "what is Claude?", "siapa itu Claude Debussy?", "send it to the cloud", "upload this to the cloud", "kirim ini ke cloud", "play Claude Debussy",
                     "is it going to rain? any clouds?", "remind me to ask Claude about the car", "apa bedanya kamu dengan Claude?", "open Claude", "tell me about cloud storage", "give this to Anna"):
            steps, _ = commands.plan(said)
            self.assertFalse(steps and steps[0][0] == "claude", said)

    def test_an_order_to_claude_code_itself_is_only_words(self):
        for task, sent in (("/login now", "login now"), ("!rm -rf x", "rm -rf x"), ("--dangerously-skip-permissions", "dangerously-skip-permissions"), ("  # note", "note"), ("a\x1b[2Jb", "a[2Jb")):
            self.assertEqual(hand.clean(task), sent)

    def test_indonesian(self):
        self.assertIn("Claude", tongue.indonesian("Claude has it, in the terminal. It asks you there before it changes anything."))
        self.assertNotIn("terminal. It", tongue.indonesian("Claude has it, in the terminal. It asks you there before it changes anything."))


class Doing(unittest.TestCase):
    def setUp(self):
        self.asked, self.ran, self.yes = [], [], True
        bin_ = tempfile.TemporaryDirectory()
        self.addCleanup(bin_.cleanup)
        self.claude = os.path.join(bin_.name, "claude")
        open(self.claude, "w").close()
        os.chmod(self.claude, stat.S_IRWXU)
        path, os.environ["PATH"] = os.environ["PATH"], bin_.name
        self.addCleanup(os.environ.__setitem__, "PATH", path)
        self.project = os.path.join(os.path.expanduser("~"), "Projects", "shop")
        os.makedirs(self.project, exist_ok=True)

        async def confirm(title, detail):
            self.asked.append((title, detail))
            return self.yes

        async def run(*command, **more):
            self.ran.append(command)
            return ""
        self.box = tools.Tools(confirm, None, state.Settings(), run=run)

    def call(self, **args):
        return asyncio.run(self.box.call("claude", args))

    def test_it_asks_and_sends_what_it_showed(self):
        self.assertIn("Claude has it", self.call(task="fix the tests; $(reboot)", folder="shop"))
        title, detail = self.asked[0]
        self.assertIn("internet", title)
        self.assertIn("fix the tests; $(reboot)", detail)
        self.assertIn("~/Projects/shop", detail)
        command = self.ran[-1]
        self.assertEqual(command[-3:], (self.claude, "--", "fix the tests; $(reboot)"))
        self.assertEqual(command[command.index("--working-directory") + 1], os.path.realpath(self.project))

    def test_every_time(self):
        self.call(task="one")
        self.call(task="two")
        self.assertEqual(len(self.asked), 2)

    def test_a_no_sends_nothing(self):
        self.yes = False
        with self.assertRaises(tools.No):
            self.call(task="fix it", folder="shop")
        self.assertEqual(self.ran, [])

    def test_without_a_project_claude_sees_an_empty_folder(self):
        self.call(task="what is a monad")
        self.assertIn("only these words", self.asked[0][1])
        where = self.ran[-1][self.ran[-1].index("--working-directory") + 1]
        self.assertEqual(os.listdir(where), [])

    def test_it_starts_in_the_project_that_is_used(self):
        self.box.dev.last = self.project
        self.call(task="fix this bug")
        self.assertIn("Folder: ~/Projects/shop", self.asked[0][1])
        self.assertEqual(self.ran[-1][self.ran[-1].index("--working-directory") + 1], os.path.realpath(self.project))

    def test_the_home_folder_is_named_as_such(self):
        self.call(task="look", folder="~")
        self.assertIn("whole home folder", self.asked[0][1])

    def test_this_is_what_was_asked_before(self):
        self.box.wish = "write me a chess engine"
        self.call(task="")
        self.assertIn("write me a chess engine", self.asked[0][1])
        self.box.new_conversation()
        with self.assertRaisesRegex(ValueError, "What shall I ask"):
            self.call(task="")

    def test_no_such_folder_and_no_claude(self):
        with self.assertRaisesRegex(ValueError, "no folder"):
            self.call(task="x", folder="nowhere")
        os.remove(self.claude)
        with self.assertRaisesRegex(ValueError, "not installed"):
            self.call(task="x")
        self.assertEqual(self.asked, [])

    def test_the_language_model_is_not_told_of_it(self):
        self.assertNotIn("claude", [s["function"]["name"] for s in tools.schemas()])


if __name__ == "__main__":
    unittest.main()
