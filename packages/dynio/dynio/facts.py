"""Exact work and looked-up facts, so that the language model never has to guess a number.

Sums, units, dates and time zones are worked out here. Exchange rates come from the European Central
Bank, weather from Open-Meteo and general knowledge from Wikipedia: no keys, and only the search
words leave the computer. Every answer that was looked up names its source and date.
"""
import ast
import json
import math
import re
import time
import urllib.parse
import urllib.request
from datetime import date, datetime, timedelta
from fractions import Fraction
from zoneinfo import ZoneInfo, available_timezones

from .here import plain

AGENT = "Dynio/1.0 (dynOS desktop voice assistant; one request per question) Python-urllib/3"


class Unknown(ValueError):
    """Something Dynio cannot work out or find; the text is said to the user."""


class Offline(OSError):
    """There is no answer because there is no internet. Said to the user as it is: a model would make something up."""


def fetch(url, limit=400_000):
    if not url.startswith("https://"):
        raise Unknown("Only secure addresses are used for looking things up.")
    try:
        with urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": AGENT}), timeout=8) as r:
            return r.read(limit).decode("utf-8", "replace")
    except OSError:
        raise Offline("I could not reach the internet for that.") from None


# ---- Sums -----------------------------------------------------------------------------------------

FUNCTIONS = {"sqrt": math.sqrt, "abs": abs, "round": round, "sin": lambda x: math.sin(math.radians(x)),
             "cos": lambda x: math.cos(math.radians(x)), "tan": lambda x: math.tan(math.radians(x)),
             "log": math.log10, "ln": math.log, "min": min, "max": max}
CONSTANTS = {"pi": Fraction(math.pi), "e": Fraction(math.e)}


def _value(node):
    if isinstance(node, ast.Constant) and type(node.value) in (int, float):
        return Fraction(str(node.value))
    if isinstance(node, ast.Name) and node.id in CONSTANTS:
        return CONSTANTS[node.id]
    if isinstance(node, ast.UnaryOp) and isinstance(node.op, (ast.USub, ast.UAdd)):
        return -_value(node.operand) if isinstance(node.op, ast.USub) else _value(node.operand)
    if isinstance(node, ast.Call) and isinstance(node.func, ast.Name) and node.func.id in FUNCTIONS and not node.keywords:
        return Fraction(FUNCTIONS[node.func.id](*[_value(a) for a in node.args]))
    if isinstance(node, ast.BinOp):
        a, b = _value(node.left), _value(node.right)
        kind = type(node.op)
        if kind is ast.Pow:
            if abs(b) > 1000 or (b.denominator == 1 and abs(b) * max(a.numerator.bit_length(), a.denominator.bit_length()) > 20_000):
                raise Unknown("That number is too large for me to work out.")
            return a ** int(b) if b.denominator == 1 else Fraction(float(a) ** float(b))
        if kind in (ast.Add, ast.Sub, ast.Mult, ast.Div, ast.FloorDiv, ast.Mod):
            return {ast.Add: lambda: a + b, ast.Sub: lambda: a - b, ast.Mult: lambda: a * b, ast.Div: lambda: a / b,
                    ast.FloorDiv: lambda: Fraction(a // b), ast.Mod: lambda: a % b}[kind]()
    raise Unknown("I can only work out numbers.")


def number(value):
    """A number as people write it: 1,234.5, at most ten significant figures."""
    if value.denominator == 1 and abs(value) < 10 ** 15:
        return f"{int(value):,}"
    size = float(value)
    if size and not 1e-6 <= abs(size) < 1e15:
        return f"{size:.6g}"
    return f"{size:,.{max(0, 9 - int(math.floor(math.log10(abs(size)))))}f}".rstrip("0").rstrip(".")


def calculate(expression):
    """A sum ("17 * 23", "15% of 80", "80 + 20%") or a conversion ("5 miles in km", "100 USD to IDR")."""
    text = expression.strip().rstrip("=?. ")
    if len(text) > 300:
        raise Unknown("That sum is too long.")
    m = re.fullmatch(r"([-\d.,\s*/()+]*\d[\d.,)]*)\s*([^\d\s+*/()=][^=]*?)\s+(?:in|to|into|as|ke|dalam)\s+(.+)", text)
    if m and measures(m[2], m[3]):
        return convert(_sum(m[1]), m[2], m[3])
    ends = [date_in(part, date.today()) for part in re.split(r"\s+(?:minus|-|–|to|until|till)\s+", text)]
    if len(ends) == 2 and all(ends):                 # "17 August 2027 minus 30 December 2026"
        return dates(min(ends).isoformat(), max(ends).isoformat())
    if m:
        return convert(_sum(m[1]), m[2], m[3])
    shown = re.sub(r"\s*(\*\*|\^)\s*", "^", text)
    for sign, printed in ((r"\*", "×"), ("(?<!/)/(?!/)", "÷"), ("-", "−")):     # as on paper; speech.py says them
        shown = re.sub(sign, printed, shown)
    return f"{shown} = {number(_sum(text))}"


def _sum(text):
    text = text.lower().replace("×", "*").replace("÷", "/").replace("−", "-").replace("^", "**").replace("√", "sqrt")
    text = re.sub(r"(?:\brp\.?\s*|[$€£¥])(?=\d)|\b(?:dollars?|euros?|pounds?|rupiah|usd|eur|gbp|idr)\b", "", text)     # one currency all along: it changes nothing
    text = re.sub(r"(?<=\d),(?=\d{3}(?!\d))", "", text)
    text = re.sub(r"(.+?)\s*([+-])\s*(\d+(?:\.\d+)?)\s*%$", r"(\1)*(1\2\3/100)", text)
    text = re.sub(r"(\d+(?:\.\d+)?)\s*%\s*(?:of|dari)?", r"(\1/100)*", text + " ").strip().rstrip("*")
    try:
        return _value(ast.parse(text.strip(), mode="eval").body)
    except ZeroDivisionError:
        raise Unknown("Nothing can be divided by zero.") from None
    except (SyntaxError, TypeError, OverflowError, RecursionError, MemoryError):
        raise Unknown("I could not read that as a sum.") from None


# ---- Units and money --------------------------------------------------------------------------------

_F = Fraction
UNITS = {   # kind: {unit: (size in the base unit, names)}
    "length": {"mm": (_F(1, 1000), "millimetre"), "cm": (_F(1, 100), "centimetre"), "m": (1, "metre meter"), "km": (1000, "kilometre kilometer"),
               "in": (_F("0.0254"), "inch inches inci"), "ft": (_F("0.3048"), "foot feet kaki"), "yd": (_F("0.9144"), "yard"), "mi": (_F("1609.344"), "mile mil"),
               "nmi": (1852, "nautical-mile"), "ly": (9460730472580800, "light-year"), "au": (149597870700, "astronomical-unit")},
    "mass": {"mg": (_F(1, 10 ** 6), "milligram"), "g": (_F(1, 1000), "gram gramme"), "kg": (1, "kilogram kilo"), "t": (1000, "tonne ton"),
             "oz": (_F("0.028349523125"), "ounce ons-inggris"), "lb": (_F("0.45359237"), "pound lbs pon"), "st": (_F("6.35029318"), "stone")},
    "volume": {"ml": (_F(1, 1000), "millilitre milliliter"), "l": (1, "litre liter"), "m3": (1000, "cubic-metre"), "tsp": (_F("0.005"), "teaspoon"),
               "tbsp": (_F("0.015"), "tablespoon"), "cup": (_F("0.25"), "cup"), "pt": (_F("0.56826125"), "pint"), "gal": (_F("4.54609"), "gallon"),
               "us-gal": (_F("3.785411784"), "us-gallon")},
    "area": {"m2": (1, "square-metre square-meter"), "km2": (10 ** 6, "square-kilometre"), "ha": (10 ** 4, "hectare hektar"), "acre": (_F("4046.8564224"), "acre"),
             "ft2": (_F("0.09290304"), "square-foot square-feet"), "mi2": (_F("2589988.110336"), "square-mile")},
    "speed": {"km/h": (_F(5, 18), "kph kmh kilometres-per-hour"), "mph": (_F("0.44704"), "miles-per-hour"), "m/s": (1, "metres-per-second"),
              "kn": (_F(1852, 3600), "knot")},
    "time": {"ms": (_F(1, 1000), "millisecond"), "s": (1, "second sec detik"), "min": (60, "minute menit"), "h": (3600, "hour hr jam"), "d": (86400, "day hari"),
             "wk": (604800, "week minggu")},
    "data": {"kb": (1000, "kilobyte"), "mb": (10 ** 6, "megabyte"), "gb": (10 ** 9, "gigabyte"), "tb": (10 ** 12, "terabyte"), "kib": (1024, "kibibyte"),
             "mib": (1024 ** 2, "mebibyte"), "gib": (1024 ** 3, "gibibyte")},
    "energy": {"j": (1, "joule"), "kj": (1000, "kilojoule"), "cal": (_F("4.184"), "calorie kalori"), "kcal": (4184, "kilocalorie"), "wh": (3600, "watt-hour"),
               "kwh": (3600000, "kilowatt-hour")},
    "pressure": {"pa": (1, "pascal"), "hpa": (100, "hectopascal"), "bar": (10 ** 5, "bar"), "psi": (_F("6894.757293168"), "psi"), "atm": (101325, "atmosphere")},
    "force": {"n": (1, "newton"), "kn": (1000, "kilonewton"), "lbf": (_F("4.4482216152605"), "pound-force")},
}
HEAT = {"c": "C", "celsius": "C", "f": "F", "fahrenheit": "F", "k": "K", "kelvin": "K"}
MONEY = {"dollar": "USD", "$": "USD", "euro": "EUR", "€": "EUR", "pound": "GBP", "sterling": "GBP", "£": "GBP", "quid": "GBP", "dolar": "USD", "poundsterling": "GBP", "rupiah": "IDR", "rp": "IDR",
         "yen": "JPY", "¥": "JPY", "yuan": "CNY", "ringgit": "MYR", "baht": "THB", "won": "KRW", "rupee": "INR", "peso": "PHP", "franc": "CHF"}
CODES = set("USD EUR GBP IDR JPY CNY MYR SGD THB KRW INR PHP CHF AUD NZD CAD HKD SEK NOK DKK PLN CZK HUF RON TRY BRL MXN ZAR ILS ISK".split())


def measures(source, target):
    """Whether two words are units or currencies that turn into each other, such as miles and km."""
    heat = [any(n in HEAT for n in _names(u)) for u in (source, target)]
    kinds = [{kind for kind, _, _ in _unit(u)} for u in (source, target)]
    money = [any(n in MONEY or n.upper() in CODES for n in _names(re.sub(r"^(us|american|british|indonesian) ", "", u.lower()))) for u in (source, target)]
    return all(heat) or bool(kinds[0] & kinds[1]) or all(money)


def _names(unit):
    unit = re.sub(r"^(degrees?|derajat|°)\s*", "", unit.strip().lower().replace("²", "2").replace("³", "3"))
    unit = re.sub(r"\s+", "-", unit.rstrip(". "))
    return [unit, unit[:-1] if unit.endswith("s") else unit, unit.replace("s-", "-", 1), re.sub(r"(?<=.)s\b", "", unit)]


def _unit(text):
    for kind, table in UNITS.items():
        for symbol, (size, names) in table.items():
            if any(n == symbol or n in names.split() for n in _names(text)):
                yield kind, symbol, Fraction(size)


def _currency(text):
    for n in _names(text):
        n = re.sub(r"^(us|american|british|indonesian)-", "", n)
        if n in MONEY or re.fullmatch(r"[a-z]{3}", n):
            yield MONEY.get(n) or n.upper()


def convert(amount, source, target):
    a, b = next((HEAT[n] for n in _names(source) if n in HEAT), None), next((HEAT[n] for n in _names(target) if n in HEAT), None)
    if a and b:
        kelvin = {"C": amount + _F("273.15"), "F": (amount + _F("459.67")) * _F(5, 9), "K": amount}[a]
        result = {"C": kelvin - _F("273.15"), "F": kelvin * _F(9, 5) - _F("459.67"), "K": kelvin}[b]
        sign = lambda u: " K" if u == "K" else " °" + u
        return f"{number(amount)}{sign(a)} = {number(round(result, 2))}{sign(b)}"
    for kind, s, size in _unit(source):
        for other, t, unit in _unit(target):
            if kind == other:
                note = " (imperial)" if {s, t} & {"pt", "gal"} else ""
                return f"{_many(amount, kind, s)} = {_many(_short(amount * size / unit), kind, t)}{note}"
    day, rates = exchange_rates() if any(_currency(source)) and any(_currency(target)) else (None, {})
    for s in _currency(source):
        for t in _currency(target):
            if s in rates and t in rates:
                worth = amount / rates[s] * rates[t]
                return (f"{number(amount)} {s} = {number(round(worth, 2 if worth < 1000 else 0))} {t} "
                        f"(European Central Bank reference rate of {spoken_date(day)})")
    raise Unknown(f"I do not know how to turn {source.strip()} into {target.strip()}.")


def _many(amount, kind, symbol):
    """The amount with the unit's full name: 1 mile, 5 miles, 3 feet."""
    name = UNITS[kind][symbol][1].split()[0]
    if amount != 1 and "-per-" not in name and name not in ("kph", "psi", "bar"):
        name = {"in": "inches", "ft": "feet", "st": "stone", "ft2": "square-feet"}.get(symbol, name + "s")
    return f"{number(amount)} {'km/h' if name == 'kph' else name.replace('-', ' ')}"


def _short(value):
    """Six significant figures are plenty for a converted length or weight."""
    if value.denominator == 1 or not value:
        return value
    return round(value, max(0, 5 - int(math.floor(math.log10(abs(value))))))


_rates = {}


def exchange_rates():
    """The day and how much one euro was worth on it. Kept for six hours."""
    if not _rates or time.time() - _rates["at"] > 6 * 3600:
        text = fetch("https://www.ecb.europa.eu/stats/eurofxref/eurofxref-daily.xml")
        found = re.findall(r"currency='([A-Z]{3})' rate='([\d.]+)'", text)
        day = re.search(r"time='(\d{4}-\d\d-\d\d)'", text)
        if not found or not day:
            raise Unknown("The European Central Bank did not give me today's exchange rates.")
        _rates.update(at=time.time(), day=date.fromisoformat(day[1]), rates={"EUR": Fraction(1), **{c: Fraction(r) for c, r in found}})
    return _rates["day"], _rates["rates"]


# ---- Dates and times ---------------------------------------------------------------------------------

PLACES = {"indonesia": "Asia/Jakarta", "bandung": "Asia/Jakarta", "surabaya": "Asia/Jakarta", "yogyakarta": "Asia/Jakarta", "medan": "Asia/Jakarta",
          "bali": "Asia/Makassar", "denpasar": "Asia/Makassar", "uk": "Europe/London", "england": "Europe/London", "britain": "Europe/London",
          "san francisco": "America/Los_Angeles", "california": "America/Los_Angeles", "seattle": "America/Los_Angeles", "washington": "America/New_York",
          "boston": "America/New_York", "miami": "America/New_York", "beijing": "Asia/Shanghai", "china": "Asia/Shanghai", "japan": "Asia/Tokyo",
          "korea": "Asia/Seoul", "india": "Asia/Kolkata", "delhi": "Asia/Kolkata", "mumbai": "Asia/Kolkata", "germany": "Europe/Berlin",
          "france": "Europe/Paris", "spain": "Europe/Madrid", "italy": "Europe/Rome", "netherlands": "Europe/Amsterdam", "mecca": "Asia/Riyadh"}


def spoken_date(day):
    return f"{day:%A} {day.day} {day:%B %Y}"


def spoken_time(moment):
    return f"{moment.hour}:{moment:%M}"


def time_in(place):
    """The time now in a city or country."""
    key = place.strip().lower().replace("_", " ")
    zone = PLACES.get(key) or next((z for z in sorted(available_timezones()) if z.rsplit("/", 1)[-1].lower().replace("_", " ") == key), None)
    if not zone:
        found = _place(place)
        place, zone = found["name"], found["timezone"]
    now = datetime.now(ZoneInfo(zone))
    return f"In {place.strip()} it is {spoken_time(now)} on {spoken_date(now)}."


MONTHS = {name: i for i, names in enumerate(("january januari jan", "february februari feb", "march maret mar", "april apr", "may mei", "june juni jun", "july juli jul",
                                             "august agustus augustus aug", "september sep", "october oktober oct", "november nov", "december desember dec"), 1) for name in names.split()}


def date_in(text, today):
    """The date in "2027-08-17", "17 August", "August 17th 2027" or "17 Agustus"; without a year the next one. None if there is none."""
    text = re.sub(r"(?<=\d)(?:st|nd|rd|th)\b| of\b|,", "", text.strip().lower())
    if text in ("today", "hari ini"):
        return today
    m = re.fullmatch(r"(?:the )?(?:(\d{1,2}) ([a-z]+)|([a-z]+) (\d{1,2}))(?: (\d{4}))?", text)
    try:
        if not m:
            return date.fromisoformat(text[:10]) if re.fullmatch(r"\d{4}-\d\d-\d\d(t.*)?", text) else None
        found = date(int(m[5] or today.year), MONTHS.get(m[2] or m[3], 0), int(m[1] or m[4]))
        return found.replace(found.year + 1) if found < today and not m[5] else found
    except ValueError:
        return None


def dates(start, end=None, days=None):
    """What day a date is, how far apart two dates are, or the date some days later."""
    first = date_in(start or "today", date.today())
    last = date_in(end, date.today()) if end else None
    if not first or end and not last:
        raise Unknown("I need dates as year, month and day.")
    try:
        later = first + timedelta(days=int(days)) if days not in (None, "") else None
    except (ValueError, OverflowError):
        raise Unknown("That is too far away.") from None
    if last:
        gap = (last - first).days
        weeks = f" ({abs(gap) // 7} weeks and {abs(gap) % 7} days)" if abs(gap) >= 14 else ""
        if gap < 0 and first == date.today():        # "until 17 August" with the wrong year: say the next one too
            coming = date_in(f"{last.day} {last:%B}", first)
            return f"{spoken_date(last)} was {-gap} days ago." + (f" The next {last.day} {last:%B} is in {(coming - first).days} days." if coming else "")
        return f"From {spoken_date(first)} to {spoken_date(last)} is {gap} days{weeks}."
    if later and first == date.today() and abs(int(days)) == 1:
        return f"{'Tomorrow is' if int(days) > 0 else 'Yesterday was'} {spoken_date(later)}."
    if later:
        return f"{abs(int(days))} days {'after' if int(days) >= 0 else 'before'} {spoken_date(first)} is {spoken_date(later)}."
    gap = (first - date.today()).days
    when = "that is today" if not gap else f"{gap:,} day{'s' * (gap > 1)} from now" if gap > 0 else f"{-gap:,} day{'s' * (gap < -1)} ago"
    return f"{first.day} {first:%B %Y} {'is' if gap >= 0 else 'was'} a {first:%A}, {when}."


# ---- Looked up -------------------------------------------------------------------------------------

WEATHER = {0: "clear sky", 1: "mostly clear", 2: "partly cloudy", 3: "overcast", 45: "fog", 48: "freezing fog", 51: "light drizzle", 53: "drizzle",
           55: "heavy drizzle", 56: "freezing drizzle", 57: "freezing drizzle", 61: "light rain", 63: "rain", 65: "heavy rain", 66: "freezing rain",
           67: "freezing rain", 71: "light snow", 73: "snow", 75: "heavy snow", 77: "snow grains", 80: "light showers", 81: "showers",
           82: "violent showers", 85: "snow showers", 86: "heavy snow showers", 95: "thunderstorm", 96: "thunderstorm with hail", 99: "thunderstorm with hail"}


def _query(address, **parameters):
    return json.loads(fetch(address + "?" + urllib.parse.urlencode(parameters)))


def _place(name):
    # Open-Meteo wants the town alone; what follows a comma picks among places of that name.
    town, _, region = (part.strip() for part in name.partition(","))
    found = _query("https://geocoding-api.open-meteo.com/v1/search", name=town, count=10, language="en").get("results") or []
    if not found:
        raise Unknown(f"I could not find a place called {name}.")
    near = [p for p in found if region and region.lower() in f"{p.get('country', '')} {p.get('admin1', '')} {p.get('country_code', '')}".lower()]
    same = [p for p in near or found if plain(p["name"]) == plain(town)]           # of all that are called so, the one most people live in:
    return max(same, key=lambda p: p.get("population") or 0) if same else (near or found)[0]         # Bali is an island first, and a town in India


def weather(place, day="", about=""):
    """The weather on one day (now, today, tomorrow or a weekday), or now and for the next three days. about: "rain" when it is asked whether it rains."""
    if not place:
        raise Unknown("Tell me which town you mean, or set your place in the settings.")
    p = _place(place)
    w = _query("https://api.open-meteo.com/v1/forecast", latitude=p["latitude"], longitude=p["longitude"], timezone="auto", forecast_days=7,
               current="temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,wind_speed_10m",
               daily="weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max")
    now, d = w["current"], w["daily"]
    out = [f"Now in {p['name']}, {p.get('country', '')}: {round(now['temperature_2m'])} °C, feels like {round(now['apparent_temperature'])} °C, "
           f"{WEATHER.get(now['weather_code'], 'unsettled')}, wind {round(now['wind_speed_10m'])} km/h."]
    names = ["now", "today", "tomorrow"] + [f"{date.fromisoformat(t):%A}".lower() for t in d["time"][2:]]
    for i, name in enumerate(n.capitalize() for n in names[1:]):
        out.append(f"{name}: {WEATHER.get(d['weather_code'][i], 'unsettled')}, {round(d['temperature_2m_min'][i])} to "
                   f"{round(d['temperature_2m_max'][i])} °C, {d['precipitation_probability_max'][i] or 0}% chance of rain.")
    want = day.strip().lower()
    advice = ""
    if want in names:
        i = names.index(want)
        chance = d["precipitation_probability_max"][max(0, i - 1)] or 0
        if about == "rain":
            advice = "Yes, rain is likely. " if chance >= 60 else "Perhaps: some rain is possible. " if chance >= 25 else "No, rain is not likely. "
        place = f"In {p['name']}: " if want != "now" else ""
        out = [place + out[i]] if want != "today" else [place + out[1]] if about else out[:2]
    else:
        out = out[:5]
    return advice + " ".join(out) + " Source: Open-Meteo."


def look_up(topic, language="en", exact=False):
    """The opening of the best matching Wikipedia articles. exact: one or two sentences of the article that has this name, or Unknown."""
    site = "id" if language == "id" else "en"
    for _ in range(2):                               # its search sometimes comes back empty the first time
        found = _query(f"https://{site}.wikipedia.org/w/api.php", action="query", format="json", formatversion=2, generator="search", gsrsearch=topic[:200],
                       gsrlimit=2, prop="extracts", exintro=1, explaintext=1, exchars=700, exlimit=2, redirects=1).get("query", {}).get("pages", [])
        pages = [p for p in sorted(found, key=lambda p: p.get("index", 9)) if p.get("extract")]
        if pages:
            break
    else:
        raise Unknown(f"Wikipedia has nothing on {topic}.")
    if exact:
        page = next((p for p in pages if _words(re.sub(r" \(.*\)$", "", p["title"])) == _words(topic)), None)
        opening = page and sentences(page["extract"])
        if not opening:
            raise Unknown(f"Wikipedia has nothing with the name {topic}.")
        return f"{opening} {'Sumber' if site == 'id' else 'Source'}: Wikipedia."
    # The best one, and a little of the second: every word costs the language model time.
    return "\n\n".join(f"{p['title']}: {short(p['extract'], most)}" for p, most in zip(pages, (420, 180))) + "\nSource: Wikipedia."


def short(text, most):
    """Its beginning, up to the end of a sentence or at least of a word."""
    text = re.sub(r"\s+", " ", text).strip()
    if len(text) <= most:
        return text
    ends = [m.end() for m in re.finditer(r"(?<!\b[A-Z])[.!?](?=\s)", text[:most])]
    return text[:ends[-1]] if ends and ends[-1] > most // 2 else text[:most].rsplit(" ", 1)[0] + "…"


def _words(text):
    return re.findall(r"\w+", re.sub(r"^(?:the|a|an) ", "", text.lower()))


def sentences(extract, most=260):
    """The first sentence or two of an article, without what stands in brackets: that is for the eyes, and long."""
    text = re.sub(r"\s+", " ", extract.split("\n")[0])
    while re.search(r"\([^()]*\)", text):
        text = re.sub(r"\s*\([^()]*\)", "", text)
    ends = [m.end() for m in re.finditer(r"(?<!\b[A-Z])(?<!\b(?:Dr|St|Jr|Mr|vs|ca))[.!?](?=\s+[A-Z]|$)", text)]
    if not ends or ends[0] > 420 or re.search(r"(?:may|can|could|might) (?:also )?refer to|dapat (?:merujuk|mengacu)|\bmerujuk (?:pada|kepada)", text[:ends[0]]):
        return ""
    return text[:max([e for e in ends[:2] if e <= most] or ends[:1])].strip()
