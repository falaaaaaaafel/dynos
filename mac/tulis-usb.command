#!/bin/bash
# Menggabungkan ISO DynOS dan menulisnya ke USB. SEMUA ISI USB AKAN TERHAPUS.
# Taruh file unduhan (dynos-*.iso.bagian-* dan dynos-*.sha256) di satu folder.
# Pakai: ./tulis-usb.command [folder unduhan]   (bawaan: ~/Downloads)
set -euo pipefail
berhenti() { echo "STOPPED: $*" >&2; exit 1; }
cd "${1:-$HOME/Downloads}"
jumlah=$(ls dynos-*.sha256 2>/dev/null | wc -l | tr -d ' ')
[[ $jumlah == 1 ]] || berhenti "exactly one dynos-*.sha256 file is needed in $PWD (found $jumlah)."
s=$(ls dynos-*.sha256); varian=${s#dynos-}; varian=${varian%.sha256}; read -r sidik iso < "$s"
if [[ ! -f $iso ]]; then echo "Joining the ISO parts..."; cat dynos-"$varian".iso.bagian-* > "$iso"; fi
echo "Checking the ISO..."
[[ $(shasum -a 256 "$iso" | cut -d' ' -f1) == "$sidik" ]] || berhenti "the ISO is damaged or incomplete. Delete $iso and download it again."
echo; echo "Connected USB drives:"; diskutil list external physical | grep -E '^/dev|^ +[01]:' || berhenti "no USB drive."
echo; read -rp "Type the name of the USB disk, for example disk4: " d
[[ $d =~ ^disk[0-9]+$ ]] || berhenti "wrong disk name."
info=$(diskutil info "$d")
grep -qE 'Device Location: +External' <<<"$info" && grep -qE 'Whole: +Yes' <<<"$info" || berhenti "$d is not an external disk."
byte=$(sed -nE 's/.*Disk Size:.*\(([0-9]+) Bytes\).*/\1/p' <<<"$info" | head -1)
(( byte > $(stat -f %z "$iso") )) || berhenti "the USB drive is too small."
echo; grep -E 'Media Name|Disk Size' <<<"$info"
read -rp "Everything on this disk will be LOST. Type ERASE to continue: " y; [[ $y == ERASE ]] || berhenti "cancelled."
diskutil unmountDisk "$d"
echo "Writing. Enter your Mac password when asked."
sudo dd if="$iso" of="/dev/r$d" bs=4m status=progress; sync
diskutil eject "$d" || true
echo "Done. The USB drive is ready."
