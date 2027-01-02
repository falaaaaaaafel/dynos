#!/bin/bash
# An app that is installed while the desktop runs has to appear in it, also the very first one of Flatpak: its folder comes into being only then.
# Usage: new-apps-test.sh [the quickshell to test]
set -u
qs=$(realpath "${1:-$(command -v qs)}"); at=$(mktemp -d); trap 'kill $shell 2>/dev/null; wait 2>/dev/null; rm -r -- "$at"' EXIT
mkdir -p "$at"/{home,run,shell,usr/share/applications,var}; chmod 700 "$at/run"
app() { printf '[Desktop Entry]\nType=Application\nName=%s\nIcon=%s\nExec=true\n' "$1" "$1"; }
app Old > "$at/usr/share/applications/old.desktop"
cat > "$at/shell/shell.qml" <<'Q'
import Quickshell
import QtQuick
ShellRoot {
    property int times: 0
    readonly property string names: { times++; return [...DesktopEntries.applications.values].map(a => a.name).sort().join(" ") }
    onNamesChanged: console.log("APPS " + names)
}
Q
env -i PATH=/usr/bin HOME="$at/home" XDG_RUNTIME_DIR="$at/run" XDG_DATA_DIRS="$at/var/exports/share:$at/usr/share" QT_QPA_PLATFORM=offscreen "$qs" -p "$at/shell" > "$at/log" 2>&1 & shell=$!
bad=0
sees() { # what it is, and what the desktop has to name last
    local n; for n in {1..50}; do [[ $(grep -oP 'APPS \K.*' "$at/log" | tail -1 | sed 's/\x1b\[[0-9;]*m//g') == "$2" ]] && { echo "OK     $1"; return; }; sleep 0.1; done
    echo "FAILED $1: wanted \"$2\", last \"$(grep -oP 'APPS \K.*' "$at/log" | tail -1)\""; bad=1; }
sees "what was there at the start" Old
# As Flatpak does it: one folder after the other, and the app as a link to where it lies.
mkdir -p "$at/var/app/new"; app New > "$at/var/app/new/new.desktop"
mkdir -p "$at/var/exports/share"; mkdir "$at/var/exports/share/applications"; ln -s ../../../app/new/new.desktop "$at/var/exports/share/applications/new.desktop"
sees "the first app of a source that was not there" "New Old"
app Next > "$at/var/exports/share/applications/next.desktop"; sees "the second one" "New Next Old"
mv "$at/var/exports" "$at/var/gone"; sees "all of them taken away" Old
mv "$at/var/gone" "$at/var/exports"; sees "and back" "New Next Old"
rm "$at/var/exports/share/applications/new.desktop"; sees "one taken away" "Next Old"
mkdir -p "$at/home/.local/share/applications"; app Own > "$at/home/.local/share/applications/own.desktop"; sees "the first one of the owner" "Next Old Own"
exit $bad
