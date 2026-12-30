#!/usr/bin/env python3
"""Which settings of an encoder reach a quality in the least time, and whether pieces side by side help. For each set of settings it
looks for the value at which the VMAF is what is asked, and prints there: pictures in a second, size, and what VMAF does not see
(SSIM, colour planes, banding by CAMBI), so that no set wins only because it pleases one measure. The settings in render/ways.py come
from this.
    tune.py FOLDER FILM TARGET [ENCODER...]"""
import json
import os
import subprocess
import sys
import time

import films

U = "no-deblock=0"
SETS = {
    "x264": [("medium", ""), ("ultrafast", ""), ("ultrafast", U), ("ultrafast", U + ":cabac=1"), ("ultrafast", U + ":cabac=1:aq-mode=1"), ("ultrafast", U + ":cabac=1:bframes=2:b-adapt=0:weightb=1"),
             ("ultrafast", U + ":cabac=1:subme=1:8x8dct=1:partitions=i8x8,i4x4"), ("ultrafast", U + ":cabac=1:subme=1:bframes=3:b-adapt=1:weightb=1:8x8dct=1:partitions=i8x8,i4x4"),
             ("superfast", ""), ("superfast", "aq-mode=0"), ("superfast", "deadzone-inter=8:deadzone-intra=6"), ("superfast", "aq-mode=0:deadzone-inter=8:deadzone-intra=6"),
             ("veryfast", ""), ("veryfast", "aq-mode=0"), ("veryfast", "aq-mode=0:deadzone-inter=8:deadzone-intra=6"), ("veryfast", "trellis=1"), ("faster", ""), ("faster", "aq-mode=0")],
    "x265": [("ultrafast", ""), ("superfast", ""), ("superfast", "aq-mode=0"), ("superfast", "aq-mode=0:cutree=0"), ("fast", "")],
    "svtav1": [("10", ""), ("9", ""), ("8", "")],
    "vp9": [("8", ""), ("7", ""), ("6", "")],
}
START = {"x264": (21, 1.6), "x265": (20, 1.6), "svtav1": (28, 0.6), "vp9": (30, 0.6)}


def score(made, reference, step=3):
    log = made + ".json"
    same = "settb=1/1000,setpts=N"
    films.ffmpeg("-i", made, "-i", reference, "-lavfi", f"[0:v]{same}[a];[1:v]{same}[b];[a][b]libvmaf=n_threads=4:n_subsample={step}:feature=name=psnr|name=float_ssim|name=cambi:log_fmt=json:log_path={log}",
                 "-fps_mode", "passthrough", "-enc_time_base:v", "filter", "-f", "null", "-")
    with open(log, encoding="utf-8") as file:
        mean = {name: value["mean"] for name, value in json.load(file)["pooled_metrics"].items()}
    return mean["vmaf"], mean["float_ssim"], min(mean["psnr_cb"], mean["psnr_cr"]), mean["cambi"]


def how(name, preset, more, value):
    if name == "x264":
        return ["-c:v", "libx264", "-preset", preset, "-crf", f"{value:.2f}", *(["-x264-params", more] if more else [])]
    if name == "x265":
        return ["-c:v", "libx265", "-preset", preset, "-crf", f"{value:.2f}", "-x265-params", "log-level=error" + (":" + more if more else "")]
    if name == "svtav1":
        return ["-c:v", "libsvtav1", "-preset", preset, "-crf", round(value)]
    return ["-c:v", "libvpx-vp9", "-crf", round(value), "-b:v", 0, "-row-mt", 1, "-tile-columns", 2, "-threads", 4, "-deadline", "realtime", "-cpu-used", preset]


def encode(arguments, reference, made):
    begin = time.monotonic()
    films.ffmpeg("-i", reference, *arguments, made)
    return time.monotonic() - begin


def together(arguments, reference, folder, count, frames):
    """The same work as several pieces at once: pictures in a second."""
    each = frames // count
    parts = [["ffmpeg", "-hide_banner", "-nostdin", "-v", "error", "-y", "-ss", f"{i * each / 50:.3f}", "-i", reference, "-frames:v", str(each), *map(str, arguments), os.path.join(folder, f"part{i}.mkv")] for i in range(count)]
    begin = time.monotonic()
    for run in [subprocess.Popen(p) for p in parts]:
        run.wait()
    return each * count / (time.monotonic() - begin)


def main():
    folder, kind, target, names = sys.argv[1], sys.argv[2], float(sys.argv[3]), sys.argv[4:] or list(SETS)
    os.makedirs(folder, exist_ok=True)
    os.environ["SVT_LOG"] = "0"
    source = os.path.join(folder, kind + ".mp4")
    if not (films.real(source, 2) if kind == "real" else films.make(kind, source, rate=30, seconds=6)):
        return
    reference = os.path.join(folder, kind + "-ref.mkv")
    films.ffmpeg("-i", source, "-an", "-c:v", "libx264", "-preset", "ultrafast", "-qp", "0", "-g", 50, reference)
    frames = int(subprocess.run(["ffprobe", "-v", "error", "-count_packets", "-show_entries", "stream=nb_read_packets", "-of", "csv=p=0", reference], capture_output=True, text=True, check=True).stdout.split(",")[0])
    out = os.path.join(folder, kind + ".out.mkv")
    print(f"{kind}: {frames} frames; against itself VMAF %.2f SSIM %.4f colour %.1f CAMBI %.2f" % score(reference, reference), flush=True)
    spent = encode(how("x264", "medium", "", 19), reference, out)
    print(f"{kind} ordinary x264 medium CRF 19: VMAF %.2f SSIM %.4f colour %.1f CAMBI %.2f {frames / spent:.1f} fps {os.path.getsize(out) / 1e6:.3f} MB" % score(out, reference), flush=True)
    for name in names:
        for preset, more in SETS[name]:
            (value, lean), seen = START[name], []
            for _ in range(5):
                spent = encode(how(name, preset, more, value), reference, out)
                seen.append((value, score(out, reference), spent, os.path.getsize(out)))
                got = seen[-1][1][0]
                if abs(got - target) < 0.2:
                    break
                if len(seen) > 1 and seen[-1][0] != seen[-2][0]:
                    measured = (seen[-2][1][0] - got) / (seen[-1][0] - seen[-2][0])
                    lean = measured if measured > 0.05 else lean
                value = min(55, max(4, value + max(-8, min(8, (got - target) / lean))))
                if name in ("svtav1", "vp9") and round(value) in [round(v) for v, *_ in seen]:
                    break
            value, got, spent, size = min(seen, key=lambda x: abs(x[1][0] - target))
            line = f"{kind} {target:.0f} {name:6} {preset:9} {more:80} value {value:5.2f} VMAF {got[0]:6.2f} SSIM {got[1]:.4f} colour {got[2]:4.1f} CAMBI {got[3]:5.2f} {frames / spent:6.1f} fps {size / 1e6:8.3f} MB"
            if kind == "real":
                line += "   2 at once %.1f fps, 4 at once %.1f fps" % tuple(together(how(name, preset, more, value), reference, folder, n, frames) for n in (2, 4))
            print(line, flush=True)


main()
