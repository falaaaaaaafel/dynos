. /run/test/common.sh
U=liveuser; H=/home/$U; X=/run/user/$(id -u $U)
as() { runuser -u $U -- env HOME=$H USER=$U XDG_RUNTIME_DIR="$X" DBUS_SESSION_BUS_ADDRESS="unix:path=$X/bus" XDG_CURRENT_DESKTOP=Hyprland \
    WAYLAND_DISPLAY="$(find "$X" -maxdepth 1 -name 'wayland-[0-9]' -printf '%f\n' | sort | tail -1)" HYPRLAND_INSTANCE_SIGNATURE="$(ls -t "$X/hypr" | head -1)" "$@"; }
desk() { as qs -p /usr/share/dynos/shell ipc call desktop "$@"; }
key() { printf 'sendkey %s\n' "$@" > /run/test/keys/k.tmp; mv /run/test/keys/k.tmp /run/test/keys/k.key; for _ in {1..60}; do [[ -e /run/test/keys/k.key ]] || break; sleep 0.1; done; sleep "${PAUSE:-2}"; }
active() { as hyprctl -j activewindow | jq -r "$1"; }
has() { [[ $(desk state | jq -r "$1") == "$2" ]]; }
note() { echo "INFO   $*"; }
say() { if "${@:2}"; then echo "OK     $1"; else echo "FAILED $1"; failed=$((failed+1)); fi; }

wait_for "pgrep -u $U Hyprland" 180; systemctl stop sddm; sleep 2; pkill -u $U; sleep 1
cp -r /run/test/new/. /; chmod 755 /usr/local/bin/* /usr/local/lib/dynos/*; /usr/local/lib/dynos/name-apps
compgen -G '/run/test/packages/*.pkg.tar.zst' >/dev/null && { pacman -Udd --noconfirm /run/test/packages/*.pkg.tar.zst > "$r/pacman.log" 2>&1 && echo "OK     newer packages" || echo "FAILED newer packages"; }
rm -rf "$H/.config/quickshell" "$H/.config/dynoshell" "$H/.config/hypr"
systemctl daemon-reload; systemctl start sddm
wait_for "pgrep -u $U Hyprland" 60; wait_for "pgrep -u $U -f dynos-installer" 90; sleep 8; pkill -u $U -f dynos-installer; sleep 6

say "the desktop runs" as systemctl --user is-active dynos-desktop.service
# Read again first: every `hyprctl eval` empties the list, and the desktop has used it by now.
as hyprctl --batch "reload ; configerrors" > "$r/config-errors.txt"; say "the compositor's settings have no mistakes" bash -c "! grep -vx ok $r/config-errors.txt | grep -q '[^[:space:]]'"; sleep 2
as hyprctl dynos state > "$r/compositor.txt" 2>&1; as hyprctl layers > "$r/layers.txt"
say "island and Dock are there" bash -c "grep -q 'namespace: quickshell' $r/layers.txt && grep -q dynos-dock $r/layers.txt"
desk state > "$r/state-1.json"; photo $U 01-desktop

as sh -c 'nautilus & kitty & gnome-text-editor & sleep 0.1' >/dev/null 2>&1; sleep 14
note "windows: $(as hyprctl -j clients | jq -c '[.[]|{class,floating,at,size}]')"
say "windows float" bash -c "[[ \$(echo '$(as hyprctl -j clients | jq -c '[.[]|.floating]|all')') == true ]]"
photo $U 02-windows
PAUSE=0.4 key meta_l-spc; sleep 3; photo $U 03-spotlight; key esc
desk apps ""; sleep 2; photo $U 03b-apps; desk apps ""
desk systemMenu; sleep 1.5; photo $U 04-system-menu; key esc
desk menu 3; sleep 1.5; photo $U 05-app-menu; say "the island shows the menus" has .open "bar View"; key right; note "beside it: $(desk state | jq -r .open)"; key esc; say "Escape closes them" has .open ""

before=$(active .address); key meta_l-tab; say "Command Tab goes to another app" test "$(active .address)" != "$before"
desk tab 1; sleep 1; photo $U 06-switcher; desk choose; sleep 1
key ctrl-up; photo $U 07-mission-control; key esc
key ctrl-meta_l-left; note "left half: $(active '[.at,.size]|tostring')"; photo $U 08-left-half
key ctrl-meta_l-right; note "right half: $(active '[.at,.size]|tostring')"
class=$(active .class); key meta_l-m; say "Command M minimizes" bash -c "[[ \$(echo '$(desk state)' | jq '.minimized|length') -ge 1 ]]"; photo $U 09-minimized
note "minimized: $class, active now: $(active .class)"
as notify-send -a dynOS "Newton" "What goes up must come down."; sleep 1.5; photo $U 10-notification; sleep 6; photo $U 11-island-gone
desk forceQuit; sleep 1.5; photo $U 12-force-quit; key esc
desk about; sleep 1.5; photo $U 13-about; key esc
as qs -c dynoshell ipc call island toggle control-centre; sleep 2.5; photo $U 14-control-centre; key esc
key f11; photo $U 15-show-desktop; key f11
count=$(as hyprctl -j clients | jq length); key meta_l-q; sleep 2; say "Command Q quits the app" test "$(as hyprctl -j clients | jq length)" -lt "$count"
# Menus that apps hand over, and Option on its own
menus() { desk state | jq -c '[.menus, .open, .items]'; }
as sh -c 'firefox about:blank & sleep 0.1' >/dev/null 2>&1; for _ in {1..40}; do [[ $(active .class) == firefox ]] && break; sleep 1; done; sleep 10
note "compositor: $(as hyprctl dynos menus)"; note "Firefox: $(menus)"
say "Firefox hands over its menus" bash -c "[[ '$(desk state | jq -r '.menus|join(",")')' == *Bookmarks* ]]"
key alt; sleep 1; photo $U 16-option-firefox; note "Option: $(menus)"; say "Option opens them" bash -c "[[ '$(desk state | jq -r .open)' == bar* ]]"; key alt
say "and closes them" bash -c "[[ '$(desk state | jq -r .open)' != bar* ]]"
as sh -c 'libreoffice --writer --norestore & sleep 0.1' >/dev/null 2>&1; for _ in {1..60}; do [[ $(active .class) == libreoffice-writer ]] && break; sleep 1; done; sleep 12
note "LibreOffice: $(menus)"; say "LibreOffice hands over its menus" bash -c "[[ '$(desk state | jq -r '.menus|join(",")')' == *Styles* ]]"
key alt; sleep 1.5; photo $U 17-option-libreoffice; note "Option: $(menus)"; key alt
say "corners of windows are 32 px" bash -c "[[ $(as hyprctl -j getoption decoration:rounding | jq .int) == 32 ]]"
photo $U 18-end; desk state > "$r/state-2.json"

journalctl -b --no-pager _SYSTEMD_USER_UNIT=dynos-desktop.service > "$r/desktop-journal.txt"; cp "$X"/hypr/*/hyprland.log "$r/" 2>/dev/null; cp $H/.local/state/dynos/*.log "$r/" 2>/dev/null
find "$X/quickshell" -name '*.log' -exec sh -c 'cp "$1" "$2/quickshell-$(basename "$(dirname "$1")").log"' _ {} "$r" \; 2>/dev/null
# A virtual machine has no graphics card, which Quickshell calls an error.
faults=$(grep -E 'ERROR|TypeError|ReferenceError|Binding loop|is not defined' "$r/desktop-journal.txt" | grep -cv 'Failed to find render device'); say "no mistakes in the desktop's log ($faults)" test "$faults" = 0
note "memory: $(free -m | awk 'NR==2{print $3 " MB used"}'), desktop $(ps -u $U -o rss=,args= | awk '/dynos\/shell/{s+=$1} END{print int(s/1024) " MB"}')"
save_logs desktop
(( failed == 0 )) && touch "$r/desktop.passed"
