# Android apps, opened by two clicks on their files. The runner has no graphics card: the picture is made by software (vkms).
FD=https://f-droid.org/repo
get $FD/org.billthefarmer.editor_198.apk 343d17e11d0914e1a7708df2781580a0413e52501c0a41d91f7ef725d9615fe9 editor.apk
get $FD/org.fdroid.fdroid_2000053.apk dac55a0d17b1edf7e7286b48cfbd70c7c52fbb32a00af062c68830a437c47959 fdroid.apk
get $FD/stack.tower3d_1.apk ba5b0a48d74e33483d9dcb04e2e22ec745ee8e9266188bf9c59f2d2b2883c233 tower.apk
get $FD/space.avinal.nikki_80.apk 91f8deb81c907b19bbf40c2058b5e47aa200d3471a3c89f7875875e9ce13405e nikki-arm64.apk
get $FD/com.wrmndfzzy.atomize_1.apk e5204bf5bf5d6d7cf7a323955431972f7ca1206f567a896d9dd7a29d51924af1 atomize-arm32.apk
get $FD/net.gsantner.markor_164.apk - markor.apk
pacman -S --noconfirm --needed perl-file-mimeinfo $(LC_ALL=C pacman -T $(LC_ALL=C pacman -Qi apklayer | sed -n 's/^Depends On *: //p')) > "$r/android-pacman.log" 2>&1 || tail -5 "$r/android-pacman.log"
note "$(LC_ALL=C pacman -Qi apklayer | grep 'Installed Size'); not started at login: $(as systemctl --user is-enabled apklayerd 2>&1)"
usermod -aG video,render $U; modprobe vkms; sleep 1; ls -l /dev/dri > "$r/dri.txt"; vk=$(for c in /sys/class/drm/card?; do [[ $(readlink -f "$c/device") == *vkms* ]] && echo "/dev/dri/${c##*/}"; done | head -1); setfacl -m u:$U:rw "$vk"
as apklayer gpu set "$vk"; as apklayer gpus | tee "$r/gpus.txt"; note "screens: $(as hyprctl -j monitors | jq -c '[.[] | .name]')"
update-mime-database /usr/share/mime; update-desktop-database -q /usr/share/applications
# The one app in the wrappings that stores other than Google's use
python3 - "$F" <<'P'
import json, sys, zipfile
f = sys.argv[1]
with zipfile.ZipFile(f + "/markor.apks", "w") as z: z.write(f + "/markor.apk", "base.apk")
with zipfile.ZipFile(f + "/markor.xapk", "w") as z:
    z.write(f + "/markor.apk", "net.gsantner.markor.apk")
    z.writestr("manifest.json", json.dumps({"xapk_version": 2, "package_name": "net.gsantner.markor", "name": "Markor", "version_code": "164", "version_name": "2", "split_apks": [{"file": "net.gsantner.markor.apk", "id": "base"}]}))
P
chown $U: "$F"/markor.*
for f in editor.apk markor.apks markor.xapk; do note "$f is $(as xdg-mime query filetype "$F/$f"), opened by $(as xdg-mime query default "$(as xdg-mime query filetype "$F/$f")")"; done
E=$H/.local/share/applications; A=$H/.local/share/apklayer; here() { pgrep -u $U -fc 'apklayer|app_process' || true; }
keep() { mkdir -p "$r/apklayer-state"; for f in "$H"/.local/state/apklayer/default/*.log "$H"/.local/state/dynos/*.log; do [[ -f $f ]] && tail -c 60000 "$f" > "$r/apklayer-state/$(basename "$f")"; done; }
note "before: $(used) MB; Android's processes: $(here)"

# 1. The first Android file of all: the question, the download, the app
SHOW=a-00-vault twice "$F/editor.apk"; agree '^dynos-android$' 30 a-01-first-time; at=$(now); sleep 10; photo $U a-02-fetching
for _ in {1..900}; do [[ -e $A/dynos-ready ]] && break; appears '^dynos-android$' 1 || break; sleep 1; done; note "fetched and set up in $(since $at) s, $(du -sm "$A" | cut -f1) MB"; keep
[[ -e $A/dynos-ready ]] || { photo $U a-02-failed; say "Android was set up" false; as apklayer logs; tail -40 "$H/.local/state/dynos/android.log"; }
open_apk() {  # file, package, picture, seconds: from the clicks to the window
    twice "$1"; agree '^dynos-android$' 60 "$3-add"; local at; at=$(now); appears "^$2\$" "${4:-120}"; note "$2: a window $SECS s after the yes"; sleep "${WAIT:-10}"; photo $U "$3"
    say "$2 opens from its file" test "$SECS" != never; note "with it: $(used) MB, Android's processes: $(here), $(weight 'apklayer|app_process|java') MB; $(clients)"; keep
}
sleep 2; agree '^dynos-android$' 60 a-03-add; appears '^org.billthefarmer.editor$' 180; note "the text app after $SECS s (the very first start)"; sleep 10; photo $U a-04-editor; note "$(clients)"; keep
say "a text app opens from its .apk" test "$SECS" != never; note "with one app: $(used) MB, Android's processes: $(here), $(weight 'apklayer|app_process|java') MB"
typed "Energy equals mass times the speed of light squared."; sleep 2; photo $U a-05-typed; as apklayer ui dump org.billthefarmer.editor > "$r/editor.xml" 2>&1; say "what was typed is in it" grep -q "Energy equals mass" "$r/editor.xml"
ls "$E"; cat "$E"/dynos-android-*.desktop; shut .; sleep 2; note "closed: $(used) MB, Android's processes: $(here)"; sleep 25; note "half a minute later: $(used) MB, Android's processes: $(here)"

# 2. A text file of Home, with that app
echo "Written on the Linux side." > "$F/linux.txt"; chown $U: "$F/linux.txt"; at=$(now); start dynos-app run dynos-android-org-billthefarmer-editor "$F/linux.txt"; appears '^org.billthefarmer.editor$' 120; note "again, cold, with a file: $SECS s"; sleep 8; photo $U a-06-file
as apklayer ui dump org.billthefarmer.editor > "$r/editor-2.xml" 2>&1; say "a file of Home opens in it" grep -q "Written on the Linux side" "$r/editor-2.xml"

# 3. A store, a game in 3D, and two apps that are only for ARM
open_apk "$F/fdroid.apk" org.fdroid.fdroid a-07-fdroid; open_apk "$F/tower.apk" stack.tower3d a-08-tower
read -r x y w h <<< "$(body)"; for _ in 1 2 3 4; do click $((x+w/2)) $((y+h/2)); sleep 1; done; photo $U a-09-tower-played; shut 'fdroid|tower'; sleep 2
WAIT=20 open_apk "$F/nikki-arm64.apk" space.avinal.nikki a-10-arm64 180; WAIT=20 open_apk "$F/atomize-arm32.apk" com.wrmndfzzy.atomize a-11-arm32 180; shut 'nikki|atomize'; sleep 2

# 4. The other wrappings
open_apk "$F/markor.xapk" net.gsantner.markor a-12-xapk; shut markor; open_apk "$F/markor.apks" net.gsantner.markor a-13-apks

# 5. The clipboard, both ways
as sh -c 'printf "from Linux" | wl-copy'; sleep 1; as apklayer ui dump net.gsantner.markor > "$r/markor.xml" 2>&1; shut .
start dynos-app run dynos-android-org-billthefarmer-editor; appears '^org.billthefarmer.editor$' 90; sleep 6; press meta_l-v; sleep 2; photo $U a-14-paste; press meta_l-a; press meta_l-c; sleep 1; note "the clipboard says: $(as wl-paste 2>/dev/null | head -c 200)"; shut .

# 6. From the launcher, and how fast; what stays when all is closed
sleep 5; PAUSE=0.4 key meta_l-spc; sleep 2; typed "tower"; sleep 2; photo $U a-15-spotlight; press esc
speed "Editor (Android)" '^org.billthefarmer.editor$' dynos-android-org-billthefarmer-editor; speed "Text Editor (Linux)" 'TextEditor' org.gnome.TextEditor
start dynos-app show android; sleep 4; photo $U a-16-show; press esc
start dynos-app remove dynos-android-stack-tower3d; sleep 4; photo $U a-17-remove; press ret; sleep 8; say "the game is gone, with its entry" bash -c "[[ ! -e $E/dynos-android-stack-tower3d.desktop ]]"
as dynos-app list; as dynos-app status --json; as dynos-app try android; shut .; sleep 30; note "all closed: $(used) MB, Android's processes: $(here)"; pgrep -u $U -af 'apklayer|app_process' | cut -c1-160 | head; say "nothing of Android stays in the memory" test "$(here)" = 0; keep
