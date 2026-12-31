#!/usr/bin/env bash
# Makes the repository that an installed dynOS gets its own parts from: dynOS's packages, and the libraries its compositor was built
# with, so that both always fit each other. Usage: build/updates-repo.sh FOLDER    as root on Arch; PREBUILT as for build-packages.sh
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd); mkdir -p "$1"; to=$(realpath "$1")
pacman -Syu --noconfirm --needed base-devel git python openssl
bash "$root/build/build-packages.sh" "$to"
work=$(mktemp -d); git clone -q --depth 1 -b "$(sed -n 's/^DYNOSHELL=//p' "$root/build/build-iso.sh")" https://github.com/falaaaaaaafel/dynoshell "$work/dynoshell"
cp -r "$root/profile/airootfs" "$work/airootfs"; bash "$root/build/system-package.sh" "$work/airootfs" "$work/dynoshell" "$to"
chmod 755 "$work"; mkdir "$work/got"; chmod 777 "$work/got"
pacman -Swdd --noconfirm --cachedir "$work/got" aquamarine hyprcursor hyprgraphics hyprland-guiutils hyprlang hyprtoolkit hyprutils hyprwire
cp "$work"/got/*.pkg.tar.zst "$to/"
bad=$(cd "$to" && ls | grep -vE '^[A-Za-z0-9._+-]+$' || true); [[ -z $bad ]] || { echo "GitHub would change these names: $bad" >&2; exit 1; }
repo-add -q "$to/dynos.db.tar.gz" "$to"/*.pkg.tar.zst
# A release has no links between its files.
for x in db files; do rm -f "$to/dynos.$x"; mv "$to/dynos.$x.tar.gz" "$to/dynos.$x"; done; ls -lh "$to"
