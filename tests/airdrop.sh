#!/usr/bin/env bash
# Builds the driver of Wi-Fi with AirDrop as it is built on a computer, looks which one the kernel would take, builds the service
# with its own tests, and tests dynos-airdrop. Usage: tests/airdrop.sh [FOLDER FOR THE PACKAGES]
# In a container of Arch Linux as root it installs both. Otherwise it only reads this computer: everything goes into a folder that
# is thrown away, and base-devel, git, cargo, linux-headers and python-gobject have to be there. No radio is touched either way.
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd); bad=0; at=$(mktemp -d "${TMPDIR:-/var/tmp}/airdrop.XXXX"); trap 'rm -rf "$at"' EXIT
ok() { if "${@:2}"; then echo "OK     $1"; else echo "FAILED $1"; bad=1; fi; }
out=$(realpath "${1:-$at/packages}"); mkdir -p "$out"
if [[ $EUID == 0 ]]; then
    base=; mods=/usr/lib/modules; choice=/etc/depmod.d/dynos-wifi.conf
    pacman -Syu --noconfirm --needed base-devel git linux linux-headers python-gobject dbus sudo >/dev/null
    bash "$root/build/build-packages.sh" "$out" wifi-awdl t2-drop
    pacman -U --noconfirm "$out"/{dynos-wifi-awdl,t2-drop}-*.pkg.tar.zst
    tree=$(echo $mods/*/); tree=${tree%/}; k=${tree##*/}
    order() { [[ $1 == ours ]] && { mkdir -p /etc/depmod.d; : > $choice; } || rm -f $choice; depmod -a "$k"; }
    ok "no file of the kernel is missing or changed" pacman -Qkq linux
else
    base=$at/root; k=$(uname -r); mods=$base$(pkg-config --variable=module_directory kmod 2>/dev/null || echo /lib/modules); tree=$mods/$k
    for d in wifi-awdl t2-drop; do
        rm -f "$out"/{,dynos-}$d-*.pkg.tar.zst; cp -r "$root/packages/$d" "$at/$d"; ( cd "$at/$d" && PKGDEST=$out makepkg -d --noconfirm )
    done
    mkdir -p "$tree" "$at/none"; for p in "$out"/{dynos-wifi-awdl,t2-drop}-*.pkg.tar.zst; do bsdtar -xf "$p" -C "$base"; done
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
zstdcat "$ours/brcmfmac.ko.zst" | strings > "$at/words"
ok "the driver knows AWDL, and takes the channels of another device" grep -qx awdl_chan_seq "$at/words"
# The numbers of the attributes are counted in the driver and written down in the service
number=$(awk '/^enum brcmf_awdl_attrs/{in_=1; next} in_&&/^}/{exit} in_&&/^\tBRCMF_AWDL_ATTR_/{ if ($1=="BRCMF_AWDL_ATTR_CHAN_SEQ,") print n+0; n++ }' "$parts/brcmfmac/vendor.h")
ok "under the number by which the service calls it ($number)" grep -q "^+const ATTR_CHAN_SEQ: u16 = $number;" "$root/packages/t2-drop/dynos.patch"
order ours
for m in $six; do ok "with AirDrop on, $m is ours" from updates/dynos "$m"; done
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
# The service: its own tests ran while it was built
package=$(echo "$out"/t2-drop-*.pkg.tar.zst); version=$(bsdtar -xOf "$package" .PKGINFO | sed -n 's/^pkgver = //p')
ok "the service, $version, comes in place of the one of KaiT2en" test "$(vercmp "$version" 0.1.0.r12.1f9287d-1)" = 1
ok "with the same files" diff <(bsdtar -tf "$package" | grep -v '/$\|^\.' | LC_ALL=C sort) - <<< 'etc/NetworkManager/conf.d/90-t2-drop-awdl.conf
usr/bin/t2drop
usr/lib/systemd/system/t2-drop.service
usr/share/dbus-1/system-services/org.t2drop.service
usr/share/dbus-1/system.d/org.t2drop.conf
usr/share/licenses/t2-drop/LICENSE'
ok "and it starts what it brings" grep -qx 'ExecStart=/usr/bin/t2drop daemon' "$base/usr/lib/systemd/system/t2-drop.service"
ok "which runs" "$base/usr/bin/t2drop" --version
# What this repository says must be for every phone: no address of a device in it
ok "no device is written down" bash -c '! grep -rnE "([0-9a-fA-F]{2}:){5}[0-9a-fA-F]{2}" "$@"' - "$root"/packages/{t2-drop,wifi-awdl}
ok "dynos-airdrop asks, saves, refuses and sends" dbus-run-session -- python3 "$root/tests/airdrop_test.py"
exit $bad
