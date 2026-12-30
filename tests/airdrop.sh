#!/usr/bin/env bash
# Builds the driver of Wi-Fi with AirDrop as it is built on a computer, looks which one the kernel would take, and tests
# dynos-airdrop. In a container of Arch Linux, as root: tests/airdrop.sh
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd); bad=0
ok() { if "${@:2}"; then echo "OK     $1"; else echo "FAILED $1"; bad=1; fi; }
pacman -Syu --noconfirm --needed base-devel git linux linux-headers python-gobject dbus sudo >/dev/null
out=$(mktemp -d); bash "$root/build/build-packages.sh" "$out" wifi-awdl
pacman -U --noconfirm "$out"/dynos-wifi-awdl-*.pkg.tar.zst
tree=$(echo /usr/lib/modules/*/); tree=${tree%/}; k=${tree##*/}; ours=$tree/updates/dynos
of() { modinfo -k "$k" -n "$1" | sed "s,^.*/$k/,,"; }           # the file that is taken for a module
from() { [[ $(of "$2") == "$1"/* ]]; }
six="brcmfmac brcmfmac_wcc brcmfmac_cyw brcmfmac_bca btbcm hci_bcm4377"
for m in $six; do
    ok "$m is built for $k" test -e "$ours/${m/mac_/mac-}.ko.zst"
    ok "the kernel's own $m is where it was, and comes first" from kernel "$m"; echo "       $(of "$m")"
done
ok "no file of the kernel is missing or changed" pacman -Qkq linux
ok "the driver knows AWDL" grep -q awdl <(zstdcat "$ours/brcmfmac.ko.zst" | strings)
mkdir -p /etc/depmod.d; : > /etc/depmod.d/dynos-wifi.conf; depmod -a "$k"
for m in $six; do ok "with AirDrop on, $m is ours" from updates/dynos "$m"; done
wrong=$(depmod -n -e -E "$tree/build/Module.symvers" "$k" 2>&1 >/dev/null | grep -E 'brcm|btbcm|bcm4377' || true); echo "$wrong"
ok "every symbol that they need is there" test -z "$wrong"
rm /etc/depmod.d/dynos-wifi.conf; depmod -a "$k"
for m in $six; do ok "and off again $m is the kernel's own" from kernel "$m"; done
# Other kernels: one of another series, one without headers, one that is gone, one where the build fails
mods=$(mktemp -d); mkdir -p "$mods"/{8.0.1-x,7.3.12-bare}/kernel "$mods/7.3.10-gone/updates/dynos" "$mods/7.3.13-broken/"{kernel,build}
echo 'modules: ; @echo "x.c:1: error: broken" >&2; exit 1' > "$mods/7.3.13-broken/build/Makefile"
said=$(/usr/lib/dynos/wifi-awdl/build-drivers "$mods" 2>/dev/null); echo "$said"
ok "another kernel goes on without it" test "$(grep -c 'no AirDrop' <<< "$said")" = 3
half=$(cd "$mods" && find . -mindepth 1 -name '*.ko*' -o -name '*.part'); [[ -z $half ]] || ls -lR "$mods"      # not the name of $mods itself, which is made up
ok "and gets nothing half made${half:+: $half}" test -z "$half"
ok "the folder of a kernel that is gone goes too" test ! -e "$mods/7.3.10-gone"
ok "dynos-airdrop asks, saves, refuses and sends" dbus-run-session -- python3 "$root/tests/airdrop_test.py"
exit $bad
