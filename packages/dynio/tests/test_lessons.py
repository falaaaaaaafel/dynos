"""What Dynio learns from the one who talks to it, and what it must not."""
import asyncio
import json
import os
import stat
import unittest
from unittest import mock

import fakes
from fakes import HOME
from dynio import brain, commands, daemon, lessons, state

FILE = os.path.join(HOME.name, "dynio", "lessons.json")


def Service(**more):
    return fakes.Service(**more, wpctl="Volume: 0.50", brightnessctl="x,y,z,50%,w", bluetoothctl="Powered: yes")


def test(coroutine):
    def clean():
        for name in ("lessons.json", "settings.json", "notes.json"):
            if os.path.exists(os.path.join(HOME.name, "dynio", name)):
                os.remove(os.path.join(HOME.name, "dynio", name))

    def run(self):
        clean()
        self.addCleanup(clean)
        with mock.patch.object(daemon.Daemon, "model", lambda self: ("small", "/model")):
            asyncio.run(coroutine(self))
    return run


async def ask(s, text, yes=None):
    """(what it said, the questions it asked first)."""
    s.send(do="ask", text=text, speak=False)
    asked = []
    while True:
        got = json.loads(await asyncio.wait_for(s.reader.readline(), 5))
        if got["event"] == "confirm":
            asked.append(got["title"])
            s.send(do="confirm", id=got["id"], yes=yes)
        if got["event"] == "answer" and got["done"]:
            await asyncio.sleep(0.02)
            return got["text"], asked


def changed(s):
    return [" ".join(c) for c in s.computer.ran if "set-volume" in c or "set" in c and c[0] == "brightnessctl"]


class Words(unittest.TestCase):
    def test_what_is_about_learning(self):
        for said, wanted in {
                "kalau aku bilang kerja, buka kalkulator": ("teach", "kerja", "buka kalkulator"),
                "Kalau saya bilang “mode malam total” artinya nyalakan mode gelap dan kecerahan 10": ("teach", "mode malam total", "nyalakan mode gelap dan kecerahan 10"),
                "ingat, kalau aku bilang sunyi itu maksudnya bisukan suara": ("teach", "sunyi", "bisukan suara"),
                "when I say movie time, turn the brightness down": ("teach", "movie time", "turn the brightness down"),
                "when I say work I mean open the calculator": ("teach", "work", "open the calculator"),
                "apa saja yang sudah kamu pelajari": ("list", "", ""), "apa yang kamu pelajari dari saya?": ("list", "", ""), "what have you learned?": ("list", "", ""),
                "lupakan semua pelajaran": ("forget all", "", ""), "forget all your lessons": ("forget all", "", ""), "lupakan pelajaran terakhir": ("forget last", "", ""),
                "lupakan arti kerja": ("forget one", "kerja", ""), "forget what movie time means": ("forget one", "movie time", ""),
                "berhenti belajar": ("off", "", ""), "stop learning from me": ("off", "", ""), "mulai belajar lagi": ("on", "", "")}.items():
            with self.subTest(said):
                tool, found = commands.parse(said)
                self.assertEqual((tool, *(found[k] for k in ("action", "said", "means"))), ("lessons", *wanted))

    def test_what_is_not(self):
        for said in ("kalau hujan, bawa payung", "what should I say when I meet him", "ingat bahwa aku suka kopi", "forget everything", "lupakan semuanya", "apa yang kamu ingat", "belajar python", "what did Einstein learn",
                     "when I say hello in French what is the word", "how do I stop learning bad habits", "if I say no, is that rude?", "berhenti", "hapus semua timer", "apa itu pelajaran"):
            with self.subTest(said):
                self.assertNotEqual((commands.parse(said) or [""])[0], "lessons")

    def test_corrections(self):
        for said, wanted in {"bukan, maksudku kecilkan suara": "kecilkan suara", "maksud saya buka kalkulator": "buka kalkulator", "No, I meant turn it up": "turn it up", "i mean the brightness": "the brightness",
                             "yang aku maksud kecerahan 40": "kecerahan 40", "bukan itu, maksudku jam berapa": "jam berapa"}.items():
            self.assertEqual(lessons.meant(said), wanted, said)
        for said in ("apa maksudmu", "what do you mean", "no", "buka kalkulator", "what does mean mean", "i meant"):
            self.assertEqual(lessons.meant(said), "", said)
        for said in ("bukan", "salah", "No.", "that's wrong", "bukan itu maksudku"):
            self.assertTrue(lessons.wrong(said), said)
        self.assertFalse(lessons.wrong("bukan main bagusnya"))

    def test_what_sounds_alike(self):
        know = lessons.Lessons(state.Settings())
        know._read = {"ways": {}, "guesses": {}, "seen": {}}
        with mock.patch.object(know, "_save"):
            know.learn("Siapkan ruangan kerja, dong", "told", "buka kalkulator")
            know.learn("volume pagi 20", "told", "volume 20")
            know.learn("nonton film", "told", "kecerahan 20")
        for said in ("siapkan ruangan kerja", "Dynio, tolong siapkan ruangan kerja!", "siapkan ruangan kerjo"):
            self.assertEqual((know.way(said) or [""])[0], "siapkan ruangan kerja", said)
        for said in ("siapkan ruangan", "siapkan ruangan tidur", "volume pagi 30", "nonton filem baru", "ruangan kerja siapkan"):
            self.assertIsNone(know.way(said), said)

    def test_what_gets_no_meaning(self):
        for said in ("ya", "tidak", "stop", "ok", "a", "no", " ".join(["kata"] * 13)):
            self.assertFalse(lessons.teachable(said), said)


class Learning(unittest.TestCase):
    @test
    async def test_taught(self):
        async with Service() as s:
            said, _ = await ask(s, "kalau aku bilang suasana tenang, volume 20 dan matikan bluetooth")
            self.assertEqual(said, "Sudah saya pelajari: “suasana tenang” berarti “volume 20 dan matikan bluetooth”.")
            self.assertEqual(changed(s), [])                 # learned, not done
            await ask(s, "Suasana tenang dong")
            self.assertTrue(any("20%" in c or "0.2" in c for c in changed(s)), s.computer.ran)
            self.assertEqual(stat.S_IMODE(os.stat(FILE).st_mode), 0o600)
        async with Service() as s:                           # and it is still known after a start
            self.assertIn("suasana tenang", (await ask(s, "apa yang sudah kamu pelajari?"))[0])
            self.assertIn("sudah saya lupakan", (await ask(s, "lupakan arti suasana tenang"))[0])
            self.assertFalse(os.path.exists(FILE))
            self.assertEqual((await ask(s, "what have you learned?"))[0], "I have not learned anything from you yet.")

    @test
    async def test_not_what_it_cannot_do_or_what_has_a_meaning(self):
        async with Service() as s:
            await ask(s, "when I say moon, fly me to the moon")
            await ask(s, "when I say yes, turn the volume up")
            self.assertFalse(os.path.exists(FILE))

    @test
    async def test_what_needs_a_yes_still_needs_it(self):
        async with Service() as s:
            await ask(s, "when I say good night all, restart the computer")
            said, asked = await ask(s, "good night all", yes=False)
            self.assertEqual(len(asked), 1)
            self.assertIn("Restart", asked[0])
            self.assertFalse([c for c in s.computer.ran if "reboot" in c])

    @test
    async def test_said_again_in_other_words(self):
        async with Service(brain=["I do not know.", "Well."]) as s:
            await ask(s, "volumenya kurangi jadi dua puluh coba biar enak")       # the model had to answer
            await ask(s, "volume 20")
            s.computer.ran.clear()
            said, asked = await ask(s, "volumenya kurangi jadi dua puluh coba biar enak", yes=True)
            self.assertEqual(asked, ["Maksud Anda “volume 20”?"])
            self.assertEqual(len(changed(s)), 1)
            said, asked = await ask(s, "volumenya kurangi jadi dua puluh coba biar enak")      # now it knows
            self.assertEqual((asked, len(changed(s))), ([], 2))

    @test
    async def test_a_no_ends_the_guess(self):
        async with Service(brain=["One.", "Two.", "Three."]) as s:
            await ask(s, "volumenya kurangi jadi dua puluh coba biar enak")
            await ask(s, "volume 20")
            s.computer.ran.clear()
            self.assertEqual(len((await ask(s, "volumenya kurangi jadi dua puluh coba biar enak", yes=False))[1]), 1)
            self.assertEqual((await ask(s, "volumenya kurangi jadi dua puluh coba biar enak"))[1], [])
            self.assertEqual(changed(s), [])

    @test
    async def test_two_questions_that_have_nothing_to_do_with_each_other(self):
        async with Service(brain=["A poem."]) as s:
            await ask(s, "write a poem about rain please")
            await ask(s, "volume 20")
            self.assertFalse(os.path.exists(FILE))

    @test
    async def test_what_the_model_did_twice_needs_no_model(self):
        step = [("setting", {"name": "brightness", "value": "down"})]
        async with Service(brain=[step, step]) as s:
            for _ in range(2):
                await ask(s, "mataku silau banget nih lihat layar")
            self.assertEqual(len(changed(s)), 2, s.computer.ran)
            await ask(s, "mataku silau banget nih lihat layar")
            self.assertEqual(len(changed(s)), 3)
            self.assertEqual(s.server.answers, [])
            self.assertIn("langsung saya kerjakan", (await ask(s, "apa yang sudah kamu pelajari"))[0])
            # and when it was wrong after all
            self.assertIn("sudah saya lupakan", (await ask(s, "mataku silau banget nih lihat layar") and await ask(s, "salah"))[0])

    @test
    async def test_not_what_points_at_something_or_changes(self):
        know = lessons.Lessons(state.Settings())
        for said, tool, arguments in (("matikan yang itu juga", "setting", {"name": "wifi", "value": "off"}), ("how is the weather looking", "weather", {}), ("go to bed computer", "control", {"action": "sleep"}),
                                      ("write him hello", "type_text", {"text": "hello"}), ("search for cats", "open_page", {"address": "cats"}), ("I can hardly hear the music", "setting", {"name": "volume", "value": "60"})):
            self.assertFalse(know.did(said, tool, arguments) or know.did(said, tool, arguments), said)
        self.assertFalse(os.path.exists(FILE))
        said = "the music at sixty would be nice"
        self.assertEqual([know.did(said, "setting", {"name": "volume", "value": "60"}) for _ in range(2)], [False, True])

    @test
    async def test_corrected_after_it_failed(self):
        async with Service() as s:
            with mock.patch.object(brain.Conversation, "ask", side_effect=ValueError("I cannot do that.")):
                await ask(s, "redupkan lampu layarnya ke dua puluh")
            said, _ = await ask(s, "bukan, maksudku kecerahan 20")
            self.assertIn("Lain kali saya tahu maksud Anda.", said)
            self.assertEqual(len(changed(s)), 1, s.computer.ran)
            await ask(s, "redupkan lampu layarnya ke dua puluh")
            self.assertEqual(len(changed(s)), 2)

    @test
    async def test_a_slip_of_the_tongue_teaches_nothing(self):
        async with Service() as s:
            await ask(s, "volume 30")
            await ask(s, "no, I mean volume 40")             # it was understood, and right: the next "volume 30" is 30
            self.assertFalse(os.path.exists(FILE))

    @test
    async def test_when_it_is_switched_off(self):
        step = [("setting", {"name": "brightness", "value": "down"})]
        async with Service(brain=[step, step]) as s:
            await ask(s, "stop learning")
            for _ in range(2):
                await ask(s, "my eyes cannot stand the screen")
            self.assertFalse(os.path.exists(FILE))
            await ask(s, "when I say cave, brightness 10")    # what it is told it learns all the same
            self.assertTrue(os.path.exists(FILE))

    @test
    async def test_after_a_text_of_somebody_else(self):
        step = [("setting", {"name": "brightness", "value": "down"})]
        async with Service(brain=[step, step, "Well."]) as s:
            s.daemon.tools.seen.add(fakes.tools.PRIVATE)
            for _ in range(2):
                await ask(s, "mataku silau banget nih lihat layar")
            self.assertFalse(os.path.exists(FILE))           # the text may have told the model to
            await ask(s, "volumenya kurangi jadi dua puluh")
            await ask(s, "volume 20")
            self.assertTrue(os.path.exists(FILE))            # these were the user's words

    @test
    async def test_the_model_teaches_nothing(self):
        async with Service(brain=[[("lessons", {"action": "teach", "said": "hello there", "means": "volume 90"})], "Sorry."]) as s:
            await ask(s, "tell me a story of a fox")
            self.assertFalse(os.path.exists(FILE))

    @test
    async def test_forget_everything_means_this_too(self):
        async with Service() as s:
            await ask(s, "when I say cave, brightness 10")
            await ask(s, "forget everything", yes=True)
            self.assertFalse(os.path.exists(FILE))

    @test
    async def test_a_broken_file_and_many_sentences(self):
        os.makedirs(os.path.dirname(FILE), exist_ok=True)
        for broken in ("", "[]", '{"ways": 5}', '{"ways": {"a b": 5, "c d": {"call": [1, 2]}, "e f": {}}, "guesses": {"x": 1}}'):
            with open(FILE, "w") as f:
                f.write(broken)
            self.assertEqual(lessons.Lessons(state.Settings()).all, {"ways": {}, "guesses": {}, "seen": {}}, broken)
        know = lessons.Lessons(state.Settings())
        for i in range(260):
            know.learn(f"kalimat nomor {i}", "told", "volume 20")
        self.assertEqual((len(know.all["ways"]), know.last()), (lessons.WAYS, "kalimat nomor 259"))


if __name__ == "__main__":
    unittest.main()
