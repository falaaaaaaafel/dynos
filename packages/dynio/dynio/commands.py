"""Simple commands, understood without a model: at once, offline, in English and Indonesian.

parse() turns a sentence into the same tool call the language model would make, or into None when
the sentence needs more than this. It only takes a sentence that fits a pattern from end to end.
"""
import re
from datetime import datetime, timedelta

from . import desk, facts

ONES = {w: i for i, w in enumerate("zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen "
                                   "seventeen eighteen nineteen".split())}
TENS = {w: i * 10 for i, w in enumerate("twenty thirty forty fifty sixty seventy eighty ninety".split(), 2)}
SATUAN = {w: i for i, w in enumerate("nol satu dua tiga empat lima enam tujuh delapan sembilan sepuluh sebelas".split())}
POLITE = (r"(?:hey |hi |hai |halo |hello |ok |okay |oke )?(?:dynio |dinio |dineo )?"
          r"(?:(?:can|could|would|will) you |please |just |tolong |coba |mohon |bisa |bisakah |kamu |saya mau |aku mau |i want to |i'd like to )*")
AFTER = r"(?: (?:please|for me|now|right now|thanks|thank you|dong|ya|sekarang|saja|aja|untuk saya|buat saya|dynio))*"
OPEN = r"(?:open|launch|start|run|buka|bukakan|bukain|jalankan)"
ON, OFF = r"(?:on|enable|activate|nyalakan|hidupkan|aktifkan|nyalain)", r"(?:off|disable|deactivate|matikan|nonaktifkan|matiin)"
SWITCHES = {"wifi": r"(?:the )?(?:wi-?fi|wireless)", "bluetooth": r"(?:the )?bluetooth", "dark mode": r"(?:the )?(?:dark mode|dark theme|mode gelap|tema gelap)",
            "do not disturb": r"(?:the )?(?:do not disturb|dnd|jangan ganggu|mode jangan ganggu|mode senyap|focus mode|focus|mode fokus|fokus)"}
LEVELS = {"volume": (r"(?:the )?(?:volume|sound|suara|suaranya|volumenya)", "louder", "quieter|softer"),
          "brightness": (r"(?:the )?(?:screen )?(?:brightness|screen|display|kecerahan|kecerahan layar|layar|layarnya)", "brighter", "dimmer|darker")}
MORE = r"(?:turn up|raise|increase|naikkan|naikan|tambah|besarkan|keraskan|kencangkan|terangkan)"
LESS = r"(?:turn down|lower|reduce|decrease|dim|turunkan|kurangi|kecilkan|pelankan|redupkan)"
CONTROLS = {
    "play": r"(?:play|resume|continue|lanjutkan|putar|mainkan)(?: (?:the )?(?:music|song|video|playback|musik|musiknya|lagu|lagunya|videonya))?",
    "pause": r"(?:pause|jeda|hentikan sementara|stop|hentikan)(?: (?:the )?(?:music|song|video|playback|musik|musiknya|lagu|lagunya|videonya))",
    "next": r"(?:(?:play |go to )?(?:the )?next (?:song|track|one)|skip(?: this| the)?(?: song| track)?|(?:putar )?lagu (?:berikutnya|selanjutnya)|ganti lagu)",
    "previous": r"(?:(?:play |go to )?(?:the )?(?:previous|last) (?:song|track)|(?:putar )?lagu sebelumnya)",
    "screenshot": r"(?:(?:take|make|capture) )?(?:a )?(?:screenshot|screen shot)|(?:ambil |buat )?(?:tangkapan layar|screenshot)|tangkap layar(?:nya)?",
    "lock": r"lock(?: (?:the|my))?(?: (?:screen|computer|laptop|mac))?|kunci (?:layar|layarnya|laptop|komputer)(?:nya)?",
    "sleep": r"(?:go to sleep|sleep|put (?:the |my )?(?:computer|laptop|mac) to sleep|tidurkan (?:laptop|komputer)(?:nya)?)",
    "restart": r"(?:restart|reboot)(?: (?:the |my )?(?:computer|laptop|mac|system))?|(?:mulai ulang|nyalakan ulang|restart)(?: (?:laptop|komputer)(?:nya)?)?",
    "shut down": r"(?:shut ?down|power off|turn off)(?: (?:the |my )?(?:computer|laptop|mac|system))|shut ?down|matikan (?:laptop|komputer)(?:nya)?",
}
UNIT = {"second": 1, "seconds": 1, "sec": 1, "detik": 1, "minute": 60, "minutes": 60, "min": 60, "menit": 60, "hour": 3600, "hours": 3600, "jam": 3600}
SPAN = r"((?:\d+(?:\.\d+)? (?:%s)(?: (?:and|dan|lebih))? ?)+)" % "|".join(sorted(UNIT, key=len, reverse=True))
SUM = {"times": "*", "multiplied by": "*", "kali": "*", "dikali": "*", "plus": "+", "ditambah": "+", "tambah": "+", "minus": "-", "dikurangi": "-", "kurang": "-",
       "divided by": "/", "over": "/", "dibagi": "/", "bagi": "/", "percent of": "% of", "persen dari": "% of", "percent": "%", "persen": "%", "x": "*"}


HOLIDAYS = {"christmas": "25 december", "christmas day": "25 december", "natal": "25 december", "new year": "1 january", "new year's day": "1 january",
            "tahun baru": "1 january", "independence day": "17 august", "hari kemerdekaan": "17 august"}
WHEN = r"(now|right now|sekarang|today|hari ini|tomorrow|besok|this (?:morning|afternoon|evening)|tonight|nanti malam)"
DAY = rf"(?: ?{WHEN})?"
PART = "(?: (?:morning|afternoon|evening))?"
DAYS = {"now": "now", "right now": "now", "sekarang": "now", "tomorrow": "tomorrow", "besok": "tomorrow"}
JOIN = re.compile(r",? (?:and then|and|then|dan|lalu|terus|kemudian) ", re.I)


def digits(text):
    """Number words as digits: "twenty five" and "dua puluh lima" become 25."""
    text = re.sub(r"\bhalf an hour\b|\bsetengah jam\b", "30 minutes", text)
    text = re.sub(r"\b(?:a )?quarter of an hour\b|\bseperempat jam\b", "15 minutes", text)
    text = re.sub(r"\b(?:an?|one) (hour|minute|second)\b", r"1 \1", text)
    text = re.sub(r"\bse(jam|menit|detik)\b", r"1 \1", text)
    text = re.sub(r"\b(%s)[ -](%s)\b" % ("|".join(TENS), "|".join(list(ONES)[1:10])), lambda m: str(TENS[m[1]] + ONES[m[2]]), text)
    text = re.sub(r"\b(%s) puluh(?: (%s))?\b" % ("|".join(list(SATUAN)[2:10]), "|".join(list(SATUAN)[1:10])),
                  lambda m: str(SATUAN[m[1]] * 10 + SATUAN.get(m[2], 0)), text)
    text = re.sub(r"\b(%s) belas\b" % "|".join(list(SATUAN)[2:10]), lambda m: str(SATUAN[m[1]] + 10), text)
    words = {**ONES, **TENS, **SATUAN}
    return re.sub(r"\b(%s)\b" % "|".join(sorted(words, key=len, reverse=True)), lambda m: str(words[m[1]]), text)


def simple(text):
    """Lower case, without punctuation that carries no meaning here."""
    text = text.lower().replace("’", "'").replace("wi-fi", "wifi").replace("wi fi", "wifi")
    text = re.sub(r"[!?;\"“”…]|[.,:](?=\s|$)", " ", text)
    return re.sub(r"\s+", " ", text).strip()


def yes_or_no(text):
    """True or False for a clear answer, None for anything else."""
    words = simple(text)
    if re.fullmatch(r"(?:yes|yeah|yep|yup|sure|ok|okay|go ahead|do it|confirm|please do|yes please|yes do it|ya|iya|iya boleh|boleh|oke|lanjut|lanjutkan|setuju|silakan|sí|si|oui|ja|da|hai|はい|是|是的|好|نعم)", words):
        return True
    if re.search(r"\b(?:no|nope|don't|do not|stop|cancel|never|tidak|nggak|enggak|ngga|jangan|batal|batalkan|nein|non|nej|нет|いいえ|不|لا)\b", words):
        return False
    return None


def parse_all(text, is_app=lambda name: False, now=None):
    """The commands in "open the calculator and turn the volume down", or [] when any part is more than a command."""
    whole = parse(text, is_app, now)
    if whole:
        return [whole]
    parts = [parse(part, is_app, now) for part in JOIN.split(text)]
    return parts if len(parts) > 1 and all(p and p[0] not in ("nothing", "calculate", "remember") for p in parts) else []


def parse(text, is_app=lambda name: False, now=None):
    """(tool, arguments) for a simple command, else None. is_app says whether an app of this name is installed."""
    now = now or datetime.now()
    said = re.sub(r"\s+", " ", text).strip().rstrip(".!?")
    s = simple(text)
    s = re.sub("^" + POLITE, "", s)
    s = re.sub(AFTER + "$", "", s)
    n = digits(s)
    full = lambda pattern, where=None: re.fullmatch(pattern, n if where is None else where)

    if full(r"(?:stop|cancel|never ?mind|be quiet|quiet|shut up|enough|that's all|berhenti|batal|sudah|diam|cukup|tidak jadi)"):
        return "nothing", {}
    if full(r"(?:what(?:'s| is) the time|what time is it|time|the time|jam berapa(?: ini)?|pukul berapa|sekarang jam berapa|jam)"):
        return "now", {"what": "time"}
    if full(r"(?:what(?:'s| is) (?:the date|today's date|today)|what day is (?:it|today)(?: today)?|what date is it(?: today)?|(?:hari ini )?tanggal berapa(?: hari ini| ini)?|"
            r"(?:hari ini |ini )?hari apa(?: hari ini| ini)?)"):
        return "now", {"what": "date"}
    if full(r"(?:(?:what(?:'s| is) (?:the|my) |how(?:'s| is) (?:the|my) |how much |check (?:the |my )?)?battery(?: level| percentage| life)?(?: is left| do i have(?: left)?| left)?|"
            r"(?:berapa )?(?:sisa )?bater(?:ai|e)(?:nya)?(?: (?:berapa|tinggal berapa|sisa berapa))?(?: persen)?)"):
        return "now", {"what": "battery"}

    for name, pattern in SWITCHES.items():
        for value, verb in (("on", ON), ("off", OFF)):
            if full(rf"(?:turn |switch )?{verb} {pattern}|(?:turn |switch )?{pattern} {verb}"):
                return "setting", {"name": name, "value": value}
        if full(rf"is {pattern} on|apakah {pattern} (?:nyala|aktif|menyala)"):
            return "setting", {"name": name, "value": "get"}
    if full(r"(?:(?:turn|switch) (?:on |to )(?:the )?|use )?light (?:mode|theme)|(?:nyalakan |aktifkan |pakai )?(?:mode|tema) terang"):
        return "setting", {"name": "dark mode", "value": "off"}
    if full(r"(?:un-?mute(?: the)?(?: sound| volume)?|(?:nyalakan|hidupkan) suara(?:nya)?|turn (?:the )?sound (?:back )?on)"):
        return "setting", {"name": "mute", "value": "off"}
    if full(r"(?:mute(?: the)?(?: sound| volume)?|matikan suara(?:nya)?|bisukan(?: suara(?:nya)?)?|senyapkan|turn (?:the )?sound off|turn off (?:the )?sound)"):
        return "setting", {"name": "mute", "value": "on"}
    for name, (what, up, down) in LEVELS.items():
        m = full(rf"(?:(?:set|turn|put|change|atur|ubah|setel|jadikan|{MORE}|{LESS}) )?{what}(?: (?:to|at|up to|down to|ke|jadi|menjadi|sampai|di))? (\d+) ?(?:%|percent|persen)?")
        if m and int(m[1]) <= 100:
            return "setting", {"name": name, "value": m[1]}
        if full(rf"{MORE} {what}(?: a (?:bit|little)| sedikit| lagi)*|{what} up|turn {what} up|make it {up}|{up}") or (
                name == "volume" and full(r"lebih keras|kurang keras|(?:keraskan|besarkan) (?:musik|lagu)(?:nya)?|turn (?:the )?music up")):
            return "setting", {"name": name, "value": "up"}
        if full(rf"{LESS} {what}(?: a (?:bit|little)| sedikit| lagi)*|{what} down|turn {what} down|make it (?:{down})|(?:{down})") or (
                name == "volume" and full(r"lebih pelan|terlalu keras|(?:pelankan|kecilkan) (?:musik|lagu)(?:nya)?|turn (?:the )?music down")):
            return "setting", {"name": name, "value": "down"}
        if full(rf"(?:what(?:'s| is) )?{what} level|what(?:'s| is) {what}|berapa {what}|{what} berapa"):
            return "setting", {"name": name, "value": "get"}

    found = _timer(n, said, now)
    if found:
        return found
    for action, pattern in CONTROLS.items():
        if full(pattern):
            return "control", {"action": action}

    m = full(r"(?:use|change|switch|set|ganti|ubah|pakai)(?: (?:your|the|to))*(?: (?:voice|suara|suaramu))?(?: (?:to|jadi|ke|menjadi))? ([a-z]+)(?:'s voice)?", s)
    if m:
        from .voices import find
        if find(m[1]):
            return "voice", {"name": find(m[1]).name}
    m = re.fullmatch(r"(?i)(?:.*?\b)?(?:remember|ingat|ingatlah|catat)(?: that| bahwa| kalau)? (.+)", said) if re.match(r"(?:remember|ingat|ingatlah|catat (?:bahwa|kalau)) (?!me )", s) else None
    if m and not re.match(r"(?i)(?:when|how|who|what|where|the time|to )", m[1]):
        return "remember", {"fact": m[1]}
    if full(r"what do you (?:remember|know)(?: about me)?|apa (?:saja )?yang kamu ingat(?: tentang saya)?"):
        return "memories", {}
    if full(r"forget (?:everything|all(?: of it)?)(?: about me)?|lupakan semua(?:nya)?"):
        return "forget", {}

    m = full(rf"(?:close|quit|exit|tutup|keluar dari) (?:the )?(.+?)(?: app| aplikasi)?", s)
    if m and is_app(_app(m[1])):
        return "close_app", {"name": _app(m[1])}
    m = full(rf"(?:{OPEN}|switch to|go to|focus|show me|pindah ke|bring up) (?:up )?(.+)", s)
    if m:
        if re.fullmatch(r"(?:https?://)?(?:[\w-]+\.)+[a-z]{2,}(?:/\S*)?", m[1]):
            return "open_page", {"address": m[1]}
        if is_app(_app(m[1])):
            return "open_app", {"name": _app(m[1])}
    found = desk.parse(n, re.sub("(?i)^" + POLITE, "", said), is_app)
    if found:
        return "desk", found

    found = _question(n, now)
    if found:
        return found
    m = full(r"(?:what(?:'s| is)|how much is|calculate|work out|compute|berapa(?:kah)?|hitung|hasil(?: dari)?)?(?: hasil(?: dari)?)? ?([\d(].*?)(?: berapa)?")
    if m:
        total = m[1]
        for word in sorted(SUM, key=len, reverse=True):
            total = re.sub(rf"(?<![a-z]){re.escape(word)}(?![a-z])", SUM[word], total)
        if re.fullmatch(r"[\d\s.,()+*/%^-]*(?:% of)?[\d\s.,()+*/%^-]*", total) and re.search(r"\d.*(?:[+*/^-]|% of).*\d", total):
            return "calculate", {"expression": total.strip()}
    return None


def _question(n, now):
    """Questions with an exact answer: the weather, the time elsewhere, days until a date, units and money."""
    m = re.fullmatch(r"what(?:'s| is) the time in (.+?)(?: now)?|what time is it(?: now)? in (.+?)(?: now)?|(?:sekarang )?(?:jam|pukul) berapa(?: sekarang)? di (.+?)(?: sekarang)?", n)
    if m:
        return "time_in", {"place": next(filter(None, m.groups()))}
    m = (re.fullmatch(rf"(?:what(?:'s| is) |how(?:'s| is) |what will )?(?:the )?weather(?:(?: going to)? be)?(?: like| forecast)?{DAY}{PART}(?: (?:in|for|at) (.+?))?{DAY}{PART}", n)
         or re.fullmatch(rf"(?:bagaimana |gimana |apa )?(?:perkiraan )?cuaca(?:nya)?{DAY}(?: di (.+?))?{DAY}(?: bagaimana| gimana)?", n)
         or re.fullmatch(rf"(?:will it|is it going to) rain{DAY}(?: in (.+?))?{DAY}", n)
         or re.fullmatch(rf"(?:apakah |apa )?{WHEN} (?:akan |bakal )?hujan(?: (?:tidak|nggak|gak|ga))?(?: di (.+?))?()", n))
    if m:
        day = m[1] or m[3] or ("today" if re.search(r"forecast|perkiraan| be\b|rain", n) else "now")
        return "weather", {"place": m[2] or "", "day": DAYS.get(day, "today")}
    m = re.fullmatch(r"(?:how (?:many days|long)(?: is it| are there| is there| left)? (?:until|till|to)|(?:berapa|tinggal berapa) hari (?:lagi )?(?:sampai|menuju|ke|hingga)) (?:tanggal )?(.+)", n)
    if m:
        end = facts.date_in(HOLIDAYS.get(m[1], m[1]), now.date())
        return end and ("dates", {"start": now.date().isoformat(), "end": end.isoformat()})
    m = re.fullmatch(r"(?:what(?:'s| is)|how much is|convert|berapa(?:kah)?|how many (?P<other>.+?) (?:is|are|in))? ?(?P<n>\d[\d.,]*) (?P<from>[^\d]+?)(?: (?:in|to|into|ke|dalam|berapa) (?P<to>.+?)| (?:itu )?(?:berapa|jadi) .+?)?", n)
    if m and (m["to"] or m["other"]) and facts.measures(m["from"], m["to"] or m["other"]):
        return "calculate", {"expression": f"{m['n'].rstrip('.,')} {m['from']} in {m['to'] or m['other']}"}
    return None


def _app(name):
    return re.sub(r"^(?:the|my|aplikasi|app) | (?:app|application|browser)$", "", name).strip()


def _timer(n, said, now):
    if re.fullmatch(r"(?:cancel|stop|delete|remove|batalkan|hapus|matikan) (?:the |my |all )?(?:timers?|reminders?|alarms?|pengingat|timernya|alarmnya)", n):
        return "reminders", {"action": "cancel"}
    if re.fullmatch(r"(?:how (?:much|long)(?: time)? (?:is )?left(?: on (?:the|my) timer)?|(?:show|list|what are) (?:me )?(?:my |the )?(?:timers|reminders)|(?:what|which) (?:timers|reminders) do i have|"
                    r"berapa lama lagi(?: timernya)?|(?:apa saja )?pengingat (?:saya|ku))", n):
        return "reminders", {"action": "list"}
    # "a 10 minute timer for the pasta", "remind me in 10 minutes to call", "ingatkan saya 10 menit lagi untuk ..."
    about = r"(?: (?:for|called|to|about|that|untuk|buat|supaya|agar|namanya) (?P<what>.+))?"
    for pattern in (rf"(?:(?:set|start|make|pasang|buat|setel|atur) )?(?:a |the )?timer(?: (?:for|of|selama|untuk))? {SPAN}{about}",
                    rf"(?:(?:set|start|make) )?(?:a |an )?{SPAN}timer{about}",
                    rf"(?:remind me|wake me(?: up)?|ingatkan (?:saya|aku)|bangunkan (?:saya|aku)) (?:in |dalam )?{SPAN}(?:lagi)?{about}"):
        m = re.fullmatch(pattern, n)
        if m:
            seconds = sum(float(a) * UNIT[u] for a, u in re.findall(r"(\d+(?:\.\d+)?) (\w+)", m[1]))
            if 0 < seconds <= 7 * 86400:
                return "remind", {"text": _original(m["what"], said), "at": (now + timedelta(seconds=seconds)).strftime("%Y-%m-%dT%H:%M:%S")}
    m = re.fullmatch(r"(?:remind me|wake me(?: up)?|set an alarm|ingatkan (?:saya|aku)|bangunkan (?:saya|aku)|pasang alarm|setel alarm)(?P<day> tomorrow| besok)? (?:at |for |jam |pukul )"
                     r"(?P<h>\d{1,2})(?:[:.](?P<m>\d\d))?(?: ?(?P<half>am|pm|pagi|siang|sore|malam))?(?P<day2> tomorrow| besok)?" + about, n)
    if m:
        h, minute, half = int(m["h"]), int(m["m"] or 0), m["half"]
        if h > 23 or minute > 59:
            return None
        if half in ("pm", "sore", "malam") or (half == "siang" and h < 11):
            h += 12 if h < 12 else 0
        elif half == "am" and h == 12:
            h = 0
        at = now.replace(hour=h, minute=minute, second=0, microsecond=0)
        if m["day"] or m["day2"]:
            at += timedelta(days=1)
        elif at <= now:
            # "at 5" said at three in the afternoon means five in the afternoon; otherwise the next morning.
            at += timedelta(hours=12) if not half and h < 12 and at + timedelta(hours=12) > now else timedelta(days=1)
        return "remind", {"text": _original(m["what"], said), "at": at.strftime("%Y-%m-%dT%H:%M:%S")}
    return None


def _original(what, said):
    """The words of the reminder as they were said, with their capitals."""
    if not what:
        return ""
    count = len(what.split())
    tail = " ".join(said.split()[-count:])
    return tail if simple(digits(tail.lower())) == simple(what) else what
