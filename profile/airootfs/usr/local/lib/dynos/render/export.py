"""An export from the first look at the film to the finished file.

    1  What needs no encoding is copied.
    2  Short samples of the film are made without loss: that is how the export should look.
    3  The fastest way encodes the samples, they are measured, and its value is corrected until they are as good as asked.
       If it fails or cannot reach that, the next way does the same. The processor is the last one and always works.
    4  The whole film is encoded with what was found.
    5  The finished file is measured where it was hardest to encode, and its pictures, colours and sound are checked. If something
       is wrong it is not handed over: it is made again, better."""
import bisect
import os
import time
from dataclasses import dataclass, field, replace
from fractions import Fraction

from . import Missed, Poor, Trouble, judge
from .film import HDR, HOLDS, SAFE, TEXTS, Film, holds
from .machine import PATIENCE, Memory, darker
from .run import ffmpeg
from .ways import ways

SOFT = "flags=lanczos+accurate_rnd+full_chroma_int"
TAIL = 12                                                       # pictures after each sample
FULL_LOSSLESS = ["-c:v", "libx264", "-preset", "ultrafast", "-qp", "0"]


@dataclass
class Wish:
    quality: object = "high"
    codec: str = "auto"
    high: int = 0                                               # the shorter side at most; 0: as it is
    rate: float = 0                                             # pictures in a second; 0: as it is
    begin: float = 0
    end: float = 0                                              # 0: to the end
    by: str = "auto"                                            # auto, gpu, cpu
    bits: int = 0                                               # so many in a second instead of a quality …
    most: int = 0                                               # … because the file may have only so many bytes
    depth: int = 0                                              # 8 or 10; 0: as it is
    silent: bool = False
    metadata: bool = True
    copy: bool = True                                           # where nothing changes, nothing is encoded


@dataclass
class Shape:
    """What the picture of the export is."""
    codec: str
    wide: int
    high: int
    depth: int
    rate: Fraction
    tags: tuple                                                 # range, matrix, primaries, transfer
    turn: int = 0                                               # said in the file, not done to the picture
    filters: list = field(default_factory=list)                 # what the processor does to the picture
    full: bool = False                                          # nothing but a new size: the graphics processor can do that itself
    resized: bool = False


def even(x):
    return max(2, 2 * round(x / 2))


def say_colour(tags):
    names = ("range", "colorspace", "color_primaries", "color_trc")
    said = ":".join(f"{n}={t}" for n, t in zip(names, tags) if t)
    return [f"setparams={said}"] if said else []


def shape_of(film, wish, ending):
    v = film.video
    codec = wish.codec
    if codec == "auto":
        codec = "vp9" if ending == "webm" else "hevc" if v.hdr or v.depth > 8 and not v.rgb else "h264"
    videos = HOLDS.get(ending, (None,))[0]
    if videos is not None and codec not in videos:
        raise Trouble(f"{ending.upper()} cannot hold {codec.upper()}.")
    depth = 8 if codec in ("h264", "vp9") else wish.depth or (10 if v.depth > 8 and not v.rgb else 8)
    filters, small = [], min(v.wide, v.high)
    scale = min(1.0, wish.high / small) if wish.high else 1.0
    wide, high = even(v.wide * scale), even(v.high * scale)
    resized = scale < 1
    tags = v.tags
    if v.interlaced:
        filters.append("bwdif=mode=send_frame:deint=interlaced")
    if not resized and (v.wide % 2 or v.high % 2):              # one line less, so that text stays sharp
        wide, high = v.wide // 2 * 2, v.high // 2 * 2
        filters.append(f"crop={wide}:{high}:0:0")
    if wish.rate and wish.rate < float(v.rate) * 0.999:
        filters.append(f"fps={wish.rate:g}")
    if v.hdr and depth == 8:                                    # for a screen without HDR
        filters.append(darker(wide, high))
        tags = ("tv", "bt709", "bt709", "bt709")
    elif v.rgb:
        filters.append(f"scale={wide}:{high}:{SOFT}:out_color_matrix=bt709:out_range=tv")
        tags = ("tv", "bt709", "bt709", "bt709") if v.transfer in (None, "bt709", "iec61966-2-1", "gbr") else ("tv", "bt709", v.primaries, v.transfer)
    elif resized:
        filters.append(f"scale={wide}:{high}:{SOFT}")
        if not v.matrix and v.meant() != ("bt709" if high >= 720 or wide >= 1280 else "smpte170m"):
            tags = (v.range, v.meant(), v.primaries, v.transfer)    # or the smaller picture would be taken for another colour
    plain = v.chroma == "420" and not v.rgb and v.codec in ("h264", "hevc", "vp9", "vp8", "mpeg2video") and (v.codec != "h264" or v.depth == 8)
    simple = plain and all(f.startswith("scale=") for f in filters)
    rate = Fraction(wish.rate).limit_denominator(1001) if any(f.startswith("fps=") for f in filters) else v.rate
    return Shape(codec, wide, high, depth, rate, tags, 0, filters, simple, resized)


class Export:
    """One film on its way. `log` is what the report says."""
    def __init__(self, film, out, wish, folder, progress):
        self.film, self.out, self.wish, self.folder, self.progress = film, out, wish, folder, progress
        self.ending = os.path.splitext(out)[1].lstrip(".").lower() or "mp4"
        self.log, self.memory, self.count = {"tried": [], "times": {"samples": 0.0, "encoding": 0.0, "proof": 0.0}}, Memory(), None
        self.quick = True                                       # may begin without samples where the last film of this kind says enough
        self.prepare()

    def prepare(self):
        film, wish, v = self.film, self.wish, self.film.video
        self.begin = max(0.0, wish.begin)
        self.end = min(wish.end or film.length, film.length)
        self.trimmed = self.begin > 0.0005 or self.end < film.length - 0.0005
        self.length = self.end - self.begin
        if self.length <= 0:
            raise Trouble("There is nothing between these two times.")
        self.shape = shape_of(film, wish, self.ending)
        # A turn is said in the file, as the camera did, where the file can say it. Then no picture is touched, and the graphics
        # processor can do all of the work.
        self.keeps_turn = bool(v.turn) and self.ending in ("mp4", "mov", "m4v")
        if v.turn and not self.keeps_turn:
            self.shape.full = False
            if v.turn % 180:
                self.shape.wide, self.shape.high = self.shape.high, self.shape.wide
                self.shape.filters = [f.replace(f"={self.shape.high}:{self.shape.wide}", f"={self.shape.wide}:{self.shape.high}") for f in self.shape.filters]

    def timed(self, what, run, *given):
        """Runs a part of the work, and keeps how long it took for the report."""
        begin = time.monotonic()
        try:
            return run(*given)
        finally:
            self.log["times"][what] = round(self.log["times"][what] + time.monotonic() - begin, 2)

    # ---- pieces of the command line ----
    def turned(self):
        return ["-noautorotate"] if self.keeps_turn else []

    def source(self, at=None, length=None, film=None):
        """The film as an input, from a time on."""
        cut = [] if at is None else ["-ss", f"{at:.6f}"]
        return [*self.turned(), *cut, *([] if length is None else ["-t", f"{length:.6f}"]), *SAFE, "-i", (film or self.film).path]

    def filters(self, way):
        """What is done to each picture. way None: by the processor, as the export should be."""
        s = self.shape
        if way and way.full:
            form = "p010" if s.depth > 8 else "nv12"
            if not s.resized and self.film.video.depth == s.depth:
                return say_colour(s.tags)
            scaler = "vpp_qsv=w={}:h={}:format={}:scale_mode=hq" if way.by == "sync" else "scale_vaapi=w={}:h={}:format={}:mode=hq"
            return [scaler.format(s.wide, s.high, form), *say_colour(s.tags)]
        form = "format=" + ("yuv420p10le" if s.depth > 8 else "yuv420p")
        parts = [*s.filters, form, *say_colour(s.tags)]
        return parts + ([way.last(s.depth)] if way and way.hard else [])

    # ---- samples ----
    def windows(self):
        """Where samples are taken: evenly over the film, a twentieth of it, at most four seconds: [(film, time, pictures)]. Each begins at a
        key frame if one is near: what lies before it would be decoded for nothing."""
        pace, near = self.shape.rate / self.film.video.rate, 0.5 / float(self.film.video.rate)
        inside = [p for p in self.shown() if self.begin - near <= p[0] < self.end - near]
        count = 3 if self.length < 90 else 4 if self.length < 300 else 6
        frames = max(12, round(min(4.0, self.length / 20) * self.shape.rate / count))
        total, need = len(inside), (frames + TAIL if pace == 1 else int((frames + TAIL) / pace) + 2)
        if total <= count * need * 1.5:
            return [(self.film, self.begin, max(1, int(total * pace)))]
        spots = []
        for i in range(count):
            low, high = total * i // count, min(total * (i + 1) // count, total - need)
            wanted = min(high, max(low, (low + total * (i + 1) // count - need) // 2))
            first = min((j for j in range(low, high + 1) if inside[j][1]), key=lambda j: abs(j - wanted), default=wanted)
            spots.append((self.film, self.cut(inside[first][0]), frames))
        return spots

    def key_near(self, at, far, lasts=0.0):
        """The time of a key frame of the film near this one, or None. What lies between the two would be decoded for nothing."""
        near = [k for k in (t - self.film.start for t, key, _ in self.packets() if key) if abs(k - at) <= far and self.begin <= k <= self.end - lasts]
        return min(near, key=lambda k: abs(k - at), default=None)

    def cut(self, at):
        """Where ffmpeg has to begin, so that the first picture is the one of this time."""
        early = min(0.002, 0.25 / float(self.shape.rate))
        if self.shape.rate != self.film.video.rate:
            return max(0.0, at - early)
        i = bisect.bisect_left(self.shown(), at - 0.5 / float(self.shape.rate), key=lambda p: p[0])
        near = min(self.shown()[i:i + 3], key=lambda p: abs(p[0] - at), default=(at, False))
        return near[0] + 0.000001 if near[1] else max(0.0, near[0] - early)      # ffprobe rounds; a hair before a key frame would be the one before it

    def joined(self, inputs, at, label):
        """The graph that puts pieces of several inputs one after the other: inputs is [(arguments, stream, filters, pictures)], at the
        number of the first."""
        parts = [f"[{at + i}:{stream}]{','.join([*filters, f'trim=end_frame={count}', 'settb=1/90000', f'setpts=N*90000/({self.shape.rate})'])}[{label}{i}]" for i, (_, stream, filters, count) in enumerate(inputs)]
        return ";".join(parts) + ";" + "".join(f"[{label}{i}]" for i in range(len(inputs))) + f"concat=n={len(inputs)}[{label}]"

    def make_reference(self):
        """The samples as they should be, one after the other in one file; it lies as the film does, so nothing may turn it when it is read.
        After each come some pictures more: an encoder looks ahead, and gives the last ones that it sees fewer bits than it would in the
        film. They are encoded, not measured."""
        self.spots = self.windows()
        each, self.tail = self.spots[0][2], TAIL if len(self.spots) > 1 else 0
        inputs = [(self.source(at, None, film), film.video.index, self.filters(None), each + self.tail) for film, at, _ in self.spots]
        spent, wrote = ffmpeg([*[word for arguments, *_ in inputs for word in arguments], "-filter_complex", self.joined(inputs, 0, "v"), "-map", "[v]", "-an", *FULL_LOSSLESS,
                               "-pix_fmt", "yuv420p10le" if self.shape.depth > 8 else "yuv420p", "-fps_mode", "passthrough", "reference.mkv"], self.folder)
        if wrote < (each + self.tail) * len(self.spots):        # the film ends before it says so
            if len(self.spots) > 1 or not wrote:
                raise Trouble("The film is shorter than it says, or damaged.")
            each = wrote
        self.counts = [each] * len(self.spots)
        self.log["samples"] = {"seconds": round(spent, 2), "frames": wrote, "at": [round(at, 2) for _, at, _ in self.spots]}
        self.target = judge.Target(judge.level(self.wish.quality), lambda: self.score(["-i", "reference.mkv"]))

    def measured(self):
        """The filter that leaves of the samples what is measured."""
        return f"select='lt(mod(n,{self.counts[0] + self.tail}),{self.counts[0]})'" if self.tail else "null"

    def score(self, made):
        return judge.compare(["-noautorotate", *made, "-noautorotate", "-i", "reference.mkv"], f"[0:v]{self.measured()}[made];[1:v]{self.measured()}[ref]", self.counts, min(self.shape.wide, self.shape.high), self.shape.depth, self.folder)

    def sample(self, way, value):
        """The samples encoded this way: their score, the seconds of work for one of the film, and their bytes for one."""
        s, each = self.shape, self.counts[0] + self.tail
        frames = each * len(self.counts)
        if way.hard:                                            # by the very path that the whole film will take
            spent, names = 0.0, []
            for i, (film, at, _) in enumerate(self.spots):
                name = f"sample-{i}.mp4"
                chain = ",".join(self.filters(way)) or "null"
                took, wrote = ffmpeg([*way.before(), *self.source(at, None, film), "-map", f"0:{film.video.index}", "-an", "-vf", chain, "-frames:v", each,
                                      *way.encoder(value, s.depth, s.rate), "-fps_mode", "passthrough", name], self.folder, patience=PATIENCE)
                if wrote != each:
                    raise Missed(f"It made {wrote} pictures of {each}.")
                names.append(name)
                spent += took
            with open(os.path.join(self.folder, "samples.txt"), "w", encoding="ascii") as file:
                file.writelines(f"file {n}\n" for n in names)
            made = ["-f", "concat", "-safe", "0", "-i", "samples.txt"]
            spent = max(0.05, spent - 0.35 * len(names))        # starting the device, once for the film but here for each sample
        else:
            names, made = ["sample.mp4"], ["-i", "sample.mp4"]
            spent, _ = ffmpeg(["-noautorotate", "-i", "reference.mkv", *way.encoder(value, s.depth, s.rate), "-force_key_frames", f"expr:eq(mod(n,{each}),0)", "-fps_mode", "passthrough", *names], self.folder)
        size = sum(os.path.getsize(os.path.join(self.folder, n)) for n in names)
        return self.score(made), spent / frames * float(s.rate), size / frames * float(s.rate)

    def kind(self, way):
        """What the next film is likely to have in common with this one: the camera, so also the value that it needs."""
        return f"{way.codec}-{way.by}-{way.preset}-{min(self.shape.wide, self.shape.high)}-{self.shape.depth}-{judge.level(self.wish.quality)[0]:.0f}"

    def find(self, way):
        """The value at which the samples are as good as asked."""
        value, seen = way.fit(self.memory.value(self.kind(way)) or way.first(self.target.asked[0])), []
        enough = 1.8 if self.length < 60 else 1.0               # so far above is no reason to try again; for a long film it is worth it
        for _ in range(4):
            score, work, size = self.sample(way, value)
            seen.append({"value": value, "short": self.target.short(score), "vmaf": score.vmaf, "worst": score.worst, "colour": score.colour, "seconds": work, "bytes": size})
            good = max((s for s in seen if s["short"] <= -judge.AIM), key=lambda s: s["value"], default=None)
            bad = min((s for s in seen if s["short"] > -judge.AIM), key=lambda s: s["value"], default=None)
            if good and (good["short"] >= -enough or good["value"] >= way.most or bad and bad["value"] - good["value"] <= (1 if way.whole else 0.35)):
                break
            if good and bad and 0 < bad["value"] - good["value"] <= 6:      # between the two it lies on a line, near enough; the finished film is measured anyway
                part = (-judge.AIM - 0.2 - good["short"]) / (bad["short"] - good["short"])
                value = min(way.fit(good["value"] + max(0.0, part) * (bad["value"] - good["value"]) - (0.5 if way.whole else 0)), bad["value"])
                good = {**{k: v + (bad[k] - v) * (value - good["value"]) / (bad["value"] - good["value"]) for k, v in good.items()}, "value": value}
                break
            lean = way.lean
            if len(seen) > 1 and seen[-1]["value"] != seen[-2]["value"]:
                steep = (seen[-1]["short"] - seen[-2]["short"]) / (seen[-1]["value"] - seen[-2]["value"])
                lean = min(way.lean * 3, max(way.lean / 3, steep)) if steep > 0 else way.lean
            value = way.fit(value - (seen[-1]["short"] + 0.6) / lean)
            if good and bad:
                value = way.fit((good["value"] + bad["value"]) / 2) if not good["value"] < value < bad["value"] else value
            if value in [s["value"] for s in seen]:
                break
        good = good or min((s for s in seen if s["short"] <= 0), key=lambda s: s["short"], default=None)
        if not good:
            best = min(seen, key=lambda s: s["short"])
            raise Poor(f"It reaches VMAF {best['vmaf']:.1f} instead of {self.target.vmaf:.1f}.")
        self.memory.keep(self.kind(way), good["value"])
        return {"value": good["value"], "vmaf": round(good["vmaf"], 2), "worst": round(good["worst"], 2), "colour": round(good["colour"], 1), "times": len(seen),
                "seconds": round(good["seconds"] * self.length, 1), "bytes": round(good["bytes"] * self.length)}

    def works(self, way):
        """Whether an encoder of the graphics processor runs here at all: some pictures of nothing, remembered. One that refuses
        only what makes it better is taken without that."""
        name = f"{way.codec}-{way.by}-{self.shape.depth}"
        way.plain = name + "-more" in self.memory.failed
        if name in self.memory.failed:
            return False
        test = replace(way, full=False)
        while True:
            try:
                ffmpeg([*test.before(), "-f", "lavfi", "-i", "color=gray:s=640x360:r=30:d=0.4", "-vf", test.last(self.shape.depth), *test.encoder(28, self.shape.depth, 30), "-f", "null", "-"], self.folder, patience=PATIENCE / 2)
                return True
            except Trouble as why:
                self.memory.forget(name if way.plain else name + "-more", str(why))
                if way.plain:
                    return False
                way.plain = test.plain = True

    # ---- the whole film ----
    def sound_and_words(self, at):
        """Everything but the picture. at: which input the film is."""
        how, words = [], HOLDS.get(self.ending, (None, None, None))
        if not self.wish.silent and self.film.audio:
            for i, a in enumerate(self.film.audio):
                how += ["-map", f"{at}:{a.index}"]
                if not self.trimmed and (words[1] is None or a.codec in words[1]):
                    how += [f"-c:a:{i}", "copy"]
                elif self.ending == "webm":
                    how += [f"-c:a:{i}", "libopus", f"-b:a:{i}", str(80000 * a.channels)]
                else:
                    how += [f"-c:a:{i}", "aac", f"-b:a:{i}", str(max(96000 * a.channels, min(int(a.bits), 160000 * a.channels)) if a.channels < 3 else 72000 * a.channels)]
        kept = [w for w in self.film.words if w.codec in TEXTS] if words[2] else []
        for i, w in enumerate(kept):
            how += ["-map", f"{at}:{w.index}", f"-c:s:{i}", words[2] if self.ending != "mkv" else "copy" if w.codec != "mov_text" else "srt"]
        how += ["-map_metadata", str(at), "-map_chapters", str(at) if not self.trimmed else "-1"] if self.wish.metadata else ["-map_metadata", "-1", "-map_chapters", "-1"]
        return how

    def file(self):
        """What the finished file is told."""
        how = ["-movflags", "+faststart"] if self.ending in ("mp4", "mov", "m4v") else []
        if self.shape.codec == "hevc" and how:
            how += ["-tag:v", "hvc1"]                           # or players of Apple do not know it
        return how

    def whole(self, way, value, name):
        """The film from beginning to end: the seconds it took, and its pictures. In one go: these encoders keep all processors busy by
        themselves, and several pieces of a film at once were not faster with any of them (docs/render.md)."""
        s = self.shape
        chain = ",".join(self.filters(way)) or "null"
        cut = (self.begin, self.length) if self.trimmed else (None, None)
        spent, wrote = ffmpeg([*way.before(), *self.source(*cut), "-map", f"0:{self.film.video.index}", *self.sound_and_words(0), "-vf", chain,
                               *way.encoder(value, s.depth, s.rate, self.wish.bits), "-fps_mode", "vfr", "-enc_time_base:v", "filter", *self.file(), name],
                              self.folder, lambda t: self.progress.tell(t / self.length), PATIENCE if way.hard else None)
        return spent, wrote

    def packets(self):
        if not hasattr(self, "_packets"):
            self._packets = self.film.packets()
        return self._packets

    def shown(self):
        """When each picture of the film is shown, from its beginning, and whether it is a key frame."""
        if not hasattr(self, "_shown"):
            self._shown = sorted((t - self.film.start, key) for t, key, _ in self.packets())
        return self._shown

    # ---- the finished file ----
    def check(self, name, wrote):
        """Everything that must be right in the export. Missed says what is not."""
        made, s, v = Film(os.path.join(self.folder, name)), self.shape, self.film.video
        m = made.video
        if not m:
            raise Missed("The export has no picture.")
        packets = made.packets()
        if len(packets) != wrote:
            raise Missed(f"The export has {len(packets)} pictures, {wrote} were made.")
        if not self.trimmed and s.rate == v.rate:
            if wrote != len(self.packets()) and self.count is None:   # damaged, or it says more than it shows: what do we see of it?
                self.count = ffmpeg([*self.source(), "-map", f"0:{v.index}", "-fps_mode", "passthrough", "-f", "null", "-"], self.folder)[1]
            want = len(self.packets()) if self.count is None else self.count
            if wrote != want:
                raise Missed(f"The export has {wrote} pictures, the film {want}.")
        elif v.steady and abs(wrote - self.length * float(s.rate)) > 1.01:
            raise Missed(f"The export has {wrote} pictures instead of {self.length * float(s.rate):.0f}.")
        if (m.wide, m.high) != (s.wide, s.high):
            raise Missed(f"The export is {m.wide} × {m.high} instead of {s.wide} × {s.high}.")
        said = [(what, a, b) for what, a, b in zip(("range", "matrix", "primaries", "transfer"), s.tags, m.tags) if a and a != b and not (what == "range" and a == "tv" and b is None)]
        if said:
            raise Missed("The colour is said wrongly: " + ", ".join(f"{what} {b} instead of {a}" for what, a, b in said) + ".")
        if (s.depth > 8) != (m.depth > 8):
            raise Missed(f"The export has {m.depth} bits.")
        if v.lights and s.depth > 8 and s.codec in ("hevc", "av1") and s.tags[3] in HDR and not m.lights:
            raise Missed("The export does not say how bright the film was made.")
        if self.keeps_turn and m.turn != v.turn:
            raise Missed("The export lies on its side.")
        self.in_time(made)
        return packets

    def in_time(self, made):
        """All of the sound is there and begins when it should."""
        if self.wish.silent or not self.film.audio:
            return
        if len(made.audio) != len(self.film.audio):
            raise Missed("The export has lost sound.")
        for a, b in zip(self.film.audio, made.audio):
            off = (b.start - made.video.start) - (0.0 if self.trimmed else a.start - self.film.video.start)
            if abs(off) > 0.010:
                raise Missed(f"The sound is {off * 1000:.0f} ms off.")

    def places(self, shown):
        """What is measured of the finished film, as (first picture, how many): some places spread evenly, and the two where it needed the
        most bits."""
        total, rate = len(shown), float(self.shape.rate)
        count = min(total, max(12, round(min(rate / 2, total / 60))))
        if total <= 6 * count:
            return [(0, total)], []
        at = lambda t: min(bisect.bisect_left(shown, t - 0.25 / rate, key=lambda p: p[0]), total - count)
        if self.sampled():
            even = [(at(t - self.begin), n) for (_, t, _), n in zip(self.spots, self.counts)]
        else:
            wanted = [self.begin + shown[total * part // 6][0] for part in (1, 3, 5)]
            even = [(at((self.key_near(t, self.length / 6, count / rate) or t) - self.begin), count) for t in wanted]
        sums, hard = [0], []
        for _, _, size in shown:
            sums.append(sums[-1] + size)
        for _ in range(2):
            free = [i for i in range(0, total - count + 1, max(1, count // 4)) if all(i + count <= j or i >= j + n for j, n in even + hard)]
            if free:
                hard.append((max(free, key=lambda i: sums[i + count] - sums[i]), count))
        return even, hard

    def sampled(self):
        """Whether the samples can be compared with the same pictures of the finished film. With another pace they are others."""
        return bool(getattr(self, "counts", None)) and len(self.counts) > 1 and self.shape.rate == self.film.video.rate

    def prove(self, name, packets):
        """Measures the finished file against the film. The score, and how many points it is short of the target."""
        shown = sorted(packets)
        even, hard = self.places(shown)
        begin = Film(os.path.join(self.folder, name)).start
        early = min(0.002, 0.25 / float(self.shape.rate))       # a little before the picture, or rounding would skip it
        film = [(["-noautorotate", "-i", "reference.mkv"], "v:0", [self.measured()], sum(self.counts))] if self.sampled() else []
        for first, count in (hard if self.sampled() else even + hard):
            film.append((self.source(self.cut(self.begin + shown[first][0])), self.film.video.index, self.filters(None), count))
        made = [([*self.turned(), "-ss", f"{max(0.0, shown[first][0] - begin + (0.000001 if shown[first][1] else -early)):.6f}", *SAFE, "-i", name], "v:0", [], count) for first, count in even + hard]
        return self.verdict(film, self.joined(film, 0, "ref"), made, [count for _, count in even + hard], [shown[first][0] for first, _ in even + hard], len(hard))

    def verdict(self, film, reference, made, counts, times, hard=0):
        """Pieces of the finished file against the same of the film."""
        high = min(self.shape.wide, self.shape.high)
        words = lambda inputs: [word for arguments, *_ in inputs for word in arguments]
        score = judge.compare(words(film + made), reference + ";" + self.joined(made, len(film), "made"), counts, high, self.shape.depth, self.folder, hard)
        itself = lambda: judge.compare(words(film), reference.removesuffix("[ref]") + ",split[made][ref]", counts, high, self.shape.depth, self.folder, hard)
        target = judge.Target(judge.level(self.wish.quality), itself)
        short = target.short(score)
        self.log["proof"] = {"vmaf": round(score.vmaf, 2), "worst": round(score.worst, 2), "colour": round(score.colour, 1), "target": round(target.vmaf, 2), "frames": sum(counts), "at": [round(t, 2) for t in times]}
        return score, short

    # ---- from beginning to end ----
    def can_copy(self):
        """Whether the pictures can stay as they are."""
        s, v, w = self.shape, self.film.video, self.wish
        return (w.copy and w.codec in ("auto", v.codec) and holds(self.ending, self.film) and not w.bits and w.by == "auto" and not v.interlaced and not s.resized
                and s.rate == v.rate and (not w.depth or w.depth == v.depth) and judge.level(w.quality)[0] >= 95 and self.between_keys() is not None)

    def between_keys(self):
        """How many pictures there are from the first time to the last, and when they begin, if both are where nothing outside is
        needed; or None."""
        packets, near = self.packets(), 0.5 / float(self.film.video.rate)
        if not self.trimmed:
            return len(packets), self.film.video.start
        shown = [i for i, (t, _, _) in enumerate(packets) if self.begin - near <= t - self.film.start < self.end - near]
        if not shown or not packets[shown[0]][1] or shown != list(range(shown[0], shown[-1] + 1)):
            return None                                         # they are not stored in one piece, or do not begin with one that stands by itself
        first = packets[shown[0]][0]
        return (len(shown), first) if min(packets[i][0] for i in shown) == first else None

    def copy(self, name):
        """The same pictures in another container, or some of them: nothing is lost and nothing is encoded."""
        fast = self.ending in ("mp4", "mov", "m4v")
        tag = ["-tag:v", "hvc1"] if self.film.video.codec == "hevc" and fast else []
        want, first = self.between_keys()
        cut = ["-ss", f"{first - self.film.start + 0.000001:.6f}"] if self.trimmed and self.begin > 0 else []     # ffprobe rounds; a hair early would be the key frame before
        spent, _ = ffmpeg([*cut, *self.source(), "-map", f"0:{self.film.video.index}", "-c:v", "copy", *(["-t", f"{self.length:.6f}", "-frames:v", want] if self.trimmed else []),
                           *self.sound_and_words(0), *tag, *(["-movflags", "+faststart"] if fast else []), name], self.folder, lambda t: self.progress.tell(t / self.length))
        made, v = Film(os.path.join(self.folder, name)), self.film.video
        if len(made.packets()) != want or (made.video.wide, made.video.high, made.video.turn) != (v.wide, v.high, v.turn):
            raise Missed("The copy is not the same film.")
        self.in_time(made)
        self.log.update({"way": "copied, nothing is encoded", "seconds": round(spent, 2), "frames": want})

    def candidates(self):
        """The ways that are good enough on the samples, each with the value it needs, the fastest first. One after the other: the next
        is only looked at when the one before has failed on the whole film."""
        asked, found, done = judge.level(self.wish.quality)[0], [], set()
        best = asked >= 96.9
        self.log["costs"] = []
        for way in ways(self.shape.codec, asked, self.wish.by, self.shape.full):
            if way.by in done:                                  # the same encoder, only fed in a slower way
                continue
            if way.hard and not self.works(way):
                self.log["tried"].append({"way": way.says(), "why": "It does not run here: " + self.memory.failed[f"{way.codec}-{way.by}-{self.shape.depth}"]})
                done.add(way.by)
                continue
            try:
                self.progress.begin("Looking at samples", 0.10)
                known = None if self.wish.bits or best or not self.quick or self.length >= 60 else self.memory.value(self.kind(way))
                if known:                                       # samples would take longer than such a film; it gets what the last one of
                    yield {"way": way, "value": way.fit(known), "quick": True}      # this kind needed, and is measured when it is finished
                    self.quick = False                          # it did not do
                if self.wish.bits:
                    f = {"way": way, "value": 0}
                else:
                    if not hasattr(self, "target"):
                        self.timed("samples", self.make_reference)
                    f = {"way": way, **self.timed("samples", self.find, way)}
                    self.log["costs"].append({**f, "way": way.says()})
            except Trouble as why:
                self.log["tried"].append({"way": way.says(), "why": str(why)})
                if isinstance(why, Poor):                       # and VA-API is the same encoder as Quick Sync
                    done.update({"sync", "vaapi"})
                continue
            done.add(way.by)
            if best and way.hard:
                found.append(f)
                done.update({"sync", "vaapi"})
            elif best:
                found.append(f)
            else:
                yield f
        if found:                                               # the best is the fastest whose file is not much larger than the smallest
            small = min(f.get("bytes", 0) for f in found)
            yield from sorted(found, key=lambda f: (f.get("bytes", 0) > 1.5 * small, f.get("seconds", 0)))

    def encode(self, name):
        """Tries the ways until one gives a file that is as good as asked."""
        for f in self.candidates():
            way, value = f["way"], f["value"]
            self.progress.begin("Encoding", 0.80)
            for _ in range(3):
                try:
                    spent, wrote = self.timed("encoding", self.whole, way, value, name)
                    score, short = self.timed("proof", lambda: self.prove(name, self.check(name, wrote)))
                except Trouble as why:
                    self.log["tried"].append({"way": way.says(), "value": value, "why": str(why)})
                    break
                size = os.path.getsize(os.path.join(self.folder, name))
                if self.wish.bits and size > self.wish.most > 0:
                    self.log["tried"].append({"way": way.says(), "why": f"It has {size} bytes."})
                    self.wish.bits = int(self.wish.bits * self.wish.most / size * 0.97)
                    continue
                if not self.wish.bits:                          # what would have been right, for the next film; a little too good costs less
                    self.memory.keep(self.kind(way), way.fit(value + min(1.5, -(short + 0.6) / way.lean)) if short < 10 else None)     # than once more
                if short <= 0 or self.wish.bits:
                    self.log.update({"way": way.says(), "value": value or None, "seconds": round(spent, 2), "frames": wrote})
                    return
                self.log["tried"].append({"way": way.says(), "value": value, "why": f"The finished film has VMAF {score.vmaf:.1f}, its worst place {score.worst:.1f}."})
                lower = way.fit(value - max(1.0, (short + 0.6) / way.lean))
                if lower >= value or short > (3 if f.get("quick") else 10):     # that is no matter of the value
                    break
                value = lower
        raise Trouble("This quality is not reached here. " + " ".join(f"{t['way']}: {t['why']}" for t in self.log["tried"][-3:]))

    def run(self, name):
        begin = time.monotonic()
        if self.can_copy():
            try:
                self.progress.begin("Copying", 0.98)
                self.copy(name)
                self.log["all"] = round(time.monotonic() - begin, 2)
                return
            except Trouble as why:
                self.log["tried"].append({"way": "copy", "why": str(why)})
        self.encode(name)
        self.log["all"] = round(time.monotonic() - begin, 2)
