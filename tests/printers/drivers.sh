#!/usr/bin/env bash
# Runs in a container with Arch Linux: which printers have a driver (models.py), and does each driver print (filters.py).
# Usage: tests/printers/drivers.sh FOLDER-WITH-THE-PACKAGE RESULTS
set -uo pipefail
here=$(dirname "$(realpath "$0")"); mkdir -p "$2"; out=$(realpath "$2"); export LC_ALL=C.UTF-8; failed=0
wanted=$(sed -n '/^# Print and scan/,/^# iPhone/p' "$here/../../profile/packages-common.txt" | grep -vE '^#|^dynos-')
pacman -Syu --noconfirm --needed $wanted foomatic-db ttf-dejavu inter-font python-pillow poppler > "$out/pacman.log" 2>&1 && pacman -U --noconfirm "$1"/dynos-printing-*.zst >> "$out/pacman.log" 2>&1 || { tail -30 "$out/pacman.log"; exit 1; }
grep -A3 'Listing the printers' "$out/pacman.log"
{ pacman -Qi dynos-printing hplip gutenprint ghostscript cups cups-filters ipp-usb sane sane-airscan simple-scan | grep -E '^(Name|Installed Size)'; du -sh /usr/share/dynos-printing/* /var/lib/dynos-printers/index.tsv; } | tee "$out/size.txt"
cp /var/lib/dynos-printers/index.tsv /usr/share/dynos-printing/ppds.bin "$out/"; xz -9f "$out/index.tsv"
/usr/lib/dynos-printing/printer-index --why | sort > "$out/left-out.tsv"; cut -f2,3 "$out/left-out.tsv" | sort | uniq -c | sort -rn | head -40
# Is every file of ours what its place wants it to be?
grep -qx '#escl' /etc/sane.d/dll.conf || { echo 'FAILED: a scanner would be listed twice'; failed=1; }
for u in cups.service dynos-printer-{usb@1-1,gone,network,again,finder}.service dynos-printer-get@hp.service dynos-printer-network.path; do systemd-analyze verify "$u" 2>&1; done | grep -i dynos | tee "$out/units.txt"
udevadm verify /usr/lib/udev/rules.d/71-dynos-printers.rules /etc/udev/rules.d/56-hpmud.rules || failed=1
/usr/bin/cupsd -t -c /usr/lib/dynos-printing/cupsd.conf -s /usr/lib/dynos-printing/cups-files.conf || failed=1
ldd /usr/lib/cups/filter/* /usr/lib/dynos-printing/finder /usr/bin/foo2* 2>/dev/null | grep -B1 'not found' | grep -v canonij | tee "$out/libraries.txt"
# The makers' own files: is each address still there, with a file of the size that is expected? Only the heads are asked for, nothing is got.
while IFS=$'\t' read -r piece maker size sum addresses; do
    [[ $piece == \#* ]] && continue
    for a in $addresses; do
        heads=$(curl -sIL -m 40 "$a" | tr -d '\r'); printf '%s\t%s\t%s\t%s\n' "$piece" "$(grep -i '^HTTP' <<< "$heads" | tail -1 | cut -d' ' -f2)" "$(grep -i '^content-length' <<< "$heads" | tail -1 | tr -dc 0-9)" "$size"
    done
done < /usr/share/dynos-printing/makers.tsv | tee "$out/makers.txt"
python3 "$here/models.py" "$out" || failed=1
python3 "$here/page.py" "$out/page.pdf" || exit 1
pdftoppm -r 60 -png -singlefile "$out/page.pdf" "$out/page"
python3 "$here/filters.py" "$out" "$out/page.pdf" || failed=1
column -ts $'\t' "$out/wanted.tsv"
chmod -R a+rX "$out"; exit $failed
