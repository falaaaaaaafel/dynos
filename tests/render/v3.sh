#!/usr/bin/env bash
# Is it worth building the encoders of Arch again for this processor? The same source of x264 and SVT-AV1 with the flags of Arch and with
# AVX2, BMI and FMA allowed everywhere (x86-64-v3); each encodes the same film five times, in turn. In a container of Arch.   v3.sh FOLDER
set -eu
t=$1; here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$t"; cd "$t"
pacman -Syu --noconfirm --needed ffmpeg python base-devel git nasm cmake ttf-liberation > /dev/null 2>&1
git clone -q --depth 1 https://code.videolan.org/videolan/x264.git; git clone -q --depth 1 https://gitlab.com/AOMediaCodec/SVT-AV1.git
arch="-march=x86-64 -mtune=generic -O2 -pipe -fno-plt -fexceptions -fstack-clash-protection -fcf-protection"
v3="-march=x86-64-v3 -mtune=skylake -O3 -pipe -fno-plt"
for kind in arch v3; do
    flags=${!kind}
    cp -r x264 "x264-$kind"; (cd "x264-$kind" && CFLAGS="$flags" ./configure --enable-static --disable-lavf --disable-swscale --disable-opencl --enable-lto && make -j4) > "$kind.log" 2>&1
    cmake -S SVT-AV1 -B "svt-$kind" -DCMAKE_BUILD_TYPE=None -DCMAKE_C_FLAGS="$flags -DNDEBUG" -DBUILD_SHARED_LIBS=OFF -DSVT_AV1_LTO=ON -DCMAKE_OUTPUT_DIRECTORY="$t/svt-$kind/out" >> "$kind.log" 2>&1
    make -C "svt-$kind" -j4 >> "$kind.log" 2>&1
done
python3 - "$here" <<'PY'
import os, sys
sys.path.insert(0, sys.argv[1])
import films
films.make("grain", os.path.abspath("grain.mp4"), rate=30, seconds=8)
films.ffmpeg("-i", "grain.mp4", "-pix_fmt", "yuv420p", "-an", "grain.y4m")
PY
python3 - <<'PY'
import glob, os, statistics, subprocess, time
svt = {k: (glob.glob(f"svt-{k}/**/SvtAv1EncApp", recursive=True) or [None])[0] or glob.glob("SVT-AV1/Bin/**/SvtAv1EncApp", recursive=True)[0] for k in ("arch", "v3")}
jobs = {"x264 superfast": lambda k: [f"x264-{k}/x264", "--quiet", "--preset", "superfast", "--crf", "20", "-o", "/dev/null", "grain.y4m"],
        "x264 medium": lambda k: [f"x264-{k}/x264", "--quiet", "--preset", "medium", "--crf", "20", "-o", "/dev/null", "grain.y4m"],
        "SVT-AV1 preset 10": lambda k: [svt[k], "-i", "grain.y4m", "--preset", "10", "--crf", "30", "-b", "/dev/null"]}
for name, job in jobs.items():
    took = {"arch": [], "v3": []}
    for _ in range(5):
        for kind in took:
            begin = time.monotonic()
            subprocess.run(job(kind), check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            took[kind].append(time.monotonic() - begin)
    a, b = (statistics.median(took[k]) for k in ("arch", "v3"))
    print(f"{name:18} flags of Arch {240 / a:6.1f} pictures in a second, x86-64-v3 {240 / b:6.1f}: {100 * (a / b - 1):+.1f} %", flush=True)
PY
