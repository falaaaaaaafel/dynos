"""What people ask, in their own words: the questions that need no language model, and those that do."""
import unittest
from datetime import datetime
from unittest import mock

import fakes  # noqa: F401
from dynio import asks, commands, times, tongue

NOW = datetime(2027, 1, 2, 15, 0)            # a Saturday
APPS = {"firefox", "calculator", "spotify", "vault"}


def app(name):
    return name.lower() in APPS


def plan(text, last=None):
    return commands.plan(text, app, NOW, last)


def does(text, last=None):
    steps, rest = plan(text, last)
    return None if rest else steps


class Questions(unittest.TestCase):
    def hold(self, cases):
        for text, tool, arguments in cases:
            with self.subTest(text):
                self.assertEqual(does(text), [(tool, arguments)])

    def test_about_this_computer(self):
        self.hold([(t, "now", {"what": w}) for t, w in (
            ("how much disk space is left?", "disk"), ("sisa penyimpanan berapa?", "disk"), ("masih ada ruang kosong berapa di laptop saya", "disk"), ("how much RAM is being used", "memory"),
            ("RAM kepakai berapa", "memory"), ("which wifi am I connected to?", "network"), ("lagi konek ke wifi apa?", "network"), ("what song is this?", "playing"), ("ini lagu apa ya", "playing"),
            ("how long will my battery last?", "battery"), ("baterai tinggal berapa persen", "battery"))])

    def test_the_same_words_about_something_else_are_not(self):
        for text in ("what is RAM", "apa itu hujan", "how much RAM does a cat need", "why is my wifi slow", "kenapa wifi saya lambat", "the battery of my novel's hero is empty", "what is a battery",
                     "turn off the lights in my novel", "play music and movies", "it's raining men", "kalau hujan, tutup vault", "send me the weather report by Budi", "what is rain"):
            with self.subTest(text):
                steps, rest = plan(text)
                self.assertTrue(rest, steps)

    def test_prayers_and_feasts(self):
        self.hold([(t, "islamic", a) for t, a in (
            ("jam berapa maghrib hari ini?", {"what": "maghrib", "day": "today"}), ("buka puasa jam berapa", {"what": "maghrib"}), ("when is the next prayer", {"what": "next prayer"}), ("jadwal sholat besok", {"what": "prayers", "day": "tomorrow"}),
            ("kapan lebaran?", {"what": "eid al-fitr"}), ("how many days until Ramadan", {"what": "ramadan"}), ("tanggal hijriah hari ini", {"what": "date"}), ("kalau ashar jam berapa", {"what": "asr"}))])

    def test_the_weather(self):
        self.hold([(t, "weather", a) for t, a in (
            ("besok hujan nggak?", {"place": "", "day": "tomorrow", "about": "rain"}), ("do I need an umbrella today", {"place": "", "day": "today", "about": "rain"}), ("weather on friday in Oslo", {"place": "oslo", "day": "friday"}),
            ("is it cold in Moscow", {"place": "moscow", "day": "now"}), ("what about the weather", {"place": "", "day": "now"}))])

    def test_days(self):
        self.hold([("besok hari apa", "dates", {"start": "2027-01-02", "days": 1}), ("3 minggu lagi tanggal berapa", "dates", {"start": "2027-01-02", "days": 21}), ("17 agustus hari apa", "dates", {"start": "2027-08-17"}),
                   ("when is christmas", "dates", {"start": "2027-12-25"}), ("kapan natal", "dates", {"start": "2027-12-25"})])

    def test_pages_folders_and_files(self):
        self.hold([("buka youtube", "open_page", {"address": "https://www.youtube.com"}), ("google translate", "open_page", {"address": "https://translate.google.com"}), ("search the web for cheap flights to Bali", "open_page", {"address": "cheap flights to Bali"}),
                   ("play Tulus on youtube", "open_page", {"address": "https://www.youtube.com/results?search_query=Tulus"}), ("buka folder download", "open_file", {"path": "~/Downloads"}),
                   ("where is my budget file?", "files", {"name": "budget"}), ("open my thesis, it's called skripsi", "files", {"name": "skripsi", "open": "yes"}), ("buka spotify", "open_app", {"name": "spotify"})])

    def test_as_people_say_it(self):
        self.hold([("volumenya mentokin dong", "setting", {"name": "volume", "value": "100"}), ("gelap banget nih layarnya", "setting", {"name": "brightness", "value": "up"}), ("make everything quiet", "setting", {"name": "do not disturb", "value": "on"}),
                   ("balik ke lagu sebelumnya", "control", {"action": "previous"}), ("play the next one", "control", {"action": "next"}), ("is my laptop charging?", "now", {"what": "battery"}), ("close this window", "close_app", {"name": "this window"}),
                   ("what's 18% tip on 65 dollars?", "calculate", {"expression": "18% of 65"}), ("kalau gaji 8 juta dipotong 5 persen jadi berapa?", "calculate", {"expression": "8000000 - 5%"})])

    def test_small_talk_and_what_it_cannot(self):
        self.hold([(t, "talk", {"about": a}) for t, a in (
            ("kamu bisa apa aja?", "what can you do"), ("what can you do", "what can you do"), ("can you hear me?", "here"), ("tell me about yourself", "who are you"), ("makasih ya", "thanks"), ("apa kabar?", "how are you"), ("buka yang kemarin itu", "which"), ("open the one from yesterday", "which"), ("selamat pagi", "good morning"),
            ("send a WhatsApp message to my mum that I'm late", "no messages"), ("telepon ibu", "no calls"), ("pesankan gojek ke bandara", "no orders"), ("berapa saldo rekening saya", "no money"), ("nyalakan lampu kamar", "no house"))])

    def test_every_answer_exists(self):
        from dynio import tools
        self.assertEqual({*asks.TALK, *("no " + c for c in asks.CANNOT)}, set(tools.TALK))

    def test_repeating_reminders(self):
        self.hold([(t, "remind", {"text": what, "at": at, "repeat": often}) for t, what, at, often in (
            ("ingatkan saya setiap hari jam 7 minum obat", "minum obat", "2027-01-03T07:00:00", "daily"), ("remind me every weekday at 8:30 to leave for work", "leave for work", "2027-01-04T08:30:00", "weekdays"),
            ("ingatkan saya setiap senin jam 8 rapat tim", "rapat tim", "2027-01-04T08:00:00", "weekly"), ("remind me every month on the 1st to pay rent", "pay rent", "2027-02-01T09:00:00", "monthly"), ("set a daily alarm at 5 am", "", "2027-01-03T05:00:00", "daily"))])
        self.assertEqual(does("ingetin gue 15 menit lagi matiin kompor"), [("remind", {"text": "matiin kompor", "at": "2027-01-02T15:15:00"})])
        self.assertEqual(does("besok bangunin aku jam 5 subuh ya"), [("remind", {"text": "", "at": "2027-01-03T05:00:00"})])
        self.assertEqual(does("remind me to call every client tomorrow"), [("remind", {"text": "call every client", "at": "2027-01-03T09:00:00"})])

    def test_several_wishes(self):
        self.assertEqual(does("pasang timer 10 menit sama matikan wifi"), [("remind", {"text": "", "at": "2027-01-02T15:10:00"}), ("setting", {"name": "wifi", "value": "off"})])
        self.assertEqual(does("what time is it in Mecca and what is the weather there"), [("time_in", {"place": "mecca"}), ("weather", {"place": "mecca", "day": "now"})])
        self.assertEqual(plan("set the volume to 20 and write me a poem about the sea"), ([("setting", {"name": "volume", "value": "20"})], "write me a poem about the sea"))
        # Nothing is done when what follows may belong to it.
        self.assertEqual(plan("remind me to buy bread and write a long letter to Ana")[0], [])

    def test_follow_ups(self):
        for text, last, expected in (
                ("lagi dong", ("setting", {"name": "volume", "value": "down"}, ""), ("setting", {"name": "volume", "value": "down"})),
                ("more", ("setting", {"name": "brightness", "value": "40"}, ""), ("setting", {"name": "brightness", "value": "up"})),
                ("turn it back on", ("setting", {"name": "wifi", "value": "off"}, ""), ("setting", {"name": "wifi", "value": "on"})),
                ("kalau besok?", ("weather", {"place": "oslo", "day": "now"}, ""), ("weather", {"place": "oslo", "day": "tomorrow"})),
                ("and in Paris?", ("weather", {"place": "oslo", "day": "now"}, ""), ("weather", {"place": "paris", "day": "now"})),
                ("how about London", ("time_in", {"place": "tokyo"}, ""), ("time_in", {"place": "london"})),
                ("kalau isya?", ("islamic", {"what": "maghrib"}, ""), ("islamic", {"what": "isha"})),
                ("close it", ("open_app", {"name": "vault"}, ""), ("close_app", {"name": "vault"})),
                ("buka", ("files", {"name": "skripsi"}, ""), ("files", {"name": "skripsi", "open": "yes"})),
                ("batalkan yang tadi", ("remind", {"text": "", "at": "x"}, ""), ("reminders", {"action": "cancel", "which": "last"})),
                ("kali 2", ("calculate", {"expression": "12*12"}, "12*12 = 144"), ("calculate", {"expression": "144 * 2"}))):
            with self.subTest(text):
                self.assertEqual(does(text, last), [expected])
                self.assertNotEqual(does(text), [expected])              # without the sentence before, it means nothing


class Topics(unittest.TestCase):
    def test_what_an_encyclopedia_knows(self):
        for text, topic, whole in (("Who was Marie Curie?", "Marie Curie", True), ("apa itu fotosintesis?", "fotosintesis", True), ("siapa penemu lampu", "penemu lampu", True), ("who wrote Laskar Pelangi?", "Laskar Pelangi novel", False),
                                   ("what's the meaning of serendipity", "serendipity", True), ("what is the capital of Australia?", "capital Australia", True)):
            with self.subTest(text):
                found = asks.topic(text)
                self.assertEqual(found and found[0].lower(), topic.lower())
                self.assertEqual(found[1], whole)

    def test_what_it_does_not(self):
        for text in ("what should I cook tonight", "apa nama bukuku", "who is my boss", "what is this", "what is 5 times 7", "what does gemütlich mean", "bahasa Inggrisnya kucing apa", "write me a poem", "siapa saya"):
            with self.subTest(text):
                self.assertIsNone(asks.topic(text))

    def test_what_has_to_be_read_first(self):
        for text, source in (("berapa total yang harus dibayar di layar?", "screen"), ("what does this error mean?", "screen"), ("ada tulisan apa di layar", "screen"), ("apa yang saya salin tadi", "clipboard"), ("translate what I copied into Indonesian", "clipboard"),
                             ("ringkas teks yang saya pilih", "selection"), ("how do I clean my screen", ""), ("make the text on my screen bigger", ""), ("open the file on my screen", ""), ("there is an error in my code", ""), ("apa kopi yang enak", ""), ("who was the first man on the moon", "")):
            with self.subTest(text):
                self.assertEqual(asks.source(text), source)


class Times(unittest.TestCase):
    def test_moments(self):
        for text, at, rest in (("call the bank on monday at 2 pm", "2027-01-04T14:00", "call the bank"), ("besok jam setengah 6 pagi lari", "2027-01-03T05:30", "lari"), ("at 5 to go", "2027-01-02T17:00", "go"), ("in 90 minutes", "2027-01-02T16:30", ""),
                               ("nanti malam jam 8 telepon", "2027-01-02T20:00", "telepon"), ("the cake in 20 minutes", "2027-01-02T15:20", "the cake"), ("lusa", "2027-01-04T09:00", ""), ("at quarter past 7 in the evening", "2027-01-02T19:15", ""),
                               ("tanggal 17 agustus upacara", "2027-08-17T09:00", "upacara"), ("at noon tomorrow", "2027-01-03T12:00", "")):
            with self.subTest(text):
                when, left = times.find(text, NOW)
                self.assertEqual((when.isoformat(timespec="minutes"), left), (at, rest))

    def test_no_moment(self):
        for text in ("buy bread", "at 30", "room 12"):
            self.assertIsNone(times.find(text, NOW)[0], text)
        self.assertIsNone(times.day("the best day", NOW))


class Places(unittest.TestCase):
    def test_the_best_known_place_of_a_name(self):
        from dynio import facts
        found = {"results": [{"name": "Bāli", "country_code": "IN", "population": 296973}, {"name": "Bali", "country_code": "ID", "population": 4225384}, {"name": "Balikpapan", "country_code": "ID", "population": 9 * 10 ** 6}, {"name": "Bali", "country_code": "CM"}]}
        with mock.patch.object(facts, "_query", lambda *a, **k: found):
            self.assertEqual([facts._place(name)["country_code"] for name in ("bali", "Bali, CM", "Bali, IN")], ["ID", "CM", "IN"])
        with mock.patch.object(facts, "_query", lambda *a, **k: {"results": [{"name": "Saint Petersburg"}, {"name": "Petersburg"}]}):
            self.assertEqual(facts._place("Sankt Petersburg")["name"], "Saint Petersburg")


class Tongue(unittest.TestCase):
    def test_the_language_of_a_question(self):
        for text, language in (("nyalain mode gelap", "id"), ("turn on dark mode", "en"), ("apa password wifi saya", "id"), ("berapa hari lagi lebaran", "id"), ("what's the time", "en"), ("quelle heure est-il maintenant", "")):
            self.assertEqual(tongue.language(text, ""), language, text)
        self.assertEqual((tongue.language("Spotify", "id"), tongue.language("Spotify", "en")), ("id", "en"))

    def test_its_own_sentences(self):
        for english, indonesian in (("The volume is at 60 percent.", "Volume 60 persen."), ("Opening Vault.", "Membuka Vault."), ("The window is closing.", "Jendelanya ditutup."), ("I cannot make calls.", "Saya tidak bisa menelepon."),
                                    ("I will remind you every Monday at 08:00: rapat tim.", "Saya ingatkan setiap Senin pukul 08:00: rapat tim."), ("Nothing that is known here.", "Nothing that is known here.")):
            self.assertEqual(tongue.indonesian(english), indonesian)

    def test_everything_it_says_about_itself_is_there(self):
        from dynio import tools
        for about, text in tools.TALK.items():
            self.assertNotEqual(tongue.indonesian(text), text, about)


if __name__ == "__main__":
    unittest.main()
