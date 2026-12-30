#!/usr/bin/env bash
# Builds the driver of Wi-Fi with AirDrop as it is built on a computer (DKMS), looks which one the kernel would take, and tests
# dynos-airdrop. In a container of Arch Linux, as root: tests/airdrop.sh
set -Eeuo pipefail
root=$(cd -- "$(dirname -- "$0")/.." && pwd); bad=0
ok() { if "${@:2}"; then echo "OK     $1"; else echo "FAILED $1"; bad=1; fi; }
pacman -Syu --noconfirm --needed base-devel git dkms linux linux-headers python-gobject dbus sudo >/dev/null
out=$(mktemp -d); bash "$root/build/build-packages.sh" "$out" wifi-awdl-dkms
pacman -U --noconfirm "$out"/dynos-wifi-awdl-dkms-*.pkg.tar.zst || true
k=$(basename /usr/lib/modules/*/)
dkms status; cat /var/lib/dkms/dynos-wifi-awdl/*/build/make.log 2>/dev/null | grep -iE 'error|warning' | head -20 || true
for m in brcmfmac brcmfmac_wcc brcmfmac_cyw brcmfmac_bca btbcm hci_bcm4377; do
    ok "$m is built for $k" test -n "$(find "/usr/lib/modules/$k/updates/dkms" -name "${m//_/?}.ko*" -print -quit)"
    file=$(modinfo -k "$k" -n "$m"); echo "       $file"
    ok "the kernel's own $m comes first" test "${file#"/usr/lib/modules/$k/kernel/"}" != "$file"
done
ok "the driver knows AWDL" grep -q awdl <(zstdcat -f "$(find "/usr/lib/modules/$k/updates/dkms" -name 'brcmfmac.ko*' | head -1)" | strings)
mkdir -p /etc/depmod.d; : > /etc/depmod.d/dynos-wifi.conf; depmod -a "$k"
for m in brcmfmac brcmfmac_wcc btbcm hci_bcm4377; do file=$(modinfo -k "$k" -n "$m"); ok "with AirDrop on, $m is ours" test "${file#"/usr/lib/modules/$k/updates/"}" != "$file"; done
wrong=$(depmod -n -e -E "/usr/lib/modules/$k/build/Module.symvers" "$k" 2>&1 >/dev/null | grep -E 'brcm|btbcm|bcm4377' || true); echo "$wrong"
ok "every symbol that they need is there" test -z "$wrong"
rm /etc/depmod.d/dynos-wifi.conf; depmod -a "$k"; file=$(modinfo -k "$k" -n brcmfmac)
ok "and off again it is the kernel's own" test "${file#"/usr/lib/modules/$k/kernel/"}" != "$file"
ok "dynos-airdrop asks, saves, refuses and sends" dbus-run-session -- python3 "$root/tests/airdrop_test.py"
exit $bad
