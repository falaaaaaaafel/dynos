"""When: the moment in a sentence, wherever it stands in it, in English and Indonesian.

find() takes "call the bank on Monday at 2 pm" apart into the moment and "call the bank".
"""
import re
from datetime import datetime, timedelta

from . import facts

UNIT = {"second": 1, "seconds": 1, "sec": 1, "detik": 1, "minute": 60, "minutes": 60, "min": 60, "menit": 60, "hour": 3600, "hours": 3600, "jam": 3600,
        "day": 86400, "days": 86400, "hari": 86400, "week": 604800, "weeks": 604800, "minggu": 604800}
WEEKDAYS = {w: i for i, names in enumerate(("monday senin", "tuesday selasa", "wednesday rabu", "thursday kamis", "friday jumat jum'at", "saturday sabtu", "sunday minggu ahad")) for w in names.split()}
AHEAD = {"today": 0, "hari ini": 0, "tomorrow": 1, "besok": 1, "the day after tomorrow": 2, "day after tomorrow": 2, "lusa": 2, "besok lusa": 2, "yesterday": -1, "kemarin": -1}
# The hour that is meant when only the part of the day is said.
PARTS = {"morning": 9, "pagi": 7, "afternoon": 15, "siang": 12, "sore": 16, "evening": 19, "night": 20, "malam": 19}
MONTH = "|".join(sorted(facts.MONTHS, key=len, reverse=True))
DAYNAME = "|".join(WEEKDAYS)
SPAN = re.compile(r"(?:\b(?:in|dalam|for) )?\b(\d+(?:\.\d+)? (?:%s)(?: (?:(?:and|dan|lebih) )?\d+(?:\.\d+)? (?:%s))*)\b(?: (?:lagi|from now|ke depan))?" % (("|".join(sorted(UNIT, key=len, reverse=True)),) * 2))
DATED = re.compile(rf"\b(?:(?:on |by )?(?:the )?|(?:pada |hari )?tanggal )((?:\d{{1,2}}(?:st|nd|rd|th)?(?: of)? (?:{MONTH})|(?:{MONTH}) \d{{1,2}}(?:st|nd|rd|th)?)(?: \d{{4}})?)\b")
NUMBERED = re.compile(r"\b(?:on the (\d{1,2})(?:st|nd|rd|th)|(?:pada )?tanggal (\d{1,2}))\b")
NAMED = re.compile(rf"\b(?:on |this |next |pada |hari )*({DAYNAME})\b(?: (?:depan|ini|next))?")
DAY = re.compile(r"\b(the day after tomorrow|day after tomorrow|besok lusa|tomorrow|besok|lusa|today|hari ini)\b")
TONIGHT = re.compile(r"\b(?:tonight|nanti malam|malam ini|this (evening|afternoon|morning)|nanti (sore|siang)|(sore|siang|pagi) ini)\b")
HALF = r"(?: ?(?P<half>am|pm|a\.m\.?|p\.m\.?|pagi|subuh|siang|sore|malam)\b| (?:in the |at )?(?P<part>morning|afternoon|evening|night)\b)?"
CLOCK = [re.compile(r"\b(?:at |jam |pukul |by )?setengah (?P<before>\d{1,2})\b" + HALF),
         re.compile(r"\b(?:at |by )?half past (?P<h>\d{1,2})(?P<m30>)\b" + HALF),
         re.compile(r"\b(?:at |by )?(?:a )?(?P<q>quarter|\d{1,2}(?: minutes?)?) (?P<way>past|to) (?P<h>\d{1,2})\b" + HALF),
         re.compile(r"\b(?:jam|pukul) (?P<h>\d{1,2}) (?P<way>lewat|lebih|kurang) (?P<q>seperempat|\d{1,2})(?: menit)?\b" + HALF),
         re.compile(r"\b(?:at |jam |pukul |by |around )(?P<h>\d{1,2})(?:[:.](?P<m>\d\d))?(?: o'clock)?(?!\d| ?%)\b" + HALF),
         re.compile(r"\b(?P<h>\d{1,2})[:.](?P<m>\d\d)(?!\d)\b" + HALF),
         re.compile(r"\b(?P<h>\d{1,2}) ?(?:o'clock)\b" + HALF),
         re.compile(r"\b(?P<h>\d{1,2}) ?(?P<half>am|pm|pagi|subuh|siang|sore|malam)\b(?P<part>)"),
         re.compile(r"\b(?:at )?(?P<word>noon|midnight|tengah malam|tengah hari)\b(?P<half>)(?P<part>)")]
PART = re.compile(r"\b(?:in the |at )?(morning|afternoon|evening|night|pagi|siang|sore|malam)\b(?:(?: |-)?hari\b)?")


def find(text, now):
    """(the moment or None, the rest of the words). text: in lower case, with digits for number words (commands.digits)."""
    rest, day, half = text, None, None

    def take(pattern):
        nonlocal rest
        m = pattern.search(rest)
        if m:
            rest = rest[:m.start()] + " \n " + rest[m.end():]
        return m
    m = take(SPAN)
    if m and re.search(r"\b(?:in|dalam)\b|lagi|from now|ke depan", m[0]) or m and not any(p.search(rest) for p in CLOCK):
        seconds = sum(float(a) * UNIT[u] for a, u in re.findall(r"(\d+(?:\.\d+)?) (\w+)", m[1]))
        if not 0 < seconds <= 366 * 86400:
            return None, text
        when = now + timedelta(seconds=seconds)
        if re.search(r"day|hari|week|minggu", m[1]) and not re.search(r"hour|jam|minute|menit", m[1]):      # "in 3 days at 9"
            day = when.date()
        else:
            return when, _tidy(rest)
    elif m:
        rest = text
    m = take(DATED)
    if m:
        day = facts.date_in(m[1], now.date())
        if not day:
            return None, text
    m = None if day else take(NUMBERED)
    if m:
        number, first = int(m[1] or m[2]), now.date().replace(day=1)
        for _ in range(14):
            try:
                day = first.replace(day=number)
            except ValueError:
                day = None
            if day and day >= now.date():
                break
            first = (first + timedelta(days=32)).replace(day=1)
        if not day:
            return None, text
    m = take(TONIGHT)
    if m:
        day, half = day or now.date(), m[1] or m[2] or m[3] or "malam"
    m = None if day else take(DAY)
    if m:
        day = now.date() + timedelta(days=AHEAD[m[1]])
    m = None if day else take(NAMED)
    if m:
        day = now.date() + timedelta(days=(WEEKDAYS[m[1]] - now.weekday() - 1) % 7 + 1)
    for pattern in CLOCK:
        m = take(pattern)
        if m:
            break
    if not m:
        m = take(PART)
        half = m[1] if m else half
        if not day and not m:
            return None, text
        when = datetime.combine(day or now.date(), datetime.min.time()).replace(hour=PARTS.get(half, 9))
        return (when if when > now else when + timedelta(days=1) if not day or day == now.date() and not half else when), _tidy(rest)
    g = m.groupdict()
    half = (g.get("half") or g.get("part") or half or "").replace(".", "")
    if g.get("word"):
        h, minute, half = (12 if g["word"] in ("noon", "tengah hari") else 0), 0, "fixed"
    elif g.get("before"):                            # "setengah enam": half an hour before six
        h, minute = (int(g["before"]) - 1) % 24, 30
    elif "m30" in g:
        h, minute = int(g["h"]), 30
    elif g.get("q"):
        q = 15 if g["q"] in ("quarter", "seperempat") else int(g["q"].split()[0])
        h, minute = (int(g["h"]), q) if g["way"] in ("past", "lewat", "lebih") else ((int(g["h"]) - 1) % 24, 60 - q)
    else:
        h, minute = int(g["h"]), int(g.get("m") or 0)
    if h > 23 or minute > 59:
        return None, text
    if half in ("pm", "sore", "malam", "afternoon", "evening", "night") or half == "siang" and h < 11:
        h += 12 if h < 12 and not (half in ("malam", "night") and h < 5) else 0
    elif half in ("am", "pagi", "subuh", "morning") and h == 12:
        h = 0
    when = datetime.combine(day or now.date(), datetime.min.time()).replace(hour=h, minute=minute)
    if g.get("word") == "midnight" or g.get("word") == "tengah malam":
        when += timedelta(days=1)
    if not day and when <= now:
        # "at 5" said at three in the afternoon means five in the afternoon; otherwise the next morning.
        when += timedelta(hours=12) if not half and h < 12 and when + timedelta(hours=12) > now else timedelta(days=1)
    elif day == now.date() and when <= now and not half and h < 12:
        when += timedelta(hours=12)
    return when, _tidy(rest)


def day(text, now):
    """The day in words such as "besok", "friday" or "17 august", or None when there is more in it."""
    text = text.strip()
    if text in AHEAD:
        return now.date() + timedelta(days=AHEAD[text])
    m = NAMED.fullmatch(text)
    if m:
        return now.date() + timedelta(days=(WEEKDAYS[m[1]] - now.weekday() - 1) % 7 + 1)
    m = DATED.fullmatch(text)
    return facts.date_in(m[1] if m else text, now.date())


LINK = r"(?:to|for|that|about|called|untuk|buat|supaya|agar|bahwa|kalau|namanya|dengan|karena|and|dan|at|on|pada|di)"


def _tidy(rest):
    """What is left, without the small words that tied the moment to it. The hole is a line of its own."""
    parts = [re.sub(rf"^(?:{LINK} )+|(?: {LINK})+$", "", p.strip()) for p in rest.split("\n")]
    parts = [p for p in parts if p and not re.fullmatch(LINK, p)]
    return " ".join(parts)
