"""From written text to what Kokoro reads: whole sentences, plain words, British phonemes."""
import re

# A full stop after one of these does not end a sentence.
ABBREVIATIONS = {"mr", "mrs", "ms", "dr", "prof", "st", "vs", "etc", "e.g", "i.e", "approx", "no", "fig", "jr", "sr", "dept", "est"}
LONGEST = 260          # characters in one piece; Kokoro takes 510 phonemes and hurries near the end
END = re.compile(r'[.!?…]+["\')\]”’]*(?=\s)|\n+')
COMMA = re.compile(r"[^\n]{40,}?[;:,–—](?=\s)")
SOFT = re.compile(r"[;:,–—](?=\s)|\s")


class Sentences:
    """Collects text as it is written and hands out each sentence once it is complete. The very first piece
    may end at a comma: a voice that starts early has time to make the rest while it speaks."""

    def __init__(self):
        self.text, self.fenced, self.first = "", False, True

    def add(self, more):
        self.text += more
        ready = []
        while True:
            piece = self._next()
            if piece is None:
                return ready
            ready += pieces(piece)
            self.first = self.first and not ready

    def end(self):
        """What is left when nothing more follows."""
        left, self.text = self.text, ""
        if self.fenced:
            left, self.fenced = left.partition("```")[2], False
        left = re.sub(r"```.*?(```|\Z)", " ", left, flags=re.S)
        return pieces(left)

    def _next(self):
        if self.fenced:                              # text between ``` fences is for the eyes only
            inside, fence, rest = self.text.partition("```")
            if not fence:
                return None
            self.fenced, self.text = False, rest
            return ""
        fence = self.text.find("```")
        comma = self.first and COMMA.match(self.text)
        for m in END.finditer(self.text):
            if comma and comma.end() < m.start():
                break
            if 0 <= fence < m.end():
                break
            if m.group()[0] == "." and self._abbreviated(m.start()):
                continue
            sentence, self.text = self.text[:m.end()], self.text[m.end():]
            return sentence
        if comma and not 0 <= fence < comma.end():
            sentence, self.text = comma.group(), self.text[comma.end():]
            return sentence
        if fence >= 0:
            sentence, self.text, self.fenced = self.text[:fence], self.text[fence + 3:], True
            return sentence
        return None

    def _abbreviated(self, dot):
        word = re.search(r"[\w.]*$", self.text[:dot]).group().lower()
        return word in ABBREVIATIONS or (len(word) == 1 and word.isalpha() and word != "i") or (
            word.isdigit() and self.text[:dot].strip() == word)          # "1. First point"


def pieces(sentence):
    """The words to say, cut at a comma or a space where a sentence is too long."""
    text, out = plain(sentence), []
    while len(text) > LONGEST:
        cuts = [m.end() for m in SOFT.finditer(text, 0, LONGEST)]
        commas = [c for c in cuts if text[c - 1] in ";:,–—" and c > LONGEST // 3]
        cut = (commas or cuts or [LONGEST])[-1]
        out.append(text[:cut].strip())
        text = text[cut:].strip()
    return out + [text] if re.search(r"\w", text) else out


UNITS = {"km/h": "kilometres per hour", "mph": "miles per hour", "m/s": "metres per second", "kWh": "kilowatt hours",
         "km²": "square kilometres", "m²": "square metres", "km": "kilometres", "cm": "centimetres", "mm": "millimetres",
         "kg": "kilograms", "GB": "gigabytes", "MB": "megabytes", "TB": "terabytes", "GHz": "gigahertz", "hPa": "hectopascals"}
MONEY = {"£": "pounds", "$": "dollars", "€": "euros", "¥": "yen", "Rp": "rupiah"}


def plain(text):
    """Without Markdown, links and symbols that would be read out letter by letter."""
    text = re.sub(r"!?\[([^\]]*)\]\([^)]*\)", r"\1", text)
    text = re.sub(r"https?://(?:www\.)?([^\s/]+)\S*", r"\1", text)
    text = re.sub(r"^\s*(?:#+|[-*•]|>)\s+", "", text, flags=re.M)
    if "=" in text:                                  # a sum
        for sign, word in (("^", "to the power of"), ("*", "times"), ("×", "times"), ("/", "divided by"), ("÷", "divided by"), ("-", "minus"), ("−", "minus")):
            text = re.sub(rf"(?<=[\d)])\s*{re.escape(sign)}\s*(?=[\d(])", f" {word} ", text)
    text = re.sub(r"[*_`#|]+", "", text)
    text = re.sub(r"(£|\$|€|¥|\bRp)\s?(\d[\d,.]*\d|\d)(\s(?:thousand|million|billion|trillion))?",
                  lambda m: f"{m[2]}{m[3] or ''} {MONEY[m[1]]}", text)
    text = re.sub(r"(\d)\s?°\s?([CF])\b", lambda m: m[1] + (" degrees Celsius" if m[2] == "C" else " degrees Fahrenheit"), text)
    text = text.replace("°", " degrees").replace("%", " percent").replace("&", " and ").replace("≈", "about ").replace("=", " is ").replace("×", " times ").replace("÷", " divided by ").replace("−", " minus ")
    text = re.sub(r"(\d)\s?(" + "|".join(map(re.escape, UNITS)) + r")(?![\w/²])", lambda m: f"{m[1]} {UNITS[m[2]]}", text)
    text = re.sub(r"(?<=\d),(?=\d{3}\b)", "", text)
    text = re.sub(r"(\d)\s?[–-]\s?(\d)", r"\1 to \2", text) if not re.search(r"\d{4}-\d\d", text) else text
    text = re.sub(r"[^\W\d_\u0000-\u024f]+", " ", text)       # other alphabets: an English voice can only spell them
    text = re.sub(r"[^\w\s.,;:!?…'\"()“”‘’–—+/-]", " ", text)
    return re.sub(r"\s+", " ", text).strip()


# espeak-ng writes IPA; Kokoro was trained on misaki's letters. The table follows misaki (Apache-2.0), but for
# "I am": espeak runs the words together, and it came out as "Em".
LETTERS = [("a^ɪɐm", "I æm"), ("ʔˌn\u0329", "ʔn"), ("ʔn\u0329", "ʔn"), ("a^ɪ", "I"), ("a^ʊ", "W"), ("d^ʒ", "ʤ"), ("e^ɪ", "A"), ("t^ʃ", "ʧ"),
           ("ɔ^ɪ", "Y"), ("ə^l", "ᵊl"), ("ʲo", "jo"), ("ʲə", "jə"), ("e^ə", "ɛː"), ("ə^ʊ", "Q"), ("e", "A"), ("ʲ", ""),
           ("ɚ", "əɹ"), ("r", "ɹ"), ("x", "k"), ("ç", "k"), ("ɐ", "ə"), ("ɬ", "l"), ("\u0303", "")]
PAUSES = re.compile(r"([;:,.!?…()“”\"—–]+)(?=\s|$)|(?<=\s)([(“\"—–]+)|^([(“\"]+)")


def kokoro_letters(ipa):
    """British espeak IPA (made with --tie=^) in the letters Kokoro knows."""
    for old, new in LETTERS:
        ipa = ipa.replace(old, new)
    ipa = re.sub(r"(\S)\u0329", r"ᵊ\1", ipa).replace("\u0329", "")
    ipa = ipa.replace("iə", "ɪə").replace("o", "ɔ").replace("ɾ", "T").replace("ʔ", "t").replace("^", "")
    return re.sub(r"[\s_]+", " ", re.sub(r"\([a-z-]+\)", "", ipa)).strip()


def phonemes(text, espeak):
    """The text as Kokoro reads it. espeak(words) gives the IPA of a stretch without pauses."""
    out, at = "", 0
    for m in list(PAUSES.finditer(text)) + [None]:
        words = text[at:m.start() if m else len(text)].strip()
        if words:
            out += (" " if out and out[-1] not in '(“"' else "") + kokoro_letters(espeak(words))
        if m:
            mark = m.group().replace("–", "—")
            out += (" " if m.start() and text[m.start() - 1].isspace() and out else "") + mark
            at = m.end()
    return out.strip()
