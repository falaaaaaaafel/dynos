#!/usr/bin/env bash
# Boots the ISO in a virtual machine, installs dynOS on a copy of this Mac's disk layout, then boots the result.
# Usage (root, Arch): tests/test-vm.sh out/dynos-full-*.iso   (needs dynos-full-boot.tar.gz in the same folder)
# What can NOT be tested here: Wi-Fi, Bluetooth, Touch ID, Touch Bar, sound, camera, sleep.
set -Eeuo pipefail
iso=$(realpath "$1"); boot=$(echo "$(dirname "$iso")"/dynos-*-boot.tar.gz); [[ -f $boot ]]; here=$(cd -- "$(dirname -- "$0")" && pwd)
base=${WORK:-/tmp/dynos}; mkdir -p "$base"; work=$(mktemp -d "$base/test.XXXX")
results=${RESULTS:-$PWD/test-results}; mkdir -p "$results"
trap 'chmod -R a+rX "$results"' EXIT    # only root can read the installation log; without this the upload fails
pacman -S --noconfirm --needed qemu-system-x86 qemu-hw-display-virtio-gpu qemu-hw-display-virtio-vga edk2-ovmf gptfdisk dosfstools exfatprogs mtools socat >/dev/null
[[ -e /dev/kvm ]] && kvm=(-enable-kvm -cpu host) || kvm=(-cpu max)

# Mock disk: 4096-byte sectors like the Apple SSD. EFI with an APPLE folder, fake APFS, exFAT with dynos.iso,
# FAT32 with the installer's boot loader, the rest is free. Same layout as mac/prepare-installer.command makes.
d=$work/mac.img; S=4096; truncate -s 100G "$d"
loop=$(losetup -b $S --show -f "$d")
sgdisk -n 1:0:+300M -t 1:ef00 -c 1:"EFI System Partition" -n 2:0:+8G -t 2:7C3457EF-0000-11AA-AA11-00306543ECAC \
       -n 3:0:+12G -t 3:0700 -c 3:UNTITLED -n 4:0:+1G -t 4:0700 -c 4:DYNOSBOOT "$loop" >/dev/null
first_sector() { sgdisk -i "$1" "$loop" | sed -nE 's/^First sector: ([0-9]+).*/\1/p'; }
a1=$(first_sector 1); a2=$(first_sector 2); a3=$(first_sector 3); a4=$(first_sector 4)
truncate -s 300M "$work/efi.img"; mkfs.fat -F 32 -S $S -s 1 -n EFI "$work/efi.img" >/dev/null
echo original > "$work/marker"; mmd -i "$work/efi.img" ::EFI ::EFI/APPLE; mcopy -i "$work/efi.img" "$work/marker" ::EFI/APPLE/marker
dd if="$work/efi.img" of="$loop" bs=$S seek="$a1" conv=notrunc status=none
dd if=/dev/urandom of="$loop" bs=$S count=16384 seek="$a2" conv=notrunc iflag=fullblock status=none
sync; losetup -d "$loop"
ex=$(losetup -b $S --show -f -o $((a3 * S)) --sizelimit $((12 * 1024 ** 3)) "$d"); mkfs.exfat -L UNTITLED "$ex" >/dev/null
mkdir -p "$work/ex"; mount "$ex" "$work/ex"; mkdir "$work/ex/dynos-firmware"
echo fake > "$work/ex/dynos-firmware/brcmfmac4377b3-pcie.apple,formosa.bin"; ( cd "$work/ex/dynos-firmware" && sha256sum brcm* > SHA256SUMS )
cp "$iso" "$work/ex/dynos.iso"; umount "$work/ex"; losetup -d "$ex"
fb=$(losetup -b $S --show -f -o $((a4 * S)) --sizelimit $((1024 ** 3)) "$d"); mkfs.fat -F 32 -S $S -n DYNOSBOOT "$fb" >/dev/null
mount "$fb" "$work/ex"; tar -C "$work/ex" --no-same-owner -xzf "$boot"
c=$work/ex/dynos/grub.cfg; sed -i -E 's/^( *linux .*)/\1 console=tty0 console=ttyS1,115200 plymouth.ignore-serial-consoles/' "$c"    # boot log to the second serial port
grep -q copytoram "$c" || { echo "INFO   old ISO without copytoram=n, added for this test"; sed -i -E 's/^( *linux .*)/\1 copytoram=n cow_spacesize=1G systemd.firstboot=no systemd.mask=systemd-firstboot.service systemd.mask=systemd-homed-firstboot.service systemd.mask=systemd-networkd-wait-online.service/' "$c"; }
umount "$work/ex"; losetup -d "$fb"
digest() { dd if="$d" bs=$S skip="$1" count="$2" status=none | sha256sum | cut -c1-64; }
efi0=$(digest "$a1" $((300 * 256))); apfs0=$(digest "$a2" $((8 * 1024 * 256)))

# The test script goes in through systemd credentials (SMBIOS type 11; fw_cfg names are limited to 55 characters), so the ISO contains no backdoor at all.
cat > "$work/test.service" <<'U'
[Unit]
Description=dynOS test
After=multi-user.target
[Service]
Type=oneshot
StandardOutput=tty
StandardError=tty
TTYPath=/dev/ttyS0
ExecStart=/bin/bash -c 'mkdir -p /run/test; modprobe 9pnet_virtio; mount -t 9p -o trans=virtio,version=9p2000.L test /run/test && bash /run/test/$$(cut -d- -f1 /run/test/stage).sh; sync; systemctl poweroff'
U
printf '[Unit]\nWants=test.service\n' > "$work/wants.conf"
run() {  # stage, limit in seconds, extra QEMU options
    local stage=$1 limit=$2 b; shift 2
    b=$work/share-$stage; mkdir -p "$b/results"; cp "$here"/qemu/*.sh "$here"/../tools/first-update.sh "$b/"; echo "$stage" > "$b/stage"; chmod -R a+rwX "$b"
    cp /usr/share/edk2/x64/OVMF_VARS.4m.fd "$work/vars-$stage.fd"    # empty NVRAM: it must boot without a boot entry
    echo "=== Stage: $stage"
    # A screenshot every 30 seconds. If the test script has not started after 6 minutes, the machine is stopped: waiting longer tells nothing new.
    ( monitor() { echo "$1" | socat -t2 - "unix-connect:$work/mon-$stage"; }
      for i in {01..14}; do sleep 4; monitor "screendump $results/start-$stage-$i.png -f png" >/dev/null 2>&1; done # the boot screen
      for i in {03..80}; do sleep 28; monitor "screendump $results/screen-$stage-$i.png -f png" > "$work/mon.txt" 2>&1 || cat "$work/mon.txt"
          [[ $i == 12 && ! -f $b/results/started ]] && { echo "The test script has not started after 6 minutes."; monitor quit >/dev/null; }; done ) & local camera=$!
    timeout "$limit" qemu-system-x86_64 -machine q35 "${kvm[@]}" -m 8G -smp 2 -display none -device virtio-vga,xres=2560,yres=1600 \
        -drive if=pflash,format=raw,readonly=on,file=/usr/share/edk2/x64/OVMF_CODE.4m.fd -drive if=pflash,format=raw,file="$work/vars-$stage.fd" \
        -drive if=none,id=mac,format=raw,file="$d",cache=unsafe -device nvme,serial=test,drive=mac,logical_block_size=$S,physical_block_size=$S,bootindex=2 \
        -virtfs local,path="$b",mount_tag=test,security_model=none -nic user,model=virtio-net-pci \
        -smbios type=1,manufacturer="Apple Inc.",product=MacBookPro15,,4 \
        -smbios type=11,value=io.systemd.credential.binary:systemd.extra-unit.test.service="$(base64 -w0 "$work/test.service")" \
        -smbios type=11,value=io.systemd.credential.binary:systemd.unit-dropin.multi-user.target="$(base64 -w0 "$work/wants.conf")" \
        -monitor unix:"$work/mon-$stage",server,nowait \
        -serial file:"$results/$stage.log" -serial file:"$results/$stage-boot.log" "$@" || echo "QEMU stopped with code $?"
    kill "$camera" 2>/dev/null || true
    cp -r "$b/results/." "$results/"; grep -aE '^(OK|FAILED|INFO) ' "$results/$stage.log" || true
    [[ -f $b/results/$stage.passed ]] || { echo "STAGE $stage DID NOT PASS"; tail -c 3000 "$results/$stage.log"; echo; echo "--- boot log"; tail -c 7000 "$results/$stage-boot.log"; return 1; }
}
# If the installation succeeded, the next stage runs anyway, so that one round shows all problems.
failed=0; run live 1800 || failed=1
[[ $(digest "$a1" $((300 * 256))) == "$efi0" ]] && echo "OK     macOS EFI is unchanged" || { echo "FAILED macOS EFI changed"; failed=1; }
[[ $(digest "$a2" $((8 * 1024 * 256))) == "$apfs0" ]] && echo "OK     APFS partition is unchanged" || { echo "FAILED APFS changed"; failed=1; }
grep -aq "^OK     installation finished" "$results/live.log" || { echo "The installation failed, so its result cannot be booted."; exit 1; }
# On a Mac the user picks "dynOS" in the Option menu. Here the installer's boot loader is hidden so that the installed system boots.
fb=$(losetup -b $S --show -f -o $((a4 * S)) --sizelimit $((1024 ** 3)) "$d"); mount "$fb" "$work/ex"
mv "$work/ex/EFI" "$work/ex/EFI-installer"; umount "$work/ex"; losetup -d "$fb"
run installed 900 || failed=1
# An image from before the updates had a place: only its first update is asked for then.
if [[ ${FIRST_UPDATE:-} == 1 ]]; then
    for s in update after; do run "first-$s" 1500 || { failed=1; break; }; done
    (( failed == 0 )) && echo "The first update works." || echo "Some tests failed."; exit $failed
fi
# Updates: one that breaks something, one that works, the way back, and what is there then
for s in breaks works undone gone; do run "update-$s" 1500 || { failed=1; break; }; done
(( failed == 0 )) || { echo "Some tests failed."; exit 1; }
echo "All virtual machine stages passed."
