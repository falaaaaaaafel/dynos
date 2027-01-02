#!/bin/bash
# Opens every app that the system shows, one after the other, and looks at its window: are the lights where the law wants them, is there one bar and
# not two, is anything cut by the round corners, does the room around it have stains (sweep.py measures the pictures and writes the table).
# usage: sweep.sh NEWFOLDER [ID | ID=COMMAND | -ID …]     without an ID: all that are shown; -ID leaves one out
# To be run in a session of dynOS that nobody works in (a virtual machine, or a Hyprland of its own), for it closes each window it has opened.
# BEFORE: what starts an app (env …), WAIT: seconds before the picture, MOST: seconds for a window to come, SCREEN: which one.
set -u; here=$(dirname "$(readlink -f "$0")"); out=$1; shift; mkdir "$out" || exit 1; read -ra before <<< "${BEFORE:-}"; table() { python3 -I "$here/sweep.py" "$@"; }
list=(); leave=(); for a in "$@"; do [[ $a == -* ]] && leave+=("${a#-}") || list+=("$a"); done
(( ${#list[@]} )) || mapfile -t list < <(table list)
windows() { hyprctl -j clients | python3 -c 'import json, sys; print(*[c["address"] for c in json.load(sys.stdin) if c["mapped"]])'; }
say() { hyprctl dispatch "$1" > /dev/null; }
for a in "${list[@]}"; do
    id=${a%%=*}; [[ " ${leave[*]-} " == *" $id "* ]] && continue
    [[ $a == *=* ]] && command=${a#*=} || command=$(table command "$id") || { echo "$id: no command"; continue; }
    old=$(windows); echo "$command" > "$out/$id.log"
    setsid "${before[@]}" bash -c "exec $command" >> "$out/$id.log" 2>&1 & started=$!
    new=; for ((i = 0; i < ${MOST:-40} * 5; i++)); do for w in $(windows); do [[ " $old " == *" $w "* ]] || new=$w; done; [[ $new ]] && break; sleep 0.2; done
    if [[ $new ]]; then
        sleep "${WAIT:-5}"; for w in $(windows); do [[ " $old " == *" $w "* ]] || new=$w; done    # some show a small window first
        say "hl.dsp.focus({ window = \"address:$new\" })"; sleep 0.5
        hyprctl -j clients > "$out/$id.json"; hyprctl dynotitlebars state > "$out/$id.bars"; grim ${SCREEN:+-o "$SCREEN"} "$out/$id.png"; echo "$id: seen"
    else echo "$id: no window"; fi
    for w in $(windows); do [[ " $old " == *" $w "* ]] || say "hl.dsp.window.close({ window = \"address:$w\" })"; done; sleep 0.7
    kill -- -$started 2>/dev/null; for i in {1..20}; do [[ $(windows) == "$old" ]] && break; sleep 0.2; done
    for p in $(hyprctl -j clients | python3 -c 'import json, sys; [print(c["pid"]) for c in json.load(sys.stdin) if c["address"] not in sys.argv[1:]]' $old | sort -u); do kill "$p"; done; sleep 0.3
done
table table "$out"
