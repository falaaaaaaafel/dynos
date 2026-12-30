"""Do samples say what the whole film will be like? (temporary)   bias.py FOLDER"""
import json, os, subprocess, sys, time
import films
F = sys.argv[1]; os.makedirs(F, exist_ok=True); at = lambda n: os.path.join(F, n)
X264 = ["-c:v", "libx264", "-preset", "superfast", "-x264-params", "aq-strength=0.3:trellis=1:deadzone-inter=12:deadzone-intra=8"]
WAYS = {"x264": (X264, "-crf", (19, 24)), "x264 best": (["-c:v", "libx264", "-preset", "veryfast", "-x264-params", "aq-strength=0.3:trellis=1"], "-crf", (17,)), "x265": (["-c:v", "libx265", "-preset", "superfast", "-x265-params", "log-level=error:open-gop=0"], "-crf", (20,)),
        "av1": (["-c:v", "libsvtav1", "-preset", "10"], "-crf", (29,)), "vp9": (["-c:v", "libvpx-vp9", "-b:v", "0", "-row-mt", "1", "-tile-columns", "2", "-threads", "4", "-deadline", "realtime", "-cpu-used", "8"], "-crf", (30,))}

def vmaf(a, b, step=1, model="vmaf_v0.6.1"):
    films.ffmpeg("-i", a, "-i", b, "-lavfi", f"[0:v]settb=1/1000,setpts=N[a];[1:v]settb=1/1000,setpts=N[b];[a][b]libvmaf=model=version={model}:n_threads=4:n_subsample={step}:feature=name=psnr:log_fmt=json:log_path={at('v.json')}", "-fps_mode", "passthrough", "-enc_time_base:v", "filter", "-f", "null", "-")
    return [(f["metrics"]["vmaf"], f["metrics"]["integer_motion2"]) for f in json.load(open(at("v.json")))["frames"]]
mean = lambda x: sum(x) / len(x)
sources = [("real", films.real(at("real.mp4"), 2), 50), ("grain", films.make("grain", at("grain.mp4"), rate=60, seconds=9), 60), ("motion", films.make("motion", at("motion.mp4"), rate=60, seconds=9), 60), ("text", films.make("text", at("text.mp4"), rate=60, seconds=9), 60), ("gradient", films.make("gradient", at("gradient.mp4"), rate=30, seconds=9), 30)]
for name, film, rate in sources:
    if not film: continue
    films.ffmpeg("-i", film, "-an", "-c:v", "libx264", "-preset", "ultrafast", "-qp", 0, at("whole.mkv")); total = len(films_n := vmaf(at("whole.mkv"), at("whole.mkv"), 4)) * 4
    print(f"== {name}: itself {mean([v for v, _ in films_n]):.2f} (least {min(v for v, _ in films_n):.2f}), motion {mean([m for _, m in films_n]):.2f} (least {min(m for _, m in films_n):.2f})", flush=True)
    spots = [int(rate * s) for s in ((1, 3, 5) if name == "real" else (1, 4, 7))]
    for kind, (how, word, values) in WAYS.items():
        for value in values:
            films.ffmpeg("-i", at("whole.mkv"), *how, word, value, "-g", rate * 4, at("made.mkv")); all_ = [v for v, _ in vmaf(at("made.mkv"), at("whole.mkv"))]
            line = f"{name:8} {kind:9} {value}: whole {mean(all_):6.2f}, there {' '.join(f'{mean(all_[s:s + 24]):6.2f}' for s in spots)} |"
            for lead, tail in ((0, 0), (0, 12), (0, 24), (12, 12)):
                scores, n = [], lead + 24 + tail
                pick = "+".join(f"between(n,{max(0, s - lead)},{max(0, s - lead) + n - 1})" for s in spots)
                films.ffmpeg("-i", at("whole.mkv"), "-vf", f"select='{pick}',setpts=N/{rate}/TB", "-r", rate, "-c:v", "libx264", "-preset", "ultrafast", "-qp", 0, at("ref.mkv"))
                films.ffmpeg("-i", at("ref.mkv"), *how, word, value, "-g", rate * 4, "-force_key_frames", f"expr:eq(mod(n,{n}),0)", at("s.mkv")); s = [v for v, _ in vmaf(at("s.mkv"), at("ref.mkv"))]
                line += f" lead {lead} tail {tail}: {' '.join(f'{mean(s[i * n + lead:i * n + lead + 24]):6.2f}' for i in range(3))} |"
            print(line, flush=True)
            if kind == "x264": print(f"{'':20} one picture in 1 2 3 4 6 of the first 24: {' '.join(f'{mean(all_[spots[0]:spots[0] + 24:k]):.2f}' for k in (1, 2, 3, 4, 6))}", flush=True)
films.ffmpeg("-i", at("grain.mp4"), "-frames:v", 60, "-an", "-c:v", "libx264", "-preset", "ultrafast", "-qp", 0, at("t.mkv")); films.ffmpeg("-i", at("t.mkv"), "-frames:v", 60, "-vf", "scale=3840:2160", "-c:v", "libx264", "-preset", "ultrafast", "-qp", 0, at("t4.mkv"))
for f, model in (("t.mkv", "vmaf_v0.6.1"), ("t4.mkv", "vmaf_4k_v0.6.1")):
    for step in (1, 2, 3, 5):
        begin = time.monotonic(); vmaf(at(f), at(f), step, model); print(f"VMAF of 60 pictures of {f}, one in {step}: {time.monotonic() - begin:.2f} s", flush=True)
