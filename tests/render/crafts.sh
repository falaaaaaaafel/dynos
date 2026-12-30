#!/usr/bin/env bash
# What the instructions of this processor (x86-64-v3: AVX2, FMA) give the apps of packages/crafts. Their picture code is plain
# Rust without instructions written by hand, so the compiler decides. Two programs of the projects themselves, each built
# twice: the video encoder of Momentum's export, and the frames of its preview. Both must say the same numbers of bytes and checksums.
#   docker run --rm -v "$PWD:/dynos" archlinux:latest bash /dynos/tests/render/crafts.sh /dynos/results
set -uo pipefail
out=$1; here=$(cd -- "$(dirname -- "$0")" && pwd); mkdir -p "$out"; export LANG=C.UTF-8
pacman -Syu --noconfirm --needed base-devel git rustup ffmpeg clang cmake nasm > "$out/pacman.log" 2>&1 || { tail -20 "$out/pacman.log"; exit 1; }
source "$here/../../packages/crafts/apps/momentum.conf" 2>/dev/null || { commit=b2853f13f27f3bafdaf96666f9c5f121bf98f7df; libs=a4db799563c9ccd7217e1731ec34c58f6ba57248; }
export RUSTUP_TOOLCHAIN=1.100.0 CARGO_INCREMENTAL=0; rustup toolchain install $RUSTUP_TOOLCHAIN --profile minimal --no-self-update > "$out/rustup.log" 2>&1
fetch() { git init -q "$2" && git -C "$2" fetch -q --depth 1 "https://github.com/storytold/$1" "$3" && git -C "$2" checkout -q FETCH_HEAD; }
fetch filmcraft /tmp/app "$commit" && fetch craft-libs /tmp/libs "$libs" || exit 1
ffmpeg -v error -f lavfi -i "mandelbrot=s=1920x1080:r=30,noise=alls=6:allf=t" -frames:v 90 -pix_fmt yuv420p /tmp/in.yuv
for kind in generic v3; do
    flags=--cap-lints=warn; [[ $kind == v3 ]] && flags+=' -C target-cpu=x86-64-v3'
    ( cd /tmp/libs && RUSTFLAGS=$flags cargo build --release -q -p craft-video --features h264-encode,h264-decode,hevc-decode,threads --examples --target-dir "/tmp/libs-$kind" ) 2>&1 | tail -5
    ( cd /tmp/app && RUSTFLAGS=$flags cargo build --release -q -p filmcraft-render --example frame_bench --target-dir "/tmp/app-$kind" ) 2>&1 | tail -5
done
for turn in 1 2 3; do for kind in generic v3; do
    echo "== $turn $kind"
    "/tmp/libs-$kind/release/examples/h264_h264enc_bench" /tmp/in.yuv 1920 1080 90 "/tmp/$kind.h264" balanced vbr20000
    "/tmp/app-$kind/release/examples/frame_bench"
done; done | tee "$out/crafts.txt"
for x in ultrafast superfast veryfast faster fast medium; do   # the same picture through x264, to know where that encoder stands
    s=$(date +%s.%N); ffmpeg -v error -y -f rawvideo -pix_fmt yuv420p -s 1920x1080 -r 30 -i /tmp/in.yuv -c:v libx264 -preset $x -b:v 20M -maxrate 30M -bufsize 40M "/tmp/$x.h264"
    echo "x264 $x: $(echo "scale=1; 90/($(date +%s.%N)-$s)" | bc 2>/dev/null || python3 -c "import time;print(round(90/(time.time()-$s),1))") fps, $(stat -c %s "/tmp/$x.h264") bytes"
done | tee -a "$out/crafts.txt"
for f in generic v3 ultrafast superfast veryfast faster fast medium; do
    ffmpeg -v error -r 30 -i "/tmp/$f.h264" -f rawvideo -pix_fmt yuv420p -s 1920x1080 -r 30 -i /tmp/in.yuv -lavfi "libvmaf=n_threads=4:log_fmt=json:log_path=/tmp/v.json" -f null - && echo "$f: VMAF $(python3 -c 'import json;print(round(json.load(open("/tmp/v.json"))["pooled_metrics"]["vmaf"]["mean"],2))')"
done | tee -a "$out/crafts.txt"
