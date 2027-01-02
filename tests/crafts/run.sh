#!/usr/bin/env bash
# Installs finished packages of packages/crafts and works with them: files that are opened, changed, saved and judged by other
# programs, and the window on a desktop without a screen. Must run as root on Arch Linux; needs no build.
# Usage: tests/crafts/run.sh BUILT RESULTS APP...      BUILT is the folder that packages/crafts/build.sh filled
set -Eeuo pipefail
here=$(cd -- "$(dirname -- "$0")" && pwd); built=$(realpath "$1"); mkdir -p "$2"; results=$(realpath "$2"); shift 2
trap 'chmod -R a+rwX "$results"' EXIT
tools=(sway swaybg grim wtype dbus systemd desktop-file-utils mesa vulkan-swrast imagemagick libwebp librsvg poppler ghostscript ffmpeg ttf-liberation noto-fonts noto-fonts-emoji inter-font python)
declare -A sample=([theorem]=letter-saved.docx [tensor]=book-saved.xlsx [parallax]=talk.pptx [chroma]=saved.psd [momentum]=cut.fcproj [vector]=drawing.svg [kinetic]=motion.ecproj)
for app in "$@"; do
    if [[ $app == theorem || $app == tensor || $app == parallax ]]; then tools+=(libreoffice-fresh python-docx python-openpyxl); break; fi
done
pacman -S --noconfirm --needed "${tools[@]}"
# Its right to a higher priority is one that a container cannot give, and with it the program would not start at all.
setcap -r /usr/bin/sway 2>/dev/null || true
id tester >/dev/null 2>&1 || useradd -m tester
install -m755 "$built"/cli/*-cli -t /usr/local/bin/
# dynOS's program for exports, where the repository has it: the apps then start their encoder with it.
parts=$here/../../profile/airootfs/usr/local
if [[ -f $parts/bin/dynos-render ]]; then
    install -Dm755 "$parts/bin/dynos-render" /usr/local/bin/dynos-render
    mkdir -p /usr/local/lib/dynos; cp -r "$parts/lib/dynos/render" /usr/local/lib/dynos/
    sudo -u tester dynos-render --background true && echo "exports: started by dynos-render"
fi
failed=()
for app in "$@"; do
    pacman -U --noconfirm "$built"/dynos-crafts-"$app"-*.pkg.tar.zst
    to=$results/$app; mkdir -p "$to"; chown -R tester: "$to"
    LC_ALL=C pacman -Qi "dynos-crafts-$app" | grep -E '^(Name|Version|Installed Size)' | tee "$to/package.txt"
    desktop-file-validate /usr/share/applications/org.dynos-crafts.*.desktop
    echo "== $app: files"
    sudo -u tester python -B "$here/roundtrip.py" "$app" "$to/files" 2>&1 | tee "$to/files.log" || failed+=("$app files")
    file=$to/files/${sample[$app]}; [[ -f $file ]] || file=
    if [[ -n $file ]]; then
        echo "== $app: work in the window"
        sudo -u tester env WGPU_BACKEND=vulkan dbus-run-session -- python -B "$here/work_test.py" "$app" "$to/work" "$file" 2>&1 | tee "$to/work.log" || failed+=("$app work in the window")
    fi
    # Both ways of drawing: a machine whose Vulkan driver hangs can be told to use OpenGL.
    for backend in vulkan gl; do
        echo "== $app: window with $backend"
        sudo -u tester env WGPU_BACKEND=$backend dbus-run-session -- python -B "$here/window_test.py" "$app" "$to/$backend" ${file:+"$file"} 2>&1 | tee "$to/$backend.log" || failed+=("$app window $backend")
    done
done
if (( ${#failed[@]} )); then printf 'FAILED  %s\n' "${failed[@]}"; exit 1; fi
echo "OK      all of it"
