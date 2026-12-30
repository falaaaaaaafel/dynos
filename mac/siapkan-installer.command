#!/bin/bash
# Menyiapkan installer DynOS di SSD Mac ini, tanpa USB. Tidak ada partisi yang dihapus.
# Taruh semua file rilis (dynos-*) di satu folder, lalu klik dua kali file ini.
# Pakai: ./siapkan-installer.command [folder unduhan]   (bawaan: ~/Downloads)
set -euo pipefail
berhenti() { echo; echo "BERHENTI: $*" >&2; exit 1; }
sini=$(cd "$(dirname "$0")" && pwd); cd "${1:-$HOME/Downloads}"
nilai() { diskutil info "$1" | sed -nE "s/^ *$2: +(.*)$/\1/p" | head -1; }

shopt -s nullglob; daftar=(dynos-*.sha256); shopt -u nullglob
[[ ${#daftar[@]} == 1 ]] || berhenti "butuh tepat satu file dynos-*.sha256 di $PWD (ada ${#daftar[@]})."
varian=${daftar[0]#dynos-}; varian=${varian%.sha256}; paket=dynos-$varian-boot.tar.gz
sidik_iso=$(awk '/\.iso$/{print $1}' "${daftar[0]}"); sidik_boot=$(awk '/-boot\.tar\.gz$/{print $1}' "${daftar[0]}")
[[ -f $paket && $(shasum -a 256 "$paket" | cut -d' ' -f1) == "$sidik_boot" ]] || berhenti "$paket belum ada atau rusak. Unduh ulang."
bagian=(dynos-"$varian".iso.bagian-*); [[ -f ${bagian[0]} ]] || berhenti "bagian ISO belum diunduh."
besar=$(stat -f %z "${bagian[@]}" | awk '{s+=$1} END{printf "%.0f", s}')

# 1. Partisi exFAT di SSD internal untuk menyimpan ISO
data=
for v in /Volumes/*; do
    [[ -w $v && $(nilai "$v" 'Type \(Bundle\)') == exfat && $(nilai "$v" 'Device Location') == Internal ]] || continue
    data=$v; break
done
[[ -n $data ]] || berhenti "tidak ada partisi exFAT di SSD. Buat dulu di Disk Utility, minimal 8 GB."
slice=$(nilai "$data" 'Device Identifier'); induk=$(nilai "$data" 'Part of Whole')
if [[ $(shasum -a 256 "$data/dynos.iso" 2>/dev/null | cut -d' ' -f1) == "$sidik_iso" ]]; then
    echo "1/4 dynos.iso sudah ada dan utuh."
else
    ada=$(stat -f %z "$data/dynos.iso" 2>/dev/null || echo 0)
    kosong=$(( $(df -k "$data" | awk 'END{print $4}') * 1024 + ada ))
    (( kosong > besar + 100000000 )) || berhenti "ruang di $data tidak cukup."
    echo "1/4 Menyalin ISO ke $data ($((besar / 1000000)) MB)..."
    cat "${bagian[@]}" > "$data/dynos.iso"
    [[ $(shasum -a 256 "$data/dynos.iso" | cut -d' ' -f1) == "$sidik_iso" ]] || berhenti "ISO rusak atau belum lengkap. Unduh ulang."
fi

echo "2/4 Menyimpan firmware Wi-Fi dan Bluetooth..."
"$sini/siapkan-mac.command" "$data" >/dev/null

# 3. Partisi kecil untuk bootloader, diambil dari ruang kosong
if [[ ! -d /Volumes/DYNOSBOOT ]]; then
    echo "3/4 Membuat partisi DYNOSBOOT 1 GB di ruang kosong setelah $slice..."
    diskutil list "$induk" | grep -q '(free space)' || berhenti "tidak ada ruang kosong di $induk."
    diskutil addPartition "$slice" FAT32 DYNOSBOOT 1g >/dev/null || berhenti "partisi tidak bisa dibuat."
else echo "3/4 Partisi DYNOSBOOT sudah ada."; fi
for _ in 1 2 3 4 5 6 7 8 9 10; do [[ -d /Volumes/DYNOSBOOT ]] && break; sleep 1; done
b=/Volumes/DYNOSBOOT
[[ -w $b && $(nilai "$b" 'Type \(Bundle\)') == msdos && $(nilai "$b" 'Device Location') == Internal ]] || berhenti "DYNOSBOOT tidak bisa dipakai."

echo "4/4 Memasang bootloader installer..."
tar -xzf "$paket" -C "$b"
isi=$(mktemp -d); tar -xzf "$paket" -C "$isi"
for f in EFI/BOOT/BOOTX64.EFI dynos/vmlinuz dynos/initramfs.img dynos/grub.cfg; do cmp -s "$isi/$f" "$b/$f" || berhenti "$f gagal disalin."; done
# Nama di menu Option. Tidak mengubah sistem yang menyala otomatis (tanpa --setBoot).
bless --folder "$b/EFI/BOOT" --label "Pasang DynOS" || echo "Nama menu gagal dipasang. Di menu Option namanya jadi \"EFI Boot\"."
sync
cat <<T

Siap. Langkah berikutnya:
  1. Sekali saja: nyalakan ulang sambil menahan Command-R, buka Utilities >
     Startup Security Utility, pilih No Security.
  2. Nyalakan ulang sambil menahan Option, lalu pilih "Pasang DynOS" atau "EFI Boot".
  3. DynOS menyala untuk dicoba. Belum ada yang dipasang sampai Anda memilihnya.
T
