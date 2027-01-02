#!/usr/bin/env bash
# Builds the dynOS ISO. Must run as root on Arch Linux (or in an Arch container).
# Usage: build/build-iso.sh full|safe
set -Eeuo pipefail
variant=${1:-full}
root=$(cd -- "$(dirname -- "$0")/.." && pwd)
work=${WORK:-/tmp/dynos}; out=${OUT:-$root/out}
# Versions are pinned so that builds can be repeated.
ARCHISO_T2=f20577d5a432616b15ee7acc9618ae3226719cb4
DYNOSHELL=v1.8.1

[[ $EUID -eq 0 ]] || { echo "Run this as root." >&2; exit 1; }
command -v pacman >/dev/null || { echo "This needs Arch Linux." >&2; exit 1; }
case $variant in
    full) kernel=linux; modules="apple-t2-bridge apple-t2-vhci-hcd t2hid"
        repo=$'[kait2en-arch]\nSigLevel = Never\nServer = https://kait2en.org/KaiT2en-Arch/x86_64' ;;
    safe) kernel=linux-t2; modules="t2bce_dma t2bce_core t2bce_vhci"
        repo=$'[arch-mact2]\nSigLevel = Never\nServer = https://github.com/NoaHimesaka1873/arch-mact2-mirror/releases/download/release' ;;
    *) echo "Variant: full or safe." >&2; exit 1 ;;
esac

pacman -Syu --noconfirm --needed archiso git grub base-devel python openssl
# Every build uses a new folder, so there are no old results to delete.
mkdir -p "$work" "$out"
p=$(mktemp -d "$work/profile-$variant.XXXX"); mk=$(mktemp -d "$work/mk-$variant.XXXX"); chmod 755 "$p" "$mk"
[[ -d $work/archiso-t2 ]] || git clone https://github.com/t2linux/archiso-t2 "$work/archiso-t2"
git -C "$work/archiso-t2" checkout -q "$ARCHISO_T2"
[[ -d $work/dynoshell ]] || git clone --depth 1 -b "$DYNOSHELL" https://github.com/falaaaaaaafel/dynoshell "$work/dynoshell"

# 1. Packages that are not in the Arch repos, built as a normal user.
local_repo=$work/repo; mkdir -p "$local_repo"
if [[ ! -f $local_repo/dynos.db ]]; then
    bash "$root/build/build-packages.sh" "$local_repo"
    repo-add -q "$local_repo/dynos.db.tar.gz" "$local_repo"/*.pkg.tar.zst
fi

# 2. The archiso profile. The boot menu comes from t2linux, which is known to work on T2 Macs.
cp -r "$work/archiso-t2/archiso/grub" "$p/grub"
quiet='quiet splash loglevel=3 vt.global_cursor_default=0' # the logo fills up (themes/dynos), Escape shows the messages
# copytoram=n: without it the 3 GB ISO is copied to RAM, and this Mac has only 8 GB. The live session's writable space is raised from 256 MB.
sed -i -e "s/linux-t2/$kernel/g" -e 's/Arch Linux install medium/dynOS/g' -e "s/ archisobasedir=/ $quiet copytoram=n cow_spacesize=1G archisobasedir=/" "$p"/grub/*.cfg
grep -q 'copytoram=n' "$p/grub/grub.cfg"
cp -r "$root/profile/airootfs" "$p/airootfs"
sed "s/@VARIANT@/$variant/" "$root/profile/profiledef.sh" > "$p/profiledef.sh"
fill_conf() { awk -v r="$repo" -v l="$1" '{ if ($0 == "@REPO_T2@") print r; else if ($0 == "@REPO_LOCAL@") print l; else print }' "$root/profile/pacman.conf"; }
fill_conf $'[dynos]\nSigLevel = Optional TrustAll\nServer = file://'"$local_repo" | sed '/^NoExtract/d' > "$p/pacman.conf" # that line is for updates of an installed dynOS
cat "$root/profile/packages-common.txt" "$root/profile/packages-$variant.txt" | grep -vE '^\s*(#|$)' | sort -u > "$p/packages.x86_64"

# 3. The kernel needs binder for Android apps. If it is missing, add the module.
db=$(mktemp -d "$work/db-$variant.XXXX"); chmod 755 "$db"; mkdir -p "$db/download"
pacman --config "$p/pacman.conf" --dbpath "$db" -Sy
pacman --config "$p/pacman.conf" --dbpath "$db" --cachedir "$db/download" -Swdd --noconfirm "$kernel-headers"
bsdtar -xOf "$(find "$db/download" -name "$kernel-headers-*.pkg.tar.*" ! -name '*.sig' | head -1)" 'usr/lib/modules/*/build/.config' > "$db/config"
required_modules=()
if grep -qE '^CONFIG_ANDROID_BINDER_IPC(_RUST)?=[ym]' "$db/config"; then
    echo "KERNEL: binder is already available in $kernel."
else
    echo "KERNEL: binder is missing in $kernel, adding binder_linux-dkms."
    echo binder_linux-dkms >> "$p/packages.x86_64"; required_modules+=(binder_linux)
fi
[[ $variant == full ]] && required_modules+=(apple-t2-bridge t2hid updates/dynos/brcmfmac updates/dynos/hci_bcm4377)

r=$p/airootfs
# Only what our key has signed, once there is a key and something signed (tools/sign-updates.sh). Until then the other list: an installed
# dynOS changes over by itself (usr/local/lib/dynos/update).
from=https://github.com/falaaaaaaafel/dynos/releases/download; takes=$'SigLevel = Optional TrustAll\nServer = '$from/updates
if [[ -s $r/usr/share/pacman/keyrings/dynos-trusted ]] && curl -fsSL -o /dev/null "$from/signed/dynos.db.sig"; then takes=$'SigLevel = Required TrustedOnly\nServer = '$from/signed; fi
fill_conf $'[dynos]\n'"$takes" > "$r/etc/pacman.conf"
printf 'VARIANT=%s\nKERNEL=%s\nVERSION="1.0 (Newton)"\n' "$variant" "$kernel" > "$r/etc/dynos-release"
sed -i "s/@MODULES@/$modules/" "$r/etc/mkinitcpio.conf.d/archiso.conf"
mkdir -p "$r/etc/mkinitcpio.d"
printf "PRESETS=('archiso')\nALL_kver='/boot/vmlinuz-%s'\narchiso_config='/etc/mkinitcpio.conf.d/archiso.conf'\narchiso_image='/boot/initramfs-%s.img'\n" "$kernel" "$kernel" > "$r/etc/mkinitcpio.d/$kernel.preset"
# What is dynOS's own goes into the package dynos-system, so that updates can bring it.
bash "$root/build/system-package.sh" "$r" "$work/dynoshell" "$local_repo"
repo-add -q "$local_repo/dynos.db.tar.gz" "$local_repo"/dynos-system-*.pkg.tar.zst
echo dynos-system >> "$p/packages.x86_64"
sed -i '/^  \["\/usr\//d' "$p/profiledef.sh"   # the package has those rights, and archiso stops at a file that is not there yet

enable_unit() { mkdir -p "$r/etc/systemd/system/$2.wants"; ln -sf "$3/${4:-$1}" "$r/etc/systemd/system/$2.wants/$1"; }
global() { mkdir -p "$r/etc/systemd/user/$2.wants"; ln -sf "/usr/lib/systemd/user/$1" "$r/etc/systemd/user/$2.wants/$1"; }
u=/usr/lib/systemd/system
for s in NetworkManager.service thermald.service avahi-daemon.service; do enable_unit "$s" multi-user.target "$u"; done
for s in pacman-init dynos-live dynos-firmware dynos-update-clean; do enable_unit "$s.service" multi-user.target /etc/systemd/system; done
enable_unit bluetooth.service bluetooth.target "$u"
enable_unit power-profiles-daemon.service graphical.target "$u"
enable_unit cups.socket sockets.target "$u"
enable_unit cups.path multi-user.target "$u"            # what waited when the computer was switched off is printed after the next start
enable_unit dynos-printer-finder.service multi-user.target "$u"
enable_unit dynos-printer-gone.service multi-user.target "$u"
enable_unit dynos-printer-network.path multi-user.target "$u"
enable_unit systemd-timesyncd.service sysinit.target "$u"
enable_unit fstrim.timer timers.target "$u"
enable_unit dynos-keys.path multi-user.target /etc/systemd/system
mkdir -p "$r/etc/systemd/user/default.target.wants"; ln -sf /etc/systemd/user/dynos-keys.path "$r/etc/systemd/user/default.target.wants/dynos-keys.path"
[[ $variant == full ]] && enable_unit dynos-wifi-driver@check.service multi-user.target /etc/systemd/system dynos-wifi-driver@.service
[[ $variant == full ]] && enable_unit dynos-power-limit.service multi-user.target /etc/systemd/system      # cool, and never held at 400 MHz
global dynos-printer-notes.path default.target
global gnome-keyring-daemon.socket sockets.target
ln -sf "$u/sddm.service" "$r/etc/systemd/system/display-manager.service"
# The aliases that "systemctl enable" creates, so that these services can also be started over D-Bus.
for x in bluez:bluetooth freedesktop.Avahi:avahi-daemon freedesktop.timesync1:systemd-timesyncd freedesktop.nm-dispatcher:NetworkManager-dispatcher; do
    ln -sf "$u/${x#*:}.service" "$r/etc/systemd/system/dbus-org.${x%%:*}.service"
done

mkarchiso -v -r -w "$mk" -o "$out" "$p" || { echo "mkarchiso failed" >&2; exit 1; }

# 4. DKMS only warns when it fails, so the contents of the ISO are checked here.
iso=$(find "$out" -name "dynos-$variant-*.iso" | sort | tail -1); contents=$(mktemp); sfs=$(mktemp -d "$work/sfs.XXXX")
bsdtar -xf "$iso" -C "$sfs" arch/x86_64/airootfs.sfs
unsquashfs -l "$sfs/arch/x86_64/airootfs.sfs" > "$contents"; missing=0
for m in "${required_modules[@]}"; do
    if grep -qE "/usr/lib/modules/.*/(${m}|${m//-/_})\.ko" "$contents"; then echo "MODULE OK: $m"; else echo "MODULE MISSING: $m" >&2; missing=1; fi
done
if (( missing )); then
    unsquashfs -cat "$sfs/arch/x86_64/airootfs.sfs" $(grep -oE 'var/lib/dkms/.*/make\.log$' "$contents") 2>/dev/null | tail -120 >&2; exit 1
fi

# 5. The boot package, so that the ISO can start from the SSD without a USB drive (see mac/prepare-installer.command).
b=$(mktemp -d "$work/boot.XXXX"); mkdir -p "$b/EFI/BOOT" "$b/dynos"
bsdtar -xf "$iso" -C "$sfs" "arch/boot/x86_64/vmlinuz-$kernel" "arch/boot/x86_64/initramfs-$kernel.img"
cp "$sfs/arch/boot/x86_64/vmlinuz-$kernel" "$b/dynos/vmlinuz"; cp "$sfs/arch/boot/x86_64/initramfs-$kernel.img" "$b/dynos/initramfs.img"
t2_options=$(grep -m1 -oE 'intel_iommu=on .*' "$p/grub/grub.cfg"); [[ -n $t2_options ]]
cat > "$b/dynos/grub.cfg" <<G
set timeout=5
set default=0
insmod all_video
insmod gfxterm
search --no-floppy --set=isodev --file /dynos.iso
if [ -n "\$isodev" ]; then
    probe --set=isouuid --fs-uuid (\$isodev)
    menuentry "Try or install dynOS" {
        linux /dynos/vmlinuz $quiet copytoram=n cow_spacesize=1G archisobasedir=arch img_dev=UUID=\$isouuid img_loop=/dynos.iso $t2_options
        initrd /dynos/initramfs.img
    }
else
    menuentry "dynos.iso was not found. Run prepare-installer.command again in macOS." { true; }
fi
menuentry "Shut down" { halt; }
G
cat > "$work/initial.cfg" <<'G'
search --no-floppy --set=root --file /dynos/grub.cfg
configfile ($root)/dynos/grub.cfg
G
grub-script-check "$b/dynos/grub.cfg"; grub-script-check "$work/initial.cfg"
# A standalone GRUB does not load part_gpt by itself; without it the partitions on the SSD are not visible.
grub-mkstandalone -O x86_64-efi --modules="part_gpt fat exfat search search_fs_file configfile" -o "$b/EFI/BOOT/BOOTX64.EFI" "boot/grub/grub.cfg=$work/initial.cfg"
grub-render-label -f /usr/share/grub/unicode.pf2 -t "Install dynOS" -o "$b/EFI/BOOT/.disk_label" || true
printf 'Install dynOS' > "$b/EFI/BOOT/.disk_label.contentDetails"
tar -C "$b" -czf "$out/dynos-$variant-boot.tar.gz" EFI dynos
( cd "$out" && sha256sum "$(basename "$iso")" "dynos-$variant-boot.tar.gz" > "dynos-$variant.sha256" )
ls -lh "$out"
