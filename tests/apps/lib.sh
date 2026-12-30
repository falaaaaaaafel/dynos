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
