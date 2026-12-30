# A first look at the ways to run Android apps.
note "kernel $(uname -r), binder: $(zgrep -h BINDER /proc/config.gz | tr '\n' ' ')"; ls -l /dev/dri > "$r/dri.txt" 2>&1; id $U >> "$r/dri.txt"
note "memory before: $(used) MB"
get https://f-droid.org/repo/org.billthefarmer.editor_198.apk - editor.apk
get https://f-droid.org/repo/org.fdroid.fdroid_2000053.apk - fdroid.apk
get https://f-droid.org/repo/stack.tower3d_1.apk - tower.apk
get https://f-droid.org/repo/space.avinal.nikki_80.apk - nikki-arm64.apk
get https://f-droid.org/repo/com.wrmndfzzy.atomize_1.apk - atomize-arm32.apk
A=https://github.com/erfanoabdi/apklayer/releases/download/v0.5.32
get $A/apklayer-0.5.32-1-x86_64.pkg.tar.zst 5f5d21952534ccf3fcbcd3dc701779466d186e5ce3ad105653f0448f7e23d906 apklayer.pkg.tar.zst
get $A/apklayer-runtime-x86_64-0.5.28.tar.zst 506c346a65d5f207aaba0eb8f2bfa9b32524b527b6d3e0978a9c7f833e527d80 runtime.tar.zst
pacman -U --noconfirm "$F/apklayer.pkg.tar.zst" > "$r/apklayer-install.log" 2>&1; tail -5 "$r/apklayer-install.log"
pacman -Ql apklayer > "$r/apklayer-files.txt"
note "apklayer: $(LC_ALL=C pacman -Qi apklayer | grep -E 'Installed Size|Depends On' | tr '\n' ' ')"
as apklayer gpus > "$r/gpus.txt" 2>&1; cat "$r/gpus.txt"
at=$(now); timeout 900 runuser -u $U -- true; as timeout 900 apklayer setup --bundle "$F/runtime.tar.zst" > "$r/apklayer-setup.log" 2>&1; note "setup: $? in $(since $at) s"; tail -15 "$r/apklayer-setup.log"
as apklayer setup --check 2>&1 | tail -20
as apklayer --help > "$r/apklayer-help.txt" 2>&1
note "disk: $(du -sm $H/.local/share/apklayer | cut -f1) MB; memory: $(used) MB"
for a in editor fdroid tower nikki-arm64 atomize-arm32; do
    at=$(now); as timeout 300 apklayer install "$F/$a.apk" > "$r/install-$a.log" 2>&1; note "install $a: $? in $(since $at) s: $(tail -1 "$r/install-$a.log")"
done
as apklayer list; ls -l $H/.local/share/applications; cat $H/.local/share/applications/*apklayer* > "$r/entries.txt" 2>&1
for a in org.billthefarmer.editor org.fdroid.fdroid stack.tower3d space.avinal.nikki com.wrmndfzzy.atomize; do
    LOG=run-$a start apklayer run $a; appears "$a|apklayer" 120; note "$a: a window after $SECS s; $(clients)"; sleep 15; photo $U "a-$a"; note "memory with $a: $(used) MB"
    as apklayer screenshot $a /tmp/s-$a.png >/dev/null 2>&1 && cp /tmp/s-$a.png "$r/"
    as apklayer stop $a > /dev/null 2>&1; sleep 3
done
as apklayer status; as apklayer stop; sleep 3; note "after stop: $(used) MB; $(pgrep -u $U -af apklayer | head -5)"
cp -r $H/.local/state/apklayer "$r/apklayer-state" 2>/dev/null

# Waydroid beside it
at=$(now); timeout 1500 waydroid init -s VANILLA > "$r/waydroid-init.log" 2>&1; note "waydroid init: $? in $(since $at) s, $(du -sm /var/lib/waydroid | cut -f1) MB"; tail -3 "$r/waydroid-init.log" | tr '\r' '\n' | tail -3
LOG=waydroid-session start waydroid session start; for _ in {1..90}; do as waydroid status 2>/dev/null | grep -q 'Session:.*RUNNING' && break; sleep 1; done; as waydroid status
as waydroid prop set persist.waydroid.multi_windows true; sleep 5; as waydroid session stop; sleep 5; LOG=waydroid-session start waydroid session start
for _ in {1..120}; do grep -q "is ready" "$r/waydroid-session.log" && break; sleep 1; done; sleep 20; note "waydroid idle: $(used) MB"
for a in editor fdroid tower; do as waydroid app install "$F/$a.apk"; done; sleep 20; as waydroid app list > "$r/waydroid-apps.txt" 2>&1
for a in org.billthefarmer.editor org.fdroid.fdroid stack.tower3d; do
    LOG=waydroid-$a start waydroid app launch $a; appears "waydroid" 90; note "$a: $SECS s; $(clients)"; sleep 15; photo $U "w-$a"; note "memory: $(used) MB"
done
as waydroid session stop; sleep 5; note "waydroid stopped: $(used) MB"; waydroid log > /dev/null 2>&1; cp /var/lib/waydroid/waydroid.log "$r/" 2>/dev/null; cat /var/lib/waydroid/waydroid.cfg > "$r/waydroid.cfg"
