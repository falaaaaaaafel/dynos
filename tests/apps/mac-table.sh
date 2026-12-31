#!/usr/bin/env bash
# Which Mac apps open, and what stops the others? In a container with a bare screen (sway, without a graphics card), so that an answer
# takes minutes; tests/apps/mac.sh then opens them in the desktop, from their files. Every app gets a picture and a log of its own;
# table.md says for each: opened or not, after how many seconds, and why not. "Opened" is a window that the screen itself reports,
# still there after twelve seconds, with a picture that has more in it than one colour. The test fails when no app did that, and
# when the screen is gone.
# Usage (root, Arch, privileged container): tests/apps/mac-table.sh [NAME...]   (names from mac-apps.txt; all without them)
set -uo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd); root=$(realpath "$here/../.."); out=${RESULTS:-$PWD/test-results}; mkdir -p "$out"; chmod 1777 "$out"; trap 'chmod -R a+rX "$out"' EXIT
pacman -S --noconfirm --needed sway grim jq gdb imagemagick llvm python python-gobject 7zip fuse2 glu ocl-icd libxkbfile giflib mesa vulkan-swrast xorg-xwayland xorg-xrdb \
    libpulse libpipewire ffmpeg librsvg dbus noto-fonts inter-font util-linux binutils >"$out/pacman.log" 2>&1 || tail -5 "$out/pacman.log"
cp -r "$root/profile/airootfs/usr/local/." /usr/local/; mkdir -p /usr/share/dynos; cp "$root"/profile/airootfs/usr/share/dynos/*.json /usr/share/dynos/
sysctl -qw kernel.core_pattern=/tmp/cores/core.%p.%e 2>/dev/null; sysctl -qw vm.mmap_min_addr=4096 2>/dev/null; mkdir -p /tmp/cores; chmod 1777 /tmp/cores
id mac >/dev/null 2>&1 || useradd -m -G video,render mac; H=/home/mac; X=/run/user/$(id -u mac); mkdir -p "$X"; chown mac: "$X"; chmod 700 "$X"
as() { runuser -u mac -- env HOME=$H USER=mac LANG=en_US.UTF-8 XDG_RUNTIME_DIR="$X" XDG_CURRENT_DESKTOP=sway XDG_SESSION_TYPE=wayland DBUS_SESSION_BUS_ADDRESS="unix:path=$X/bus" LIBGL_ALWAYS_SOFTWARE=1 WAYLAND_DISPLAY=wayland-1 DISPLAY="${DISPLAY_:-}" SWAYSOCK="$X/sway.sock" "$@"; }
printf 'output HEADLESS-1 mode 1920x1200 scale 1\ndefault_border none\nfor_window [app_id=".*"] floating enable\nfor_window [class=".*"] floating enable\nxwayland enable\nexec sh -c "echo $DISPLAY > %s/display"\n' "$X" > /tmp/sway.conf
as dbus-daemon --session --fork --address="unix:path=$X/bus"
screen() {  # a new one
    rm -f "$X"/wayland-1* "$X/display" "$X/sway.sock"
    as env -u WAYLAND_DISPLAY WLR_BACKENDS=headless WLR_LIBINPUT_NO_DEVICES=1 WLR_RENDERER=pixman sway -c /tmp/sway.conf >> "$out/sway.log" 2>&1 &
    for _ in {1..50}; do [[ -S $X/wayland-1 && -s $X/display ]] && break; sleep 0.2; done; DISPLAY_=$(cat "$X/display"); sleep 1
}
# Does it answer, and can a picture be taken of it? Without that, nothing about an app would be true.
alive() { local w; rm -f "$out/alive.png"; w=$(windows) && [[ $w == '['* ]] && as grim "$out/alive.png" && [[ -s $out/alive.png ]]; }
opened=0; lost=0; screen
windows() { as swaymsg -t get_tree | jq -c '[.. | objects | select(.pid? and (.type == "con" or .type == "floating_con")) | {app: (.app_id // .window_properties.class // "?"), name, w: .rect.width, h: .rect.height}]'; }
now() { date +%s.%N; }; since() { awk -v a="$1" -v b="$(now)" 'BEGIN { printf "%.1f", b - a }'; }

M=$H/.local/share/dynos/mac
pacman -S --noconfirm --needed clang lld >/dev/null 2>&1; bash "$here/../../packages/mac/build.sh" /usr/share/dynos/mac && ls /usr/share/dynos/mac
D() { as env DARLING_ROOTLESS=1 DPREFIX="$M/prefix" LD_LIBRARY_PATH="$M/libraries" timeout -k 5 "${T:-60}" "$M/darling/bin/darling" "$@" < /dev/null; }
at=$(now); as python3 - "$out/setup.log" <<'P' || { echo "Darling could not be set up"; tail -30 "$H/.local/state/dynos/mac.log"; exit 1; }
import sys
sys.path.insert(0, "/usr/local/lib/dynos/elsewhere")
import desk, mac
desk.SAY_YES = True
mac.set_up(lambda part=None, words=None: None)
P
echo "Darling: fetched and set up in $(since "$at") s"; T=60 D shell sw_vers 2>&1 | tail -3
printf '| App | Engine | Opened | Seconds | Cause |\n|---|---|---|---|---|\n' > "$out/table.md"

more() { runuser -u mac -- env HOME=$H python3 -c 'import sys; sys.path.insert(0, "/usr/local/lib/dynos/elsewhere"); import mac; from pathlib import Path; print(*mac.more_for(mac.Bundle(Path(sys.argv[1]))))' "$1" 2>/dev/null; }   # as dynos-app starts it

try() {  # engine, name, app: starts it, waits for a window, and finds out why there is none
    local engine=$1 name=$2 app=$3 log=$out/$1-$2.log pic=$out/$1-$2.png at secs=never w pid code= pids cause=; rm -f /tmp/cores/* /tmp/code; at=$(now)
    alive || { echo "the screen was gone before $name" | tee -a "$out/sway.log"; pkill -u mac sway; sleep 1; screen; alive || { echo "| $name | $engine | no | - | no screen to open it on |" | tee -a "$out/table.md"; lost=$((lost+1)); return; }; }; at=$(now)
    for _ in {1..20}; do [[ $(windows) == '[]' ]] && break; sleep 0.3; done; [[ $(windows) == '[]' ]] || { echo "| $name | $engine | no | - | a window of the app before was still there: $(windows | tr '|' ' ') |" | tee -a "$out/table.md"; pkill -u mac sway; sleep 1; screen; return; }; at=$(now)
    local program; program=$app/Contents/MacOS/$(python3 -I -c 'import plistlib, sys; print(plistlib.load(open(sys.argv[1] + "/Contents/Info.plist", "rb")).get("CFBundleExecutable", ""))' "$app" 2>/dev/null); [[ -f $program || $app == /Applications/* ]] || program=$(ls -d "$app"/Contents/MacOS/* | head -1)
    [[ $app != /Applications/* ]] || program=$app/Contents/MacOS/$(basename "$app" .app)   # one of Darling's own, in its place
    if [[ $engine == darling ]]; then (ulimit -c unlimited; T=100 D exec $(more "$app") "$program" > "$log" 2>&1; echo $? > /tmp/code) & else (as env APPIMAGE_EXTRACT_AND_RUN=1 timeout 100 /tmp/scion "$app" > "$log" 2>&1; echo $? > /tmp/code) & fi
    for _ in {1..350}; do w=$(windows); [[ $w == '[{'* ]] && { secs=$(since "$at"); break; }; [[ -f /tmp/code ]] && break; sleep 0.2; done
    if [[ $secs != never ]]; then
        sleep 12; as grim "$pic"; w=$(windows)
        [[ $w == '[{'* ]] || { secs="$secs, then gone"; [[ -f /tmp/code ]] || sleep 5; }
    fi
    echo "windows: $w" >> "$log"
    if [[ $secs == never || $secs == *gone ]]; then
        as grim "$pic"
        if [[ -f /tmp/code ]]; then echo "ended with $(cat /tmp/code)" >> "$log"
        else echo "it still runs, and stands here:" >> "$log"; for pid in $(pgrep -u mac -f "$(basename "$program")" | head -6); do grep -qz "$(basename "$program")" "/proc/$pid/cmdline" && [[ $(readlink "/proc/$pid/exe") == *mldr* ]] && timeout 90 gdb -q -batch -p "$pid" -x "$here/mac-stack.py" >> "$log" 2>&1; done; fi
        for c in /tmp/cores/core.*; do [[ -f $c ]] && { echo "crash: $(basename "$c")" >> "$log"; timeout 90 gdb -q -batch -c "$c" -x "$here/mac-stack.py" >> "$log" 2>&1; break; }; done
    fi
    if grep -q 'Library not loaded: ' "$log"; then w_=$(sed -n 's/.*Library not loaded: //p' "$log" | head -1); echo "what it wants of $w_:" >> "$log"; llvm-nm -m -u --arch=x86_64 "$program" 2>/dev/null | grep "(from $(basename "$w_" .dylib))" >> "$log"; fi
    cause=$(python3 -I "$here/mac-cause.py" "$log"); [[ $secs == never || $secs == *gone ]] && ok=no || ok=yes
    if [[ $ok == yes ]]; then colours=$(magick "$pic" -unique-colors -format %w info: 2>/dev/null); [[ -s $pic ]] || { ok=no; cause="a window, but no picture of it could be taken"; }; [[ $ok == no ]] || (( ${colours:-0} > 8 )) || { ok=no; cause="a window without anything in it (${colours:-0} colours)"; }; fi
    alive || { ok=no; cause="the screen of this test is gone, so nothing is known"; lost=$((lost+1)); }
    [[ $ok == no ]] || opened=$((opened+1))
    [[ $ok == yes ]] && cause=$(jq -r '[.[] | "\(.name // .app) \(.w)×\(.h)"] | unique | join(", ")' <<< "$w")
    echo "| $name | $engine | $ok | $secs | ${cause//|/ } |" | tee -a "$out/table.md"
    [[ -z $name || $program != */Contents/MacOS/?* ]] || pkill -u mac -f "$program"; [[ $engine == scion ]] && { pkill -9 -u mac -f '/tmp/scion|appimage_extracted'; pkill -9 -u mac scion; }; T=20 D shutdown >/dev/null 2>&1; pkill -9 -u mac -f 'mldr|darlingserver'; sleep 1; tail -c 300000 "$M/prefix/private/var/log/dserver.log" > "$out/$engine-$name.dserver.log" 2>/dev/null; wait $! 2>/dev/null
}
unpack() {  # file, folder: the app in it, or nothing
    mkdir -p "$2"; case $1 in *.dmg) 7z x -y -bd -o"$2" "$1" >/dev/null 2>&1;; *.zip) bsdtar -xf "$1" -C "$2";; *) tar -xf "$1" -C "$2";; esac
    find "$2" -maxdepth 4 -name '*.app' -not -path '*.app/*' | grep -v __MACOSX | head -1
}
D shell true >/dev/null 2>&1; own=0
while read -r name sum address <&3; do
    [[ -n $name && $name != \#* ]] || continue; (( $# )) && [[ " $* " != *" $name "* ]] && continue
    file=/tmp/files/$name.${address##*.}; mkdir -p /tmp/files; curl -fsSL --retry 4 --retry-all-errors -m 900 -o "$file" "$address" || { echo "| $name | - | not fetched | | |" | tee -a "$out/table.md"; continue; }
    is=$(sha256sum "$file" | cut -d' ' -f1); [[ $sum == - ]] && echo "$name is $is" || [[ $sum == "$is" ]] || { echo "| $name | - | not what it was | | |" | tee -a "$out/table.md"; continue; }
    app=$(unpack "$file" "$H/apps/$name"); [[ $app ]] || { echo "| $name | - | no app in it | | |" | tee -a "$out/table.md"; continue; }
    chmod -R u+rwX "$app"; chmod +x "$app"/Contents/MacOS/* 2>/dev/null; chown -R mac: "$H/apps"
    try darling "$name" "$app"; LAST+=("$name=$app"); rm -f "$file"
done 3< "$here/mac-apps.txt"
if [[ ${SCION:-} ]]; then
    curl -fsSL --retry 4 -m 900 -o /tmp/scion https://github.com/inigo99/scion/releases/download/v0.6.3/scion-0.6.3-x86_64.AppImage && echo "e41ab61e341a04b36f65c502264e0f2390a935d4a043b689e5095b8f33f8fa01  /tmp/scion" | sha256sum -c --quiet && chmod 755 /tmp/scion && for e in "${LAST[@]}"; do try scion "${e%%=*}" "${e#*=}"; done
fi
cat "$out/table.md"; echo "$((opened - own)) apps opened, with a picture; the screen was lost $lost times"
(( lost == 0 && opened > own ))
