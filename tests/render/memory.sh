#!/usr/bin/env bash
# What a render of 4K does to the apps on a computer with 8 GB of memory, with different settings of the kernel. On the machine of
# GitHub: what it has more than 8 GB is held by a ballast; memory is swapped to zram, compressed with zstd, as in dynOS.  memory.sh FOLDER
set -u
here=$(cd "$(dirname "$0")" && pwd); root=$(cd "$here/../.." && pwd); t=$1; mkdir -p "$t"; cd "$t" || exit 1
gcc -O2 -o memory "$here/memory.c" || exit 1
u=$(id -u); export XDG_RUNTIME_DIR=/run/user/$u DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/$u/bus
sudo loginctl enable-linger "$USER"; for _ in {1..30}; do [[ -S $XDG_RUNTIME_DIR/bus ]] && break; sleep 1; done
sudo mkdir -p /etc/systemd/user && sudo cp "$root/profile/airootfs/etc/systemd/user/render.slice" /etc/systemd/user/; systemctl --user daemon-reload
sudo cp "$root/profile/airootfs/usr/local/bin/dynos-render" /usr/local/bin/ && sudo mkdir -p /usr/local/lib/dynos && sudo cp -r "$root/profile/airootfs/usr/local/lib/dynos/render" /usr/local/lib/dynos/
ffmpeg -v error -y -f lavfi -i "mandelbrot=s=3840x2160:r=30:start_scale=0.3:end_scale=0.05:end_pts=2000,noise=c0s=6:allf=t,format=yuv420p" -t 8 -c:v libx264 -preset ultrafast -crf 16 load4k.mp4
sudo swapoff -a; sudo modprobe zram num_devices=1 2>/dev/null; echo zstd | sudo tee /sys/block/zram0/comp_algorithm >/dev/null
all=$(awk '/^MemTotal/{print int($2/1024)}' /proc/meminfo); sudo ./memory ballast $((all - 7700)) > ballast & until grep -q ready ballast 2>/dev/null; do sleep 0.5; done
echo "== $(uname -r); $((all)) MB, of which $((all - 7700)) MB are held"
fresh() { sudo swapoff /dev/zram0 2>/dev/null; echo 1 | sudo tee /sys/block/zram0/reset >/dev/null; echo zstd | sudo tee /sys/block/zram0/comp_algorithm >/dev/null; echo 7700M | sudo tee /sys/block/zram0/disksize >/dev/null; sudo mkswap /dev/zram0 >/dev/null; sudo swapon -p 100 /dev/zram0; echo 3 | sudo tee /proc/sys/vm/drop_caches >/dev/null; }
try() {  # NAME SWAPPINESS PAGE-CLUSTER WATERMARK-SCALE BOOST, and what starts the render
    local name=$1; sudo sysctl -q vm.swappiness="$2" vm.page-cluster="$3" vm.watermark_scale_factor="$4" vm.watermark_boost_factor="$5"; shift 5; fresh
    ./memory apps 5000 > apps.txt & local a=$!; until grep -q ready apps.txt 2>/dev/null; do sleep 0.3; done
    ./memory front 500 > front.txt & local f=$!; until grep -q ready front.txt 2>/dev/null; do sleep 0.3; done
    local s; s=$(date +%s.%N); systemd-run --user --quiet --wait --collect --unit="load$RANDOM" "$@" ffmpeg -nostdin -v error -y -i "$t/load4k.mp4" -an -c:v libx265 -preset medium -x265-params log-level=error -f null - ; s=$(echo "$(date +%s.%N)-$s" | bc)
    local swapped; swapped=$(awk '/^SwapTotal/{a=$2} /^SwapFree/{print int((a-$2)/1024)}' /proc/meminfo)
    kill -TERM $f; wait $f 2>/dev/null; kill -USR1 $a; wait $a 2>/dev/null
    printf '%-44s render %5.1f s; app in front: %s; the apps behind it: %s; %s MB were swapped\n' "$name" "$s" "$(tail -1 front.txt)" "$(tail -1 apps.txt)" "$swapped"
}
# Earlier watermarks (watermark_scale_factor 125, watermark_boost_factor 0), which many recommend for zram, were tried first: the apps
# behind took 900 to 2500 ms instead of 10 to 700. So the kernel keeps its own.
for turn in 1 2 3; do
    try "as the kernel comes" 60 3 10 15000
    try "single pages" 60 0 10 15000
    try "single pages, swaps readily" 180 0 10 15000
    try "render.slice" 60 3 10 15000 --slice=render.slice
    try "render.slice, single pages" 60 0 10 15000 --slice=render.slice
    try "render.slice, single pages, swaps readily" 180 0 10 15000 --slice=render.slice
done
sudo pkill memory
