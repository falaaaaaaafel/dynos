"""The language of a question that was written, and Dynio's own sentences in Indonesian.

The tools answer in English. For somebody who asked in Indonesian those sentences are written here a second time, to read and to hear.
A sentence that is not here stays in English: it is never half of both.
"""
import re

ID = set("""apa apakah siapa kapan kenapa mengapa bagaimana gimana berapa mana yang dan atau ini itu tidak nggak gak ga enggak bisa boleh saya aku gue kamu anda hari besok kemarin lusa jam pukul di ke dari untuk buat
sudah udah akan lagi dong nih ya sih deh tolong coba buka bukakan tutup nyalakan matikan hidupkan aktifkan atur ubah naikkan turunkan kecilkan besarkan cari carikan pasang ingatkan bangunkan geser kunci putar lagu musik cuaca
hujan suhu baterai batre layar suara jendela tanggal bulan tahun sekarang sedang masih sisa kalau kalo terus lalu adalah dengan pada sama aja saja juga kali dibagi ditambah dikurangi persen makasih terima kasih selamat pagi siang sore malam
halo hai kabar telepon kirim kirimkan pesan pesankan bayar arti artinya bahasa kata jadwal sholat salat maghrib subuh dzuhur ashar isya lebaran puasa setengah menit detik minggu bikin buatkan jelaskan ceritakan jangan ada
pengaturan nyala gelap terang mati hidup setiap tiap berkas folder kembali batal batalkan cukup berhenti dikit sedikit keras pelan terlalu kurang akar hitung peramban catat catatan
daftar semua lihat cek terakhir terbaru riwayat jumlah baris proyek jalankan jalanin rapikan gunakan pakai pake pindah tarik proses layanan sistem versi paket lokasi jadi jadikan dalam huruf angka kode dekode kompilasi karakter papan klip""".split())
EN = set("""what who when where why how which the a an and or this that is are was were do does did can could would will i you my me your it its in on at to of for from with turn open close set make show tell play stop pause next
time date today tomorrow yesterday weather rain please much many long left remind reminder search find song up down off not no yes thanks thank hello hey good morning evening night
have has should there any about again then cancel take lock help write call send list all run last latest recent files code number version explain convert""".split())


def language(text, before="en"):
    """"id", "en", or "" for another one. A sentence with no word that tells keeps the language of the one before."""
    words = re.findall(r"[^\W\d_]+(?:'[a-z]+)?", text.lower().replace("’", "'"))
    words = [re.sub(r"(?<=\w{3})nya$", "", w) for w in words]
    indonesian, english = sum(w in ID or w.endswith(("in", "kan")) and w[:-2] in ID for w in words), sum(w in EN or w.split("'")[0] in EN and "'" in w for w in words)
    if indonesian != english:
        return "id" if indonesian > english else "en"
    return before if indonesian or len(words) < 3 and text.isascii() else ""


# Words of wishes that are in neither list above, because they tell no language or are rare in a question.
HEARD = {"id": ID | set("mode setel volume timer kecerahan bluetooth tangkapan senyap bisukan".split()),
         "en": EN | set("mode volume timer screen window brightness brighter darker louder quieter dark light sound mute battery screenshot settings bluetooth minutes reading night".split())}


def _slips(a, b):
    """How many letters were added, lost, changed or swapped between two words."""
    before, row = None, list(range(len(b) + 1))
    for i, x in enumerate(a, 1):
        last, row, above = row, [i], before
        for j, y in enumerate(b, 1):
            row.append(min(last[j] + 1, row[-1] + 1, last[j - 1] + (x != y)))
            if i > 1 and j > 1 and x == b[j - 2] and a[i - 2] == y:
                row[j] = min(row[j], above[j - 2] + 1)
        before = last
    return row[-1]


def near(text, language):
    """The sentence again with one word that is not known exchanged for one that sounds alike, the nearest first: "mod" was "mode"."""
    found = []
    for m in re.finditer(r"[^\W\d_]{3,}", text):
        word = m[0].lower()
        if not any(word in known or re.sub("nya$", "", word) in known for known in HEARD.values()):
            for known in HEARD.get(language, ()):
                if known[0] == word[0] and abs(len(known) - len(word)) < 3 and (slips := _slips(word, known)) <= (1 if len(word) < 6 else 2):
                    found.append((slips, known, text[:m.start()] + known + text[m.end():]))
    return [sentence for _, _, sentence in sorted(found)]


WORDS = {"Monday": "Senin", "Tuesday": "Selasa", "Wednesday": "Rabu", "Thursday": "Kamis", "Friday": "Jumat", "Saturday": "Sabtu", "Sunday": "Minggu", "January": "Januari", "February": "Februari",
         "March": "Maret", "May": "Mei", "June": "Juni", "July": "Juli", "August": "Agustus", "October": "Oktober", "December": "Desember", "tomorrow": "besok", "today": "hari ini", "Today": "Hari ini",
         "Tomorrow": "Besok", "yesterday": "kemarin", "Yesterday": "Kemarin", "seconds?": "detik", "minutes?": "menit", "hours?": "jam", "days?": "hari", "weeks?": "minggu", "every": "setiap", "weekday": "hari kerja", "month": "bulan", "year": "tahun", "day": "hari", "and": "dan", "on": "pada hari", "at": "pukul",
         "in": "dalam", "percent": "persen", "a timer": "timer", "of": "dari", "the computer": "komputer"}
SKY = {"clear sky": "cerah", "mostly clear": "sebagian besar cerah", "partly cloudy": "berawan sebagian", "overcast": "mendung", "fog": "berkabut", "freezing fog": "kabut beku", "light drizzle": "gerimis ringan", "drizzle": "gerimis",
       "heavy drizzle": "gerimis lebat", "light rain": "hujan ringan", "rain": "hujan", "heavy rain": "hujan lebat", "light snow": "salju ringan", "snow": "salju", "heavy snow": "salju lebat", "light showers": "hujan sebentar",
       "showers": "hujan sesekali", "violent showers": "hujan sangat lebat", "thunderstorm": "badai petir", "thunderstorm with hail": "badai petir dengan hujan es", "unsettled": "berubah-ubah"}
NAMES = {"Brightness": "Kecerahan", "Dark mode": "Mode gelap", "Do not disturb": "Jangan ganggu", "The sound": "Suara", "Desktop": "Desktop", "the island": "pulau"}
DEGREES = r"-?\d+"


def _w(text):
    """Dates, times and amounts word by word."""
    return re.sub(r"\b(" + "|".join(sorted(WORDS, key=len, reverse=True)) + r")\b", lambda m: next(v for k, v in WORDS.items() if re.fullmatch(k, m[0])), text)


def _sky(text):
    return SKY.get(text, text)


def _n(text):
    """A name of a setting."""
    return NAMES.get(text, text)


# One sentence each: a pattern, and what makes the Indonesian one of it.
SAY = [(re.compile(p), f) for p, f in (
    (r"Here is (?!the (?:code|script|command|text)\b)(.+)\.", lambda m: f"Ini {m[1]}."),
    (r"Opening (.+)\.", lambda m: f"Membuka {m[1]}."),
    (r"Claude has it, in the terminal\. It asks you there before it changes anything\.", lambda m: "Sudah di tangan Claude, di terminal. Di sana ia bertanya dulu sebelum mengubah apa pun."),
    (r"The window is closing\.", lambda m: "Jendelanya ditutup."), (r"There is no window in front\.", lambda m: "Tidak ada jendela di depan."),
    (r"(.+) is closing\.", lambda m: f"Menutup {m[1]}."),
    (r"It is open in your browser\.", lambda m: "Sudah terbuka di peramban."),
    (r"Here are the settings\.", lambda m: "Ini pengaturannya."),
    (r"(?:The )?(volume|brightness|Volume|Brightness)(?: is at)? (\d+) percent\.", lambda m: f"{_n(m[1].capitalize())} {m[2]} persen."),
    (r"(Wi-Fi|Bluetooth|Dark mode|Do not disturb|The sound|Mute) is (on|off)\.", lambda m: f"{_n(m[1])} {'menyala' if m[2] == 'on' else 'mati'}."),
    (r"Playing\.", lambda m: "Diputar."), (r"Paused\.", lambda m: "Dijeda."), (r"Next track\.", lambda m: "Lagu berikutnya."), (r"Previous track\.", lambda m: "Lagu sebelumnya."),
    (r"Screenshot taken\.", lambda m: "Tangkapan layar diambil."), (r"Locked\.", lambda m: "Dikunci."), (r"Good night\.", lambda m: "Selamat malam."), (r"Restarting\.", lambda m: "Memulai ulang."), (r"Goodbye\.", lambda m: "Sampai jumpa."),
    (r"(?:It is|The time is) (\d+:\d\d)\.", lambda m: f"Pukul {m[1].replace(':', '.')}."),
    (r"It is (\w+day \d+ \w+ \d{4})\.", lambda m: f"Hari {_w(m[1])}."),
    (r"The battery is at (\d+) percent( and charging)?(?:, enough for about (.+))?\.", lambda m: f"Baterai {m[1]} persen{' dan sedang diisi' if m[2] else ''}" + (f", cukup untuk sekitar {_w(m[3])}" if m[3] else "") + "."),
    (r"(.+) GB of (.+) GB are free on the disk\.", lambda m: f"{m[1]} GB dari {m[2]} GB di disk masih kosong."),
    (r"(.+) GB of (.+) GB of memory are in use, and (.+) GB are available\.", lambda m: f"{m[1]} GB dari {m[2]} GB memori terpakai, dan {m[3]} GB masih tersedia."),
    (r"You are connected to (.+?)(?:, with a signal of (\d+) percent)?\.", lambda m: f"Terhubung ke {m[1]}" + (f", sinyal {m[2]} persen" if m[2] else "") + "."),
    (r"You are not connected to a network\.", lambda m: "Tidak terhubung ke jaringan."),
    (r"(This is|Paused:) (.+?)(?: by (.+?))?\.", lambda m: f"{'Ini' if m[1] == 'This is' else 'Dijeda:'} {m[2]}" + (f", oleh {m[3]}" if m[3] else "") + "."),
    (r"Nothing is playing\.", lambda m: "Tidak ada yang diputar."),
    (r"I will remind you (.+?)(?:: (.+))?\.", lambda m: f"Saya ingatkan {_w(m[1])}" + (f": {m[2]}" if m[2] else "") + "."),
    (r"You have nothing planned (today|tomorrow)\.", lambda m: f"Tidak ada jadwal {_w(m[1])}."),
    (r"You have no timers or reminders\.", lambda m: "Tidak ada timer atau pengingat."),
    (r"You have (.+)\.", lambda m: "Ada " + "; ".join(re.sub(r"^(.+?) ((?:in|at) \d.*)$", lambda p: f"{'timer' if p[1] == 'a timer' else p[1]} {_w(p[2])}", part) for part in m[1].split("; ")) + "."),
    (r"There was nothing to cancel\.", lambda m: "Tidak ada yang perlu dibatalkan."), (r"Cancelled\.", lambda m: "Dibatalkan."), (r"All (\d+) are cancelled\.", lambda m: f"Ketiganya dibatalkan." if m[1] == "3" else f"Semua {m[1]} dibatalkan."),
    (r"I will remember that\.", lambda m: "Akan saya ingat."), (r"You have not asked me to remember anything\.", lambda m: "Belum ada yang Anda minta saya ingat."),
    (r"You asked me to remember: (.+)\.", lambda m: f"Anda minta saya ingat: {m[1]}."), (r"I have forgotten all of it\.", lambda m: "Semuanya sudah saya lupakan."),
    (r"In (.+) it is (\d+:\d\d) on (.+)\.", lambda m: f"Di {m[1]} pukul {m[2].replace(':', '.')}, {_w(m[3])}."),
    (r"(Today|Tomorrow|Yesterday) (?:is|was) (.+)\.", lambda m: f"{_w(m[1])} {_w(m[2])}."),
    (r"(\d+) days (after|before) (.+) is (.+)\.", lambda m: f"{m[1]} hari {'sesudah' if m[2] == 'after' else 'sebelum'} {_w(m[3])} adalah {_w(m[4])}."),
    (r"From (.+) to (.+) is (\d+) days(?: \((.+)\))?\.", lambda m: f"{m[3]} hari lagi sampai {_w(m[2])}" + (f" ({_w(m[4])})" if m[4] else "") + "."),
    (r"(\d+ \w+ \d{4}) (?:is|was) a (\w+day), (?:that is today|([\d,]+) days (from now|ago))\.",
     lambda m: f"{_w(m[1])} hari {_w(m[2])}, " + ("hari ini." if not m[3] else f"{m[3].replace(',', '.')} hari {'lagi' if m[4] == 'from now' else 'yang lalu'}.")),
    (r"(.+) (begins|is) on (.+), in (\d+) days\.(?: The ministry may still move it by a day\.)?", lambda m: f"{FEAST.get(m[1], m[1])} {'mulai ' if m[2] == 'begins' else ''}{_w(m[3])}, {m[4]} hari lagi. Keputusan resmi bisa bergeser sehari."),
    (r"Today is (\d+) (.+) (\d{4}) in the Hijri calendar\.", lambda m: f"Hari ini {m[1]} {MONTHS.get(m[2], m[2])} {m[3]} Hijriah."),
    (r"(\w+) (today|tomorrow) in (.+) is at (\d+:\d\d)(?:, in (.+))?\.", lambda m: f"{PRAYER.get(m[1], m[1])} {_w(m[2])} di {m[3]} pukul {m[4].replace(':', '.')}" + (f", {_w(m[5])} lagi" if m[5] else "") + "."),
    (r"The next prayer in (.+) is (\w+) at (\d+:\d\d), in (.+)\.", lambda m: f"Sholat berikutnya di {m[1]} {PRAYER.get(m[2], m[2])} pukul {m[3].replace(':', '.')}, {_w(m[4])} lagi."),
    (r"(Today|Tomorrow) in (.+): (Fajr .+)\.", lambda m: f"{_w(m[1])} di {m[2]}: " + re.sub(r"[A-Z]\w+(?= \d)", lambda p: PRAYER.get(p[0], p[0]), m[3]).replace(":", ".") + "."),
    (rf"Now in (.+?)(?:, [^:]*)?: ({DEGREES}) °C, feels like ({DEGREES}) °C, (.+), wind (\d+) km/h\.", lambda m: f"Sekarang di {m[1]} {m[2]} °C, terasa {m[3]} °C, {_sky(m[4])}, angin {m[5]} km/jam."),
    (rf"(?:In (.+?): )?(\w+): (.+?), ({DEGREES}) to ({DEGREES}) °C, (\d+)% chance of rain\.", lambda m: f"{_w(m[2])}{f' di {m[1]}' if m[1] else ''}: {_sky(m[3])}, {m[4]} sampai {m[5]} °C, peluang hujan {m[6]}%."),
    (r"Yes, rain is likely\.", lambda m: "Ya, kemungkinan besar hujan."), (r"Perhaps: some rain is possible\.", lambda m: "Mungkin: bisa turun hujan."), (r"No, rain is not likely\.", lambda m: "Tidak, kecil kemungkinan hujan."),
    (r"Source: (.+)\.", lambda m: f"Sumber: {m[1]}."),
    (r"(.+) = (.+?)(?: \(European Central Bank reference rate of (.+)\))?", lambda m: _comma(m[1]).replace("% of ", "% dari ") + " = " + _comma(m[2]) + (f" (kurs acuan Bank Sentral Eropa, {_w(m[3])})" if m[3] else "")),
    (r"I found (.+) in (.+)\.", lambda m: f"Ketemu: {m[1]}, di {m[2]}."), (r"I found (\d+), the newest first: (.+)\.", lambda m: f"Ada {m[1]}, yang terbaru dulu: {m[2].replace(' in ', ' di ')}."),
    (r"No file has (.+) in its name\.", lambda m: f"Tidak ada berkas dengan nama {m[1]}."),
    (r"There is no app called (.+) on this computer\.", lambda m: f"Tidak ada aplikasi bernama {m[1]} di komputer ini."), (r"(.+) is not open\.", lambda m: f"{m[1]} tidak sedang terbuka."),
    (r"I could not reach the internet for that\.", lambda m: "Internet tidak bisa dihubungi untuk itu."), (r"I could not find a place called (.+)\.", lambda m: f"Saya tidak menemukan tempat bernama {m[1]}."),
    (r"All right, I have left it\.", lambda m: "Baik, tidak jadi."), (r"I wrote it down\.", lambda m: "Sudah saya catat."), (r"Hello, I am (\w+)\.", lambda m: f"Halo, saya {m[1]}."),
    (r"On the left\.", lambda m: "Di kiri."), (r"On the right\.", lambda m: "Di kanan."), (r"In the middle\.", lambda m: "Di tengah."), (r"Full screen on or off\.", lambda m: "Layar penuh nyala atau mati."), (r"Minimized\.", lambda m: "Dikecilkan."),
    (r"Zoomed\.", lambda m: "Diperbesar."), (r"Back to its size\.", lambda m: "Kembali ke ukurannya."), (r"The others are hidden\.", lambda m: "Yang lain disembunyikan."), (r"Here are all windows\.", lambda m: "Ini semua jendela."),
    (r"Here is the desktop\.", lambda m: "Ini desktopnya."), (r"Mission Control\.", lambda m: "Mission Control."), (r"Drag over what you want\.", lambda m: "Seret di atas bagian yang diinginkan."), (r"Drag over the text\.", lambda m: "Seret di atas teksnya."),
    (r"Click on the color\.", lambda m: "Klik warnanya."), (r"Recording the screen\.", lambda m: "Layar sedang direkam."), (r"The recording has ended\.", lambda m: "Rekaman selesai."), (r"Here you are\.", lambda m: "Silakan."),
    (r"The teleprompter\.", lambda m: "Teleprompter."), (r"Here are your notes\.", lambda m: "Ini catatan Anda."), (r"Desktop (\d)\.", lambda m: f"Desktop {m[1]}."), (r"Here it is\.", lambda m: "Ini dia."),
    (r"I have typed it\.", lambda m: "Sudah saya ketik."),
    (r"Here is the (code|script|command)(?:, (\d+) lines(?: of ([^.]+))?)?\.", lambda m: f"Ini {dict(code='kodenya', script='skripnya', command='perintahnya')[m[1]]}" + (f", {m[2]} baris" + (f" {m[3]}" if m[3] else "") if m[2] else "") + "."),
    (r"Here is the text\.", lambda m: "Ini teksnya."), (r"It is in the clipboard\.", lambda m: "Sudah ada di papan klip."), (r"I could not put it into the clipboard\.", lambda m: "Saya tidak bisa menaruhnya di papan klip."),
    (r"It is not complete: I cannot write more at once\.", lambda m: "Belum lengkap: saya tidak bisa menulis lebih banyak sekaligus."), (r"It still has a mistake: (.+)\.", lambda m: f"Masih ada kesalahan: {m[1]}."),
    (r"Claude can do more: say \"ask Claude\"\.", lambda m: "Claude bisa lebih: bilang \"minta Claude\"."),
    (r"It deletes something: read it before you run it\.", lambda m: "Ada yang dihapus olehnya: baca dulu sebelum dijalankan."), (r"I read only the first ([\d,]+) of ([\d,]+) (lines|characters)\.", lambda m: f"Saya hanya membaca {m[1].replace(',', '.')} dari {m[2].replace(',', '.')} {dict(lines='baris', characters='huruf')[m[3]]} pertama."),
    (r"Tell me in one sentence what you need\.", lambda m: "Sebutkan dalam satu kalimat apa yang Anda butuhkan."), (r"I found nothing to work with\. Select it or copy it first, and ask me again\.", lambda m: "Saya tidak menemukan bahannya. Pilih atau salin dulu, lalu tanya lagi."),
    (r"That is too long for me to give back whole\. I can take about ([\d,]+) characters at once\. Give me one part of it\.", lambda m: f"Itu terlalu panjang untuk saya kembalikan utuh. Saya bisa menerima sekitar {m[1].replace(',', '.')} huruf sekaligus. Beri saya satu bagian saja."),
    (r"You are welcome\.", lambda m: "Sama-sama."), (r"Hello\. What can I do for you\?", lambda m: "Halo. Ada yang bisa saya bantu?"), (r"Good (morning|afternoon|evening)\. What can I do for you\?", lambda m: {"morning": "Selamat pagi.", "afternoon": "Selamat siang.", "evening": "Selamat malam."}[m[1]] + " Ada yang bisa saya bantu?"),
    (r"I am well, thank you\. What can I do for you\?", lambda m: "Baik, terima kasih. Ada yang bisa saya bantu?"),
    (r"Which one do you mean\? Tell me the name of the app or the file\.", lambda m: "Yang mana maksudnya? Sebutkan nama aplikasi atau berkasnya."),
    (r"Yes, I am here\. What can I do for you\?", lambda m: "Ya, saya di sini. Ada yang bisa saya bantu?"),
    (r"I am Dynio, the assistant of this computer\. Everything you tell me stays on it\.", lambda m: "Saya Dynio, asisten komputer ini. Yang Anda katakan tetap di komputer ini."),
    (r"I open apps, files and pages, change the volume, brightness, Wi-Fi and Bluetooth, set timers and reminders, and tell you the weather, the date, prayer times, sums and facts\.",
     lambda m: "Saya bisa membuka aplikasi, berkas, dan halaman web, mengatur volume, kecerahan, Wi-Fi, dan Bluetooth, memasang timer dan pengingat, serta memberi tahu cuaca, tanggal, waktu sholat, hitungan, dan fakta."),
    (r"I cannot send messages or mail\. I can open the app for you\.", lambda m: "Saya tidak bisa mengirim pesan atau surel. Saya bisa membukakan aplikasinya."),
    (r"I cannot make calls\.", lambda m: "Saya tidak bisa menelepon."), (r"I cannot order, book or buy anything\.", lambda m: "Saya tidak bisa memesan atau membeli apa pun."),
    (r"I cannot see your bank account\.", lambda m: "Saya tidak bisa melihat rekening bank Anda."), (r"I cannot control lamps and other things in the house\.", lambda m: "Saya tidak bisa mengatur lampu dan alat lain di rumah."),
)]
FEAST = {"Ramadan": "Ramadan", "Eid al-Fitr": "Idul Fitri", "Eid al-Adha": "Idul Adha", "The Islamic new year": "Tahun baru Hijriah", "Mawlid": "Maulid Nabi", "Isra Mi'raj": "Isra Mikraj"}
PRAYER = {"Fajr": "Subuh", "Sunrise": "Terbit", "Dhuhr": "Dzuhur", "Asr": "Ashar", "Maghrib": "Maghrib", "Isha": "Isya", "Imsak": "Imsak"}
MONTHS = dict(zip(("Muharram", "Safar", "Rabi al-Awwal", "Rabi al-Thani", "Jumada al-Ula", "Jumada al-Akhirah", "Rajab", "Shaban", "Ramadan", "Shawwal", "Dhu al-Qadah", "Dhu al-Hijjah"),
                  "Muharam Safar Rabiulawal Rabiulakhir Jumadilawal Jumadilakhir Rajab Syakban Ramadan Syawal Zulkaidah Zulhijah".split()))


def _comma(text):
    """1,234.5 as it is written in Indonesian: 1.234,5."""
    return re.sub(r"\d[\d,]*(?:\.\d+)?", lambda m: m[0].replace(",", "\0").replace(".", ",").replace("\0", "."), text)


TOLD = {}


def both(english, indonesian):
    """A sentence that was made in both languages at once (dev.py). Only the last ones are kept, until they are said."""
    TOLD.pop(english, None)
    TOLD[english] = indonesian
    while len(TOLD) > 8:
        TOLD.pop(next(iter(TOLD)))
    return english


def indonesian(text):
    """The sentences in Indonesian, or as they are when one of them is not known here."""
    if text in TOLD:
        return TOLD[text]
    out = []
    for part in re.split(r"(?<=[.?!)])\s+(?=[A-Z\d])", text.strip()) if not any(p.fullmatch(text.strip()) for p, _ in SAY) else [text.strip()]:
        found = next(((m, make) for m, make in ((p.fullmatch(part), make) for p, make in SAY) if m), None)
        if not found:
            return text
        out.append(found[1](found[0]))
    return " ".join(out)
