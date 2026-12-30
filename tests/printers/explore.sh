#!/usr/bin/env bash
# Temporary: builds packages/printing and shows what came out. Not kept.
set -uo pipefail
out=$1; root=/dynos; mkdir -p "$out"; export LC_ALL=C.UTF-8
pacman -Syu --noconfirm --needed base-devel git python > "$out/pacman.log" 2>&1
mkdir -p /tmp/pk; TRIAL=1 bash "$root/build/build-packages.sh" /tmp/pk printing > "$out/build.log" 2>&1; status=$?; echo "build: $status"; tail -40 "$out/build.log"
cp /tmp/pk/*.zst "$out/" 2>/dev/null && tar -tvf /tmp/pk/*.zst > "$out/package-files.txt"
b=$(ls -d /home/builder/package.*/ | head -1); cd "$b" && { cp src/*.log src/drivers.txt "$out/" 2>/dev/null; find src/ppd -type f | sed 's#/[^/]*$##' | sort | uniq -c > "$out/ppd-count.txt"; }
if [[ $status == 0 ]]; then
    pacman -U --noconfirm /tmp/pk/dynos-printing-*.zst > "$out/install.log" 2>&1; echo "install: $?"; pacman -S --noconfirm --needed hplip gutenprint >> "$out/install.log" 2>&1
    tail -15 "$out/install.log"; id dynos-printers; ls -la /var/lib/dynos-printers /run/dynos-printers; cp /var/lib/dynos-printers/index.tsv "$out/"; xz -9 "$out/index.tsv"
    for u in cups.service dynos-printer-{usb,network,again,finder}.service dynos-printer-get@hp.service dynos-printer-network.path; do systemd-analyze verify "$u" 2>&1 | head -5; done
    udevadm verify /usr/lib/udev/rules.d/71-dynos-printers.rules /etc/udev/rules.d/56-hpmud.rules; systemd-analyze verify --user dynos-printer-notes.path dynos-printer-notes.service 2>&1 | head
    /usr/bin/cupsd -t -c /usr/lib/dynos-printing/cupsd.conf -s /usr/lib/dynos-printing/cups-files.conf
    /usr/lib/dynos-printing/finder /tmp/none/list; echo "finder without avahi: $?"
fi > "$out/checks.txt" 2>&1
chmod -R a+rX "$out"; exit $status
