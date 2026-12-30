#!/usr/bin/env bash
# Does to an Arch container what dynOS does to its apps (build-iso.sh, and the hooks of pacman after it).   usage: dress.sh PROJECT
set -uo pipefail
root=$1; new=$root/profile/airootfs
cp -r "$new/usr/share/dynos/." /usr/share/dynos/ 2>/dev/null || { mkdir -p /usr/share/dynos; cp -r "$new/usr/share/dynos/." /usr/share/dynos/; }
cp -r "$new/usr/local/." /usr/local/; chmod 755 /usr/local/lib/dynos/*; cp -r "$new/etc/fonts/." /etc/fonts/
for app in firefox thunderbird chromium; do [[ -d /usr/lib/$app && -d $new/usr/lib/$app ]] && cp -r "$new/usr/lib/$app/." "/usr/lib/$app/"; done
python3 "$root/build/make-labels.py" /
time /usr/local/lib/dynos/sign-keys --all
/usr/local/lib/dynos/label-keys
fc-cache -r
