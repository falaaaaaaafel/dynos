"""What Dynio learns from the one who talks to it: which sentence means which. Nothing of this leaves the computer.

A sentence is learned in four ways:
  told       "when I say work, open Quantum"
  corrected  it failed, and then came "no, I mean ..."
  guessed    it was not understood, and then came the same wish in other words. The next time Dynio asks whether that was
             meant, and learns it with a yes
  seen       the language model did the same single thing for it twice. Then it needs no model for it any more
What is learned is only another way to say something that Dynio can do already, so whatever asks for a yes still asks for it.
"""
import difflib
import os
import re
import time

from . import commands, state, tongue

WAYS, LATELY = 200, 60               # how many sentences are kept, and how many that may become one
SOON = 90                            # seconds: a correction comes at once
LONG = 12                            # words: a longer sentence is not said again in the same way
# What the model may do from then on without thinking. Not what depends on the day, on other words, or needs a yes.
AT_ONCE = {"open_app", "close_app", "setting", "now", "islamic", "control"}
NOT_AT_ONCE = {"sleep", "restart", "shut down"}
# Words that stand for something said before: the sentence means something else the next time.
POINTS = re.compile(r"\b(?:it|its|that|this|these|those|them|there|here|too|also|again|same|one|itu|ini|tadi|tersebut|sana|situ|sini|juga|lagi|sama|dia|nya|begitu|gitu)\b")
CORRECTS = re.compile(r"(?i)(?:(?:bukan(?: itu| begitu)?|salah|tidak|nggak|enggak|ngga|gak|no|nope|wrong|not that)\b[,.!]* *)?(?:(?:yang )?maksud(?:ku| saya| aku| gue| gw)|yang (?:ku|saya |aku )maksud|i (?:mean|meant)|what i mean[t]? (?:is|was))\b[,:]? *(?:adalah |itu |tadi |was |is |to say )?(.+)")
WRONG = re.compile(r"(?:bukan(?: itu| begitu)?(?: maksud(?:ku| saya| aku))?|salah(?: itu)?|itu salah|no|nope|wrong|that(?:'s| is) (?:wrong|not it|not what i mean[t]?)|not that)")
SMALL = set("the a an my me to of in on for is and please can you yang di ke dan saya aku ku untuk dari apa itu ini dong ya".split())


def key(said):
    """The sentence without what does not change its meaning."""
    words = commands.simple(said)
    words = re.sub("^(?:(?:hey|hei|hai|hi|halo) )?dynio,? |,? dynio$", "", words)
    return re.sub(commands.AFTER + "$", "", re.sub("^" + commands.POLITE, "", words)).strip()


def meant(said):
    """The words behind "no, I mean", or ""."""
    found = CORRECTS.fullmatch(said.strip())
    return found[1].strip() if found else ""


def wrong(said):
    return bool(WRONG.fullmatch(commands.simple(said)))


def alike(one, other):
    """Whether two sentences can be the same wish in other words."""
    a, b = ({w for w in commands.digits(key(s)).split() if len(w) > 3} - SMALL for s in (one, other))
    return any(w.startswith(v) or v.startswith(w) for w in a for v in b) or difflib.SequenceMatcher(None, key(one), key(other)).ratio() > 0.6


def teachable(said):
    """Whether this can get a meaning. Yes, no and stop have theirs, and so has a sentence that points at another."""
    words = key(said)
    return len(words) > 2 and len(words.split()) <= LONG and commands.yes_or_no(words) is None


class Lessons:
    """ways: {sentence: {"means": words} or {"call": [tool, arguments]}, with "how" and "at"}. guesses: {sentence: words}.
    seen: {sentence: {"call": ..., "times": n}}."""

    def __init__(self, settings):
        self.settings, self._read = settings, None

    @property
    def all(self):
        if self._read is None:               # only when it is needed, and once
            found = state.load(self.path, {})
            good = lambda part, fits: {k: v for k, v in (found.get(part) if isinstance(found.get(part), dict) else {}).items() if fits(v)}
            call = lambda v: isinstance(v.get("call"), list) and len(v["call"]) == 2 and isinstance(v["call"][0], str) and isinstance(v["call"][1], dict)
            self._read = {"ways": good("ways", lambda v: isinstance(v, dict) and (isinstance(v.get("means"), str) or call(v))), "guesses": good("guesses", lambda v: isinstance(v, str)),
                          "seen": good("seen", lambda v: isinstance(v, dict) and call(v) and isinstance(v.get("times"), int))}
        return self._read

    @property
    def path(self):
        return os.path.join(self.settings.data, "lessons.json")

    def _put(self, part, said, what):
        """The last ones are kept."""
        self.all[part].pop(said, None)
        self.all[part][said] = what
        for old in list(self.all[part])[:-(WAYS if part == "ways" else LATELY)]:
            del self.all[part][old]

    def _save(self):
        if any(self.all.values()):
            state.save(self.path, self.all)
        elif os.path.exists(self.path):
            os.remove(self.path)

    def way(self, said):
        """(the sentence it was learned as, what it means), or None. A word may sound a little different."""
        words, ways = key(said), self.all["ways"]
        if words in ways:
            return words, ways[words]
        mine = words.split()
        for known, way in ways.items():
            theirs = known.split()
            if len(mine) > 1 and len(mine) == len(theirs) and sum(a != b for a, b in zip(mine, theirs)) == 1 and all(a == b or min(len(a), len(b)) > 4 and a.isalpha() and tongue.slips(a, b) == 1 for a, b in zip(mine, theirs)):
                return known, way
        return None

    def learn(self, said, how, means=None, call=None):
        said = key(said)
        self.all["guesses"].pop(said, None)
        self.all["seen"].pop(said, None)
        self._put("ways", said, {**({"means": means.strip()} if means else {"call": list(call)}), "how": how, "at": time.strftime("%Y-%m-%d")})
        self._save()

    def suppose(self, said, means):
        if key(said) != key(means) and key(said) not in self.all["ways"] and teachable(said) and not POINTS.search(key(said)) and not POINTS.search(key(means)):
            self._put("guesses", key(said), means.strip())
            self._save()

    def guess(self, said):
        return self.all["guesses"].get(key(said))

    def did(self, said, tool, arguments):
        """The language model did this one thing for the sentence. True when it is learned with that."""
        words = key(said)
        if tool not in AT_ONCE or arguments.get("action") in NOT_AT_ONCE or not teachable(said) or len(words.split()) < 2 or POINTS.search(words) or words in self.all["ways"]:
            return False
        value = str(arguments.get("value", "")).strip("% ")
        if value.isdigit() and value not in commands.digits(words).split():
            return False                     # "I can hardly hear it" was 60 percent today: another day that is less than it was
        before = self.all["seen"].get(words)
        if before and before["call"] == [tool, arguments]:
            self.learn(said, "seen", call=(tool, arguments))
            return True
        self._put("seen", words, {"call": [tool, arguments], "times": 1})
        self._save()
        return False

    def unlearn(self, said):
        """Whether there was anything to forget."""
        words = key(said)
        had = [self.all[part].pop(words, None) for part in ("ways", "guesses", "seen")]
        if any(had):
            self._save()
        return any(had)

    def last(self):
        return next(reversed(self.all["ways"]), None)

    def clear(self):
        self._read = {"ways": {}, "guesses": {}, "seen": {}}
        self._save()

    def spoken(self):
        ways = self.all["ways"]
        if not ways:
            return tongue.both("I have not learned anything from you yet.", "Belum ada yang saya pelajari dari Anda.")
        lately = list(ways.items())[-8:][::-1]
        say = lambda means, once: "; ".join(f"“{said}” {means} “{way['means']}”" if "means" in way else f"“{said}” {once}" for said, way in lately)
        more = len(ways) - len(lately)
        return tongue.both(f"I have learned {len(ways)} {'sentence' if len(ways) == 1 else 'sentences'}: {say('means', 'I do at once')}" + (f"; and {more} more." if more else "."),
                           f"Saya sudah mempelajari {len(ways)} kalimat: {say('berarti', 'langsung saya kerjakan')}" + (f"; dan {more} lagi." if more else "."))


def asked(said, full):
    """(action, sentence, meaning) when it is about what Dynio learns, else None. said: as it was written; full(pattern): of the simple words."""
    text = re.sub(r"\s+", " ", said).strip(" .!?")
    quoted = lambda words: words.strip(" ,:\"'“”‘’")
    found = re.fullmatch(r"(?i)(?:(?:ingat|pelajari|belajar|remember|learn)[,:]? +(?:that |bahwa )?)?(?:kalau|kalo|jika|bila|when|whenever|if) +(?:saya|aku|gue|gw|i) +(?:bilang|ngomong|berkata|katakan|ucapkan|say|tell you) +(.+?)"
                         r"(?:,? +(?:itu +)?(?:artinya|berarti|maksud(?:nya|ku| saya)|i mean|i want you to|you should|it means|that means|then)[,:]? +|, *(?:itu +|then +|maka +)?)(.+)", text)
    if found and not said.rstrip().endswith("?"):
        return "teach", quoted(found[1]), quoted(found[2])
    if full(r"(?:apa (?:saja )?(?:yang )?(?:sudah |telah )?(?:kamu |anda )?(?:pelajari|dipelajari)(?: (?:dari|tentang) (?:saya|aku|ku))?|apa (?:saja )?pelajaran(?:mu| kamu)?|what (?:have|did) you learn(?:ed|t)?(?: from me| so far)?|(?:list|show)(?: me)? (?:your |the )?lessons)"):
        return "list", "", ""
    if full(r"(?:lupakan|hapus|forget|delete) (?:semua|all|every)(?: (?:the|your|of your))? ?(?:pelajaran(?:mu|nya)?|(?:yang )?(?:kamu |sudah kamu )?pelajari|lessons?|you (?:have )?learn(?:ed|t))"):
        return "forget all", "", ""
    if full(r"(?:lupakan|hapus|forget|delete) (?:the |your )?(?:last lesson|pelajaran (?:yang )?(?:terakhir|tadi|barusan))"):
        return "forget last", "", ""
    found = re.fullmatch(r"(?i)(?:lupakan (?:arti|makna|maksud|pelajaran)(?: kata| kalimat)?|forget (?:the lesson|the meaning of)) +(.+)|forget what +(.+?) +means", text)
    if found:
        return "forget one", quoted(found[1] or found[2]), ""
    if full(r"(?:berhenti|stop|jangan)(?: otomatis)? (?:belajar|learning)(?: (?:lagi|dari (?:saya|aku)|otomatis|from me|automatically))*"):
        return "off", "", ""
    if full(r"(?:mulai|boleh|start|lanjut(?:kan)?) (?:belajar|learning)(?: (?:lagi|dari (?:saya|aku)|otomatis|again|from me|automatically))*"):
        return "on", "", ""
    return None
