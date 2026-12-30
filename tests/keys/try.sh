# What keeps Electron from drawing in here. For now.
state() { echo "== $1"; free -m | sed -n 2p; df -h /dev/shm /tmp | tail -2; ps -eo pid,ppid,etimes,pcpu,rss,args --sort=-pcpu | head -12 | cut -c1-150; swaymsg -t get_outputs | grep -E '"(power|dpms|active|scale)"'; }
code_() { state "$1"; begin "$1" "${2:-10}" code --disable-gpu --ozone-platform=wayland --disable-workspace-trust --skip-welcome ~/work ~/work/note.txt; shot "$1-1"; sleep 1; shot "$1-2"; swaymsg -t get_tree | grep -E '"(rect|visible|focused|app_id|name)"' | tail -8; finish; }
code_ a-first
code_ b-late 20
begin kitty 3 kitty -o allow_remote_control=no sh -c 'cat; exec sleep 100'; finish; code_ c-kitty
begin kate 5 kate ~/work/note.txt; key alt f; finish; code_ d-kate
begin firefox 9 firefox --new-instance --profile ~/fox "$page"; finish; code_ e-firefox
rm -rf ~/.config/chromium; begin chromium 9 chromium --ozone-platform=wayland "$page"; finish; code_ f-chromium
pkill -9 chromium; code_ g-killed
