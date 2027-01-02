"""Dictation and texts that are rewritten: what the desktop gets, and that nothing else happens."""
import asyncio
import unittest
from unittest import mock

from fakes import Service
from dynio import brain

MODEL = mock.patch.multiple(brain, choose=lambda wish: "small", path_of=lambda name: "/m.gguf")


def test(coroutine):
    return lambda self: asyncio.run(coroutine(self))


class Dictation(unittest.TestCase):
    @test
    async def test_held_it_hears_until_the_key_is_let_go(self):
        async with Service(ears=["Dear Rina,\n the report  is ready."]) as s:
            s.send(do="dictate", phase="down")
            got = await s.until("dictation", state="listening")
            await asyncio.sleep(0.4)
            s.send(do="dictate", phase="up")
            got += await s.until("dictation", state="idle")
            self.assertEqual([e["text"] for e in got if e["event"] == "dictated"], ["Dear Rina, the report is ready."])
            self.assertFalse([e for e in got if e["event"] in ("answer", "error", "state")], "it is text, not a question")
            self.assertEqual((s.mouth.said, s.computer.ran, s.server.seen), ([], [], []))

    @test
    async def test_tapped_it_hears_until_it_is_quiet(self):
        async with Service(ears=["Turn off the computer"]) as s:
            s.send(do="dictate", phase="down")
            s.send(do="dictate", phase="up")
            got = await s.until("dictation", state="idle")
            self.assertEqual([e["text"] for e in got if e["event"] == "dictated"], ["Turn off the computer"])
            self.assertEqual(s.computer.ran, [])

    @test
    async def test_a_key_that_is_never_let_go_does_not_listen_for_long(self):
        async with Service(ears=["Dear Rina"]) as s:
            with mock.patch("dynio.daemon.NOTHING", 0.3):
                s.send(do="dictate", phase="down")
                got = await asyncio.wait_for(s.until("dictation", state="idle"), 5)
                self.assertEqual([e["text"] for e in got if e["event"] == "dictated"], ["Dear Rina"])

    @test
    async def test_silence_is_no_text_and_the_next_call_is_a_conversation(self):
        async with Service(ears=[None, "what time is it"]) as s:
            with mock.patch("dynio.daemon.NOTHING", 0.3):
                s.send(do="dictate", phase="down")
                s.send(do="dictate", phase="up")
                got = await s.until("dictation", state="idle")
                self.assertFalse([e for e in got if e["event"] == "dictated"])
                s.send(do="listen")
                self.assertTrue((await s.until("answer", done=True))[-1]["text"])

    @test
    async def test_a_cancelled_one_writes_nothing(self):
        async with Service(ears=["secret"]) as s:
            s.send(do="dictate", phase="down")
            await s.until("dictation", state="listening")
            s.send(do="cancel")
            got = await s.until("dictation", state="idle")
            self.assertFalse([e for e in got if e["event"] == "dictated"])
            s.send(do="state")
            self.assertEqual((await s.until("state"))[-1]["state"], "idle")


class Rewriting(unittest.TestCase):
    @test
    async def test_the_model_only_writes_and_goes(self):
        with MODEL:
            async with Service(brain=["<text>The report is ready.</text>"]) as s:
                s.send(do="rewrite", how="fix", text="Teh report are ready")
                got = (await s.until("rewritten"))[-1]
                self.assertEqual((got["text"], got["error"], got["how"]), ("The report is ready.", "", "fix"))
                await asyncio.sleep(0.05)
                self.assertIs(s.server.hands, False)
                self.assertEqual(s.server.stopped, 1)
                self.assertIn("Teh report are ready", s.server.seen[0][1]["content"])

    @test
    async def test_the_model_of_a_conversation_stays(self):
        with MODEL:
            async with Service(brain=["x"]) as s:
                s.server.process = object()
                s.send(do="rewrite", how="shorten", text="y")
                await s.until("rewritten")
                await asyncio.sleep(0.05)
                self.assertEqual(s.server.stopped, 0)
                s.server.process = None

    @test
    async def test_without_a_model_it_says_so(self):
        async with Service() as s:
            s.send(do="rewrite", how="english", text="halo")
            self.assertIn("language model", (await s.until("rewritten"))[-1]["error"])

    @test
    async def test_what_cannot_be_done(self):
        async with Service() as s:
            for message in ({"how": "poem", "text": "a"}, {"how": "fix", "text": " "}, {"how": "fix", "text": "a" * (brain.LONGEST + 1)}):
                s.send(do="rewrite", **message)
                self.assertTrue((await s.until("error"))[-1]["text"])


if __name__ == "__main__":
    unittest.main()
