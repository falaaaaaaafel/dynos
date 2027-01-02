"""What Dynio keeps between two starts: the settings, what it was asked to remember, and reminders.

Plain JSON files that only the user can read. Conversations are not among them unless the user turns
the history on.
"""
import json
import os
import re
import tempfile
from datetime import datetime, timedelta

from . import facts, voices


def folder(variable, default):
    return os.path.join(os.environ.get(variable) or os.path.expanduser(default), "dynio")


def load(path, default):
    try:
        with open(path, encoding="utf-8") as f:
            found = json.load(f)
        return found if isinstance(found, type(default)) else default
    except (OSError, ValueError):
        return default


def save(path, data):
    """Whole or not at all: a crash while writing leaves the old file."""
    os.makedirs(os.path.dirname(path), mode=0o700, exist_ok=True)
    handle, new = tempfile.mkstemp(dir=os.path.dirname(path))
    with os.fdopen(handle, "w", encoding="utf-8") as f:
        json.dump(data, f, ensure_ascii=False, indent=1)
    os.replace(new, path)


class Settings:
    CHOICES = {"voice": [v.name for v in voices.VOICES], "model": ["auto", "small", "large"], "history": [False, True], "learn": [True, False], "place": None}

    def __init__(self):
        self.path = os.path.join(folder("XDG_CONFIG_HOME", "~/.config"), "settings.json")
        self.data = os.path.join(folder("XDG_DATA_HOME", "~/.local/share"), "")
        self.values = {"voice": voices.DEFAULT, "model": "auto", "history": False, "learn": True, "place": ""}
        for name, value in load(self.path, {}).items():
            if self.fits(name, value):
                self.values[name] = value

    def fits(self, name, value):
        if name not in self.CHOICES:
            return False
        return any(value is c or value == c and type(value) is type(c) for c in self.CHOICES[name]) if self.CHOICES[name] else isinstance(value, str) and len(value) <= 100

    def __getitem__(self, name):
        return self.values[name]

    def set(self, name, value):
        if name == "voice" and voices.find(value):
            value = voices.find(value).name
        if not self.fits(name, value):
            raise ValueError(f"{value} is not a choice for {name}.")
        self.values[name] = value
        save(self.path, self.values)

    # ---- What the user asked to remember

    def notes(self):
        return [n for n in load(self.data + "notes.json", []) if isinstance(n, str)]

    def remember(self, fact):
        fact = re.sub(r"\s+", " ", fact).strip()[:200]
        save(self.data + "notes.json", [n for n in self.notes() if n != fact][-19:] + [fact])      # twenty at most: they are read with every question

    def forget(self):
        for name in ("notes.json", "history.jsonl"):
            if os.path.exists(self.data + name):
                os.remove(self.data + name)

    def log(self, said, answer):
        if self["history"]:
            os.makedirs(self.data, mode=0o700, exist_ok=True)
            with open(os.open(self.data + "history.jsonl", os.O_WRONLY | os.O_CREAT | os.O_APPEND, 0o600), "a", encoding="utf-8") as f:
                f.write(json.dumps({"at": datetime.now().isoformat(timespec="seconds"), "user": said, "dynio": answer}, ensure_ascii=False) + "\n")


class Reminders:
    """Timers and reminders. Times are wall-clock times, so they stay right when the computer sleeps."""

    def __init__(self, changed=lambda: None):
        self.path = os.path.join(folder("XDG_STATE_HOME", "~/.local/state"), "reminders.json")
        self.changed, self.newest = changed, None
        self.items = [r for r in load(self.path, []) if isinstance(r, dict) and isinstance(r.get("text"), str) and moment(r.get("at"))]

    def _save(self):
        self.items.sort(key=lambda r: r["at"])
        if self.items:
            save(self.path, self.items)
        elif os.path.exists(self.path):           # with the file there, Dynio starts with the desktop (dynio-reminders.service)
            os.remove(self.path)
        self.changed()

    def add(self, text, at, now=None):
        now, at = now or datetime.now(), moment(at)
        if not at:
            raise ValueError("I need a date and a time, such as 2026-12-31T09:00.")
        if at <= now:
            raise ValueError(f"{at:%H:%M} on {facts.spoken_date(at)} has already passed. It is {now:%H:%M} on {facts.spoken_date(now)}.")
        self.newest = {"text": text.strip()[:300], "at": at.isoformat(timespec="seconds")}
        self.items.append(self.newest)
        self._save()
        left = (at - now.replace(microsecond=0)).total_seconds()         # "in two hours" is not 1 hour and 59 minutes
        when = "in " + span(round(left)) if left < 3 * 3600 else f"at {facts.spoken_time(at)}" + day_of(at, now)
        return f"I will remind you {when}" + (f": {text.strip()}." if text.strip() else ".")

    def cancel(self, last=False):
        """All of them, or the one that was set last."""
        count = min(1, len(self.items)) if last else len(self.items)
        self.items = [r for r in self.items if r is not self.newest] if last and self.newest in self.items else [] if not last else self.items[:-1]
        self._save()
        return "There was nothing to cancel." if not count else "Cancelled." if count == 1 else f"All {count} are cancelled."

    def spoken(self, now=None, day=""):
        """All that is coming, or what there is today or tomorrow."""
        now = now or datetime.now()
        listed = [(moment(r["at"]), r["text"]) for r in self.items] + calendar(now)
        if day:
            listed = [(at, text) for at, text in listed if at.date() == now.date() + timedelta(days=day == "tomorrow")]
        if not listed:
            return f"You have nothing planned {day}." if day else "You have no timers or reminders."
        parts = []
        for at, text in sorted(listed)[:8]:
            left = (at - now).total_seconds()
            when = "in " + span(max(1, round(left))) if left < 3600 else f"at {facts.spoken_time(at)}" + day_of(at, now)
            parts.append(f"{text} {when}" if text else f"a timer {when}")
        return "You have " + "; ".join(parts) + "."

    def due(self, now=None):
        """The reminders whose time has come. They are taken off the list."""
        now = now or datetime.now()
        ready = [r for r in self.items if moment(r["at"]) <= now]
        if ready:
            self.items = [r for r in self.items if r not in ready]
            self._save()
        return ready


def moment(text):
    try:
        found = datetime.fromisoformat(str(text).strip().replace(" ", "T").rstrip("Z"))
        return found.replace(tzinfo=None)
    except ValueError:
        return None


def span(seconds):
    """90 -> "1 minute and 30 seconds"."""
    parts = []
    for size, name in ((86400, "day"), (3600, "hour"), (60, "minute"), (1, "second")):
        count, seconds = divmod(int(seconds), size)
        if count:
            parts.append(f"{count} {name}{'s' if count > 1 else ''}")
    return " and ".join(parts[:2])


def day_of(at, now):
    days = (at.date() - now.date()).days
    return "" if days == 0 else " tomorrow" if days == 1 else f" on {at:%A}" if days < 7 else f" on {facts.spoken_date(at)}"


def occurs(repeat, first, day):
    """Whether a reminder that started on the day `first` falls on `day`. The 31st becomes the last day of a shorter month."""
    last = (day.replace(day=28) + timedelta(days=4)).replace(day=1) - timedelta(days=1)
    same = day.day == min(first.day, last.day)
    return day >= first and {"daily": True, "weekdays": day.weekday() < 5, "weekly": (day - first).days % 7 == 0, "monthly": same,
                             "yearly": same and day.month == first.month}.get(repeat, day == first)


def calendar(now):
    """What DynoShell's calendar holds for the next seven days. Dynio only reads it: DynoShell writes the file."""
    root = os.environ.get("XDG_CONFIG_HOME") or os.path.expanduser("~/.config")
    out = []
    for r in load(os.path.join(root, "dynoshell/reminders.json"), []):
        at = moment(r.get("at")) if isinstance(r, dict) and not r.get("done") else None
        for ahead in range(8 if at else 0):
            day = now.date() + timedelta(days=ahead)
            if occurs(r.get("repeat"), at.date(), day) and now <= datetime.combine(day, at.time()) < now + timedelta(days=7):
                out.append((datetime.combine(day, at.time()), str(r.get("title", ""))[:100]))
                break
    return out
