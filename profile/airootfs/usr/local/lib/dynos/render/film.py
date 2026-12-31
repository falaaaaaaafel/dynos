"""What a film holds, in the words of ffprobe, and what of it has to be said again in the export: colour, turn, pace."""
import json
import subprocess
from fractions import Fraction

from . import Trouble

SAFE = ["-protocol_whitelist", "file,pipe,fd"]                  # a film leads ffmpeg to no other place, least of all into the network
UNSAID = (None, "", "unknown", "unspecified", "reserved", "N/A")
HDR = ("smpte2084", "arib-std-b67")
# What a container can hold without encoding again. Only what common players open.
HOLDS = {
    "mp4": ({"h264", "hevc", "av1", "vp9", "mpeg4"}, {"aac", "mp3", "ac3", "eac3", "alac", "opus", "flac"}, "mov_text"),
    "m4v": ({"h264", "hevc"}, {"aac", "ac3", "alac"}, "mov_text"),
    "mov": ({"h264", "hevc", "prores", "mjpeg", "dnxhd", "mpeg4"}, {"aac", "mp3", "ac3", "alac", "pcm_s16le", "pcm_s24le", "pcm_s16be", "pcm_s24be"}, "mov_text"),
    "webm": ({"vp8", "vp9", "av1"}, {"opus", "vorbis"}, "webvtt"),
    "mkv": (None, None, "srt"),                                 # everything
}
TEXTS = {"subrip", "ass", "ssa", "webvtt", "mov_text", "text"}


def ask(path, *what, timeout=600):
    """ffprobe's answer as an object."""
    run = subprocess.run(["ffprobe", "-v", "error", *SAFE, *what, "-of", "json", "-i", path], capture_output=True, text=True, timeout=timeout, errors="replace")
    if run.returncode:
        raise Trouble((run.stderr.strip().splitlines() or ["ffprobe failed."])[-1])
    return json.loads(run.stdout or "{}")


def fraction(text):
    try:
        return Fraction(text)
    except (ValueError, ZeroDivisionError, TypeError):
        return Fraction(0)


def number(text, otherwise=0.0):
    try:
        return float(text)
    except (ValueError, TypeError):
        return otherwise


class Stream:
    def __init__(self, facts):
        get = facts.get
        self.index, self.codec, self.kind = facts["index"], get("codec_name", ""), get("codec_type", "")
        self.start, self.length, self.bits = number(get("start_time")), number(get("duration")), number(get("bit_rate"))
        self.cover = bool(get("disposition", {}).get("attached_pic"))
        self.base = fraction(get("time_base"))
        if self.kind == "audio":
            self.channels, self.hertz = int(get("channels", 2)), int(number(get("sample_rate"), 48000))
        if self.kind != "video":
            return
        self.wide, self.high, self.profile = int(get("width", 0)), int(get("height", 0)), get("profile", "")
        self.sar = fraction((get("sample_aspect_ratio") or "1:1").replace(":", "/")) or Fraction(1)
        form = get("pix_fmt") or "yuv420p"
        self.form = form
        self.rgb = form.startswith(("rgb", "bgr", "gbr", "argb", "abgr", "0rgb", "0bgr", "x2rgb", "x2bgr", "pal8", "gray", "mono", "ya"))
        self.depth = next((n for n in (16, 14, 12, 10, 9) if f"p{n}" in form or form.endswith((f"{n}le", f"{n}be")) or f"x2rgb{n}" in form or f"x2bgr{n}" in form), 16 if "48" in form or "64" in form else 8)
        self.depth = {9: 10}.get(self.depth, self.depth)
        self.chroma = "444" if self.rgb or "444" in form else "422" if "422" in form or form.startswith(("yuyv", "uyvy")) else "420"
        self.range = get("color_range") if get("color_range") in ("tv", "pc") else ("pc" if form.startswith("yuvj") or self.rgb else None)
        said = lambda name: None if get(name) in UNSAID else get(name)
        self.matrix, self.primaries, self.transfer = said("color_space"), said("color_primaries"), said("color_transfer")
        self.place = said("chroma_location")
        self.interlaced = get("field_order") in ("tt", "bb", "tb", "bt")
        often, mean = fraction(get("r_frame_rate")), fraction(get("avg_frame_rate"))
        self.rate = mean or often or Fraction(25)
        self.steady = bool(often and mean and abs(often - mean) <= mean / 1000)
        if self.steady:
            self.rate = often                                   # the mean of a short film is a little off
        self.frames = int(number(get("nb_frames")))
        self.turn = 0
        self.lights = False                                     # says how bright its screen was (HDR10)
        for side in get("side_data_list", []):
            if "rotation" in side:
                self.turn = int(round(number(side["rotation"]))) % 360
            if "Mastering" in side.get("side_data_type", "") or "Content light" in side.get("side_data_type", ""):
                self.lights = True

    @property
    def hdr(self):
        return self.transfer in HDR

    @property
    def tags(self):
        """The colour as it is said in the file; None where nothing is said."""
        return self.range, self.matrix, self.primaries, self.transfer

    def meant(self):
        """The matrix a player takes: the one that is said, or the one it guesses from the size."""
        if self.rgb:
            return "bt709"
        return self.matrix or ("bt709" if self.high >= 720 or self.wide >= 1280 else "bt470bg" if self.high == 576 else "smpte170m")


class Film:
    def __init__(self, path):
        facts = ask(path, "-show_format", "-show_streams", "-show_chapters")
        self.path, self.form = path, facts.get("format", {}).get("format_name", "")
        self.length, self.bits = number(facts.get("format", {}).get("duration")), number(facts.get("format", {}).get("bit_rate"))
        self.size, self.start = number(facts.get("format", {}).get("size")), number(facts.get("format", {}).get("start_time"))
        streams = [Stream(s) for s in facts.get("streams", []) if s.get("codec_name")]
        self.video = next((s for s in streams if s.kind == "video" and not s.cover), None)
        self.audio = [s for s in streams if s.kind == "audio"]
        self.words = [s for s in streams if s.kind == "subtitle"]
        self.chapters = len(facts.get("chapters", []))
        if self.video and not self.video.length:
            self.video.length = self.length

    def packets(self):
        """Every picture of the film in the order in which it is stored: (time, key, bytes). Read from the index, not decoded."""
        said = ask(self.path, "-select_streams", str(self.video.index), "-show_entries", "packet=pts_time,dts_time,flags,size", timeout=3600).get("packets", [])
        return [(number(p.get("pts_time"), number(p.get("dts_time"))), "K" in p.get("flags", ""), int(number(p.get("size")))) for p in said if "D" not in p.get("flags", "")]


def holds(ending, film):
    """Whether this kind of file can hold the picture as it is. Sound that it cannot hold is made anew; that takes no time."""
    videos = HOLDS.get(ending, (set(),))[0]
    return videos is None or film.video.codec in videos
