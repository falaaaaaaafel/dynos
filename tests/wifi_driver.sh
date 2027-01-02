#!/usr/bin/env bash
# Builds our driver of Wi-Fi and Bluetooth as it is built on a computer, and looks which one the kernel would take.
# Usage: tests/wifi_driver.sh [FOLDER FOR THE PACKAGES]      (the choice between the two: tests/wifi_driver_test.sh)
# In a container of Arch Linux as root it installs it. Otherwise it only reads this computer: everything goes into a folder that
# is thrown away, and base-devel, git and linux-headers have to be there. No radio is touched either way.
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd); bad=0; at=$(mktemp -d "${TMPDIR:-/var/tmp}/wifi-driver.XXXX"); trap 'rm -rf "$at"' EXIT
ok() { if "${@:2}"; then echo "OK     $1"; else echo "FAILED $1"; bad=1; fi; }
out=$(realpath "${1:-$at/packages}"); mkdir -p "$out"
if [[ $EUID == 0 ]]; then
    base=; mods=/usr/lib/modules; choice=/etc/depmod.d/dynos-wifi.conf
    pacman -Syu --noconfirm --needed base-devel git linux linux-headers sudo >/dev/null
    bash "$root/build/build-packages.sh" "$out" wifi-awdl
    pacman -U --noconfirm "$out"/dynos-wifi-awdl-*.pkg.tar.zst
    tree=$(echo $mods/*/); tree=${tree%/}; k=${tree##*/}
    order() { [[ $1 == ours ]] && { mkdir -p /etc/depmod.d; : > $choice; } || rm -f $choice; depmod -a "$k"; }
    ok "no file of the kernel is missing or changed" pacman -Qkq linux
else
    base=$at/root; k=$(uname -r); mods=$base$(pkg-config --variable=module_directory kmod 2>/dev/null || echo /lib/modules); tree=$mods/$k
    for d in wifi-awdl; do
        rm -f "$out"/{,dynos-}$d-*.pkg.tar.zst; cp -r "$root/packages/$d" "$at/$d"; ( cd "$at/$d" && PKGDEST=$out makepkg -d --noconfirm )
    done
    mkdir -p "$tree" "$at/none"; for p in "$out"/dynos-wifi-awdl-*.pkg.tar.zst; do bsdtar -xf "$p" -C "$base"; done
    ln -s "/usr/lib/modules/$k/build" "$tree/build"
    for f in /usr/lib/modules/"$k"/*; do [[ ${f##*/} == @(updates|build) ]] || cp -rs "$f" "$tree/"; done     # links in folders of our own
    "$base/usr/lib/dynos/wifi-awdl/build-drivers" "$mods"
    order() { local from=$at/none; [[ $1 == ours ]] || from=$base/usr/lib/depmod.d; rm -f "$tree"/modules.{dep,alias,symbols,softdep,weakdep,devname}*; depmod -b "$base" -C "$from" -a "$k"; }
    order stock
fi
ours=$tree/updates/dynos; parts=$base/usr/lib/dynos/wifi-awdl
of() { modinfo -b "${base:-/}" -k "$k" -n "$1" | sed "s,^.*/$k/,,"; }           # the file that is taken for a module
from() { [[ $(of "$2") == "$1"/* ]]; }
six="brcmfmac brcmfmac_wcc brcmfmac_cyw brcmfmac_bca btbcm hci_bcm4377"
for m in $six; do
    ok "$m is built for $k" test -e "$ours/${m/mac_/mac-}.ko.zst"
    ok "the kernel's own $m is where it was, and comes first" from kernel "$m"; echo "       $(of "$m")"
done
order ours
for m in $six; do ok "turned around, $m is ours" from updates/dynos "$m"; done
wrong=$(depmod ${base:+-b "$base" -C "$at/none"} -n -e -E "$tree/build/Module.symvers" "$k" 2>&1 >/dev/null | grep -E 'brcm|btbcm|bcm4377' || true); echo "$wrong"
ok "every symbol that they need is there" test -z "$wrong"
order stock
for m in $six; do ok "and off again $m is the kernel's own" from kernel "$m"; done
# Other kernels: one of another series, one without headers, one that is gone, one where the build fails
others=$at/others; mkdir -p "$others"/{8.0.1-x,7.3.12-bare}/kernel "$others/7.3.10-gone/updates/dynos" "$others/7.3.13-broken/"{kernel,build}
echo 'modules: ; @echo "x.c:1: error: broken" >&2; exit 1' > "$others/7.3.13-broken/build/Makefile"
said=$("$parts/build-drivers" "$others" 2>/dev/null); echo "$said"
ok "another kernel goes on without it" test "$(grep -c 'no AirDrop' <<< "$said")" = 3
half=$(cd "$others" && find . -mindepth 1 -name '*.ko*' -o -name '*.part'); [[ -z $half ]] || ls -lR "$others"
ok "and gets nothing half made${half:+: $half}" test -z "$half"
ok "the folder of a kernel that is gone goes too" test ! -e "$others/7.3.10-gone"
# A kernel that only writes down how it was asked
asks=$at/asks/7.3.14-debug; mkdir -p "$asks/"{kernel,build}; echo CONFIG_BRCMDBG=y > "$asks/build/.config"
echo 'modules: ; @echo "$(notdir $(M)) $(KCFLAGS)" >> said' > "$asks/build/Makefile"; "$parts/build-drivers" "$at/asks" >/dev/null 2>&1
ok "DEBUG is for the Wi-Fi driver alone, Bluetooth does not fill the log" test "$(<"$asks/build/said")" = $'brcmfmac -DDEBUG\nbluetooth '
# What this repository says must be for every phone: no address of a device in it
ok "no device is written down" bash -c '! grep -rnE "([0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}" "$@"' - "$root"/packages/wifi-awdl
exit $bad
