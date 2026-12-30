# Android apps, opened by two clicks on their files. The runner has no graphics card: the picture is made by software.
FD=https://f-droid.org/repo; F2=https://f-droid.org/archive
get $FD/org.billthefarmer.editor_198.apk - editor.apk; get $FD/org.fdroid.fdroid_2000053.apk - fdroid.apk; get $FD/stack.tower3d_1.apk - tower.apk
get $FD/space.avinal.nikki_80.apk - nikki-arm64.apk; get $FD/com.wrmndfzzy.atomize_1.apk - atomize-arm32.apk; get $FD/net.gsantner.markor_164.apk - markor.apk
pacman -U --noconfirm --needed /run/test/apklayer-[0-9]*.pkg.tar.zst > "$r/android-pacman.log" 2>&1 || tail -5 "$r/android-pacman.log"; note "$(LC_ALL=C pacman -Qi apklayer | grep 'Installed Size')"
modprobe vkms 2>/dev/null; usermod -aG video,render $U; ls -l /dev/dri > "$r/dri.txt"
update-mime-database /usr/share/mime; update-desktop-database -q /usr/share/applications
# A set of files, as stores other than Google's give them out: one app and a list of what is in it
(cd /tmp && rm -rf set && mkdir set && cd set && cp "$F/markor.apk" base.apk && zip -q0 "$F/markor.apks" base.apk && mv base.apk net.gsantner.markor.apk && echo '{"xapk_version":2,"package_name":"net.gsantner.markor","name":"Markor","version_code":"164","version_name":"2","split_apks":[{"file":"net.gsantner.markor.apk","id":"base"}]}' > manifest.json && zip -q0 "$F/markor.xapk" ./*); chown $U: "$F"/markor.*
for f in editor.apk markor.apks markor.xapk; do note "$f is $(as xdg-mime query filetype "$F/$f"), opened by $(as xdg-mime query default "$(as xdg-mime query filetype "$F/$f")")"; done
E=$H/.local/share/applications; here() { pgrep -u $U -fc 'apklayer|app_process' || true; }
note "before: $(used) MB; Android's processes: $(here)"
agree() { appears '^dynos-android$' "${1:-30}"; sleep 1.5; [[ -z ${2:-} ]] || photo $U "$2"; press ret; }          # the button that adds the app

# 1. The first Android file of all: the question, the download, the app
twice "$F/editor.apk"; agree 30 a-01-first-time; at=$(now); sleep 10; photo $U a-02-fetching
for _ in {1..900}; do [[ -e $H/.local/share/apklayer/dynos-ready ]] && break; sleep 1; done; note "fetched and set up in $(since $at) s, $(du -sm "$H/.local/share/apklayer" | cut -f1) MB"; agree 60 a-03-add
at=$(now); appears '^org.billthefarmer.editor$' 180; note "the text app after $SECS s (the very first start)"; sleep 8; photo $U a-04-editor; note "$(clients)"
note "with one app: $(used) MB, Android's processes: $(here), $(weight 'apklayer|app_process|\.jar') MB"
