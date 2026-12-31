. /run/test/common.sh
U=liveuser; H=/home/$U; X=/run/user/$(id -u $U)
as() { runuser -u $U -- env LANG=en_US.UTF-8 HOME=$H USER=$U XDG_RUNTIME_DIR="$X" DBUS_SESSION_BUS_ADDRESS="unix:path=$X/bus" XDG_CURRENT_DESKTOP=Hyprland XDG_SESSION_TYPE=wayland DISPLAY=":$(ls /tmp/.X11-unix 2>/dev/null | sed -n "s/^X//p" | head -1)" \
    WAYLAND_DISPLAY="$(find "$X" -maxdepth 1 -name 'wayland-[0-9]' -printf '%f\n' 2>/dev/null | sort | tail -1)" HYPRLAND_INSTANCE_SIGNATURE="$(ls -t "$X/hypr" | head -1)" "$@"; }
desk() { as qs -p /usr/share/dynos/shell ipc call desktop "$@"; }
key() { printf 'sendkey %s\n' "$@" > /run/test/keys/k.tmp; mv /run/test/keys/k.tmp /run/test/keys/k.key; for _ in {1..60}; do [[ -e /run/test/keys/k.key ]] || break; sleep 0.1; done; sleep "${PAUSE:-2}"; }
active() { as hyprctl -j activewindow | jq -r "$1"; }
click() { as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = $1, y = $2 }))" >/dev/null; sleep 0.5; printf 'mouse_button 1\nmouse_button 0\n' > /run/test/keys/m.tmp; mv /run/test/keys/m.tmp /run/test/keys/m.key; sleep 1.5; }
# The active window as a person sees it: the app, the room beside its corners and the bar above: "x y w h"
body() { as hyprctl -j activewindow | jq -r 'def of(n): [.tags[] | capture("^" + n + "-(?<n>[0-9]+)").n | tonumber] + [0] | max;
    of("dynos-room") as $r | of("dynoshell-bar") as $b | (if $b > 0 then $b else $r end) as $t | [.at[0] - $r, .at[1] - $t, .size[0] + 2 * $r, .size[1] + $t + $r] | map(tostring) | join(" ")'; }
opens() {  # name, class, command...: opens an app, and takes pictures of the four corners of its window
    local name=$1 class=$2 x y w h i=0 at; shift 2
    as sh -c '"$@" & sleep 0.1' _ "$@" >/dev/null 2>&1
    for _ in {1..40}; do [[ $(active .class) =~ $class ]] && break; sleep 1; done; sleep "${SETTLE:-6}"
    [[ $(active .class) =~ $class ]] || { echo "FAILED $name opens (active: $(active .class))"; failed=$((failed+1)); return; }
    say "$name opens beside the island and the Dock" inside
    corners "$name"
}
inside() { local x y w h l t R b W H; read -r x y w h <<< "$(body)"; read -r l t R b W H <<< "$(as hyprctl -j monitors | jq -r '.[0] | [.reserved[], .width / .scale, .height / .scale] | map(floor | tostring) | join(" ")')"
    (( x >= l - 1 && y >= t - 1 && x + w <= W - R + 1 && y + h <= H - b + 1 )); }
corners() {
    local x y w h i=0 at; read -r x y w h <<< "$(body)"; note "$1: $x $y $w $h, $(active '[.tags, .xwayland] | tostring')"
    for at in "$x,$y" "$((x+w-160)),$y" "$x,$((y+h-120))" "$((x+w-160)),$((y+h-120))"; do i=$((i+1)); as grim -g "$at 160x120" "/tmp/corner-$1-$i.png" && cp "/tmp/corner-$1-$i.png" "$r/"; done
    say "$1 has the three lights ($(lights "$1"))" grep -q ok /tmp/lights.txt
    # The compositor goes on with the first row of the app up to the edge of the window: what stands in that row would be a smear.
    local colours; colours=$(as grim -g "$((x+130)),$((y+4)) $((w-170))x1" - | magick - -unique-colors -format %w info:); note "colours above the bar of $1: $colours"
    [[ $1 != firefox* ]] || say "nothing is smeared above the tabs of $1" test "$colours" = 1
    [[ $(active .class) =~ ^org\.(dynos\..*|quickshell)$ ]] || say "$1 has room beside its corners" test "$(active '[.tags[] | select(startswith("dynos-room-"))] | length')" = 1
}
# Close, minimize and zoom, in red, yellow and green, where the law of the bar puts them in every window (shell/look/Corner.js,
# 5): the first one's middle 26 px from the top and the left, 20 px to the next, 12 px wide. A pixel off is wrong.
lights() {
    local x y w h; read -r x y w h <<< "$(body)"; as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = $((x+w/2)), y = $((y+h/2)) }))" >/dev/null; sleep 0.6
    as grim -g "$x,$y 140x70" /tmp/lights.png && cp /tmp/lights.png "$r/lights-$1.png"
    magick /tmp/lights.png -depth 8 txt:- | awk -F'[,:() ]+' 'function near(i, r, g, b) { if (($3-r)^2 < 700 && ($4-g)^2 < 700 && ($5-b)^2 < 700) { n[i]++; x[i] += $1; y[i] += $2 } }
        NR > 1 { near(1, 255, 95, 87); near(2, 254, 188, 46); near(3, 40, 200, 64) }
        END { for (i = 1; i < 4; i++) { good += (n[i] > 60 && n[i] < 130); if (n[i]) { x[i] /= n[i]; y[i] /= n[i] } }
              d = x[2] - x[1]; e = x[3] - x[2]; fine = (good == 3 && (d-20)^2 < 0.6 && (e-20)^2 < 0.6 && (x[1]+0.5-26)^2 <= 1 && (y[1]+0.5-26)^2 <= 1 && (y[1]-y[2])^2 < 0.3 && (y[2]-y[3])^2 < 0.3)
              printf("%s: %d %d %d dots, %.1f and %.1f apart, the first at %.1f %.1f\n", fine ? "ok" : "wrong", n[1], n[2], n[3], d, e, x[1]+0.5, y[1]+0.5) }' | tee /tmp/lights.txt
}
has() { [[ $(desk state | jq -r "$1") == "$2" ]]; }
note() { echo "INFO   $*"; }
# Which parts of this test run here; the workflow gives each of them a machine of its own.
PARTS=$(cat /run/test/parts 2>/dev/null || echo desktop apps fingers essentials); does() { [[ " $PARTS " == *" $1 "* ]]; }
say() { if "${@:2}"; then echo "OK     $1"; else echo "FAILED $1"; failed=$((failed+1)); fi; }

wait_for "pgrep -u $U Hyprland" 180; systemctl stop sddm; sleep 2; pkill -u $U; sleep 1
rm -f /usr/local/bin/dynos-installer; cp -r /run/test/new/. /; chmod 755 /usr/local/bin/* /usr/local/lib/dynos/*; /usr/local/lib/dynos/name-apps; /usr/local/lib/dynos/label-keys; locale-gen >/dev/null; fc-cache -rsf; glib-compile-schemas /usr/share/glib-2.0/schemas
compgen -G '/run/test/packages/*.pkg.tar.zst' >/dev/null && { pacman -Udd --noconfirm /run/test/packages/*.pkg.tar.zst > "$r/pacman.log" 2>&1 && echo "OK     newer packages" || echo "FAILED newer packages"; }
# The ISO may be older than Dynio, and than Firefox handing over its menus: what they need comes from the network.
missing=$(LC_ALL=C pacman -T $(LC_ALL=C pacman -Qi dynio dynos-apps | sed -n 's/^Depends On *: //p')); note "fetched: ${missing//$'\n'/ }"
pacman -Sy --noconfirm --needed $missing libdbusmenu-glib libdbusmenu-gtk3 kitty nautilus xdg-terminal-exec ripgrep imagemagick speedcrunch electron python-fonttools python-brotli >> "$r/pacman.log" 2>&1 || echo "FAILED to fetch them"
. /run/test/essentials.sh; ! does essentials || essentials_come
/usr/local/lib/dynos/sign-keys --all > "$r/fonts.log" 2>&1; /usr/local/lib/dynos/label-keys >> "$r/fonts.log" 2>&1; fc-cache -rsf; say "the fonts draw the keys of a Mac" grep -aq dyOS "$(fc-match -f '%{file}' Inter)"
rm -rf "$H/.config/quickshell" "$H/.config/dynoshell" "$H/.config/hypr"
[[ ! -d /run/test/apps ]] || . /run/test/apps/home.sh
systemctl daemon-reload; began=$(date '+%F %T'); systemctl start sddm
wait_for "pgrep -u $U Hyprland" 60; wait_for "pgrep -u $U -f dynos-installer" 90; sleep 8; pkill -u $U -f dynos-installer; sleep 6

say "apps find the letters of dynOS" bash -c '[[ $(fc-match -f %{family} Inter) == Inter* && $(fc-match -f %{family} "JetBrains Mono") == JetBrains* ]]'
say "the desktop runs" as systemctl --user is-active dynos-desktop.service
[[ ! -d /run/test/apps ]] || { . "/run/test/apps/$PARTS.sh"; save_logs desktop; (( failed == 0 )) && touch "$r/desktop.passed"; exit; }
# An export of video stands behind the desktop, and what it hands over was measured. How fast it is, tests/render says.
as ffmpeg -v error -y -f lavfi -i testsrc2=s=1280x720:r=30 -t 20 -c:v libx264 -preset ultrafast -qp 4 /tmp/film.mp4
as sh -c 'dynos-render --encode --report /tmp/render.json /tmp/film.mp4 /tmp/export.mp4 > /tmp/render.txt 2>&1 & sleep 0.1'; where=""
for _ in {1..40}; do p=$(pgrep -u $U -nx ffmpeg) && where=$(cat "/proc/$p/cgroup" 2>/dev/null; chrt -p "$p" 2>/dev/null) && [[ $where == *render.slice* ]] && break; sleep 0.2; done
note "an export runs in ${where//$'\n'/ }"; say "an export stands behind the desktop" bash -c "[[ '$where' == *render.slice*SCHED_IDLE* ]]"
wait_for "test -s /tmp/render.json" 120; note "$(tail -1 /tmp/render.txt)"; say "it is as good as asked" bash -c "jq -e '.proof.vmaf >= .proof.target' /tmp/render.json >/dev/null"
# Read again first: every `hyprctl eval` empties the list, and the desktop has used it by now.
as hyprctl --batch "reload ; configerrors" > "$r/config-errors.txt"; say "the compositor's settings have no mistakes" bash -c "! grep -vx ok $r/config-errors.txt | grep -q '[^[:space:]]'"; sleep 2
as hyprctl dynos state > "$r/compositor.txt" 2>&1; as hyprctl layers > "$r/layers.txt"
# ⌘ and a letter is for the app in front: only these belong to the desktop
as hyprctl -j binds > "$r/binds.json"; taken=$(jq -r '[.[] | select(.modmask == 64) | .key | ascii_downcase] | unique - ["tab", "grave", "q", "h", "m", "space", "mouse:272", "mouse:273"] | join(" ")' "$r/binds.json")
say "Command and a letter reach the app (taken: ${taken:-none})" test -z "$taken"
say "island and Dock are there" bash -c "grep -q 'namespace: quickshell' $r/layers.txt && grep -q dynos-dock $r/layers.txt"
desk state > "$r/state-1.json"; photo $U 01-desktop

if does desktop; then
# The installer as it looks here; nothing is installed. It has no button that is pressed by itself.
as sh -c 'dynos-installer & sleep 0.1' >/dev/null 2>&1; for _ in {1..20}; do [[ $(active .class) == org.dynos.Installer ]] && break; sleep 1; done; sleep 3; corners installer; photo $U 01b-installer
key ret; photo $U 01c-installer-place; key esc; key meta_l-w; say "the installer closes" bash -c "! pgrep -u $U -x dynos-installer"

# The files of the folder Desktop, with no window before them yet: a click, keys, a menu, and one carried into a folder.
as sh -c "mkdir -p '$H/Desktop/Work'; touch '$H/Desktop/Plan.txt' '$H/Desktop/Budget.xlsx'; magick -size 640x400 gradient:navy-orange '$H/Desktop/Sunset.png'"; sleep 2
ground() { desk state | jq -r ".ground$1"; }
spot() { desk state | jq -r --arg n "$1" '.ground | .places[$n] as $p | "\(.area.x + .area.width - ($p.c + 1) * 104 + 52 | floor) \(.area.y + $p.r * 112 + 36 | floor)"'; }
mouse() { printf 'mouse_button %s\n' "$1" > /run/test/keys/m.tmp; mv /run/test/keys/m.tmp /run/test/keys/m.key; sleep 0.8; }
go() { as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = $1, y = $2 }))" >/dev/null; sleep 0.2; }
note "on the desktop: $(ground '|[.files, .places, .area]|tostring')"; photo $U 01d-ground
say "the disk that dynOS was started from is not for people" bash -c "! grep -q DYNOS_ '$X/dynos-drives.json'"
say "the files of the folder Desktop lie on the screen" test "$(ground '.files|sort|join(",")')" = "Budget.xlsx,Plan.txt,Sunset.png,Work"
click $(spot Plan.txt); say "a click chooses one" test "$(ground '.chosen|join(",")')" = Plan.txt
key meta_l-d; say "Command D duplicates it" test "$(ls "$H/Desktop" | grep -c '^Plan.*txt$')" = 2; note "there are: $(ls "$H/Desktop" | tr '\n' ',')"
key esc; click $(spot Plan.txt); key ret; photo $U 01e-ground-name; PAUSE=0.3; for k in n e w; do key $k; done; PAUSE=2; key ret; say "Return gives it another name" test -e "$H/Desktop/new.txt"
key shift-meta_l-n; sleep 1; note "a new folder, named next: $(ground .naming)"; say "Shift Command N makes a folder, and its name can be typed" test -d "$H/Desktop/New Folder" -a "$(ground .naming)" = "New Folder"; key esc
read -r x y <<< "$(spot new.txt)"; read -r a b <<< "$(spot Work)"; go $x $y; mouse 1; for i in 1 2 3 4 5 6 7 8; do go $((x + (a-x)*i/8)) $((y + (b-y)*i/8)); [[ $i != 5 ]] || photo $U 01f-ground-carried; done; sleep 0.5; mouse 0; sleep 2
say "a file is carried into a folder" test -e "$H/Desktop/Work/new.txt" -a ! -e "$H/Desktop/new.txt"
read -r x y <<< "$(spot Sunset.png)"; was=$(ground '.places["Sunset.png"]|tostring'); go $x $y; mouse 1; for i in 1 2 3 4 5 6; do go $((x - 100*i)) $((y + 30*i)); done; sleep 0.5; mouse 0; sleep 1; note "Sunset.png: $was, then $(ground '.places["Sunset.png"]|tostring')"; say "and another one to another place" test "$(ground '.places["Sunset.png"]|tostring')" != "$was"
go $(spot Budget.xlsx); mouse 2; mouse 0; sleep 1; photo $U 01g-ground-menu; note "its menu: $(desk state | jq -c .items)"; say "the menu says which apps open it" has '.items | index("Open With") != null' true
key down; key down; key right; sleep 0.5; photo $U 01g-ground-openers; key esc; key esc
click $(spot Budget.xlsx); key meta_l-backspace; say "Command and Backspace put it into the Trash" test ! -e "$H/Desktop/Budget.xlsx" -a -e "$H/.local/share/Trash/files/Budget.xlsx"
for _ in {1..10}; do pgrep -u $U -x dynos-vault >/dev/null || break; sleep 1; done; note "Vault after it: $(pgrep -u $U -x dynos-vault || echo has ended), deeds: $(stat -c '%a %s' "$X/dynos-vault-deeds" 2>&1)"
key meta_l-z; sleep 2; say "and Command Z brings it back, although Vault had ended" test -e "$H/Desktop/Budget.xlsx" -a ! -e "$H/.local/share/Trash/files/Budget.xlsx"
# The magnifier: two steps are twice as large, and the same key brings it there and back.
key meta_l-alt-equal; key meta_l-alt-equal; note "magnified: $(as hyprctl dynos closer 1)"; photo $U 01g-magnified; say "Option Command + twice is twice as large" test "$(as hyprctl dynos closer 1)" = 2.00
key meta_l-alt-8; say "Option Command 8 puts it away" test "$(as hyprctl dynos closer 1)" = 1.00
click $(spot Sunset.png); PAUSE=5 key spc; photo $U 01h-ground-look; say "Space shows what is in it" test "$(active .class)" = org.dynos.Vault; pkill -u $U -x dynos-vault; sleep 1
# A stick that is plugged in lies on the desktop at once; it is ejected, plugged in again, and pulled out while it is in use.
plug() { printf 'device_add usb-storage,drive=stick,id=stick,bus=usb.0,removable=on\n' > /run/test/keys/m.tmp; mv /run/test/keys/m.tmp /run/test/keys/m.key; }
pull() { printf 'device_del stick\n' > /run/test/keys/m.tmp; mv /run/test/keys/m.tmp /run/test/keys/m.key; }
lies() { for _ in {1..40}; do [[ $(ground '.files|any(. == "/NEWTON")') == "$1" ]] && return; sleep 0.5; done; return 1; }
say "the watch for disks runs" as systemctl --user is-active dynos-drives.service
plug; say "a stick lies on the desktop at once" lies true; sleep 1; stick=$(findmnt -no TARGET -S LABEL=NEWTON); note "the stick: $stick, $(cat "$X/dynos-drives.json")"; photo $U 01i-disk
say "and what is on it can be read" test "$(cat "$stick/Apple.txt")" = "It falls."
go $(spot /NEWTON); mouse 2; mouse 0; sleep 1; photo $U 01j-disk-menu; key esc
click $(spot /NEWTON); key meta_l-e; say "Command E ejects it" lies false; say "and it is mounted no more" bash -c '! findmnt -S LABEL=NEWTON'; note "drives: $(lsblk -rno NAME,LABEL,MOUNTPOINT | tr '\n' ',')"
pull; sleep 3; plug; say "plugged in again it is back" lies true; sleep 1; pull; say "pulled out it is gone" lies false; sleep 1.5; photo $U 01k-disk-pulled
say "with a word about it" bash -c "grep -q 'Not Ejected' <<< '$(as makoctl history 2>/dev/null; as makoctl list 2>/dev/null)'"
# The keyboard stays with a window when the pointer only passes over the desktop, and leaves it with a click.
as sh -c 'kitty --class typing sh -c "read -r x; echo \"\$x\" > /tmp/typed; sleep 60" & sleep 0.1' >/dev/null 2>&1; for _ in {1..20}; do [[ $(active .class) == typing ]] && break; sleep 1; done; sleep 2
go 40 700; PAUSE=0.4 key a; go 60 720; PAUSE=0.4 key b; key ret; say "a pointer over the desktop leaves the keyboard where it is" test "$(cat /tmp/typed)" = ab
click 40 700; say "a click on it does not" test "$(active .class)" = null; pkill -u $U -f 'class typing'; sleep 1; rm -rf "$H/Desktop/New Folder"

as sh -c 'nautilus & kitty & gnome-text-editor & sleep 0.1' >/dev/null 2>&1; sleep 14
note "windows: $(as hyprctl -j clients | jq -c '[.[]|{class,floating,at,size}]')"
say "windows float" bash -c "[[ \$(echo '$(as hyprctl -j clients | jq -c '[.[]|.floating]|all')') == true ]]"
photo $U 02-windows
PAUSE=0.4 key meta_l-spc; sleep 3; photo $U 03-spotlight; key esc
desk apps ""; sleep 2; photo $U 03b-apps; desk apps ""
desk systemMenu; sleep 1.5; photo $U 04-system-menu; key esc
desk menu 3; sleep 1.5; photo $U 05-app-menu; say "the island shows the menus" has .open "bar View"; key right; note "beside it: $(desk state | jq -r .open)"; key esc; say "Escape closes them" has .open ""

# Whether the window or the switcher going away is heard of first differs from time to time, so once is not enough.
went=0; for _ in 1 2 3 4 5; do before=$(active .address); PAUSE=1 key meta_l-tab; [[ $(active .address) == "$before" ]] || went=$((went+1)); done; say "Command Tab goes to another app ($went of 5 times)" test "$went" = 5
desk tab 1; sleep 1; photo $U 06-switcher; desk choose; sleep 1
key ctrl-up; photo $U 07-mission-control; key esc
key ctrl-meta_l-left; note "left half: $(active '[.at,.size]|tostring')"; photo $U 08-left-half
# Not only the app but all of its window has to lie in the half.
half() { local x y w h l t R b W H; read -r x y w h <<< "$(body)"; read -r l t R b W H <<< "$(as hyprctl -j monitors | jq -r '.[0] | [.reserved[], .width / .scale, .height / .scale] | map(floor | tostring) | join(" ")')"
    note "window: $x $y $w $h, free: $l $t $R $b of $W x $H"; (( x >= l && y >= t && x + w <= W / 2 && y + h <= H - b && w > W / 2 - 40 )); }
say "the left half is a half, with the bar and the corners" half
key ctrl-meta_l-right; note "right half: $(active '[.at,.size]|tostring')"
class=$(active .class); key meta_l-m; say "Command M minimizes" bash -c "[[ \$(echo '$(desk state)' | jq '.minimized|length') -ge 1 ]]"; photo $U 09-minimized
note "minimized: $class, active now: $(active .class)"
as notify-send -a dynOS "Newton" "What goes up must come down."; sleep 1.5; photo $U 10-notification; sleep 6; photo $U 11-island-gone
desk forceQuit; sleep 1.5; photo $U 12-force-quit; key esc
desk about; sleep 1.5; photo $U 13-about; key esc
as qs -c dynoshell ipc call island toggle control-centre; sleep 2.5; photo $U 14-control-centre; key esc
key f11; photo $U 15-show-desktop; key f11
count=$(as hyprctl -j clients | jq length); key meta_l-q; sleep 2; say "Command Q quits the app" test "$(as hyprctl -j clients | jq length)" -lt "$count"
as sh -c 'dynos-sigma & sleep 0.1' >/dev/null 2>&1; for _ in {1..20}; do [[ $(active .class) == org.dynos.Sigma ]] && break; sleep 1; done; sleep 3; corners sigma; photo $U 15b-sigma
say "Sigma opens" test "$(active .class)" = org.dynos.Sigma
key alt; sleep 1.5; photo $U 15b-sigma-menus; say "Sigma hands over its menus" bash -c "[[ '$(desk state | jq -r '.menus|join(",")')' == *Angles* ]]"; key alt; key meta_l-q

# The Downloads in the Dock: a few files are a fan, many a grid. What apps say on their icon. The corners of the screen.
as mkdir -p "$H/Downloads"
for f in "Contract Draft.docx" "Budget 2027.xlsx" "Invoice 0412.pdf" "Interview.mp3" "Trailer final cut.mp4" "Brand Assets.zip"; do as touch "$H/Downloads/$f"; sleep 0.1; done; as touch "$H/Downloads/still coming.iso.part"
as sh -c "magick -size 640x400 gradient:navy-orange '$H/Downloads/Sunset.png'"; sleep 1.5
desk downloads; sleep 1.5; photo $U 15g-stack-fan; say "the Downloads open as a fan" has .stack "fan 7"; PAUSE=0.5 key up; PAUSE=0.5 key up; photo $U 15g-stack-keys; key esc; say "Escape puts them away" has .stack ""
for i in $(seq 1 24); do as touch "$H/Downloads/Photo $i.raw"; done; sleep 1.5; desk downloads; sleep 1.5; photo $U 15h-stack-grid; say "many of them are a grid" has .stack "grid 31"; key esc
as python3 -c 'import time
from gi.repository import Gio, GLib
bus = Gio.bus_get_sync(Gio.BusType.SESSION)
def tell(count, progress): bus.emit_signal(None, "/test", "com.canonical.Unity.LauncherEntry", "Update", GLib.Variant("(sa{sv})", ("application://org.dynos.Vault.desktop",
    {"count": GLib.Variant("x", count), "count-visible": GLib.Variant("b", count > 0), "progress": GLib.Variant("d", progress), "progress-visible": GLib.Variant("b", True), "urgent": GLib.Variant("b", False)}))); bus.flush_sync()
tell(12, 0.4); time.sleep(6)' & sleep 3; photo $U 15i-badge; say "an app has a number and its progress on its icon" has '.badges["org.dynos.vault"] | tostring' '{"count":12,"percent":40,"urgent":false}'; wait $!; sleep 1
say "and they go with the app" has '.badges | tostring' '{}'
as cp "$H/.config/dynos/desktop.json" /tmp/desktop.json 2>/dev/null || echo '{}' > /tmp/desktop.json; as sh -c "mkdir -p '$H/.config/dynos'; jq '.cornerBottomLeft = \"mission\"' /tmp/desktop.json > '$H/.config/dynos/desktop.json'"; sleep 2
size=$(as hyprctl -j monitors | jq -r '.[0].height / .[0].scale | floor'); as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = 400, y = 400 }))" >/dev/null; sleep 0.5; as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = 0, y = $((size-1)) }))" >/dev/null; sleep 2
photo $U 15j-corner; say "a corner of the screen opens Mission Control" has .overview all; key esc; as cp /tmp/desktop.json "$H/.config/dynos/desktop.json"; as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = 640, y = 400 }))" >/dev/null; sleep 1

# Dynio: a typed question, then a spoken one, over a sound card that hears what it plays
say "Dynio runs" as dynio status
as timeout 60 dynio ask "What is 12 times 12?" > "$r/dynio-typed.txt" 2>&1; photo $U 15c-dynio-typed; note "Dynio, typed: $(tr '\n' ' ' < "$r/dynio-typed.txt")"
say "Dynio answers a typed question" grep -q 144 "$r/dynio-typed.txt"; sleep 10; photo $U 15d-dynio-gone
as pactl load-module module-null-sink sink_name=loop >/dev/null; as pactl set-default-sink loop; as pactl set-default-source loop.monitor; sleep 1
as sh -c 'pw-record --target loop -P stream.capture.sink=true /tmp/question.wav & p=$!; sleep 1; timeout 60 dynio say "What is twelve times twelve?"; sleep 1; kill -INT $p' >/dev/null 2>&1; note "the question: $(stat -c %s /tmp/question.wav 2>&1) bytes"
as sh -c 'timeout 90 dynio listen >/dev/null 2>&1; sleep 0.8; pw-play /tmp/question.wav' & sleep 3.2; photo $U 15e-dynio-hears; wait $!; sleep 5; photo $U 15f-dynio-answers
as journalctl --user -u dynio --no-pager > "$r/dynio.log" 2>&1

# Its own sounds, only for moments that matter. The first was played when the desktop came.
say "the desktop has greeted" test -d "$X/dynos-greeted"
as sh -c 'pw-record --target loop -P stream.capture.sink=true /tmp/heard.wav & p=$!; sleep 1; qs -p /usr/share/dynos/shell ipc call desktop sound complete; sleep 2; kill -INT $p' >/dev/null 2>&1
heard=$(as ffmpeg -hide_banner -i /tmp/heard.wav -af volumedetect -f null - 2>&1 | sed -n 's/.*max_volume: \(-*[0-9]*\).*/\1/p'); note "loudest: $heard dB"; say "a sound is heard" test "${heard:--99}" -gt -45

fi
menus() { desk state | jq -c '[.menus, .open, .items]'; }
echo '<title>waiting</title><body style="margin:0;height:100vh;overflow:hidden;background:#8ab" onmousedown="document.title=`at ${event.clientX} ${innerWidth-event.clientX} ${innerHeight-event.clientY}`">' > /tmp/click.html; chmod 666 /tmp/click.html
echo 'a line of text' > /tmp/note.txt; chmod 666 /tmp/note.txt
if does apps; then
# Menus that apps hand over, and Option on its own
as sh -c 'firefox about:blank & sleep 0.1' >/dev/null 2>&1; for _ in {1..40}; do [[ $(active .class) == firefox ]] && break; sleep 1; done; sleep 10
note "compositor: $(as hyprctl dynos menus)"; note "Firefox: $(menus)"
say "Firefox hands over its menus" bash -c "[[ '$(desk state | jq -r '.menus|join(",")')' == *Bookmarks* ]]"
key alt; sleep 1.5; photo $U 16-option-firefox; note "Option: $(menus)"; say "Option opens them" bash -c "[[ '$(desk state | jq -r .open)' == bar* ]]"; say "with something in them" bash -c "(( $(desk state | jq '.items|length') > 5 ))"; key alt
say "and closes them" bash -c "[[ '$(desk state | jq -r .open)' != bar* ]]"
as sh -c 'libreoffice --writer --norestore & sleep 0.1' >/dev/null 2>&1; for _ in {1..60}; do [[ $(active .class) == libreoffice-writer ]] && break; sleep 1; done; sleep 12
note "LibreOffice: $(menus)"; p=$(active .pid); note "on the bus: $p, $(as busctl --user list --unique --no-legend | awk -v p="$p" '$2 == p || $3 ~ /soffice/ {print $1, $2, $3}' | tr '\n' ';') $(for n in $(as busctl --user list --unique --no-legend | awk '$3 ~ /soffice/ {print $1}'); do as busctl --user --timeout=5 tree --list "$n" 2>&1 | grep -E 'window|rror|imeout' | head -4; done | tr '\n' ' ')"; say "LibreOffice hands over its menus" bash -c "[[ '$(desk state | jq -r '.menus|join(",")')' == *Styles* ]]"
key alt; sleep 1.5; photo $U 17-option-libreoffice; note "Option: $(menus)"; say "and what is in them" bash -c "(( $(desk state | jq '.items|length') > 5 ))"; key alt
# Another popup of the island: the names of the menus make room for it, Option brings them back, and so does closing it.
for p in dashboard calendar; do as qs -c dynoshell ipc call island toggle $p; sleep 2; photo $U 17-popup-$p; as qs -c dynoshell ipc call island toggle $p; sleep 1.5; done; photo $U 17-popup-gone
as qs -c dynoshell ipc call island toggle dashboard; sleep 1.5; key alt; sleep 1.5; photo $U 17-popup-option; say "Option opens the menus from another popup" bash -c "[[ '$(desk state | jq -r .open)' == bar* ]]"; key alt
as qs -p /usr/share/dynos/shell ipc call desktop shortcuts; sleep 1.5; photo $U 17-shortcuts; key esc
as qs -c dynoshell ipc call island settingsPage updates; sleep 4; corners settings; photo $U 17-updates; key meta_l-w; sleep 1
# What an app draws has to lie whole inside the round corners, whatever it was made with (dynos/Room.cpp)
corners libreoffice
read -r x y w h <<< "$(body)"; for i in 0 6; do as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = $((x+668+i)), y = $((y+80)) }))" >/dev/null; sleep 1.5; done; photo $U 17a-libreoffice-keys
key meta_l-q; sleep 2; key ret; sleep 2
# Vault: the app for folders, its menus, and what it does with a file
as mkdir -p "$H/Documents"; as sh -c "echo an apple > '$H/Documents/apple.txt'"; opens vault 'org.dynos.Vault' xdg-open "$H"; photo $U 17h-vault; note "Vault: $(menus)"
say "Vault hands over its menus" bash -c "[[ '$(desk state | jq -r '.menus|join(",")')' == *,Go,* ]]"
key alt; sleep 1.5; photo $U 17k-option-vault; say "and what is in them" bash -c "[[ '$(desk state | jq -r '.items|tostring')' == *'New Folder with Selection'* ]]"; key alt
pkill -u $U nautilus; sleep 1; as gdbus call --session --dest org.freedesktop.FileManager1 --object-path /org/freedesktop/FileManager1 --method org.freedesktop.FileManager1.ShowItems "['file://$H/Documents/apple.txt']" '' 2>&1 | tail -2; sleep 4; photo $U 17i-vault-shows
key meta_l-backspace; sleep 2; say "Command Backspace puts a file into the Trash" test -e "$H/.local/share/Trash/files/apple.txt" -a ! -e "$H/Documents/apple.txt"
key meta_l-z; sleep 2; say "and Command Z brings it back" test -e "$H/Documents/apple.txt"; photo $U 17j-vault-back; key meta_l-q; sleep 1
opens files 'Nautilus' nautilus --new-window /usr
opens editor 'TextEditor' gnome-text-editor --standalone /tmp/note.txt
key meta_l-a; key meta_l-c; key right; key meta_l-v; key meta_l-s; sleep 1; note "after Copy, Paste and Save: $(tr '\n' '|' < /tmp/note.txt)"
say "Command A, C, V and S do what they do on a Mac" test "$(grep -o 'a line of text' /tmp/note.txt | wc -l)" = 2
opens editor-x11 'text-editor|TextEditor' env GDK_BACKEND=x11 gnome-text-editor --standalone /tmp/note.txt; say "that one runs in Xwayland" test "$(active .xwayland)" = true
opens terminal 'kitty' kitty
opens quantum 'org.dynos.Quantum' xdg-terminal-exec
PAUSE=0.2; key l s spc slash ret; key f a l s e ret; key meta_l-d; sleep 2; key l s ret; PAUSE=2; sleep 1; photo $U 17f-quantum; note "Quantum: $(menus)"
key alt; sleep 1.5; photo $U 17l-option-quantum; say "Quantum hands over its menus" bash -c "[[ '$(desk state | jq -r '.items|tostring')' == *'New Tab With'*'Split Right'* ]]"; key alt
key alt-meta_l-t; sleep 4; photo $U 17g-quantum-drop; say "the drop window comes" bash -c "[[ '$(active .title)' == 'Drop-down Quantum' ]]"; note "drop window: $(active '[.at,.size,.pinned]|tostring')"
key alt-meta_l-t; sleep 2; say "and goes" bash -c "[[ '$(active .title)' != 'Drop-down Quantum' ]]"
SETTLE=12 opens chromium 'hromium' chromium --password-store=basic --user-data-dir=/tmp/chromium-test about:blank
note "Chromium by itself runs in Xwayland: $(active .xwayland)"; key alt-f; sleep 1; photo $U 17d-chromium-keys; key esc
# A menu of an X11 app is a window of its own, with its shadow in it: around the menu it may only get darker, never like glass.
pkill -u $U -x chromium; sleep 3; SETTLE=12 opens chromium-x11 'hromium' chromium --ozone-platform=x11 --password-store=basic --user-data-dir=/tmp/chromium-x11 about:blank
as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = 100, y = 700 }))" >/dev/null; sleep 1; as grim /tmp/before.png; key alt-f; sleep 1; as grim /tmp/after.png; cp /tmp/after.png "$r/17d-chromium-x11-menu.png"
read -r x y w h <<< "$(as hyprctl -j clients | jq -r --argjson all "$(as hyprctl -j activewindow | jq '.size[0]')" '[.[] | select(.xwayland and .mapped and .size[0] != $all and (.class == "" or (.class | test("hromium"))))] | sort_by(.size[0] * .size[1]) | last | [.at[], .size[]] | map(tostring) | join(" ")')"
strip="4x$((h/2))+$((x+3))+$((y+h/4))"; was=$(magick /tmp/before.png -crop "$strip" +repage -format '%[fx:mean]' info:); is=$(magick /tmp/after.png -crop "$strip" +repage -format '%[fx:mean]' info:)
note "the menu: $x $y $w $h; beside it $was before, $is with it"; say "the menu of an X11 app has one frame" awk "BEGIN { exit !($w > 100 && $is <= $was + 0.004) }"; key esc
# Apps of all kinds: with a bar from us, with one of their own, and with none
opens video 'mpv' mpv --idle --force-window
# Photon: a real film plays in its own colours and the desktop is told where it is; the screen is recorded, and the shortcut ends that.
# While a film plays, the bar rests with the pointer: so the pointer moves while the lights are looked for.
as ffmpeg -v error -f lavfi -i 'testsrc2=s=1280x720:r=30:d=90,format=gbrp,scale=out_color_matrix=bt709:out_range=tv,format=yuv420p,setparams=range=tv:color_primaries=bt709:color_trc=bt709:colorspace=bt709' -f lavfi -i 'sine=330:d=90' -c:v libx264 -preset ultrafast -c:a aac -y /tmp/Film.mp4
nudge() { local i; for i in {1..900}; do as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = $((1200 + i % 2 * 9)), y = 700 }))" >/dev/null; sleep 0.8; done; }; nudge & hand=$!
opens photon 'org.dynos.Photon' dynos-photon /tmp/Film.mp4; photo $U 17r-photon; kill $hand 2>/dev/null; wait $hand 2>/dev/null
player() { as gdbus call --session --dest org.mpris.MediaPlayer2.photon --object-path /org/mpris/MediaPlayer2 --method org.freedesktop.DBus.Properties.Get org.mpris.MediaPlayer2.Player "$1" 2>&1; }; spot() { player Position | grep -o '[0-9]*' | tail -1; }
say "a film plays in Photon" bash -c "[[ '$(desk state | jq -r '.menus|join(",")')' == *Edit* ]]"
was=$(spot); sleep 3; is=$(spot); note "Photon: from $was to $is in 3 s, $(player PlaybackStatus)"; say "and the desktop knows where it is" test "$((is - was))" -gt 2000000 -a "$((is - was))" -lt 5000000
key spc; note "after Space: $(player PlaybackStatus)"; say "Space stops it for a while" bash -c "[[ \"$(player PlaybackStatus)\" == *Paused* ]]"; sleep 2
# The same picture out of the file, by ffmpeg: in the window, between the bar and the controls, it is the same. 25 dB is an error of
# 14 in 255; one picture earlier or later still has that, and colours that are added up have less than 10.
read -r x y w h <<< "$(body)"; as grim -g "$x,$y ${w}x$h" /tmp/shown.png; as ffmpeg -v error -ss "$(awk "BEGIN { printf \"%.3f\", $(spot) / 1e6 - 0.005 }")" -i /tmp/Film.mp4 -frames:v 1 -vf "scale=$w:$h,format=rgb24" -y /tmp/meant.png; cp /tmp/shown.png "$r/17r-photon-shown.png"; cp /tmp/meant.png "$r/17r-photon-meant.png"
near=$(as ffmpeg -i /tmp/shown.png -i /tmp/meant.png -lavfi '[0]crop=iw:ih/2:0:ih/5,format=gbrp[a];[1]crop=iw:ih/2:0:ih/5,format=gbrp[b];[a][b]psnr' -f null - 2>&1 | grep -o 'average:[0-9a-z.]*' | cut -d: -f2)
say "the film has its colours in the window ($near dB)" awk "BEGIN { exit !(\"$near\" == \"inf\" || \"$near\" + 0 >= 25) }"; key meta_l-q; sleep 1
as sh -c 'dynos-photon --record screen >/dev/null 2>&1 & sleep 0.1'; for _ in {1..30}; do [[ $(active .class) == org.dynos.Photon ]] && break; sleep 1; done; sleep 3; photo $U 17s-photon-record
say "the window for a recording has its size ($(active '.size|tostring'))" test "$(active '.size|tostring')" = '[640,540]'; corners photon-record
key ret; sleep 11; photo $U 17t-photon-recording; note "recorders: $(pgrep -a wf-recorder | cut -c1-400)"; key ctrl-meta_l-esc; for _ in {1..20}; do film=$(find "$H" -name 'Screen Recording*.mp4' -size +0 2>/dev/null | head -1); [[ -n $film ]] && ! pgrep -u $U ffmpeg >/dev/null && break; sleep 1; done
facts=$(as ffprobe -v error -select_streams v -show_entries stream=codec_name,width,height,avg_frame_rate,color_range,color_space:format=duration -of default=nw=1 "$film" 2>&1 | tr '\n' ' '); note "the recording: ${film##*/}: $facts"
say "Photon records the screen" bash -c "[[ '$facts' == *codec_name=h264*duration=* ]] && awk 'BEGIN { exit !(\"${facts##*duration=}\" + 0 > 4) }'"; say "and no recorder stays behind" bash -c "! pgrep wf-recorder"
for _ in {1..30}; do [[ $(active .title) == 'Screen Recording'* ]] && break; sleep 1; done
for _ in {1..30}; do shape=$(active '.size|"\(.[0]) \(.[1])"'); [[ $shape == "800 500" ]] || break; sleep 1; done; sleep 2; photo $U 17u-photon-recorded; say "what was recorded is opened" bash -c "[[ '$(active .title)' == 'Screen Recording'*Photon ]]"
say "in the shape of the screen ($shape)" awk "BEGIN { split(\"$shape\", s, \" \"); exit !(s[1] > 800 && (s[1] / s[2] - 1.6)^2 < 0.0001) }"
# It has the keyboard: when it has come to its end, the bar is there, and only Space can make it play again.
for _ in {1..60}; do [[ $(player PlaybackStatus) == *Paused* ]] && break; sleep 1; done; sleep 1; say "it has its three lights ($(lights photon-recorded))" grep -q ok /tmp/lights.txt
was=$(player PlaybackStatus); key spc; for _ in {1..10}; do is=$(player PlaybackStatus); [[ $is == *Playing* ]] && break; sleep 0.5; done; say "Space plays it again (from $was to $is)" test "$was$is" = "(<'Paused'>,)(<'Playing'>,)"
note "complaints of Photon: $(journalctl -b --no-pager -t dynos-photon 2>/dev/null | cut -d: -f4- | sort | uniq -c | sort -rn | head -5 | tr '\n' ';' | cut -c1-500)"; pkill -u $U dynos-photon; sleep 1
# A film out of a page (Firefox and Chromium name it so): a picture without a bar, at the lower right, on every desktop.
as sh -c 'mpv --idle --force-window --geometry=480x270 --title="Picture-in-Picture" >/dev/null 2>&1 & sleep 0.1'; film() { as hyprctl -j clients | jq -r ".[] | select(.title == \"Picture-in-Picture\") | $1"; }
for _ in {1..20}; do [[ -n $(film .address) ]] && break; sleep 0.5; done; sleep 2; note "the film: $(film '[.at, .size, .pinned, .tags] | tostring')"; photo $U 17e-picture
say "a film out of a page is a picture that stays" bash -c "[[ '$(film '.pinned and (.tags | any(startswith("dynos-picture"))) and (.tags | any(startswith("dynos-room")) | not) and .at[0] + .size[0] > 1200')' == true ]]"; as sh -c 'pkill -f "title=Picture-in-Picture"'; sleep 1
opens archive 'oller' file-roller
opens calculator 'peed[Cc]runch' speedcrunch
# Prism: a PDF of a few pages that is turned and saved, the sheet to print, and a picture in a second window of the same program
as python3 - /tmp/Optics.pdf <<'PY'
import sys
words = ["When a ray of light passes from one medium into another it changes", "its direction. The sine of the angle of incidence stands in a fixed", "ratio to the sine of the angle of refraction, and this ratio depends", "on nothing but the two media and the color of the light.", ""]
def page(n): return ("BT /B 28 Tf 72 740 Td (Optics, Part %d) Tj ET BT /F 13 Tf 72 700 Td 20 TL %sET 0.86 0.2 0.18 RG 3 w 110 150 m 300 250 l 500 190 l S 0.1 0.35 0.75 RG 110 250 m 500 250 l S" % (n, "".join("(%s) Tj T* " % w for w in words * 4))).encode()
all = [b"<< /Type /Catalog /Pages 2 0 R >>", b"<< /Type /Pages /Count 3 /Kids [5 0 R 7 0 R 9 0 R] >>", b"<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica >>", b"<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica-Bold >>"]
for n in 1, 2, 3: all += [b"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 595 842] /Resources << /Font << /F 3 0 R /B 4 0 R >> >> /Contents %d 0 R >>" % (4 + 2 * n), b"<< /Length %d >>\nstream\n%s\nendstream" % (len(page(n)), page(n))]
out, at = b"%PDF-1.4\n", []
for i, o in enumerate(all, 1): at.append(len(out)); out += b"%d 0 obj\n%s\nendobj\n" % (i, o)
end = len(out); out += b"xref\n0 %d\n0000000000 65535 f \n" % (len(all) + 1) + b"".join(b"%010d 00000 n \n" % a for a in at) + b"trailer << /Size %d /Root 1 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(all) + 1, end)
open(sys.argv[1], "wb").write(out)
PY
as magick -size 2400x1600 gradient:'#f4c987-#6d8fb5' -fill '#48607a' -draw 'polygon 0,1050 500,760 1000,1020 1600,700 2400,1000 2400,1600 0,1600' -fill '#26384a' -draw 'polygon 0,1300 700,1080 1500,1340 2400,1150 2400,1600 0,1600' -quality 92 /tmp/Hills.jpg
opens prism-pdf 'org.dynos.Prism' dynos-prism /tmp/Optics.pdf; photo $U 17f-prism-pdf; note "Prism: $(active .title), $(menus)"
say "Prism hands over its menus" bash -c "[[ '$(desk state | jq -r '.menus|join(",")')' == *,Go,* ]]"
key meta_l-p; sleep 3; photo $U 17f-prism-print; key esc
key meta_l-r; key meta_l-s; sleep 2; say "a page that is turned is saved" bash -c "pdfinfo -f 1 -l 1 /tmp/Optics.pdf | grep -q 'rot: *90'"
opens prism-picture 'org.dynos.Prism' dynos-prism /tmp/Hills.jpg; photo $U 17g-prism-picture
say "one Prism has both windows" test "$(active .title | cut -d' ' -f1), $(pgrep -u $U -xc dynos-prism)" = "Hills.jpg, 1"
as grim -g "1560,560 220x500" /tmp/before.png; key shift-meta_l-c; sleep 2; photo $U 17g-prism-light; as grim -g "1560,560 220x500" /tmp/after.png; say "Shift Command C brings the light and the colors" bash -c "! cmp -s /tmp/before.png /tmp/after.png"; key meta_l-q; sleep 1; say "Command Q closes them" bash -c "! pgrep -u $U -x dynos-prism"
mkdir -p /tmp/electron; echo '{"name":"probe","version":"1.0.0","main":"main.js"}' > /tmp/electron/package.json
cat > /tmp/electron/main.js <<'JS'
const { app, BrowserWindow } = require("electron")
app.setName("electron-" + process.env.KIND)
app.whenReady().then(() => new BrowserWindow({ width: 900, height: 600, frame: process.env.KIND === "plain", title: process.env.KIND }).loadURL("data:text/html,<body style='background:%23ddd'>"))
JS
chmod -R a+rX /tmp/electron
for kind in plain bare; do for on in wayland x11; do opens "electron-$kind-$on" '[Ee]lectron|probe' env KIND=$kind electron --ozone-platform=$on --user-data-dir=/tmp/electron-$kind-$on /tmp/electron; key meta_l-q; sleep 1; done; done
mkdir -p /tmp/mail; echo 'user_pref("app.use_without_mail_account", true); user_pref("mailnews.start_page.enabled", false);' > /tmp/mail/user.js; chown -R $U /tmp/mail
SETTLE=15 opens thunderbird 'hunderbird' thunderbird --profile /tmp/mail
photo $U 17b-corners
SETTLE=12 opens firefox 'firefox' firefox --new-window file:///tmp/click.html
read -r x y w h <<< "$(body)"
click $((x+3)) $((y+h/2)); note "a click at the left: $(active .title)"; say "a click in the room at the left reaches the app's edge" bash -c "[[ '$(active .title)' == 'at 0 '* ]]"
click $((x+w-4)) $((y+h/2)); note "and at the right: $(active .title)"; say "and at the right" bash -c "[[ '$(active .title)' =~ ^at\ [0-9]+\ 1\  ]]"
click $((x+w/2)) $((y+h-4)); note "and at the bottom: $(active .title)"; say "and at the bottom" bash -c "[[ '$(active .title)' =~ ^at\ [0-9]+\ [0-9]+\ 1( |$) ]]"
fi; if does fingers; then
# Fingers on a trackpad: three hold and drag, with Command they move the window below them, with Option too they resize it.
# A virtual machine without a graphics card draws a few pictures a second when all of these apps are open, and then no hand is
# steady. So this part has a small screen, no blur and one app: it is about what fingers do, not about how smooth it looks.
pkill -u $U -x 'chromium|thunderbird|mpv|kitty|speedcrunch|soffice.bin|electron|firefox|file-roller|gnome-text-edit|nautilus|dynos-quantum'; sleep 3
as hyprctl eval 'hl.config({ decoration = { blur = { enabled = false }, shadow = { enabled = false } } }); hl.monitor({ output = "Virtual-1", mode = "1280x800", position = "0x0", scale = 1 })'; sleep 4
modprobe uinput; hand() { python3 /run/test/fingers.py "$@" 2>&1 | tail -3; }
quick() { local t0 t1 i; for i in {1..30}; do t0=$(date +%s%N); as hyprctl cursorpos >/dev/null; t1=$(date +%s%N); (( t1 - t0 < 60000000 )) && { note "the compositor answers in $(( (t1 - t0) / 1000000 )) ms, load $(cut -d' ' -f1 /proc/loadavg)"; return; }; sleep 1; done; note "the compositor stays slow: $(( (t1 - t0) / 1000000 )) ms"; }
where() { as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = $1, y = $2 }))" >/dev/null; sleep 0.3; }
beside() { echo $(( $(active '.at[0]') - $(as hyprctl cursorpos | cut -d, -f1) )); }     # from the pointer to the window
desktop() { as hyprctl -j activeworkspace | jq .id; }
cat > /tmp/fingers.html <<'H'
<title>fingers</title><body style="margin:0;font:28px sans-serif" onmousedown="last = event.ctrlKey || event.metaKey ? 'with Command' : 'without'; document.title = 'click ' + last">
<script>var last = ''; document.onselectionchange = () => { const n = String(getSelection()).length; if (n && last != 'with Command') document.title = 'selected ' + n }
for (let i = 0; i < 40; i++) document.write('What goes up must come down, says the apple to the tree. '.repeat(4) + '<br>')</script><style>body { white-space: nowrap; overflow: hidden }</style>
H
# With a profile of its own: the one that was ended just now brings its old window back, and that one would get the fingers.
chmod 666 /tmp/fingers.html; as mkdir -p /tmp/fingers; as sh -c 'firefox --new-instance --profile /tmp/fingers file:///tmp/fingers.html & sleep 0.1' >/dev/null 2>&1; for _ in {1..40}; do [[ $(active .title) == fingers* ]] && break; as hyprctl eval 'hl.dispatch(hl.dsp.focus({ window = "title:^fingers" }))' >/dev/null; sleep 1; done; sleep 6; note "the page for the fingers: $(active .title), of $(as hyprctl -j clients | jq -c '[.[].title]')"
as hyprctl eval 'hl.dispatch(hl.dsp.window.resize({ x = 760, y = 440 }))' >/dev/null; as hyprctl eval 'hl.dispatch(hl.dsp.window.move({ x = 260, y = 140, relative = false }))' >/dev/null; sleep 2; quick
note "screen: $(as hyprctl -j monitors | jq -r '.[0] | [.width, .height, .scale] | tostring'), window: $(body)"
read -r x y w h <<< "$(body)"; mx=$((x+w/2)); my=$((y+h/2)); note "trackpad: $(as hyprctl -j devices | jq -c '[.mice[].name]')"
where $((mx-250)) $my; hand 3 25 0 0.6; note "three fingers: $(active .title)"; say "three fingers select text" bash -c "[[ '$(active .title)' =~ ^selected\ [0-9]{2,} ]]"; photo $U 17m-three-fingers
where $mx $my; hand --keys meta 1 0 0 0; note "Command and a click: $(active .title)"; say "Command and a click reach the app" bash -c "[[ '$(active .title)' == 'click with Command'* ]]"
was="$(active '.at|tostring') $(active '.size|tostring')"; where $mx $my; quick; hand --keys meta --rest 0.3 3 -25 6 1; is="$(active '.at|tostring') $(active '.size|tostring')"; note "Command and three fingers: $was, then $is"
say "they move the window from anywhere in it" test "${was% *}" != "${is% *}" -a "${was#* }" = "${is#* }"
read -r x y w h <<< "$(body)"; was=$(active '.size[0]'); where $((x+w*3/4)) $((y+h*3/4)); hand --keys meta,alt --rest 0.3 3 -20 -8 1; note "with Option: $was, then $(active '.size[0]') wide"; say "with Option they resize it" test "$(active '.size[0]')" -lt $((was-30))
read -r x y w h <<< "$(body)"; where $((x+w/2)) $((y+h/2)); was=$(beside); hand --keys meta 3 30 0 0.12; sleep 1; note "thrown: $was from the pointer, then $(beside)"; say "a window that is thrown flies on" test $(( $(beside) - was )) -gt 40; photo $U 17n-thrown
# Carried to an edge of the screen: a pane of glass shows the place first, then the window fills it, and it is as large as before when it is carried away.
as hyprctl eval 'hl.dispatch(hl.dsp.window.resize({ x = 760, y = 440 }))' >/dev/null; as hyprctl eval 'hl.dispatch(hl.dsp.window.move({ x = 260, y = 140, relative = false }))' >/dev/null; sleep 1.5
part() { local x y w h l t R b W H; read -r x y w h <<< "$(body)"; read -r l t R b W H <<< "$(as hyprctl -j monitors | jq -r '.[0] | [.reserved[], .width / .scale, .height / .scale] | map(floor | tostring) | join(" ")')"
    awk -v x=$x -v y=$y -v w=$w -v h=$h -v l=$l -v t=$t -v R=$R -v b=$b -v W=$W -v H=$H -v px=$1 -v py=$2 -v pw=$3 -v ph=$4 'function near(a, b) { return (a-b)^2 <= 4 }
        BEGIN { fw = W-l-R-6; fh = H-t-b-6; exit !(near(x, l+6+fw*px) && near(y, t+6+fh*py) && near(w, fw*pw-6) && near(h, fh*ph-6)) }'; }
was=$(active '.size|tostring'); read -r x y w h <<< "$(body)"; where $((x+80)) $((y+20)); hand --keys meta --rest 4 3 -60 0 0.6 & sleep 5; photo $U 17p-edge-shown; wait $!; sleep 1.5; note "at the left edge: $(body), pointer $(as hyprctl cursorpos)"
say "carried to the left edge it fills the left half" part 0 0 0.5 1; photo $U 17q-edge-half
read -r x y w h <<< "$(body)"; where $((x+w/2)) $((y+20)); hand --keys meta --rest 0.3 3 25 12 1; sleep 1; note "carried away: $(active '[.at,.size]|tostring'), before $was"; say "carried away it is as large as before" test "$(active '.size|tostring')" = "$was"
read -r x y w h <<< "$(body)"; where $((x+w/2)) $((y+20)); hand --keys meta --rest 0.6 3 0 -60 0.8; sleep 1.5; note "at the top: $(body)"; say "carried to the top it fills the screen" part 0 0 1 1
as hyprctl dynos edges off >/dev/null; as hyprctl dynos part active back >/dev/null; sleep 1; read -r x y w h <<< "$(body)"; where $((x+w/2)) $((y+20)); hand --keys meta --rest 0.6 3 0 -60 0.8; sleep 1.5; say "switched off, an edge asks for nothing" test "$(active '.size|tostring')" = "$was"
as hyprctl dynos edges on >/dev/null; as hyprctl dynos part active zoom >/dev/null; sleep 1.5; say "Zoom fills the screen" part 0 0 1 1; as hyprctl dynos part active zoom >/dev/null; sleep 1.5; say "Zoom brings it back" test "$(active '.size|tostring')" = "$was"; as hyprctl dynos part active 0.5 0.5 0.5 0.5 >/dev/null; sleep 1.5; say "a quarter is a quarter" part 0.5 0.5 0.5 0.5; as hyprctl dynos part active back >/dev/null; sleep 1.5
was=$(desktop); hand 4 -45 0 0.35; sleep 1; is=$(desktop); note "four fingers: desktop $was, then $is"; say "four fingers go to the next desktop" test "$is" -gt "$was"; hand 4 45 0 0.35; sleep 1; say "and back" test "$(desktop)" = "$was"
hand --keys meta 4 -45 0 0.35; sleep 1.5; say "with Command they take the window along" test "$(active .title | cut -c1-5)" != null -a "$(desktop)" -gt "$was"; hand --keys meta 4 45 0 0.35; sleep 1.5
hand 4 0 -40 0.6; sleep 1.5; photo $U 17o-four-fingers-up; note "overview: $(desk state | jq -r .overview)"; say "four fingers up: Mission Control" has .overview all; key esc
pkill -u $U -x firefox; as hyprctl eval 'hl.monitor({ output = "Virtual-1", mode = "2560x1600", position = "0x0", scale = 1 }); hl.config({ decoration = { blur = { enabled = true }, shadow = { enabled = true } } })'; sleep 5
as sh -c 'firefox --new-window file:///tmp/click.html & sleep 0.1' >/dev/null 2>&1; for _ in {1..40}; do [[ $(active .class) == firefox ]] && break; sleep 1; done; sleep 5 # its first start with this profile takes a while
key ctrl-meta_l-f; sleep 2; note "full screen: $(active '[.at,.size,.fullscreen]|tostring')"; say "an app that fills the screen gets all of it" bash -c "[[ '$(active '[.at,.size]|tostring')' == '[[0,0],[2560,1600]]' ]]"; photo $U 17c-full-screen; key ctrl-meta_l-f; sleep 2
corners firefox-again
read -r x y w h <<< "$(body)"; click $((x+w-30)) $((y+72)); sleep 1; photo $U 17e-firefox-keys; key esc
say "corners of windows are 32 px" bash -c "[[ $(as hyprctl -j getoption decoration:rounding | jq .int) == 32 ]]"
fi; if does essentials; then
essentials_work
# Light and dark: what the sun or the user says reaches every app
mode() { jq -r "$1" $H/.config/dynoshell/settings.json; }
note "the sun: $(mode .appearanceSun), $(readlink -f /etc/localtime), $(date +%H:%M)"; say "light and dark follow the sun" bash -c "[[ '$(mode .appearanceAuto)' == true && '$(mode .appearanceSun)/$(mode .appearanceMode)' =~ ^(day/light|night/dark)$ ]]"
as sh -c 'gnome-text-editor --standalone /tmp/note.txt & soffice --norestore --nologo --writer /tmp/note.txt & speedcrunch & sleep 0.1' >/dev/null 2>&1; sleep 14
for want in light dark light; do
    [[ $(mode .appearanceMode) == "$want" ]] || as qs -c dynoshell ipc call toggles darkmode; sleep 3
    note "$want: $(mode .appearanceMode), $(as gsettings get org.gnome.desktop.interface color-scheme), $(as gsettings get org.gnome.desktop.interface gtk-theme), $(mode .wallpaperPath)"
    scheme=$(as gsettings get org.gnome.desktop.interface color-scheme); paper=$(mode .wallpaperPath)
    say "apps turn $want" test "${scheme//\'/} ${paper##*-}" = "$([[ $want == dark ]] && echo prefer-dark || echo default) $want.jpg"; photo $U 19-$want
done
fi
photo $U 18-end; desk state > "$r/state-2.json"

journalctl --since "$began" --no-pager _SYSTEMD_USER_UNIT=dynos-desktop.service > "$r/desktop-journal.txt"; cp "$X"/hypr/*/hyprland.log "$r/" 2>/dev/null; cp $H/.local/state/dynos/*.log "$r/" 2>/dev/null
find "$X/quickshell" -name '*.log' -exec sh -c 'cp "$1" "$2/quickshell-$(basename "$(dirname "$1")").log"' _ {} "$r" \; 2>/dev/null
# A virtual machine has no graphics card, which Quickshell calls an error.
faults=$(grep -E 'ERROR|TypeError|ReferenceError|Binding loop|is not defined' "$r/desktop-journal.txt" | grep -cv 'Failed to find render device'); say "no mistakes in the desktop's log ($faults)" test "$faults" = 0
# It starts again by itself so soon that nothing else here would tell: once it had eaten all memory after each Mission Control.
again=$(as systemctl --user show dynos-desktop.service -p NRestarts --value); say "the desktop never had to start again ($again)" test "$again" = 0; say "nothing ran out of memory" bash -c "! grep -q oom-kill <<< \"\$(journalctl -k -b --no-pager | grep oom-kill | cut -c1-300 | tee /dev/stderr)\""
note "the most the desktop needed: $(( $(as systemctl --user show dynos-desktop.service -p MemoryPeak --value) >> 20 )) MB"
note "memory: $(free -m | awk 'NR==2{print $3 " MB used"}'), desktop $(ps -u $U -o rss=,args= | awk '/dynos\/shell/{s+=$1} END{print int(s/1024) " MB"}')"
save_logs desktop
(( failed == 0 )) && touch "$r/desktop.passed"
