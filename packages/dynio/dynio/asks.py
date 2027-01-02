"""What people ask about this computer, the day, the sky and the web, however they put it, in English and Indonesian.

commands.py knows sentences from end to end. A question has too many forms for that, so here it is a bag of words: there must be one
word of the matter, one that shows what is wanted of it, and no word at all that is not known to belong there. "How much RAM is
left?" is about this computer; "What is RAM?" and "How much RAM does a cat need?" are not, and go to the language model.
"""
import re
import urllib.parse
from datetime import timedelta

from . import times

# Words that may stand in any question and change nothing.
SMALL = set("""what what's whats which who who's whose when when's where how how's is are am was be will would can could do does did i i'm i've my me you your we the a an this that it its there of on in at to for with and
have has got right now currently current please tell show give check see know much many long any still left tonight today here time times okay so going get getting just up being
apa apakah apanya siapa kapan gimana bagaimana berapa mana yang ini itu saya aku ku gue gw kamu di ke dari sekarang saat sedang lagi masih tinggal ada punya sudah udah belum akan bakal bisa cek lihat liat kasih tahu tau tolong dong nih
sih ya nya kah laptop laptopku laptopnya komputer komputernya computer mac macbook machine pc hari nih tidak nggak gak ga berapa berapanya banget kira-kira sama dan""".split())
# matter: (its words, what shows the wish, what else may be there)
MATTERS = {
    "battery": ("battery baterai batere batre baterainya batrenya baterenya baterainnya", "", "level percentage percent persen life last lasts lama tahan sisa sisanya charge charged charging dicas diisi ngecas status full penuh remaining"),
    "disk": ("disk storage ssd harddisk hardisk hdd penyimpanan penyimpanannya drive", "free left much space kosong sisa sisanya tersisa penuh full berapa room available", "hard ruang space memori memory internal used using terpakai kepakai size besar ukuran gb gigabyte gigabytes"),
    "memory": ("ram memory memori ramnya memorinya", "much free left used using usage full berapa kepakai terpakai dipakai sisa kosong penuh available", "percent persen gb gigabyte gigabytes"),
    "network": ("wifi network internet jaringan koneksi online wifinya internetnya jaringannya", "connected connection name nama namanya konek terhubung nyambung tersambung pakai pake memakai using online signal sinyal sinyalnya am",
                "which on signal strong kuat bagus"),
    "playing": ("song track music lagu lagunya musik musiknya playing judul judulnya artist penyanyi penyanyinya nyanyi sings singing singer diputar",
                "this playing ini diputar putar judul judulnya name title called now sekarang on sings singing singer nyanyi penyanyi penyanyinya artist", "name title called putar memutar terputar main dimainkan lagu song nyanyiin menyanyikan"),
}
PRAYERS = {"fajr": "fajr fajar subuh shubuh", "sunrise": "sunrise terbit syuruq", "dhuhr": "dhuhr zuhr dhuhur dzuhur zuhur duhur lohor zhuhur", "asr": "asr ashar asar", "maghrib": "maghrib magrib sunset iftar berbuka", "isha": "isha isya isyak",
           "imsak": "imsak imsyak"}
PRAYER = {word: name for name, words in PRAYERS.items() for word in words.split()}
PRAY = set("prayer prayers pray praying salah salat shalat sholat solat sholatnya adzan azan adzannya".split())
PRAY_MORE = set("next berikutnya selanjutnya schedule jadwal jadwalnya jam pukul waktu waktunya lama sampai until till menuju masuk matahari sun besok tomorrow start starts begin mulai buka puasa untuk all semua prayer-time shalat five lima of".split())
FEASTS = [("eid al-fitr", r"(?:hari raya |hari )?(?:idul fitri|idulfitri|lebaran)|eid(?: (?:al|ul)[- ]?fitr)?"), ("eid al-adha", r"(?:hari raya )?(?:idul adha|iduladha|lebaran haji|hari raya kurban)|eid (?:al|ul)[- ]?adha"),
          ("ramadan", r"(?:bulan |awal )?(?:puasa|ramadh?an)(?: month)?"), ("islamic new year", r"(?:the )?islamic new year|tahun baru (?:islam|hijriah|hijriyah)|1 muharram"), ("mawlid", r"(?:the )?mawlid|maulid(?: nabi)?"), ("isra mi'raj", r"isra['’]?(?: dan)? mi['’]?k?raj")]
SKY = set("weather cuaca cuacanya hujan hujannya gerimis rain raining rainy umbrella payung suhu suhunya temperature temperatur degrees derajat panas dingin hot cold warm sunny cerah mendung forecast perkiraan prakiraan jacket coat jaket".split())
RAIN = set("hujan hujannya gerimis rain raining rainy umbrella payung".split())
SKY_MORE = set("like need bring take wear perlu harus bawa butuh pakai pake outside luar morning afternoon evening pagi siang sore malam nanti turun expect expected be kondisi udara looks look should or atau".split())
SITES = {"youtube": "https://www.youtube.com", "gmail": "https://mail.google.com", "google": "https://www.google.com", "google maps": "https://maps.google.com", "maps": "https://maps.google.com", "whatsapp": "https://web.whatsapp.com", "wa": "https://web.whatsapp.com",
         "instagram": "https://www.instagram.com", "ig": "https://www.instagram.com", "facebook": "https://www.facebook.com", "twitter": "https://x.com", "netflix": "https://www.netflix.com", "tiktok": "https://www.tiktok.com", "github": "https://github.com",
         "wikipedia": "https://www.wikipedia.org", "tokopedia": "https://www.tokopedia.com", "shopee": "https://shopee.co.id", "google drive": "https://drive.google.com", "google docs": "https://docs.google.com", "google translate": "https://translate.google.com",
         "amazon": "https://www.amazon.com", "reddit": "https://www.reddit.com", "linkedin": "https://www.linkedin.com", "telegram": "https://web.telegram.org", "spotify": "https://open.spotify.com"}
FOLDERS = {"Downloads": "downloads? unduhan", "Documents": "documents? dokumen", "Pictures": "pictures? photos? gambar foto", "Music": "music musik", "Videos": "videos? video", "Desktop": "desktop", "": "home rumah"}
FOLDER = {name: "|".join(words.split()) for name, words in FOLDERS.items()}
CANNOT = {
    "messages": r"(?:send|kirim(?:kan)?|forward|balas|reply)\b(?! (?:this |the |it )?(?:window|jendela|app)).*\b(?:message|text|email|e-mail|mail|whatsapp|wa|sms|telegram|pesan|surel|chat|dm)\b.*|(?:text|whatsapp|wa|email|dm|chat) (?:my |ke )?(?!app|settings|address)\w+(?: .*)?(?:that|saying|bahwa|kalau|bilang) .+",
    "calls": r"(?:call|phone|ring|telepon|telpon|teleponkan|hubungi|video call) (?!(?:it|this|that|me|a)\b)(?:my )?[\w ]{2,30}|(?:make|start) a (?:phone |video )?call.*",
    "orders": r"(?:order|book|buy|pesan|pesankan|belikan|beliin|beli|pesenin|booking)\b.*\b(?:gojek|grab|gofood|taxi|taksi|cab|uber|ojek|ojol|pizza|food|makan|makanan|ticket|tickets|tiket|hotel|flight|table|pulsa|burger|kopi|coffee)\b.*",
    "money": r"(?:how much (?:money )?(?:do i have )?(?:is )?|what(?:'s| is) |berapa |cek |check |lihat )?(?:money |saldo |uang |the |my |sisa |do i have )*(?:in |di |saldo )?(?:my |the )?(?:bank account|bank balance|account balance|rekening|atm|gopay|ovo|dana|bank)(?: (?:saya|ku|balance|account))?",
    "house": r"(?:(?:turn|switch) (?:on|off) |nyalakan |matikan |hidupkan )(?:the |my )?(?:\w+ )?(?:lights?|lamps?|lampu|lampunya|ac|air con(?:ditioner)?|tv|fan|kipas|kipasnya)(?: (?:kamar|ruang \w+|in the \w+))?",
}
TALK = {
    "thanks": r"(?:(?:ok|okay|oke|great|good|baik|siap|sip) )?(?:thanks|thank you|thank you (?:very|so) much|thanks a lot|cheers|makasih|terima ?kasih|terimakasih|trims|tengkyu|thx)(?: (?:banyak|dynio|ya|yah|a lot|so much))*",
    "hello": r"(?:hi|hello|hey|halo|hai|hei|assalamualaikum|assalamu'alaikum)(?: (?:there|dynio))?|dynio",
    "good morning": r"(?:good morning|selamat pagi|pagi)(?: dynio)?", "good afternoon": r"(?:good afternoon|selamat (?:siang|sore))(?: dynio)?", "good evening": r"(?:good evening|selamat malam)(?: dynio)?",
    "how are you": r"how are you(?: (?:doing|today))*|how's it going|apa kabar(?:nya|mu)?(?: hari ini| dynio)?",
    "who are you": r"(?:who|what) are you|what(?:'s| is) your name|(?:kamu|anda) (?:ini )?siapa|siapa (?:kamu|anda|namamu|nama kamu|dirimu)|namamu siapa|(?:tell me (?:something )?about|introduce) yourself|perkenalkan dirimu|(?:ceritakan |cerita )(?:tentang )?(?:dirimu|diri kamu|diri anda)|are you (?:a |an )?(?:robot|ai|human|real|person)|(?:apakah )?kamu (?:robot|manusia|ai)",
    "here": r"(?:can|do) you hear me|are you there|what are you doing|(?:kamu |apakah kamu )?(?:bisa )?(?:dengar|denger) (?:saya|aku|gue)|(?:kamu )?(?:lagi |sedang )?(?:ngapain|apa)(?: sekarang)? kamu|kamu (?:lagi |sedang )?(?:ngapain|apa)",
    "which": r"(?:open|show me|close|buka|bukakan|tutup|lihat|putar|play) (?:(?:the one|that thing|the thing|that one|that|yang) )(?:from |i had |saya |aku )?(?:(?:itu |ini )?(?:tadi|kemarin|semalam|barusan|minggu lalu)(?: (?:pagi|siang|sore|malam|itu|dulu))*|yesterday|earlier|before|last (?:night|week|time)|this morning)(?: itu| ini| tadi)?",
    "what can you do": r"what (?:all )?(?:can|could) you do(?: for me)?|what are you able to do|(?:kamu |anda |dynio )?(?:bisa|dapat) (?:apa|ngapain|melakukan apa|bantu apa)(?: (?:aja|saja))?|apa (?:aja |saja )?(?:yang )?(?:bisa|dapat) (?:kamu|anda) (?:lakukan|bantu)|help|bantuan",
}


def bag(n):
    return re.findall(r"[\w'’-]+", n)


def _about(words, name, n):
    its, wish, more = (set(w.split()) for w in MATTERS[name])
    known = its | wish | more | SMALL
    return any(w in its for w in words) and (not wish or any(w in wish for w in words)) and all(w in known or w.isdigit() for w in words)


def talk(n):
    return next((("talk", {"about": about}) for about, pattern in TALK.items() if re.fullmatch(pattern, n)), None)


def parse(n, said, now, is_app):
    """(tool, arguments), or None. n: the words in lower case with digits, without the polite ones; said: as they were spoken."""
    if talk(n):
        return talk(n)
    for what, pattern in CANNOT.items():
        if re.fullmatch(pattern, n):
            return "talk", {"about": "no " + what}
    return _faith(n, now) or _sky(n, now) or _computer(n) or _day(n, now) or _look_for(n, said, is_app)


def _computer(n):
    words = bag(n)
    if not 1 < len(words) < 14 or re.match(r"(?:what(?:'s| is)|apa(?: itu)?|apakah) (?:a |an |the )?\w+$", n) and words[-1] not in ("playing", "diputar"):
        return None
    if re.fullmatch(r"(?:is |apakah )?(?:my |the |this )?(?:laptop|laptopnya|mac|macbook|computer|komputer|komputernya|it) (?:charging|plugged in|(?:lagi |sedang |udah |sudah )*(?:dicas|ngecas|di-?charge|ngisi daya))(?: (?:now|belum|nggak|gak|tidak))?", n):
        return "now", {"what": "battery"}
    # "Space" may mean the disk, "memori internal" too.
    if re.search(r"\bspace\b|ruang", n) and not re.search(r"\b(?:window|desktop|mission)", n) and _about(["disk" if w in ("space", "ruang") else w for w in words], "disk", n):
        return "now", {"what": "disk"}
    for what in ("disk", "battery", "memory", "network", "playing"):
        if _about(words, what, n):
            return "now", {"what": what}
    return None


def _faith(n, now):
    """The Hijri date, the prayers, Ramadan and Eid."""
    if re.search(r"\bhijri(?:ah|yah)?(?:nya)?\b|\bislamic? (?:date|calendar|month)|\b(?:kalender|tanggal|bulan) islam\b", n):
        rest = re.sub(r"\bhijri(?:ah|yah)?(?:nya)?\b|\bislam(?:ic)?\b|\b(?:date|today's|tanggal|tanggalnya|calendar|kalender|month|bulan|day|todays|tomorrow|besok|jadi)\b", " ", n)
        if all(w in SMALL for w in bag(rest)):
            return "islamic", {"what": "date", **({"day": "tomorrow"} if re.search(r"tomorrow|besok", n) else {})}
    for name, pattern in FEASTS:
        if re.fullmatch(rf"(?:when(?:'s| is| does)|kapan(?: mulai)?|(?:berapa|tinggal berapa) (?:hari|lama) (?:lagi )?(?:ke |sampai |menuju |mau |masuk )?|how (?:many days|long)(?: is it| are there| is there| left)? (?:until|till|to)) ?(?:next )?(?:{pattern})(?: (?:start|begin|this year|tahun ini|\d{{4}}|mulai|kapan|dimulai))?|(?:{pattern}) (?:kapan|berapa hari lagi|tanggal berapa)(?: ya)?", n):
            return "islamic", {"what": name}
    words = bag(n)
    named = next((PRAYER[w] for w in words if w in PRAYER), None) or ("maghrib" if re.search(r"\bbuka puasa\b", n) else None)
    if not named and not any(w in PRAY for w in words) or not all(w in SMALL or w in PRAY or w in PRAY_MORE or w in PRAYER for w in words):
        return None
    if not re.search(r"\b(?:when|what|time|times|jam|pukul|kapan|berapa|jadwal\w*|schedule|next|berikutnya|selanjutnya|waktu\w*|long|lama|sudah|udah|belum|is)\b", n):
        return None
    day = {"day": "tomorrow"} if re.search(r"\b(?:tomorrow|besok)\b", n) else {"day": "today"} if re.search(r"\b(?:today|hari ini)\b", n) and not re.search(r"\b(?:lagi|long|next)\b", n) else {}
    if named:
        return "islamic", {"what": named, **day}
    if day or re.search(r"\b(?:jadwal\w*|schedule|times|prayers|all|semua|five|lima)\b", n) and not re.search(r"\b(?:next|berikutnya|selanjutnya)\b", n):
        return "islamic", {"what": "prayers", **(day or {"day": "today"})}
    return "islamic", {"what": "next prayer"}


def _sky(n, now):
    """The weather: a place may follow "in" or "di", and a day may be anywhere."""
    place, rest = "", n
    found = re.search(r"\b(?:in|di|at)\b (?!(?:the )?(?:morning|afternoon|evening|luar|sini|here)\b)([a-z][\w'. -]*)$", n)
    if found:
        # The day may follow the place: "in London tomorrow".
        m = re.fullmatch(r"(.+?)((?: (?:today|tomorrow|besok|lusa|hari ini|tonight|nanti malam|now|sekarang|this \w+|on \w+day|hari \w+|gimana|bagaimana|like|nanti|morning|evening|afternoon|pagi|siang|sore|malam|berapa))*)", found[1])
        place, rest = m[1], (n[:found.start()] + m[2]).strip()
    words = bag(rest)
    day = ""
    m = re.search(r"\b(tomorrow|besok|lusa|day after tomorrow)\b", rest) or times.NAMED.search(re.sub(r"\bminggu (?:ini|depan)\b", "", rest))
    if m:
        when = times.day(m[1], now)
        ahead = (when - now.date()).days
        day, words = {0: "today", 1: "tomorrow"}.get(ahead, f"{when:%A}".lower()), [w for w in words if w not in m[0].split() and w not in ("depan", "next")]
    elif re.search(r"\b(?:today|hari ini|tonight|malam|siang|sore|this (?:morning|afternoon|evening)|nanti|forecast|perkiraan|prakiraan|will)\b", rest) or set(words) & RAIN:
        day = "today"
    if not set(words) & SKY or not all(w in SMALL or w in SKY or w in SKY_MORE for w in words) or len(place.split()) > 4 or len(words) < 2 and not (place or day) and words[0] not in ("weather", "cuaca", "cuacanya", "suhu", "suhunya", "temperature"):
        return None
    if re.fullmatch(r"(?:what(?:'s| is)|apa(?: itu)?) (?:a |an )?\w+", rest) and not re.search(r"weather|cuaca|suhu|temperature", rest) or place and set(bag(place)) & (SKY | {"my", "novel", "story", "cerita"}):
        return None
    return "weather", {"place": place, "day": day or "now", **({"about": "rain"} if set(words) & RAIN else {})}


def _day(n, now):
    """Questions about one day: "besok hari apa", "what's the date in 10 days", "17 august what day"."""
    date = r"(?:what(?:'s| is| was| will be)? (?:the )?(?:date|day)(?: of the week)?(?: is| was| will)?(?: it)?(?: be)?|(?:which|what) (?:day|date)(?: of the week)? (?:is|was|falls on|does|will)(?: it)?(?: be)?|hari apa|tanggal berapa|(?:itu )?jatuh (?:di |pada )?hari apa|when is)"
    m = re.fullmatch(rf"{date}(?: itu)? (.+)", n) or re.fullmatch(rf"(.+?) (?:itu )?{date}", n)
    if not m:
        return None
    words = re.sub(r"^(?:on|pada|di) |(?: fall(?: on)?| be| itu)$", "", m[1].strip())
    m = re.fullmatch(r"(?:in )?(\d+) (days?|weeks?|hari|minggu)(?: (?:lagi|from now|from today|ke depan|later|dari sekarang))?|(\d+) (days?|weeks?|hari|minggu) (?:ago|yang lalu|lalu)", words)
    if m:
        count = int(m[1] or m[3]) * (7 if (m[2] or m[4])[0] in "wm" else 1)
        return "dates", {"start": now.date().isoformat(), "days": count if m[1] else -count}
    day = times.day(words, now)
    if not day:
        return None
    ahead = (day - now.date()).days
    return "dates", {"start": now.date().isoformat(), "days": ahead} if abs(ahead) == 1 and not re.search(r"\d", words) else {"start": day.isoformat()}


def _look_for(n, said, is_app):
    """Pages, searches in the web, folders and files."""
    own = lambda words: _own(words, said)
    if n in SITES and not is_app(n):
        return "open_page", {"address": SITES[n]}
    m = re.fullmatch(r"(?:search|cari|carikan|find|look|putar|play|tonton|watch) (?:for )?(.+?) (?:on|in|di|from|dari) (?:the )?youtube|(?:search|open|buka) youtube (?:for|cari|untuk) (.+)|youtube (?!app|music)(.+)", n)
    if m:
        return "open_page", {"address": "https://www.youtube.com/results?" + urllib.parse.urlencode({"search_query": own(next(filter(None, m.groups())))})}
    m = re.fullmatch(r"(?:search|look|google|browse|cari|carikan|googling)(?: (?:on |in |di |up )?(?:the )?(?:web|internet|google|online|browser))?(?: (?:for|about|tentang|soal))? (.+?)(?: (?:on|in|di|from) (?:the )?(?:web|internet|google|browser)| online)?", n)
    if m and (re.match(r"google\b|googling", n) or re.search(r"\b(?:web|internet|google|online|browser)\b", n)):
        return "open_page", {"address": own(m[1])}
    m = re.fullmatch(r"(?:open|launch|go to|show me|show|buka|bukakan|ke|lihat) (?:the |my )?(?:website |situs |web |folder )?(.+?)(?: (?:folder|directory|website|site|web|situs))?(?: saya| ku)?", n)
    if m:
        if m[1] in SITES and not is_app(m[1]):
            return "open_page", {"address": SITES[m[1]]}
        folder = next((name for name, words in FOLDER.items() if re.fullmatch(rf"(?:{words})(?:ku|nya)?", m[1])), None)
        if folder is not None and re.search(r"folder|directory", n) or folder == "Downloads":
            return "open_file", {"path": "~/" + folder if folder else "~"}
    m = re.fullmatch(r"(?:where(?:'s| is| are| did i (?:put|save))|find|locate|look for|search for|cari|carikan|temukan|di ?mana|mana)(?: (?:the|my|a))* (?:(?:file|files|document|berkas|dokumen)(?: (?:called|named|bernama|yang namanya|about|tentang))? (.+)|(.+?) (?:file|files|document|documents|pdf|spreadsheet|berkas|filenya)(?: (?:saya|ku))?)", n)
    if m:
        return "files", {"name": re.sub(r"^(?:the|my|a) | (?:saya|ku)$", "", own(m[1] or m[2]))}
    m = re.fullmatch(r"(?:open|show me|buka|bukakan|lihat)(?: (?:the|my|a))* (?:(?:file|document|berkas|dokumen)(?: (?:called|named|bernama|yang namanya))? (.+)|(.+?) (?:file|document|pdf)|[\w ]+? (?:it's called|it is called|called|named|namanya|yang namanya|bernama) (.+))", n)
    if m:
        return "files", {"name": own(m[1] or m[2] or m[3]), "open": "yes"}
    return None


def _own(words, said):
    """The words as they were spoken, with their capitals."""
    i = said.lower().find(words)
    return said[i:i + len(words)] if i >= 0 else words


# ---- Questions for an encyclopedia

OWN = re.compile(r"\b(?:i|my|me|mine|we|our|you|your|this|that|these|it|he|she|they|his|her|their|here|now|today|tomorrow|yesterday|should|better|best|saya|aku|ku|gue|kita|kamu|anda|ini|itu|dia|nya|mereka|di sini|sekarang|besok|sebaiknya|terbaik|(?!(?:penemu|buku|suku|ilmu|tamu|jamu|paku|baku|kuku|saku|pelaku|perilaku|laku|berlaku|bangku)\b)\w{3,}(?:ku|mu))\b")
ABOUT = re.compile(r"(?:(?P<who>who (?:is|was|are|were)|siapa(?:kah)?(?: itu)?|what (?:is|are|was|were)|what's|who's|apa(?:kah)?(?: itu| yang dimaksud(?: dengan)?)|tell me about|ceritakan tentang|jelaskan(?: tentang| apa itu)?)|who|when|where(?:'s)?|which|what|how (?:tall|high|old|big|large|far|long|deep|heavy|fast|hot|cold|many people)|siapa|kapan|di mana|dimana|apa|berapa (?:tinggi|luas|umur|panjang|jarak|jumlah|berat|dalam|penduduk)) (?P<rest>.+)")
EMPTY = set("the a an is are was were did does do in of on at to for by from with yang di ke dari dan itu adalah oleh pada ada dengan nama name called meaning definition maksud".split())


def topic(said):
    """(the words to look up, whether the question is what or who something is), or None: a question about the world, and not about
    the person, this computer, or what to do."""
    from . import commands
    n = re.sub("^" + commands.POLITE, "", commands.simple(said))
    last = re.fullmatch(r"(.{6,}?) (?:itu )?(apa|siapa|di ?mana|kapan)(?: ya| sih)?", n)
    if last and not ABOUT.fullmatch(n):              # "gunung tertinggi di Indonesia apa?"
        n = f"{last[2]} {last[1]}"
    m = ABOUT.fullmatch(n)
    if not m or OWN.search(m["rest"]) or not 1 <= len(m["rest"].split()) <= 9 or re.search(r"\d+ ?(?:[-+*/x%]|times|kali|plus|minus|dibagi|divided)|bahasa \w+nya|translat|in (?:french|spanish|english|arabic|indonesian|german|japanese)\b|\b(?:mean|artinya|arti)\b", n):
        return None
    words = [w for w in m["rest"].split() if w not in EMPTY]
    book = [w for w in words if w in ("wrote", "written", "author", "menulis", "ditulis", "penulis", "pengarang", "mengarang", "karya")]
    if book:                                     # the search finds the film first
        words = [w for w in words if w not in book and w not in ("book", "novel", "buku")] + ["novel"]
    return (_own(" ".join(words), said) if " ".join(words) in said.lower() else " ".join(words), bool(m["who"]) and len(words) <= 4) if words else None


# What somebody is looking at, or has just copied or marked: it is read before the language model is asked.
SOURCES = {
    "clipboard": r"\b(?:clipboard|papan klip|i (?:just |have )?copied|(?:yang|apa)(?: (?:tadi|baru|baru saja|barusan))?(?: (?:saya|aku|gue|ku))? ?(?:salin|disalin|copy|copas))\b",
    "selection": r"\b(?:(?:selected|highlighted|marked) (?:text|words|paragraph|sentence)|my selection|(?:teks |kalimat |kata )?yang (?:saya |aku |gue )?(?:pilih|dipilih|blok|diblok|sorot|disorot|tandai))\b",
    "screen": r"\b(?:on|from) (?:my |the |this )?screen\b|\b(?:di|pada|dari) (?:layar|screen)(?:ku|nya)?\b|\bbaca(?:kan)? layar|\bread (?:me )?(?:the|my) screen|\b(?:this|that|the) (?:error|warning|pop-?up)\b(?! in my)|\b(?:error|pesan|peringatan) (?:apa )?ini\b",
}
NOT_READ = re.compile(r"\b(?:type|write|ketik\w*|tulis(?:kan|lah)?|screenshot|screen shot|capture|tangkap\w*|record\w*|rekam\w*|put|keep|show|tampilkan|clear|hapus\w*|open|buka\w*|brightness|kecerahan|make|turn|set|change|ubah|atur|ganti|perbesar|perkecil|zoom|move|close|tutup)\b")


def source(said):
    """What has to be read to answer this: "screen", "clipboard", "selection", or ""."""
    from . import commands
    n = commands.simple(said)
    return "" if NOT_READ.search(n) else next((name for name, pattern in SOURCES.items() if re.search(pattern, n)), "")


# ---- What refers to the sentence before

MORE = r"(?:(?:a )?(?:bit |little )?(?:more|higher|further)|lagi(?: (?:dong|sedikit))*|(?:sedikit|dikit) lagi|tambah(?: lagi)?(?: sedikit)?|naikkan(?: (?:lagi|sedikit))*|(?:turn |raise |increase )?it (?:up|higher)(?: (?:more|again|a bit(?: more)?|a little))*|turn it up(?: (?:more|again|a bit(?: more)?|a little))*|(?:masih )?kurang|not enough|again|sekali lagi)"
LESS = r"(?:(?:a )?(?:bit |little )?(?:less|lower)|turunkan(?: (?:lagi|sedikit))*|kurangi(?: (?:lagi|sedikit))*|turn it down(?: (?:more|again|a bit(?: more)?|a little))*|lower it|(?:that's )?too (?:much|high|loud|bright)|(?:ke|ter)(?:banyakan|lalu tinggi)|terlalu (?:keras|terang|tinggi|banyak))"
ON = r"(?:(?:now |and )?(?:turn|switch) (?:it|them|that) (?:back )?on(?: again)?|on again|(?:nyalakan|hidupkan|aktifkan)(?: (?:lagi|kembali|itu))*)"
OFF = r"(?:(?:now |and )?(?:turn|switch) (?:it|them|that) (?:back )?off(?: again)?|off again|(?:matikan|nonaktifkan)(?: (?:lagi|kembali|itu))*)"
AND = r"^(?:(?:and|now|then|so|what about|how about|and what about|and how about|and in|kalau|kalo|terus|lalu|dan|nah|gimana kalau|bagaimana kalau|gimana dengan|bagaimana dengan|trus|untuk|sekarang) )+"
SUMS = {"times": "*", "multiplied by": "*", "kali": "*", "dikali": "*", "dikalikan": "*", "divided by": "/", "dibagi": "/", "bagi": "/", "plus": "+", "add": "+", "tambah": "+", "ditambah": "+", "minus": "-", "less": "-", "subtract": "-", "kurang": "-", "dikurangi": "-"}


def follow(n, last, now, is_app):
    """A short sentence that only makes sense after the one before. last: (tool, arguments, answer) of that one."""
    if not last or len(n.split()) > 8:
        return None
    tool, args, answer = last
    bare = re.sub(AND, "", n)
    bare = re.sub(r" (?:gimana|bagaimana|berapa|then|instead|aja|saja|too|juga)$", "", bare)
    if tool == "setting":
        up = args["name"] in ("volume", "brightness")
        if up:
            for value, pattern in (("up", MORE), ("down", LESS)):
                if re.fullmatch(pattern, bare):
                    # "Again" and "lagi" go on in the same direction.
                    return "setting", {"name": args["name"], "value": args["value"] if re.fullmatch(r"lagi.*|again|sekali lagi|(?:a )?(?:bit |little )?more|(?:sedikit|dikit) lagi", bare) and args["value"] in ("up", "down") else value}
            m = re.fullmatch(r"(?:(?:make it|set it to|to|jadi|ke|jadikan) )?(\d+) ?(?:%|percent|persen)?", bare)
            if m and int(m[1]) <= 100:
                return "setting", {"name": args["name"], "value": m[1]}
        else:
            for value, pattern in (("on", ON), ("off", OFF)):
                if re.fullmatch(pattern, n) or re.fullmatch(pattern, bare):
                    return "setting", {"name": args["name"], "value": value}
    if tool == "weather":
        m = re.fullmatch(r"(?:(?:in|di|at|for) )?(.+)", bare)
        day = times.day(re.sub(r"^(?:on|for|this|hari) ", "", bare), now)
        if day and 0 <= (day - now.date()).days < 7:
            ahead = (day - now.date()).days
            return "weather", {**args, "day": {0: "today", 1: "tomorrow"}.get(ahead, f"{day:%A}".lower())}
        if (bare != n or re.match(r"(?:in|di|at) ", n)) and m and len(m[1].split()) <= 3 and not set(bag(m[1])) & SMALL:
            return "weather", {**args, "place": m[1]}
    if tool == "time_in" and bare != n and len(bare.split()) <= 4 and not set(bag(re.sub(r"^(?:in|di|at) ", "", bare))) & SMALL:
        return "time_in", {"place": re.sub(r"^(?:in|di|at) ", "", bare)}
    if tool == "islamic" and args["what"] not in ("date",):
        name = next((PRAYER[w] for w in bag(bare) if w in PRAYER), None)
        day = {"tomorrow": "tomorrow", "besok": "tomorrow", "today": "today", "hari ini": "today"}.get(bare)
        if name and len(bag(bare)) <= 2:
            return "islamic", {**args, "what": name}
        if day:
            return "islamic", {**args, "what": "prayers" if args["what"] == "next prayer" else args["what"], "day": day}
    if tool == "remind" and re.fullmatch(r"(?:cancel|delete|remove|forget|stop) (?:it|that)|(?:batalkan|hapus|batal)(?: (?:itu|aja|saja|lagi|yang tadi))*(?: itu)?|nggak jadi|gak jadi|tidak jadi", n):
        return "reminders", {"action": "cancel", "which": "last"}
    if tool in ("open_app", "close_app") and args.get("name"):
        if re.fullmatch(r"(?:close|quit) (?:it|that)(?: again)?|tutup(?: (?:lagi|itu|aja|saja))*", bare):
            return "close_app", {"name": args["name"]}
        if re.fullmatch(r"(?:open|reopen) (?:it|that)(?: again)?|buka (?:lagi|kembali)", bare):
            return "open_app", {"name": args["name"]}
    if tool == "files" and re.fullmatch(r"(?:open|show) (?:it|that|the first(?: one)?|them)|buka(?:kan)?(?: (?:itu|yang pertama|saja|aja|filenya|berkasnya))*", bare):
        return "files", {**args, "open": "yes"}
    if tool == "calculate":
        m = re.fullmatch(r"(%s) (?:it |that |itu |by )?(\d[\d.,]*)(?: (?:percent|persen|%%))?" % "|".join(sorted(SUMS, key=len, reverse=True)), bare)
        value = re.search(r"= (-?[\d,]+(?:\.\d+)?)", answer or "")
        if m and value:
            return "calculate", {"expression": f"{value[1].replace(',', '')} {SUMS[m[1]]} {m[2].rstrip('.,')}" + ("%" if re.search(r"percent|persen|%", bare) else "")}
    return None
