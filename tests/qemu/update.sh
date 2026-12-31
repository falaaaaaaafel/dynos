. /run/test/common.sh
# Four starts of the installed system: an update that breaks something goes back by itself; the next one works; it is
# taken back by hand; and what is there then is what was there first. Older packages come from the archive of Arch.
stage=$(cat /run/test/stage); note=/home/update-test; mkdir -p "$note"
archive=https://archive.archlinux.org/packages; U=/usr/local/lib/dynos/update
kernel=$([[ $V == full ]] && echo linux || echo linux-t2)
one_older() {  # package: the address of the version before the installed one
    local now; now="$1-$(pacman -Q "$1" | cut -d' ' -f2)-x86_64.pkg.tar.zst"
    { curl -fsS "$archive/${1:0:1}/$1/" | grep -oE "href=\"$1-[0-9][^\"]*-x86_64\.pkg\.tar\.zst\"" | cut -d'"' -f2; echo "$now"; } |
        sort -Vu | grep -Fx -B1 "$now" | head -1 | sed "s|^|$archive/${1:0:1}/$1/|"
}
after_nano() {  # what a package hook does as soon as nano is updated
    mkdir -p /etc/pacman.d/hooks
    printf '[Trigger]\nOperation = Upgrade\nType = Package\nTarget = nano\n[Action]\nWhen = PostTransaction\nExec = %s\n' "$1" > /etc/pacman.d/hooks/zz-test.hook
}
work() {  # install | back-N: starts it as the button does after the password, and waits
    "$U" start "$1"; sleep 2
    for ((i = 0; i < 1300; i++)); do [[ $(systemctl show -P ActiveState "dynos-update@$1") == activating ]] || break; sleep 1; done
    journalctl -b -u "dynos-update@$1" --no-pager -o cat > "$r/$stage-steps.txt"
    "$U" status --json | tee "$r/$stage-status.json"; cp /var/log/dynos-update.log "$r/$stage-pacman.log"
}
versions() { pacman -Q nano "$kernel" "$kernel-headers" dynos-system; ( . /etc/os-release; echo "$NAME $VERSION" ); }
is() { check "$1" "/usr/local/lib/dynos/update status --json | jq -e '$2'"; }
export -f versions; export kernel

echo "INFO   $(versions | tr '\n' ' ') running $(uname -r)"
wait_for 'pgrep -u tester Hyprland' 120; wait_for 'pgrep -u tester -f "qs -p /usr/share/dynos/shell"' 60; sleep 12
check "$stage: the desktop runs" 'pgrep -u tester Hyprland && pgrep -u tester -f "qs -p /usr/share/dynos/shell"'
check "$stage: it is still called dynOS" 'grep -q "^NAME=.*dynOS" /etc/os-release'
check "$stage: the kernel that runs is the installed one" "cmp /boot/vmlinuz-$kernel /usr/lib/modules/\$(uname -r)/vmlinuz"
photo tester "$stage"

case $stage in
update-breaks)
    old=("$(one_older nano)"); [[ $V == full ]] && old+=("$(one_older linux)" "$(one_older linux-headers)")
    echo "INFO   older on purpose: ${old[*]##*/}"
    pacman -U --noconfirm "${old[@]}" > "$r/older.log" 2>&1
    export wanted=${old[0]##*/}    # `pacman -Qu` would ask lists that a new system does not have yet
    check "older packages are installed for this test" '[[ nano-$(pacman -Q nano | cut -d" " -f2)-x86_64.pkg.tar.zst == "$wanted" && $wanted != "nano-$(pacman -Sy >/dev/null && pacman -Si nano | sed -n "s/^Version *: //p")-x86_64.pkg.tar.zst" ]]'
    versions > "$note/first"; echo first > /home/tester/kept
    after_nano "/usr/bin/cp /usr/bin/false /usr/bin/dynos-sigma"
    work install
    is "an update that breaks an app is not kept" '.last == "back" and .restart and (.problem | contains("Sigma"))' ;;
update-works)
    check "after the restart everything is as before the update" 'versions | cmp - /home/update-test/first && QT_QPA_PLATFORM=offscreen dynos-sigma --check'
    is "why it went back is still told" '(.problem | contains("Sigma")) and (.restart | not)'
    after_nano /usr/bin/true
    echo changed > /home/tester/kept
    nets=/etc/NetworkManager/system-connections; printf '[connection]\nid=Kept\ntype=wifi\n[wifi]\nssid=Kept\n' > $nets/Kept.nmconnection; chmod 600 $nets/Kept.nmconnection
    work install
    is "the next update is installed" '.last == "installed" and .restart and .problem == "" and (.copies | length) >= 1'
    check "nothing was broken before or after it" 'tail -2 /var/log/dynos-update.log | grep -qx "Broken before: {}" && tail -1 /var/log/dynos-update.log | grep -qx "Broken after: {}"'
    check "dynOS itself comes from its releases" '[[ $(vercmp "$(pacman -Q dynos-system | cut -d" " -f2)" "$(LC_ALL=C pacman -Si dynos/dynos-system | sed -n "s/^Version *: //p")") -ge 0 ]]'
    echo "INFO   dynOS: $(grep dynos-system "$note/first"), then $(pacman -Q dynos-system), $(LC_ALL=C pacman -Si dynos/dynos-system | grep ^Version)"
    check "nothing is left to update" '! pacman -Qu | grep -v ignored'
    check "the boot menu offers the copy" 'grep -q "dynOS as it was on" /boot/grub/custom.cfg && grub-script-check /boot/grub/custom.cfg' ;;
update-undone)
    check "the updated system has started" '! versions | cmp - /home/update-test/first'
    is "nothing waits for a restart any more" '(.restart | not) and .problem == ""'
    printf 'tester:changed34\n' | chpasswd
    work back-1
    is "the earlier system waits for the restart" '.last == "back" and .restart' ;;
update-gone)
    check "the earlier system is back" 'versions | cmp - /home/update-test/first'
    check "files, networks and passwords stayed" '[[ $(cat /home/tester/kept) == changed ]] && test -s /etc/NetworkManager/system-connections/Kept.nmconnection && printf "changed34\n" | runuser -u tester -- sudo -S -k -p "" true'
    systemctl start dynos-update-clean
    btrfs subvolume list / | awk '{print $NF}' > "$r/subvolumes.txt"
    check "what was replaced is gone from the disk" "! grep -qE '^@(undone|new|aside)' $r/subvolumes.txt && [[ \$(grep -cE '^@before[^/]*\$' $r/subvolumes.txt) -le 2 ]]" ;;
esac
echo "INFO   after: $(versions | tr '\n' ' ')"
save_logs "$stage"
(( failed == 0 )) && touch "$r/$stage.passed"
