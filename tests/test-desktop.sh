#!/usr/bin/env bash
# The desktop of this checkout in the live session of a finished ISO: a look at the menus in the island, the Dock, Mission Control,
# shortcuts and glass in minutes, without building an ISO. The keys come from QEMU, as from a real keyboard.
# PARTS: some of desktop, apps, fingers, essentials (tests/qemu/desktop.sh); all of them without it.
# PARTS=windows, android or mac: instead of the desktop itself, apps from elsewhere on it (tests/apps).
# Usage (root, Arch): tests/test-desktop.sh ISO [PACKAGE...]   (needs dynos-*-boot.tar.gz next to the ISO)
set -Eeuo pipefail
iso=$(realpath "$1"); shift; here=$(cd -- "$(dirname -- "$0")" && pwd); root=$(dirname "$here")
boot=$(echo "$(dirname "$iso")"/dynos-*-boot.tar.gz); [[ -f $boot ]]
base=${WORK:-/tmp/dynos}; mkdir -p "$base"; work=$(mktemp -d "$base/desktop.XXXX")
results=${RESULTS:-$PWD/test-results}; mkdir -p "$results"
trap 'chmod -R a+rX "$results"' EXIT
pacman -S --noconfirm --needed qemu-system-x86 qemu-hw-display-virtio-gpu qemu-hw-display-virtio-vga socat git patch python dosfstools mtools openssl >/dev/null
[[ -e /dev/kvm ]] && kvm=(-enable-kvm -cpu host) || kvm=(-cpu max)

# Apps from elsewhere need room. The live session writes to memory, so it gets a disk for the system and one for the home folders.
room=(cow_spacesize=3G); disks=(); limit=2400; elsewhere=; [[ ${PARTS:-} =~ ^(windows|android|mac)$ ]] && elsewhere=$PARTS
if [[ -n $elsewhere ]]; then
    pacman -S --noconfirm --needed e2fsprogs base-devel >/dev/null; limit=6600; room=(cow_label=DYNOSCOW)
    truncate -s 30G "$work/system.img"; mkfs.ext4 -q -L DYNOSCOW "$work/system.img"; truncate -s 40G "$work/home.img"
    disks=(-drive "file=$work/system.img,format=raw,if=virtio,cache=unsafe" -drive "file=$work/home.img,format=raw,if=virtio,cache=unsafe")
fi

b=$work/share; mkdir -p "$b/results" "$b/keys" "$b/new/usr/share" "$b/new/etc" "$b/packages"
cp "$here"/qemu/*.sh "$here"/qemu/*.py "$b/"; for p in "$@"; do cp "$p" "$b/packages/"; done
cp -r "$root/profile/airootfs/usr/." "$b/new/usr/"; cp -r "$root/profile/airootfs/etc/systemd" "$root/profile/airootfs/etc/"{firefox,fonts,xdg,pacman.d,locale.conf,locale.gen} "$b/new/etc/"
chmod 755 "$b/new/usr/local/bin"/* "$b/new/usr/local/lib/dynos"/*
git clone -q --depth 1 -b "$(sed -n 's/^DYNOSHELL=//p' "$root/build/build-iso.sh")" https://github.com/falaaaaaaafel/dynoshell "$work/dynoshell"
bash "$root/build/desktop-parts.sh" "$work/dynoshell" "$b/new/usr/share/dynos"
python3 "$root/build/make-labels.py" "$b/new"; python3 "$root/build/make-extension.py" "$b/new"
[[ -z ${PARTS:-} ]] || echo "$PARTS" > "$b/parts"
if [[ -n $elsewhere ]]; then
    cp -r "$here/apps" "$b/apps"; mkdir -p "$b/files"; bash "$here/apps/fetch.sh" "$elsewhere" "$b/files" "$root/profile/airootfs/usr/share/dynos"
    p=(windows); [[ $elsewhere == android ]] && p+=(apklayer); bash "$root/build/build-packages.sh" "$b/packages" "${p[@]}"
fi
chmod -R a+rwX "$b"

truncate -s 64M "$work/stick.img"; mkfs.fat -n NEWTON "$work/stick.img" >/dev/null; echo "It falls." > "$work/Apple.txt"; mcopy -i "$work/stick.img" "$work/Apple.txt" ::

mkdir "$work/boot"; tar -C "$work/boot" -xzf "$boot"
options=$(grep -m1 -oE 'intel_iommu=on .*' "$work/boot/dynos/grub.cfg")
cat > "$work/test.service" <<'U'
[Unit]
Description=dynOS desktop test
After=multi-user.target
[Service]
Type=oneshot
StandardOutput=tty
StandardError=tty
TTYPath=/dev/ttyS0
ExecStart=/bin/bash -c 'mkdir -p /run/test; modprobe 9pnet_virtio; mount -t 9p -o trans=virtio,version=9p2000.L test /run/test && bash /run/test/desktop.sh; sync; systemctl poweroff'
U
printf '[Unit]\nWants=test.service\n' > "$work/wants.conf"
# What the test in the machine writes to keys/ is typed on the machine's keyboard.
( while sleep 0.2; do for k in "$b"/keys/*.key; do [[ -f $k ]] || continue
      while read -r line; do echo "$line"; sleep 0.15; done < "$k" | socat -t1 - "unix-connect:$work/monitor" >/dev/null 2>&1 || true; rm -f "$k"; done; done ) & typist=$!
timeout $limit qemu-system-x86_64 -machine q35 "${kvm[@]}" -m 7G -smp "$(nproc)" -display none -device virtio-vga,xres=2560,yres=1600 \
    -kernel "$work/boot/dynos/vmlinuz" -initrd "$work/boot/dynos/initramfs.img" \
    -append "copytoram=n ${room[*]} archisobasedir=arch archisodevice=/dev/sr0 $options console=tty0 console=ttyS1,115200" \
    -cdrom "$iso" "${disks[@]}" -virtfs local,path="$b",mount_tag=test,security_model=none -nic user,model=virtio-net-pci \
    -smbios type=11,value=io.systemd.credential.binary:systemd.extra-unit.test.service="$(base64 -w0 "$work/test.service")" \
    -smbios type=11,value=io.systemd.credential.binary:systemd.unit-dropin.multi-user.target="$(base64 -w0 "$work/wants.conf")" \
    -device qemu-xhci,id=usb -blockdev driver=raw,node-name=stick,file.driver=file,file.filename="$work/stick.img" \
    -monitor unix:"$work/monitor",server,nowait -serial file:"$results/desktop.log" -serial file:"$results/desktop-boot.log" || echo "QEMU stopped with code $?"
kill "$typist" 2>/dev/null || true
cp -r "$b/results/." "$results/"; grep -aE '^(OK|FAILED|INFO) ' "$results/desktop.log" || true
[[ -f $b/results/desktop.passed ]] || { echo "The desktop did not pass."; tail -c 3000 "$results/desktop.log"; tail -c 3000 "$results/desktop-boot.log"; exit 1; }
