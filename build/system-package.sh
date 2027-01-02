#!/usr/bin/env bash
# Takes what is dynOS's own out of the overlay of the image and makes the package dynos-system of it, so that updates can bring it.
# Usage: build/system-package.sh AIROOTFS DYNOSHELL FOLDER    as root on Arch; AIROOTFS is a copy of profile/airootfs and gets smaller
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd); r=$(realpath "$1"); shell=$(realpath "$2"); to=$(realpath "$3")
bash "$root/build/desktop-parts.sh" "$shell" "$r/usr/share/dynos"
# The half of the island that is for those who work on it stays out: its tests, its papers, and the scripts that make what is already there.
( cd "$r/usr/share/dynos/dynoshell" && rm -rf .gitattributes .github .gitignore CHANGELOG.md CONTRIBUTING.md README.md SECURITY.md docs tests scripts/{icon-map.json,icon-styles,icons-own} \
    scripts/{american,gen-keysym-names,import-icons,make-cities,make-sounds,make-tones,pack-icon-styles,settings-keys,validate-static}.py scripts/{build-shaders,package,run-tests}.sh )
python3 "$root/build/make-labels.py" "$r"
python3 "$root/build/make-extension.py" "$r"

id builder >/dev/null 2>&1 || useradd -m builder
b=$(mktemp -d /home/builder/system.XXXX); cp "$root"/packages/system/* "$b/"; mkdir -p "$b/tree/etc"
# Not in it: what only the live system has (dynos/finalize removes it, and an update would bring it back), what belongs to a package of
# Arch, and what is this computer's own: people, language, mirrors, and which services start.
mkdir -p "$r/keep"; mv "$r/usr/share/applications/org.dynos.Installer.desktop" "$r/keep/"
mv "$r/usr" "$b/tree/usr"; mkdir -p "$r/usr/share/applications"; mv "$r/keep/org.dynos.Installer.desktop" "$r/usr/share/applications/"; rmdir "$r/keep"
own=(NetworkManager/conf.d/10-dynos-iwd.conf UPower/UPower.conf.d/50-dynos.conf chromium-flags.conf geoclue/conf.d/10-dynos-iwd.conf binfmt.d/wine.conf firefox/policies/policies.json fonts/conf.d/50-dynos.conf mkinitcpio.conf.d/dynos-splash.conf
     mkinitcpio.conf.d/dynos-early.conf sddm.conf.d/10-dynos.conf systemd/sleep.conf.d/dynos.conf systemd/user.conf.d/dynos-memory.conf systemd/zram-generator.conf.d/dynos.conf t2-fancontrol/config.txt
     xdg/kdenliverc xdg/kwalletrc xdg/mimeapps.list xdg/xdg-terminals.list)
for f in "${own[@]}" $(cd "$r/etc" && find systemd/user systemd/system -type f | grep -vE '^systemd/system/(dynos-live|pacman-init|systemd-firstboot|systemd-homed-firstboot)\.service$'); do
    mkdir -p "$b/tree/etc/$(dirname "$f")"; mv "$r/etc/$f" "$b/tree/etc/$f"
done
# archiso forgets who may be run, so the list in profiledef.sh says it; here too.
find "$b/tree" -type d -exec chmod 755 {} +; find "$b/tree" -type f -exec chmod 644 {} +
declare -A file_permissions; . "$root/profile/profiledef.sh"
for f in "${!file_permissions[@]}"; do [[ $f == /usr/* ]] || continue; chmod -R "${file_permissions[$f]##*:}" "$b/tree$f"; done
chown -R builder: "$b"
( cd "$b" && sudo -u builder env DYNOS_VERSION="${DYNOS_VERSION:-$(date -u +1.0.%Y%m%d.%H%M)}" PKGEXT=.pkg.tar.zst makepkg --noconfirm -d )
bsdtar -tf "$b"/dynos-system-*.pkg.tar.zst | grep -vE '^\.' | grep -v '/$' | wc -l | sed 's/$/ files in dynos-system/'
cp "$b"/dynos-system-*.pkg.tar.zst "$to/"
