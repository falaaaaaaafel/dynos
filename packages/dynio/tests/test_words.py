"""The voices, what is said aloud, and the sums and dates that must be exact."""
import math
import unittest
from datetime import date, datetime
from fractions import Fraction
from unittest import mock

import fakes  # noqa: F401  (keeps the tests out of the real home folder)
from dynio import audio, facts, speech, state, voices


class Voices(unittest.TestCase):
    def test_eight_unique_and_mostly_female(self):
        self.assertEqual(len(voices.VOICES), 8)
        self.assertEqual(sum(v.gender == "female" for v in voices.VOICES), 5)
        for part in (lambda v: v.name, lambda v: v.about, lambda v: tuple(sorted(v.mix.items()))):
            self.assertEqual(len({part(v) for v in voices.VOICES}), 8)

    def test_all_british_and_none_a_single_source(self):
        for v in voices.VOICES:
            self.assertAlmostEqual(sum(v.mix.values()), 1)
            self.assertGreaterEqual(sum(share for base, share in v.mix.items() if base[0] == "b"), 0.6, v.name)
            self.assertGreaterEqual(len(v.mix), 2, v.name)
            self.assertEqual({base[1] for base in v.mix}, {v.gender[0]}, v.name)

    def test_find(self):
        self.assertEqual(voices.find(" meitna ").name, "Meitna")
        self.assertIsNone(voices.find("Newton"))


class Speech(unittest.TestCase):
    def sentences(self, text, size):
        s, out = speech.Sentences(), []
        for i in range(0, len(text), size):
            out += s.add(text[i:i + size])
        return out + s.end()

    def test_the_same_whatever_the_pieces(self):
        text = "Dr. Curie was born in 1867. Pi is 3.14159, e.g. for a circle! Is that so? Yes"
        want = ["Dr. Curie was born in 1867.", "Pi is 3.14159, e.g. for a circle!", "Is that so?", "Yes"]
        for size in (1, 2, 3, 7, 200):
            self.assertEqual(self.sentences(text, size), want, size)

    def test_a_sentence_is_ready_before_the_answer_ends(self):
        s = speech.Sentences()
        self.assertEqual(s.add("It is five. And"), ["It is five."])

    def test_the_first_words_do_not_wait_for_a_long_sentence(self):
        text = "The sky is blue because sunlight scatters in the air, and blue scatters most, by far. Red goes on, straight ahead, for a long way."
        want = ["The sky is blue because sunlight scatters in the air,", "and blue scatters most, by far.", "Red goes on, straight ahead, for a long way."]
        for size in (1, 7, 200):
            self.assertEqual(self.sentences(text, size), want, size)
        self.assertEqual(self.sentences("Yes, of course, I will. Now, the rest of this answer, it is long.", 3), ["Yes, of course, I will.", "Now, the rest of this answer, it is long."])

    def test_code_is_not_read_out(self):
        self.assertEqual(self.sentences("Try this:\n```\nrm -rf x. y.\n```\nThat is all.", 5), ["Try this:", "That is all."])

    def test_plain_words(self):
        for text, want in (("It costs £1,250.", "It costs 1250 pounds."), ("**Yes**, 21 °C and 80%", "Yes, 21 degrees Celsius and 80 percent"),
                           ("See [the page](https://a.org/b?c)", "See the page"), ("https://www.bbc.co.uk/news/1", "bbc.co.uk"), ("- wind 9 km/h", "wind 9 kilometres per hour"),
                           ("17 * 23 = 391", "17 times 23 is 391"), ("(9 − 3) ÷ 2 × 4 = 12", "(9 minus 3) divided by 2 times 4 is 12"), ("−5 + 2^3 = 3", "minus 5 + 2 to the power of 3 is 3"), ("(9 - 3) / 2 = 3", "(9 minus 3) divided by 2 is 3"), ("pages 3–5", "pages 3 to 5"), ("It is: また明日 (mata ashita). Café über alles", "It is: (mata ashita). Café über alles"), ("감사합니다", ""), ("Rp 50.000", "50.000 rupiah")):
            self.assertEqual(speech.plain(text), want)

    def test_long_sentences_are_cut_at_pauses(self):
        long = "This goes on, " * 60
        parts = speech.pieces(long)
        self.assertTrue(all(len(p) <= speech.LONGEST for p in parts))
        self.assertEqual(" ".join(parts), long.strip())
        self.assertTrue(all(p.endswith(",") for p in parts))

    def test_british_letters(self):
        self.assertEqual(speech.kokoro_letters("ɡˈə^ʊ hˈə^ʊm"), "ɡˈQ hˈQm")
        self.assertEqual(speech.kokoro_letters("a^ɪɐm sˈɒɹi\n"), "I æm sˈɒɹi")
        self.assertEqual(speech.phonemes("Yes, no.", {"Yes": "jˈɛs\n", "no": "nˈə^ʊ\n"}.get), "jˈɛs, nˈQ.")


class Sound(unittest.TestCase):
    def test_loudness_follows_the_decibel(self):
        """The rms of a sine is its peak over the square root of two; ten times less power is ten decibels down."""
        def sine(decibels):
            peak = 32767 * 10 ** (decibels / 20) * math.sqrt(2)
            return audio.array.array("h", (int(peak * math.sin(2 * math.pi * 440 * n / 16000)) for n in range(1600))).tobytes()
        middle = (audio.QUIET + audio.LOUD) / 2
        for level, want in ((audio.QUIET, 0), (middle, 0.5), (audio.LOUD, 1)):
            self.assertAlmostEqual(audio.loudness(sine(level)), want, delta=0.02)
        self.assertEqual((audio.loudness(b"\0\0" * 512), audio.loudness(b"")), (0, 0))

    def test_the_chime_rings_like_a_bar(self):
        """The tones of a free bar are the squares of the roots of cos(x) cosh(x) = 1 (Euler-Bernoulli)."""
        def root(low, high):
            f = lambda x: math.cos(x) - 1 / math.cosh(x)
            for _ in range(60):
                middle = (low + high) / 2
                low, high = (middle, high) if f(low) * f(middle) > 0 else (low, middle)
            return low
        roots = [root(4, 5.5), root(7, 9), root(10, 12)]
        self.assertAlmostEqual((roots[1] / roots[0]) ** 2, 2.756, delta=0.001)
        self.assertAlmostEqual((roots[2] / roots[0]) ** 2, 5.404, delta=0.001)
        wave = audio.array.array("h", audio.chime(600.0, decay=16.0, length=0.4))
        size = lambda t: max(abs(x) for x in wave[int(t * audio.SPEAK):int((t + 0.01) * audio.SPEAK)])
        self.assertAlmostEqual(math.log(size(0.15) / size(0.25)) / 0.1, 16, delta=1)      # x(t) falls as e^(-16 t)
        self.assertLess(max(map(abs, wave)), 32767 * 0.25)


class Sums(unittest.TestCase):
    def test_exact(self):
        for text, want in (("17 * 23", "391"), ("0.1 + 0.2", "0.3"), ("15% of 80", "12"), ("15 % of 80", "12"), ("80 + 20%", "96"), ("80 - 12.5%", "70"), ("2^10", "1,024"), ("sqrt(2)", "1.414213562"),
                           ("1/3", "0.3333333333"), ("1,250.50 * 3", "3,751.5"), ("-3 + 5", "2"), ("(2+3)*4", "20"), ("sin(30)", "0.5"), ("10 // 3", "3"), ("2 ** 0.5", "1.414213562")):
            self.assertEqual(facts.calculate(text).split(" = ")[1], want, text)
        self.assertEqual(facts.calculate("(17 - 2) * 4 / 2 ** 2"), "(17 − 2) × 4 ÷ 2^2 = 15")

    def test_refused(self):
        for text in ("9**9**9", "10/0", "__import__('os')", "a + 1", "().__class__", "1 if 1 else 2", "x" * 400, "", "2**99999", "'a'*9", "sqrt(-1)", "ln(0)", "(" * 200):
            with self.subTest(text[:20]), self.assertRaises((facts.Unknown, ValueError)):
                facts.calculate(text)

    def test_units(self):
        """Every unit is defined by international agreement, so these are exact before rounding."""
        for text, want in (("5 miles in km", "5 miles = 8.04672 kilometres"), ("1 foot in cm", "1 foot = 30.48 centimetres"), ("3 pints in litres", "3 pints = 1.70478 litres (imperial)"),
                           ("60 mph in km/h", "60 miles per hour = 96.5606 km/h"), ("12 stone in kg", "12 stone = 76.2035 kilograms"), ("70 degrees fahrenheit to celsius", "70 °F = 21.11 °C"),
                           ("-40 C to F", "-40 °C = -40 °F"), ("0 K in celsius", "0 K = -273.15 °C"), ("1 kWh in kJ", "1 kilowatt hour = 3,600 kilojoules"), ("1 atm in hPa", "1 atmosphere = 1,013.25 hectopascals"),
                           ("1 nautical mile in m", "1 nautical mile = 1,852 metres"), ("2 jam in menit", "2 hours = 120 minutes")):
            self.assertEqual(facts.calculate(text), want)
        with self.assertRaises(facts.Unknown):
            facts.calculate("7 bananas in kg")

    def test_there_and_back(self):
        for kind, table in facts.UNITS.items():
            for a, (one, _) in table.items():
                for b, (other, _) in table.items():
                    self.assertEqual(Fraction(7) * Fraction(one) / Fraction(other) * Fraction(other) / Fraction(one), 7, (kind, a, b))

    def test_money_names_its_source_and_day(self):
        page = "<Cube time='2026-12-29'><Cube currency='USD' rate='1.0662'/><Cube currency='IDR' rate='19694.42'/><Cube currency='GBP' rate='0.8342'/></Cube>"
        facts._rates.clear()
        with mock.patch.object(facts, "fetch", return_value=page):
            self.assertEqual(facts.calculate("100 USD to IDR"), "100 USD = 1,847,160 IDR (European Central Bank reference rate of Tuesday 29 December 2026)")
            self.assertTrue(facts.calculate("5 pounds in rupiah").startswith("5 GBP = 118,044 IDR"))
            self.assertTrue(facts.calculate("5 pounds in kg").startswith("5 pounds = 2.26796 kilograms"))
        facts._rates.clear()

    def test_dates(self):
        self.assertEqual(facts.dates("2026-12-30", "2027-03-20"), "From Wednesday 30 December 2026 to Saturday 20 March 2027 is 80 days (11 weeks and 3 days).")
        self.assertEqual(facts.dates("2028-02-28", days=2), "2 days after Monday 28 February 2028 is Wednesday 1 March 2028.")
        self.assertEqual(facts.calculate("17 August 2027 minus 30 December 2026"), facts.dates("2026-12-30", "2027-08-17"))
        now = date.today()
        past = date(now.year - 1, 3, 1)
        self.assertRegex(facts.dates("today", past.isoformat()), rf"^\w+ 1 March {past.year} was \d+ days ago\. The next 1 March is in \d+ days\.$")
        today = date(2026, 12, 30)
        for text, want in (("17 August", date(2027, 8, 17)), ("August 17th, 1945", date(1945, 8, 17)), ("31 December", date(2026, 12, 31)), ("the 1st of May 2030", date(2030, 5, 1)),
                           ("17 Agustus", date(2027, 8, 17)), ("2027-08-17T09:00", date(2027, 8, 17)), ("today", today), ("31 February", None), ("5 kilos", None), ("29 February 2027", None)):
            self.assertEqual(facts.date_in(text, today), want, text)
        with self.assertRaises(facts.Unknown):
            facts.dates("2027-02-30")

    def test_time_zones(self):
        self.assertRegex(facts.time_in("Tokyo"), r"^In Tokyo it is \d+:\d\d on \w+day \d+ \w+ \d{4}\.$")
        self.assertIn("Bandung", facts.time_in("Bandung"))

    def test_weather_by_day(self):
        answers = ['{"results": [{"name": "Leeds", "country": "United Kingdom", "latitude": 53.8, "longitude": -1.5}]}',
                   '{"current": {"temperature_2m": 7.4, "apparent_temperature": 4.6, "weather_code": 3, "wind_speed_10m": 11.8},'
                   '"daily": {"time": ["2026-12-30", "2026-12-31", "2027-01-01", "2027-01-02"], "weather_code": [61, 0, 71, 3], "temperature_2m_max": [8, 5, 1, 4],'
                   '"temperature_2m_min": [3, -1, -2, 0], "precipitation_probability_max": [80, 0, null, 20]}}']
        for day, want in (("now", "Now in Leeds, United Kingdom: 7 °C, feels like 5 °C, overcast, wind 12 km/h."), ("tomorrow", "In Leeds: Tomorrow: clear sky, -1 to 5 °C, 0% chance of rain."),
                          ("Friday", "In Leeds: Friday: light snow, -2 to 1 °C, 0% chance of rain.")):
            with mock.patch.object(facts, "fetch", side_effect=answers):
                self.assertEqual(facts.weather("Leeds, UK", day), want + " Source: Open-Meteo.")
        with mock.patch.object(facts, "fetch", side_effect=answers):
            self.assertEqual(facts.weather("Leeds").count(":"), 6)

    def test_only_search_words_are_sent(self):
        asked = []
        with mock.patch.object(facts, "fetch", side_effect=lambda url, limit=0: asked.append(url) or '{"query": {"pages": [{"title": "Joule", "extract": "A unit.", "index": 1}]}}'):
            self.assertEqual(facts.look_up("joule"), "Joule: A unit.\nSource: Wikipedia.")
        self.assertTrue(asked[0].startswith("https://en.wikipedia.org/w/api.php?") and "gsrsearch=joule" in asked[0])
        with self.assertRaises(facts.Unknown):
            facts.fetch("http://example.org")


class Reminders(unittest.TestCase):
    NOW = datetime(2026, 12, 30, 15, 0)

    def test_say_when(self):
        r = state.Reminders()
        self.assertEqual(r.add("call Budi", "2026-12-30T15:20", self.NOW), "I will remind you in 20 minutes: call Budi.")
        self.assertEqual(r.add("", "2026-12-30T16:30:00", self.NOW), "I will remind you in 1 hour and 30 minutes.")
        self.assertEqual(r.add("buy milk", "2026-12-31 08:30", self.NOW), "I will remind you at 8:30 tomorrow: buy milk.")
        self.assertEqual(r.spoken(self.NOW), "You have call Budi in 20 minutes; a timer at 16:30; buy milk at 8:30 tomorrow.")
        self.assertEqual(state.Reminders().items, r.items)            # still there after a restart
        self.assertEqual([x["text"] for x in r.due(datetime(2026, 12, 30, 15, 20))], ["call Budi"])
        self.assertEqual(r.due(datetime(2026, 12, 30, 15, 20)), [])
        for at in ("2026-12-30T14:00", "soon", ""):
            with self.assertRaises(ValueError):
                r.add("x", at, self.NOW)
        self.assertEqual((r.cancel(), r.cancel()), ("All 2 are cancelled.", "There was nothing to cancel."))

    def test_repeats(self):
        first = date(2026, 1, 31)
        falls = lambda repeat: [d for d in (date(2026, 2, 7), date(2026, 2, 28), date(2026, 3, 28), date(2026, 3, 31), date(2027, 1, 31)) if state.occurs(repeat, first, d)]
        self.assertEqual(falls("weekly"), [date(2026, 2, 7), date(2026, 2, 28), date(2026, 3, 28)])
        self.assertEqual(falls("monthly"), [date(2026, 2, 28), date(2026, 3, 31), date(2027, 1, 31)])
        self.assertEqual(falls("yearly"), [date(2027, 1, 31)])
        self.assertEqual(falls("weekdays"), [date(2026, 3, 31)])
        self.assertEqual((falls("none"), len(falls("daily"))), ([], 5))

    def test_spans(self):
        self.assertEqual([state.span(s) for s in (1, 60, 90, 3600, 3661, 90000)],
                         ["1 second", "1 minute", "1 minute and 30 seconds", "1 hour", "1 hour and 1 minute", "1 day and 1 hour"])

    def test_history_is_off(self):
        s = state.Settings()
        s.log("hello", "hi")
        self.assertFalse(state.os.path.exists(s.data + "history.jsonl"))
        s.set("history", True)
        s.log("hello", "hi")
        self.assertEqual(state.os.stat(s.data + "history.jsonl").st_mode & 0o777, 0o600)
        s.remember("I  like tea")
        self.assertEqual(s.notes(), ["I like tea"])
        s.forget()
        s.set("history", False)
        self.assertEqual((s.notes(), state.os.path.exists(s.data + "history.jsonl")), ([], False))


if __name__ == "__main__":
    unittest.main()
