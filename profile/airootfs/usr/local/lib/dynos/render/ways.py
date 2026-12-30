"""The ways to encode a film, the fastest first: Quick Sync of the graphics processor (through Intel's library, then through VA-API),
then the processor. A way says what ffmpeg is told; whether it is good enough is measured on the film itself (judge.py), never believed.

At the same bits a hardware encoder is a little worse than x264. That is no loss of quality when the bits follow from the quality:
it then makes a larger file, not a worse one, and the report says how much larger."""
from dataclasses import dataclass

from .machine import card, threads

# What reaches a quality in the least time without the file growing beyond reason, for "high" and for "best"; measured on four threads
# (tests/render/tune.py; the numbers are in docs/render.md). x264 is told to move fewer bits from rich places to flat ones than it does by
# itself: with its quick presets that costs up to three times the size for the same VMAF. A third of it is left, or skies get bands. And it
# weighs what each number costs before it writes it (trellis), which makes the file a third smaller for a tenth of the time.
# libvpx is ten times as fast in its "realtime" mode, and as good for the same quality.
PRESETS = {"h264": ("superfast", "veryfast"), "hevc": ("superfast", "superfast"), "av1": ("10", "8"), "vp9": ("8", "6")}
X264 = {"superfast": "aq-strength=0.3:trellis=1:deadzone-inter=12:deadzone-intra=8", "veryfast": "aq-strength=0.3:trellis=1"}
NAMES = {"h264": "H.264", "hevc": "HEVC", "av1": "AV1", "vp9": "VP9"}


@dataclass
class Way:
    codec: str
    by: str                                                     # sync, vaapi, cpu
    start: float                                                # the value at which most films have a VMAF of 95
    lean: float                                                 # how many points one step more takes
    least: float = 1
    most: float = 51
    whole: bool = True                                          # only whole numbers
    full: bool = False                                          # decoding and scaling stay on the graphics processor too
    preset: str = ""
    plain: bool = False                                         # without what this encoder refused

    @property
    def hard(self):
        return self.by != "cpu"

    @property
    def name(self):
        return f"{self.codec}-{self.by}" + ("-full" if self.full else "")

    def says(self):
        by = {"sync": "Quick Sync", "vaapi": "VA-API", "cpu": f"the processor ({self.preset})"}[self.by]
        return f"{NAMES[self.codec]} by {by}"

    def first(self, vmaf):
        """Where to begin looking for a VMAF."""
        return self.fit(self.start - (vmaf - 95) / self.lean)

    def fit(self, value):
        value = min(self.most, max(self.least, value))
        return round(value) if self.whole else round(value, 1)

    # ---- what ffmpeg is told ----
    def before(self):
        """Before the input: on which device it is decoded."""
        if self.full and self.by == "sync":
            return ["-init_hw_device", f"qsv=qs,child_device={card()},child_device_type=vaapi", "-hwaccel", "qsv", "-hwaccel_device", "qs", "-hwaccel_output_format", "qsv", "-extra_hw_frames", "48"]
        if self.full:
            return ["-init_hw_device", f"vaapi=va:{card()}", "-hwaccel", "vaapi", "-hwaccel_device", "va", "-hwaccel_output_format", "vaapi", "-extra_hw_frames", "16"]
        if self.by == "vaapi":
            return ["-init_hw_device", f"vaapi=va:{card()}", "-filter_hw_device", "va"]
        return []

    def last(self, depth):
        """The end of the filters: the form in which this encoder takes pictures."""
        if self.by == "cpu":
            return "format=" + ("yuv420p10le" if depth > 8 else "yuv420p")
        return "format=" + ("p010le" if depth > 8 else "nv12") + (",hwupload=extra_hw_frames=16" if self.by == "vaapi" else "")

    def encoder(self, value, depth, rate, bits=None):
        """The encoder and its settings. bits: this many in a second instead of a constant quality."""
        often = max(12, round(float(rate) * 4))                 # a key frame every four seconds: quick to jump in, and cheap
        ten = depth > 8
        if self.by == "sync":
            how = ["-c:v", self.codec + "_qsv", "-preset", self.preset, "-g", often, "-async_depth", 4]
            how += ["-b:v", bits, "-maxrate", bits * 3 // 2, "-bufsize", bits * 3] if bits else ["-global_quality", value]
            how += ["-profile:v", "high" if self.codec == "h264" else "main10" if ten else "main"] if self.codec != "vp9" else []
            return how + (["-look_ahead", 1, "-look_ahead_depth", 40, "-bf", 3, "-b_strategy", 1] if self.codec == "h264" and not self.plain else [])   # Gen 9.5 looks ahead for H.264 only
        if self.by == "vaapi":
            how = ["-c:v", self.codec + "_vaapi", "-g", often, "-async_depth", 4]
            how += ["-rc_mode", "VBR", "-b:v", bits, "-maxrate", bits * 3 // 2, "-bufsize", bits * 3] if bits else ["-rc_mode", "ICQ", "-global_quality", value]
            how += ["-profile:v", "high" if self.codec == "h264" else "main10" if ten else "main"] if self.codec != "vp9" else []
            return how + (["-bf", 3] if self.codec != "vp9" and not self.plain else [])
        rated = ["-b:v", bits] if bits else ["-crf", value]
        if self.codec == "h264":
            return ["-c:v", "libx264", "-preset", self.preset, "-x264-params", X264[self.preset], *rated, "-g", often] + (["-maxrate", bits * 3 // 2, "-bufsize", bits * 3] if bits else [])
        if self.codec == "hevc":
            return ["-c:v", "libx265", "-preset", self.preset, *rated, "-g", often, "-x265-params", "log-level=error:open-gop=0" + (":hdr10-opt=1" if ten else "")]
        if self.codec == "av1":
            return ["-c:v", "libsvtav1", "-preset", self.preset, *rated, "-g", often]
        return ["-c:v", "libvpx-vp9", *rated, *([] if bits else ["-b:v", 0]), "-g", often, "-row-mt", 1, "-tile-columns", 2, "-threads", threads(), "-deadline", "realtime", "-cpu-used", self.preset]


# How far a value may go for less than "high", for "high" and for "best". It is a limit for pictures that stand still: VMAF finds them good
# long after the eye does.
MOST = {"h264": (40, 32, 26), "hevc": (40, 32, 27), "av1": (60, 48, 38), "vp9": (60, 48, 38), "gpu": (44, 36, 29)}


def ways(codec, vmaf, by, full):
    """All ways for this codec and this VMAF, in the order in which they are tried. full: the film can stay on the graphics processor from
    end to end."""
    grade = 2 if vmaf >= 96.9 else 1 if vmaf >= 94 else 0
    most, slow = MOST[codec][grade], int(grade == 2)
    cpu = {"h264": Way(codec, "cpu", 21, 0.75, 6, most, False), "hevc": Way(codec, "cpu", 20, 0.9, 6, most, False),
           "av1": Way(codec, "cpu", 29, 0.4, 8, most), "vp9": Way(codec, "cpu", 30, 0.4, 8, most)}[codec]
    cpu.preset = PRESETS[codec][slow]
    hard = []
    if card() and codec in ("h264", "hevc"):
        for whole in ([True] if full else []) + [False]:
            hard.append(Way(codec, "sync", 24, 1.3, 1, MOST["gpu"][grade], full=whole, preset=("medium", "slow")[slow]))
            hard.append(Way(codec, "vaapi", 24, 1.3, 1, MOST["gpu"][grade], full=whole))
    return {"gpu": hard, "cpu": [cpu]}.get(by, hard + [cpu])
