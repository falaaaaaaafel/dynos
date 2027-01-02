"""From written text to what the voice reads: whole sentences and plain words, in English or Indonesian."""
import re

from . import tongue

# A full stop after one of these does not end a sentence.
ABBREVIATIONS = {"mr", "mrs", "ms", "dr", "prof", "st", "vs", "etc", "e.g", "i.e", "approx", "no", "fig", "jr", "sr", "dept", "est"}
LONGEST = 260          # characters in one piece: a longer one takes longer before it can be heard
END = re.compile(r'[.!?…]+["\')\]”’]*(?=\s)|\n+')
# While the answer is still being written the first pieces may end inside a sentence: at a comma, or before a word with which a part of it begins.
COMMA = re.compile(r"[^\n]{24,}?[;:,–—](?=\s)")
JOINS = "because|but|and|so|which|while|when|if|karena|tetapi|tapi|dan|sehingga|yang|ketika|saat|jika|agar|supaya|sedangkan"
PLACES = "in|by|to|for|from|with|through|into|di|ke|dari|oleh|untuk|dengan|pada|melalui|dalam|sebagai"
EARLY = [re.compile(rf"[^\n]{{{least},}}?\w(?=\s(?:{words})\s)") for least, words in ((13, JOINS), (23, f"{JOINS}|{PLACES}"), (23, f"{JOINS}|{PLACES}"))]
SOFT = re.compile(r"[;:,–—](?=\s)|\s")


class Sentences:
    """Collects text as it is written and hands out each sentence once it is complete. The first pieces are shorter:
    a voice that starts early has time to make the rest while it speaks."""

    def __init__(self, language="en"):
        self.text, self.fenced, self.given, self.language = "", False, 0, language

    def add(self, more, whole=False):
        """whole: this is not a part of something that is still being written, so there is nothing to gain by cutting it."""
        self.text += more
        ready = []
        while True:
            piece = self._next(whole)
            if piece is None:
                return ready
            new = pieces(piece, self.language)
            ready += new
            self.given += bool(new)

    def end(self):
        """What is left when nothing more follows."""
        left, self.text = self.text, ""
        if self.fenced:
            left, self.fenced = left.partition("```")[2], False
        left = re.sub(r"```.*?(```|\Z)", " ", left, flags=re.S)
        return pieces(left, self.language)

    def _next(self, whole):
        if self.fenced:                              # text between ``` fences is for the eyes only
            inside, fence, rest = self.text.partition("```")
            if not fence:
                return None
            self.fenced, self.text = False, rest
            return ""
        fence = self.text.find("```")
        early = None
        if self.given < len(EARLY) and not whole:
            early = min(filter(None, (COMMA.match(self.text), EARLY[self.given].match(self.text))), key=lambda m: m.end(), default=None)
            if early and early.group().count("[") > early.group().count("]"):      # inside the name of a link
                early = None
        for m in END.finditer(self.text):
            if early and early.end() < m.start():
                break
            if 0 <= fence < m.end():
                break
            if m.group()[0] == "." and self._abbreviated(m.start()):
                continue
            sentence, self.text = self.text[:m.end()], self.text[m.end():]
            return sentence
        if early and not 0 <= fence < early.end():
            sentence, self.text = early.group(), self.text[early.end():]
            return sentence + "," * sentence[-1].isalnum()       # the voice goes on, it does not fall
        if fence >= 0:
            sentence, self.text, self.fenced = self.text[:fence], self.text[fence + 3:], True
            return sentence
        return None

    def _abbreviated(self, dot):
        word = re.search(r"[\w.]*$", self.text[:dot]).group().lower()
        return word in ABBREVIATIONS or (len(word) == 1 and word.isalpha() and word != "i") or (
            word.isdigit() and self.text[:dot].strip() == word)          # "1. First point"


def spoken(text, language):
    """The language to say a sentence in: what Dynio does not know in Indonesian it says in English."""
    return tongue.language(text, "id") or "id" if language == "id" else "en"


def pieces(sentence, language="en"):
    """The words to say, cut at a comma or a space where a sentence is too long."""
    text, out = plain(sentence, spoken(sentence, language)), []
    while len(text) > LONGEST:
        cuts = [m.end() for m in SOFT.finditer(text, 0, LONGEST)]
        commas = [c for c in cuts if text[c - 1] in ";:,–—" and c > LONGEST // 3]
        cut = (commas or cuts or [LONGEST])[-1]
        out.append(text[:cut].strip())
        text = text[cut:].strip()
    return out + [text] if re.search(r"\w", text) else out


UNITS = {"km/h": "kilometres per hour", "km/jam": "kilometres per hour", "mph": "miles per hour", "m/s": "metres per second", "kWh": "kilowatt hours",
         "km²": "square kilometres", "m²": "square metres", "km": "kilometres", "cm": "centimetres", "mm": "millimetres",
         "kg": "kilograms", "GB": "gigabytes", "MB": "megabytes", "TB": "terabytes", "GHz": "gigahertz", "hPa": "hectopascals"}
SATUAN = {"km/h": "kilometer per jam", "km/jam": "kilometer per jam", "mph": "mil per jam", "m/s": "meter per detik", "kWh": "kilowatt jam",
          "km²": "kilometer persegi", "m²": "meter persegi", "km": "kilometer", "cm": "sentimeter", "mm": "milimeter",
          "kg": "kilogram", "GB": "gigabita", "MB": "megabita", "TB": "terabita", "GHz": "gigahertz", "hPa": "hektopascal"}
MONEY = {"£": ("pounds", "pound"), "$": ("dollars", "dolar"), "€": ("euros", "euro"), "¥": ("yen", "yen"), "Rp": ("rupiah", "rupiah")}
SIGNS = {"^": ("to the power of", "pangkat"), "*": ("times", "kali"), "×": ("times", "kali"), "/": ("divided by", "dibagi"), "÷": ("divided by", "dibagi"), "-": ("minus", "minus"), "−": ("minus", "minus"),
         "=": ("is", "sama dengan"), "°": ("degrees", "derajat"), "%": ("percent", "persen"), "&": ("and", "dan"), "≈": ("about", "kira-kira")}
SATU = "nol satu dua tiga empat lima enam tujuh delapan sembilan sepuluh sebelas".split()


def terbilang(n):
    """A whole number in Indonesian words."""
    for size, word in ((10 ** 12, "triliun"), (10 ** 9, "miliar"), (10 ** 6, "juta"), (1000, "ribu"), (100, "ratus")):
        if n >= size:
            head = "se" + word if n // size == 1 and size <= 1000 else f"{terbilang(n // size)} {word}"
            return f"{head} {terbilang(n % size)}" if n % size else head
    if n < 12:
        return SATU[n]
    return f"{SATU[n - 10]} belas" if n < 20 else f"{SATU[n // 10]} puluh" + (f" {SATU[n % 10]}" if n % 10 else "")


def _angka(m):
    """A number as it is written in Indonesian, 1.250,5, in words. What is no number of that kind, such as a version, is said digit by digit."""
    text = m[0]
    if re.fullmatch(r"\d{1,15}|\d{1,3}(?:\.\d{3})+(?:,\d+)?|\d{1,15},\d+", text) and not re.match(r"0\d", text):
        whole, _, part = text.replace(".", "").partition(",")
        return terbilang(int(whole)) + (" koma " + " ".join(SATU[int(d)] for d in part) if part else "")
    return " ".join("titik" if d == "." else "koma" if d == "," else SATU[int(d)] for d in text)


def _pukul(m):
    hour, minute = int(m[2]), int(m[3])
    return m[1] + terbilang(hour) + (f" lewat {terbilang(minute)}" if minute else "")


def plain(text, language="en"):
    """Without Markdown, links and symbols that would be read out letter by letter."""
    at = language == "id"                            # which word of each pair
    text = re.sub(r"!?\[([^\]]*)\]\([^)]*\)", r"\1", text)
    text = re.sub(r"https?://(?:www\.)?([^\s/]+)\S*", r"\1", text)
    text = re.sub(r"^\s*(?:#+|[-*•]|>)\s+", "", text, flags=re.M)
    if "=" in text:                                  # a sum
        for sign in "^*×/÷-−":
            text = re.sub(rf"(?<=[\d)])\s*{re.escape(sign)}\s*(?=[\d(])", f" {SIGNS[sign][at]} ", text)
    text = re.sub(r"[*_`#|]+", "", text)
    text = re.sub(r"(£|\$|€|¥|\bRp)\s?(\d[\d,.]*\d|\d)(\s(?:thousand|million|billion|trillion|ribu|juta|miliar|triliun))?",
                  lambda m: f"{m[2]}{m[3] or ''} {MONEY[m[1]][at]}", text)
    text = re.sub(r"(\d)\s?°\s?([CF])\b", lambda m: f"{m[1]} {SIGNS['°'][at]} " + ("Celsius" if m[2] == "C" else "Fahrenheit"), text)
    for sign in "°%&≈=×÷−":
        text = text.replace(sign, f" {SIGNS[sign][at]} ")
    units = SATUAN if at else UNITS
    text = re.sub(r"(\d)\s?(" + "|".join(map(re.escape, units)) + r")(?![\w/²])", lambda m: f"{m[1]} {units[m[2]]}", text)
    text = re.sub(r"(\d)\s?[–-]\s?(\d)", rf"\1 {'sampai' if at else 'to'} \2", text) if not re.search(r"\d{4}-\d\d", text) else text
    if at:
        text = re.sub(r"\b((?:pukul|jam)\s)(\d{1,2})[.:](\d\d)\b", _pukul, text, flags=re.I)
        text = re.sub(r"(?<![\w.,])\d+(?:[.,]\d+)*(?![\w])", _angka, text)
    else:
        text = re.sub(r"(?<=\d),(?=\d{3}\b)", "", text)
    text = re.sub(r"[^\W\d_\u0000-\u024f]+", " ", text)       # other alphabets: the voice would have to guess them
    text = re.sub(r"[^\w\s.,;:!?…'\"()“”‘’–—+/-]", " ", text)
    return re.sub(r"\s+(?=[.,;:!?])", "", re.sub(r"\s+", " ", text)).strip()
