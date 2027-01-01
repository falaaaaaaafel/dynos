#!/bin/bash
# compile-shell: every text is there by its sum, old ones go, one that is broken does no harm, and files in use are replaced and not written over.
t=$(cd "$(dirname "$0")/.."; pwd)/profile/airootfs/usr/local/lib/dynos/compile-shell; d=$(mktemp -d); failed=0
ok() { if [[ $2 == "$3" ]]; then echo "OK     $1"; else echo "FAILED $1: $2 instead of $3"; failed=1; fi; }
[[ -x /usr/lib/qt6/qmlcachegen ]] || { echo "skipped: no qmlcachegen"; exit 0; }
mkdir -p "$d/shell/part"; printf 'import QtQuick\nItem { property int a: 1 + 2 }\n' > "$d/shell/One.qml"; printf '.pragma library\nfunction two() { return 2 }\n' > "$d/shell/part/two.js"; echo 'Item {' > "$d/shell/Broken.qml"; echo text > "$d/shell/three.txt"
name() { local s; s=$(sha1sum < "$1"); echo "${s%% *}.qmlc"; }
"$t" "$d/out" "$d/shell"
ok "both are there" "$(ls "$d/out" | sort | tr '\n' ' ')" "$(printf '%s\n' "$(name "$d/shell/One.qml")" "$(name "$d/shell/part/two.js")" | sort | tr '\n' ' ')"
ok "it is bytecode of Qt" "$(head -c 7 "$d/out/$(name "$d/shell/One.qml")")" qv4cdat
ok "others may read it and only the owner writes" "$(stat -c %a "$d/out/$(name "$d/shell/One.qml")")" 644
old=$(name "$d/shell/One.qml"); kept=$(name "$d/shell/part/two.js"); was=$(stat -c %i "$d/out/$kept"); exec 7< "$d/out/$kept"; sum=$(sha1sum < "$d/out/$kept")
echo '// new' >> "$d/shell/One.qml"; "$t" "$d/out" "$d/shell"
ok "the new text is there and the old one gone" "$([[ -e $d/out/$(name "$d/shell/One.qml") && ! -e $d/out/$old ]] && echo yes)" yes
ok "a file in use stays whole" "$(sha1sum <&7)" "$sum"
ok "and is another one than the new" "$([[ $(stat -c %i "$d/out/$kept") != "$was" ]] && echo yes)" yes
ok "nothing else is left" "$(find "$d/out" -mindepth 1 ! -name '*.qmlc' | wc -l)" 0
"$t" "$d/none" "$d/nowhere"; ok "nothing to compile is no error" $? 0
find "$d" -delete; exit $failed
