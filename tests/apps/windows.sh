# Windows apps, opened by two clicks on their files.
GH=https://github.com; NPP=$GH/notepad-plus-plus/notepad-plus-plus/releases/download/v8.9.9.1
get $GH/ip7z/7zip/releases/download/26.07/7z2607-x64.msi 0b3eed0aafd44d1a22052d84f487ab563fc05ba46260c3181436f2b9f4c3b82b 7z2607-x64.msi
get $NPP/npp.8.9.9.1.Installer.x64.exe ce3267f5c4e7e42f847e00f4b20234da6150647203033cdde34a69593efc3152 npp.8.9.9.1.Installer.x64.exe
get $NPP/npp.8.9.9.1.portable.x64.zip cbcefa34677e10fe6dd19802f7d6b3b9860cd6de62afeaae7680e09c51b47779 npp.zip
get "https://downloads.sourceforge.net/project/keepass/KeePass%202.x/2.62/KeePass-2.62.zip" 49b008e4ca9e9db9cb22e1173ec0f7676235b5309d7b47213cf81010cd1bbeed keepass.zip
get https://www.dearimgui.com/binaries/imgui-demo-binaries-20261015-win64.zip - imgui.zip
get $GH/icsharpcode/ILSpy/releases/download/v11.3/ILSpy_windows_11.3.0.10298-x64.zip dc61dea1bc2569416500ef4c2d005d583b41b95388c093446a9dddb2f2eeacd3 ilspy.zip
get $GH/icsharpcode/ILSpy/releases/download/v11.3/ILSpy_windows_selfcontained_11.3.0.10298-x64.zip 9024b681d474f27fec90397d96d60ad466752f6f89be37be85ddb38f50431d90 ilspy-whole.zip
get https://download.kde.org/stable/krita/5.3.5/krita-x64-5.3.5.zip 9a14d5c6330516d803f8a67c7edde50a49261064ec1e0f8318c75f35dfcf3e50 krita.zip
get https://download.documentfoundation.org/libreoffice/stable/26.8.4/win/x86_64/LibreOffice_26.8.4_Win_x86-64.msi ee44cbdb322e78eb730ccc4f6a3363443f71918b8ac7970dd3297a44da4588db LibreOffice.msi
for z in npp keepass imgui ilspy ilspy-whole krita; do as mkdir -p "$F/$z" && as unzip -qo "$F/$z.zip" -d "$F/$z"; done
pacman -S --noconfirm --needed bubblewrap vulkan-swrast vulkan-tools ttf-carlito ttf-caladea 7zip > "$r/windows-pacman.log" 2>&1 || tail -5 "$r/windows-pacman.log"
update-mime-database /usr/share/mime; update-desktop-database -q /usr/share/applications; systemctl restart systemd-binfmt; fc-cache; grep -h interpreter /proc/sys/fs/binfmt_misc/DOSWin
for f in 7z2607-x64.msi npp.8.9.9.1.Installer.x64.exe; do kind "$f"; done
P=$H/.local/share/dynos/windows; kept() { as cat "$H/.local/share/applications/$1.desktop" 2>/dev/null; }
note "before: $(used) MB, nothing of Windows runs: $(pgrep -u $U -fc 'wine|\.exe' || true)"

# 1. An installer of the kind .msi, the first Windows file of all
SHOW=w-00-vault twice "$F/7z2607-x64.msi"; appears '^dynos-windows$' 30; note "the first window of dynOS after $SECS s"; sleep 2; photo $U w-01-first-time
appears '^msiexec' 240; note "from the first double click to the installer, with the making of C: $SECS s"; sleep 4; photo $U w-02-msi
note "$(clients)"; press alt-n; press alt-a spc; photo $U w-03-msi-licence; press alt-n alt-n alt-n; sleep 1; press alt-i; sleep 15; photo $U w-04-msi-end; press alt-f
gone '^msiexec' 60 || as dynos-app stop windows; sleep 4; photo $U w-05-msi-notice; note "entries: $(ls "$H/.local/share/applications")"; kept dynos-windows-7-zip-file-manager
note "C: takes $(du -sm "$P" | cut -f1) MB"; cp "$P/user.reg" "$r/user.reg"; cp "$H/.local/state/dynos/windows.log" "$r/windows-1.log"

# 2. It is in the launcher: from Spotlight, by its name
PAUSE=0.4 key meta_l-spc; sleep 2; typed "7-zip"; sleep 2; photo $U w-06-spotlight; at=$(now); press ret; appears '7zfm' 60; note "7-Zip after $SECS s"; sleep 4; photo $U w-07-7zip
press alt-f; photo $U w-07b-menu; press esc
say "7-Zip from an .msi opens from the launcher" test "$SECS" != never; note "$(clients)"; note "7-Zip: $(weight 'wine|\.exe|winedevice') MB with all of Wine, system $(used) MB"
shut .; gone 7zfm 10; sleep 8; note "closed: Wine's processes: $(pgrep -u $U -fa 'wineserver|\.exe' | wc -l), system $(used) MB"

# 3. Notepad++ from its installer: a line of text, saved with ⌘S, closed, and opened again from its file
twice "$F/npp.8.9.9.1.Installer.x64.exe"; appears 'installer.x64' 60; note "its installer after $SECS s"; sleep 3; press ret; sleep 2; photo $U w-07c-npp-installer
for k in alt-n alt-a alt-n alt-n alt-i; do press $k; sleep 1.5; done; sleep 15; photo $U w-07d-npp-installed; press alt-f; gone 'installer.x64' 30 || as dynos-app stop windows; shut 'notepad\+\+'; gone 'notepad\+\+' 10; sleep 4
npp=$(basename "$(ls "$H"/.local/share/applications/dynos-windows-notepad*.desktop | head -1)" .desktop); kept "$npp"; say "the installer of Notepad++ gave it a place in Apps" test -n "$npp"
start gtk-launch "$npp"; appears '^notepad\+\+' 60; note "Notepad++ after $SECS s (cold)"; sleep 5; photo $U w-08-notepadpp
press meta_l-n; typed "Force equals mass times acceleration."; photo $U w-09-typed; press meta_l-s; sleep 3; photo $U w-10-save; note "$(clients)"
press meta_l-a; typed 'Z:\home\liveuser\Downloads\law.txt'; photo $U w-10b-name; press ret; sleep 3; photo $U w-11-saved
press alt-f; sleep 1; photo $U w-11b-menu; press esc esc
say "Notepad++ saved what was typed, with ⌘S" grep -q "Force equals mass" "$F/law.txt"; note "law.txt: $(cat "$F/law.txt")"
shut 'notepad\+\+'; gone 'notepad\+\+' 10; sleep 5
app=$npp
at=$(now); start dynos-app run "$app" "$F/law.txt"; appears '^notepad\+\+' 60; note "Notepad++ with a file after $SECS s (warm disk)"; sleep 4; photo $U w-12-reopened
shut 'notepad\+\+'; gone 'notepad\+\+' 10; sleep 5

# 4. An office, from an .msi of 376 MB
twice "$F/LibreOffice.msi"; appears '^msiexec' 120; note "the installer after $SECS s"; sleep 20; photo $U w-21-office-installer; for _ in 1 2 3 4; do press alt-n; sleep 4; done; press alt-i; at=$(now)
for _ in {1..90}; do sleep 5; ls "$P/drive_c/Program Files/LibreOffice/program/soffice.exe" >/dev/null 2>&1 && ! pgrep -u $U -f 'msiexec.exe.*-Embedding' >/dev/null && break; done; sleep 10; photo $U w-22-office-end; note "installed in $(since $at) s"; press alt-f; gone '^msiexec' 60 || as dynos-app stop windows; sleep 6; photo $U w-22b-office-notice
note "entries: $(ls "$H/.local/share/applications" | tr '\n' ' ')"; w=$(basename "$(ls "$H"/.local/share/applications/dynos-windows-libreoffice-writer*.desktop | head -1)" .desktop)
start dynos-app run "$w"; appears 'soffice|swriter|libreoffice' 180; note "Writer after $SECS s"; sleep 20; photo $U w-23-writer; press esc; sleep 2; press esc; sleep 1; typed "Every action has an equal and opposite reaction."; press meta_l-s; sleep 5; photo $U w-24-writer-save
press meta_l-a; typed 'Z:\home\liveuser\Downloads\newton.odt'; press ret; sleep 6; photo $U w-25-writer-saved; note "$(clients); $(weight 'wine|\.exe|winedevice') MB with Writer"; say "Writer saved a document" bash -c "unzip -p '$F/newton.odt' content.xml | grep -q 'equal and opposite reaction'"
shut 'soffice|swriter|libreoffice'; sleep 8; start dynos-app run "$w" "$F/newton.odt"; appears 'soffice|swriter|libreoffice' 90; note "and again with its document after $SECS s"; sleep 12; photo $U w-25b-writer-reopened; shut 'soffice|swriter|libreoffice'; sleep 6

# 5. .NET: an old one (Wine's own mono), a new one that asks for a runtime, and a new one that brings it
twice "$F/keepass/KeePass.exe"; appears '^keepass' 90; note "KeePass (.NET Framework) after $SECS s"; sleep 6; photo $U w-13-keepass; press tab ret; sleep 4; press alt-f; sleep 1; photo $U w-14-keepass-menu; press esc esc; note "$(clients)"; shut keepass; sleep 3
il=$(find "$F/ilspy" -name ILSpy.exe | head -1); twice "$il"; appears '^dynos-windows$' 60; sleep 2; photo $U w-15-dotnet-question; note "asked after $SECS s"; press esc; sleep 2; say "No is a no" gone '^dynos-windows$' 3
il=$(find "$F/ilspy-whole" -name 'ILSpy*.exe' | head -1); twice "$il"; appears '^ilspy' 120; note "ILSpy (.NET 10, WPF) after $SECS s"; sleep 15; photo $U w-16-ilspy; note "$(clients); $(weight 'wine|\.exe|winedevice') MB"; shut ilspy; sleep 6
start env DYNOS_DXVK=1 dynos-app open "$il"; appears '^ilspy' 120; sleep 15; photo $U w-16b-ilspy-dxvk; shut ilspy; sleep 6

# 6. Direct3D 11: over Vulkan (here a card made of software), and Wine's own way
as vulkaninfo --summary 2>/dev/null | grep -E 'deviceName|apiVersion' | head -4
dx=$(find "$F/imgui" -name '*directx11*.exe' | head -1); note "D3D11: $dx"
at=$(now); start env DYNOS_DXVK=1 DXVK_HUD=devinfo,fps,api DXVK_LOG_LEVEL=info dynos-app open "$dx"; appears 'directx11' 60; note "Direct3D 11 with DXVK after $SECS s"; sleep 8; photo $U w-17-d3d11-dxvk; shut directx11; sleep 3
twice "$dx"; appears 'directx11' 60; note "Direct3D 11 with Wine's own after $SECS s"; sleep 6; photo $U w-18-d3d11-wine; shut directx11; sleep 3

# 7. An app for drawing
kr=$(find "$F/krita" -name krita.exe | head -1); twice "$kr"; appears '^krita' 180; note "Krita after $SECS s"; for _ in {1..60}; do sleep 4; as hyprctl -j clients | jq -e 'any(.[]; (.class | test("krita"; "i")) and (.tags | any(startswith("dynoshell-bar"))) and .size[0] > 700)' >/dev/null && break; done; note "its main window after $(since $CLICK) s"; sleep 10; photo $U w-19-krita; press meta_l-n; sleep 5; press ret; sleep 8
read -r x y w h <<< "$(body)"; as hyprctl eval "hl.dispatch(hl.dsp.cursor.move({ x = $((x+w/2-60)), y = $((y+h/2-40)) }))" >/dev/null; sleep 0.5
{ echo 'mouse_button 1'; for i in {1..12}; do echo 'mouse_move 22 14'; done; for i in {1..8}; do echo 'mouse_move 20 -30'; done; echo 'mouse_button 0'; } > /run/test/keys/m.tmp; mv /run/test/keys/m.tmp /run/test/keys/m.key; sleep 6
photo $U w-20-krita-line; note "$(clients); $(weight 'wine|\.exe|winedevice') MB with Krita"; shut krita; sleep 2; press alt-n; press meta_l-d; sleep 4; pkill -u $U -f krita.exe

# 8. As fast as Linux? The same work by the same program: 7-Zip's own measure
as wine --version; mkdir -p /tmp/seven && cp "$F/7z2607-x64.msi" /tmp/seven/ && (cd /tmp/seven && 7z x -y 7z2607-x64.msi >/dev/null; ls); as sh -c 'cp -r /tmp/seven ~/seven'; seven=$(find "$H/seven" -name '*7z.exe' | head -1); [[ $seven == *_7z.exe ]] && cp "$seven" "$H/seven/7z.exe"; d=$(find "$H/seven" -name '*7z.dll' | head -1); [[ $d == */7z.dll ]] || cp "$d" "$H/seven/7z.dll"; chown -R $U: "$H/seven"
for i in 1 2 3; do note "Linux:   $(7z b 2 -mmt4 -md25 | grep -E '^Tot|^Avr' | tr '\n' ' ')"; note "Windows: $(as env WINEPREFIX="$P" WINEDEBUG=-all wine "$H/seven/7z.exe" b 2 -mmt4 -md25 2>/dev/null | grep -E '^Tot|^Avr' | tr -d '\r' | tr '\n' ' ')"; done
shut .; speed "7-Zip (Windows)" 7zfm dynos-windows-7-zip-file-manager; speed "Notepad++ (Windows)" 'notepad\+\+' "$app"; speed "Text Editor (Linux)" 'TextEditor' org.gnome.TextEditor

# 9. What a person takes away
start dynos-app remove dynos-windows-7-zip-file-manager; sleep 4; photo $U w-26-remove; press ret; sleep 12; say "7-Zip is gone, with its entry" bash -c "[[ ! -e '$P/drive_c/Program Files/7-Zip/7zFM.exe' && ! -e $H/.local/share/applications/dynos-windows-7-zip-file-manager.desktop ]]"
as dynos-app list; as dynos-app status --json
as dynos-app stop; shut .; sleep 3; note "all closed: $(used) MB, Wine's processes: $(pgrep -u $U -fc 'wineserver|\.exe' || true)"; cp "$H/.local/state/dynos/windows.log" "$r/windows.log"; cp "$H/.local/state/dynos/windows.json" "$r/"; du -sm "$P" "$P"/drive_c/* | sort -n | tail -8
