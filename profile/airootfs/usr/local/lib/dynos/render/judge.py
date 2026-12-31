"""How good a picture is, measured. VMAF (Netflix) compares each picture with the one it was made from and says how a person would
rate it: 100 is no difference, six points are one that half of all people notice. It does not see colour, so the distance of the two
colour planes (PSNR) is measured beside it. The export is always compared with the original as the export should be: the same size
and colours, made by the processor without loss."""
import json
import math
import os

from . import Missed
from .machine import threads
from .run import ffmpeg

# "high" is a little less than what half of all people notice beside the original; "best" is half of that.
# For each step: the VMAF that the film must have on the whole, how far a film whose pictures stand almost still may stay below what VMAF
# gives it for itself (97.4, not 100), the least PSNR of the colour planes in dB, and how far below the whole its worst place may be.
LEVELS = {"small": (88.0, 6.0, 30.0, 6.0), "good": (92.0, 4.0, 32.0, 5.0), "high": (95.0, 2.0, 34.0, 4.0), "best": (97.0, 1.5, 37.0, 3.0)}
SPARE = 0.3                                                     # above what is asked: only some pictures are measured, all must be good
AIM = 0.3                                                       # and the samples a little more, or the whole film would have to be made again
HARDER = 0.25                                                   # this part of what the worst place may fall short is kept for places harder than the samples


def level(quality):
    """What a word or a number from 1 to 100 asks for. 70 is "high", 95 "best"."""
    if quality in LEVELS:
        return LEVELS[quality]
    value = min(100.0, max(1.0, float(quality)))
    steps = [(1, (70.0, 12.0, 26.0, 9.0)), (30, LEVELS["small"]), (50, LEVELS["good"]), (70, LEVELS["high"]), (95, LEVELS["best"]), (100, (98.5, 0.6, 40.0, 1.0))]
    for (a, low), (b, high) in zip(steps, steps[1:]):
        if value <= b:
            t = (value - a) / (b - a)
            return tuple(x + (y - x) * t for x, y in zip(low, high))
    return steps[-1][1]


class Score:
    """pieces: (VMAF, PSNR of the worse colour plane) of each; hard: how many at the end are there because they are the hardest places.
    They say nothing about the film on the whole."""
    def __init__(self, pieces, hard=0):
        self.pieces, even = pieces, pieces[:len(pieces) - hard]
        self.vmaf = sum(p[0] for p in even) / len(even)
        self.even, self.hard = len(even), hard
        self.worst = min(p[0] for p in pieces)
        self.colour = min(p[1] for p in pieces)


class Target:
    """What a film must reach. `itself` gives, when it is needed, what each piece of it gets when it is compared with itself."""
    def __init__(self, asked, itself):
        self.asked, self.itself, self.each = asked, itself, None
        self.vmaf = asked[0]

    def short(self, score):
        """How many points a score is short of it; below zero: it is reached, with so much to spare."""
        def far(each):
            self.vmaf = sum(each[:score.even]) / score.even
            worst = max(e - p[0] for e, p in zip(each, score.pieces)) - self.asked[3] + (0 if score.hard else HARDER * self.asked[3])
            return max(self.vmaf - score.vmaf, worst, (self.asked[2] - score.colour) if score.colour < self.asked[2] else -99) + SPARE
        plain = [self.asked[0]] * len(score.pieces)
        if not self.each and far(plain) > 0:
            self.each = [min(self.asked[0], p[0] - self.asked[1]) for p in self.itself().pieces]
        return far(self.each or plain)


def compare(inputs, graph, counts, high, depth, folder, hard=0):
    """The score of each piece. The graph makes [made] and [ref] out of the inputs: the same pictures, piece after piece; counts says how
    many belong to each piece, hard how many pieces at the end are the hardest places."""
    same = "settb=1/1000,setpts=N,format=" + ("yuv420p10le" if depth > 8 else "yuv420p")
    if high < 1000:                                             # as it is seen: on the whole screen
        same = "scale=-2:1080:flags=bicubic," + same
    model = "vmaf_4k_v0.6.1" if high >= 1600 else "vmaf_v0.6.1"
    # So many pictures are enough to know the mean to 0.2 points. Every second or fourth would be wrong by up to 1.8: encoders give each
    # second one fewer bits, each fourth one more, and only those would be seen. An odd step meets all of them in turn.
    step = max(1, min(min(counts) // 3, round(sum(counts) / (20 if high >= 1600 else 45))))
    step -= 1 - step % 2
    graph += (f";[made]{same}[a];[ref]{same}[b];[a][b]libvmaf=model=version={model}:feature=name=psnr:n_threads={threads()}:n_subsample={step}"
              ":log_fmt=json:log_path=score.json:eof_action=endall")
    ffmpeg([*inputs, "-filter_complex", graph, "-an", "-fps_mode", "passthrough", "-enc_time_base:v", "filter", "-f", "null", "-"], folder)
    log = os.path.join(folder, "score.json")
    with open(log, encoding="utf-8") as file:
        frames = json.load(file)["frames"]
    os.remove(log)
    pieces, begin = [], 0
    for count in counts:
        inside = [f["metrics"] for f in frames if begin <= f["frameNum"] < begin + count]
        if not inside:
            raise Missed("The export has too few pictures.")
        mean = sum(m["vmaf"] for m in inside) / len(inside)
        planes = [sum(10 ** (-m[p] / 10) for m in inside) / len(inside) for p in ("psnr_cb", "psnr_cr")]
        pieces.append((mean, -10 * math.log10(max(planes))))
        begin += count
    return Score(pieces, hard)
