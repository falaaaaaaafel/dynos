# The apps of other people that dynOS brings along, on the real desktop (tests/essentials uses each of them more, without it). Used by
# desktop.sh, which has the helpers: `essentials_come` installs what an older ISO does not have, `essentials_work` opens and tries them.
ESSENTIALS="bazaar resources gnome-disk-utility gnome-clocks shotwell lollypop gst-libav iotas gnome-maps pika-backup gnome-font-viewer bitwarden"
ALIVE='(^|[/ ])(bazaar(-daemon)?|resources|gnome-disks|gsd-disk-utility-notify|gnome-clocks|shotwell|lollypop|iotas|gnome-maps|pika-backup(-monitor)?|gnome-font-viewer|bitwarden(-desktop)?|thunderbird)( |$)|bitwarden/app\.asar'
units() { { systemctl list-unit-files --state=enabled --no-legend; systemctl --global list-unit-files --state=enabled --no-legend; } | awk '{print $1}' | sort; }
essentials_come() {
    units > /tmp/units-1; pacman -S --noconfirm --needed $ESSENTIALS >> "$r/pacman.log" 2>&1; say "the essential apps install" pacman -Q $ESSENTIALS; units > /tmp/units-2; rm -f /var/cache/pacman/pkg/*.pkg.tar.zst
    note "services that they turn on: $(comm -13 /tmp/units-1 /tmp/units-2 | tr '\n' ' ')"; say "they turn on no service" cmp -s /tmp/units-1 /tmp/units-2
    bash -c "$(sed -n 's/^Exec = //p' /usr/share/libalpm/hooks/92-dynos-store.hook)"; say "Flathub is there" bash -c "flatpak remotes --system --columns=name | grep -qx flathub"
}
# Like a program that the person at the computer started: polkit asks which session a program belongs to, and `as` belongs to none.
seat() { as systemd-run --user --quiet --wait --pipe --collect "$@"; }
quiet() { ! pgrep -u $U -fa "$ALIVE" | grep -vE 'pgrep|essentials'; }
essentials_work() {
    local app class name command at pid
    note "running of them after the login: $(pgrep -u $U -fa "$ALIVE" | tr '\n' ' ')"; say "none of them runs before it is opened" quiet
    say "no watcher for backups without a schedule" bash -c "[[ '$(as systemctl --user is-active dynos-backup.service)' == inactive ]]"; say "the watch for alarms is on" as systemctl --user is-active dynos-alarms.path
    as mkdir -p "$H/Pictures" "$H/Music"; as cp /usr/share/backgrounds/dynos/{hills,mist}-*.jpg "$H/Pictures/"
    as dconf write /org/gnome/shotwell/preferences/ui/show-welcome-dialog false; as dconf write /org/gnome/shotwell/preferences/files/auto-import true       # the window itself, with photos in it
    while read -r name class command <&3; do
        SETTLE=8 opens "$name" "$class" $command; photo $U "20-$name"; note "$name: '$(active .title)', class $(active .class)"
        [[ $(active .class) =~ $class ]] || continue
        key meta_l-q; sleep 1; say "Command Q quits $name" bash -c "[[ ! '$(active .class)' =~ $class ]]"
    done 3<<'L'
nova azaar bazaar-daemon
entropy esources gio launch /usr/local/share/applications/org.gnome.Resources.desktop
mass isk gnome-disks
pendulum locks gnome-clocks
epoch underbird thunderbird -calendar
spectra hotwell shotwell
resonance ollypop lollypop
quark otas iotas
meridian Maps|maps gnome-maps
tachyon ika pika-backup
lattice ont-viewer gnome-font-viewer
bitwarden itwarden bitwarden-desktop
L
    # macOS is safe from the app for disks: a disk with a partition of macOS is not written to, a stick is, and nobody types a password for it.
    truncate -s 200M /tmp/stick.img /tmp/mac.img; printf 'KERNEL=="loop*", ENV{UDISKS_SYSTEM}="0"\n' > /run/udev/rules.d/99-stick.rules
    printf 'label: gpt\nsize=100M, type=7C3457EF-0000-11AA-AA11-00306543ECAC\n' | sfdisk -q /tmp/mac.img
    local stick mac; stick=$(losetup -f --show /tmp/stick.img); mac=$(losetup -fP --show /tmp/mac.img)
    sed -i "s/loop\*/${stick#/dev/}/" /run/udev/rules.d/99-stick.rules; udevadm control --reload; udevadm trigger; udevadm settle; sleep 2
    disk() { seat gdbus call --timeout 30 --system --dest org.freedesktop.UDisks2 --object-path "/org/freedesktop/UDisks2/block_devices/${1#/dev/}" --method "org.freedesktop.UDisks2.$2" "${@:3}" 2>&1; }
    at=$(disk "$stick" Block.Format ext4 '{}'); note "formatting a stick: $at"; say "a stick can be formatted" test "$(lsblk -no FSTYPE "$stick")" = ext4
    at=$(disk "${mac}p1" Block.Format ext4 '{}'); note "formatting macOS: $at"; say "the partition of macOS cannot be formatted" bash -c "[[ '${at//\'/}' == *NotAuthorized* ]]"
    at=$(disk "$mac" Block.Format gpt '{}'); say "nor its disk" bash -c "[[ '${at//\'/}' == *NotAuthorized* ]]"; say "it is untouched" bash -c "lsblk -no PARTTYPE ${mac}p1 | grep -q 7c3457ef"
    # An alarm rings although the clock is closed.
    at=$(date -d '+75 seconds' +%s); as gsettings set org.gnome.clocks alarms "[{'name': <'Tea'>, 'id': <'newton'>, 'hour': <$(date -d @$at +%-H)>, 'minute': <$(date -d @$at +%-M)>, 'ring_time': <'$(date -d @$at +%Y-%m-%dT%H:%M:00%:z)'>, 'days': <@ai []>, 'snooze_minutes': <10>, 'ring_minutes': <5>}]"
    sleep 4; note "timers: $(as systemctl --user list-timers --no-legend | grep alarm | tr -s ' ')"; say "an alarm has its timer" bash -c "[[ '$(as systemctl --user is-active dynos-alarm.timer)' == active ]]"
    for _ in {1..90}; do [[ $(active .class) =~ locks ]] && break; sleep 1; done; sleep 5; photo $U 21-alarm; say "the clock opens itself when the alarm is due" bash -c "[[ '$(active .class)' =~ locks ]]"; key meta_l-q; pkill -u $U gnome-clocks; as gsettings reset org.gnome.clocks alarms     # with an alarm that is on it stays
    # The watcher of backups runs for those who have a schedule.
    as mkdir -p "$H/.config/pika-backup"; echo '[{"config_version": 2, "id": "newton", "archive_prefix": "newton-", "repo_id": "0000000000000000000000000000000000000000000000000000000000000000", "repo": {"type": "Local", "path": "gravity", "mount_path": "/mnt", "uri": "file:///mnt/gravity", "drive_name": null, "mount_name": "Gravity", "volume_uuid": null, "volume_uuid_identifier": null, "removable": false, "icon": null, "icon_symbolic": null, "settings": null}, "encrypted": false, "encryption_mode": "none", "include": [""], "exclude": ["Caches"], "schedule": {"enabled": true, "settings": {"run_on_battery": false}, "frequency": {"Daily": {"preferred_time": "17:00:00"}}}, "prune": {"enabled": false, "keep": {"hourly": 48, "daily": 14, "weekly": 4, "monthly": 12, "yearly": 10}}, "title": "", "user_scripts": {}}]' | as tee "$H/.config/pika-backup/backup.json" >/dev/null; as systemctl --user start dynos-backup.service; sleep 3
    say "with a schedule the watcher runs" bash -c "[[ '$(as systemctl --user is-active dynos-backup.service)' == active ]]"; note "it takes $(ps -u $U -o rss=,args= | awk '/pika-backup-monitor/ && !/awk/ {print int($1/1024) " MB"; exit}')"; as systemctl --user stop dynos-backup.service; rm -f "$H/.config/pika-backup/backup.json"
    # The store's service installs for the person at the computer without a password.
    at=$(seat timeout 240 flatpak install --system --noninteractive --no-deps --no-related flathub org.gnome.Calculator 2>&1 | tail -3); note "store: ${at//$'\n'/ }"; say "an app from the store installs without a password" test -d /var/lib/flatpak/app/org.gnome.Calculator
    for _ in {1..75}; do quiet >/dev/null && break; sleep 1; done; note "still running: $(pgrep -u $U -fa "$ALIVE" | tr '\n' ' ')"; say "none of them runs after it was closed" quiet
    desk apps ""; sleep 2; photo $U 22-apps; desk apps ""
}
