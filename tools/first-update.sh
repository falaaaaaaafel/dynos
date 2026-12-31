#!/usr/bin/env bash
# Once, on a dynOS from an image that did not know yet where its updates come from (test-14 and older). From then on the Update
# button in Settings brings everything. A copy of the system is made first: `dynos-update back` takes all of this back.
set -Eeuo pipefail
[[ $EUID -eq 0 ]] || exec sudo bash "$0" "$@"
from=https://github.com/falaaaaaaafel/dynos/releases/download/updates; conf=/etc/pacman.conf; U=/usr/local/lib/dynos/update
say() { printf '\n==> %s\n' "$*"; }
stop() { echo; echo "STOPPED: $*" >&2; exit 1; }
trap 'stop "line $LINENO did not work. Nothing is lost: dynos-update back brings the system of before."' ERR
[[ $(findmnt -n -o OPTIONS /) =~ subvol=/?@(,|$) ]] || stop "this is for the installed dynOS, not for the one you only try."
curl -fsSL --max-time 30 -o /dev/null "$from/dynos.db" || stop "the updates cannot be reached. Connect to Wi-Fi first."

say "1/4 Where updates come from"
if ! grep -q '^\[dynos\]' "$conf"; then
    awk -v s="[dynos]\nSigLevel = Optional TrustAll\nServer = $from\n" '/^IgnorePkg/ { next } /^\[core\]/ { print s } { print }' "$conf" > "$conf.new"
    grep -q '^\[dynos\]' "$conf.new" && cp -n "$conf" "$conf.before" && mv "$conf.new" "$conf"
fi

say "2/4 A copy of the system, then all updates (the longest part)"
"$U" install
state() { "$U" status --json | tail -1 | python3 -c 'import json, sys; s = json.load(sys.stdin); print(s.get(sys.argv[1]) or "")' "$1"; }
[[ -z $(state problem) && $(state last) != back ]] || stop "$(state problem)"

say "3/4 The parts of dynOS that came as single files until now"
mapfile -t old < <(for p in system-config-printer cups-pk-helper foomatic-db foomatic-db-engine; do pacman -Qq "$p" 2>/dev/null; done)
(( ${#old[@]} == 0 )) || pacman -Rdd --noconfirm "${old[@]}"          # dynos-printing does their work
pacman -S --noconfirm --needed --overwrite '*' dynos-system dynos-printing dynos-windows bubblewrap fakeroot gst-plugin-va hplip kimageformats \
    libavif libheif libjxl libva-utils poppler-data sane usb_modeswitch
# Settings that were there as single files are the ones of the old image. They become those of the package.
pacman -Qlq dynos-system | grep '^/etc/.*[^/]$' | while read -r f; do [[ ! -f $f.pacnew ]] || { cp "$f" "$f.before"; mv "$f.pacnew" "$f"; }; done
systemctl daemon-reload
for u in cups.path dynos-printer-finder.service dynos-printer-gone.service dynos-printer-network.path; do systemctl enable "$u"; done
systemctl --global enable dynos-printer-notes.path
/usr/local/lib/dynos/label-keys >/dev/null 2>&1 || true

say "4/4 Looking whether everything is there"
for p in Hyprland qs; do "$p" --version >/dev/null; done
for p in vault quantum sigma; do QT_QPA_PLATFORM=offscreen "dynos-$p" --check >/dev/null; done
pacman -Q dynos-system
printf '\nDone. Restart now. From then on: Settings, General, Software Update.\n'
