# Before the session starts: the home folders on btrfs, as on an installed dynOS, and a screen as sharp as that of the Mac.
disk=$(for d in /dev/vd?; do blkid "$d" >/dev/null || echo "$d"; done | head -1)
mkfs.btrfs -q -f -L HOME "$disk"; mkdir -p /mnt/disk; mount -o noatime,compress=zstd:1 "$disk" /mnt/disk
for s in @home @waydroid @opt; do btrfs -q subvolume create "/mnt/disk/$s"; done; cp -a /home/. /mnt/disk/@home/
mkdir -p /var/lib/waydroid /opt
mount -o noatime,compress=zstd:1,subvol=@home "$disk" /home; mount -o noatime,compress=zstd:1,subvol=@waydroid "$disk" /var/lib/waydroid; mount -o noatime,compress=zstd:1,subvol=@opt "$disk" /opt
note "home: $(findmnt -no FSTYPE,SIZE /home), system: $(findmnt -no FSTYPE /), $(df -h --output=avail / | tail -1) free"
mkdir -p "$H/.config/dynoshell"; printf '%s\n' 'hl.monitor({ output = "", mode = "preferred", position = "auto", scale = 2 })' '-- a key of this slow machine is held longer than it was pressed' 'hl.config({ input = { repeat_delay = 4000 } })' > "$H/.config/dynoshell/custom.lua"; chown -R $U: "$H/.config"
. /run/test/apps/lib.sh
