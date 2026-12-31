#!/usr/bin/env bash
# A small computer with the printing of dynOS in it (a virtual machine with Arch Linux, real systemd, udev, CUPS and Avahi), into
# which printers are plugged that computer.py imitates.   Usage (root, Arch): tests/printers/computer.sh FOLDER-WITH-THE-PACKAGE RESULTS
set -Eeuo pipefail
here=$(dirname "$(realpath "$0")"); package=$(ls "$(realpath "$1")"/dynos-printing-*.zst); mkdir -p "$2"; out=$(realpath "$2"); export LC_ALL=C.UTF-8
work=$(mktemp -d /work/printers.XXXX); trap 'chmod -R a+rX "$out"' EXIT
pacman -Syu --noconfirm --needed arch-install-scripts qemu-system-x86 e2fsprogs >/dev/null
r=$work/root; mkdir -p "$r"
wanted=$(sed -n '/^# Print and scan/,/^# iPhone/p' "$here/../../profile/packages-common.txt" | grep -vE '^#|^dynos-')
# The apps are there to look at their print dialogs, and hplip's friends because a real dynOS has them.
pacstrap -c -K -P "$r" base linux polkit python python-gobject python-pillow poppler iproute2 openssl acl usbutils $wanted \
    ttf-dejavu inter-font adwaita-icon-theme gtk3 gtk4 pyside6 sway swaybg grim wtype mako libnotify firefox chromium libreoffice-fresh imagemagick > "$out/pacstrap.log" 2>&1 || { tail -30 "$out/pacstrap.log"; exit 1; }
cp "$package" "$r/root/package.pkg.tar.zst"; arch-chroot "$r" pacman -U --noconfirm /root/package.pkg.tar.zst > "$out/install.log" 2>&1 || { tail "$out/install.log"; exit 1; }
# The same units that build/build-iso.sh switches on, read from there, so that the test cannot know better than the image.
units=$(sed -nE 's/^enable_unit ((cups|dynos-printer)[^ ]*) .*/\1/p' "$here/../../build/build-iso.sh"); arch-chroot "$r" systemctl enable avahi-daemon $units
arch-chroot "$r" systemctl --global enable $(sed -nE 's/^global (dynos-printer[^ ]*) .*/\1/p' "$here/../../build/build-iso.sh")
sed -i 's/^hosts:.*/hosts: mymachines mdns_minimal [NOTFOUND=return] resolve [!UNAVAIL=return] files myhostname dns/' "$r/etc/nsswitch.conf"
echo printers > "$r/etc/hostname"; echo 'LANG=C.UTF-8' > "$r/etc/locale.conf"; ln -sf /usr/share/zoneinfo/Asia/Jakarta "$r/etc/localtime"
arch-chroot "$r" useradd -m -G wheel,lp,users tester; arch-chroot "$r" useradd -m -G users guest; arch-chroot "$r" useradd -m -g nobody stranger
mkdir -p "$r/etc/systemd/system/getty@tty1.service.d" "$r/etc/systemd/network"
printf '[Service]\nExecStart=\nExecStart=-/usr/bin/agetty --autologin tester --noclear %%I $TERM\n' > "$r/etc/systemd/system/getty@tty1.service.d/login.conf"
printf '[Match]\nName=en* eth*\n[Network]\nDHCP=yes\nMulticastDNS=no\n' > "$r/etc/systemd/network/wire.network"; arch-chroot "$r" systemctl enable systemd-networkd systemd-resolved
mkdir -p "$r/etc/systemd/resolved.conf.d"; printf '[Resolve]\nMulticastDNS=no\nLLMNR=no\n' > "$r/etc/systemd/resolved.conf.d/quiet.conf"
cat > "$r/etc/systemd/system/test.service" <<'U'
[Unit]
Description=Test of the printers
After=multi-user.target
[Service]
Type=oneshot
ExecStart=/bin/bash -c 'modprobe 9pnet_virtio; mkdir -p /run/test; mount -t 9p -o trans=virtio,version=9p2000.L test /run/test && python3 -u /run/test/computer.py > /run/test/results/log.txt 2>&1; journalctl -b --no-pager > /run/test/results/journal.txt; sync; systemctl poweroff --force --force'
TimeoutStartSec=50min
[Install]
WantedBy=multi-user.target
U
arch-chroot "$r" systemctl enable test.service
rm -rf "$r"/var/cache/pacman/pkg/* "$r"/usr/share/{man,doc}; du -sh "$r" | cut -f1
cp "$r/boot/vmlinuz-linux" "$work/kernel"; share=$out/share; mkdir -p "$share/results"; cp "$here"/*.py "$here"/*.tsv "$share/"; chmod -R a+rwX "$share"
truncate -s 14G "$work/disk"; mkfs.ext4 -q -d "$r" "$work/disk"; rm -rf "$r"
[[ -e /dev/kvm ]] && kvm=(-enable-kvm -cpu host) || kvm=(-cpu max)
# The last part of the test lets the machine sleep. If it does not wake up it is switched off: everything else has been written by then.
( while sleep 10; do ! grep -q '^DONE' "$share/results/result.txt" 2>/dev/null || { sleep 200; pkill qemu-system; break; }; done ) &
timeout 3000 qemu-system-x86_64 -machine q35 "${kvm[@]}" -m 7G -smp 4 -display none -serial "file:$out/serial.txt" -no-reboot -kernel "$work/kernel" \
    -append "root=/dev/vda rw console=ttyS0 systemd.show_status=0 quiet" -drive "file=$work/disk,if=virtio,format=raw,cache=unsafe" \
    -virtfs "local,path=$share,mount_tag=test,security_model=mapped-xattr" -nic user,model=virtio-net-pci || echo "the virtual machine ended with $?"
grep -aoE "(OK    |FAILED|INFO  ) [^=]*(slept|sleep|the one in the network).*" "$out/serial.txt" | tr -d "\r" >> "$share/results/result.txt"
mv "$share/results/"* "$out/"; rm -rf "$share"; cat "$out/result.txt" 2>/dev/null || { echo "no result"; tail -40 "$out/serial.txt"; exit 1; }
! grep -q '^FAILED' "$out/result.txt" && grep -q '^DONE' "$out/result.txt"
