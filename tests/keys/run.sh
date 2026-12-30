#!/usr/bin/env bash
# No app shows the word that dynOS does not have. Opens real apps twice, as they come and with what dynOS does to them,
# and reads both pictures: the first has to have the word (or the picture proves nothing), the second must not.
# In an Arch container without a virtual machine:
#   docker run --rm --privileged --shm-size=2g -v "$PWD:/dynos" -v /mnt/flatpak:/var/lib/flatpak archlinux:latest bash /dynos/tests/keys/run.sh /dynos/keys-results [apps]
set -uo pipefail
out=$1; only=${2:-}; here=$(cd -- "$(dirname -- "$0")" && pwd); root=$(cd -- "$here/../.." && pwd); mkdir -p "$out"; flatpaks=${flatpaks:-}
[[ $only == try ]] && { export try=1; only="code kitty kate firefox chromium"; }
export LANG=en_US.UTF-8
echo 'en_US.UTF-8 UTF-8' >> /etc/locale.gen
only=${only:-thunderbird firefox chromium writer editor files mousepad featherpad kate code obsidian kitty}
apps=(); for app in $only; do case $app in writer) app=libreoffice-fresh;; editor) app=gnome-text-editor;; files) app=nautilus;; *.*|times) continue;; esac; apps+=("$app"); done
# The fonts of dynOS (profile/packages-common.txt, and what the packages in it bring)
pacman -Syu --noconfirm --needed sway grim wtype dbus python python-pillow python-fonttools python-brotli tesseract tesseract-data-eng poppler xorg-xwayland openssl gcc pkgconf qt6-base flatpak which \
    noto-fonts noto-fonts-emoji ttf-liberation inter-font ttf-jetbrains-mono adwaita-fonts cantarell-fonts adwaita-icon-theme gsettings-desktop-schemas \
    qt6-wayland libdbusmenu-gtk3 "${apps[@]}" > "$out/pacman.log" 2>&1 || { tail -20 "$out/pacman.log"; exit 1; }
locale-gen > /dev/null
fc-list : family file | sort > "$out/fonts.txt"
python3 - "$here/own.woff2" <<'P'
import sys
from fontTools import subset
o = subset.Options(); o.flavor = "woff2"; o.layout_features = ["*"]; f = subset.load_font("/usr/share/fonts/noto/NotoSerif-Regular.ttf", o); s = subset.Subsetter(o); s.populate(unicodes=range(32, 127)); s.subset(f); subset.save_font(f, sys.argv[1], o)
P
useradd -m tester; chmod -R a+rwX "$out"; install -d -m 700 -o tester /tmp/run-tester
cp /usr/bin/sway /usr/local/bin/sway    # a copy has no file capabilities, with which a container refuses to start it
if [[ -n $flatpaks ]]; then
    flatpak remote-add --if-not-exists flathub https://dl.flathub.org/repo/flathub.flatpakrepo
    flatpak install -y --noninteractive flathub $flatpaks > "$out/flatpak.log" 2>&1 || tail -20 "$out/flatpak.log"
    flatpak list > "$out/flatpaks.txt"
fi
as_user() { runuser -u tester -- env LANG=en_US.UTF-8 HOME=/home/tester XDG_RUNTIME_DIR=/tmp/run-tester XDG_CURRENT_DESKTOP=Hyprland flatpaks="$flatpaks" try="${try:-}" QT_QPA_PLATFORM=wayland "$@"; }
as_user timeout 1500 dbus-run-session -- bash "$here/look.sh" "$out/before" $only $flatpaks
[[ -n ${try:-} ]] && exit
[[ -f $here/dress.sh ]] && { bash "$here/dress.sh" "$root" 2>&1 | tee "$out/dress.log"; . "$here/session.env"; as_user timeout 1500 dbus-run-session -- bash "$here/look.sh" "$out/after" $only $flatpaks; }
python3 "$here/read.py" "$out/before" "$out/after"
