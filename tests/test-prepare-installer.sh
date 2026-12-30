#!/bin/bash
# macOS only. Runs mac/prepare-installer.command with a fake release on a disk image, not on the SSD.
# `diskutil` is replaced by a wrapper: the disk image counts as internal, real disks count as external and cannot be changed.
set -euo pipefail
root=$(cd "$(dirname "$0")/.." && pwd); t=$(mktemp -d "${TMPDIR:-/tmp}/dynos-test.XXXX")
[[ ! -e /Volumes/DYNOSBOOT && ! -e /Volumes/TESTDATA ]] || { echo "DYNOSBOOT or TESTDATA is already mounted; test cancelled."; exit 1; }
hdiutil create -size 4g -type SPARSE -layout NONE "$t/disk" >/dev/null
n=$(hdiutil attach -nomount "$t/disk.sparseimage" | awk 'NR==1{sub("/dev/","",$1); print $1}')
trap 'hdiutil detach "$n" >/dev/null' EXIT
diskutil info "$n" | grep -q 'Protocol: *Disk Image'
diskutil partitionDisk "$n" GPT ExFAT TESTDATA 1500m "Free Space" empty 0 >/dev/null
mkdir "$t/bin" "$t/release" "$t/contents"
cat > "$t/bin/diskutil" <<W
#!/bin/bash
case \$1 in
  info) info=\$(/usr/sbin/diskutil info "\$2") || exit 1
        if grep -q 'Part of Whole: *$n\$' <<<"\$info"; then sed 's/\(Device Location: *\)External/\1Internal/' <<<"\$info"
        else sed 's/\(Device Location: *\)Internal/\1External/' <<<"\$info"; fi;;
  list) exec /usr/sbin/diskutil "\$@";;
  addPartition) [[ \$2 == ${n}s* ]] || { echo "REFUSED: \$*" >&2; exit 9; }; exec /usr/sbin/diskutil "\$@";;
  *) echo "REFUSED: \$*" >&2; exit 9;;
esac
W
chmod +x "$t/bin/diskutil"
mkdir -p "$t/contents/EFI/BOOT" "$t/contents/dynos"
for f in EFI/BOOT/BOOTX64.EFI dynos/vmlinuz dynos/initramfs.img dynos/grub.cfg; do head -c 300000 /dev/urandom > "$t/contents/$f"; done
cd "$t/release"; tar -C "$t/contents" -czf dynos-test-boot.tar.gz EFI dynos
head -c 30000000 /dev/urandom > "$t/dynos-test.iso"; split -b 20000000 "$t/dynos-test.iso" dynos-test.iso.part-
{ (cd "$t" && shasum -a 256 dynos-test.iso); shasum -a 256 dynos-test-boot.tar.gz; } > dynos-test.sha256
failed=0; check() { if ( eval "$2" ) >/dev/null 2>&1; then echo "OK     $1"; else echo "FAILED $1"; failed=1; fi; }
run() { PATH="$t/bin:$PATH" "$root/mac/prepare-installer.command" "$t/release" > "$t/log" 2>&1; }
check "first run" run; [[ $failed == 0 ]] || cat "$t/log"
check "ISO is intact on the exFAT partition" 'cmp "$t/dynos-test.iso" /Volumes/TESTDATA/dynos.iso'
check "firmware is saved" 'cd /Volumes/TESTDATA/dynos-firmware && shasum -a 256 -c SHA256SUMS'
check "DYNOSBOOT is on the disk image" 'diskutil info /Volumes/DYNOSBOOT | grep -q "Part of Whole: *$n$"'
check "boot loader is intact" 'cmp "$t/contents/EFI/BOOT/BOOTX64.EFI" /Volumes/DYNOSBOOT/EFI/BOOT/BOOTX64.EFI'
check "Option menu name is created" 'test -s /Volumes/DYNOSBOOT/EFI/BOOT/.disk_label'
check "second run adds no partition" 'run && [[ $(diskutil list "$n" | grep -c DYNOSBOOT) == 1 ]]'
check "real exFAT partition is not used" '! grep -q /Volumes/UNTITLED "$t/log"'
echo broken >> dynos-test.iso.part-ab; printf x > /Volumes/TESTDATA/dynos.iso
check "damaged download is refused" '! run && grep -q "ISO is damaged" "$t/log"'
exit $failed
