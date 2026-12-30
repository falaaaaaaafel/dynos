"""x264 at a given bit rate without B-frames, as Momentum and Kinetic ask for it (packages/crafts/dynos/src/encode.rs): what other settings
give for the same bits. From raw pictures, as the apps hand them over.   bits.py FOLDER"""
import json
import os
import subprocess
import sys
import time

import films

folder = sys.argv[1]
os.makedirs(folder, exist_ok=True)
at = lambda name: os.path.join(folder, name)
MODEL = "libvmaf=model=version=vmaf_v0.6.1:feature=name=float_ssim|name=cambi:n_threads=4:n_subsample=3:log_fmt=json:log_path=" + at("v.json")
for film, name in ((films.real(at("real.mp4"), 4), "real"), (films.make("grain", at("grain.mp4"), rate=30, seconds=12), "grain"), (films.make("motion", at("motion.mp4"), rate=30, seconds=12), "motion")):
    films.ffmpeg("-i", film, "-an", "-pix_fmt", "yuv420p", "-f", "yuv4mpegpipe", at("raw.y4m"))
    for kbps in (8000, 20000):
        for how in (["veryfast"], ["veryfast", "-aq-strength", "0.3"], ["superfast"], ["superfast", "-aq-strength", "0.3"], ["superfast", "-x264-params", "aq-strength=0.3:trellis=1:deadzone-inter=12:deadzone-intra=8"], ["veryfast", "-x264-params", "aq-strength=0.3:trellis=1"]):
            begin = time.monotonic()
            run = subprocess.run(["ffmpeg", "-nostdin", "-v", "error", "-stats", "-y", "-i", at("raw.y4m"), "-c:v", "libx264", "-preset", *how, "-profile:v", "high", "-bf", "0", "-g", "60",
                                  "-b:v", f"{kbps}k", "-maxrate", f"{kbps * 3 // 2}k", "-bufsize", f"{kbps * 3}k", at("made.mp4")], capture_output=True, text=True, check=True)
            spent = time.monotonic() - begin
            count = int(run.stderr.split("frame=")[-1].split()[0])
            films.ffmpeg("-i", at("made.mp4"), "-i", at("raw.y4m"), "-lavfi", f"[0:v]settb=1/1000,setpts=N[a];[1:v]settb=1/1000,setpts=N[b];[a][b]{MODEL}", "-f", "null", "-")
            with open(at("v.json"), encoding="utf-8") as file:
                mean = json.load(file)["pooled_metrics"]
            print(f"{name:7} {kbps:6} kbit/s  {' '.join(how):88} {count / spent:6.1f} fps  VMAF {mean['vmaf']['mean']:6.2f}  SSIM {mean['float_ssim']['mean']:.4f}  CAMBI {mean['cambi']['mean']:5.2f}  {os.path.getsize(at('made.mp4')) / 1e6:6.2f} MB", flush=True)
