#!/usr/bin/env python3
"""When does the next alarm ring, and what happens to those that were due while the computer was off?   usage: alarms_test.py"""
import importlib.machinery, importlib.util, sys
from datetime import datetime, timedelta, timezone
from pathlib import Path

at = str(Path(__file__).resolve().parents[1] / "profile/airootfs/usr/local/lib/dynos/alarms")
loader = importlib.machinery.SourceFileLoader("alarms", at); alarms = importlib.util.module_from_spec(importlib.util.spec_from_loader("alarms", loader)); loader.exec_module(alarms)
failed = 0
def ok(what, good, seen=""):
    global failed; failed += not good; print("OK    " if good else "FAILED", what, "" if good else seen)

now = datetime(2026, 12, 30, 12, 0, tzinfo=timezone(timedelta(hours=7)))      # a Wednesday
def alarm(hour, minute, days=(), when=None): return {"hour": hour, "minute": minute, "days": list(days), **({"ring_time": when.isoformat()} if when else {})}
at = lambda day, hour, minute=0: datetime(2026, 12, day, hour, minute, tzinfo=now.tzinfo)

ok("without alarms there is no timer", alarms.due([], now) == (False, None))
ok("one that is switched off does not count", alarms.due([alarm(13, 0)], now) == (False, None))
ok("the earliest of three", alarms.due([alarm(8, 0, when=at(31, 8)), alarm(13, 0, when=at(30, 13)), alarm(9, 0, when=at(31, 9))], now) == (False, at(30, 13)))
once = [alarm(9, 0, when=at(30, 9))]; ok("one for once that was missed stays for the app to say so", alarms.due(once, now) == (False, None) and once[0]["ring_time"] == at(30, 9).isoformat())
weekly = [alarm(9, 0, [3], at(23, 9))]; ok("a weekly one that was missed rings next week", alarms.due(weekly, now) == (True, now.replace(hour=9) + timedelta(days=7)), weekly)
daily = [alarm(13, 30, range(1, 8), at(29, 13, 30))]; ok("a daily one that was missed yesterday rings today", alarms.due(daily, now) == (True, at(30, 13, 30)), daily)
ok("a second look changes nothing", alarms.due(daily, now) == (False, at(30, 13, 30)))
work = [alarm(7, 0, [1, 2, 3, 4, 5], at(30, 7))]; ok("one for working days goes on tomorrow", alarms.due(work, now)[1] == at(31, 7))
weekend = [alarm(7, 0, [6, 7], at(27, 7))]; ok("one for the weekend waits for Saturday", alarms.due(weekend, now)[1] == datetime(2027, 1, 2, 7, tzinfo=now.tzinfo))
ok("times from another time zone are the same moment", alarms.due([alarm(6, 0, when=datetime(2026, 12, 30, 6, 0, tzinfo=timezone.utc))], now)[1] == at(30, 13))
ok("nonsense is passed over", alarms.due([{"hour": 1, "minute": 1, "days": [], "ring_time": ""}, alarm(13, 0, when=at(30, 13))], now)[1] == at(30, 13))
print("All passed." if not failed else f"{failed} failed."); sys.exit(bool(failed))
