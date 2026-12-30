. /run/test/common.sh; L=/usr/local/lib/dynos
echo "INFO   $(. /etc/dynos-release; echo "$VARIANT"), kernel $(uname -r)"
wait_for 'pgrep -u liveuser Hyprland' 180; wait_for 'pgrep -u liveuser -f dynos-installer' 120; sleep 15
check "SDDM is running" 'systemctl is-active sddm'
check "Hyprland is running" 'pgrep -u liveuser Hyprland'
check "DynoShell is running" 'pgrep -u liveuser "quickshell|qs"'
check "apps find the letters of dynOS" '[[ $(fc-match -f %{family} Inter) == Inter* && $(fc-match -f %{family} "JetBrains Mono") == JetBrains* ]]'
check "installer is open" 'pgrep -u liveuser -f dynos-installer'
check "firmware is installed from the exFAT partition" 'test -s "/usr/lib/firmware/brcm/brcmfmac4377b3-pcie.apple,formosa.bin"'
test_t2 liveuser
photo liveuser 1-live
cp /home/liveuser/.local/state/dynos/*.log "$r/" 2>/dev/null
python3 $L/space.py list > "$r/space.json"
id=$(jq -r '[.[]|select(.erase==[])][0].id' "$r/space.json")
check "free space is offered" "[[ '$id' == /dev/nvme0n1:* ]]"
check "Apple and installer partitions are not offered" "! grep -qE 'nvme0n1p[1-4]\"' $r/space.json"
check "runs from the SSD, not from USB" 'findmnt -no SOURCE /run/archiso/img_dev | grep -q nvme0n1p3'
check "fake choice is refused" "! printf secret12 | $L/install /dev/nvme0n1:6:1000000 Test tester Asia/Jakarta"
if printf 'secret12' | $L/install "$id" "dynOS Test" tester Asia/Jakarta; then echo "OK     installation finished"; else echo "FAILED installation"; failed=$((failed+1)); fi
cp /run/dynos/install.log "$r/"; save_logs live
(( failed == 0 )) && touch "$r/live.passed"
