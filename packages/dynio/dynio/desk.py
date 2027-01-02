"""What the desktop does when it is told to: windows, desktops, pictures of the screen and notes, in English and Indonesian.

The language model does not read about these, because every tool it knows makes it slower; commands.py asks parse() here. What is done
is named as in Actions.js of the desktop, which Horizon uses too, so that each thing is written once. That a voice moves windows,
after an idea of Tepi.
"""
import re

WINDOW = r"(?:(?:this|it|that|(?:this |that |the |my )?(?:window|app)(?: in front)?)|(?:jendela|window|aplikasi)(?:nya)?(?: ini)?|ini)"
PUT = r"(?:put|move|snap|place|send|tile|taruh|pindahkan|geser|letakkan)"
TO = r"(?:(?:to|on|onto|in|at|ke|di)(?: sebelah)? )?(?:the )?"
SCREEN = r"(?: (?:of|on) (?:the |my )?screen| layar(?:nya)?)?"
APP = r"(?P<app>.+?)"
SPACE = r"(?:desktop|space|workspace)"
GO = r"(?:go to |switch to |move to |show (?:me )?|open |pindah ke |ke |buka )?(?:the )?"


def _side(word):
    return rf"{PUT} {APP} {TO}{word}(?: (?:half|side))?{SCREEN}|{WINDOW} {TO}{word}(?: (?:half|side))?{SCREEN}|(?:the )?{word} half{SCREEN}|setengah {word}"


# what: (the sentence when it is done, how it is asked for). `app` in a pattern is a window ("this") or the name of an app.
DOES = {
    "left": ("On the left.", _side("(?:left|kiri)")),
    "right": ("On the right.", _side("(?:right|kanan)")),
    "center": ("In the middle.", rf"cent(?:er|re) {APP}|{PUT} {APP} {TO}(?:center|centre|middle|tengah){SCREEN}|(?:tengahkan|ketengahkan) {APP}"),
    "full": ("Full screen on or off.", rf"(?:make|put|set|jadikan|buat) {APP} (?:in |to |into )?(?:full ?screen|layar penuh)|(?:go |enter |exit |leave |keluar dari )?(?:to )?(?:full ?screen|layar penuh)(?: mode)?"),
    "minimize": ("Minimized.", rf"minimi[sz]e {APP}|kecilkan (?P<app2>{WINDOW})"),
    "zoom": ("Zoomed.", rf"(?:maximi[sz]e|zoom) {APP}|(?:perbesar|besarkan) (?P<app2>{WINDOW})"),
    "back": ("Back to its size.", rf"(?:put|move|restore) {APP} back(?: to (?:its|the) (?:old |previous )?(?:size|place))?|restore {APP}|kembalikan {APP}"),
    "hide-others": ("The others are hidden.", r"hide (?:all )?(?:the )?others?(?: windows| apps)?|sembunyikan (?:semua )?(?:jendela|aplikasi|window) (?:yang )?lain(?:nya)?"),
    "show-all": ("Here are all windows.", r"(?:show|unhide|restore) all (?:the |my )?(?:windows|apps)|tampilkan semua (?:jendela|aplikasi|window)"),
    "desktop": ("Here is the desktop.", r"show (?:me )?(?:the |my )?desktop|hide (?:all|every)(?: the| my)? windows?|(?:tampilkan|lihat|perlihatkan) desktop(?:nya)?|sembunyikan semua (?:jendela|window)"),
    "mission": ("Mission Control.", r"(?:open |show |start |buka )?mission control|(?:show|see) all (?:my |the )?desktops|lihat semua (?:desktop|jendela|window)"),
    "capture-area": ("Drag over what you want.", r"(?:take )?(?:a )?(?:screenshot|picture) of (?:a |an )?(?:area|selection|part)(?: of (?:the |my )?screen)?|(?:ambil )?(?:tangkapan layar|screenshot) sebagian(?: layar)?"),
    "capture-text": ("Drag over the text.", r"(?:copy|get|read|grab) (?:the |some )?text (?:from|on|off) (?:the |my )?screen|(?:salin|ambil) (?:teks|tulisan) (?:dari|di) layar"),
    "color": ("Click on the color.", r"(?:pick|copy|grab) (?:a |the )?colou?r(?: (?:from|on) (?:the |my )?screen)?|(?:open |start )?(?:the )?colou?r picker|(?:ambil|salin) warna(?: (?:dari|di) layar)?"),
    "record": ("Recording the screen.", r"(?:start )?record(?:ing)? (?:the |my )?screen|start (?:a |the )?(?:screen )?recording|(?:mulai )?rekam layar(?:nya)?"),
    "stop": ("The recording has ended.", r"(?:stop|end|finish) (?:the |my )?(?:screen )?recording(?: (?:the |my )?screen)?|(?:stop|hentikan|selesaikan|berhenti) (?:rekaman|rekam|merekam)(?: layar)?"),
    "mirror": ("Here you are.", r"(?:open |show |start |close |buka |tutup )?(?:the |my )?camera mirror|(?:buka |tutup )?cermin(?: kamera)?|how do i look"),
    "prompter": ("The teleprompter.", r"(?:open |show |start |close |buka |tutup )?(?:the |my )?teleprompter"),
    "note": ("Here are your notes.", r"(?:open|show|see|buka|lihat|tampilkan)(?: me)? (?:my |the )?(?:quick )?(?:notes?|catatan(?:ku| saya|nya)?)"),
}
WRITE = re.compile(r"(?i)(?:(?:(?:make|take|write|add|create) (?:me )?(?:a )?(?:quick )?note|(?:write|jot) (?:this |that )?down|(?:buat|buatkan|tulis|tuliskan|tambah|tambahkan) catatan)"
                   r"(?:\s*[:,]|\s+(?:that|saying|to|of|bahwa|untuk))*|(?:quick )?note(?:\s*[:,]|\s+that|\s+to)|catat(?:an)?\s*[:,]?)\s+(?P<text>\S.*)")
NUMBER = r"(?: number| nomor| ke)? (?P<n>[1-9])"
# Python does not take one name for two groups: each gets a number.
ASKED = {action: re.compile(re.sub(r"\(\?P<app\d*>", lambda m, count=iter(range(99)): f"(?P<app{next(count)}>", pattern)) for action, (_, pattern) in DOES.items()}
# These are done by the island itself; everything else has its name in Actions.js.
ISLAND = {"record": ("capture", "record"), "stop": ("capture", "stop")}


def parse(n, said, is_app):
    """The arguments of do(), or None. n: the words in lower case with digits; said: as they were spoken."""
    m = re.fullmatch(rf"{GO}{SPACE}{NUMBER}|{GO}(?P<way>next|previous|last) {SPACE}|{GO}{SPACE} (?P<cara>berikutnya|selanjutnya|sebelumnya)", n)
    if m:
        way = m["way"] or m["cara"]
        return {"action": f"desktop {m['n']}" if m["n"] else "desktop after" if way in ("next", "berikutnya", "selanjutnya") else "desktop before"}
    m = re.fullmatch(rf"{PUT} {APP} {TO}{SPACE}{NUMBER}", n)
    if m and _whose(m["app"], is_app) is not None:
        return _with(f"to desktop {m['n']}", _whose(m["app"], is_app))
    for action, pattern in ASKED.items():
        m = pattern.fullmatch(n)
        if not m:
            continue
        words = next((v for v in m.groupdict().values() if v), "")
        app = _whose(words, is_app) if words else ""
        if app is not None:
            return _with(action, app)
    m = WRITE.fullmatch(said)
    return {"action": "jot", "text": m["text"]} if m else None


def _with(action, app):
    return {"action": action, **({"app": app} if app else {})}


def _whose(words, is_app):
    """"" for the window in front, the name of an app, or None when it is neither: then the sentence means something else."""
    if re.fullmatch(WINDOW, words):
        return ""
    name = re.sub(r"^(?:the|my|aplikasi|app|jendela) | (?:app|window|aplikasi)$", "", words).strip()
    return name if is_app(name) else None


def command(action, text=""):
    """(the sentence, the program and its arguments) of one action, or ValueError."""
    m = re.fullmatch(r"(to )?desktop (?:([1-9])|(after|before))", action)
    if m:
        where = m[2] or ('"r+1"' if m[3] == "after" else '"r-1"')
        does = f"hl.dsp.window.move({{ workspace = {where} }})" if m[1] else f"hl.dsp.focus({{ workspace = {where} }})"
        return (f"Desktop {m[2]}." if m[2] else "Here it is."), ("hyprctl", "eval", f"hl.dispatch({does})")
    if action == "jot" and text.strip():
        return "I wrote it down.", ("qs", "-c", "dynoshell", "ipc", "call", "tools", "jot", text.strip())
    if action in DOES:
        where = ("-c", "dynoshell", "ipc", "call", *ISLAND[action]) if action in ISLAND else ("-p", "/usr/share/dynos/shell", "ipc", "call", "desktop", "perform", action)
        return DOES[action][0], ("qs", *where)
    raise ValueError("I cannot do that with the desktop.")
