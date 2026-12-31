#!/bin/bash
# Double-click this in macOS once. From then on, a Mac app that is handed over with "Open in macOS" in dynOS opens by itself after
# macOS has started. It needs no password. To take it away again: ./open-from-dynos.command --remove
set -euo pipefail
label=id.dynos.open; agent=$HOME/Library/LaunchAgents/$label.plist; keep="$HOME/Library/Application Support/dynOS"; run=$keep/open-from-dynos.command

open_it() {  # what was handed over, if anything: the note is taken away first, so nothing opens twice
    local note folder name to
    for _ in $(seq "${WAIT:-30}"); do
        for note in "${VOLUMES:-/Volumes}"/*/dynOS/Open\ in\ macOS/open.json; do
            [[ -f $note ]] || continue
            folder=$(dirname "$note"); name=$(/usr/bin/plutil -extract open raw -o - "$note"); rm -f "$note"
            [[ -n $name && $name != */* && -f $folder/$name ]] || { echo "The note names no file here."; return 1; }
            to=${DOWNLOADS:-$HOME/Downloads}
            # It came from the internet, whoever fetched it: macOS checks it as if Safari had.
            if [[ $name == *.app.zip ]]; then
                /usr/bin/ditto -xk "$folder/$name" "$to"; to=$to/${name%.zip}
            else cp "$folder/$name" "$to/"; to=$to/$name; fi
            /usr/bin/xattr -w com.apple.quarantine "0081;$(printf %x "$(date +%s)");dynOS;" "$to"
            rm -f "$folder/$name"; ${OPEN:-/usr/bin/open} "$to"; return 0
        done
        sleep 1
    done
}

case ${1:-} in
--open) open_it ;;
--remove) launchctl bootout "gui/$(id -u)/$label" 2>/dev/null || true; rm -f "$agent" "$run"; rmdir "$keep" 2>/dev/null || true; echo "Removed." ;;
"")
    mkdir -p "$(dirname "$agent")" "$keep"; cp "$0" "$run"; chmod 755 "$run"
    cat > "$agent" <<P
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
    <key>Label</key><string>$label</string>
    <key>ProgramArguments</key><array><string>/bin/bash</string><string>$run</string><string>--open</string></array>
    <key>RunAtLoad</key><true/>
</dict></plist>
P
    launchctl bootout "gui/$(id -u)/$label" 2>/dev/null || true; launchctl bootstrap "gui/$(id -u)" "$agent"
    echo "Done. Apps that dynOS hands over open by themselves when macOS starts." ;;
*) echo "usage: open-from-dynos.command [--remove]" >&2; exit 2 ;;
esac
