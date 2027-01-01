#!/bin/bash
# The line of /boot/efi in the table of mounts, and nothing else, is changed, once; a table that would not work stays as it was.
set -eu
script=$(dirname "$(realpath "$0")")/../profile/airootfs/usr/local/lib/dynos/efi-when-used
box=$(mktemp -d); trap 'rm -rf "$box"' EXIT; t=$box/fstab
root='/dev/null	/         	btrfs     	rw,noatime,subvol=/@	0 0'
printf '# /boot/efi vfat\n%s\n\n/dev/null      	/boot/efi 	vfat      	rw,umask=0077	0 2\n' "$root" > "$t"; chmod 640 "$t"
# findmnt stands in: whether the disks exist is not what is asked here
mkdir "$box/bin"; printf '#!/bin/sh\nexit ${BAD:-0}\n' > "$box/bin/findmnt"; chmod 755 "$box/bin/findmnt"; export PATH=$box/bin:$PATH
cp -p "$t" "$box/before"
BAD=1 bash "$script" "$t" 2>/dev/null; cmp -s "$t" "$box/before" || { echo "a table that does not work was written"; exit 1; }
bash "$script" "$t"
grep -qP '^/dev/null\s+/boot/efi\s+vfat\s+rw,umask=0077,nofail,x-systemd\.automount\s+0 2$' "$t" || { echo "the line is wrong"; cat "$t"; exit 1; }
grep -qxF "$root" "$t" && grep -qxF '# /boot/efi vfat' "$t" || { echo "another line changed"; exit 1; }
[[ $(stat -c %a "$t") == 640 ]] || { echo "other rights"; exit 1; }
cp "$t" "$box/once"; bash "$script" "$t"; cmp -s "$t" "$box/once" || { echo "twice is not once"; exit 1; }
[[ $(ls "$box" | grep -c 'fstab') == 1 ]] || { echo "left something behind"; exit 1; }
echo "efi when used: passed"
