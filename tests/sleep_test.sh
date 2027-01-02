#!/bin/bash
# Sleep: the Wi-Fi card may not wake the computer, and every file that has to run is on the list of files that may.
set -uo pipefail
root=$(dirname "$(realpath "$0")")/..; air=$root/profile/airootfs; box=$(mktemp -d); trap 'rm -r "$box"' EXIT; bad=0
say() { if [ "$1" = 0 ]; then echo "ok   $2"; else echo "FAIL $2"; bad=1; fi; }
for card in "wifi 0x028000" "usb 0x0c0330" "lan 0x020000"; do
    mkdir -p "$box/${card% *}/power"; echo "${card#* }" > "$box/${card% *}/class"; echo enabled > "$box/${card% *}/power/wakeup"
done
mkdir "$box/plain"; echo 0x028000 > "$box/plain/class"
hook=$air/usr/lib/systemd/system-sleep/dynos-wifi-rest
DYNOS_PCI=$box "$hook" post suspend; [ "$(cat "$box/wifi/power/wakeup")" = enabled ]; say $? "after sleep nothing is changed"
DYNOS_PCI=$box "$hook" pre suspend; say $? "a card that cannot wake anything is no error"
[ "$(cat "$box/wifi/power/wakeup")" = disabled ]; say $? "the Wi-Fi card may not wake the computer"
[ "$(cat "$box/usb/power/wakeup")$(cat "$box/lan/power/wakeup")" = enabledenabled ]; say $? "USB and the cable still may"

hook=$air/usr/lib/systemd/system-sleep/dynos-sleep-log; mkdir "$box/BAT0"; echo 4000 > "$box/BAT0/charge_full"; echo 2000 > "$box/BAT0/charge_now"; echo Discharging > "$box/BAT0/status"
night() { DYNOS_RUN=$box DYNOS_POWER=$box DYNOS_LOG=cat "$hook" "$1" suspend; }
night pre; echo "$(($(date +%s) - 7200)) 2000" > "$box/dynos-sleep"; echo 1960 > "$box/BAT0/charge_now"
[ "$(night post)" = "slept 120.0 min, battery 50.00 % -> 49.00 % (Discharging), 0.50 % an hour" ]; say $? "a night leaves one line: how long, and what it cost"
[ -z "$(night post)" ]; say $? "no line without a sleep"

declare -A file_permissions; . "$root/profile/profiledef.sh"
lost=0
while read -r file; do
    path=/${file#"$air"/}; listed=1
    for entry in "${!file_permissions[@]}"; do
        [[ ${file_permissions[$entry]} == *:755 && ( $path == "$entry" || ( $entry == */ && $path == "$entry"* ) ) ]] && { listed=0; break; }
    done
    [ $listed = 0 ] || { echo "     not on the list in profiledef.sh: $path"; lost=1; }
done < <(find "$air/usr" "$air/etc" -type f -perm -u+x)
say $lost "every file that has to run may run in the package and in the image"
exit $bad
