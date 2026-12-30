#!/usr/bin/env python3
"""Before and after: the same films exported as most programs do it (ffmpeg with x264 medium, x265 medium, or libvpx as it comes) and with
dynos-render. Time, size and quality of the whole film, every number with its command.   table.py FOLDER"""
import json
import os
import subprocess
import sys
import time

import films  # noqa: E402

FOLDER = os.path.abspath(sys.argv[1])
PROGRAM = os.environ.get("DYNOS_RENDER", "/usr/local/bin/dynos-render")
os.makedirs(FOLDER, exist_ok=True)
rows = []


def at(name):
    return os.path.join(FOLDER, name)


def score(made, film, change="null", depth=8, high=1080):
    line = "settb=1/1000,setpts=N,format=" + ("yuv420p10le" if depth > 8 else "yuv420p")
    log = at("vmaf.json")
    films.ffmpeg("-i", made, "-i", film, "-lavfi", f"[0:v]{line}[a];[1:v]{change},{line}[b];[a][b]libvmaf=model=version={'vmaf_4k_v0.6.1' if high >= 1600 else 'vmaf_v0.6.1'}:feature=name=psnr|name=float_ssim:n_threads=4:n_subsample=3:log_fmt=json:log_path={log}",
                 "-fps_mode", "passthrough", "-enc_time_base:v", "filter", "-f", "null", "-")
    with open(log, encoding="utf-8") as file:
        mean = json.load(file)["pooled_metrics"]
    return round(mean["vmaf"]["mean"], 2), round(mean["float_ssim"]["mean"], 4), round(mean["vmaf"]["min"], 1)


def measure(film, what, how, command, change="null", depth=8, high=1080, first=True):
    out = command[-1]
    if os.path.exists(out):
        os.remove(out)
    if first:                                                   # each export as the first of its kind, so nothing is known about it
        subprocess.run(["rm", "-rf", at("cache")], check=True)
    begin = time.monotonic()
    run = subprocess.run(list(map(str, command)), capture_output=True, text=True, check=False, env={**os.environ, "XDG_CACHE_HOME": at("cache")})
    spent = time.monotonic() - begin
    if run.returncode:
        print("FAILED", what, how, run.stderr[-600:], flush=True)
        return
    vmaf, ssim, worst = score(out, film, change, depth, high)
    length = float(subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", film], capture_output=True, text=True, check=True).stdout)
    row = {"film": what, "how": how, "seconds": round(spent, 1), "speed": round(length / spent, 2), "vmaf": vmaf, "worst": worst, "ssim": ssim, "mb": round(os.path.getsize(out) / 1e6, 2), "command": " ".join(map(str, command)).replace(FOLDER + "/", "")}
    rows.append(row)
    if os.path.exists(at("report.json")):
        with open(at("report.json"), encoding="utf-8") as file:
            row["times"] = json.load(file).get("times")
        os.remove(at("report.json"))
    print(f"{what:22} {how:26} {spent:7.1f} s  {length / spent:5.2f}×  VMAF {vmaf:6.2f} (one picture at least {worst:5.1f})  SSIM {ssim:.4f}  {row['mb']:8.2f} MB   {row.get('times') or ''} {row['command']}", flush=True)


def ordinary(film, encoder, out, more=()):
    return ["ffmpeg", "-nostdin", "-v", "error", "-y", "-i", film, *more, *encoder, out]


def ours(film, out, *how):
    return ["python3", PROGRAM, "--replace", "--encode", "--report", at("report.json"), *how, film, out]


def minute():
    """A film as people cut them: grain, motion and text one after the other."""
    parts = [films.make(kind, at(f"part-{kind}.mp4"), rate=30, seconds=20) for kind in ("grain", "motion", "text")]
    with open(at("parts.txt"), "w", encoding="utf-8") as file:
        file.writelines(f"file {os.path.basename(p)}\n" for p in parts)
    films.ffmpeg("-f", "concat", "-i", at("parts.txt"), "-c", "copy", at("minute.mp4"))
    return at("minute.mp4")


X264 = ["-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "19", "-c:a", "aac", "-b:a", "192k", "-movflags", "+faststart"]
X265 = ["-c:v", "libx265", "-crf", "21", "-x265-params", "log-level=error", "-tag:v", "hvc1", "-c:a", "aac", "-b:a", "192k"]
VP9 = ["-c:v", "libvpx-vp9", "-b:v", "0", "-row-mt", "1", "-crf", "23", "-c:a", "libopus"]

real = films.real(at("real.mp4"), 8)
sources = [(real, "real footage 1080p50", 8, 1080)] if real else []
sources += [(films.make("grain", at("grain.mp4"), rate=60, seconds=24), "grain 1080p60", 8, 1080), (films.make("motion", at("motion.mp4"), rate=60, seconds=24), "fast motion 1080p60", 8, 1080),
            (films.make("text", at("text.mp4"), rate=60, seconds=24), "text of a screen 1080p60", 8, 1080), (minute(), "a minute of all 1080p30", 8, 1080)]
for film, what, depth, high in sources:
    measure(film, what, "ordinary, H.264", ordinary(film, X264, at("a.mp4")), depth=depth, high=high)
    if film is real:
        for name, path in (("original", film), ("ordinary", at("a.mp4"))):
            films.ffmpeg("-ss", 3, "-i", path, "-frames:v", 1, "-vf", "crop=720:450:700:500", at(f"crop-{name}.png"))
    measure(film, what, "dynos-render, high", ours(film, at("b.mp4")), depth=depth, high=high)
    if film is real:
        films.ffmpeg("-ss", 3, "-i", at("b.mp4"), "-frames:v", 1, "-vf", "crop=720:450:700:500", at("crop-export.png"))
    measure(film, what, "dynos-render, best", ours(film, at("c.mp4"), "--quality", "best"), depth=depth, high=high)
if real:
    measure(real, "real footage 1080p50", "ordinary, HEVC", ordinary(real, X265, at("a.mp4")))
    measure(real, "real footage 1080p50", "dynos-render, HEVC", ours(real, at("b.mp4"), "--codec", "hevc"))
    measure(real, "real footage 1080p50", "dynos-render, AV1", ours(real, at("b.mp4"), "--codec", "av1"))
    small = films.real(at("short.mp4"), 2)
    measure(small, "real, 6 s, for WebM", "ordinary, WebM", ordinary(small, VP9, at("a.webm")))
    measure(small, "real, 6 s, for WebM", "dynos-render, WebM", ours(small, at("b.webm")))
    # The usual case: other films of this size were exported before.
    measure(small, "real, 6 s", "dynos-render, high", ours(small, at("b.mp4")))
    measure(real, "real footage 1080p50", "dynos-render, a later film", ours(real, at("b.mp4")), first=False)
    measure(at("grain.mp4"), "grain 1080p60", "dynos-render, a later film", ours(at("grain.mp4"), at("b.mp4")), first=False)
    begin = time.monotonic()
    subprocess.run(["python3", PROGRAM, "--replace", real, at("copy.mkv")], check=True, capture_output=True)
    print(f"another container, nothing encoded: {time.monotonic() - begin:.1f} s", flush=True)
large = films.make("grain", at("large.mp4"), size="3840x2160", rate=30, seconds=12)
measure(large, "grain 4K30", "ordinary, H.264", ordinary(large, X264, at("a.mp4")), high=2160)
measure(large, "grain 4K30", "dynos-render, high", ours(large, at("b.mp4")), high=2160)
down = "scale=1920:1080:flags=lanczos+accurate_rnd+full_chroma_int"
measure(large, "4K30 to 1080p", "ordinary, H.264", ordinary(large, X264, at("a.mp4"), ["-vf", "scale=-2:1080:flags=lanczos"]), change=down)
measure(large, "4K30 to 1080p", "dynos-render, high", ours(large, at("b.mp4"), "--height", 1080), change=down)
hdr = films.make("motion", at("hdr.mp4"), rate=30, seconds=12, bits=10, codec="hevc", hdr=True)
measure(hdr, "HDR 10 bits 1080p30", "ordinary, HEVC", ordinary(hdr, [*X265, "-pix_fmt", "yuv420p10le"], at("a.mp4")), depth=10)
measure(hdr, "HDR 10 bits 1080p30", "dynos-render, high", ours(hdr, at("b.mp4")), depth=10)

# Jumping in a film while it is edited: the picture at twenty places, one after the other.
camera = films.make("grain", at("camera.mp4"), size="3840x2160", rate=30, seconds=12, bits=10, codec="hevc")
begin = time.monotonic()
subprocess.run(["python3", PROGRAM, "--replace", "--proxy", camera, at("stand-in.mp4")], check=True, capture_output=True)
print(f"a stand-in for 12 s of 4K HEVC with 10 bits: {time.monotonic() - begin:.1f} s, {os.path.getsize(at('stand-in.mp4')) / 1e6:.1f} MB (the film: {os.path.getsize(camera) / 1e6:.1f} MB)", flush=True)
for name in ("camera.mp4", "stand-in.mp4"):
    took = []
    for i in range(20):
        begin = time.monotonic()
        films.ffmpeg("-ss", round((i * 7919 % 1150) / 100, 2), "-i", at(name), "-an", "-frames:v", 1, "-f", "null", "-")
        took.append((time.monotonic() - begin) * 1000)
    took.sort()
    print(f"a jump in {name}: middle {took[10]:.0f} ms, longest {took[-1]:.0f} ms (the start of ffmpeg included)", flush=True)
with open(at("table.json"), "w", encoding="utf-8") as file:
    json.dump(rows, file, indent=1)
