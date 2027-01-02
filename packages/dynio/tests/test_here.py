"""The Hijri calendar and the prayers, against what the island shows on the same days."""
import asyncio
import json
import os
import tempfile
import unittest
from datetime import date, datetime

import fakes  # noqa: F401  (keeps the real settings out)
from dynio import here

# Made with PrayerTimes.js and Hijri.js of DynoShell: (country, latitude, longitude), day, Hanafi, the six moments in seconds since 1970.
TIMES = [
    (("ID", -6.2, 106.8), (2027, 1, 2), False, (1798838400, 1798843140, 1798866000, 1798878360, 1798888440, 1798892940)),
    (("ID", -6.2, 106.8), (2027, 6, 21), False, (1813527600, 1813532280, 1813553880, 1813565940, 1813575060, 1813579500)),
    (("GB", 51.5, -0.12), (2027, 6, 21), True, (1813545600, 1813549380, 1813579380, 1813599600, 1813609260, 1813613100)),
    (("GB", 51.5, -0.12), (2026, 10, 9), True, (1791519840, 1791526440, 1791546540, 1791559620, 1791566400, 1791572700)),
    (("SA", 21.42, 39.83), (2027, 1, 2), False, (1798857420, 1798862340, 1798881900, 1798892940, 1798901400, 1798906800)),
    (("SA", 21.42, 39.83), (2027, 3, 1), False, (1803867900, 1803872520, 1803893580, 1803905640, 1803914700, 1803921900)),
    (("US", 40.7, -74), (2027, 3, 1), False, (1803896100, 1803900600, 1803920940, 1803932220, 1803941220, 1803945720)),
    (("TR", 41, 28.95), (2027, 6, 21), False, (1813537440, 1813544700, 1813572660, 1813587060, 1813600020, 1813606680)),
    (("NO", 69.6, 18.95), (2027, 1, 2), False, (1798872720, 1798884420, 1798886940, 1798887180, 1798889340, 1798900980)),
    (("NO", 69.6, 18.95), (2027, 6, 21), False, (1813532640, 1813533060, 1813574820, 1813592580, 1813616460, 1813616880)),
]
HIJRI = [(18849, 1, 1, 1443), (20789, 22, 6, 1448), (22729, 13, 12, 1453), (26609, 24, 11, 1464), (38249, 29, 9, 1497)]
CITIES = "# name\tplain\tcountry\tlatitude\tlongitude\nJakarta\t\tID\t-6.21\t106.85\nSão Paulo\tsao paulo\tBR\t-23.55\t-46.63\nLondon\t\tGB\t51.51\t-0.13\nLondon\t\tCA\t42.98\t-81.25\n"


class Here(unittest.TestCase):
    def setUp(self):
        self.file = tempfile.NamedTemporaryFile("w", suffix=".tsv", encoding="utf-8")
        self.file.write(CITIES)
        self.file.flush()
        self.files = (self.file.name,)

    def tearDown(self):
        self.file.close()

    def test_the_prayers_are_those_of_the_island(self):
        for where, day, hanafi, times in TIMES:
            with self.subTest(where, day=day):
                found = here.prayers(date(*day), here.Place("", *where), "auto", hanafi)
                self.assertEqual([round(found[n].timestamp()) for n in here.PRAYERS], list(times))

    def test_the_hijri_calendar_is_that_of_the_island(self):
        for days, *expected in HIJRI:
            self.assertEqual(here.hijri(date.fromordinal(date(1970, 1, 1).toordinal() + days)), tuple(expected))
        with self.assertRaises(ValueError):
            here.hijri(date(1900, 1, 1))

    def test_feasts_come_next(self):
        day = here.feast("eid al-fitr", date(2027, 1, 2))
        self.assertEqual(here.hijri(day)[:2], (1, 10))
        self.assertEqual(here.feast("eid al-fitr", day), day)
        self.assertGreater(here.feast("eid al-fitr", date.fromordinal(day.toordinal() + 1)), day)
        for name, (month, first) in here.FEASTS.items():
            self.assertEqual(here.hijri(here.feast(name, date(2027, 1, 2)))[:2], (first, month))

    def test_the_next_prayer_may_be_tomorrow(self):
        where, options = here.Place("", "GB", 51.5, -0.12), {}
        times = here.prayers(date(2027, 1, 2), where)
        self.assertEqual(here.next_prayer(times["fajr"], where, options)[0], "dhuhr")       # sunrise is no prayer
        self.assertEqual(here.next_prayer(times["isha"], where, options)[0], "fajr")

    def test_a_typed_place(self):
        of = lambda **settings: here.place({}, settings.get, self.files)
        self.assertEqual(of(prayerPlace="Sao Paulo").country, "BR")
        self.assertEqual(of(weatherLocationName="London", weatherCountryCode="CA").latitude, 42.98)
        self.assertEqual(of(prayerPlace="-6.3, 106.8").name, "Jakarta")
        self.assertEqual(of(prayerPlace="0, 0").name, "")                                   # the sea has no town
        self.assertIsNone(of(prayerPlace="Nowhere"))

    def test_a_found_place_comes_before_a_typed_one_but_an_address_does_not(self):
        settings = {"findPlace": True, "prayerPlace": "London"}
        found = {"latitude": -6.2, "longitude": 106.8, "from": "wifi"}
        self.assertEqual(here.place(found, settings.get, self.files).name, "Jakarta")
        self.assertEqual(here.place({**found, "from": "address"}, settings.get, self.files).name, "London")
        self.assertEqual(here.place(found, {**settings, "findPlace": False}.get, self.files).name, "London")
        self.assertEqual(here.place({"latitude": "x"}, settings.get, self.files).name, "London")

    def test_the_place_is_asked_once_an_hour(self):
        asked, clock = [], [0.0]

        async def run(*command, timeout):
            asked.append(command)
            return json.dumps({"latitude": -6.2, "longitude": 106.8})
        box = here.Here(run, {"findPlace": True}.get, lambda: clock[0])

        async def go():
            for clock[0] in (0.0, 100.0, 3000.0, 3700.0):
                self.assertEqual((await box.place()).latitude, -6.2)
        asyncio.run(go())
        self.assertEqual(asked, [("dynos-place", "read")] * 2)

    def test_wrong_settings_do_no_harm(self):
        options = here.how({"prayerMinutesJson": "[1]", "prayerMethod": "nonsense"}.get)
        self.assertEqual(here.prayers(date(2027, 1, 2), here.Place("", "ID", -6.2, 106.8), **options)["fajr"], datetime.fromtimestamp(1798838400))
        self.assertEqual(here.how({"prayerMinutesJson": '{"fajr": 500, "x": 1}'}.get)["minutes"], {"fajr": 60})

    def test_the_cities_of_the_island_are_found(self):
        if any(os.path.exists(f) for f in here.CITIES):
            self.assertEqual(here.named("Bandung").country, "ID")


if __name__ == "__main__":
    unittest.main()
