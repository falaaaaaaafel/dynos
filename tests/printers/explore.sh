#!/usr/bin/env bash
# Temporary: facts about the packages. Not kept.
set -uo pipefail
out=$1; mkdir -p "$out"; export LC_ALL=C.UTF-8
pacman -Syu --noconfirm --needed git jq base-devel > "$out/pacman.log" 2>&1
P="cups cups-filters cups-browsed libcupsfilters libppd cups-pk-helper gutenprint foomatic-db foomatic-db-engine foomatic-db-ppds foomatic-db-nonfree foomatic-db-nonfree-ppds foomatic-db-gutenprint-ppds hplip ipp-usb sane sane-airscan system-config-printer simple-scan python-pycups lprint pappl avahi ghostscript libusb linux-headers usbip libpaper"
pacman -S --noconfirm --needed $P >> "$out/pacman.log" 2>&1 || tail -20 "$out/pacman.log"
mkdir -p "$out/files"; for p in $P; do [[ $p == linux-headers ]] || pacman -Qlq $p > "$out/files/$p"; done
grep -E 'DUMMY_HCD|USBIP|GADGET|CONFIGFS_F|F_PRINTER|F_FS|FUNCTIONFS|G_PRINTER|USB_PRINTER|9P|VIRTIO_(NET|BLK|PCI)|OVERLAY|EXT4_FS=' /usr/lib/modules/*/build/.config > "$out/kernel.txt"
mkdir -p "$out/etc"; for f in /etc/cups /usr/share/cups/usb /usr/lib/systemd/system/cups* /usr/lib/systemd/system/ipp-usb* /usr/lib/udev/rules.d/*{ipp,sane,hp,printer,99-,56}* /etc/ipp-usb /usr/share/ipp-usb /etc/hp /etc/sane.d /etc/avahi /usr/share/polkit-1/actions/*cups* /usr/lib/sysusers.d/*cups* /usr/lib/tmpfiles.d/*cups* /etc/xdg/autostart /usr/lib/systemd/system/*printer* /usr/share/dbus-1/system-services /etc/pam.d/cups /usr/share/system-config-printer /usr/lib/udev/udev-* /usr/lib/python3*/site-packages/cupshelpers /usr/share/cups/drv /usr/share/cups/mime /usr/lib/systemd/system-preset; do [[ -e $f ]] && { mkdir -p "$out/etc/$(dirname "$f")"; cp -r "$f" "$out/etc/$(dirname "$f")/"; }; done 2>/dev/null
ls -la /usr/lib/cups/* > "$out/cups-lib.txt"
# what each driver lists, and how long that takes
mkdir -p "$out/drivers"; for d in /usr/lib/cups/driver/*; do s=$(date +%s%N); "$d" list > "$out/drivers/$(basename "$d").txt" 2> "$out/drivers/$(basename "$d").err"; echo "$(basename "$d") $(( ($(date +%s%N) - s) / 1000000 )) ms $(wc -l < "$out/drivers/$(basename "$d").txt")"; done | tee "$out/drivers/time.txt"
du -sh /usr/share/ppd/* /usr/share/cups/* /usr/share/foomatic/* /usr/share/foomatic/db/* /usr/share/foomatic/db/source/* /usr/share/hplip /usr/share/gutenprint /usr/lib/gutenprint /usr/share/sane > "$out/size.txt" 2>&1
# licences and post-install texts
for p in $P; do ls -d /usr/share/licenses/$p/* 2>/dev/null; done > "$out/licences.txt"
for p in cups hplip sane ipp-usb gutenprint foomatic-db foomatic-db-engine cups-pk-helper; do echo "=== $p"; cat /var/lib/pacman/local/$p-[0-9]*/install 2>/dev/null; done > "$out/install-scripts.txt"
# AUR
mkdir -p "$out/aur"; for q in printer cups scanner; do curl -fsS "https://aur.archlinux.org/rpc/v5/search/$q?by=name-desc" | jq -r '.results[] | [.Name, .Version, .NumVotes, (.Popularity|tostring), .Description, .URL] | @tsv'; done | sort -u > "$out/aur/search.tsv"
useradd -m builder
for a in splix brlaser brlaser-git epson-inkjet-printer-escpr epson-inkjet-printer-escpr2 captdriver-git captdriver capt-src cnrdrvcups-lb cnijfilter2 cnijfilter2-bin foo2zjs-nightly foo2zjs ptouch-driver ptouch-driver-git hplip-plugin min12xxw pxljr c2esp pnm2ppa m2300w epsoneplijs carps-cups carps-cups-git dymo-cups-drivers dymo-cups-drivers-git zj-58 zj-80-git rastertokpsl-re-git epson-inkjet-printer-201207w epson-inkjet-printer-201310w epson-inkjet-printer-201401w brother-dcpt310 brother-dcp-t310 brother-dcpt420w brscan4 brscan5 samsung-unified-driver samsung-unified-driver-printer ricoh-sp100-git pantum-driver epson-tm-t20-cups tmx-cups starcupsdrv lexmark-ppd escpr escpos-printer-drivers cups-carps imagescan-plugin epsonscan2 epsonscan2-non-free-plugin iscan xerox-phaser-3020 fxlinuxprint fujixerox-docuprint jbigkit rastertozebra; do
    git clone -q --depth 1 "https://aur.archlinux.org/$a.git" "/tmp/aur/$a" 2>/dev/null; [[ -f /tmp/aur/$a/PKGBUILD ]] && { mkdir -p "$out/aur/$a"; find "/tmp/aur/$a" -maxdepth 1 -type f -size -200k -exec cp {} "$out/aur/$a/" \; ; echo "AUR $a"; } || echo "no AUR $a"; done | tee "$out/aur/list.txt"
# sources to read
mkdir -p /tmp/src "$out/src"; cd /tmp/src
get() { git clone -q --depth 1 ${3:+-b "$3"} "$1" "$2" && git -C "$2" log -1 --format="$2 %H %ci" >> "$out/src/commits.txt"; }
get https://github.com/OpenPrinting/cups cups v2.4.21 || get https://github.com/OpenPrinting/cups cups 2.4.x
get https://github.com/OpenPrinting/cups-browsed cups-browsed; get https://github.com/OpenPrinting/ipp-usb ipp-usb; get https://github.com/owl-maintain/brlaser brlaser; get https://github.com/OpenPrinting/splix splix; get https://github.com/mounaiban/captdriver captdriver; get https://github.com/philpem/printer-driver-ptouch ptouch
get https://github.com/klirichek/zj-58 zj58; get https://github.com/sane-project/backends sane-backends; get https://github.com/alexpevzner/sane-airscan airscan; get https://github.com/OpenPrinting/system-config-printer scp
( cd cups; cp -r --parents CHANGES.md scheduler cups/dest*.c cups/ppd-util.c cups/auth.c cups/http-support.c backend tools/ippeveprinter.c conf "$out/src/" 2>/dev/null ); mv "$out/src/cups" "$out/src/libcups" 2>/dev/null
mkdir -p "$out/src/browsed"; cp cups-browsed/daemon/*.{c,conf*,in} cups-browsed/*.md cups-browsed/CHANGES* "$out/src/browsed/" 2>/dev/null
for d in brlaser splix captdriver ptouch zj58; do mkdir -p "$out/src/$d"; ( cd $d; find . -maxdepth 2 -type f \( -iname 'read*' -o -iname 'copy*' -o -iname 'licen*' -o -name '*.drv*' -o -name '*.in' -o -name 'CMake*' -o -iname 'supp*' -o -iname 'chang*' -o -iname 'news*' \) -size -300k -exec cp --parents {} "$out/src/$d/" \; ); done
mkdir -p "$out/src/ipp-usb"; cp -r ipp-usb/*.go ipp-usb/*.conf ipp-usb/*.md ipp-usb/systemd* "$out/src/ipp-usb/" 2>/dev/null
chmod -R a+rX "$out"
