#!/bin/bash
# Klik dua kali di macOS. Menyalin firmware Wi-Fi dan Bluetooth milik Mac ini
# ke partisi exFAT/FAT yang bisa dibaca DynOS. Tidak butuh sandi dan tidak mengubah macOS.
# Pakai folder lain: ./siapkan-mac.command /Volumes/NAMA
set -euo pipefail
asal=/usr/share/firmware
berhenti() { echo "FAILED: $*" >&2; exit 1; }

# macOS sendiri yang memberi tahu file mana yang dipakai Mac ini.
minta=$(/usr/sbin/ioreg -l -w0 | grep '"RequestedFiles"' | head -1) || true
ambil() { sed -nE "s/.*\"$1\"=\"([^\"]+)\".*/\1/p" <<<"$minta"; }
trx=$(ambil Firmware); tx=$(ambil TxCap); clm=$(ambil Regulatory); nv=$(ambil NVRAM)
[[ $trx == C-4377__s-B3/*.trx ]] || berhenti "the Wi-Fi chip is not a BCM4377 B3, or Wi-Fi is off. Turn Wi-Fi on and try again."
papan=$(basename "$trx" .trx)                                   # formosa
[[ $(basename "$nv") =~ ^P-$papan(-[A-Z0-9]+)?_M-([A-Z0-9]+)_V-([a-z])__m-([0-9.]+)\.txt$ ]] || berhenti "unknown NVRAM name: $nv"
modul="${BASH_REMATCH[2]}-${BASH_REMATCH[3]}-${BASH_REMATCH[4]}${BASH_REMATCH[1]}"   # SPPR-m-3.1-X0

tujuan=${1:-}
if [[ -z $tujuan ]]; then
    for v in /Volumes/*; do
        [[ -w $v ]] && mount | grep -F " on $v (" | grep -qE '\((exfat|msdos)' && { tujuan=$v; break; }
    done
fi
[[ -n $tujuan && -d $tujuan && -w $tujuan ]] || berhenti "no writable exFAT/FAT partition or USB drive."
d=$tujuan/dynos-firmware; mkdir -p "$d"

w=brcmfmac4377b3-pcie.apple,$papan
for n in "$w" "$w-$modul"; do
    cp "$asal/wifi/$trx" "$d/$n.bin";        cp "$asal/wifi/$clm" "$d/$n.clm_blob"
    cp "$asal/wifi/$tx"  "$d/$n.txcap_blob"; cp "$asal/wifi/$nv"  "$d/$n.txt"
done
bt=$(ls "$asal"/bluetooth/BCM4377B3_*_PCIE_*_MFG_GEN_*_PROD.signed.bin 2>/dev/null | grep -i "_PCIE_${papan}_" | tail -1) || true
ptb=$(ls "$asal"/bluetooth/BCM4377B3__PCIE_*_MFG_GEN__PRODK_R_.ptb 2>/dev/null | grep -i "_PCIE_${papan}_" | tail -1) || true
[[ -s $bt && -s $ptb ]] || berhenti "Bluetooth firmware not found."
cp "$bt" "$d/brcmbt4377b3-apple,$papan.bin"; cp "$ptb" "$d/brcmbt4377b3-apple,$papan.ptb"
( cd "$d" && shasum -a 256 brcm* > SHA256SUMS && shasum -a 256 -c SHA256SUMS >/dev/null )
echo "Done. $(ls "$d" | grep -c '^brcm') firmware files saved in $d"
echo "DynOS installs them by itself when it starts."
