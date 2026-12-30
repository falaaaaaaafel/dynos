# For the parts in this folder. desktop.sh has the rest: as, key, click, photo, say, note, active, opens …
F=$H/Downloads; as mkdir -p "$F"
get() {  # address, sha256 or -, name: a file of others, into Downloads
    local to=$F/$3; [[ -s $to ]] && return
    curl -fsSL --retry 4 --retry-all-errors -m 900 -o "$to" "$1" || { echo "FAILED to fetch $1"; failed=$((failed+1)); return 1; }
    [[ $2 == - ]] && note "$3: $(sha256sum "$to" | cut -d' ' -f1), $(stat -c %s "$to") bytes" || echo "$2  $to" | sha256sum -c --quiet || { echo "FAILED $3 is not what it was"; rm -f "$to"; return 1; }
    chown $U: "$to"
}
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
# As a person does it: the file alone in a folder, that folder in Vault, and two clicks on the file. CLICK is when. Vault's sizes
# are those of AppFrame.qml and Board.qml: a sidebar of 210, a margin of 14, a bar of 52, cells at least 108 wide.
twice() {
    local x y w; [[ -d $1 && $1 != *.app ]] || { as mkdir -p "$F/open/$(basename "$1")"; as ln -f "$1" "$F/open/$(basename "$1")/" 2>/dev/null || as cp -r "$1" "$F/open/$(basename "$1")/"; }
    [[ $1 == *.app || ! -d $1 ]] && set -- "$F/open/$(basename "$1")" "${@:2}"
    as setsid -f dynos-vault "$1" >/dev/null 2>&1; for _ in {1..50}; do [[ $(active .class) == org.dynos.Vault ]] && break; sleep 0.2; done; sleep "${2:-2}"
    read -r x y w <<< "$(active '"\(.at[0]) \(.at[1]) \(.size[0])"')"
    local across=$(((w - 210 - 28) / 108)); local cx=$((x + 210 + 14 + (w - 238) / (across > 0 ? across : 1) / 2)) cy=$((y + 52 + 42))
    as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = $cx, y = $cy }))" >/dev/null; sleep 0.4
    printf 'mouse_button 1\nmouse_button 0\nmouse_button 1\nmouse_button 0\n' > /run/test/keys/m.tmp; mv /run/test/keys/m.tmp /run/test/keys/m.key
    CLICK=$(now)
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
