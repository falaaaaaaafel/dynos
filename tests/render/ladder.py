#!/usr/bin/env python3
"""Which preset of which encoder reaches a quality in the least time: for each film and preset it looks for the value at which the
VMAF is 95 (or what is asked), and prints pictures per second and size there. The table in render/ways.py comes from this.
    ladder.py FOLDER FILM TARGET..."""
import json
import os
import subprocess
import sys
import time

import films

ENCODERS = {
    "x264": ("libx264", ["ultrafast", "superfast", "veryfast", "faster", "fast", "medium"], 23, 1.0),
    "x265": ("libx265", ["ultrafast", "superfast", "veryfast", "fast", "medium"], 25, 1.0),
    "svtav1": ("libsvtav1", ["13", "12", "11", "10", "8", "6"], 32, 1.6),
    "vp9": ("libvpx-vp9", ["8", "6", "5", "4", "2"], 34, 1.4),
}


def score(made, reference, step=1, threads=4):
    log = made + ".json"
    begin = time.monotonic()
    films.ffmpeg("-i", made, "-i", reference, "-lavfi", f"[0:v]settb=1/1000,setpts=N[a];[1:v]settb=1/1000,setpts=N[b];[a][b]libvmaf=n_threads={threads}:n_subsample={step}:log_fmt=json:log_path={log}", "-f", "null", "-")
    spent = time.monotonic() - begin
    with open(log, encoding="utf-8") as file:
        return json.load(file)["pooled_metrics"]["vmaf"]["mean"], spent


def encode(name, preset, value, reference, made, more=()):
    encoder = ENCODERS[name][0]
    how = ["-c:v", encoder, "-crf", f"{value:.2f}" if name in ("x264", "x265") else str(round(value))]
    if name == "vp9":
        how += ["-b:v", "0", "-row-mt", "1", "-tile-columns", "2", "-threads", "4", "-deadline", "realtime" if int(preset) > 5 else "good", "-cpu-used", preset]
    else:
        how += ["-preset", preset]
    if name == "x265":
        how += ["-x265-params", "log-level=error"]
    begin = time.monotonic()
    films.ffmpeg("-i", reference, *how, *more, made)
    return time.monotonic() - begin


def main():
    folder, kind, targets = sys.argv[1], sys.argv[2], [float(x) for x in sys.argv[3:]] or [95.0]
    os.makedirs(folder, exist_ok=True)
    os.environ["SVT_LOG"] = "0"
    source = os.path.join(folder, kind + ".mp4")
    made = films.real(source) if kind == "real" else films.make(kind, source, rate=30, seconds=6)
    if not made:
        return
    reference = os.path.join(folder, kind + "-ref.mkv")   # without loss, quick to read: so only the encoder is timed
    films.ffmpeg("-i", source, "-an", "-c:v", "libx264", "-preset", "ultrafast", "-qp", "0", reference)
    count = int(subprocess.run(["ffprobe", "-v", "error", "-count_packets", "-show_entries", "stream=nb_read_packets", "-of", "csv=p=0", reference], capture_output=True, text=True, check=True).stdout.split(",")[0])
    itself = score(reference, reference)
    print(f"{kind}: {count} frames; against itself VMAF {itself[0]:.2f}, {count / itself[1]:.0f} fps", flush=True)
    for target in targets:
        for name, (encoder, presets, start, slope) in ENCODERS.items():
            for preset in presets:
                value, seen = start, []
                for _ in range(5):
                    out = os.path.join(folder, f"{kind}.{name}.mkv")
                    spent = encode(name, preset, value, reference, out)
                    got = score(out, reference)[0]
                    seen.append((value, got, spent, os.path.getsize(out)))
                    if abs(got - target) < 0.25 or (name in ("svtav1", "vp9") and len({round(v) for v, *_ in seen}) < len(seen)):
                        break
                    if len(seen) > 1 and seen[-1][0] != seen[-2][0] and (seen[-1][1] - seen[-2][1]) * (seen[-1][0] - seen[-2][0]) < 0:
                        lean = (seen[-1][1] - seen[-2][1]) / (seen[-1][0] - seen[-2][0])
                    else:
                        lean = -slope
                    value = min(55, max(4, value + max(-9, min(9, (target - got) / lean))))
                value, got, spent, size = min(seen, key=lambda x: abs(x[1] - target))
                print(f"{kind} {target:.1f} {name:7} {preset:9} value {value:5.2f} VMAF {got:6.2f} {count / spent:7.1f} fps {size / 1e6:8.3f} MB", flush=True)


main()
