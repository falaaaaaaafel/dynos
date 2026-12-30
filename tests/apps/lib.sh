# For the parts in this folder. desktop.sh has the rest: as, key, click, photo, say, note, active, opens …
F=$H/Downloads; as mkdir -p "$F"
get() {  # address, sha256 or -, name: a file of others, into Downloads
    local to=$F/$3; [[ -s $to ]] && return
    curl -fsSL --retry 4 --retry-all-errors -m 900 -o "$to" "$1" || { echo "FAILED to fetch $1"; failed=$((failed+1)); return 1; }
    [[ $2 == - ]] && note "$3: $(sha256sum "$to" | cut -d' ' -f1), $(stat -c %s "$to") bytes" || echo "$2  $to" | sha256sum -c --quiet || { echo "FAILED $3 is not what it was"; rm -f "$to"; return 1; }
    chown $U: "$to"
}
kind() { local t; t=$(as gio info -a standard::content-type "$F/$1" | sed -n 's/.*content-type: //p'); note "$1 is $t, opened by $(as env LC_ALL=C gio mime "$t" | sed -n '1s/.*: //p')"; }
now() { date +%s.%N; }
since() { awk -v a="$1" -v b="$(now)" 'BEGIN { printf "%.1f", b - a }'; }
clients() { as hyprctl -j clients | jq -c '[.[] | {class, title, at, size, xwayland, tags}]'; }
appears() {  # class (a pattern), seconds: waits for a window with that class; SECS says how long it took
    local from; from=$(now)
    while ! as hyprctl -j clients | jq -e --arg c "$1" 'any(.[]; .class | test($c; "i"))' >/dev/null 2>&1; do
        (( $(date +%s) - ${from%.*} > $2 )) && { SECS=never; return 1; }; sleep 0.1; done
    SECS=$(since "$from")
}
used() { free -m | awk 'NR == 2 { print $3 }'; }     # MB, without what is only cached
start() { as setsid -f "$@" >> "$r/${LOG:-out}.log" 2>&1; }
# As a person does it: the folder of the file in Vault, and two clicks on it. Vault is asked to choose the file, as other apps ask
# it with "Show in Vault"; under a chosen picture its name lies on blue, and that says where to click. CLICK is when.
twice() {
    local x y w h at= i; shut '^org.dynos.Vault$' 1
    as gdbus call --session --dest org.freedesktop.FileManager1 --object-path /org/freedesktop/FileManager1 --method org.freedesktop.FileManager1.ShowItems "['$(python3 -c 'import pathlib, sys; print(pathlib.Path(sys.argv[1]).as_uri())' "$1")']" "" >/dev/null
    for i in {1..50}; do [[ $(active .class) == org.dynos.Vault ]] && break; sleep 0.2; done; sleep "${2:-1.5}"
    for i in 1 2 3; do
        read -r x y w h <<< "$(active '"\(.at[0]) \(.at[1]) \(.size[0]) \(.size[1])"')"; as grim -g "$((x+212)),$((y+54)) $((w-212))x$((h-84))" /tmp/spot.png
        at=$(magick /tmp/spot.png -sample 50% -depth 8 txt:- | awk -F'[,:() ]+' 'NR > 1 && ($3-10)^2 < 200 && ($4-132)^2 < 200 && $5 > 240 { if (!n) top = $2; if ($2 < top + 9) { s += $1; n++ } } END { if (n) print int(s / n), top }')
        [[ $at ]] && break; sleep 1
    done
    [[ $at ]] || { echo "FAILED to find $1 in Vault"; failed=$((failed+1)); photo $U "lost-$(basename "$1")"; return 1; }
    as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = $((x + 212 + ${at% *})), y = $((y + 54 + ${at#* } - 37)) }))" >/dev/null; sleep 0.3
    [[ -z ${SHOW:-} ]] || photo $U "$SHOW"
    printf 'mouse_move 2 0\nmouse_move -2 0\nmouse_button 1\nmouse_button 0\nmouse_button 1\nmouse_button 0\n' > /run/test/keys/m.tmp; mv /run/test/keys/m.tmp /run/test/keys/m.key
    CLICK=$(now)
}
# The window of dynOS that asks: a picture of it, and yes. "gone" when it said so and went on by itself.
agree() { appears "$1" "${2:-30}" || return 1; sleep 1.5; [[ -z ${3:-} ]] || photo $U "$3"; press ret; }
# How long an app takes from the click on its picture in the launcher to its first window: with nothing of it in the memory, and again.
speed() {  # name, class, id of the entry
    local c w; shut "$2" 1; gone "$2" 15; sleep 4; sync; echo 3 > /proc/sys/vm/drop_caches; sleep 1
    start gtk-launch "$3"; appears "$2" 90; c=$SECS; sleep 5; shut "$2" 1; gone "$2" 15; sleep 4; start gtk-launch "$3"; appears "$2" 90; w=$SECS; sleep 3
    note "SPEED $1: $c s cold, $w s warm"
}
shut() {  # closes the windows of a class (a pattern), or all but the desktop's own
    as hyprctl -j clients | jq -r --arg c "${1:-.}" '.[] | select((.class | test($c; "i")) and (.class | test("^org.quickshell$") | not)) | .address' | while read -r a; do as hyprctl eval "hl.dispatch(hl.dsp.window.close({ window = \"address:$a\" }))" >/dev/null; done; sleep "${2:-2}"
}
gone() { for ((i = 0; i < $2 * 5; i++)); do as hyprctl -j clients | jq -e --arg c "$1" 'any(.[]; .class | test($c; "i"))' >/dev/null || return 0; sleep 0.2; done; return 1; }
typed() {  # text, one key after the other, as on a keyboard of the United States
    local i c k; for ((i = 0; i < ${#1}; i++)); do c=${1:i:1}; case $c in [a-z0-9]) k=$c;; [A-Z]) k=shift-${c,};; ' ') k=spc;; .) k=dot;; -) k=minus;; ,) k=comma;; /) k=slash;; _) k=shift-minus;; :) k=shift-semicolon;; '\') k=backslash;; '!') k=shift-1;; *) continue;; esac; echo "sendkey $k 40"; done > /run/test/keys/t.tmp
    mv /run/test/keys/t.tmp /run/test/keys/t.key; for _ in {1..300}; do [[ -e /run/test/keys/t.key ]] || break; sleep 0.1; done; sleep 0.6
}
press() { local k; for k in "$@"; do PAUSE=${GAP:-0.8} key "$k"; done; }
# What a family of processes takes, in MB: each page counted once and shared ones by their part (PSS).
weight() { local p s=0 n; for p in $(pgrep -u $U -f "$1"); do n=$(awk '/^Pss:/ { print $2 }' "/proc/$p/smaps_rollup" 2>/dev/null); s=$((s + ${n:-0})); done; echo $((s / 1024)); }
# Nobody touches this keyboard for minutes, and then the screen would go dark, and no picture could be taken of it.
( while sleep 40; do printf 'mouse_move 1 0\nmouse_move -1 0\n' > /run/test/keys/i.tmp; mv /run/test/keys/i.tmp /run/test/keys/i.key; done ) &
