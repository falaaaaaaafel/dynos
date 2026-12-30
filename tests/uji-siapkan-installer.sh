#!/bin/bash
# Khusus macOS. Menjalankan mac/siapkan-installer.command dengan rilis palsu di disk image, bukan di SSD.
# `diskutil` diganti pembungkus: disk image dianggap internal, disk asli dianggap eksternal dan tidak bisa diubah.
set -euo pipefail
sini=$(cd "$(dirname "$0")/.." && pwd); u=$(mktemp -d "${TMPDIR:-/tmp}/dynos-uji.XXXX")
[[ ! -e /Volumes/DYNOSBOOT && ! -e /Volumes/UJIDATA ]] || { echo "DYNOSBOOT atau UJIDATA sudah terpasang; uji dibatalkan."; exit 1; }
hdiutil create -size 4g -type SPARSE -layout NONE "$u/disk" >/dev/null
n=$(hdiutil attach -nomount "$u/disk.sparseimage" | awk 'NR==1{sub("/dev/","",$1); print $1}')
trap 'hdiutil detach "$n" >/dev/null' EXIT
diskutil info "$n" | grep -q 'Protocol: *Disk Image'
diskutil partitionDisk "$n" GPT ExFAT UJIDATA 1500m "Free Space" kosong 0 >/dev/null
mkdir "$u/bin" "$u/rilis" "$u/isi"
cat > "$u/bin/diskutil" <<W
#!/bin/bash
case \$1 in
  info) h=\$(/usr/sbin/diskutil info "\$2") || exit 1
        if grep -q 'Part of Whole: *$n\$' <<<"\$h"; then sed 's/\(Device Location: *\)External/\1Internal/' <<<"\$h"
        else sed 's/\(Device Location: *\)Internal/\1External/' <<<"\$h"; fi;;
  list) exec /usr/sbin/diskutil "\$@";;
  addPartition) [[ \$2 == ${n}s* ]] || { echo "DITOLAK: \$*" >&2; exit 9; }; exec /usr/sbin/diskutil "\$@";;
  *) echo "DITOLAK: \$*" >&2; exit 9;;
esac
W
chmod +x "$u/bin/diskutil"
mkdir -p "$u/isi/EFI/BOOT" "$u/isi/dynos"
for f in EFI/BOOT/BOOTX64.EFI dynos/vmlinuz dynos/initramfs.img dynos/grub.cfg; do head -c 300000 /dev/urandom > "$u/isi/$f"; done
cd "$u/rilis"; tar -C "$u/isi" -czf dynos-uji-boot.tar.gz EFI dynos
head -c 30000000 /dev/urandom > "$u/dynos-uji.iso"; split -b 20000000 "$u/dynos-uji.iso" dynos-uji.iso.bagian-
{ (cd "$u" && shasum -a 256 dynos-uji.iso); shasum -a 256 dynos-uji-boot.tar.gz; } > dynos-uji.sha256
g=0; cek() { if ( eval "$2" ) >/dev/null 2>&1; then echo "OK     $1"; else echo "GAGAL  $1"; g=1; fi; }
jalan() { PATH="$u/bin:$PATH" "$sini/mac/siapkan-installer.command" "$u/rilis" > "$u/log" 2>&1; }
cek "jalan pertama" jalan; [[ $g == 0 ]] || cat "$u/log"
cek "ISO utuh di partisi exFAT" 'cmp "$u/dynos-uji.iso" /Volumes/UJIDATA/dynos.iso'
cek "firmware tersimpan" 'cd /Volumes/UJIDATA/dynos-firmware && shasum -a 256 -c SHA256SUMS'
cek "DYNOSBOOT ada di disk image" 'diskutil info /Volumes/DYNOSBOOT | grep -q "Part of Whole: *$n$"'
cek "bootloader utuh" 'cmp "$u/isi/EFI/BOOT/BOOTX64.EFI" /Volumes/DYNOSBOOT/EFI/BOOT/BOOTX64.EFI'
cek "nama menu Option dibuat" 'test -s /Volumes/DYNOSBOOT/EFI/BOOT/.disk_label'
cek "jalan kedua tidak menambah partisi" 'jalan && [[ $(diskutil list "$n" | grep -c DYNOSBOOT) == 1 ]]'
cek "partisi exFAT asli tidak dipakai" '! grep -q /Volumes/UNTITLED "$u/log"'
echo rusak >> dynos-uji.iso.bagian-ab; printf x > /Volumes/UJIDATA/dynos.iso
cek "unduhan rusak ditolak" '! jalan && grep -q "ISO is damaged" "$u/log"'
exit $g
