#!/usr/bin/env bash
# Menyalakan ISO di mesin virtual, memasang DynOS ke tiruan disk Mac ini, lalu menyalakan hasilnya.
# Pakai (root, Arch): tests/uji-qemu.sh out/dynos-fitur-*.iso   (butuh dynos-fitur-boot.tar.gz di folder yang sama)
# Yang TIDAK bisa diuji di sini: Wi-Fi, Bluetooth, Touch ID, Touch Bar, suara, kamera, sleep.
set -Eeuo pipefail
iso=$(realpath "$1"); boot=$(echo "$(dirname "$iso")"/dynos-*-boot.tar.gz); [[ -f $boot ]]; sini=$(cd -- "$(dirname -- "$0")" && pwd)
dasar=${KERJA:-/tmp/dynos}; mkdir -p "$dasar"; kerja=$(mktemp -d "$dasar/uji.XXXX")
hasil=${HASIL:-$PWD/hasil-uji}; mkdir -p "$hasil"
trap 'chmod -R a+rX "$hasil"' EXIT    # catatan pemasangan hanya bisa dibaca root; tanpa ini gagal diunggah
pacman -S --noconfirm --needed qemu-system-x86 qemu-hw-display-virtio-gpu qemu-hw-display-virtio-vga edk2-ovmf gptfdisk dosfstools exfatprogs mtools socat >/dev/null
[[ -e /dev/kvm ]] && kvm=(-enable-kvm -cpu host) || kvm=(-cpu max)

# Disk tiruan: sektor 4096 seperti SSD Apple. EFI berisi folder APPLE, APFS palsu, exFAT berisi dynos.iso,
# FAT32 berisi bootloader installer, sisanya kosong. Susunannya sama dengan hasil mac/siapkan-installer.command.
d=$kerja/mac.img; S=4096; truncate -s 100G "$d"
loop=$(losetup -b $S --show -f "$d")
sgdisk -n 1:0:+300M -t 1:ef00 -c 1:"EFI System Partition" -n 2:0:+8G -t 2:7C3457EF-0000-11AA-AA11-00306543ECAC \
       -n 3:0:+12G -t 3:0700 -c 3:UNTITLED -n 4:0:+1G -t 4:0700 -c 4:DYNOSBOOT "$loop" >/dev/null
awal() { sgdisk -i "$1" "$loop" | sed -nE 's/^First sector: ([0-9]+).*/\1/p'; }
a1=$(awal 1); a2=$(awal 2); a3=$(awal 3); a4=$(awal 4)
truncate -s 300M "$kerja/efi.img"; mkfs.fat -F 32 -S $S -s 1 -n EFI "$kerja/efi.img" >/dev/null
echo asli > "$kerja/penanda"; mmd -i "$kerja/efi.img" ::EFI ::EFI/APPLE; mcopy -i "$kerja/efi.img" "$kerja/penanda" ::EFI/APPLE/penanda
dd if="$kerja/efi.img" of="$loop" bs=$S seek="$a1" conv=notrunc status=none
dd if=/dev/urandom of="$loop" bs=$S count=16384 seek="$a2" conv=notrunc iflag=fullblock status=none
sync; losetup -d "$loop"
ex=$(losetup -b $S --show -f -o $((a3 * S)) --sizelimit $((12 * 1024 ** 3)) "$d"); mkfs.exfat -L UNTITLED "$ex" >/dev/null
mkdir -p "$kerja/ex"; mount "$ex" "$kerja/ex"; mkdir "$kerja/ex/dynos-firmware"
echo tiruan > "$kerja/ex/dynos-firmware/brcmfmac4377b3-pcie.apple,formosa.bin"; ( cd "$kerja/ex/dynos-firmware" && sha256sum brcm* > SHA256SUMS )
cp "$iso" "$kerja/ex/dynos.iso"; umount "$kerja/ex"; losetup -d "$ex"
fb=$(losetup -b $S --show -f -o $((a4 * S)) --sizelimit $((1024 ** 3)) "$d"); mkfs.fat -F 32 -S $S -n DYNOSBOOT "$fb" >/dev/null
mount "$fb" "$kerja/ex"; tar -C "$kerja/ex" --no-same-owner -xzf "$boot"
c=$kerja/ex/dynos/grub.cfg; sed -i -E 's/^( *linux .*)/\1 console=tty0 console=ttyS1,115200/' "$c"    # catatan menyala ke port serial kedua
grep -q copytoram "$c" || { echo "INFO   ISO lama tanpa copytoram=n, ditambahkan untuk uji ini"; sed -i -E 's/^( *linux .*)/\1 copytoram=n cow_spacesize=1G systemd.firstboot=no systemd.mask=systemd-firstboot.service systemd.mask=systemd-homed-firstboot.service systemd.mask=systemd-networkd-wait-online.service/' "$c"; }
umount "$kerja/ex"; losetup -d "$fb"
sidik() { dd if="$d" bs=$S skip="$1" count="$2" status=none | sha256sum | cut -c1-64; }
efi0=$(sidik "$a1" $((300 * 256))); apfs0=$(sidik "$a2" $((8 * 1024 * 256)))

# Skrip uji dimasukkan lewat kredensial systemd (SMBIOS tipe 11; nama fw_cfg dibatasi 55 karakter), jadi ISO tidak berisi pintu belakang apa pun.
cat > "$kerja/uji.service" <<'U'
[Unit]
Description=Uji DynOS
After=multi-user.target
[Service]
Type=oneshot
StandardOutput=tty
StandardError=tty
TTYPath=/dev/ttyS0
ExecStart=/bin/bash -c 'mkdir -p /run/uji; modprobe 9pnet_virtio; mount -t 9p -o trans=virtio,version=9p2000.L uji /run/uji && bash /run/uji/$$(cat /run/uji/tahap).sh; sync; systemctl poweroff'
U
printf '[Unit]\nWants=uji.service\n' > "$kerja/mau.conf"
jalan() {  # tahap, batas detik, opsi QEMU tambahan
    local tahap=$1 batas=$2 b; shift 2
    b=$kerja/bagi-$tahap; mkdir -p "$b/hasil"; cp "$sini"/qemu/*.sh "$b/"; echo "$tahap" > "$b/tahap"; chmod -R a+rwX "$b"
    cp /usr/share/edk2/x64/OVMF_VARS.4m.fd "$kerja/vars-$tahap.fd"    # NVRAM kosong: harus bisa menyala tanpa catatan boot
    echo "=== Tahap: $tahap"
    # Foto layar tiap 30 detik. Bila skrip uji belum mulai setelah 6 menit, mesin dimatikan: menunggu lebih lama tidak menambah informasi.
    ( monitor() { echo "$1" | socat -t2 - "unix-connect:$kerja/mon-$tahap"; }
      for i in {01..80}; do sleep 28; monitor "screendump $hasil/layar-$tahap-$i.png -f png" > "$kerja/mon.txt" 2>&1 || cat "$kerja/mon.txt"
          [[ $i == 12 ]] && ! grep -aq '^INFO ' "$hasil/$tahap.log" && { echo "Skrip uji belum mulai setelah 6 menit."; monitor quit >/dev/null; }; done ) & local pemotret=$!
    timeout "$batas" qemu-system-x86_64 -machine q35 "${kvm[@]}" -m 8G -smp 2 -display none -device virtio-vga,xres=2560,yres=1600 \
        -drive if=pflash,format=raw,readonly=on,file=/usr/share/edk2/x64/OVMF_CODE.4m.fd -drive if=pflash,format=raw,file="$kerja/vars-$tahap.fd" \
        -drive if=none,id=mac,format=raw,file="$d",cache=unsafe -device nvme,serial=uji,drive=mac,logical_block_size=$S,physical_block_size=$S,bootindex=2 \
        -virtfs local,path="$b",mount_tag=uji,security_model=none -nic user,model=virtio-net-pci \
        -smbios type=1,manufacturer="Apple Inc.",product=MacBookPro15,,4 \
        -smbios type=11,value=io.systemd.credential.binary:systemd.extra-unit.uji.service="$(base64 -w0 "$kerja/uji.service")" \
        -smbios type=11,value=io.systemd.credential.binary:systemd.unit-dropin.multi-user.target="$(base64 -w0 "$kerja/mau.conf")" \
        -monitor unix:"$kerja/mon-$tahap",server,nowait \
        -serial file:"$hasil/$tahap.log" -serial file:"$hasil/$tahap-menyala.log" "$@" || echo "QEMU berhenti dengan kode $?"
    kill "$pemotret" 2>/dev/null || true
    cp -r "$b/hasil/." "$hasil/"; grep -aE '^(OK|GAGAL|INFO) ' "$hasil/$tahap.log" || true
    [[ -f $b/hasil/$tahap.lulus ]] || { echo "TAHAP $tahap TIDAK LULUS"; tail -c 3000 "$hasil/$tahap.log"; echo; echo "--- catatan menyala"; tail -c 7000 "$hasil/$tahap-menyala.log"; return 1; }
}
# Tahap berikutnya tetap dijalankan bila pemasangan berhasil, supaya satu putaran menunjukkan semua masalah.
g=0; jalan live 1800 || g=1
[[ $(sidik "$a1" $((300 * 256))) == "$efi0" ]] && echo "OK     EFI macOS tidak berubah" || { echo "GAGAL  EFI macOS berubah"; g=1; }
[[ $(sidik "$a2" $((8 * 1024 * 256))) == "$apfs0" ]] && echo "OK     partisi APFS tidak berubah" || { echo "GAGAL  APFS berubah"; g=1; }
grep -aq "^OK     pemasangan selesai" "$hasil/live.log" || { echo "Pemasangan gagal, jadi hasilnya tidak bisa dinyalakan."; exit 1; }
# Di Mac, pengguna memilih "DynOS" di menu Option. Di sini bootloader installer disembunyikan supaya yang menyala hasil pemasangan.
fb=$(losetup -b $S --show -f -o $((a4 * S)) --sizelimit $((1024 ** 3)) "$d"); mount "$fb" "$kerja/ex"
mv "$kerja/ex/EFI" "$kerja/ex/EFI-installer"; umount "$kerja/ex"; losetup -d "$fb"
jalan terpasang 900 || g=1
(( g == 0 )) || { echo "Ada uji yang gagal."; exit 1; }
echo "Semua tahap mesin virtual lulus."
