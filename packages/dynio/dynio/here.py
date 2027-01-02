"""Where this computer is, today in the Hijri calendar and the times of the prayers: the same as the island shows, and worked out
here, so nothing is asked from the network.

Tables and formulas are those of DynoShell (Hijri.js, PrayerTimes.js and Sun.js in components/data, where their sources are told);
tests/test_here.py holds both against the same days. The settings are DynoShell's too.
"""
import json
import math
import os
import re
import time
import unicodedata
from collections import namedtuple
from datetime import date, datetime, timedelta

CITIES = ("/usr/share/dynos/dynoshell/assets/places/cities.tsv", "/etc/xdg/quickshell/dynoshell/assets/places/cities.tsv")
SHIPPED = "Jakarta, Indonesia"       # what the settings of the weather come with: nobody typed it
Place = namedtuple("Place", "name country latitude longitude")

# ---- The place ---------------------------------------------------------------------------------------


def plain(text):
    text = unicodedata.normalize("NFD", str(text or "").lower())
    return re.sub(r"[^a-z0-9]+", " ", "".join(c for c in text if not unicodedata.combining(c))).strip()


def cities(files=CITIES):
    for file in files:
        if os.path.exists(file):
            with open(file, encoding="utf-8") as f:
                for line in f:
                    p = line.rstrip("\n").split("\t")
                    if len(p) >= 5 and not line.startswith("#"):
                        yield plain(p[1] or p[0]), Place(p[0], p[2], float(p[3]), float(p[4]))
            return


def nearest(latitude, longitude, files=CITIES):
    """The place with the name of the city that is closest, or without one where there is none within 100 km."""
    best = min(((_apart(latitude, longitude, c), c) for _, c in cities(files)), default=(1e9, None), key=lambda x: x[0])
    return Place(best[1].name if best[0] < 100 else "", best[1].country if best[0] < 100 else "", latitude, longitude)


def named(text, country="", files=CITIES):
    """The place that somebody typed: a name ("Bandung, Indonesia"), or latitude and longitude."""
    m = re.fullmatch(r"\s*(-?\d{1,2}(?:\.\d+)?)\s*[,;\s]\s*(-?\d{1,3}(?:\.\d+)?)\s*", text or "")
    if m and abs(float(m[1])) <= 90 and abs(float(m[2])) <= 180:
        return nearest(float(m[1]), float(m[2]), files)
    want = plain((text or "").split(",")[0])
    found = [c for key, c in cities(files) if want and key == want]
    return next((c for c in found if c.country == country), found[0] if found else None)


def _apart(latitude, longitude, c):
    wide = abs(longitude - c.longitude)
    return 111.2 * math.hypot(latitude - c.latitude, min(wide, 360 - wide) * math.cos(math.radians((latitude + c.latitude) / 2)))


def place(found, setting, files=CITIES):
    """found: what dynos-place kept, {} for nothing. setting(key): one of DynoShell's settings. None when nothing is known."""
    typed, weather, country = str(setting("prayerPlace") or "").strip(), str(setting("weatherLocationName") or "").strip(), str(setting("weatherCountryCode") or "")
    for_sure = found.get("from") != "address" or not typed
    if setting("findPlace") is True and isinstance(found.get("latitude"), (int, float)) and isinstance(found.get("longitude"), (int, float)) and for_sure:
        return nearest(found["latitude"], found["longitude"], files)
    return (named(typed, country, files) if typed else None) or named(weather, country, files)


# ---- The Hijri calendar -----------------------------------------------------------------------------------

FIRST, START = 1443, 18849           # 1 Muharram of FIRST, in days since 1970
LONG = ("556aaad54da95b8aba95d4ada55aaab5556a9752b695751768b72a75535aa5d52da95d4ae94ed26d52daa6b52b6a5751b64b729752b695754b5a55d45da2dd15e52ea96d4ada55b4ab64bb"
        "457a2baa5b52b6556aaad94e")
HIJRI = {"id": "Muharam Safar Rabiulawal Rabiulakhir Jumadilawal Jumadilakhir Rajab Syakban Ramadan Syawal Zulkaidah Zulhijah".split(),
         "en": ["Muharram", "Safar", "Rabi al-Awwal", "Rabi al-Thani", "Jumada al-Ula", "Jumada al-Akhirah", "Rajab", "Shaban", "Ramadan", "Shawwal", "Dhu al-Qadah", "Dhu al-Hijjah"]}
# What is asked for by its name: (month, day).
FEASTS = {"ramadan": (9, 1), "eid al-fitr": (10, 1), "eid al-adha": (12, 10), "islamic new year": (1, 1), "mawlid": (3, 12), "isra mi'raj": (7, 27)}


def _starts():
    out = [START]
    for letter in LONG:
        for bit in (8, 4, 2, 1):
            out.append(out[-1] + 29 + bool(int(letter, 16) & bit))
    return out


STARTS = _starts()


def hijri(day, offset=0):
    """(day, month, year) of a day's light, as a calendar prints it."""
    n = (day - date(1970, 1, 1)).days + offset
    if not STARTS[0] <= n < STARTS[-1]:
        raise ValueError("I do not know the Hijri calendar for that year.")
    i = next(i for i in range(len(STARTS) - 2, -1, -1) if STARTS[i] <= n)
    return n - STARTS[i] + 1, i % 12 + 1, FIRST + i // 12


def feast(name, today, offset=0):
    """The next day of FEASTS, today included."""
    month, day = FEASTS[name]
    for i in range(month - 1, len(STARTS) - 1, 12):
        found = date(1970, 1, 1) + timedelta(days=STARTS[i] + day - 1 - offset)
        if found >= today:
            return found
    raise ValueError("That is too far away.")


# ---- The prayers -------------------------------------------------------------------------------------------

PRAYERS = ["fajr", "sunrise", "dhuhr", "asr", "maghrib", "isha"]
NAMES = {"en": dict(zip(PRAYERS, "Fajr Sunrise Dhuhr Asr Maghrib Isha".split())), "id": dict(zip(PRAYERS, "Subuh Terbit Dzuhur Ashar Maghrib Isya".split()))}
METHODS = {"kemenag": dict(fajr=20, isha=18, rise=-1, up=True, care=(2, -3, 3, 2, 2, 2)), "mwl": dict(fajr=18, isha=17, care=(0, 0, 1, 0, 0, 0)),
           "isna": dict(fajr=15, isha=15, care=(0, 0, 1, 0, 0, 0)), "egypt": dict(fajr=19.5, isha=17.5, care=(0, 0, 1, 0, 0, 0)),
           "ummalqura": dict(fajr=18.5, after=90, ramadan=120), "karachi": dict(fajr=18, isha=18, care=(0, 0, 1, 0, 0, 0)),
           "turkey": dict(fajr=18, isha=17, care=(0, -7, 5, 4, 7, 0)), "singapore": dict(fajr=20, isha=18, up=True, care=(0, 0, 1, 0, 0, 0)),
           "malaysia": dict(fajr=18, isha=18, up=True, care=(0, -1, 1, 0, 0, 0))}
OF_COUNTRY = {**dict.fromkeys(("SG", "BN"), "singapore"), **dict.fromkeys(("EG", "SD", "LY"), "egypt"), **dict.fromkeys(("SA", "YE"), "ummalqura"),
              **dict.fromkeys(("PK", "IN", "BD", "AF"), "karachi"), **dict.fromkeys(("US", "CA"), "isna"), "ID": "kemenag", "MY": "malaysia", "TR": "turkey"}
DAY = 86400.0
TURNS = 360.98564736629 / DAY        # degrees in a second, seen from the earth
RISE, FAR_NORTH = -0.833, 48


def _sun(t, longitude):
    """(degrees past the meridian of the place, degrees north of the equator) at t, in seconds since 1970."""
    d = t / DAY - 10957.5
    g, q = math.radians(357.529 + 0.98560028 * d), 280.459 + 0.98564736 * d
    along, lean = math.radians(q + 1.915 * math.sin(g) + 0.020 * math.sin(2 * g)), math.radians(23.439 - 0.00000036 * d)
    right = math.degrees(math.atan2(math.cos(lean) * math.sin(along), math.cos(along)))
    turned = (18.697374558 + 24.06570982441908 * d) * 15 + longitude - right
    return turned - 360 * round(turned / 360), math.degrees(math.asin(math.sin(lean) * math.sin(along)))


def _noon(t, longitude):
    for _ in range(3):
        t -= _sun(t, longitude)[0] / TURNS
    return t


def _when(highest, side, angle, latitude, longitude):
    """When the sun stands angle(north) degrees high before (-1) or after (1) `highest`, or None."""
    t, f = highest, math.radians(latitude)
    for _ in range(5):
        turned, north = _sun(t, longitude)
        n = math.radians(north)
        c = (math.sin(math.radians(angle(north))) - math.sin(f) * math.sin(n)) / (math.cos(f) * math.cos(n))
        if not -1 <= c <= 1:
            return None
        t += (side * math.degrees(math.acos(c)) - turned) / TURNS
    return t


def prayers(day, where, method="auto", hanafi=False, far="auto", minutes=None):
    """{prayer: datetime} of a day at a Place, on this computer's clock."""
    m = METHODS.get(method) or METHODS[OF_COUNTRY.get(where.country.upper(), "mwl")]
    latitude, longitude = where.latitude, where.longitude
    middle = (day - date(1970, 1, 1)).days * DAY + DAY / 2 - longitude / 360 * DAY
    fixed = lambda degrees: lambda north: degrees
    edge = fixed(m.get("rise", RISE))
    # Near the poles the sun may not rise or set: then the nearest place towards the equator counts.
    while any(_when(_noon(t, longitude), side, edge, latitude, longitude) is None for t in (middle - DAY, middle, middle + DAY) for side in (-1, 1)):
        latitude -= math.copysign(0.5, latitude)
    at = latitude, longitude
    high = _noon(middle, longitude)
    rise, sets = _when(high, -1, edge, *at), _when(high, 1, edge, *at)
    before, after = _when(_noon(middle - DAY, longitude), 1, edge, *at), _when(_noon(middle + DAY, longitude), -1, edge, *at)
    share = lambda degrees: degrees / 60 if far == "angle" else 1 / 7 if far == "seventh" or far != "middle" and abs(latitude) > FAR_NORTH else 1 / 2
    shadow = lambda north: math.degrees(math.atan(1 / ((2 if hanafi else 1) + math.tan(math.radians(abs(latitude - north))))))
    earliest = rise - (rise - before) * share(m["fajr"])
    fajr = max(_when(high, -1, fixed(-m["fajr"]), *at) or earliest, earliest)
    if "after" in m:
        isha = sets + 60 * (m["ramadan"] if START <= (day - date(1970, 1, 1)).days < STARTS[-1] and hijri(day)[1] == 9 else m["after"])
    else:
        latest = sets + (after - sets) * share(m["isha"])
        isha = min(_when(high, 1, fixed(-m["isha"]), *at) or latest, latest)
    asr = _when(high, 1, shadow, *at)
    out = dict(zip(PRAYERS, (fajr, rise, high, asr if asr and high < asr < sets else (high + sets) / 2, sets, isha)))
    for care, name in zip(m.get("care", (0,) * 6), PRAYERS):
        whole = math.ceil(out[name] / 60) if m.get("up") else math.floor(out[name] / 60 + 0.5)
        out[name] = (whole + care + int((minutes or {}).get(name, 0))) * 60
    out["fajr"], out["isha"] = min(out["fajr"], out["sunrise"]), max(out["isha"], out["maghrib"])
    return {name: datetime.fromtimestamp(t) for name, t in out.items()}


def how(setting):
    """What DynoShell's settings say about the prayers, for prayers()."""
    try:
        own = json.loads(setting("prayerMinutesJson") or "{}")
        own = {k: max(-60, min(60, round(float(v)))) for k, v in own.items() if k in PRAYERS}
    except (ValueError, TypeError, AttributeError):
        own = {}
    return {"method": setting("prayerMethod"), "hanafi": setting("prayerAsr") == "hanafi", "far": setting("prayerHighLatitude") or "auto", "minutes": own}


def next_prayer(now, where, options):
    """(its name, when)."""
    for ahead in range(3):
        for name, when in prayers(now.date() + timedelta(days=ahead), where, **options).items():
            if name != "sunrise" and when > now:
                return name, when
    raise ValueError("I could not work out the prayer times.")


def hijri_now(now, where, options, offset=0):
    """(day, month, year) at this moment: a day begins at Maghrib."""
    evening = prayers(now.date(), where, "mwl")["maghrib"] if where else now.replace(hour=18, minute=0, second=0, microsecond=0)
    return hijri(now.date() + timedelta(days=now >= evening), offset)


class Here:
    """The place, asked once an hour from what dynos-place kept. run: tools.run."""

    def __init__(self, run, setting, clock=time.monotonic):
        self.run, self.setting, self.clock, self.at, self.kept = run, setting, clock, None, None

    async def place(self):
        if self.at is None or self.clock() - self.at > 3600:
            found = {}
            if self.setting("findPlace") is True:
                try:
                    found = json.loads(await self.run("dynos-place", "read", timeout=3))
                except (OSError, ValueError):
                    pass
            self.kept, self.at = place(found if isinstance(found, dict) else {}, self.setting), self.clock()
        return self.kept
