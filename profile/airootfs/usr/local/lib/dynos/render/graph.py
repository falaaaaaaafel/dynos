"""An export whose pictures an app composes: it hands over the arguments that it would give to ffmpeg, without a word about the encoder
of the picture. Which way is fast enough and good enough is found on the films that go in, brought to the size that comes out. While
the whole film is encoded, some seconds of the composed pictures are kept beside it without loss, and the finished file is measured
against them."""
import os
import re

from . import Missed, Trouble
from .export import FULL_LOSSLESS, Export, Shape, Wish, say_colour
from .film import SAFE, Film
from .machine import PATIENCE
from .run import ffmpeg

ENCODERS = ("-c:v", "-vcodec", "-codec:v", "-c", "-codec", "-crf", "-qp", "-preset", "-b:v", "-pix_fmt")


class Graph(Export):
    """arguments: everything between `ffmpeg` and the name of the file. The first -map is the picture."""
    def __init__(self, arguments, out, wish, folder, progress, length=0):
        self.at = os.getcwd()                                   # names in the arguments mean files from here
        self.take_apart(arguments)
        first = os.path.join(folder, "first.nut")
        rest = "".join(f";{label}anullsink" for word, label in zip(self.rest, self.rest[1:]) if word == "-map" and label.startswith("["))
        ffmpeg([*self.inputs, "-filter_complex", self.graph("")[1] + rest, "-map", "[dynos]", "-an", "-t", 2, "-c:v", "ffv1", "-fps_mode", "passthrough", first], self.at)
        self.seen = Film(first)                                 # the size, the pace and the colours that come out
        if not self.seen.video:
            raise Trouble("These arguments make no picture.")
        films = self.films()
        self.whole_length = length or max([f.length for f in films] or [0])
        if not self.whole_length:
            raise Trouble("Say with --length how long it is.")
        super().__init__(max(films, key=lambda f: f.length) if films else self.seen, out, wish, folder, progress)

    def take_apart(self, arguments):
        words, self.parts, self.rest, picture, chain, last = list(map(str, arguments)), "", [], None, "", -1
        for i, word in enumerate(words):
            if word == "-i":
                last = i + 1
        self.inputs, i = [], 0
        while i < len(words):
            word, value = words[i], words[i + 1] if i + 1 < len(words) else ""
            if i > last and word in ENCODERS:
                raise Trouble(f"{word} is for dynos-render to say.")
            if word in ("-filter_complex", "-lavfi"):
                self.parts = value
            elif i > last and word == "-map" and picture is None:
                picture = value
            elif i > last and word in ("-vf", "-filter:v"):
                chain = value
            else:
                (self.inputs if i <= last else self.rest).append(word)
                i += 1
                continue
            i += 2
        if picture is None:
            raise Trouble("The first -map must be the picture.")
        self.parts += (";" if self.parts else "") + (picture if picture.startswith("[") else f"[{picture}]") + (chain or "null")

    def graph(self, after):
        return ["-filter_complex", self.parts + (("," + after) if after else "[dynos]")]

    def films(self):
        """The films among the inputs; not pictures, sound, or lists."""
        found = []
        for i, word in enumerate(self.inputs):
            path = self.inputs[i + 1].removeprefix("file:") if word == "-i" else ""
            before = self.inputs[:i][max([0] + [j + 2 for j, w in enumerate(self.inputs[:i]) if w == "-i"]):]
            if path and "-f" not in before and not re.match(r"[a-z]+:", path):
                try:
                    film = Film(os.path.join(self.at, path))
                except Trouble:
                    continue
                if film.video and film.length > 1 and film.video.codec not in ("png", "mjpeg", "webp", "gif"):
                    found.append(film)
        return found

    def prepare(self):
        v, wish = self.seen.video, self.wish
        self.begin, self.end, self.length, self.trimmed, self.keeps_turn = 0.0, self.film.length, self.film.length, False, False
        codec = wish.codec if wish.codec != "auto" else "vp9" if self.ending == "webm" else "hevc" if v.hdr or v.depth > 8 and not v.rgb else "h264"
        depth = 8 if codec in ("h264", "vp9") else wish.depth or (10 if v.depth > 8 and not v.rgb else 8)
        self.last = [f"scale={v.wide // 2 * 2}:{v.high // 2 * 2}:flags=lanczos+accurate_rnd+full_chroma_int" + (":out_color_matrix=bt709:out_range=tv" if v.rgb else "")] if v.rgb or v.wide % 2 or v.high % 2 else []
        tags = ("tv", "bt709", "bt709", "bt709") if v.rgb else v.tags
        # The film stands in for what the app makes of it: as large, as fast, the same form.
        wide, high, film = v.wide // 2 * 2, v.high // 2 * 2, self.film.video
        filters = [] if self.film is self.seen else ([f"fps={v.rate}"] if abs(float(film.rate - v.rate)) > 0.01 else [])
        if (film.wide, film.high) != (wide, high) or film.rgb:
            filters += [f"scale={wide}:{high}:force_original_aspect_ratio=increase:flags=lanczos+accurate_rnd", f"crop={wide}:{high}"]
        self.shape = Shape(codec, wide, high, depth, v.rate, tags, 0, filters)

    def windows(self):
        rate, self.trimmed = self.shape.rate, False
        if self.film is self.seen:                              # there is nothing but its beginning
            return [(self.film, 0.0, max(1, int(self.length * rate) - 1))]
        return super().windows()

    def candidates(self):
        for f in super().candidates():                          # the film only stands in for the pictures of the app: a little better than it needs
            yield f if f.get("quick") or not f["value"] else {**f, "value": f["way"].fit(f["value"] - 0.6 / f["way"].lean)}

    def can_copy(self):
        return False                                            # what comes out is nowhere yet

    def whole(self, way, value, name):
        """The film as the app wants it, and beside it, without loss, some seconds of what came out of its graph."""
        s, count = self.shape, 3
        long = max(12 / float(s.rate), min(1.5, self.whole_length / 60))
        if self.whole_length < 2 * long * count:
            long, count = self.whole_length, 1
        starts = [max(0.0, self.whole_length * (i + 0.5) / count - long / 2) for i in range(count)]
        picked = "+".join(f"between(t,{a:.4f},{a + long:.4f})" for a in starts)
        form = "yuv420p10le" if s.depth > 8 else "yuv420p"
        ready = ",".join([*self.last, "format=" + form, *say_colour(s.tags)])
        graph = self.graph(f"{ready},split[dynos0][dynos1];[dynos0]{way.last(s.depth) if way.hard else 'null'}[dynos];[dynos1]select='{picked}'[dynosproof]")
        return ffmpeg([*way.before(), *self.inputs, *graph, "-map", "[dynos]", *self.rest, *way.encoder(value, s.depth, s.rate, self.wish.bits), "-fps_mode:v", "vfr", "-enc_time_base:v", "filter", *self.file(), os.path.join(self.folder, name),
                       "-map", "[dynosproof]", "-an", "-sn", "-map_metadata", "-1", *FULL_LOSSLESS, "-fps_mode", "passthrough", "-enc_time_base:v", "filter", os.path.join(self.folder, "proof.mp4")],
                      self.at, lambda t: self.progress.tell(t / self.whole_length), PATIENCE if way.hard else None)

    def check(self, name, wrote):
        made, s = Film(os.path.join(self.folder, name)), self.shape
        packets = made.packets() if made.video else []
        if not packets or len(packets) != wrote:
            raise Missed(f"The export has {len(packets)} pictures, {wrote} were made.")
        m = made.video
        if (m.wide, m.high) != (s.wide, s.high) or (s.depth > 8) != (m.depth > 8):
            raise Missed(f"The export is {m.wide} × {m.high} with {m.depth} bits.")
        wrong = [f"{b} instead of {a}" for a, b in zip(s.tags, m.tags) if a and a != b and (a, b) != ("tv", None)]
        if wrong:
            raise Missed("The colour is said wrongly: " + ", ".join(wrong) + ".")
        if any(abs(a.start - m.start) > 0.010 for a in made.audio):
            raise Missed("The sound does not begin with the picture.")
        if abs(m.length - self.whole_length) > max(0.1, 3 / float(s.rate)):
            self.log["note"] = f"It is {m.length:.2f} s long, {self.whole_length:.2f} s were said."
        return packets

    def prove(self, name, packets):
        kept = sorted(t for t, _, _ in Film(os.path.join(self.folder, "proof.mp4")).packets())
        if not kept:
            raise Missed("Nothing was kept to compare it with.")
        groups = [[kept[0]]]
        for t in kept[1:]:
            if t - groups[-1][-1] > 0.5:
                groups.append([])
            groups[-1].append(t)
        early, begin = min(0.002, 0.25 / float(self.shape.rate)), Film(os.path.join(self.folder, name)).start
        made = [(["-ss", f"{max(0.0, g[0] - begin - early):.6f}", *SAFE, "-i", name], "v:0", [], len(g)) for g in groups]
        return self.verdict([(["-i", "proof.mp4"], "v:0", [], len(kept))], "[0:v:0]null[ref]", made, [len(g) for g in groups], [g[0] for g in groups])


__all__ = ["Graph", "Wish"]
