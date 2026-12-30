#!/bin/bash
# Menggabungkan ISO DynOS dan menulisnya ke USB. SEMUA ISI USB AKAN TERHAPUS.
# Taruh file unduhan (dynos-*.iso.bagian-* dan dynos-*.sha256) di satu folder.
# Pakai: ./tulis-usb.command [folder unduhan]   (bawaan: ~/Downloads)
set -euo pipefail
berhenti() { echo "BERHENTI: $*" >&2; exit 1; }
cd "${1:-$HOME/Downloads}"
jumlah=$(ls dynos-*.sha256 2>/dev/null | wc -l | tr -d ' ')
[[ $jumlah == 1 ]] || berhenti "butuh tepat satu file dynos-*.sha256 di $PWD (ada $jumlah)."
s=$(ls dynos-*.sha256); varian=${s#dynos-}; varian=${varian%.sha256}; read -r sidik iso < "$s"
if [[ ! -f $iso ]]; then echo "Menggabungkan bagian ISO..."; cat dynos-"$varian".iso.bagian-* > "$iso"; fi
echo "Memeriksa keutuhan ISO..."
[[ $(shasum -a 256 "$iso" | cut -d' ' -f1) == "$sidik" ]] || berhenti "ISO rusak atau belum lengkap. Hapus $iso lalu unduh ulang."
echo; echo "USB yang tersambung:"; diskutil list external physical | grep -E '^/dev|^ +[01]:' || berhenti "tidak ada USB."
echo; read -rp "Ketik nama disk USB, misalnya disk4: " d
[[ $d =~ ^disk[0-9]+$ ]] || berhenti "nama disk salah."
info=$(diskutil info "$d")
grep -qE 'Device Location: +External' <<<"$info" && grep -qE 'Whole: +Yes' <<<"$info" || berhenti "$d bukan disk eksternal."
byte=$(sed -nE 's/.*Disk Size:.*\(([0-9]+) Bytes\).*/\1/p' <<<"$info" | head -1)
(( byte > $(stat -f %z "$iso") )) || berhenti "USB terlalu kecil."
echo; grep -E 'Media Name|Disk Size' <<<"$info"
read -rp "Semua isi disk ini akan HILANG. Ketik HAPUS untuk lanjut: " y; [[ $y == HAPUS ]] || berhenti "dibatalkan."
diskutil unmountDisk "$d"
echo "Menulis. Masukkan sandi Mac Anda bila diminta."
sudo dd if="$iso" of="/dev/r$d" bs=4m status=progress; sync
diskutil eject "$d" || true
echo "Selesai. USB siap dipakai."
