#!/usr/bin/env bash
# Does a window still scroll, and a film still play, while a render takes all of the processor? On the machine of GitHub (Ubuntu with
# systemd), four threads, with a real window manager (sway, no screen, drawn by the processor) and a real window (GTK). The parts stand
# where they stand in dynOS: the window manager in the scope of the session, the apps in the service of the desktop, the render where the
# program that is tried puts it.   smooth.sh FOLDER
set -u
here=$(cd "$(dirname "$0")" && pwd); root=$(cd "$here/../.." && pwd); t=$1; mkdir -p "$t"; cd "$t" || exit 1
u=$(id -u); export XDG_RUNTIME_DIR=/run/user/$u DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/$u/bus
sudo loginctl enable-linger "$USER"; for _ in {1..30}; do systemctl --user is-system-running >/dev/null 2>&1; [[ -S $XDG_RUNTIME_DIR/bus ]] && break; sleep 1; done
sudo mkdir -p /etc/systemd/user && sudo cp "$root/profile/airootfs/etc/systemd/user/render.slice" /etc/systemd/user/
sudo cp "$root/profile/airootfs/usr/local/bin/dynos-render" /usr/local/bin/ && sudo mkdir -p /usr/local/lib/dynos && sudo cp -r "$root/profile/airootfs/usr/local/lib/dynos/render" /usr/local/lib/dynos/
systemctl --user daemon-reload
ffmpeg -v error -y -f lavfi -i "mandelbrot=s=1920x1080:r=30:start_scale=0.3:end_scale=0.05:end_pts=2000,noise=c0s=6:allf=t,format=yuv420p" -t 60 -c:v libx264 -preset ultrafast -crf 16 -g 30 load.mp4
ffmpeg -v error -y -f lavfi -i "testsrc2=s=1920x1080:r=60,format=yuv420p" -t 20 -c:v libx264 -preset veryfast -crf 20 play.mp4
EXPORT="ffmpeg -nostdin -v error -y -stream_loop -1 -i $t/load.mp4 -an -c:v libx264 -preset medium -crf 19 -progress $t/progress -f null -"

desk() {  # the window manager, in a scope of the session like the one that logind makes
    sudo systemd-run --quiet --scope --slice="user-$u.slice" --unit="session-try$RANDOM" --uid="$u" --gid="$(id -g)" env XDG_RUNTIME_DIR="$XDG_RUNTIME_DIR" DBUS_SESSION_BUS_ADDRESS="$DBUS_SESSION_BUS_ADDRESS" \
        WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 sway -c "$t/sway" >"$t/sway.log" 2>&1 &
    for _ in {1..50}; do W=$(find "$XDG_RUNTIME_DIR" -maxdepth 1 -name 'wayland-[0-9]' -printf '%f\n' | head -1); [[ -n $W ]] && break; sleep 0.2; done
    [[ -n $W ]] || { cat "$t/sway.log"; exit 1; }; sleep 1
}
undesk() { pkill -x sway; sleep 1; rm -f "$XDG_RUNTIME_DIR"/wayland-*; }
printf 'output HEADLESS-1 resolution 1440x900@60Hz\ndefault_border none\n' > sway
# An app of the desktop: in its service, in the slice of the session.
app() { systemd-run --user --quiet --wait --collect --slice=session.slice -E WAYLAND_DISPLAY="$W" -E GDK_BACKEND=wayland -E GSK_RENDERER=cairo -E HOME="$HOME" --unit="desktop$RANDOM" "$@"; }

numbers() {  # of the times in a file: how long between two pictures, and how many of a screen with 60 were missed
    python3 - "$1" <<'PY'
import sys
t = [int(x) for x in open(sys.argv[1])][30:]
gaps = sorted((b - a) / 1000 for a, b in zip(t, t[1:]))
missed = sum(max(0, round(g / (1000 / 60)) - 1) for g in gaps)
at = lambda q: gaps[min(len(gaps) - 1, int(q * len(gaps)))]
print(f"{len(gaps)} pictures, middle {at(.5):5.1f} ms, 95 of 100 within {at(.95):5.1f}, 99 within {at(.99):6.1f}, longest {gaps[-1]:6.1f} ms; missed {100 * missed / (missed + len(gaps)):5.1f} %")
PY
}
cat > player <<'SH'
#!/bin/sh
exec mpv --no-config --vo=wlshm --no-audio --hwdec=no --length=12 --term-status-msg='shown ${estimated-frame-number} dropped ${frame-drop-count} by the decoder ${decoder-frame-drop-count} late ${vo-delayed-frame-count}' "$1"
SH
chmod +x player
stop() { pkill -9 -x ffmpeg; while pgrep -x ffmpeg >/dev/null; do sleep 0.2; done; }          # asked kindly it encodes what it still has, for many seconds
try() {  # NAME, and the command that starts the render
    local name=$1 a b; shift; rm -f progress times play.txt open.txt; stop; sleep 1
    [[ $# -gt 0 ]] && { "$@" & sleep 4; }
    a=$(frames); app python3 "$here/scroll.py" 15 "$t/times" 9; b=$(frames)
    printf '%-46s scrolling: %s; the render: %5.1f pictures in a second\n' "$name" "$(numbers times)" "$(echo "(${b:-0}-${a:-0})/16" | bc -l)"
    for _ in 1 2 3 4 5 6 7; do app bash -c "python3 '$here/scroll.py' open >> '$t/open.txt'"; done
    printf '%-46s a window opens in: %s ms (middle of %s)\n' "" "$(sort -n open.txt | sed -n 4p)" "$(sort -n open.txt | tr '\n' ' ')"
    app bash -c "'$t/player' '$t/play.mp4' > '$t/play.txt' 2>&1"
    printf '%-46s playing 1080p60: %s\n' "" "$(tr '\r' '\n' < play.txt | sed 's/\x1b\[[0-9;]*[A-Za-z]//g' | grep -a 'shown [0-9]' | tail -1)"
    stop; sleep 1
}
frames() { grep -s '^frame=' progress | tail -1 | cut -d= -f2; }
alone() { local name=$1 a b; shift; rm -f progress; "$@" & sleep 5; a=$(frames); sleep 15; b=$(frames); printf '%-58s alone: %5.1f pictures in a second\n' "$name" "$(echo "(${b:-0}-${a:-0})/15" | bc -l)"; stop; sleep 1; }

same() { systemd-run --user --quiet --collect --slice=session.slice --unit="desktop$RANDOM" $EXPORT; }          # started by an app of the desktop, as most do
ours() { systemd-run --user --quiet --collect --slice=session.slice --unit="desktop$RANDOM" /usr/local/bin/dynos-render --background $EXPORT; }
light() { systemd-run --user --quiet --collect --slice=render.slice --unit="desktop$RANDOM" nice -n 19 $EXPORT; }

echo "== $(uname -r), $(nproc) threads, $(systemctl --version | head -1)"
for _ in 1 2 3; do alone "ordinary export" same; alone "behind (dynos-render)" ours; alone "render.slice with nice 19" light; done
rounds() { for _ in 1 2; do try "ordinary export" same; try "behind (dynos-render)" ours; try "render.slice with nice 19" light; done; }
desk; try "nothing else"; rounds
undesk; sudo mkdir -p /etc/systemd/system/session-.scope.d; sudo cp "$root/profile/airootfs/etc/systemd/system/session-.scope.d/10-dynos.conf" /etc/systemd/system/session-.scope.d/; sudo systemctl daemon-reload; desk
weight=$(systemctl show 'session-try*.scope' -p CPUWeight --value | head -1); echo "== with more weight for the scope of the session: $weight"
rounds
undesk

# An export of its own, as a person or an app starts it: does it find its place by itself?
ffmpeg -v error -y -i play.mp4 -t 10 -c copy film.mp4; rm -f export.mp4 report.json
systemd-run --user --quiet --collect --slice=session.slice --unit="desktop$RANDOM" /usr/local/bin/dynos-render --encode --report "$t/report.json" "$t/film.mp4" "$t/export.mp4"; where=""
for _ in {1..40}; do p=$(pgrep -nx ffmpeg) && where=$(cat "/proc/$p/cgroup" 2>/dev/null; chrt -p "$p" 2>/dev/null) && [[ $where == *render.slice* ]] && break; sleep 0.2; done
for _ in {1..120}; do [[ -s report.json ]] && break; sleep 1; done
python3 -c 'import json; r = json.load(open("report.json")); print(r["way"], r["all"], "s", r["times"], r["proof"]); raise SystemExit(r["proof"]["vmaf"] < r["proof"]["target"])'; good=$?
[[ $weight == 1000 && $where == *render.slice*SCHED_IDLE* && -s export.mp4 && $good == 0 ]] && echo "OK     an export stands behind the desktop" || { echo "FAILED an export stands behind the desktop: ${where//$'\n'/ }, weight $weight, the proof $good"; exit 1; }
