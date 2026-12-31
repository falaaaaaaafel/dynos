#!/usr/bin/env bash
# ILSpy (WPF, .NET 10) on a screen with two dots per point, drawn in each way that Wine has: which one fills its window?
set -uo pipefail
out=/dynos/test-results; mkdir -p "$out"; chmod 1777 "$out"; trap 'chmod -R a+rX "$out"' EXIT
pacman -S --noconfirm --needed wine wine-mono xorg-server-xvfb xorg-xrdb xorg-xwininfo imagemagick vulkan-swrast mesa mesa-utils inter-font noto-fonts unzip git jq openbox python >/dev/null 2>&1; wine --version
useradd -m win; H=/home/win; as() { runuser -u win -- env HOME=$H DISPLAY=:7 WINEDEBUG="${DEBUG:-fixme-all}" LIBGL_ALWAYS_SOFTWARE=1 VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.x86_64.json "$@"; }
Xvfb :7 -screen 0 2560x1600x24 +extension GLX >/dev/null 2>&1 & sleep 2; as openbox >/dev/null 2>&1 & echo 'Xft.dpi: 192' | as xrdb -merge -
curl -fsSL https://github.com/doitsujin/dxvk/releases/download/v3.2.1/dxvk-3.2.1.tar.gz | tar -xz -C /tmp
curl -fsSL -o /tmp/il.zip https://github.com/icsharpcode/ILSpy/releases/download/v11.3/ILSpy_windows_selfcontained_11.3.0.10298-x64.zip; echo "9024b681d474f27fec90397d96d60ad466752f6f89be37be85ddb38f50431d90  /tmp/il.zip" | sha256sum -c || exit 1
as mkdir -p $H/il; as unzip -qo /tmp/il.zip -d $H/il; exe=$(find $H/il -name 'ILSpy*.exe' | head -1)
as wineboot -i >/dev/null 2>&1; as wine reg add 'HKCU\Control Panel\Desktop' /v LogPixels /t REG_DWORD /d 192 /f >/dev/null 2>&1; as wineserver -w
D9=/tmp/dxvk-3.2.1/x64/d3d9.dll; ls -l $D9
shot() {  # name, HW acceleration off (1) or on (0), then more
    local n=$1 off=$2; shift 2; as wine reg add 'HKCU\Software\Microsoft\Avalon.Graphics' /v DisableHWAcceleration /t REG_DWORD /d $off /f >/dev/null 2>&1; as wineserver -w
    as env "$@" wine "$exe" > "$out/$n.log" 2>&1 & sleep 45; as import -window root "$out/$n.png"; as xwininfo -root -tree | grep -i "ilspy" | head -5 | sed "s/^/$n: /"; as wineserver -k; sleep 3
}
shot software 1; shot wined3d 0
shot no3d 0 WINE_D3D_CONFIG=renderer=no3d; shot gdi-d3d 1 WINE_D3D_CONFIG=renderer=no3d; shot vulkan-d3d 0 WINE_D3D_CONFIG=renderer=vulkan
[[ $D9 ]] && { cp "$D9" "$(dirname "$exe")/d3d9.dll"; chown win: "$(dirname "$exe")/d3d9.dll"; shot dxvk 0 WINEDLLOVERRIDES=d3d9=n DXVK_LOG_LEVEL=info; shot dxvk-software 1 WINEDLLOVERRIDES=d3d9=n; }
ls "$out"
