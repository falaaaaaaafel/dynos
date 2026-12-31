#!/usr/bin/env bash
# Measures finished packages of packages/crafts against the projects' own packages of the same versions, in turns on the same
# machine and limited to four threads. Must run as root on Arch Linux with the network; about half an hour per app.
# Usage: tests/crafts/bench.sh BUILT RESULTS APP...      BUILT is the folder that packages/crafts/build.sh filled
# RESULTS/APP/bench.md is the table, bench.json every single measurement.
set -Eeuo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd); built=$(realpath "$1"); mkdir -p "$2"; results=$(realpath "$2"); shift 2
trap 'chmod -R a+rwX "$results"' EXIT
pacman -S --noconfirm --needed sway grim wtype dbus systemd mesa vulkan-swrast imagemagick ffmpeg ttf-liberation inter-font python python-docx python-openpyxl
# Its right to a higher priority is one that a container cannot give, and with it the program would not start at all.
setcap -r /usr/bin/sway 2>/dev/null || true
id tester >/dev/null 2>&1 || useradd -m tester
failed=()
for app in "$@"; do
    # shellcheck source=/dev/null disable=SC2154
    read -r own version sum < <(source "$here/../../packages/crafts/apps/$app.conf"; echo "$app $version $release")
    old=/opt/before/$own; mkdir -p "$old"
    curl -fsSL --retry 3 -o "$old/theirs.pkg.tar.zst" "https://github.com/storytold/$own/releases/download/v$version/$own-$version-linux-x86_64.pkg.tar.zst"
    echo "$sum  $old/theirs.pkg.tar.zst" | sha256sum -c -
    # Beside the system, not installed: its programs have the names of ours.
    bsdtar -xf "$old/theirs.pkg.tar.zst" -C "$old"
    pacman -U --noconfirm "$built"/dynos-crafts-"$app"-*.pkg.tar.zst
    new=/opt/after/$own; mkdir -p "$new"; install -m755 "$built/cli/$own-cli" -t "$new/"; ln -sf "/usr/bin/$own" "$new/$own"
    to=$results/$app; mkdir -p "$to"; chown -R tester: "$to"
    sudo -u tester env RAYON_NUM_THREADS=4 taskset -c 0-3 dbus-run-session -- python -B "$here/bench.py" "$app" "$old/usr/bin" "$new" "$to" 2>&1 | tee "$to/bench.log" || failed+=("$app")
done
if (( ${#failed[@]} )); then printf 'FAILED  %s\n' "${failed[@]}"; exit 1; fi
