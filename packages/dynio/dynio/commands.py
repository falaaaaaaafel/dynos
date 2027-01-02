"""Simple commands, understood without a model: at once, offline, in English and Indonesian.

parse() turns a sentence into the same tool call the language model would make, or into None when
the sentence needs more than this. It only takes a sentence that fits a pattern from end to end.
"""
import re
from datetime import datetime, timedelta

from . import asks, desk, dev, facts, hand, lessons, times

ONES = {w: i for i, w in enumerate("zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen "
                                   "seventeen eighteen nineteen".split())}
TENS = {w: i * 10 for i, w in enumerate("twenty thirty forty fifty sixty seventy eighty ninety".split(), 2)}
SATUAN = {w: i for i, w in enumerate("nol satu dua tiga empat lima enam tujuh delapan sembilan sepuluh sebelas".split())}
POLITE = (r"(?:hey |hi |hai |halo |hello |ok |okay |oke |eh )?(?:dynio |dinio |dineo )?"
          r"(?:(?:can|could|would|will) you |please |just |tolong |coba |mohon |bisa |bisakah |boleh |minta |kamu |(?:saya|aku|gue|gw) (?:mau|ingin|pengen) |i want to |i'd like to |i need to |let's |now )*")
AFTER = r"(?: (?:please|for me|now|right now|thanks|thank you|dong|donk|ya|yah|yuk|nih|deh|sih|kak|sekarang|saja|aja|untuk saya|buat saya|nggak|enggak|ngga|gak|ga|dynio))*"
# How people say and write it, and the word that the patterns know.
SPOKEN = {"nyalakan": "nyalain|idupin|hidupin", "aktifkan": "aktifin", "matikan": "matiin|matikanlah", "buka": "bukain|bukakan|bukalah", "tutup": "tutupin|tutupkan", "putar": "puterin|putarin|puter|putarkan|setelin", "naikkan": "naikin|naikan",
          "turunkan": "turunin", "besarkan": "gedein|besarin|gedekan", "keraskan": "kerasin|kencengin", "kecilkan": "kecilin", "pelankan": "pelanin", "terangkan": "terangin", "redupkan": "redupin|gelapin|gelapkan", "ambil": "ambilin|ambilkan",
          "pasang": "pasangin|pasangkan", "kunci": "kunciin|kuncikan", "cari": "cariin", "ingatkan": "ingetin|ingatin|inget", "bangunkan": "bangunin", "sedikit": "dikit", "geser": "geserin", "hapus": "hapusin", "batalkan": "batalin",
          "hentikan": "hentiin|berhentiin", "suara": "suaranya", "layar": "layarnya", "kecerahan": "kecerahannya", "volume": "volumenya", "mentok": "mentokin"}
SPOKEN = re.compile(r"\b(?:" + "|".join(f"(?P<w{i}>{words})" for i, words in enumerate(SPOKEN.values())) + r")\b"), list(SPOKEN)
OPEN = r"(?:open|launch|start|run|buka|bukakan|bukain|jalankan)"
ON, OFF = r"(?:on|enable|activate|nyalakan|hidupkan|aktifkan|nyalain)", r"(?:off|disable|deactivate|matikan|nonaktifkan|matiin)"
SWITCHES = {"wifi": r"(?:the )?(?:wi-?fi|wireless)", "bluetooth": r"(?:the )?bluetooth", "dark mode": r"(?:the )?(?:dark mode|dark theme|mode gelap|tema gelap)",
            "do not disturb": r"(?:the )?(?:do not disturb|dnd|jangan ganggu|mode jangan ganggu|mode senyap|focus mode|focus|mode fokus|fokus)"}
QUIET = r"(?:turn|make|keep|put) (?:everything|it all|my laptop|the laptop|my computer) (?:on |to )?(?:quiet|silent|silence)|(?:mode senyap|silent mode)|(?:jangan ada|tidak ada|stop|hentikan|matikan|bisukan|senyapkan|diamkan|no|silence|mute|hide|turn off|pause) (?:the |all |my |semua |any )?(?:notifikasi|notifications?|pemberitahuan|alerts)(?:nya)?(?: sementara)?|(?:jangan ganggu|don't disturb|do not disturb)(?: me| saya| aku)?"
LEVELS = {"volume": (r"(?:the )?(?:volume|sound|suara)", "(?:louder|(?:besarkan|keraskan|kencangkan)(?: lagi)?(?: sedikit)?)", "quieter|softer|(?:kecilkan|pelankan)(?: lagi)?(?: sedikit)?"),
          "brightness": (r"(?:the |my )?(?:screen )?(?:brightness|screen|display|kecerahan|kecerahan layar|layar)", "(?:brighter|terangkan(?: lagi)?(?: sedikit)?)", "dimmer|darker|redupkan(?: lagi)?(?: sedikit)?")}
# Complaints: what is wrong, and what helps.
WRONG = {("volume", "up"): r"(?:(?:suara|volume|musiknya|lagunya|it's|the sound is|the volume is|the music is) )?(?:kekecilan|kepelanan|terlalu (?:pelan|kecil)|kurang (?:keras|kencang|kedengaran|besar)|(?:tidak|nggak|gak|ga) kedengaran|too (?:quiet|low|soft))|i can(?:'t|not) hear (?:it|anything|the (?:music|sound|video))",
         ("volume", "down"): r"(?:(?:suara|volume|musiknya|lagunya|it's|the sound is|the volume is|the music is|that's) )?(?:kekencangan|kekencengan|kekerasan|kegedean|kebesaran|terlalu (?:keras|kencang|besar|berisik)|berisik(?: banget)?|too loud|too noisy)",
         ("brightness", "up"): r"(?:(?:layar|screen|the screen is|my screen is|it's) )?(?:kegelapan|terlalu (?:gelap|redup)|gelap banget|kurang terang|too (?:dark|dim))|i can(?:'t|not) see (?:the|my) screen",
         ("brightness", "down"): r"(?:(?:layar|screen|the screen is|my screen is|it's) )?(?:kesilauan|silau(?: banget)?|keterangan|terlalu (?:terang|silau)|terang banget|too bright)"}
MORE = r"(?:turn up|raise|increase|naikkan|tambah|besarkan|keraskan|kencangkan|terangkan)"
LESS = r"(?:turn down|lower|reduce|decrease|dim|turunkan|kurangi|kecilkan|pelankan|redupkan)"
CONTROLS = {
    "play": r"(?:play|resume|continue|lanjutkan|putar|mainkan)(?: (?:the )?(?:music|song|video|playback|musik|musiknya|lagu|lagunya|videonya))?",
    "pause": r"pause|(?:pause|jeda|hentikan sementara|stop|hentikan)(?: (?:the )?(?:music|song|video|playback|musik|musiknya|lagu|lagunya|videonya))",
    "next": r"(?:(?:play |go to )?(?:the )?next (?:song|track|one|1)|next|skip(?: this| the)?(?: song| track)?|lewati(?: lagu(?:nya)?(?: ini)?)?|(?:putar )?lagu (?:berikutnya|selanjutnya)|ganti lagu)",
    "previous": r"(?:(?:play |go to )?(?:the )?(?:previous|last) (?:song|track)|(?:putar |(?:balik|kembali|mundur)(?: ke)? |ke )?lagu (?:sebelumnya|yang tadi)|(?:go )?back (?:to the|one) (?:previous |last )?(?:song|track))",
    "screenshot": r"(?:(?:take|make|capture) )?(?:a )?(?:screenshot|screen shot)|(?:ambil |buat )?(?:tangkapan layar|screenshot)|tangkap layar(?:nya)?",
    "lock": r"lock(?: (?:the|my))?(?: (?:screen|computer|laptop|mac))?|kunci (?:layar|layarnya|laptop|komputer)(?:nya)?",
    "sleep": r"(?:go to sleep|sleep|put (?:the |my )?(?:computer|laptop|mac) to sleep|tidurkan (?:laptop|komputer)(?:nya)?)",
    "restart": r"(?:restart|reboot)(?: (?:the |my )?(?:computer|laptop|mac|system))?|(?:mulai ulang|nyalakan ulang|restart)(?: (?:laptop|komputer)(?:nya)?)?",
    "shut down": r"(?:shut ?down|power off|turn off)(?: (?:the |my )?(?:computer|laptop|mac|system))|shut ?down|matikan (?:laptop|komputer)(?:nya)?",
}
UNIT = {"second": 1, "seconds": 1, "sec": 1, "detik": 1, "minute": 60, "minutes": 60, "min": 60, "menit": 60, "hour": 3600, "hours": 3600, "jam": 3600}
SPAN = r"((?:\d+(?:\.\d+)? (?:%s)(?: (?:and|dan|lebih))? ?)+)" % "|".join(sorted(UNIT, key=len, reverse=True))
SUM = {"times": "*", "multiplied by": "*", "kali": "*", "dikali": "*", "plus": "+", "ditambah": "+", "tambah": "+", "minus": "-", "dikurangi": "-", "kurang": "-",
       "divided by": "/", "over": "/", "dibagi": "/", "bagi": "/", "percent of": "% of", "persen dari": "% of", "% dari": "% of", "percent": "%", "persen": "%", "x": "*"}


HOLIDAYS = {"christmas": "25 december", "christmas day": "25 december", "natal": "25 december", "new year": "1 january", "new year's day": "1 january",
            "tahun baru": "1 january", "new year's eve": "31 december", "malam tahun baru": "31 december", "valentine's day": "14 february", "hari valentine": "14 february", "hari kartini": "21 april", "independence day": "17 august", "hari kemerdekaan": "17 august"}
WHEN = r"(now|right now|sekarang|today|hari ini|tomorrow|besok|this (?:morning|afternoon|evening)|tonight|nanti malam)"
DAY = rf"(?: ?{WHEN})?"
PART = "(?: (?:morning|afternoon|evening))?"
DAYS = {"now": "now", "right now": "now", "sekarang": "now", "tomorrow": "tomorrow", "besok": "tomorrow"}
JOIN = re.compile(r",? (?:and then|and also|and|then|dan|sama|lalu|terus|trus|kemudian|sekalian|sambil) |[,;.!?] +", re.I)
# How often a reminder comes back, as DynoShell calls it.
EVERY = r"(?:every|each|setiap|tiap)"
REPEATS = [("weekdays", rf"{EVERY} (?:weekday|work(?:ing)? ?day|hari kerja)\b"), ("weekly", rf"{EVERY} (?:hari )?(?=(?:monday|tuesday|wednesday|thursday|friday|saturday|sunday|senin|selasa|rabu|kamis|jumat|jum'at|sabtu|ahad)\b)|{EVERY} hari (?=minggu\b)"),
           ("weekly", rf"{EVERY} (?:week|minggu)\b|\bweekly\b"), ("monthly", rf"{EVERY} (?:month|bulan)\b|\bmonthly\b"), ("yearly", rf"{EVERY} (?:year|tahun)\b|\byearly\b"),
           ("daily", rf"{EVERY} (?:day|hari)\b|\bdaily\b|{EVERY} (?=(?:morning|afternoon|evening|night|pagi|siang|sore|malam)\b)")]
# What only tells, and changes nothing.
TELLS = {"machine", "now", "islamic", "weather", "time_in", "dates", "calculate"}
# Nothing may be taken from behind these: what follows belongs to them.
WHOLE = {"nothing", "calculate", "remember", "remind", "desk", "talk", "files", "open_page", "lessons"}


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


def parse_all(text, is_app=lambda name: False, now=None, last=None):
    """The commands in "open the calculator and turn the volume down", or [] when any part is more than a command."""
    steps, rest = plan(text, is_app, now, last)
    return [] if rest else steps


def plan(text, is_app=lambda name: False, now=None, last=None):
    """(the commands that can be done at once, what is left for the language model). last: what was done before, see asks.follow()."""
    whole = parse(text, is_app, now, last)
    if not whole:                                    # "and what about the prayer times?" when there was nothing before
        bare = parse(re.sub(asks.AND, "", simple(text)), is_app, now)
        whole = bare if bare and bare[0] in TELLS else None
    if whole:
        return [whole], ""
    steps, at, verb = [], 0, ""
    ends = [m.start() for m in JOIN.finditer(text)] + [len(text)]
    starts = [0] + [m.end() for m in JOIN.finditer(text)]
    for start, end in zip(starts, ends):
        part = text[start:end].strip()
        if not part:
            continue
        found = parse(part, is_app, now, (*steps[-1], "") if steps else last)
        if not found and verb:                       # "turn off the Wi-Fi and Bluetooth"
            found = next((f for f in (parse(" ".join(verb.split()[:n]) + " " + part, is_app, now) for n in (1, 2)) if f and f[0] == steps[-1][0]), None)
        if not found or found[0] == "nothing" or len(ends) > 1 and found[0] in ("remember", "desk") and found[1].get("action", "jot") == "jot":
            break
        if not steps or found != steps[-1]:          # "the screen is too dark, make it brighter" is one wish
            steps.append(found)
        at, verb = end, part
    else:
        return steps, ""
    # The rest has to be a sentence of its own, and what came first must not be a part of it.
    rest = JOIN.sub("", text[at:], count=1).strip() if steps else text
    if steps and (len(rest.split()) < 3 or any(s[0] in WHOLE for s in steps)):
        return [], text
    return steps, rest


def formal(n):
    """"nyalain", "matiin" and the like as they stand in a dictionary."""
    pattern, words = SPOKEN
    n = pattern.sub(lambda m: words[next(i for i in range(len(words)) if m[f"w{i}"])], n)
    return re.sub(r"(?<=\w) dulu\b", "", n)


def parse(text, is_app=lambda name: False, now=None, last=None):
    """(tool, arguments) for a simple command, else None. is_app says whether an app of this name is installed."""
    now = now or datetime.now()
    said = re.sub(r"\s+", " ", text).strip().rstrip(".!?")
    if handed := hand.wanted(said):
        return "claude", handed
    if taught := lessons.asked(text, lambda pattern: re.fullmatch(pattern, re.sub("^" + POLITE, "", simple(text)))):
        return "lessons", dict(zip(("action", "said", "means"), taught))
    s = simple(text)
    s = re.sub("^" + POLITE, "", s)
    s = re.sub(AFTER + "$", "", s)
    n = digits(formal(s))
    if last and last[0] in ("time_in", "weather") and last[1].get("place"):
        n = re.sub(r"\b(?:over )?there$", f"in {last[1]['place']}", re.sub(r"\bdi ?sana\b", f"di {last[1]['place']}", n))
    found = asks.follow(n, last, now, is_app) or asks.talk(simple(text))         # "can you" and "kamu bisa" are more than polite there
    if found:
        return found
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
    if full(QUIET):
        return "setting", {"name": "do not disturb", "value": "on"}
    if full(r"(?:(?:turn|switch) (?:on |to )(?:the )?|use )?light (?:mode|theme)|(?:nyalakan |aktifkan |pakai )?(?:mode|tema) terang"):
        return "setting", {"name": "dark mode", "value": "off"}
    if full(r"(?:un-?mute(?: the)?(?: sound| volume)?|(?:nyalakan|hidupkan) suara(?:nya)?|turn (?:the )?sound (?:back )?on)"):
        return "setting", {"name": "mute", "value": "off"}
    if full(r"(?:mute(?: the)?(?: sound| volume)?|matikan suara(?:nya)?|bisukan(?: suara(?:nya)?)?|senyapkan|turn (?:the )?sound off|turn off (?:the )?sound)"):
        return "setting", {"name": "mute", "value": "on"}
    # "Turn the volume up a little": how much is not said, and it goes in steps anyway.
    short = re.sub(r"(?<=\w) (?:just )?(?:by )?(?:an? (?:little|bit|tad|touch|lot)|slightly|some)(?: (?:bit|more))*$", "", n)
    if short != n and re.match(rf"(?:{MORE}|{LESS}|turn|make|volume|brightness)\b.* \w", short):
        n = short
    for (name, value), pattern in WRONG.items():
        # "gelap banget nih layarnya": what it is about may come last.
        if full(rf"(?:{pattern})(?: (?:nih|banget|deh|ya))*" + (r"(?: (?:suara|volume|musiknya|lagunya))?" if name == "volume" else r"(?: layar)?")):
            return "setting", {"name": name, "value": value}
    for name, (what, up, down) in LEVELS.items():
        # "Up by 20", and not "up to 20".
        m = full(rf"{MORE} {what}(?: (?:by|sebesar|sebanyak))? (\d+) ?(?:%|percent|persen)?|(?:turn )?{what} up by (\d+) ?(?:%|percent|persen)?")
        if m:
            return "setting", {"name": name, "value": f"+{m[1] or m[2]}"}
        m = full(rf"{LESS} {what}(?: (?:by|sebesar|sebanyak))? (\d+) ?(?:%|percent|persen)?|(?:turn )?{what} down by (\d+) ?(?:%|percent|persen)?")
        if m:
            return "setting", {"name": name, "value": f"-{m[1] or m[2]}"}
        if full(rf"(?:(?:set|turn|put|{MORE}) )?{what}(?: up)?(?: (?:to|ke|di|sampai|jadi))? (?:the )?(?:max|maximum|full|highest|maksimal|maksimum|mentok|penuh|paling (?:keras|tinggi|terang))|(?:max|maximum|full) {what}"):
            if not full(r"(?:full ?screen|layar penuh)"):
                return "setting", {"name": name, "value": "100"}
        if full(rf"(?:(?:set|turn|put|{LESS}) )?{what}(?: down)?(?: (?:to|ke|di|sampai|jadi))? (?:the )?(?:min|minimum|lowest|minimal|paling (?:kecil|rendah|redup|pelan))"):
            return "setting", {"name": name, "value": "5"}
        if full(rf"(?:(?:set|turn|put|atur|ubah|setel) )?{what}(?: (?:to|at|ke|jadi|di))? (?:half|setengah|separuh)(?:nya)?"):
            return "setting", {"name": name, "value": "50"}
        m = full(rf"(?:(?:set|turn|put|change|atur|ubah|setel|jadikan|{MORE}|{LESS}) )?{what}(?: (?:to|at|up to|down to|ke|jadi|menjadi|sampai|di))? (\d+) ?(?:%|percent|persen)?")
        if m and int(m[1]) <= 100:
            return "setting", {"name": name, "value": m[1]}
        if full(rf"{MORE} {what}(?: a (?:bit|little)| sedikit| lagi)*|{what} up|turn {what} up|make (?:it|{what}) (?:a (?:bit|little) )?{up}|(?:a (?:bit|little) )?{up}|{MORE} {what} sedikit") or (
                name == "volume" and full(r"lebih keras|kurang keras|(?:keraskan|besarkan) (?:musik|lagu)(?:nya)?|turn (?:the )?music up")):
            return "setting", {"name": name, "value": "up"}
        if full(rf"{LESS} {what}(?: a (?:bit|little)| sedikit| lagi)*|{what} down|turn {what} down|make (?:it|{what}) (?:a (?:bit|little) )?(?:{down})|(?:a (?:bit|little) )?(?:{down})|my eyes hurt" if name == "brightness" else
                rf"{LESS} {what}(?: a (?:bit|little)| sedikit| lagi)*|{what} down|turn {what} down|make (?:it|{what}) (?:a (?:bit|little) )?(?:{down})|(?:a (?:bit|little) )?(?:{down})") or (
                name == "volume" and full(r"lebih pelan|terlalu keras|(?:pelankan|kecilkan) (?:musik|lagu)(?:nya)?|turn (?:the )?music down")):
            return "setting", {"name": name, "value": "down"}
        if full(rf"(?:what(?:'s| is) )?{what} level|what(?:'s| is) {what}|how (?:loud|bright) is (?:it|{what})|berapa (?:persen )?{what}|{what} berapa(?: persen)?"):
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

    if full(r"(?:close|tutup) (?:(?:the |this )?(?:current )?window|(?:this|the current) (?:app|one)|jendela(?:nya)?(?: ini| yang ini)?|aplikasi ini)"):
        return "close_app", {"name": "this window"}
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

    found = dev.parse(n, re.sub("(?i)^" + POLITE, "", text.strip()), now)
    if found:
        return found

    found = _question(n, now) or asks.parse(n, re.sub("(?i)^" + POLITE, "", said), now, is_app) or _sum(n)
    if found:
        return found
    return None


# 250 ribu, 2,5 juta, 3 million; and 1.250.000 as it is written in Indonesian.
SIZES = {**dict.fromkeys(("ribu", "rb", "thousand", "k"), 1000), **dict.fromkeys(("juta", "jt", "million"), 10 ** 6), **dict.fromkeys(("miliar", "milyar", "billion"), 10 ** 9), **dict.fromkeys(("triliun", "trillion"), 10 ** 12)}
INDONESIAN = re.compile(r"\b(?:berapa\w*|dari|kali|dibagi|ditambah|dikurangi|tambah|kurang|hitung|persen|ribu|rb|juta|jt|miliar|akar|hasil|dalam|rupiah|dolar|diskon)\b")


def amounts(n):
    """Every amount as plain digits."""
    n = re.sub(r"\b\d{1,3}(?:\.\d{3}){2,}\b", lambda m: m[0].replace(".", ""), n)
    if INDONESIAN.search(n):
        n = re.sub(r"\b\d{1,3}\.\d{3}\b(?!,?\d)", lambda m: m[0].replace(".", ""), n)
        n = re.sub(r"(?<=\d),(?=\d+\b)(?!\d{3}\b)", ".", n)
    return re.sub(r"(?:\brp\.? ?)?\b(\d+(?:\.\d+)?) ?(%s)\b" % "|".join(sorted(SIZES, key=len, reverse=True)), lambda m: f"{float(m[1]) * SIZES[m[2]]:.10g}".replace("e+", "e") if float(m[1]) * SIZES[m[2]] < 1e10 else str(int(float(m[1]) * SIZES[m[2]])), n)


def _sum(n):
    """"15 percent of 80", "akar 144", "150 ribu diskon 20%"."""
    m = re.fullmatch(r"(?:what(?:'s| is)?|how much is|calculate|work out|compute|berapa(?:kah)?|hitung(?:kan)?|hasil(?: dari)?)?(?: hasil(?: dari)?)? ?(.*?\d.*?)(?: (?:itu |jadi )?berapa(?: ya| hasilnya)?| is)?", n)
    if not m:
        return None
    total = amounts(n)[amounts(n).index(amounts(m[1])):] if amounts(m[1]) in amounts(n) else amounts(m[1])
    total = re.sub(r" (?:(?:itu |jadi )?berapa(?: ya| hasilnya)?|is)$", "", total)
    tip = re.fullmatch(r"(\d+(?:\.\d+)?) ?(?:%|percent|persen) (?:tip|tax|vat|pajak|ppn) (?:on|for|of|dari|untuk) (\d+(?:\.\d+)?)(?: (?:dollars?|euros?|pounds?|rupiah))?", total)
    if tip:
        return "calculate", {"expression": f"{tip[1]}% of {tip[2]}"}
    off = re.fullmatch(r"(?:(?:harga|harganya|gaji|total|belanja) )?(\d+(?:\.\d+)?) (?:diskon|potong|dipotong|minus|with) (\d+(?:\.\d+)?) ?(?:%|percent|persen)(?: off| discount)?|(\d+(?:\.\d+)?) ?(?:%|percent|persen) (?:off|discount on|diskon dari) (\d+(?:\.\d+)?)", total)
    if off:
        return "calculate", {"expression": f"{off[1] or off[4]} - {off[2] or off[3]}%"}
    total = re.sub(r"\b(?:the )?(?:square root|sqrt|akar(?: kuadrat| pangkat (?:dua|2))?)(?: (?:of|dari))? (\d+(?:\.\d+)?)", r"sqrt(\1)", total)
    total = re.sub(r" (?:squared|kuadrat)\b", "^2", re.sub(r" (?:cubed)\b", "^3", re.sub(r" (?:to the power of|pangkat) ", "^", total)))
    for word in sorted(SUM, key=len, reverse=True):
        total = re.sub(rf"(?<![a-z]){re.escape(word)}(?![a-z])", SUM[word], total)
    if re.fullmatch(r"(?:[\d\s.,()+*/%^-]|sqrt\()*(?:% of)?[\d\s.,()+*/%^-]*", total) and re.search(r"\d.*(?:[+*/^-]|% of).*\d|sqrt\(\d", total):
        return "calculate", {"expression": total.strip()}
    return None


def _question(n, now):
    """Questions with an exact answer: the weather, the time elsewhere, days until a date, units and money."""
    m = re.fullmatch(r"what(?:'s| is) the time in (.+?)(?: now)?|what time is it(?: now)? in (.+?)(?: now)?|(?:sekarang )?(?:jam|pukul) berapa(?: sekarang)? di (.+?)(?: sekarang)?", n)
    if m and not re.search(r"\b(?:and|dan|what|how|apa|berapa|cuaca|weather)\b", next(filter(None, m.groups()))):
        return "time_in", {"place": next(filter(None, m.groups()))}
    m = re.fullmatch(r"(?:when(?:'s| is)|kapan(?: hari)?|(?:what|which) day is) (.+?)(?: (?:this year|tahun ini))?|(.+?) (?:kapan|tanggal berapa)", n)
    if m and (m[1] or m[2]) in HOLIDAYS:
        return "dates", {"start": facts.date_in(HOLIDAYS[m[1] or m[2]], now.date()).isoformat()}
    m = (re.fullmatch(rf"(?:what(?:'s| is) |how(?:'s| is) |what will )?(?:the )?weather(?:(?: going to)? be)?(?: like| forecast)?{DAY}{PART}(?: (?:in|for|at) (.+?))?{DAY}{PART}", n)
         or re.fullmatch(rf"(?:bagaimana |gimana |apa )?(?:perkiraan )?cuaca(?:nya)?{DAY}(?: di (.+?))?{DAY}(?: bagaimana| gimana)?", n)
         or re.fullmatch(rf"(?:will it|is it going to) rain{DAY}(?: in (.+?))?{DAY}", n)
         or re.fullmatch(rf"(?:apakah |apa )?{WHEN} (?:akan |bakal )?hujan(?: (?:tidak|nggak|gak|ga))?(?: di (.+?))?()", n))
    if m:
        day = m[1] or m[3] or ("today" if re.search(r"forecast|perkiraan| be\b|rain", n) else "now")
        return "weather", {"place": m[2] or "", "day": DAYS.get(day, "today"), **({"about": "rain"} if re.search(r"\brain\b|hujan", n) else {})}
    m = re.fullmatch(r"(?:how (?:many days|long)(?: is it| are there| is there| left)? (?:until|till|to)|(?:berapa|tinggal berapa) hari (?:(?:lagi )?(?:sampai|menuju|ke|hingga)|lagi)) (?:tanggal )?(.+)", n)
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
                    r"berapa lama lagi(?: timernya)?|(?:apa saja |lihat |ada )?(?:pengingat|timer|alarm)(?: (?:saya|aku|ku|apa|apa saja))*)", n):
        return "reminders", {"action": "list"}
    m = re.fullmatch(r"(?:what(?:'s| is| do i have)? (?:on |in )?(?:my )?(?:calendar|schedule|agenda|planned|plans)?|do i have (?:anything|any (?:meetings|appointments|plans|reminders))(?: on| planned)?|what do i have|(?:apa |ada |lihat |apa saja )?(?:jadwal|agenda|acara|kegiatan)(?:ku| saya| aku)?(?: apa(?: saja| aja)?)?)(?: (?:for|on|untuk))? ?(today|tomorrow|hari ini|besok)(?: (?:apa|ada apa)(?: saja| aja)?)?", n)
    if m:
        return "reminders", {"action": "list", "day": "tomorrow" if m[1] in ("tomorrow", "besok") else "today"}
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
    m = re.fullmatch(r"(.{3,40}?),? ((?:remind|wake) me\b.*|(?:ingatkan|bangunkan)\b.*)", n)
    if m and times.find(m[1], now)[0] and not times.find(m[1], now)[1]:          # "besok bangunkan aku jam 5"
        n = f"{m[2]} {m[1]}"
    m = re.fullmatch(r"(?:(?:remind|wake)(?: me)?(?: up)?|ingatkan(?: (?:saya|aku|gue|gw|ku))?|bangunkan(?: (?:saya|aku|gue|gw|ku))?|(?:(?:set|make|create|add|put|pasang|buat|setel|atur|tambah|putar) )?(?:an? |the |my )?(?P<often>daily |weekly |monthly )?(?:alarm|reminder|pengingat))\b ?(?P<wish>.*)", n)
    if m:
        wish, often = (m["often"] or "") + m["wish"], {}
        for name, pattern in REPEATS:
            if re.search(pattern, wish):
                wish, often = re.sub(r"\s+", " ", re.sub(pattern, "", wish, count=1)).strip(), {"repeat": name}
                break
        since = now.replace(hour=0, minute=0, second=0, microsecond=0) if often else now       # "every day at 7" is in the morning, whenever it is said
        when, what = times.find(wish, since)
        if often and not when:                       # "every day" alone
            when, what = times.find(f"{wish} at 9:00", since)
        if often.get("repeat") in ("daily", "weekdays") and when and when <= now:
            when += timedelta(days=1)
        while often.get("repeat") == "weekdays" and when and when.weekday() > 4:
            when += timedelta(days=1)
        if when:                                     # a moment that has passed is said to have passed
            return "remind", {"text": _original(what, said), "at": when.strftime("%Y-%m-%dT%H:%M:%S"), **often}
    return None


def _original(what, said):
    """The words of the reminder as they were said, with their capitals."""
    if not what:
        return ""
    words, count = said.split(), len(what.split())
    for i in range(len(words) - count, -1, -1):
        found = " ".join(words[i:i + count])
        if formal(simple(digits(found.lower()))) == simple(what):
            return found
    return what
