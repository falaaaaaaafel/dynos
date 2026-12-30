#!/bin/bash
# Double-click this in macOS. It copies this Mac's Wi-Fi and Bluetooth firmware
# to an exFAT/FAT partition that dynOS can read. It needs no password and does not change macOS.
# To use another folder: ./prepare-mac.command /Volumes/NAME
set -euo pipefail
src=/usr/share/firmware
stop() { echo "FAILED: $*" >&2; exit 1; }

# macOS itself reports which files this Mac uses.
requested=$(/usr/sbin/ioreg -l -w0 | grep '"RequestedFiles"' | head -1) || true
pick() { sed -nE "s/.*\"$1\"=\"([^\"]+)\".*/\1/p" <<<"$requested"; }
trx=$(pick Firmware); tx=$(pick TxCap); clm=$(pick Regulatory); nv=$(pick NVRAM)
[[ $trx == C-4377__s-B3/*.trx ]] || stop "the Wi-Fi chip is not a BCM4377 B3, or Wi-Fi is off. Turn Wi-Fi on and try again."
board=$(basename "$trx" .trx)                                   # formosa
[[ $(basename "$nv") =~ ^P-$board(-[A-Z0-9]+)?_M-([A-Z0-9]+)_V-([a-z])__m-([0-9.]+)\.txt$ ]] || stop "unknown NVRAM name: $nv"
module="${BASH_REMATCH[2]}-${BASH_REMATCH[3]}-${BASH_REMATCH[4]}${BASH_REMATCH[1]}"   # SPPR-m-3.1-X0

dest=${1:-}
if [[ -z $dest ]]; then
    for v in /Volumes/*; do
        [[ -w $v ]] && mount | grep -F " on $v (" | grep -qE '\((exfat|msdos)' && { dest=$v; break; }
    done
fi
[[ -n $dest && -d $dest && -w $dest ]] || stop "no writable exFAT/FAT partition or USB drive."
d=$dest/dynos-firmware; mkdir -p "$d"

w=brcmfmac4377b3-pcie.apple,$board
for n in "$w" "$w-$module"; do
    cp "$src/wifi/$trx" "$d/$n.bin";        cp "$src/wifi/$clm" "$d/$n.clm_blob"
    cp "$src/wifi/$tx"  "$d/$n.txcap_blob"; cp "$src/wifi/$nv"  "$d/$n.txt"
done
bt=$(ls "$src"/bluetooth/BCM4377B3_*_PCIE_*_MFG_GEN_*_PROD.signed.bin 2>/dev/null | grep -i "_PCIE_${board}_" | tail -1) || true
ptb=$(ls "$src"/bluetooth/BCM4377B3__PCIE_*_MFG_GEN__PRODK_R_.ptb 2>/dev/null | grep -i "_PCIE_${board}_" | tail -1) || true
[[ -s $bt && -s $ptb ]] || stop "Bluetooth firmware not found."
cp "$bt" "$d/brcmbt4377b3-apple,$board.bin"; cp "$ptb" "$d/brcmbt4377b3-apple,$board.ptb"
( cd "$d" && shasum -a 256 brcm* > SHA256SUMS && shasum -a 256 -c SHA256SUMS >/dev/null )
echo "Done. $(ls "$d" | grep -c '^brcm') firmware files saved in $d"
echo "dynOS installs them by itself when it starts."
