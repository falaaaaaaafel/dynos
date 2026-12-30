#!/bin/bash
# Menyiapkan installer DynOS di SSD Mac ini, tanpa USB. Tidak ada partisi yang dihapus.
# Taruh semua file rilis (dynos-*) di satu folder, lalu klik dua kali file ini.
# Pakai: ./siapkan-installer.command [folder unduhan]   (bawaan: ~/Downloads)
set -euo pipefail
berhenti() { echo; echo "STOPPED: $*" >&2; exit 1; }
sini=$(cd "$(dirname "$0")" && pwd); cd "${1:-$HOME/Downloads}"
nilai() { diskutil info "$1" | sed -nE "s/^ *$2: +(.*)$/\1/p" | head -1; }

shopt -s nullglob; daftar=(dynos-*.sha256); shopt -u nullglob
[[ ${#daftar[@]} == 1 ]] || berhenti "exactly one dynos-*.sha256 file is needed in $PWD (found ${#daftar[@]})."
varian=${daftar[0]#dynos-}; varian=${varian%.sha256}; paket=dynos-$varian-boot.tar.gz
sidik_iso=$(awk '/\.iso$/{print $1}' "${daftar[0]}"); sidik_boot=$(awk '/-boot\.tar\.gz$/{print $1}' "${daftar[0]}")
[[ -f $paket && $(shasum -a 256 "$paket" | cut -d' ' -f1) == "$sidik_boot" ]] || berhenti "$paket is missing or damaged. Download it again."
bagian=(dynos-"$varian".iso.bagian-*); [[ -f ${bagian[0]} ]] || berhenti "the ISO parts are not downloaded yet."
besar=$(stat -f %z "${bagian[@]}" | awk '{s+=$1} END{printf "%.0f", s}')

# 1. Partisi exFAT di SSD internal untuk menyimpan ISO
data=
for v in /Volumes/*; do
    [[ -w $v && $(nilai "$v" 'Type \(Bundle\)') == exfat && $(nilai "$v" 'Device Location') == Internal ]] || continue
    data=$v; break
done
[[ -n $data ]] || berhenti "no exFAT partition on the SSD. Create one in Disk Utility first, at least 8 GB."
slice=$(nilai "$data" 'Device Identifier'); induk=$(nilai "$data" 'Part of Whole')
if [[ $(shasum -a 256 "$data/dynos.iso" 2>/dev/null | cut -d' ' -f1) == "$sidik_iso" ]]; then
    echo "1/4 dynos.iso is already there and intact."
else
    ada=$(stat -f %z "$data/dynos.iso" 2>/dev/null || echo 0)
    kosong=$(( $(df -k "$data" | awk 'END{print $4}') * 1024 + ada ))
    (( kosong > besar + 100000000 )) || berhenti "not enough room on $data."
    echo "1/4 Copying the ISO to $data ($((besar / 1000000)) MB)..."
    cat "${bagian[@]}" > "$data/dynos.iso"
    [[ $(shasum -a 256 "$data/dynos.iso" | cut -d' ' -f1) == "$sidik_iso" ]] || berhenti "the ISO is damaged or incomplete. Download it again."
fi

echo "2/4 Saving the Wi-Fi and Bluetooth firmware..."
"$sini/siapkan-mac.command" "$data" >/dev/null

# 3. Partisi kecil untuk bootloader, diambil dari ruang kosong
if [[ ! -d /Volumes/DYNOSBOOT ]]; then
    echo "3/4 Creating the 1 GB partition DYNOSBOOT in the free space after $slice..."
    diskutil list "$induk" | grep -q '(free space)' || berhenti "no free space on $induk."
    diskutil addPartition "$slice" FAT32 DYNOSBOOT 1g >/dev/null || berhenti "the partition could not be created."
else echo "3/4 The partition DYNOSBOOT is already there."; fi
for _ in 1 2 3 4 5 6 7 8 9 10; do [[ -d /Volumes/DYNOSBOOT ]] && break; sleep 1; done
b=/Volumes/DYNOSBOOT
[[ -w $b && $(nilai "$b" 'Type \(Bundle\)') == msdos && $(nilai "$b" 'Device Location') == Internal ]] || berhenti "DYNOSBOOT cannot be used."

echo "4/4 Installing the boot loader..."
tar -xzf "$paket" -C "$b"
isi=$(mktemp -d); tar -xzf "$paket" -C "$isi"
for f in EFI/BOOT/BOOTX64.EFI dynos/vmlinuz dynos/initramfs.img dynos/grub.cfg; do cmp -s "$isi/$f" "$b/$f" || berhenti "$f was not copied correctly."; done
# Nama di menu Option. Tidak mengubah sistem yang menyala otomatis (tanpa --setBoot).
bless --folder "$b/EFI/BOOT" --label "Install DynOS" || echo "The menu name could not be set. The Option menu shows \"EFI Boot\" instead."
sync
cat <<T

Ready. Next steps:
  1. Only once: restart while holding Command-R, open Utilities >
     Startup Security Utility, choose No Security.
  2. Restart while holding Option, then choose "Install DynOS" or "EFI Boot".
  3. DynOS starts so you can try it. Nothing is installed until you choose to.
T
