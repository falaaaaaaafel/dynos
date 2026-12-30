. /run/uji/umum.sh; L=/usr/local/lib/dynos
echo "INFO   $(. /etc/dynos-release; echo "$VARIAN"), kernel $(uname -r)"
tunggu 'pgrep -u liveuser Hyprland' 180; tunggu 'pgrep -u liveuser -f dynos-installer' 120; sleep 15
cek "SDDM menyala" 'systemctl is-active sddm'
cek "Hyprland berjalan" 'pgrep -u liveuser Hyprland'
cek "DynoShell berjalan" 'pgrep -u liveuser "quickshell|qs"'
cek "installer terbuka" 'pgrep -u liveuser -f dynos-installer'
cek "firmware terpasang dari partisi exFAT" 'test -s "/usr/lib/firmware/brcm/brcmfmac4377b3-pcie.apple,formosa.bin"'
uji_t2 liveuser
foto liveuser 1-live
cp /home/liveuser/.local/state/dynos/*.log "$h/" 2>/dev/null
python3 $L/ruang.py daftar > "$h/ruang.json"
id=$(jq -r '[.[]|select(.hapus==[])][0].id' "$h/ruang.json")
cek "ruang kosong ditawarkan" "[[ '$id' == /dev/nvme0n1:* ]]"
cek "partisi Apple dan installer tidak ditawarkan" "! grep -qE 'nvme0n1p[1-4]\"' $h/ruang.json"
cek "berjalan dari SSD, bukan USB" 'findmnt -no SOURCE /run/archiso/img_dev | grep -q nvme0n1p3'
cek "pilihan palsu ditolak" "! printf rahasia1 | $L/pasang /dev/nvme0n1:6:1000000 Uji uji Asia/Jakarta"
if printf 'rahasia1' | $L/pasang "$id" "Uji DynOS" uji Asia/Jakarta; then echo "OK     pemasangan selesai"; else echo "GAGAL  pemasangan"; gagal=$((gagal+1)); fi
cp /run/dynos/pasang.log "$h/"; catat live
(( gagal == 0 )) && touch "$h/live.lulus"
