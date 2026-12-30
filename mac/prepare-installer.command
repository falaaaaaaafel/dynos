#!/bin/bash
# Prepares the DynOS installer on this Mac's SSD, without a USB drive. No partition is deleted.
# Put all release files (dynos-*) in one folder, then double-click this file.
# Usage: ./prepare-installer.command [download folder]   (default: ~/Downloads)
set -euo pipefail
stop() { echo; echo "STOPPED: $*" >&2; exit 1; }
here=$(cd "$(dirname "$0")" && pwd); cd "${1:-$HOME/Downloads}"
value() { diskutil info "$1" | sed -nE "s/^ *$2: +(.*)$/\1/p" | head -1; }

shopt -s nullglob; lists=(dynos-*.sha256); shopt -u nullglob
[[ ${#lists[@]} == 1 ]] || stop "exactly one dynos-*.sha256 file is needed in $PWD (found ${#lists[@]})."
variant=${lists[0]#dynos-}; variant=${variant%.sha256}; package=dynos-$variant-boot.tar.gz
iso_digest=$(awk '/\.iso$/{print $1}' "${lists[0]}"); boot_digest=$(awk '/-boot\.tar\.gz$/{print $1}' "${lists[0]}")
[[ -f $package && $(shasum -a 256 "$package" | cut -d' ' -f1) == "$boot_digest" ]] || stop "$package is missing or damaged. Download it again."
parts=(dynos-"$variant".iso.part-*); [[ -f ${parts[0]} ]] || stop "the ISO parts are not downloaded yet."
size=$(stat -f %z "${parts[@]}" | awk '{s+=$1} END{printf "%.0f", s}')

# 1. An exFAT partition on the internal SSD to hold the ISO
data=
for v in /Volumes/*; do
    [[ -w $v && $(value "$v" 'Type \(Bundle\)') == exfat && $(value "$v" 'Device Location') == Internal ]] || continue
    data=$v; break
done
[[ -n $data ]] || stop "no exFAT partition on the SSD. Create one in Disk Utility first, at least 8 GB."
slice=$(value "$data" 'Device Identifier'); parent=$(value "$data" 'Part of Whole')
if [[ $(shasum -a 256 "$data/dynos.iso" 2>/dev/null | cut -d' ' -f1) == "$iso_digest" ]]; then
    echo "1/4 dynos.iso is already there and intact."
else
    existing=$(stat -f %z "$data/dynos.iso" 2>/dev/null || echo 0)
    free=$(( $(df -k "$data" | awk 'END{print $4}') * 1024 + existing ))
    (( free > size + 100000000 )) || stop "not enough room on $data."
    echo "1/4 Copying the ISO to $data ($((size / 1000000)) MB)..."
    cat "${parts[@]}" > "$data/dynos.iso"
    [[ $(shasum -a 256 "$data/dynos.iso" | cut -d' ' -f1) == "$iso_digest" ]] || stop "the ISO is damaged or incomplete. Download it again."
fi

echo "2/4 Saving the Wi-Fi and Bluetooth firmware..."
"$here/prepare-mac.command" "$data" >/dev/null

# 3. A small partition for the boot loader, taken from the free space
if [[ ! -d /Volumes/DYNOSBOOT ]]; then
    echo "3/4 Creating the 1 GB partition DYNOSBOOT in the free space after $slice..."
    diskutil list "$parent" | grep -q '(free space)' || stop "no free space on $parent."
    diskutil addPartition "$slice" FAT32 DYNOSBOOT 1g >/dev/null || stop "the partition could not be created."
else echo "3/4 The partition DYNOSBOOT is already there."; fi
for _ in 1 2 3 4 5 6 7 8 9 10; do [[ -d /Volumes/DYNOSBOOT ]] && break; sleep 1; done
b=/Volumes/DYNOSBOOT
[[ -w $b && $(value "$b" 'Type \(Bundle\)') == msdos && $(value "$b" 'Device Location') == Internal ]] || stop "DYNOSBOOT cannot be used."

echo "4/4 Installing the boot loader..."
tar -xzf "$package" -C "$b"
contents=$(mktemp -d); tar -xzf "$package" -C "$contents"
for f in EFI/BOOT/BOOTX64.EFI dynos/vmlinuz dynos/initramfs.img dynos/grub.cfg; do cmp -s "$contents/$f" "$b/$f" || stop "$f was not copied correctly."; done
# The name in the Option menu. This does not change which system starts by default (no --setBoot).
bless --folder "$b/EFI/BOOT" --label "Install DynOS" || echo "The menu name could not be set. The Option menu shows \"EFI Boot\" instead."
sync
cat <<T

Ready. Next steps:
  1. Only once: restart while holding Command-R, open Utilities >
     Startup Security Utility, choose No Security.
  2. Restart while holding Option, then choose "Install DynOS" or "EFI Boot".
  3. DynOS starts so you can try it. Nothing is installed until you choose to.
T
