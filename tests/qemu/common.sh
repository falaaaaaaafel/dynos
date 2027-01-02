# Used by live.sh and installed.sh, which run as root inside the virtual machine.
failed=0; r=/run/test/results; V=$(. /etc/dynos-release; echo "$VARIANT")
touch "$r/started"; echo    # The terminal puts control codes in front of the first line of the log, so test-vm.sh looks for this file instead.
test_t2() {  # user. The virtual machine says it is a MacBookPro15,4, so the choices made by model are tested too.
    check "internet and DNS" 'getent hosts archlinux.org'
    check "looking for updates works" "runuser -l $1 -c '/usr/local/lib/dynos/update check; /usr/local/lib/dynos/update status --json' | jq -es '.[-1] | .problem == \"\" and .checkedAt > 0'"
    check "only NetworkManager handles the network" 'systemctl is-active NetworkManager && ! systemctl is-active systemd-networkd && ! systemctl is-active systemd-resolved'
    check "no questions during boot" '[[ $(systemctl is-enabled systemd-firstboot.service) == masked ]]'
    check "graphical session is marked as ready" "systemctl --user -M $1@ is-active graphical-session.target"
    [[ $V == full ]] || return 0
    check "MacBookPro15,4 speaker settings are selected" 'cmp /usr/share/t2-dsp/pipewire/15_4.conf /etc/pipewire/pipewire.conf.d/51-t2-dsp.conf'
    check "Touch Bar is enabled for this account" "systemctl --global is-enabled kait2en-touchbar.service && systemctl is-active dynos-touchbar-parts.socket && ! id -nG $1 | grep -qw kait2en-touchbar"
    check "lock screen does not hold up the password" '! grep -v "^#" /etc/pam.d/hyprlock | grep -q pam_fprintd'
}
check() { if timeout 60 bash -c "$2" >/dev/null 2>&1; then echo "OK     $1"; else echo "FAILED $1"; failed=$((failed+1)); fi; }
wait_for() { for ((i = 0; i < $2; i++)); do bash -c "$1" >/dev/null 2>&1 && return 0; sleep 1; done; return 1; }
photo() {  # user, name: screenshot of that user's graphical session
    local x; x=/run/user/$(id -u "$1")
    runuser -u "$1" -- env XDG_RUNTIME_DIR="$x" WAYLAND_DISPLAY="$(find "$x" -maxdepth 1 -name 'wayland-[0-9]' -printf '%f\n' | head -1)" grim "/tmp/$2.png" && cp "/tmp/$2.png" "$r/"
}
save_logs() {
    journalctl -b --no-pager > "$r/$1-journal.txt"; systemctl --failed --no-pager --plain > "$r/$1-failed.txt"
    echo "INFO   failed services: $(systemctl --failed --no-legend --plain | awk '{print $1}' | tr '\n' ' ')"
}
