#!/usr/bin/env bash
# All that only the MacBook itself can say, in dynOS, from a terminal on its desktop: which encoders its graphics processor has, how long an
# export takes in each way and how good it is, whether that holds when it is warm, and whether a window still scrolls beside it. About 25
# minutes and 3 GB in FOLDER; mains, no other work, and nothing in front of the window that scrolls.   mac.sh FOLDER
set -u
here=$(cd "$(dirname "$0")" && pwd); mkdir -p "$1"; cd "$1" || exit 1; t=$PWD; exec > >(tee "$t/mac.txt") 2>&1
stop() { pkill -9 -x ffmpeg; while pgrep -x ffmpeg >/dev/null; do sleep 0.2; done; sleep 2; }
echo "== $(uname -r); $(pacman -Q ffmpeg intel-media-driver intel-media-sdk libvpl x264 2>&1 | tr '\n' ' ')"
echo "== mains: $(cat /sys/class/power_supply/A*/online 2>/dev/null | head -1), profile: $(powerprofilesctl get 2>&1)"
rm -f ~/.cache/dynos/render.json                                # what an earlier try remembered about the encoders
dynos-render --measure

ffmpeg -v error -y -f lavfi -i "mandelbrot=s=1920x1080:r=30:start_scale=0.3:end_scale=0.05:end_pts=2000,noise=c0s=6:allf=t,format=yuv420p" -t 60 -c:v libx264 -preset ultrafast -crf 14 -g 30 film.mp4
try() {  # NAME, and the export that runs meanwhile
    local name=$1; shift; rm -f times open.txt
    if [[ $# -gt 0 ]]; then (while true; do "$@" >/dev/null 2>&1 || break; done) & local loop=$!; disown; sleep 6; fi
    python3 "$here/scroll.py" 15 times 9
    printf '%-34s scrolling: %s\n' "$name" "$(python3 "$here/scroll.py" numbers times)"
    for _ in 1 2 3 4 5 6 7; do python3 "$here/scroll.py" open >> open.txt; done
    printf '%-34s a window opens in: %s ms (middle of 7)\n' "" "$(sort -n open.txt | sed -n 4p)"
    if [[ $# -gt 0 ]]; then kill "$loop" 2>/dev/null || echo "    … but the export had ended, so nothing ran beside it: $*"; pkill -f bin/dynos-render; stop; fi
}
echo; echo "== a window beside an export"
for _ in 1 2; do
    try "nothing else"
    try "ordinary export (x264 medium)" ffmpeg -nostdin -v error -y -i film.mp4 -c:v libx264 -preset medium -crf 19 out.mp4
    try "dynos-render, processor" dynos-render --encode --replace --by cpu film.mp4 out.mp4
    try "dynos-render, graphics processor" dynos-render --encode --replace --by gpu film.mp4 out.mp4
done
rm -f film.mp4 out.mp4 times open.txt; echo "All of it is in $t/mac.txt"
