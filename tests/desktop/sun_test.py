#!/usr/bin/env python3
"""Sunrise and sunset for the automatic light and dark (Sun.js in packages/dynoshell), against published times.   usage: sun_test.py"""
import re, sys
from datetime import datetime, timezone
from pathlib import Path
from PySide6.QtCore import QCoreApplication
from PySide6.QtQml import QJSEngine

patches = sorted((Path(__file__).resolve().parents[2] / "packages/dynoshell").glob("*.patch"))
text = "".join(p.read_text(encoding="utf-8") for p in patches)
part = re.search(r"^\+\+\+ b/components/data/Sun\.js\n@@.*\n((?:\+.*\n)+)", text, re.M)[1]
app, js, failed = QCoreApplication([]), QJSEngine(), 0
r = js.evaluate("\n".join(l[1:] for l in part.splitlines() if not l.startswith("+.pragma"))); assert not r.isError(), r.toString()
def ev(code):
    r = js.evaluate(code); assert not r.isError(), r.toString(); return r.toVariant()
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, seen)

ev('''var table = "# a comment\\nGB\\t+513030-0000731\\tEurope/London\\nID\\t-0610+10648\\tAsia/Jakarta\\tJava\\nUS\\t+404251-0740023\\tAmerica/New_York\\tEastern\\nNO\\t+5955+01045\\tEurope/Oslo\\n"''')
place = ev('placeOf("Asia/Jakarta", table)'); ok("a zone has its place", abs(place["latitude"] + 6.1667) < 1e-3 and abs(place["longitude"] - 106.8) < 1e-3, place)
place = ev('placeOf("America/New_York", table)'); ok("with seconds too", abs(place["latitude"] - 40.7142) < 1e-3 and abs(place["longitude"] + 74.0064) < 1e-3, place)
ok("UTC is nowhere", ev('placeOf("UTC", table) === null'))

def change(zone, day, hour):
    start = datetime.fromisoformat(f"{day}T{hour:02d}:00+00:00").timestamp() * 1000
    return datetime.fromtimestamp(ev(f'nextChange({start}, placeOf("{zone}", table))') / 1000, timezone.utc)
# Times in UTC as almanacs print them, to the minute.
for zone, day, hour, want, what in (("Europe/London", "2026-06-21", 0, "03:43", "rises"), ("Europe/London", "2026-06-21", 12, "20:21", "sets"),
                                    ("Europe/London", "2026-12-21", 3, "08:03", "rises"), ("Europe/London", "2026-12-21", 12, "15:53", "sets"),
                                    ("America/New_York", "2026-06-21", 6, "09:25", "rises"), ("America/New_York", "2026-12-21", 18, "21:32", "sets")):
    got = change(zone, day, hour); h, m = map(int, want.split(":")); off = (got.hour * 60 + got.minute + got.second / 60) - (h * 60 + m)
    ok(f"in {zone} the sun {what} at {want} on {day}", abs(off) < 2, f"{off:+.1f} min")

ok("near the pole it never sets in June and never rises in December", ev("""(function () { var p = { latitude: 78.2, longitude: 15.6 }, a = Date.UTC(2026, 5, 21), b = Date.UTC(2026, 11, 21), good = true
    for (var i = 0; i < 96; ++i) good = good && isUp(a + i * 900000, p) && !isUp(b + i * 900000, p); return good && nextChange(a, p) === a + 2 * 86400000 })()"""))
ok("a day at the equator is 12 h 7 min", abs(ev("(function () { var p = { latitude: 0, longitude: 0 }, a = nextChange(Date.UTC(2026, 2, 20, 1), p), b = nextChange(a + 60000, p); return (b - a) / 60000 })()") - 726.7) < 2)
ok("the picture goes with the sun", ev("""wallpaperFor("/usr/share/backgrounds/dynos/newton-prism-dark.jpg", true)""").endswith("newton-prism-light.jpg"))
ok("a picture of one's own stays", ev("""wallpaperFor("/home/me/newton-sea-dark.jpg", true)""") == "/home/me/newton-sea-dark.jpg")
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
