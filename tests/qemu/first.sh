. /run/test/common.sh
# An installed system from an image without an update source: tools/first-update.sh gives it one, and it still starts afterwards.
stage=$(cat /run/test/stage)
wait_for 'pgrep -u tester Hyprland' 120; wait_for 'pgrep -u tester -f "qs -p /usr/share/dynos/shell"' 60; sleep 12
echo "INFO   $(pacman -Q hyprland dynos-apps dynos-system 2>&1 | tr '\n' ' ') running $(uname -r)"
check "$stage: the desktop runs" 'pgrep -u tester Hyprland && pgrep -u tester -f "qs -p /usr/share/dynos/shell"'
photo tester "$stage"
case $stage in
first-update)
    timeout 1300 bash /run/test/first-update.sh > "$r/first-update.txt" 2>&1; code=$?; tail -15 "$r/first-update.txt"
    export code; check "the first update went through" '[[ $code == 0 ]]' ;;
first-after)
    check "dynOS is a package now" 'pacman -Q dynos-system && [[ $(pacman -Qkk dynos-system 2>/dev/null | grep -c "^warning.*usr/share/dynos/shell") == 0 ]]'
    check "its updates come from its releases" 'grep -q "^Server = https://github.com/.*/releases/download/\(updates\|signed\)$" /etc/pacman.conf && ! grep -q ^IgnorePkg /etc/pacman.conf'
    check "nothing is left to update" 'pacman -Sy && ! pacman -Qu'
    check "the Mission Control that no longer eats the memory is in it" 'grep -q "readonly property bool there" /usr/share/dynos/shell/ground/GroundView.qml && systemctl --user -M tester@ show dynos-desktop -P MemoryMax | grep -vq infinity'
    check "a copy of before is there" '/usr/local/lib/dynos/update status --json | jq -e "(.copies | length) >= 1"'
    check "no setting waits as .pacnew" '! find /etc -name "*.pacnew" | xargs -r pacman -Qoq 2>/dev/null | grep -qx dynos-system'
    check "printing is ready" 'systemctl is-enabled cups.path dynos-printer-finder.service'
    test_t2 tester ;;
esac
save_logs "$stage"
(( failed == 0 )) && touch "$r/$stage.passed"
