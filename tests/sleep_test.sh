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

# A lid that is open again: no sleep. Everything else sleeps, also where the journal cannot be read.
lid() { printf '%s\n' "$@" > "$box/journal"; DYNOS_JOURNAL="cat $box/journal" "$air/usr/local/lib/dynos/lid-open"; }
lid "Lid closed." "Suspending..."; say $? "a closed lid sleeps"
! lid "Lid closed." "Suspending..." "Lid opened."; say $? "a lid that is opened again does not"
lid "Lid closed." "Lid opened." "Lid closed."; say $? "closed once more, it does"
lid "Lid closed." "Lid opened." "suspend requested from client PID 1 ('systemctl')..."; say $? "sleep from the menu after the lid was opened"
lid ""; say $? "sleep with nothing said about the lid"
DYNOS_JOURNAL=/nonexistent "$air/usr/local/lib/dynos/lid-open"; say $? "without a journal it sleeps"

# The variables of the firmware: frozen before sleep, and let go again whatever happens.
units=$air/usr/lib/systemd/system; held=/sys/firmware/efi/efivars
grep -qx "ExecStartPre=-/usr/bin/fsfreeze --freeze $held" "$units/systemd-suspend.service.d/dynos.conf" && grep -q '^ExecStopPost=.*--no-block restart dynos-firmware-variables.service$' "$units/systemd-suspend.service.d/dynos.conf"
say $? "the variables of the firmware are not read while only one core works"
grep -qx "ExecStopPost=-/usr/bin/fsfreeze --unfreeze $held" "$units/dynos-firmware-variables.service"; say $? "and they are let go, also when the wait is cut short"

# The lock: with a dark display at once, with a lit one with its pictures, never twice, and again when it dies.
bin=$box/bin; mkdir -p "$bin" "$box/home/dynoshell"
echo 'echo "hyprlock $*" >> "$LOG"; [ -e "$DIES" ] && { rm "$DIES"; exit 139; }; exit 0' > "$bin/hyprlock"; echo 'echo "\"dpmsStatus\": $LIT,"' > "$bin/hyprctl"
echo '[ -e "$RUNS" ]' > "$bin/pidof"; echo 'echo "qs $*" >> "$LOG"; [ -e "$ISLAND" ]' > "$bin/qs"; sed -i '1i #!/bin/sh' "$bin"/*; chmod +x "$bin"/*
lock() { rm -f "$box/log"; env PATH="$bin:$PATH" XDG_CONFIG_HOME="$box/home" LOG="$box/log" DIES="$box/dies" RUNS="$box/runs" ISLAND="$box/island" LIT="$1" sh "$air/usr/local/lib/dynos/lock"; cat "$box/log" 2> /dev/null; }
[ "$(lock true)" = "hyprlock " ]; say $? "a lit display: as it always was"
[ "$(lock false)" = "hyprlock --immediate-render --no-fade-in" ]; say $? "a dark one: locked before the pictures are there"
touch "$box/dies"; [ "$(lock true | wc -l)" = 2 ]; say $? "a lock screen that dies is started again"
touch "$box/runs"; [ -z "$(lock true)" ]; say $? "never twice"; rm "$box/runs"
echo '{"lockScreenEnabled": true}' > "$box/home/dynoshell/settings.json"; touch "$box/island"
[ "$(lock true)" = "qs -c dynoshell ipc call lock lock" ]; say $? "the lock screen of the Island where it is chosen"
rm "$box/island"; [ "$(lock true | tail -n 1)" = "hyprlock " ]; say $? "and hyprlock where the Island does not answer"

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
