#!/usr/bin/env bash
# Membangun ISO DynOS. Harus dijalankan sebagai root di Arch Linux (atau container Arch).
# Pakai: build/build-iso.sh fitur|aman
set -Eeuo pipefail
varian=${1:-fitur}
akar=$(cd -- "$(dirname -- "$0")/.." && pwd)
kerja=${KERJA:-/tmp/dynos}; keluar=${KELUAR:-$akar/out}
# Versi dikunci supaya hasil build bisa diulang.
ARCHISO_T2=f20577d5a432616b15ee7acc9618ae3226719cb4
DYNOSHELL=v1.8.1

[[ $EUID -eq 0 ]] || { echo "Jalankan sebagai root." >&2; exit 1; }
command -v pacman >/dev/null || { echo "Butuh Arch Linux." >&2; exit 1; }
case $varian in
    fitur) kernel=linux; modul="apple-t2-bridge apple-t2-vhci-hcd t2hid"
        repo=$'[kait2en-arch]\nSigLevel = Never\nServer = https://kait2en.org/KaiT2en-Arch/x86_64' ;;
    aman) kernel=linux-t2; modul="t2bce_dma t2bce_core t2bce_vhci"
        repo=$'[arch-mact2]\nSigLevel = Never\nServer = https://github.com/NoaHimesaka1873/arch-mact2-mirror/releases/download/release' ;;
    *) echo "Varian: fitur atau aman." >&2; exit 1 ;;
esac

pacman -Syu --noconfirm --needed archiso git grub base-devel
# Setiap build memakai folder baru, jadi tidak ada hasil lama yang perlu dihapus.
mkdir -p "$kerja" "$keluar"
p=$(mktemp -d "$kerja/profil-$varian.XXXX"); mk=$(mktemp -d "$kerja/mk-$varian.XXXX"); chmod 755 "$p" "$mk"
[[ -d $kerja/archiso-t2 ]] || git clone https://github.com/t2linux/archiso-t2 "$kerja/archiso-t2"
git -C "$kerja/archiso-t2" checkout -q "$ARCHISO_T2"
[[ -d $kerja/dynoshell ]] || git clone --depth 1 -b "$DYNOSHELL" https://github.com/falaaaaaaafel/dynoshell "$kerja/dynoshell"

# 1. Paket yang tidak ada di repo Arch, dibangun sebagai pengguna biasa.
lokal=$kerja/repo; mkdir -p "$lokal"
if [[ ! -f $lokal/dynos.db ]]; then
    id pembangun >/dev/null 2>&1 || useradd -m pembangun
    echo 'pembangun ALL=(root) NOPASSWD: /usr/bin/pacman' > /etc/sudoers.d/pembangun
    for d in uxplay tether-bin phoneuse binder_linux-dkms; do
        b=$(mktemp -d /home/pembangun/paket.XXXX); cp "$akar/paket/$d/PKGBUILD" "$b/"; chown -R pembangun: "$b"
        opsi=(-d --noconfirm); [[ $d == uxplay ]] && opsi=(-s --noconfirm)   # hanya uxplay yang dikompilasi
        ( cd "$b" && sudo -u pembangun makepkg "${opsi[@]}" )
        cp "$b"/*.pkg.tar.zst "$lokal/"
    done
    repo-add -q "$lokal/dynos.db.tar.gz" "$lokal"/*.pkg.tar.zst
fi

# 2. Profil archiso. Menu boot memakai milik t2linux, yang sudah dikenal jalan di Mac T2.
cp -r "$kerja/archiso-t2/archiso/grub" "$p/grub"
# copytoram=n: tanpa ini 3 GB isi ISO disalin ke RAM, padahal RAM Mac ini hanya 8 GB. Ruang tulis sesi live dinaikkan dari 256 MB.
sed -i -e "s/linux-t2/$kernel/g" -e 's/Arch Linux install medium/DynOS/g' -e 's/ archisobasedir=/ copytoram=n cow_spacesize=1G archisobasedir=/' "$p"/grub/*.cfg
grep -q 'copytoram=n' "$p/grub/grub.cfg"
cp -r "$akar/profile/airootfs" "$p/airootfs"
sed "s/@VARIAN@/$varian/" "$akar/profile/profiledef.sh" > "$p/profiledef.sh"
isi_conf() { awk -v r="$repo" -v l="$1" '{ if ($0 == "@REPO_T2@") print r; else if ($0 == "@REPO_LOKAL@") print l; else print }' "$akar/profile/pacman.conf"; }
isi_conf $'[dynos]\nSigLevel = Optional TrustAll\nServer = file://'"$lokal" > "$p/pacman.conf"
cat "$akar/profile/paket-umum.txt" "$akar/profile/paket-$varian.txt" | grep -vE '^\s*(#|$)' | sort -u > "$p/packages.x86_64"

# 3. Kernel harus punya binder untuk aplikasi Android. Kalau belum ada, tambahkan modulnya.
db=$(mktemp -d "$kerja/db-$varian.XXXX"); chmod 755 "$db"; mkdir -p "$db/unduh"
pacman --config "$p/pacman.conf" --dbpath "$db" -Sy
pacman --config "$p/pacman.conf" --dbpath "$db" --cachedir "$db/unduh" -Swdd --noconfirm "$kernel-headers"
bsdtar -xOf "$(find "$db/unduh" -name "$kernel-headers-*.pkg.tar.*" ! -name '*.sig' | head -1)" 'usr/lib/modules/*/build/.config' > "$db/config"
modul_wajib=(v4l2loopback)
if grep -qE '^CONFIG_ANDROID_BINDER_IPC(_RUST)?=[ym]' "$db/config"; then
    echo "KERNEL: binder sudah tersedia di $kernel."
else
    echo "KERNEL: binder belum ada di $kernel, menambahkan binder_linux-dkms."
    echo binder_linux-dkms >> "$p/packages.x86_64"; modul_wajib+=(binder_linux)
fi
[[ $varian == fitur ]] && modul_wajib+=(apple-t2-bridge t2hid)

r=$p/airootfs
isi_conf "" > "$r/etc/pacman.conf"
printf 'VARIAN=%s\nKERNEL=%s\n' "$varian" "$kernel" > "$r/etc/dynos-release"
sed -i "s/@MODUL@/$modul/" "$r/etc/mkinitcpio.conf.d/archiso.conf"
mkdir -p "$r/etc/mkinitcpio.d"
printf "PRESETS=('archiso')\nALL_kver='/boot/vmlinuz-%s'\narchiso_config='/etc/mkinitcpio.conf.d/archiso.conf'\narchiso_image='/boot/initramfs-%s.img'\n" "$kernel" "$kernel" > "$r/etc/mkinitcpio.d/$kernel.preset"
mkdir -p "$r/usr/share/dynos/dynoshell"
git -C "$kerja/dynoshell" archive HEAD | tar -xf - -C "$r/usr/share/dynos/dynoshell"

aktif() { mkdir -p "$r/etc/systemd/system/$2.wants"; ln -sf "$3/${4:-$1}" "$r/etc/systemd/system/$2.wants/$1"; }
global() { mkdir -p "$r/etc/systemd/user/$2.wants"; ln -sf "/usr/lib/systemd/user/$1" "$r/etc/systemd/user/$2.wants/$1"; }
u=/usr/lib/systemd/system
for s in NetworkManager.service thermald.service avahi-daemon.service; do aktif "$s" multi-user.target "$u"; done
for s in pacman-init dynos-live dynos-firmware; do aktif "$s.service" multi-user.target /etc/systemd/system; done
aktif bluetooth.service bluetooth.target "$u"
aktif tether-btclass@hci0.service bluetooth.service "$u" tether-btclass@.service
aktif power-profiles-daemon.service graphical.target "$u"
aktif cups.socket sockets.target "$u"
aktif systemd-timesyncd.service sysinit.target "$u"
aktif fstrim.timer timers.target "$u"
global tetherd.service default.target
global gnome-keyring-daemon.socket sockets.target
ln -sf "$u/sddm.service" "$r/etc/systemd/system/display-manager.service"
# Nama lain yang dibuat "systemctl enable", supaya layanan ini juga bisa dipanggil lewat D-Bus.
for x in bluez:bluetooth freedesktop.Avahi:avahi-daemon freedesktop.timesync1:systemd-timesyncd freedesktop.nm-dispatcher:NetworkManager-dispatcher; do
    ln -sf "$u/${x#*:}.service" "$r/etc/systemd/system/dbus-org.${x%%:*}.service"
done

mkarchiso -v -r -w "$mk" -o "$keluar" "$p" || { echo "mkarchiso gagal" >&2; exit 1; }

# 4. DKMS hanya memberi peringatan bila gagal, jadi isi ISO diperiksa di sini.
iso=$(find "$keluar" -name "dynos-$varian-*.iso" | sort | tail -1); isi=$(mktemp); sfs=$(mktemp -d "$kerja/sfs.XXXX")
bsdtar -xf "$iso" -C "$sfs" arch/x86_64/airootfs.sfs
unsquashfs -l "$sfs/arch/x86_64/airootfs.sfs" > "$isi"; kurang=0
for m in "${modul_wajib[@]}"; do
    if grep -qE "/usr/lib/modules/.*/(${m}|${m//-/_})\.ko" "$isi"; then echo "MODUL OK: $m"; else echo "MODUL HILANG: $m" >&2; kurang=1; fi
done
if (( kurang )); then
    unsquashfs -cat "$sfs/arch/x86_64/airootfs.sfs" $(grep -oE 'var/lib/dkms/.*/make\.log$' "$isi") 2>/dev/null | tail -120 >&2; exit 1
fi

# 5. Paket boot, supaya ISO bisa dinyalakan dari SSD tanpa USB (lihat mac/siapkan-installer.command).
b=$(mktemp -d "$kerja/boot.XXXX"); mkdir -p "$b/EFI/BOOT" "$b/dynos"
bsdtar -xf "$iso" -C "$sfs" "arch/boot/x86_64/vmlinuz-$kernel" "arch/boot/x86_64/initramfs-$kernel.img"
cp "$sfs/arch/boot/x86_64/vmlinuz-$kernel" "$b/dynos/vmlinuz"; cp "$sfs/arch/boot/x86_64/initramfs-$kernel.img" "$b/dynos/initramfs.img"
opsi_t2=$(grep -m1 -oE 'intel_iommu=on .*' "$p/grub/grub.cfg"); [[ -n $opsi_t2 ]]
cat > "$b/dynos/grub.cfg" <<G
set timeout=5
set default=0
insmod all_video
insmod gfxterm
search --no-floppy --set=isodev --file /dynos.iso
if [ -n "\$isodev" ]; then
    probe --set=isouuid --fs-uuid (\$isodev)
    menuentry "Coba atau pasang DynOS" {
        linux /dynos/vmlinuz copytoram=n cow_spacesize=1G archisobasedir=arch img_dev=UUID=\$isouuid img_loop=/dynos.iso $opsi_t2
        initrd /dynos/initramfs.img
    }
else
    menuentry "dynos.iso tidak ditemukan. Jalankan lagi siapkan-installer.command di macOS." { true; }
fi
menuentry "Matikan Mac" { halt; }
G
cat > "$kerja/awal.cfg" <<'G'
search --no-floppy --set=root --file /dynos/grub.cfg
configfile ($root)/dynos/grub.cfg
G
grub-script-check "$b/dynos/grub.cfg"; grub-script-check "$kerja/awal.cfg"
# part_gpt tidak dimuat otomatis oleh GRUB mandiri; tanpanya partisi di SSD tidak terlihat.
grub-mkstandalone -O x86_64-efi --modules="part_gpt fat exfat search search_fs_file configfile" -o "$b/EFI/BOOT/BOOTX64.EFI" "boot/grub/grub.cfg=$kerja/awal.cfg"
grub-render-label -f /usr/share/grub/unicode.pf2 -t "Pasang DynOS" -o "$b/EFI/BOOT/.disk_label" || true
printf 'Pasang DynOS' > "$b/EFI/BOOT/.disk_label.contentDetails"
tar -C "$b" -czf "$keluar/dynos-$varian-boot.tar.gz" EFI dynos
( cd "$keluar" && sha256sum "$(basename "$iso")" "dynos-$varian-boot.tar.gz" > "dynos-$varian.sha256" )
ls -lh "$keluar"
