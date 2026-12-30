#!/bin/bash
# Joins the dynOS ISO and writes it to a USB drive. EVERYTHING ON THE USB DRIVE IS ERASED.
# Put the downloaded files (dynos-*.iso.part-* and dynos-*.sha256) in one folder.
# Usage: ./write-usb.command [download folder]   (default: ~/Downloads)
set -euo pipefail
stop() { echo "STOPPED: $*" >&2; exit 1; }
cd "${1:-$HOME/Downloads}"
count=$(ls dynos-*.sha256 2>/dev/null | wc -l | tr -d ' ')
[[ $count == 1 ]] || stop "exactly one dynos-*.sha256 file is needed in $PWD (found $count)."
s=$(ls dynos-*.sha256); variant=${s#dynos-}; variant=${variant%.sha256}; read -r digest iso < "$s"
if [[ ! -f $iso ]]; then echo "Joining the ISO parts..."; cat dynos-"$variant".iso.part-* > "$iso"; fi
echo "Checking the ISO..."
[[ $(shasum -a 256 "$iso" | cut -d' ' -f1) == "$digest" ]] || stop "the ISO is damaged or incomplete. Delete $iso and download it again."
echo; echo "Connected USB drives:"; diskutil list external physical | grep -E '^/dev|^ +[01]:' || stop "no USB drive."
echo; read -rp "Type the name of the USB disk, for example disk4: " d
[[ $d =~ ^disk[0-9]+$ ]] || stop "wrong disk name."
info=$(diskutil info "$d")
grep -qE 'Device Location: +External' <<<"$info" && grep -qE 'Whole: +Yes' <<<"$info" || stop "$d is not an external disk."
bytes=$(sed -nE 's/.*Disk Size:.*\(([0-9]+) Bytes\).*/\1/p' <<<"$info" | head -1)
(( bytes > $(stat -f %z "$iso") )) || stop "the USB drive is too small."
echo; grep -E 'Media Name|Disk Size' <<<"$info"
read -rp "Everything on this disk will be LOST. Type ERASE to continue: " y; [[ $y == ERASE ]] || stop "cancelled."
diskutil unmountDisk "$d"
echo "Writing. Enter your Mac password when asked."
sudo dd if="$iso" of="/dev/r$d" bs=4m status=progress; sync
diskutil eject "$d" || true
echo "Done. The USB drive is ready."
