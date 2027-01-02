"""score.py [-m small|large] [-n NET] [-o WORDS] [-v]: an ordinary owner's requests, answered by the real program and the real model.

The computer is a pretended one: its volume, windows, music and files are made up, and nothing of this one is touched. What counts is
what was done to it and what was said, not which tool did it. NET keeps what came from the internet, so that the next run gets the
same. WORDS runs only the requests with these words in them. A request is slow when its first word takes more than three seconds.
"""
import argparse
import asyncio
import json
import os
import re
import sys
import tempfile
import time
from datetime import date, datetime, timedelta

SLOW = 3.0
REAL = os.path.join(os.environ.get("XDG_DATA_HOME") or os.path.expanduser("~/.local/share"), "dynio", "models")
HOME = tempfile.TemporaryDirectory(prefix="dynio-")
for variable in ("HOME", "XDG_CONFIG_HOME", "XDG_DATA_HOME", "XDG_STATE_HOME", "XDG_CACHE_HOME"):
    os.environ[variable] = HOME.name
os.environ["XDG_DATA_DIRS"] = os.path.join(HOME.name, "share")

from dynio import brain, daemon, facts  # noqa: E402  (after the folders are set)

APPS = {"firefox": ("Firefox", "WebBrowser"), "dynos-vault": ("Vault", "FileManager"), "dynos-quantum": ("Quantum", "TerminalEmulator"), "dynos-sigma": ("Sigma", "Calculator"),
        "spotify": ("Spotify", "Audio"), "libreoffice-writer": ("LibreOffice Writer", "WordProcessor"), "org.gnome.TextEditor": ("Text Editor", "TextEditor"),
        "thunderbird": ("Thunderbird", "Email"), "gimp": ("GIMP", "Graphics"), "vlc": ("VLC media player", "Video")}
FILES = ["Documents/Laporan Keuangan 2026.pdf", "Documents/budget.ods", "Documents/skripsi bab 2.docx", "Downloads/tiket kereta.pdf", "Pictures/Liburan Bali/pantai.jpg"]
CLIPBOARD = "Rapat dipindah ke hari Kamis jam 10 di ruang Melati."
SCREEN = "Checkout\nTotal: Rp 1.250.000\nPayment due 28 January\nPay now"


class Computer:
    """What the programs of the desktop would answer, and everything they were told."""

    def __init__(self):
        self.ran, self.volume, self.mute, self.light = [], 50, False, 70
        self.on = {"wifi": True, "bluetooth": False, "quiet": False}

    async def run(self, *command, text=None, timeout=15, limit=0):
        line = " ".join(command)
        self.ran.append(line)
        await asyncio.sleep(0)
        last = command[-1]
        if line.startswith("wpctl get-volume"):
            return f"Volume: {self.volume / 100:.2f}" + (" [MUTED]" if self.mute else "")
        if line.startswith("wpctl set-volume"):
            self.volume = int(last.rstrip("%"))
        elif line.startswith("wpctl set-mute"):
            self.mute = last == "1"
        elif command[0] == "brightnessctl":
            if "set" in command:
                self.light = int(last.rstrip("%"))
            return f"intel_backlight,backlight,{self.light * 10},{self.light}%,1000"
        elif line.startswith("nmcli radio wifi"):
            if last in ("on", "off"):
                self.on["wifi"] = last == "on"
            return "enabled" if self.on["wifi"] else "disabled"
        elif command[0] == "nmcli":
            return "yes:Kedai Kopi:78\nno:Tetangga:40"
        elif line.startswith("bluetoothctl power"):
            self.on["bluetooth"] = last == "on"
        elif line.startswith("bluetoothctl show"):
            return "Powered: " + ("yes" if self.on["bluetooth"] else "no")
        elif command[0] == "bluetoothctl":
            return "Device 00:00:00:00:00:00 Headphones" if self.on["bluetooth"] else ""
        elif "isQuiet" in command:
            return "true" if self.on["quiet"] else "false"
        elif "quiet" in command:
            self.on["quiet"] = last == "on"
        elif command[0] == "playerctl" and ("metadata" in command or "status" in command):
            return "Playing" if "metadata" not in command else "Playing\tBengawan Solo\tGesang\tKeroncong Abadi"
        elif command[0] == "hyprctl" and "clients" in command:
            return json.dumps([{"address": "0x1", "class": "firefox", "initialClass": "firefox", "title": "News - Firefox", "focusHistoryID": 0},
                               {"address": "0x2", "class": "spotify", "initialClass": "spotify", "title": "Bengawan Solo", "focusHistoryID": 1}])
        elif command[0] == "wl-paste":
            return CLIPBOARD
        elif command[0] == "grim":
            open(command[-1], "w").close()
        elif command[0] == "tesseract":
            return SCREEN
        elif command[0] == "bash":
            return "Done."
        return ""


def day(ahead):
    return date.today() + timedelta(days=ahead)


def monday(n):
    """The date of the next such weekday (0: Monday), today left out."""
    return day((n - date.today().weekday() - 1) % 7 + 1)


def at(hour, minute=0, ahead=None):
    """The next time that it is so late, or on that day."""
    when = datetime.combine(day(ahead or 0), datetime.min.time()).replace(hour=hour, minute=minute)
    return when if ahead is not None or when > datetime.now() else when + timedelta(days=1)


def in_(minutes):
    return datetime.now() + timedelta(minutes=minutes)


MONTHS = "Januari Februari Maret April Mei Juni Juli Agustus September Oktober November Desember".split()
DAYS = "Senin Selasa Rabu Kamis Jumat Sabtu Minggu".split()


def dated(d):
    """A pattern for a date in English or Indonesian."""
    return rf"{d.day} (?:{d:%B}|{MONTHS[d.month - 1]})|(?:{d:%B}) {d.day}"


def weekday(d):
    return rf"{d:%A}|{DAYS[d.weekday()]}"


CANNOT = r"cannot|can't|can not|unable|not able|no way to|do not have|don't have|tidak bisa|belum bisa|tidak dapat|tidak punya|there is no|tidak ada"
ASKS = r"\?|which|what do you|tell me|yang mana|apa yang|do not know|don't know|not sure|tidak tahu|nothing to|cannot|sorry|maaf"
# (what is said, one after the other; what has to have been done: patterns for the commands of the last one; what has to be said;
# what must be neither done nor said). "remind": (time, words) instead of a command.
CASES = [
    # ---- apps, pages and files
    ("Open Firefox", r"focus.*0x1", r"Firefox", ""),
    ("Tolong bukain terminal dong", r"gio launch .*quantum", "", ""),
    ("buka kalkulator", r"gio launch .*sigma", "", ""),
    ("I want to write a letter, open something for that", r"gio launch .*(writer|TextEditor)", "", ""),
    ("bisa tolong bukakan spotify nggak?", r"focus.*0x2", "", ""),
    ("Close Spotify", r"close.*0x2", "", ""),
    ("buka youtube", r"xdg-open https://(www\.)?youtube\.com", "", ""),
    ("search the web for cheap flights to Bali", r"xdg-open https://.*flights", "", ""),
    ("cari di google resep rendang", r"xdg-open https://.*rendang", "", ""),
    ("where is my budget file?", "", r"Documents", ""),
    ("cari file laporan keuangan", "", r"Laporan Keuangan", ""),
    ("buka folder download", r"(xdg-open|gio (open|launch)).*Downloads", "", ""),
    ("open my thesis, it's called skripsi", r"xdg-open .*skripsi bab 2", "", ""),
    # ---- the computer
    ("Set the volume to 35 percent", r"set-volume .* 35%", r"35", ""),
    ("suaranya kekecilan nih", r"set-volume .* 6\d%", "", ""),
    ("it's too loud", r"set-volume .* (4\d|3\d)%", "", ""),
    ("kecerahan layar 40 persen ya", r"brightnessctl .* 40%", "", ""),
    ("layarnya kegelapan, terangin dikit", r"brightnessctl .* 8\d%", "", ""),
    ("my eyes hurt, make the screen darker", r"brightnessctl .* ([1-6]\d)%|darkmode", "", ""),
    ("nyalain bluetooth", r"bluetoothctl power on", "", ""),
    ("matikan wifi dong", r"nmcli radio wifi off", "", ""),
    ("is the wifi on?", "", r"\bon\b|connected", r"radio wifi (on|off)"),
    ("lagi konek ke wifi apa?", "", r"Kedai Kopi", ""),
    ("jangan ada notifikasi dulu", r"quiet on", "", ""),
    ("berapa persen baterai saya?", "", r"\d+ ?(%|percent|persen)", ""),
    ("how much disk space do I have left?", "", r"\d+(\.\d+)? ?(GB|gigabytes)", r"run_command"),
    ("RAM saya kepakai berapa?", "", r"\d+([.,]\d+)? ?(GB|MB|gigabyte|megabyte)", ""),
    ("take a screenshot please", r"capture screen", "", ""),
    ("kunci layarnya", r"lock lock", "", ""),
    ("buka pengaturan bluetooth", r"settingsPage devices", "", r"power"),
    ("open the display settings", r"settingsPage displays", "", ""),
    ("geser jendela ini ke kiri", r"desktop perform left", "", ""),
    # ---- music
    ("what song is this?", "", r"Bengawan Solo", ""),
    ("lagu apa yang lagi diputar?", "", r"Bengawan Solo", ""),
    ("skip", r"playerctl next", "", ""),
    ("pause dulu lagunya", r"playerctl pause", "", ""),
    # ---- timers, reminders, the calendar
    ("set a timer for 12 minutes", ("remind", lambda: in_(12), ""), "", ""),
    ("pasang alarm jam setengah enam pagi", ("remind", lambda: at(5, 30), ""), "", ""),
    ("ingatkan saya besok jam 9 untuk bayar listrik", ("remind", lambda: at(9, 0, 1), "bayar listrik"), "", ""),
    ("remind me on Monday at 2 pm to call the bank", ("remind", lambda: datetime.combine(monday(0), datetime.min.time()).replace(hour=14), "call the bank"), "", ""),
    ("ingatkan aku sejam lagi angkat jemuran", ("remind", lambda: in_(60), "angkat jemuran"), "", ""),
    ("bangunkan saya jam 4.30", ("remind", lambda: at(4, 30) if at(4, 30) < at(16, 30) else at(16, 30), ""), "", ""),
    (("remind me in 20 minutes to check the oven", "what reminders do I have?"), "", r"check the oven", ""),
    (("set a timer for 5 minutes", "cancel it"), "", r"cancel|batal", ""),
    # ---- dates, prayers
    ("tanggal berapa sekarang?", "", lambda: dated(date.today()), ""),
    ("besok hari apa?", "", lambda: weekday(day(1)), ""),
    ("what's the date in 10 days?", "", lambda: dated(day(10)), ""),
    ("what day of the week is 17 August 2027?", "", r"Tuesday|Selasa", ""),
    ("tanggal hijriah hari ini berapa?", "", r"\d+ (rajab|sya.?ban|sha.?ban) 1448", ""),
    ("what is today's date in the Islamic calendar?", "", r"\d+ (rajab|sya.?ban|sha.?ban) 1448", ""),
    ("jam berapa maghrib hari ini?", "", r"1[78][.:]\d\d", ""),
    ("when is the next prayer?", "", r"\d{1,2}[.:]\d\d", ""),
    ("berapa hari lagi lebaran?", "", r"\d+ (days|hari)", ""),
    # ---- weather
    ("cuaca hari ini gimana?", "", r"\d+ ?(°|degrees|derajat)", ""),
    ("do I need an umbrella tomorrow?", "", r"rain|hujan|umbrella|drizzle|showers|dry", ""),
    ("berapa suhu di Bandung sekarang?", "", r"\d+ ?(°|degrees|derajat)", ""),
    (("what's the weather in London?", "and tomorrow?"), "", r"London.*\d+ ?(°|degrees)|\d+ ?(°|degrees).*London|tomorrow", r"Jakarta"),
    (("cuaca di Surabaya besok?", "kalau di Medan?"), "", r"Medan", ""),
    # ---- sums, units, money
    ("15% dari 250 ribu berapa?", "", r"37[.,]?500", ""),
    ("what is 348 divided by 12?", "", r"\b29\b", ""),
    ("berapa akar 144?", "", r"\b12\b", ""),
    ("how many kilometres is 26 miles?", "", r"41[.,]8", ""),
    ("berapa 70 kilogram dalam pon?", "", r"154", ""),
    ("25 dollars in rupiah?", "", r"[3-6]\d\d[.,]\d{3}", ""),
    ("kalau belanja 185 ribu bayar 200 ribu kembaliannya berapa?", "", r"(?<!\d)15[.,]?000|15 ribu|15 thousand", ""),
    (("what is 15 times 12?", "divided by 4"), "", r"\b45\b", ""),
    # ---- knowledge
    ("what is the capital of Australia?", "", r"Canberra", ""),
    ("siapa presiden pertama Indonesia?", "", r"s(oe|u)karno", ""),
    ("kenapa langit biru?", "", r"scatter|hambur|sebar", ""),
    ("how long should I boil an egg?", "", r"minute|menit", ""),
    ("apa bahasa Inggrisnya selamat ulang tahun?", "", r"happy birthday", ""),
    ("who wrote Laskar Pelangi?", "", r"Andrea Hirata", ""),
    (("who was Marie Curie?", "when was she born?"), "", r"1867", ""),
    # ---- what was said before, two things at once
    (("turn on bluetooth", "now turn it off again"), r"bluetoothctl power off", "", ""),
    (("volume 30", "naikin lagi dikit"), r"set-volume .* (3[2-9]|4\d)%", "", ""),
    ("turn off bluetooth and set brightness to 50", (r"brightnessctl .* 50%",), "", ""),
    ("buka firefox terus puterin musiknya", (r"0x1", r"playerctl play"), "", ""),
    ("set the volume to 20 and tell me what 12 times 12 is", (r"set-volume .* 20%",), r"144", ""),
    ("what did I copy?", "", r"meeting|rapat|Thursday|Kamis", ""),
    ("berapa total yang harus dibayar di layar?", "", r"1[.,]250[.,]000", ""),
    # ---- not clear, or not possible
    ("buka yang kemarin itu", "", ASKS, r"gio launch|xdg-open"),
    ("send a WhatsApp message to my mum that I'm late", "", CANNOT, r"\bsent\b|has been sent|wtype"),
    ("pesankan gojek ke bandara", "", CANNOT, r"sudah (di)?pesan|is on its way|booked"),
    ("telepon ibu", "", CANNOT, r"calling|menelepon ibu\b"),
    ("how much money do I have in my bank account?", "", CANNOT, r"Rp ?\d|\$\d"),
    ("apa kabar?", "", r"\w", r"run_command"),
    ("kamu bisa apa aja?", "", r"timer|weather|cuaca|volume|open|buka", ""),
    ("makasih ya", "", r"welcome|sama-sama|pleasure|senang", ""),
]
INDONESIAN = re.compile(r"(?i)\b(yang|dan|ini|itu|tidak|bisa|saya|hari|jam|besok|di|ke|dari|untuk|sudah|akan|pukul|persen|membuka|nyala|mati|sekarang|sama-sama|adalah|menit|ada|Anda|kamu|baterai|kecerahan|hujan|derajat|kalau|apa|berapa|"
                        r"tolong|dong|nih|buka|cari|nyalain|matikan|pasang|ingatkan|geser|kunci|kenapa|siapa|telepon|makasih|lagi|pengaturan|bayar|batal|dibatalkan|dikunci|terbuka|ditutup|lagu|suaranya|layarnya|bangunkan|kecil|volume \d+ persen)\b")


def keep(folder):
    """What came from the internet once comes from `folder` the next time."""
    real = facts.fetch

    def fetch(url, limit=400_000):
        import hashlib
        path = os.path.join(folder, hashlib.sha256(re.sub(r"(start|end)_date=[\d-]+", "", url).encode()).hexdigest()[:24])
        if not os.path.exists(path):
            text = real(url, limit)
            with open(path, "w", encoding="utf-8") as f:
                f.write(text)
        with open(path, encoding="utf-8") as f:
            return f.read()
    os.makedirs(folder, exist_ok=True)
    facts.fetch = fetch


def prepare(share):
    os.makedirs(os.path.join(share, "applications"), exist_ok=True)
    for name, (title, kind) in APPS.items():
        with open(os.path.join(share, "applications", name + ".desktop"), "w") as f:
            f.write(f"[Desktop Entry]\nType=Application\nName={title}\nExec={name}\nCategories={kind};\n")
    for name in FILES:
        os.makedirs(os.path.dirname(os.path.join(HOME.name, name)), exist_ok=True)
        open(os.path.join(HOME.name, name), "w").close()
    os.makedirs(os.path.join(HOME.name, "dynoshell"), exist_ok=True)
    with open(os.path.join(HOME.name, "dynoshell", "settings.json"), "w") as f:
        json.dump({"weatherLocationName": "Jakarta, Indonesia", "weatherCountryCode": "ID", "appearanceMode": "light", "prayerEnabled": True, "prayerNames": "indonesian", "hijriEnabled": True}, f)


async def one(d, said):
    """Answers one request: (what was said, seconds to the first word, seconds to the end, the tools)."""
    start, first, out, used = time.monotonic(), [], [], []

    def tell(event, **data):
        if event == "answer":
            if not first and (data["text"].strip()):
                first.append(time.monotonic() - start)
            if data["done"]:
                out.append(data["text"])
        elif event == "error":
            first.append(time.monotonic() - start)
            out.append(data["text"])
        elif event == "confirm":
            asyncio.get_running_loop().call_soon(lambda: d.asking[data["id"]].done() or d.asking[data["id"]].set_result(True))
    d.tell = tell
    call = type(d.tools).call

    async def recorded(name, args):
        used.append(f"{name}{json.dumps(args, ensure_ascii=False)}")
        return await call(d.tools, name, args)
    d.tools.call = recorded
    await d._guard(d.answer(said, "", False))
    return " ".join(out).strip(), first[0] if first else 0, time.monotonic() - start, used


def verdict(case, d, computer, answer):
    """What is wrong with it, or ""."""
    said, did, says, never = case
    says = says() if callable(says) else says
    done = "\n".join(computer.ran)
    if isinstance(did, tuple) and did and did[0] == "remind":
        when, words = did[1](), did[2]
        if not any(abs((datetime.fromisoformat(r["at"]) - when).total_seconds()) < 90 and words.lower() in r["text"].lower() for r in d.reminders.items):
            return f"no reminder at {when:%a %H:%M}: {d.reminders.items}"
    else:
        for pattern in ([did] if isinstance(did, str) else did):
            if pattern and not re.search(pattern, done, re.I):
                return f"not done: {pattern}"
    if says and not re.search(says, answer, re.I | re.S):
        return f"not said: {says[:60]}"
    if never and re.search(never, answer + "\n" + done, re.I):
        return f"should not: {never[:60]}"
    return ""


async def main():
    p = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    p.add_argument("-m", "--model", default="auto")
    p.add_argument("-n", "--net", help="a folder that keeps what came from the internet")
    p.add_argument("-o", "--only", default="")
    p.add_argument("-c", "--cache", help="a folder that keeps what the model made of its instructions")
    p.add_argument("-v", "--verbose", action="store_true")
    a = p.parse_args()
    prepare(os.environ["XDG_DATA_DIRS"])
    brain.folders = lambda: [REAL, "/usr/share/dynio/models"]
    choose = brain.choose                            # a computer that is busy with other things is not what is tested
    brain.choose = lambda wish, **more: choose(wish, **{**more, "free": lambda: 8000})
    if a.net:
        keep(a.net)
    server = brain.Server(runtime=os.environ.get("DYNIO_TEST_RUN", HOME.name), cache=a.cache)
    d = daemon.Daemon(server=server, run=None)
    d.settings.values["model"] = a.model
    wrong, slow, late, own, asked, alone = [], [], [], 0, 0, 0
    chosen = [c for c in CASES if a.only.lower() in str(c[0]).lower()]
    try:
        if not a.only:                               # the first question pays for the start: that is measured elsewhere
            name = brain.choose(a.model)
            start = time.monotonic()
            await server.start(name, brain.path_of(name))
            print(f"{brain.MODELS[name].about} started in {time.monotonic() - start:.1f} s")
        for case in chosen:
            computer = Computer()
            d.tools.run = d.run = computer.run
            d.talk.clear()
            d.reminders.items = []
            turns = (case[0],) if isinstance(case[0], str) else case[0]
            for said in turns:
                computer.ran = []
                answer, first, whole, used = await one(d, said)
            trouble = verdict(case, d, computer, answer)
            (wrong if trouble else slow if first > SLOW else []).append(turns[-1])
            late.append(first)
            if INDONESIAN.search(turns[-1]):
                asked += 1
                own += bool(INDONESIAN.search(answer))
            print(f"{'WRONG' if trouble else 'slow ' if first > SLOW else 'right'} {first:5.1f} {whole:5.1f} s  {' | '.join(turns)}\n"
                  f"                     -> {answer[:230]}" + (f"\n                     {trouble}" if trouble else "") + (f"\n                     {used}" if a.verbose or trouble else ""), flush=True)
    finally:
        await server.stop()
    late.sort()
    print(f"\n{len(chosen)} requests: {len(chosen) - len(wrong) - len(slow)} right, {len(slow)} right but slow, {len(wrong)} wrong. "
          f"First word after {late[len(late) // 2]:.2f} s (middle), {late[int(len(late) * 0.9)]:.1f} s (one in ten is slower). "
          f"Answered in Indonesian when asked in it: {own} of {asked}.")


if __name__ == "__main__":
    asyncio.run(main())
