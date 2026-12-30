#!/usr/bin/env bash
# The same question as run.sh for apps from the snap store, on an Ubuntu with snapd: dynOS has no snapd, but someone may add it.
# Changes the fonts of this computer: for a runner of GitHub, as its user.   usage: snap.sh FOLDER
set -uo pipefail
out=$1; here=$(cd -- "$(dirname -- "$0")" && pwd); root=$(cd -- "$here/../.." && pwd); mkdir -p "$out"; export snaps=${snaps:-firefox chromium gnome-text-editor code} LANG=C.UTF-8
sudo apt-get update -q > /dev/null; sudo apt-get install -yq sway grim wtype xwayland python3-fonttools python3-brotli python3-pil tesseract-ocr fonts-noto-core fonts-liberation fonts-inter fonts-dejavu-core fontconfig xdg-desktop-portal-gtk > "$out/apt.log" 2>&1 || tail "$out/apt.log"
for app in $snaps; do sudo snap install "$app" $([[ $app == code ]] && echo --classic) || echo "no $app"; done; snap list | tee "$out/snaps.txt"
python3 - "$here/own.woff2" <<'P'
import glob, sys
from fontTools import subset
o = subset.Options(); o.flavor = "woff2"; o.layout_features = ["*"]; f = subset.load_font(glob.glob("/usr/share/fonts/**/NotoSerif-Regular.ttf", recursive=True)[0], o); s = subset.Subsetter(o); s.populate(unicodes=range(32, 127)); s.subset(f); subset.save_font(f, sys.argv[1], o)
P
sudo loginctl enable-linger "$USER"; export XDG_RUNTIME_DIR=/run/user/$UID DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/$UID/bus; sleep 2
look() { local app; for app in "${snaps/ code/}" code; do snaps=$app timeout 900 bash "$here/look.sh" "$1" snaps; done; }   # Electron alone, as in run.sh
look "$out/before"
sudo mkdir -p /usr/share/dynos; sudo cp -r "$root/profile/airootfs/usr/share/dynos/." /usr/share/dynos/; sudo cp -r "$root/profile/airootfs/usr/local/lib/dynos" /usr/local/lib/; sudo cp -r "$root/profile/airootfs/etc/fonts/." /etc/fonts/; sudo chmod 755 /usr/local/lib/dynos/*
for app in firefox thunderbird; do sudo mkdir -p /usr/lib/$app; sudo cp -r "$root/profile/airootfs/usr/lib/$app/." /usr/lib/$app/; done; sudo python3 "$root/build/make-extension.py" /
sudo /usr/local/lib/dynos/label-keys; /usr/local/lib/dynos/label-keys; find /etc/firefox -type f | head; ls ~/snap/chromium/common/chromium/Ext*; snap connections firefox | grep etc
sudo /usr/local/lib/dynos/sign-keys --all; sudo fc-cache -r
look "$out/after"
python3 "$here/read.py" "$out/before" "$out/after"
